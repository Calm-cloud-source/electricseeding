// 模块说明：控制器 OTA 发送队列、应答、超时重试和分控分发状态管理。
#include "language.h"
#include "controllerotasession.h"
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QSaveFile>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

// The sender may complete on its worker thread while the UI destroys the
// session. Guard scheduling against destruction; Qt discards queued calls
// whose receiver was destroyed before delivery.
struct ControllerOtaSession::CompletionDispatch {
    std::mutex mutex;
    ControllerOtaSession *receiver = nullptr;
};

// 控制器数据帧在发送完成回调中排队下一帧，不再逐帧等待界面线程。
// 任何时刻最多有一帧交给 CAN 发送队列，保留脚本的 1 ms 帧间隔。
// 每 8 帧回到界面线程，以处理车辆运动、取消等安全事件。
struct ControllerOtaSession::DataPump : std::enable_shared_from_this<DataPump> {
    Sender sender;
    QVector<ControllerOtaProtocol::Frame> frames;
    std::weak_ptr<CompletionDispatch> dispatch;
    quint64 generation = 0;
    std::recursive_mutex mutex;
    bool running = true;
    bool paceAfterLast = false;
    int index = 0;
    qint64 totalMicros = 0;
    qint64 maxMicros = 0;
    std::atomic<qint64> lastProgressMs{0};

    static qint64 nowMs() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    void cancel() {
        std::lock_guard<std::recursive_mutex> lock(mutex);
        running = false;
    }

    void finish(bool sent) {
        if (!running) return;
        running = false;
        const auto receiverDispatch = dispatch.lock();
        if (!receiverDispatch) return;
        std::lock_guard<std::mutex> lock(receiverDispatch->mutex);
        ControllerOtaSession *receiver = receiverDispatch->receiver;
        if (!receiver) return;
        const quint64 token = generation;
        const int count = index;
        const qint64 total = totalMicros, maximum = maxMicros;
        QMetaObject::invokeMethod(receiver, [receiver, token, sent, count, total, maximum] {
            receiver->onDataPumpFinished(token, sent, count, total, maximum);
        }, Qt::QueuedConnection);
    }

    void sendNext() {
        std::lock_guard<std::recursive_mutex> lock(mutex);
        if (!running) return;
        if (index >= frames.size()) { finish(true); return; }
        const auto frame = frames[index];
        const auto started = std::chrono::steady_clock::now();
        const auto self = shared_from_this();
        const bool queued = sender(frame.id, frame.data, [self, started](bool sent) {
            std::lock_guard<std::recursive_mutex> guard(self->mutex);
            if (!self->running) return;
            const qint64 elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - started).count();
            self->totalMicros += elapsed;
            self->maxMicros = qMax(self->maxMicros, elapsed);
            self->lastProgressMs.store(nowMs());
            if (!sent) { self->finish(false); return; }
            ++self->index;
            if (self->index < self->frames.size() || self->paceAfterLast)
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            self->sendNext();
        });
        if (!queued) finish(false);
    }
};

// 绑定发送器和超时计时器，并恢复未确认的分控分发标记。
ControllerOtaSession::ControllerOtaSession(Sender sender, QObject *parent,
                                           const QString &distributionMarkerPath)
    : QObject(parent), m_dispatch(new CompletionDispatch), m_sender(std::move(sender)),
      m_distributionMarkerPath(distributionMarkerPath),
      m_distributionPending(!distributionMarkerPath.isEmpty() && QFileInfo::exists(distributionMarkerPath))
{
    m_dispatch->receiver = this;
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &ControllerOtaSession::onTimeout);
    m_responseTraceFlushTimer.setSingleShot(true);
    connect(&m_responseTraceFlushTimer, &QTimer::timeout, this, &ControllerOtaSession::flushResponseTrace);
}

