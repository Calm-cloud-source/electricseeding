// 说明：检查固件选择、转换和控制器升级界面。
#include "controllerfirmwaredialog.h"
#include "controllerotasession.h"
#include <QApplication>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QFile>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <cstdio>

namespace {
int failures = 0;
void check(const char *name, bool ok)
{
    std::printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) ++failures;
}
QByteArray ack(int sequence, int command, int echo = 0, int count = 0)
{
    QByteArray result(8, '\0');
    result[0] = char(sequence); result[1] = char(command);
    result[3] = char(echo); result[4] = char(count);
    return result;
}
QByteArray progress(int written, int total)
{
    QByteArray result(8, '\0'); result[0] = char(0x23);
    for (int i = 0; i < 4; ++i) result[1 + i] = char(written >> (8 * i));
    for (int i = 0; i < 3; ++i) result[5 + i] = char(total >> (8 * i));
    return result;
}
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir directory;
    const QString path = directory.filePath("controller.hex");
    QFile file(path);
    check("test firmware created", file.open(QIODevice::WriteOnly));
    file.write(":020000040800F2\n:020000000102FB\n:020010000304E7\n:00000001FF\n");
    file.close();
    const QString mainPath = directory.filePath("main.hex");
    QFile mainFile(mainPath);
    check("test main firmware created", mainFile.open(QIODevice::WriteOnly));
    mainFile.write(":020000040802F0\n:0400000001020304F2\n:00000001FF\n");
    mainFile.close();
    const QString subPath = directory.filePath("sub.hex");
    QFile subFile(subPath);
    check("test sub firmware created", subFile.open(QIODevice::WriteOnly));
    subFile.write(":020000040800F2\n:0400000001020304F2\n:00000001FF\n");
    subFile.close();
    for (int target = 0; target < 2; ++target) {
        ControllerFirmwareDialog dialog(target ? ControllerFirmwareDialog::SubControllers :
                                                  ControllerFirmwareDialog::MainController);
        auto *button = dialog.findChild<QPushButton *>("startControllerUpgradeButton");
        auto *details = dialog.findChild<QLabel *>("controllerHexDetailsLabel");
        auto *status = dialog.findChild<QLabel *>("controllerFirmwareStatusLabel");
        check("separate target shown", dialog.windowTitle().contains(target ? "分控" : "主控"));
        check("valid HEX can be inspected", dialog.loadHex(path));
        check("both address segments displayed", details && details->text().contains("2 个地址段") &&
              details->text().contains("08000000") && details->text().contains("08000010"));
        check("discontinuous HEX cannot be used", button && !button->isEnabled() &&
              status && status->text().contains("多个地址段"));
        check("missing file rejected", !dialog.loadHex(directory.filePath("missing.hex")));
        check("failed inspection clears previous result and cannot start", !button->isEnabled() &&
              !details->text().contains("08000000"));
        check("matching target sample loads", dialog.loadHex(target ? subPath : mainPath));
        QString error;
        const QString binPath = directory.filePath(target ? "sub.bin" : "main.bin");
        const bool exported = dialog.saveConvertedBinary(binPath, &error);
        QFile bin(binPath);
        check("target BIN export is exact", exported && bin.open(QIODevice::ReadOnly) &&
              bin.readAll() == QByteArray::fromHex("01020304"));
        check("target-specific identifier is shown", details->text().contains(target ? "版本标识：S-" : "版本标识：M-"));
        dialog.show();
        QCoreApplication::processEvents();
        check("dialog layout keeps upgrade button inside window",
              dialog.rect().contains(QRect(button->mapTo(&dialog, QPoint()), button->size())));
        check("opposite target HEX is inspected", dialog.loadHex(target ? mainPath : subPath));
        check("opposite target HEX cannot be exported", !dialog.saveConvertedBinary(directory.filePath("wrong.bin"), &error));
    }

    for (int target = 0; target < 2; ++target) {
    const QByteArray expected = QByteArray::fromHex("01020304");
    ControllerOtaSession *receiver = nullptr;
    QByteArray transferred, sentVersion, sentDigest, trigger;
    int sendCount = 0, batchCount = 0, batchFrames = 0;
    ControllerOtaSession session([&](quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        ++sendCount;
        QByteArray response;
        if (id == 0x700) {
            const int opcode = quint8(data[0]);
            if (opcode == 1) { trigger = data; response = ack(0, 1); }
            if (opcode == 6) {
                sentVersion += data.mid(2);
                if (quint8(data[1]) == 2) response = ack(0, 6);
            }
            if (opcode == 2) {
                sentDigest += data.mid(2);
                if (quint8(data[1]) == 3) response = ack(0, 2);
            }
            if (opcode == 7) {
                batchCount = quint8(data[3]); batchFrames = 0;
                response = ack(quint8(data[1]), 7, quint8(data[1]), batchCount);
            }
            if (opcode == 3) response = ack(0, 3);
        } else {
            transferred += data;
            if (++batchFrames == batchCount) response = progress(transferred.size(), expected.size());
        }
        if (!response.isEmpty()) receiver->receive(0x7F0, response);
        done(true);
        return true;
    });
    receiver = &session;
    bool ready = false;
    ControllerFirmwareDialog dialog(target ? ControllerFirmwareDialog::SubControllers : ControllerFirmwareDialog::MainController, nullptr, &session,
                                    [&ready] { return ready ? QString() : QString("模拟设备尚未停稳"); });
    dialog.show();
    check("firmware selection prepares upgrade", dialog.loadHex(target ? subPath : mainPath));
    auto *start = dialog.findChild<QPushButton *>("startControllerUpgradeButton");
    auto *status = dialog.findChild<QLabel *>("controllerFirmwareStatusLabel");
    auto *bar = dialog.findChild<QProgressBar *>("controllerFirmwareProgress");
    start->click();
    check("unsafe readiness blocks all CAN frames", sendCount == 0 && status->text().contains("尚未停稳"));
    ready = true;
    QTimer::singleShot(0, [target] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        check("confirmation names the correct target", box->text().contains(target ? "FSE100 分控" : "FSE100 主控"));
        for (QAbstractButton *button : box->buttons())
            if (button->text() == "取消") { button->click(); return; }
    });
    start->click();
    check("canceling confirmation sends nothing", sendCount == 0 && !session.active());
    QTimer::singleShot(0, [&ready] {
        ready = false;
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        for (QAbstractButton *button : box->buttons())
            if (button->text() == "确认升级") { button->click(); return; }
    });
    start->click();
    check("readiness is checked again after confirmation", sendCount == 0 && status->text().contains("尚未停稳"));
    ready = true;
    QTimer::singleShot(0, [] {
        auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (!box) return;
        for (QAbstractButton *button : box->buttons())
            if (button->text() == "确认升级") { button->click(); return; }
    });
    start->click();
    check("confirmed operation starts session", session.active() && sendCount == 1);
    check("dialog cannot close during transfer", !dialog.close() && dialog.isVisible());
    QElapsedTimer wait; wait.start();
    while (session.active() && wait.elapsed() < 3000) {
        QCoreApplication::processEvents(); QThread::msleep(1);
    }
    check("UI sends exact prepared BIN", !session.active() && transferred == expected);
    check("UI sends deterministic 18-byte version and exact MD5",
          sentVersion == QByteArray(target ? "S-" : "M-") + QCryptographicHash::hash(expected, QCryptographicHash::Sha256).toHex().left(16) &&
          sentDigest == QCryptographicHash::hash(expected, QCryptographicHash::Md5));
    check("UI sent correct main/sub trigger", trigger.left(3) == QByteArray::fromHex(target ? "015355" : "015356"));
    check("100 percent reports transfer, not installation", bar->value() == 100 && status->text().contains("核实") &&
          status->text().contains(target ? "主控已接收分控固件" : "传输完成") &&
          (!target || !status->text().contains("主控将重启")) && !start->isEnabled());
    if (target) {
        check("completed sub transfer leaves distribution unconfirmed", session.distributionPending());
        dialog.loadHex(subPath);
        const int before = sendCount;
        QTimer::singleShot(0, [] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            check("subsequent transfer warns about distribution", box->windowTitle().contains("分控分发"));
            for (QAbstractButton *button : box->buttons())
                if (button->text() == "取消") { button->click(); return; }
        });
        start->click();
        check("canceling distribution confirmation prevents new frames", sendCount == before && session.distributionPending());
        QTimer::singleShot(0, [] {
            auto *box = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            if (!box) return;
            for (QAbstractButton *button : box->buttons()) {
                if (button->text() != "已核实，继续") continue;
                QTimer::singleShot(0, [] {
                    auto *confirm = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
                    if (!confirm) return;
                    for (QAbstractButton *next : confirm->buttons())
                        if (next->text() == "取消") { next->click(); return; }
                });
                button->click();
                return;
            }
        });
        start->click();
        check("verified distribution permits review of a new transfer without sending", sendCount == before && !session.distributionPending());
    }
    if (qEnvironmentVariableIsSet("CONTROLLER_OTA_PREVIEW"))
        check("controller upgrade preview saved", dialog.grab().save("/tmp/electricseeding-controller-ota-preview.png"));
    }
    return failures ? 1 : 0;
}
