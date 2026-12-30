// 模块说明：控制器 OTA 发送队列、应答、超时重试和分控分发状态管理。
#include "language.h"
#include "controllerotasession.h"
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QSaveFile>
#include <mutex>

// The sender may complete on its worker thread while the UI destroys the
// session. Guard scheduling against destruction; Qt discards queued calls
// whose receiver was destroyed before delivery.
struct ControllerOtaSession::CompletionDispatch {
    std::mutex mutex;
    ControllerOtaSession *receiver = nullptr;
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
    updateRetryKey();
    emit progressChanged(0, m_protocol.totalBytes());
    sendFrames(frames);
    return true;
}

// 停止定时器和待发送帧，并报告传输终止原因。
void ControllerOtaSession::stop(const QString &reason)
{
    if (!m_active) return;
    m_timer.stop(); m_active = false; m_sending = false; ++m_generation;
    m_lastAbort.restart();
    m_frames.clear(); m_bufferedResponses.clear();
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
    sendNext();
}

// 将一帧交给异步 CAN 发送器，完成回调切回对象线程。
void ControllerOtaSession::sendNext()
{
    if (!m_active || !m_sending || m_frameIndex >= m_frames.size()) return;
    const auto frame = m_frames[m_frameIndex];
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
    if (!sent) { stop(Language::text("CAN 发送失败，升级已中止")); return; }
    if (++m_frameIndex < m_frames.size()) {
        m_timer.start(1000);
        sendNext();
        return;
    }
    m_timer.stop(); m_sending = false; m_frames.clear();
    const auto buffered = m_bufferedResponses;
    m_bufferedResponses.clear();
    for (const QByteArray &data : buffered) {
        if (!m_active) break;
        receive(0x7F0, data);
    }
    if (m_active && !m_sending && !m_timer.isActive()) startWait();
}

// 接收升级应答、更新确认进度并推进协议状态。
void ControllerOtaSession::receive(quint32 id, const QByteArray &data)
{
    if (!m_active || id != 0x7F0 || data.size() != 8) return;
    if (m_sending) {
        if (m_bufferedResponses.size() >= 32) { stop(Language::text("升级应答过多，已中止")); return; }
        m_bufferedResponses.append(data); return;
    }
    const auto previous = m_protocol.state();
    const int previousOffset = m_protocol.bytesAcknowledged();
    QVector<ControllerOtaProtocol::Frame> frames;
    QString error;
    if (!m_protocol.accept(id, data, &frames, &error)) { stop(error); return; }
    if (previous == m_protocol.state() && previousOffset == m_protocol.bytesAcknowledged()) return;
    m_timer.stop();
    updateRetryKey();
    if (previousOffset != m_protocol.bytesAcknowledged())
        emit progressChanged(m_protocol.bytesAcknowledged(), m_protocol.totalBytes());
    if (m_protocol.state() == ControllerOtaProtocol::Transferred) {
        m_active = false; ++m_generation;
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
    case ControllerOtaProtocol::AwaitVersion: return 10000;
    case ControllerOtaProtocol::AwaitProgress: return 2000;
    case ControllerOtaProtocol::AwaitEnd: return 5000;
    default: return 1000;
    }
}

// 将内部协议阶段转换成界面提示。
QString ControllerOtaSession::phaseName() const
{
    switch (m_protocol.state()) {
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
    if (m_sending) { stop(Language::text("CAN 发送超时，升级已中止")); return; }
    if (m_protocol.state() == ControllerOtaProtocol::AwaitVersion || m_retryCount >= 1) {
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