// 发送分控升级结束指令前持久化分发未确认状态。
bool ControllerOtaSession::markDistributionPending(QString *error)
{
    // Persist before END can reach the main controller, so a crash or lost ACK
    // does not make a new OTA appear safe while SUB distribution may be active.
    if (!m_distributionMarkerPath.isEmpty()) {
        QSaveFile file(m_distributionMarkerPath);
        if (!file.open(QIODevice::WriteOnly) || file.write("pending\n") != 8 || !file.commit()) {
            if (error) *error = Language::text("无法保存分控分发状态，未发送结束指令：") + file.errorString();
            return false;
        }
    }
    m_distributionPending = true;
    if (error) error->clear();
    return true;
}

// 在外部确认分发已停止后清除标记；传输中不能清除。
bool ControllerOtaSession::confirmDistributionStopped(QString *error)
{
    if (m_active) {
        if (error) *error = Language::text("升级传输仍在进行");
        return false;
    }
    if (!m_distributionMarkerPath.isEmpty() && QFileInfo::exists(m_distributionMarkerPath) &&
        !QFile::remove(m_distributionMarkerPath)) {
        if (error) *error = Language::text("无法清除分控分发状态，请检查存储权限。");
        return false;
    }
    m_distributionPending = false;
    if (error) error->clear();
    return true;
}

ControllerOtaSession::~ControllerOtaSession()
{
    if (m_dataPump) m_dataPump->cancel();
    std::lock_guard<std::mutex> lock(m_dispatch->mutex);
    m_dispatch->receiver = nullptr;
}

// 检查会话和设备分发状态，创建一次独立的升级传输。
bool ControllerOtaSession::start(ControllerOtaProtocol::Target target, const QByteArray &image,
                                 const QByteArray &version, QString *error)
{
    if (m_active || !m_sender) {
        if (error) *error = m_active ? Language::text("已有固件升级正在进行") : Language::text("CAN 发送器不可用");
        return false;
    }
    if (m_distributionPending) {
        if (error) *error = Language::text("上次分控分发状态未确认，请先核实分发已停止。");
        return false;
    }
    // A timed-out device may still consider its previous session active.
    if (m_lastAbort.isValid() && m_lastAbort.elapsed() < 6000) {
        if (error) *error = Language::text("请等待主控退出上次升级会话后重试（至少 6 秒）");
        return false;
    }
    m_protocol = ControllerOtaProtocol();
    QVector<ControllerOtaProtocol::Frame> frames;
    if (!m_protocol.start(target, image, version, &frames, error)) return false;
    m_target = target;
    ++m_generation;
    m_active = true; m_sending = false; m_retryKey = -1; m_retryOffset = -1;
    m_bufferedResponses.clear();
    m_endTraceTimer.invalidate(); m_endTrace.clear(); m_endSubmitted = false;
    m_responseTraceFlushTimer.stop(); m_responseTrace.clear();
    m_lateEndTraceCount = 0;
    m_dataFramesSent = 0; m_dataTotalMicros = 0; m_dataMaxMicros = 0;
    emit traceLine(QStringLiteral("CONTROLLER_OTA start target=%1 bytes=%2")
                   .arg(target == ControllerOtaProtocol::MainController ? "main" : "sub")
                   .arg(image.size()));
    updateRetryKey();
    emit progressChanged(0, m_protocol.totalBytes());
    if (frames.isEmpty()) startWait(); else sendFrames(frames);
    return true;
}

// 停止定时器和待发送帧，并报告传输终止原因。
void ControllerOtaSession::stop(const QString &reason)
{
    if (!m_active) return;
    if (m_dataPump) { m_dataPump->cancel(); m_dataPump.reset(); }
    m_timer.stop(); m_active = false; m_sending = false; ++m_generation;
    m_lastAbort.restart();
    m_frames.clear(); m_bufferedResponses.clear();
    flushResponseTrace();
    flushEndTrace();
    emit traceLine(QStringLiteral("CONTROLLER_OTA stopped reason=%1 data_frames=%2 submit_callback_avg_us=%3 max_us=%4")
                   .arg(reason).arg(m_dataFramesSent)
                   .arg(m_dataFramesSent ? m_dataTotalMicros / m_dataFramesSent : 0).arg(m_dataMaxMicros));
    emit transferFinished(false, reason);
}

