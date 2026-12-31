// 控制器 OTA 报文和状态机：按工程师提供的 CAN 脚本实现。
#include "language.h"
#include "controllerotaprotocol.h"
#include <QCryptographicHash>

namespace {
const int kBatchBytes = 64 * 8;
// 脚本首批序号为 2，设备对序号回绕的处理尚未确认。
const int kMaximumImageBytes = 254 * kBatchBytes;
quint8 byte(const QByteArray &data, int at) { return quint8(data.at(at)); }
void putLe(QByteArray &data, int at, quint32 value, int count)
{
    for (int i = 0; i < count; ++i) data[at + i] = char(value >> (8 * i));
}
quint32 getLe(const QByteArray &data, int at, int count)
{
    quint32 result = 0;
    for (int i = 0; i < count; ++i) result |= quint32(byte(data, at + i)) << (8 * i);
    return result;
}
}

bool ControllerOtaProtocol::fail(const QString &message, QString *error)
{
    m_state = Failed;
    if (error) *error = message;
    return false;
}

bool ControllerOtaProtocol::start(Target target, const QByteArray &image, const QByteArray &version,
                                  QVector<Frame> *out, QString *error)
{
    if (!out) return fail(Language::text("缺少输出帧"), error);
    out->clear();
    if (m_state != Idle) return fail(Language::text("升级会话已经启动"), error);
    if (target != MainController && target != SubControllers) return fail(Language::text("无效升级目标"), error);
    if (image.isEmpty() || image.size() > kMaximumImageBytes)
        return fail(Language::text("镜像为空或超过当前协议可确认的批次数上限"), error);
    if (version.isEmpty() || version.size() > 17)
        return fail(Language::text("固件版本标识长度不符合协议要求"), error);
    for (char c : version)
        if (quint8(c) < 0x20 || quint8(c) > 0x7E) return fail(Language::text("版本包含非 ASCII 字符"), error);
    m_target = target;
    m_image = image;
    m_wireImage = image;
    if (image.size() % 8) m_wireImage.append(QByteArray(8 - image.size() % 8, char(0xFF)));
    m_version = version.leftJustified(21, '\0');
    // MD5 针对未填充的原始固件；它用于完整性检查，不能作为签名认证。
    m_digest = QCryptographicHash::hash(image, QCryptographicHash::Md5);
    m_offset = 0; m_batchSequence = 2; m_batchBytes = 0;
    m_gapRetries = 0; m_batchRetries = 0;
    // 两种目标使用相同的引导流程，只有触发标识不同。
    m_state = AwaitBootloaderProbe;
    if (error) error->clear();
    return true;
}

bool ControllerOtaProtocol::triggerAfterProbe(QVector<Frame> *out, QString *error)
{
    if (!out) return fail(Language::text("缺少输出帧"), error);
    out->clear();
    if (m_state != AwaitBootloaderProbe)
        return fail(Language::text("当前阶段不能请求设备升级"), error);
    out->append(makeTrigger());
    *out += makeVersionFrames();
    m_state = AwaitBootloader;
    if (error) error->clear();
    return true;
}

ControllerOtaProtocol::Frame ControllerOtaProtocol::makeTrigger() const
{
    QByteArray frame(8, '\0');
    frame[0] = 0x01;
    frame[1] = 0x53;
    frame[2] = m_target == MainController ? 0x56 : 0x55;
    putLe(frame, 3, quint32(m_image.size()), 4);
    return Frame{0x700u, frame};
}

QVector<ControllerOtaProtocol::Frame> ControllerOtaProtocol::makeVersionFrames() const
{
    QVector<Frame> frames;
    for (int index = 0; index < 3; ++index) {
        QByteArray frame(8, '\0');
        frame[0] = 0x06; frame[1] = char(index + 1);
        frame.replace(2, 6, m_version.mid(index * 6, 6));
        frames.append(Frame{0x700, frame});
    }
    return frames;
}

QVector<ControllerOtaProtocol::Frame> ControllerOtaProtocol::makeDigestFrames() const
{
    return {Frame{0x700, QByteArray::fromHex("0201") + m_digest.left(6)},
                Frame{0x700, QByteArray::fromHex("0202") + m_digest.mid(6, 6)},
                Frame{0x700, QByteArray::fromHex("0203") + m_digest.mid(12, 4)}};
}

ControllerOtaProtocol::Frame ControllerOtaProtocol::makeHeader() const
{
    QByteArray frame;
    frame.append(char(0x07)); frame.append(char(m_batchSequence));
    frame.append(char(1)); frame.append(char(m_batchBytes / 8));
    return Frame{0x700u, frame};
}

ControllerOtaProtocol::Frame ControllerOtaProtocol::makeEnd() const
{
    return Frame{0x700, QByteArray::fromHex("0300000000")};
}

QVector<ControllerOtaProtocol::Frame> ControllerOtaProtocol::makeDataFrames() const
{
    QVector<Frame> frames;
    for (int pos = 0; pos < m_batchBytes; pos += 8)
        frames.append(Frame{quint32(0x710 + pos / 8),
                            m_wireImage.mid(m_offset + pos, 8)});
    return frames;
}

