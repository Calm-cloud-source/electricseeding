// 说明：检查语言配置与主要界面英文显示。
#include "../../src/language.h"
#include "../../src/settingsdetailpage.h"
#include "../../src/sidebar.h"
#include "../../src/infodetailpage.h"
#include "../../src/faultdetailpage.h"
#include "../../src/seedfilldetailpage.h"
#include "../../src/upgradedialog.h"
#include "../../src/maincontentwidget.h"
#include "../../src/speeddetailpage.h"
#include <QApplication>
#include <QEventLoop>
#include <QLabel>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <iostream>

static bool check(bool condition, const char *message)
{
    if (!condition) std::cerr << "FAIL: " << message << std::endl;
    return condition;
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    QTemporaryDir temp;
    if (!check(temp.isValid(), "temporary directory")) return 1;
    const QString path = temp.filePath("language.conf");
    Language::initialize(path);
    bool ok = check(!Language::englishFlag(), "default is Chinese");
    SettingsDetailPage settings(nullptr, path);
    int deviceActions = 0;
    QObject::connect(&settings, &SettingsDetailPage::rulesChanged, [&] { ++deviceActions; });
    QObject::connect(&settings, &SettingsDetailPage::saveRequested, [&] { ++deviceActions; });
    QPushButton *en = settings.findChild<QPushButton *>("languageEnglishButton");
    QPushButton *zh = settings.findChild<QPushButton *>("languageChineseButton");
    ok &= check(en && zh && zh->isChecked(), "language controls and default selection");
    if (!en || !zh) return 1;
    en->click();
    ok &= check(Language::storedLanguage(path) == "en", "English selection persisted");
    ok &= check(!Language::englishFlag() && deviceActions == 0, "selection does not restart or trigger actions");
    Language::initialize(path);
    ok &= check(Language::englishFlag(), "English loads on next startup");
    ok &= check(Language::text("一键全开") == "Start all", "main control translation");
    ok &= check(Language::text("%1行").arg(18) == "R18", "compact row number");
    ok &= check(Language::serviceMessage(QString::fromUtf8("签名校验失败，请使用官方签名的完整安装包")).startsWith("Signature"), "signature error translation");
    ok &= check(Language::serviceMessage(QString::fromUtf8("安装失败：依赖未满足。详情请查看安装日志")).contains("Dependencies are not satisfied"), "installation error translation");
    ok &= check(Language::serviceMessage(QString::fromUtf8("安装包架构不匹配：需要 arm64，收到 amd64")).contains("expected arm64, got amd64"), "parameterized updater error translation");
    Sidebar sidebar;
    ok &= check(sidebar.labelAt(0) == "Info" && sidebar.labelAt(6) == "Settings", "sidebar translations");
    InfoDetailPage info;
    info.setMachineState(1);
    info.setFertilizerWarning(1);
    bool stateFound = false, warningFound = false;
    for (QLabel *label : info.findChildren<QLabel *>()) {
        stateFound |= label->text() == "Seeding";
        warningFound |= label->text() == "Warning";
    }
    ok &= check(stateFound && warningFound, "dynamic machine status translations");
    SeedFillDetailPage seed;
    seed.setMotorStatus(0, false, false);
    bool offlineFound = false;
    for (QLabel *label : seed.findChildren<QLabel *>()) offlineFound |= label->text() == "Offline";
    ok &= check(offlineFound, "dynamic motor status translation");
    MainContentWidget mainContent;
    mainContent.resize(1184, 752);
    mainContent.setMotorOnline(0, true);
    mainContent.setMotorRpm(0, 15);
    QToolButton *openAll = mainContent.findChild<QToolButton *>("openAllButton");
    QLabel *row = mainContent.findChild<QLabel *>("motorRowLabel1");
    QLabel *online = mainContent.findChild<QLabel *>("motorOnlineStatus1");
    int controlRequests = 0;
    QObject::connect(&mainContent, &MainContentWidget::seedingControlRequested, [&] (bool) { ++controlRequests; });
    ok &= check(openAll && openAll->text() == "Start all" && row && row->text() == "R1" &&
                online && online->text() == "Online", "main controls and motor feedback in English");
    if (openAll) openAll->click();
    ok &= check(controlRequests == 1, "translated main control retains its action");
    FaultDetailPage faults;
    faults.show();
    faults.reportFault(4, 1, 2, 0);
    QEventLoop loop;
    QTimer::singleShot(200, &loop, &QEventLoop::quit);
    loop.exec();
    QLabel *fault = faults.findChild<QLabel *>("faultName");
    QLabel *level = faults.findChild<QLabel *>("faultLevel");
    ok &= check(fault && fault->text() == "Motor offline" && level && level->text() == "Warning", "dynamic fault translation");
    UpgradeDialog upgrade([] { return false; }, nullptr, nullptr, "1.0.4-30");
    QPushButton *update = upgrade.findChild<QPushButton *>("checkUpdateButton");
    ok &= check(update && update->text() == "Check updates", "update controls translation");
    settings.show();
    app.processEvents();
    settings.grab().save(temp.filePath("settings-zh.png"));
    SettingsDetailPage englishSettings(nullptr, path);
    englishSettings.show();
    app.processEvents();
    englishSettings.grab().save("/tmp/electricseeding-language-settings.png");
    info.show();
    faults.show();
    upgrade.show();
    SpeedDetailPage speed;
    speed.show();
    seed.show();
    app.processEvents();
    info.grab().save("/tmp/electricseeding-language-info.png");
    faults.grab().save("/tmp/electricseeding-language-fault.png");
    upgrade.grab().save("/tmp/electricseeding-language-update.png");
    speed.grab().save("/tmp/electricseeding-language-speed.png");
    seed.grab().save("/tmp/electricseeding-language-seed.png");
    const QString missingPath = temp.filePath("missing/language.conf");
    SettingsDetailPage failed(nullptr, missingPath);
    QPushButton *failedEn = failed.findChild<QPushButton *>("languageEnglishButton");
    QPushButton *failedZh = failed.findChild<QPushButton *>("languageChineseButton");
    failedEn->click();
    ok &= check(failedZh->isChecked() && !QFile::exists(missingPath), "failed save restores selection");
    ok &= check(Language::save("zh", path), "save Chinese");
    Language::initialize(path);
    ok &= check(!Language::englishFlag() && Language::text("一键全开") == QString::fromUtf8("一键全开"), "switch back to Chinese");
    if (ok) std::cout << "Language tests passed" << std::endl;
    return ok ? 0 : 1;
}