// 串行发送本阶段报文，并限制相邻发送之间的等待时间。
void ControllerOtaSession::sendFrames(const QVector<ControllerOtaProtocol::Frame> &frames)
{
    if (!m_active || frames.isEmpty()) return;
    m_frames = frames; m_frameIndex = 0; m_sending = true;
    emit statusChanged(phaseName());
    if (!m_active) return;
    // Limit silence between sends, not the duration of the entire batch.
    m_timer.start(1000);
    if (frames.first().id >= 0x710 && frames.first().id < 0x750) {
        startDataPump();
        return;
    }
    int initialDelay = 0;
    if (frames.first().id == 0x700 && frames.first().data == QByteArray::fromHex("0300000000"))
        initialDelay = 500;
    const quint64 generation = m_generation;
    if (initialDelay) QTimer::singleShot(initialDelay, this, [this, generation] {
        if (m_active && m_sending && generation == m_generation) sendNext();
    });
    else sendNext();
}

void ControllerOtaSession::startDataPump()
{
    if (!m_active || !m_sending || m_frameIndex >= m_frames.size()) return;
    m_timer.start(1000);
    m_dataPump = std::make_shared<DataPump>();
    m_dataPump->sender = m_sender;
    m_dataPump->frames = m_frames.mid(m_frameIndex, 8);
    m_dataPump->paceAfterLast = m_frameIndex + m_dataPump->frames.size() < m_frames.size();
    m_dataPump->dispatch = m_dispatch;
    m_dataPump->generation = m_generation;
    m_dataPump->lastProgressMs.store(DataPump::nowMs());
    m_dataPump->sendNext();
}

// 将一帧交给异步 CAN 发送器，完成回调切回对象线程。
void ControllerOtaSession::sendNext()
{
    if (!m_active || !m_sending || m_frameIndex >= m_frames.size()) return;
    const auto frame = m_frames[m_frameIndex];
    if (m_protocol.state() == ControllerOtaProtocol::AwaitEnd) {
        m_endSubmitted = true;
        addEndTrace(QStringLiteral("TX enqueue attempt id=0x%1 dlc=%2 data=%3")
                    .arg(frame.id, 3, 16, QLatin1Char('0')).arg(frame.data.size())
                    .arg(QString::fromLatin1(frame.data.toHex(' '))));
    }
    const quint64 generation = m_generation;
    std::weak_ptr<CompletionDispatch> weak = m_dispatch;
    const bool queued = m_sender(frame.id, frame.data, [weak, generation](bool sent) {
        const auto dispatch = weak.lock();
        if (!dispatch) return;
        std::lock_guard<std::mutex> lock(dispatch->mutex);
        ControllerOtaSession *receiver = dispatch->receiver;
        if (!receiver) return;
        QMetaObject::invokeMethod(receiver, [receiver, generation, sent] {
            receiver->onSent(generation, sent);
        }, Qt::QueuedConnection);
    });
    if (!queued) stop(Language::text("CAN 通道未打开或发送队列不可用"));
}

// 处理发送结果，继续下一帧或处理发送期间缓存的应答。
void ControllerOtaSession::onSent(quint64 generation, bool sent)
{
    if (!m_active || !m_sending || generation != m_generation) return;
    if (m_protocol.state() == ControllerOtaProtocol::AwaitEnd)
        addEndTrace(QStringLiteral("TX transport callback sent=%1 (not bus delivery)").arg(sent));
    if (!sent) { stop(Language::text("CAN 发送失败，升级已中止")); return; }
    if (++m_frameIndex < m_frames.size()) {
        m_timer.start(1000);
        const quint32 nextId = m_frames[m_frameIndex].id;
        int delay = 0;
        if (nextId == 0x700 &&
            !m_frames[m_frameIndex].data.isEmpty() && quint8(m_frames[m_frameIndex].data[0]) == 0x06)
            delay = 50;
        else if ((nextId >= 0x710 && nextId < 0x750) ||
                 (nextId == 0x700 &&
                  !m_frames[m_frameIndex].data.isEmpty() && quint8(m_frames[m_frameIndex].data[0]) == 0x02))
            delay = 1;
        if (delay) QTimer::singleShot(delay, this, [this, generation] {
            if (m_active && m_sending && generation == m_generation) sendNext();
        });
        else sendNext();
        return;
    }
    // 工程师脚本在最后一帧版本之后仍等待 50 ms，再读取引导程序应答。
    if (m_protocol.state() == ControllerOtaProtocol::AwaitBootloader) {
        QTimer::singleShot(50, this, [this, generation] { finishSending(generation); });
        return;
    }
    finishSending(generation);
}