bool ControllerOtaProtocol::accept(quint32 id, const QByteArray &data, QVector<Frame> *out, QString *error)
{
    if (!out) return fail(Language::text("缺少输出帧"), error);
    out->clear();
    if (id != responseId() || data.isEmpty() || data.size() > 8) return true;
    return acceptResponse(data, out, error);
}

// 脚本仅按 Data0 区分 ACK/NACK；应答没有可靠的命令关联信息。
bool ControllerOtaProtocol::acceptResponse(const QByteArray &data, QVector<Frame> *out, QString *error)
{
    const quint8 type = byte(data, 0);
    if (type == 0x01) {
        if (data.size() < 3) return fail(Language::text("升级收到不完整的拒绝应答"), error);
        const quint8 reason = byte(data, 2);
        if (m_state == AwaitProgress && reason == 0x08) {
            if (data.size() < 7 || ++m_gapRetries > 6)
                return fail(Language::text("升级缺帧重传失败"), error);
            const quint32 mask = getLe(data, 3, 4);
            const QVector<Frame> frames = makeDataFrames();
            if (!mask) return fail(Language::text("升级缺帧列表为空"), error);
            for (int index = 0; index < 32; ++index) {
                if (!(mask & (quint32(1) << index))) continue;
                if (index >= frames.size()) return fail(Language::text("升级缺帧序号超出本批范围"), error);
                out->append(frames[index]);
            }
            return true;
        }
        if (m_state == AwaitHeader || m_state == AwaitProgress) return retry(out, error);
        if (m_state == AwaitVersion && reason == 0x05)
            return fail(Language::text("设备拒绝固件版本，请核对设备当前版本和升级文件"), error);
        return fail(Language::text("设备拒绝升级，状态 0x%1").arg(reason, 2, 16, QLatin1Char('0')), error);
    }
    if (m_state == AwaitProgress) {
        if (type != 0x23) return true;
        if (data.size() < 8) return fail(Language::text("升级进度报文不完整"), error);
        const quint32 written = getLe(data, 1, 4), total = getLe(data, 5, 3);
        const quint32 wireEnd = quint32(m_offset + m_batchBytes);
        const quint32 actualEnd = qMin(wireEnd, quint32(m_image.size()));
        if (total != quint32(m_image.size()) || (written != actualEnd && written != wireEnd))
            return fail(Language::text("进度报文的文件长度或已写入字节数不匹配"), error);
        m_offset = int(actualEnd);
        m_batchRetries = 0; m_gapRetries = 0;
        if (m_offset == m_image.size()) {
            out->append(makeEnd());
            m_state = AwaitEnd;
        } else {
            ++m_batchSequence;
            m_batchBytes = qMin(kBatchBytes, m_wireImage.size() - m_offset);
            out->append(makeHeader()); m_state = AwaitHeader;
        }
        if (error) error->clear();
        return true;
    }
    if (m_state == AwaitBootloaderProbe && (type == 0x00 || type == 0x25)) {
        // 原脚本检测到引导程序后还会等待下一次应答，再发送 START。
        m_state = AwaitBootloader;
        if (error) error->clear();
        return true;
    }
    if (m_state == AwaitBootloader && (type == 0x00 || type == 0x25)) {
        out->append(makeTrigger()); m_state = AwaitStart;
        if (error) error->clear();
        return true;
    }
    if (type != 0x00) return true;
    switch (m_state) {
    case AwaitTrigger: *out = makeVersionFrames(); m_state = AwaitVersion; break;
    case AwaitVersion: *out = makeDigestFrames(); m_state = AwaitDigest; break;
    case AwaitStart: *out = makeDigestFrames(); m_state = AwaitDigest; break;
    case AwaitDigest:
        m_batchBytes = qMin(kBatchBytes, m_wireImage.size());
        out->append(makeHeader()); m_state = AwaitHeader; break;
    case AwaitHeader: *out = makeDataFrames(); m_state = AwaitProgress; break;
    case AwaitEnd: m_state = Transferred; break;
    default: return true;
    }
    if (error) error->clear();
    return true;
}

bool ControllerOtaProtocol::retry(QVector<Frame> *out, QString *error)
{
    if (!out) return fail(Language::text("缺少输出帧"), error);
    out->clear();
    if (m_state == AwaitHeader || m_state == AwaitProgress) {
        if (m_batchRetries >= 3) return fail(Language::text("固件批次多次重试失败"), error);
        ++m_batchRetries; m_gapRetries = 0;
    }
    switch (m_state) {
    case AwaitTrigger: out->append(makeTrigger()); break;
    case AwaitDigest: *out = makeDigestFrames(); break;
    case AwaitHeader: out->append(makeHeader()); break;
    case AwaitProgress: out->append(makeHeader()); m_state = AwaitHeader; break;
    default: return fail(Language::text("当前阶段不能重试"), error);
    }
    if (error) error->clear();
    return true;
}
