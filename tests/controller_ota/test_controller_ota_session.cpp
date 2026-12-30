// 说明：检查 OTA 会话的发送、超时、重试及分控分发状态。
#include "controllerotasession.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <cstdio>
#include <thread>

namespace {
int failures = 0;
void check(const char *name, bool ok)
{
    std::printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) ++failures;
}

QByteArray ack(int sequence, int opcode, int status = 0, int echo = 0, int count = 0)
{
    QByteArray result(8, '\0');
    result[0] = char(sequence); result[1] = char(opcode); result[2] = char(status);
    result[3] = char(echo); result[4] = char(count);
    return result;
}

QByteArray progress(int written, int total)
{
    QByteArray result(8, '\0');
    result[0] = char(0x23);
    for (int i = 0; i < 4; ++i) result[1 + i] = char(written >> (i * 8));
    for (int i = 0; i < 3; ++i) result[5 + i] = char(total >> (i * 8));
    return result;
}

bool waitUntil(const std::function<bool()> &done, int maximumMs)
{
    QElapsedTimer timer; timer.start();
    int loops = 0;
    while (!done() && timer.elapsed() < maximumMs) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        if (++loops % 100 == 0) QThread::msleep(1);
    }
    return done();
}

class Device {
public:
    ControllerOtaSession *session = nullptr;
    QByteArray image;
    QByteArray received;
    QByteArray digest;
    int batchCount = 0;
    int batchReceived = 0;
    int triggerCount = 0;
    int headers = 0;
    int ends = 0;
    int shortData = 0;
    bool dropFirstTrigger = false;
    bool rejectTrigger = false;
    bool slowData = false;
    bool idsCorrect = true;
    bool triggerCorrect = true;
    bool dropEnd = false;
    ControllerOtaProtocol::Target target = ControllerOtaProtocol::MainController;

    bool send(quint32 id, const QByteArray &data, ControllerOtaSession::Completion done)
    {
        QByteArray response;
        int delay = 0;
        if (id == 0x700) {
            const int opcode = quint8(data[0]);
            if (opcode == 1) {
                ++triggerCount;
                triggerCorrect &= data.left(3) == QByteArray::fromHex(target == ControllerOtaProtocol::MainController ? "015356" : "015355");
                if (!dropFirstTrigger || triggerCount > 1) response = ack(0, 1, rejectTrigger ? 2 : 0);
            } else if (opcode == 6 && quint8(data[1]) == 2) {
                response = ack(0, 6);
            } else if (opcode == 2) {
                digest += data.mid(2);
                if (quint8(data[1]) == 3) {
                    idsCorrect &= data.size() == 6;
                    response = ack(0, 2, digest == QCryptographicHash::hash(image, QCryptographicHash::Md5) ? 0 : 5);
                }
            } else if (opcode == 7) {
                ++headers;
                idsCorrect &= quint8(data[1]) == headers && quint8(data[2]) == headers;
                batchCount = quint8(data[3]);
                batchReceived = 0;
                response = ack(quint8(data[1]), 7, 0, quint8(data[1]), batchCount);
            } else if (opcode == 3) {
                ++ends;
                idsCorrect &= data.size() == 1;
                if (!dropEnd) response = ack(0, 3, received == image ? 0 : 5);
            }
        } else {
            idsCorrect &= id == quint32(0x710 + batchReceived) && data.size() >= 1 && data.size() <= 8;
            if (data.size() < 8) ++shortData;
            received += data;
            ++batchReceived;
            if (batchReceived == batchCount) response = progress(received.size(), image.size());
            if (slowData) delay = 20;
        }
        // The response deliberately arrives before the completion callback,
        // reproducing the race between the receive and transmit threads.
        auto complete = [this, response, done] {
            if (!response.isEmpty()) session->receive(0x7F0, response);
            done(true);
        };
        if (delay) QTimer::singleShot(delay, session, complete); else complete();
        return true;
    }
};