void ControllerOtaSession::onDataPumpFinished(quint64 generation, bool sent, int frames,
                                              qint64 totalMicros, qint64 maxMicros)
{
    if (!m_active || !m_sending || generation != m_generation || !m_dataPump) return;
    m_dataPump.reset();
    m_dataFramesSent += frames;
    m_dataTotalMicros += totalMicros;
    m_dataMaxMicros = qMax(m_dataMaxMicros, maxMicros);
    if (!sent) { stop(Language::text("CAN 发送失败，升级已中止")); return; }
    m_frameIndex += frames;
    if (m_frameIndex < m_frames.size()) { startDataPump(); return; }
    finishSending(generation);
}

void ControllerOtaSession::finishSending(quint64 generation)
{
    if (!m_active || !m_sending || generation != m_generation) return;
    m_timer.stop(); m_sending = false; m_frames.clear();
    const auto buffered = m_bufferedResponses;
    m_bufferedResponses.clear();
    for (const QByteArray &data : buffered) {
        if (!m_active) break;
        receive(m_protocol.responseId(), data);
        // Any remaining buffered replies belong to the previous send phase.
        if (m_sending) break;
    }
    if (m_active && !m_sending && !m_timer.isActive()) startWait();
}

void ControllerOtaSession::addEndTrace(const QString &message)
{
    if (!m_endTraceTimer.isValid()) return;
    // 保留最早 5 条和最近 507 条，避免繁忙总线无限占用内存。
    if (m_endTrace.size() >= 512) m_endTrace.removeAt(5);
    m_endTrace.append(QStringLiteral("+%1ms %2").arg(m_endTraceTimer.elapsed()).arg(message));
}

void ControllerOtaSession::flushEndTrace()
{
    if (m_endTrace.isEmpty()) return;
    emit traceLine(QStringLiteral("CONTROLLER_OTA END TRACE (APP accepted standard data frames only):\n%1")
                   .arg(m_endTrace.join(QLatin1Char('\n'))));
    m_endTrace.clear();
}

void ControllerOtaSession::flushResponseTrace()
{
    m_responseTraceFlushTimer.stop();
    if (m_responseTrace.isEmpty()) return;
    const QString messages = m_responseTrace.join(QLatin1Char('\n'));
    m_responseTrace.clear();
    emit responseTraceBatch(messages);
    // 小批量写日志，避免逐帧同步刷盘拖慢 CAN 传输。
    emit traceLine(QStringLiteral("CONTROLLER_OTA %1 PROGRESS:\n%2")
                   .arg(m_target == ControllerOtaProtocol::MainController ? "MAIN" : "SUB", messages));
}

