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
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <queue>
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
    bool rejectTrigger = false;
    bool slowData = false;
    bool idsCorrect = true;
    bool triggerCorrect = true;
    bool dropEnd = false;
    int endReplyDelayMs = 0;
    bool injectStaleEndAck = false;
    bool injectGap = false;
    bool gapReported = false;
    bool gapResent = false;
    ControllerOtaProtocol::Target target = ControllerOtaProtocol::MainController;

    bool send(quint32 id, const QByteArray &data, ControllerOtaSession::Completion done)
    {
        QByteArray response;
        int delay = 0;
        const bool main = target == ControllerOtaProtocol::MainController;
        const QByteArray ok(1, char(0));
        if (id == 0x700 && data[0] == 0x01) {
            ++triggerCount;
            triggerCorrect &= data.left(3) == QByteArray::fromHex(main ? "015356" : "015355");
            if (rejectTrigger) response = QByteArray::fromHex("010002");
            else if (triggerCount == 2) response = ok;
        } else if (id == 0x700 && data[0] == 0x06) {
            idsCorrect &= data.size() == 8;
            if (data[1] == 3) response = QByteArray::fromHex("250001");
        } else if (id == 0x700 && data[0] == 0x02) {
            idsCorrect &= data.size() == (data[1] == 3 ? 6 : 8);
            digest += data.mid(2);
            if (data[1] == 3) response = ok;
        } else if (id == 0x700 && data[0] == 0x07) {
            ++headers;
            idsCorrect &= data.size() == 4 && quint8(data[0]) == 0x07 &&
                          quint8(data[1]) == headers + 1 && quint8(data[2]) == 1;
            batchCount = quint8(data[3]); batchReceived = 0;
            response = ok;
        } else if (id == 0x700 && data[0] == 0x03) {
            ++ends;
            idsCorrect &= data == QByteArray::fromHex("0300000000") && received.left(image.size()) == image;
            if (!dropEnd && endReplyDelayMs) {
                ControllerOtaSession *receiver = session;
                QTimer::singleShot(endReplyDelayMs, session, [receiver, ok] {
                    receiver->observeCanFrame(0x7F0, ok);
                    receiver->receive(0x7F0, ok);
                });
            } else if (!dropEnd) response = ok;
        } else if (id >= 0x710 && id < 0x750) {
            const quint32 base = 0x710;
            if (injectGap && gapReported && !gapResent) {
                gapResent = true;
                idsCorrect &= id == base && data == received.left(8);
                response = progress(qMin(received.size(), image.size()), image.size());
            } else {
                idsCorrect &= id == base + quint32(batchReceived) && data.size() == 8;
                received += data;
                if (++batchReceived == batchCount) {
                    if (injectGap && !gapReported) {
                        gapReported = true;
                        response = QByteArray::fromHex("01000801000000");
                    } else response = progress(qMin(received.size(), image.size()), image.size());
                }
            }
            if (slowData) delay = 20;
        } else idsCorrect = false;
        // The response deliberately arrives before the completion callback,
        // reproducing the race between the receive and transmit threads.
        auto complete = [this, response, done] {
            auto deliver = [this, response] {
            if (!response.isEmpty()) {
                session->observeCanFrame(0x7F0, response);
                session->receive(0x7F0, response);
                if (injectStaleEndAck && quint8(response[0]) == 0x23 && received.size() >= image.size()) {
                    QTimer::singleShot(100, session, [this] { session->receive(0x7F0, QByteArray(1, char(0))); });
                }
            }
            };
            if (QThread::currentThread() == session->thread()) deliver();
            else QMetaObject::invokeMethod(session, deliver, Qt::QueuedConnection);
            done(true);
        };
        if (delay) QTimer::singleShot(delay, session, complete); else complete();
        return true;
    }
};