void fullTransfer(bool slow, bool retryTrigger, const QByteArray &fixture = {},
                  ControllerOtaProtocol::Target target = ControllerOtaProtocol::MainController,
                  const QString &marker = QString())
{
    Device device;
    if (!fixture.isEmpty()) device.image = fixture;
    else for (int i = 0; i < (slow ? 513 : 19); ++i) device.image.append(char(i % 251));
    device.slowData = slow;
    device.target = target;
    device.dropFirstTrigger = retryTrigger;
    ControllerOtaSession session([&device](quint32 id, const QByteArray &data,
                                            ControllerOtaSession::Completion done) {
        return device.send(id, data, done);
    }, nullptr, marker);
    device.session = &session;
    bool finished = false, accepted = false;
    int written = -1, total = -1;
    QObject::connect(&session, &ControllerOtaSession::progressChanged,
                     [&written, &total](int w, int t) { written = w; total = t; });
    QObject::connect(&session, &ControllerOtaSession::transferFinished,
                     [&finished, &accepted](bool ok, const QString &) { finished = true; accepted = ok; });
    QString error;
    const bool started = session.start(target, device.image, "v1.2", &error);
    check("session starts", started);
    check(slow ? "a batch taking over one second does not time out" : "session completes after early responses",
          waitUntil([&finished] { return finished; }, !fixture.isEmpty() ? 30000 : (slow ? 6000 : 4000)) && accepted);
    check("session sends exact image, correct IDs and short DLC", device.idsCorrect &&
          device.received == device.image && device.shortData == (device.image.size() % 8 ? 1 : 0));
    check("target magic, batch count and END match protocol", device.triggerCorrect &&
          device.headers == (device.image.size() + 511) / 512 && device.ends == 1);
    check("exact MD5 transmitted", device.digest == QCryptographicHash::hash(device.image, QCryptographicHash::Md5));
    check("progress reports acknowledged bytes", written == device.image.size() && total == device.image.size());
    if (retryTrigger) check("lost trigger response retries exactly once", device.triggerCount == 2);
    if (target == ControllerOtaProtocol::SubControllers) {
        check("successful sub transfer blocks a new OTA", session.distributionPending() &&
              !session.start(ControllerOtaProtocol::MainController, "x", "v1", &error));
        if (!marker.isEmpty()) {
            ControllerOtaSession restored([](quint32, const QByteArray &, ControllerOtaSession::Completion) { return true; }, nullptr, marker);
            check("pending distribution survives application restart", QFile::exists(marker) && restored.distributionPending() &&
                  !restored.start(ControllerOtaProtocol::SubControllers, "x", "v1", &error));
            check("operator confirmation clears the marker", restored.confirmDistributionStopped(&error) &&
                  !restored.distributionPending() && !QFile::exists(marker));
        }
    }
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    fullTransfer(false, false);
    fullTransfer(true, false);
    fullTransfer(false, true);
    QTemporaryDir directory;
    for (int index = 1; index < argc && index <= 2; ++index) {
        QFile fixture(QString::fromLocal8Bit(argv[index]));
        const bool opened = fixture.open(QIODevice::ReadOnly);
        check("provided BIN opens for full simulated transfer", opened);
        if (opened) fullTransfer(false, false, fixture.readAll(), index == 1 ? ControllerOtaProtocol::MainController :
                                ControllerOtaProtocol::SubControllers, index == 2 ? directory.filePath("distribution.pending") : QString());
    }

    Device noMarker;
    noMarker.target = ControllerOtaProtocol::SubControllers;
    noMarker.image = "x";
    ControllerOtaSession unwritable([&noMarker](quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        return noMarker.send(id, data, done);
    }, nullptr, directory.filePath("missing/marker"));
    noMarker.session = &unwritable;
    bool markerFailed = false;
    QString markerMessage;
    QObject::connect(&unwritable, &ControllerOtaSession::transferFinished, [&](bool accepted, const QString &message) {
        markerFailed = !accepted; markerMessage = message;
    });
    QString error;
    unwritable.start(ControllerOtaProtocol::SubControllers, "x", "v1", &error);
    check("failed marker creation prevents sub END", waitUntil([&] { return markerFailed; }, 3000) &&
          noMarker.ends == 0 && markerMessage.contains("未发送结束指令"));

    Device lostEnd;
    lostEnd.target = ControllerOtaProtocol::SubControllers;
    lostEnd.image = "x";
    lostEnd.dropEnd = true;
    const QString lostMarker = directory.filePath("lost-end.pending");
    ControllerOtaSession lostSession([&lostEnd](quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        return lostEnd.send(id, data, done);
    }, nullptr, lostMarker);
    lostEnd.session = &lostSession;
    bool lostFinished = false;
    QString lostMessage;
    QObject::connect(&lostSession, &ControllerOtaSession::transferFinished, [&](bool accepted, const QString &message) {
        lostFinished = !accepted; lostMessage = message;
    });
    lostSession.start(ControllerOtaProtocol::SubControllers, "x", "v1", &error);
    check("lost END ACK reports possible sub distribution", waitUntil([&] { return lostFinished; }, 12000) &&
          lostEnd.ends == 2 && lostMessage.contains("可能已开始分发") && lostSession.distributionPending() && QFile::exists(lostMarker));

    Device rejected;
    rejected.rejectTrigger = true;
    ControllerOtaSession session([&rejected](quint32 id, const QByteArray &data,
                                              ControllerOtaSession::Completion done) {
        return rejected.send(id, data, done);
    });
    rejected.session = &session;
    bool finished = false, accepted = true;
    QObject::connect(&session, &ControllerOtaSession::transferFinished,
                     [&finished, &accepted](bool ok, const QString &) { finished = true; accepted = ok; });
    session.start(ControllerOtaProtocol::MainController, "x", "v1", &error);
    check("device rejection terminates session", waitUntil([&finished] { return finished; }, 1000) && !accepted);
    check("immediate restart after an aborted session is refused",
          !session.start(ControllerOtaProtocol::MainController, "x", "v1", &error) && error.contains("6 秒"));

    ControllerOtaSession::Completion savedCompletion;
    ControllerOtaSession *deleted = new ControllerOtaSession(
        [&savedCompletion](quint32, const QByteArray &, ControllerOtaSession::Completion done) {
            savedCompletion = done; return true;
        });
    deleted->start(ControllerOtaProtocol::MainController, "x", "v1", &error);
    delete deleted;
    std::thread worker([savedCompletion] { savedCompletion(true); });
    worker.join();
    QCoreApplication::processEvents();
    check("late completion after session destruction is ignored", true);

    ControllerOtaProtocol p;
    QVector<ControllerOtaProtocol::Frame> frames;
    p.start(ControllerOtaProtocol::MainController, "x", "v1", &frames, &error);
    p.accept(0x7F0, ack(0, 1), &frames, &error);
    p.accept(0x7F0, ack(0, 6), &frames, &error);
    p.accept(0x7F0, ack(0, 2), &frames, &error);
    p.accept(0x7F0, ack(1, 7, 0, 1, 1), &frames, &error);
    check("device batch error aborts instead of waiting for progress",
          !p.accept(0x7F0, ack(1, 7, 4), &frames, &error) && p.state() == ControllerOtaProtocol::Failed);
    return failures ? 1 : 0;
}