void ControllerOtaSession::observeCanFrame(quint32 id, const QByteArray &data)
{
    if (m_active && id == m_protocol.responseId() &&
        data.size() == 8 && quint8(data[0]) == 0x23) {
        quint32 written = 0, total = 0;
        for (int i = 0; i < 4; ++i) written |= quint32(quint8(data[1 + i])) << (8 * i);
        for (int i = 0; i < 3; ++i) total |= quint32(quint8(data[5 + i])) << (8 * i);
        m_responseTrace.append(QStringLiteral("Data reported: %1/%2 bytes").arg(written).arg(total));
        if (m_responseTrace.size() >= 16) flushResponseTrace();
        else if (!m_responseTraceFlushTimer.isActive()) m_responseTraceFlushTimer.start(500);
    }
    if (!m_endTraceTimer.isValid()) return;
    const QString frame = QStringLiteral("RX id=0x%1 dlc=%2 data=%3")
        .arg(id, 3, 16, QLatin1Char('0')).arg(data.size())
        .arg(QString::fromLatin1(data.toHex(' ')));
    if (m_active && m_protocol.state() == ControllerOtaProtocol::AwaitEnd) {
        addEndTrace(frame);
    } else if (!m_active && id == m_protocol.responseId() &&
               m_endTraceTimer.elapsed() <= 60000 && m_lateEndTraceCount++ < 10) {
        emit traceLine(QStringLiteral("CONTROLLER_OTA late response +%1ms %2")
                       .arg(m_endTraceTimer.elapsed()).arg(frame));
    }
}

// 接收升级应答、更新确认进度并推进协议状态。
void ControllerOtaSession::receive(quint32 id, const QByteArray &data)
{
    if (!m_active || id != m_protocol.responseId() || data.isEmpty() || data.size() > 8) return;
    if (m_protocol.state() == ControllerOtaProtocol::AwaitEnd && !m_endSubmitted) {
        addEndTrace(QStringLiteral("ignored response before END was queued"));
        return;
    }
    if (m_sending) {
        if (m_bufferedResponses.size() >= 32) { stop(Language::text("升级应答过多，已中止")); return; }
        m_bufferedResponses.append(data); return;
    }
    const auto previous = m_protocol.state();
    const int previousOffset = m_protocol.bytesAcknowledged();
    QVector<ControllerOtaProtocol::Frame> frames;
    QString error;
    if (!m_protocol.accept(id, data, &frames, &error)) { stop(error); return; }
    if (previous == m_protocol.state() && previousOffset == m_protocol.bytesAcknowledged() && frames.isEmpty()) return;
    m_timer.stop();
    updateRetryKey();
    if (previousOffset != m_protocol.bytesAcknowledged())
        emit progressChanged(m_protocol.bytesAcknowledged(), m_protocol.totalBytes());
    if (m_protocol.state() == ControllerOtaProtocol::Transferred) {
        m_active = false; ++m_generation;
        flushResponseTrace();
        flushEndTrace();
        emit traceLine(QStringLiteral("CONTROLLER_OTA transfer accepted data_frames=%1 submit_callback_avg_us=%2 max_us=%3")
                       .arg(m_dataFramesSent).arg(m_dataFramesSent ? m_dataTotalMicros / m_dataFramesSent : 0)
                       .arg(m_dataMaxMicros));
        emit transferFinished(true, Language::text("固件传输完成；设备安装或分发结果仍需确认"));
        return;
    }
    // 分控传输结束指令发出前先保存标记；传输结束不等于分发或安装完成。
    if (m_target == ControllerOtaProtocol::SubControllers &&
        previous == ControllerOtaProtocol::AwaitProgress &&
        m_protocol.state() == ControllerOtaProtocol::AwaitEnd &&
        !markDistributionPending(&error)) {
        stop(error);
        return;
    }
    if (previous == ControllerOtaProtocol::AwaitProgress &&
        m_protocol.state() == ControllerOtaProtocol::AwaitEnd) {
        m_endTraceTimer.start();
        m_endTrace.clear();
        m_endSubmitted = false;
        addEndTrace(QStringLiteral("final progress accepted; preparing END"));
    }
    if (!frames.isEmpty()) sendFrames(frames); else startWait();
}

// 阶段或已确认偏移变化后，重新计算该阶段的重试次数。
void ControllerOtaSession::updateRetryKey()
{
    const auto state = m_protocol.state();
    const int key = (state == ControllerOtaProtocol::AwaitHeader || state == ControllerOtaProtocol::AwaitProgress)
        ? int(ControllerOtaProtocol::AwaitHeader) : int(state);
    const int offset = m_protocol.bytesAcknowledged();
    if (key != m_retryKey || offset != m_retryOffset) {
        m_retryKey = key; m_retryOffset = offset; m_retryCount = 0;
    }
}