// 模拟真实 CAN 发送线程：完成回调不在界面线程执行。
class ThreadedTransport {
public:
    struct Task { quint32 id; QByteArray data; ControllerOtaSession::Completion done; };
    explicit ThreadedTransport(Device *device) : device(device), worker([this] { run(); }) {}
    ~ThreadedTransport() { shutdown(); }
    bool send(quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        std::lock_guard<std::mutex> lock(mutex);
        if (!running) return false;
        tasks.push(Task{id, data, done});
        cv.notify_one();
        return true;
    }
    void shutdown() {
        {
            std::lock_guard<std::mutex> lock(mutex);
            running = false;
        }
        cv.notify_one();
        if (worker.joinable()) worker.join();
    }
    std::atomic<int> dataCount{0};
private:
    void run() {
        for (;;) {
            Task task;
            {
                std::unique_lock<std::mutex> lock(mutex);
                cv.wait(lock, [this] { return !tasks.empty() || !running; });
                if (tasks.empty()) return;
                task = tasks.front(); tasks.pop();
            }
            if (task.id >= 0x710 && task.id < 0x750) ++dataCount;
            device->send(task.id, task.data, task.done);
        }
    }
    Device *device;
    std::mutex mutex;
    std::condition_variable cv;
    std::queue<Task> tasks;
    bool running = true;
    std::thread worker;
};