// 启动当前协议阶段的应答等待计时。
void ControllerOtaSession::startWait()
{
    emit statusChanged(phaseName());
    m_timer.start(waitMs());
}

// 按阶段选择等待时间；设备擦除和结束校验需要更长时间。
int ControllerOtaSession::waitMs() const
{
    switch (m_protocol.state()) {
    case ControllerOtaProtocol::AwaitBootloaderProbe: return 1500;
    case ControllerOtaProtocol::AwaitBootloader: return 20000;
    case ControllerOtaProtocol::AwaitStart:
    case ControllerOtaProtocol::AwaitTrigger:
    case ControllerOtaProtocol::AwaitVersion:
    case ControllerOtaProtocol::AwaitDigest: return 6000;
    case ControllerOtaProtocol::AwaitEnd: return 20000;
    default: return 1000;
    }
}

// 将内部协议阶段转换成界面提示。
QString ControllerOtaSession::phaseName() const
{
    switch (m_protocol.state()) {
    case ControllerOtaProtocol::AwaitBootloaderProbe: return Language::text("正在检测主控升级模式");
    case ControllerOtaProtocol::AwaitBootloader: return Language::text("等待主控进入升级模式");
    case ControllerOtaProtocol::AwaitStart: return Language::text("正在发送开始指令，等待设备擦除");
    case ControllerOtaProtocol::AwaitTrigger: return Language::text("正在请求设备进入升级");
    case ControllerOtaProtocol::AwaitVersion: return Language::text("正在提交版本，等待设备擦除");
    case ControllerOtaProtocol::AwaitDigest: return Language::text("正在提交固件校验值");
    case ControllerOtaProtocol::AwaitHeader: return Language::text("正在准备固件数据批次");
    case ControllerOtaProtocol::AwaitProgress: return Language::text("正在传输固件数据");
    case ControllerOtaProtocol::AwaitEnd: return Language::text("正在等待设备校验固件");
    default: return Language::text("等待设备");
    }
}

// 发送或应答超时后按阶段重试或终止，并提示需要核实设备状态。
void ControllerOtaSession::onTimeout()
{
    if (!m_active) return;
    if (m_sending) {
        if (m_dataPump && DataPump::nowMs() - m_dataPump->lastProgressMs.load() < 1000) {
            m_timer.start(1000);
            return;
        }
        stop(Language::text("CAN 发送超时，升级已中止")); return;
    }
    if (m_protocol.state() == ControllerOtaProtocol::AwaitBootloaderProbe) {
        QVector<ControllerOtaProtocol::Frame> frames;
        QString error;
        if (!m_protocol.triggerAfterProbe(&frames, &error)) { stop(error); return; }
        updateRetryKey();
        sendFrames(frames);
        return;
    }
    const bool batch = m_protocol.state() == ControllerOtaProtocol::AwaitHeader ||
                       m_protocol.state() == ControllerOtaProtocol::AwaitProgress;
    const int retryLimit = batch ? 3 : 1;
    if (!batch ||
        m_protocol.state() == ControllerOtaProtocol::AwaitVersion ||
        (m_protocol.state() == ControllerOtaProtocol::AwaitEnd) ||
        m_retryCount >= retryLimit) {
        if (m_protocol.state() == ControllerOtaProtocol::AwaitEnd) {
            stop(m_target == ControllerOtaProtocol::SubControllers
                 ? Language::text("未收到结束应答；主控可能已开始分发，请先核实各分控状态。")
                 : Language::text("未收到结束应答；主控可能已经重启，请先核实设备和固件版本。"));
            return;
        }
        stop(Language::text("等待设备应答超时：") + phaseName()); return;
    }
    ++m_retryCount;
    QVector<ControllerOtaProtocol::Frame> frames;
    QString error;
    if (!m_protocol.retry(&frames, &error)) { stop(error); return; }
    sendFrames(frames);
}