void fullTransfer(bool slow, const QByteArray &fixture = {},
                  ControllerOtaProtocol::Target target = ControllerOtaProtocol::MainController,
                  const QString &marker = QString())
{
    Device device;
    if (!fixture.isEmpty()) device.image = fixture;
    else for (int i = 0; i < (slow ? 513 : 19); ++i) device.image.append(char(i % 251));
    device.slowData = slow;
    device.target = target;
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
    QByteArray wire = device.image;
    if (wire.size() % 8)
        wire.append(QByteArray(8 - wire.size() % 8, char(0xFF)));
    check("session sends expected image, IDs and DLC", device.idsCorrect &&
          device.received == wire && device.shortData == 0);
    check("target magic, batch count and END match protocol", device.triggerCorrect &&
          device.headers == (device.image.size() + 511) / 512 && device.ends == 1);
    check("exact MD5 transmitted", device.digest == QCryptographicHash::hash(device.image, QCryptographicHash::Md5));
    check("progress reports acknowledged bytes", written == device.image.size() && total == device.image.size());
    check("offer and start are both sent", device.triggerCount == 2);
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
    ControllerOtaSession traceSession([](quint32, const QByteArray &, ControllerOtaSession::Completion) {
        return true;
    });
    QString traceDisplay, traceFile, traceError;
    QObject::connect(&traceSession, &ControllerOtaSession::responseTraceBatch,
                     [&](const QString &batch) { traceDisplay += batch + '\n'; });
    QObject::connect(&traceSession, &ControllerOtaSession::traceLine,
                     [&](const QString &line) { traceFile += line + '\n'; });
    check("main response trace session starts",
          traceSession.start(ControllerOtaProtocol::MainController, "x", "v1", &traceError));
    traceSession.observeCanFrame(0x7F0, QByteArray::fromHex("2378563412debc9a"));
    traceSession.observeCanFrame(0x7F0, QByteArray::fromHex("2301"));
    traceSession.observeCanFrame(0x7F0, QByteArray::fromHex("0023000000000000"));
    traceSession.observeCanFrame(0x7F1, QByteArray::fromHex("2378563412debc9a"));
    traceSession.observeCanFrame(0x7F0, QByteArray::fromHex("7e"));
    check("response trace reaches screen and file while session remains active",
          waitUntil([&] { return traceDisplay.contains("Data reported:") &&
                                  traceFile.contains("MAIN PROGRESS"); }, 1500) && traceSession.active());
    check("progress trace decodes little-endian unsigned device-reported lengths",
          traceDisplay.contains("Data reported: 305419896/10140894 bytes"));
    check("short progress, 00 23 ACK and unrelated frames do not add lines",
          traceDisplay.count("Data reported:") == 1 && !traceDisplay.contains("DATA="));
    traceSession.observeCanFrame(0x7F0, QByteArray::fromHex("2301000000020000"));
    traceSession.stop("trace test");
    check("session stop flushes the remaining response trace",
          traceDisplay.contains("Data reported: 1/2 bytes") && traceFile.contains("Data reported: 1/2 bytes"));
    traceSession.observeCanFrame(0x7F0, QByteArray::fromHex("2303000000040000"));
    check("response trace excludes unrelated and inactive frames", !traceDisplay.contains("Data reported: 3/4") &&
          traceDisplay.count("Data reported: 305419896/10140894 bytes") == 1);

    ControllerOtaSession subTraceSession([](quint32, const QByteArray &, ControllerOtaSession::Completion) {
        return true;
    });
    QString subTrace;
    QObject::connect(&subTraceSession, &ControllerOtaSession::responseTraceBatch,
                     [&](const QString &batch) { subTrace += batch; });
    check("sub session starts for response trace filter",
          subTraceSession.start(ControllerOtaProtocol::SubControllers, "x", "v1", &traceError));
    subTraceSession.observeCanFrame(0x200, QByteArray::fromHex("2378563412debc9a"));
    subTraceSession.observeCanFrame(0x7F0, QByteArray::fromHex("2301"));
    subTraceSession.observeCanFrame(0x7F0, QByteArray::fromHex("2378563412debc9a"));
    subTraceSession.stop("trace test");
    check("sub session traces only full 0x7F0 progress frames", subTrace.count("Data reported:") == 1 &&
          subTrace.contains("Data reported: 305419896/10140894 bytes"));
    fullTransfer(false);
    fullTransfer(true);
    fullTransfer(false, {}, ControllerOtaProtocol::SubControllers);
    QTemporaryDir directory;
    for (int index = 1; index < argc && index <= 2; ++index) {
        QFile fixture(QString::fromLocal8Bit(argv[index]));
        const bool opened = fixture.open(QIODevice::ReadOnly);
        check("provided BIN opens for full simulated transfer", opened);
        if (opened) fullTransfer(false, fixture.readAll(), index == 1 ? ControllerOtaProtocol::MainController :
                                ControllerOtaProtocol::SubControllers, index == 2 ? directory.filePath("distribution.pending") : QString());
    }

    Device gap;
    gap.image = "missing frame test";
    gap.injectGap = true;
    ControllerOtaSession gapSession([&gap](quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        return gap.send(id, data, done);
    });
    gap.session = &gapSession;
    bool gapComplete = false;
    QObject::connect(&gapSession, &ControllerOtaSession::transferFinished,
                     [&](bool accepted, const QString &) { gapComplete = accepted; });
    QString gapError;
    gapSession.start(ControllerOtaProtocol::MainController, gap.image, "v1", &gapError);
    check("session resends only requested missing frame", waitUntil([&] { return gapComplete; }, 4000) && gap.gapResent && gap.idsCorrect);

    Device delayedEnd;
    delayedEnd.image = "main delayed END";
    delayedEnd.endReplyDelayMs = 2600;
    delayedEnd.injectStaleEndAck = true;
    ControllerOtaSession delayedSession([&](quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        return delayedEnd.send(id, data, done);
    });
    delayedEnd.session = &delayedSession;
    bool delayedFinished = false, delayedAccepted = false;
    QString endTrace;
    QObject::connect(&delayedSession, &ControllerOtaSession::traceLine,
                     [&](const QString &line) { endTrace += line + '\n'; });
    QObject::connect(&delayedSession, &ControllerOtaSession::transferFinished,
                     [&](bool accepted, const QString &) { delayedFinished = true; delayedAccepted = accepted; });
    delayedSession.start(ControllerOtaProtocol::MainController, delayedEnd.image, "v1", &gapError);
    check("stale ACK before END is ignored", waitUntil([&] { return delayedEnd.ends == 1; }, 4000) && !delayedFinished);
    delayedSession.receive(0x701, QByteArray(1, char(0)));
    delayedSession.receive(0x7F0, QByteArray(1, char(0x7E)));
    check("wrong ID or response type cannot complete END", !delayedFinished);
    check("main END ACK after more than two seconds is accepted",
          waitUntil([&] { return delayedFinished; }, 4500) && delayedAccepted);
    check("END trace records stale ACK, exact END and reply",
          endTrace.contains("ignored response before END") && endTrace.contains("03 00 00 00 00") &&
          endTrace.contains("RX id=0x7f0 dlc=1 data=00"));

    Device threadedDevice;
    threadedDevice.image = QByteArray(512, 'x');
    ThreadedTransport threadedTransport(&threadedDevice);
    ControllerOtaSession threadedSession([&](quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        return threadedTransport.send(id, data, done);
    });
    threadedDevice.session = &threadedSession;
    bool threadedComplete = false;
    QObject::connect(&threadedSession, &ControllerOtaSession::transferFinished,
                     [&](bool accepted, const QString &) { threadedComplete = accepted; });
    threadedSession.start(ControllerOtaProtocol::MainController, threadedDevice.image, "v1", &gapError);
    const bool dataStarted = waitUntil([&] { return threadedTransport.dataCount.load() > 0; }, 4000);
    const int beforeBlock = threadedTransport.dataCount.load();
    QThread::msleep(300);
    const int afterBlock = threadedTransport.dataCount.load();
    check("data sender progresses while UI is busy but yields at most eight frames",
          dataStarted && afterBlock > beforeBlock && afterBlock - beforeBlock <= 8);
    check("threaded sender completes with correct image and batch acknowledgements",
          waitUntil([&] { return threadedComplete; }, 4000) && threadedDevice.received == threadedDevice.image && threadedDevice.idsCorrect);
    threadedTransport.shutdown();

    Device canceledDevice;
    canceledDevice.image = QByteArray(512, 'z');
    ThreadedTransport canceledTransport(&canceledDevice);
    ControllerOtaSession canceledSession([&](quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        return canceledTransport.send(id, data, done);
    });
    canceledDevice.session = &canceledSession;
    canceledSession.start(ControllerOtaProtocol::MainController, canceledDevice.image, "v1", &gapError);
    const bool cancelStarted = waitUntil([&] { return canceledTransport.dataCount.load() > 0; }, 4000);
    canceledSession.stop("test cancel");
    const int atCancel = canceledTransport.dataCount.load();
    QThread::msleep(100);
    check("cancel stops data pumping with at most one frame already queued",
          cancelStarted && canceledTransport.dataCount.load() <= atCancel + 1 && !canceledSession.active());
    canceledTransport.shutdown();

    Device mainLostEnd;
    mainLostEnd.image = "x";
    mainLostEnd.dropEnd = true;
    ControllerOtaSession mainLostSession([&](quint32 id, const QByteArray &data, ControllerOtaSession::Completion done) {
        return mainLostEnd.send(id, data, done);
    });
    mainLostEnd.session = &mainLostSession;
    bool mainLostFinished = false, mainLostAccepted = true;
    QString mainLostMessage, mainLostTrace;
    QObject::connect(&mainLostSession, &ControllerOtaSession::traceLine,
                     [&](const QString &line) { mainLostTrace += line + '\n'; });
    QObject::connect(&mainLostSession, &ControllerOtaSession::transferFinished,
                     [&](bool accepted, const QString &message) {
        mainLostFinished = true; mainLostAccepted = accepted; mainLostMessage = message;
    });
    mainLostSession.start(ControllerOtaProtocol::MainController, mainLostEnd.image, "v1", &gapError);
    check("missing main END ACK times out without claiming success",
          waitUntil([&] { return mainLostFinished; }, 26000) && !mainLostAccepted &&
          mainLostEnd.ends == 1 && mainLostMessage.contains("未收到结束应答"));
    mainLostSession.observeCanFrame(0x7F0, QByteArray(1, char(0)));
    check("late response after END timeout is recorded but cannot turn failure into success",
          mainLostTrace.contains("late response") && !mainLostAccepted);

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
    check("lost END ACK reports possible sub distribution", waitUntil([&] { return lostFinished; }, 26000) &&
          lostEnd.ends == 1 && lostMessage.contains("可能已开始分发") && lostSession.distributionPending() && QFile::exists(lostMarker));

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
    check("device rejection terminates session", waitUntil([&finished] { return finished; }, 3500) && !accepted);
    check("immediate restart after an aborted session is refused",
          !session.start(ControllerOtaProtocol::MainController, "x", "v1", &error) && error.contains("6 秒"));

    ControllerOtaSession::Completion savedCompletion;
    ControllerOtaSession *deleted = new ControllerOtaSession(
        [&savedCompletion](quint32, const QByteArray &, ControllerOtaSession::Completion done) {
            savedCompletion = done; return true;
        });
    deleted->start(ControllerOtaProtocol::SubControllers, "x", "v1", &error);
    deleted->receive(0x7F0, QByteArray::fromHex("25"));
    deleted->receive(0x7F0, QByteArray::fromHex("25"));
    check("deletion test saves a pending send callback", bool(savedCompletion));
    delete deleted;
    std::thread worker([savedCompletion] { savedCompletion(true); });
    worker.join();
    QCoreApplication::processEvents();
    check("late completion after session destruction is ignored", true);

    return failures ? 1 : 0;
}
