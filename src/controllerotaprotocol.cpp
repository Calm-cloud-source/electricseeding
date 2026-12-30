// 模块说明：控制器 CAN OTA 报文编解码及升级协议状态机。
#include "language.h"
#include "controllerotaprotocol.h"
#include <QCryptographicHash>

namespace {
// 命令帧使用 0x700、应答使用 0x7F0，数据帧从 0x710 开始。
const quint32 kCommandId = 0x700;
const quint32 kResponseId = 0x7F0;
const int kBatchBytes = 64 * 8;
// Protocol defines a non-zero one-byte batch number, but not its rollover.
// 批次号回绕规则未确认，因此不发送需要第 256 批的镜像。
const int kMaximumImageBytes = 255 * kBatchBytes;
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

// 记录协议失败状态，并向调用者返回原因。
bool ControllerOtaProtocol::fail(const QString &message, QString *error)
{
    m_state = Failed;
    if (error) *error = message;
    return false;
}

// 校验目标、镜像和版本，初始化升级并生成触发帧。
bool ControllerOtaProtocol::start(Target target, const QByteArray &image, const QByteArray &version,
                                  QVector<Frame> *out, QString *error)
{
    if (!out) return fail(Language::text("缺少输出帧"), error);
    out->clear();
    if (m_state != Idle) return fail(Language::text("升级会话已经启动"), error);
    if (target != MainController && target != SubControllers) return fail(Language::text("无效升级目标"), error);
    if (image.isEmpty() || image.size() > kMaximumImageBytes)
        return fail(Language::text("镜像为空或超过当前协议可确认的批次数上限"), error);
    if (version.isEmpty() || version.size() > 18) return fail(Language::text("版本必须为 1～18 个 ASCII 字符"), error);
    for (char c : version)
        if (quint8(c) < 0x20 || quint8(c) > 0x7E) return fail(Language::text("版本包含非 ASCII 字符"), error);
    m_target = target;
    m_image = image;
    m_version = version.leftJustified(18, '\0');
    // 协议使用 MD5 检查数据完整性，它不能替代固件签名认证。
    m_digest = QCryptographicHash::hash(image, QCryptographicHash::Md5);
    m_offset = 0; m_batch = 1; m_batchSequence = 1; m_batchBytes = 0;
    out->append(makeTrigger());
    m_state = AwaitTrigger;
    if (error) error->clear();
    return true;
}

// 组装升级目标和镜像长度的触发命令。
ControllerOtaProtocol::Frame ControllerOtaProtocol::makeTrigger() const
{
    QByteArray trigger(8, '\0');
    trigger[0] = 0x01; trigger[1] = 0x53;
    trigger[2] = m_target == MainController ? 0x56 : 0x55;
    putLe(trigger, 3, quint32(m_image.size()), 4);
    return Frame{kCommandId, trigger};
}

// 将最多 18 字节版本标识拆成三帧发送。
QVector<ControllerOtaProtocol::Frame> ControllerOtaProtocol::makeVersionFrames() const
{
    QVector<Frame> frames;
    for (int index = 0; index < 3; ++index) {
        QByteArray frame(8, '\0'); frame[0] = 0x06; frame[1] = char(index);
        frame.replace(2, 6, m_version.mid(index * 6, 6));
        frames.append(Frame{kCommandId, frame});
    }
    return frames;
}
// 拆分 MD5 摘要供设备检查传输完整性；该摘要不是签名认证。
QVector<ControllerOtaProtocol::Frame> ControllerOtaProtocol::makeDigestFrames() const
{
    QVector<Frame> frames;
    for (int index = 0; index < 3; ++index) {
        QByteArray frame; frame.append(char(0x02)); frame.append(char(index + 1));
        frame.append(m_digest.mid(index * 6, index < 2 ? 6 : 4));
        frames.append(Frame{kCommandId, frame});
    }
    return frames;
}
// 为当前批次生成批次号、序号和数据帧数。
ControllerOtaProtocol::Frame ControllerOtaProtocol::makeHeader() const
{
    QByteArray frame(8, '\0');
    frame[0] = 0x07; frame[1] = char(m_batchSequence); frame[2] = char(m_batch);
    frame[3] = char((m_batchBytes + 7) / 8);
    return Frame{kCommandId, frame};
}
// 将本批镜像拆成最多 64 帧、每帧最多 8 字节。
QVector<ControllerOtaProtocol::Frame> ControllerOtaProtocol::makeDataFrames() const
{
    QVector<Frame> frames;
    for (int index = 0, pos = 0; pos < m_batchBytes; ++index, pos += 8)
        frames.append(Frame{quint32(0x710 + index), m_image.mid(m_offset + pos, qMin(8, m_batchBytes - pos))});
    return frames;
}

// 按当前阶段匹配设备应答，验证结果并生成下一阶段报文。
bool ControllerOtaProtocol::accept(quint32 id, const QByteArray &data, QVector<Frame> *out, QString *error)
{
    if (!out) return fail(Language::text("缺少输出帧"), error);
    out->clear();
    if (id != kResponseId || data.size() != 8) return true;
    if (m_state == AwaitProgress) {
        if (byte(data, 0) != 0x23) {
            // An error response for this batch can arrive before progress.
            if (byte(data, 1) == 0x07 && byte(data, 2) != 0 &&
                (byte(data, 0) == 0 || byte(data, 0) == m_batchSequence))
                return fail(Language::text("设备中止固件批次，状态 0x%1")
                            .arg(byte(data, 2), 2, 16, QLatin1Char('0')), error);
            return true;
        }
        // 只接受长度和本批结束位置均匹配的进度，避免错误推进。
        const quint32 written = getLe(data, 1, 4), total = getLe(data, 5, 3);
        if (total != quint32(m_image.size()) || written != quint32(m_offset + m_batchBytes))
            return fail(Language::text("进度报文的文件长度或已写入字节数不匹配"), error);
        m_offset = int(written);
        if (m_offset == m_image.size()) {
            out->append(Frame{kCommandId, QByteArray(1, char(0x03))});
            m_state = AwaitEnd;
        } else {
            ++m_batch; ++m_batchSequence;
            m_batchBytes = qMin(kBatchBytes, m_image.size() - m_offset);
            out->append(makeHeader());
            m_state = AwaitHeader;
        }
        return true;
    }
    quint8 expected = 0;
    switch (m_state) {
    case AwaitTrigger: expected = 0x01; break;
    case AwaitVersion: expected = 0x06; break;
    case AwaitDigest: expected = 0x02; break;
    case AwaitHeader: expected = 0x07; break;
    case AwaitEnd: expected = 0x03; break;
    default: return true;
    }
    if (byte(data, 1) != expected) return true;
    if (m_state == AwaitHeader) {
        if (byte(data, 0) != m_batchSequence) return true;
    } else if (byte(data, 0) != 0) return true;
    if (byte(data, 2) != 0)
        return fail(Language::text("设备拒绝升级，命令 0x%1，状态 0x%2")
                    .arg(expected, 2, 16, QLatin1Char('0')).arg(byte(data, 2), 2, 16, QLatin1Char('0')), error);
    switch (m_state) {
    case AwaitTrigger:
        *out = makeVersionFrames(); m_state = AwaitVersion; break;
    case AwaitVersion:
        *out = makeDigestFrames(); m_state = AwaitDigest; break;
    case AwaitDigest:
        m_batchBytes = qMin(kBatchBytes, m_image.size());
        out->append(makeHeader()); m_state = AwaitHeader; break;
    case AwaitHeader:
        if (byte(data, 3) != m_batchSequence || byte(data, 4) != (m_batchBytes + 7) / 8)
            return fail(Language::text("批次应答序号或帧数不匹配"), error);
        *out = makeDataFrames(); m_state = AwaitProgress; break;
    case AwaitEnd:
        m_state = Transferred; break;
    default: break;
    }
    if (error) error->clear();
    return true;
}

// 按当前协议阶段重新生成可重试帧，数据批次从批头重新开始。
bool ControllerOtaProtocol::retry(QVector<Frame> *out, QString *error)
{
    if (!out) return fail(Language::text("缺少输出帧"), error);
    out->clear();
    switch (m_state) {
    case AwaitTrigger: out->append(makeTrigger()); break;
    case AwaitDigest: *out = makeDigestFrames(); break;
    case AwaitHeader: out->append(makeHeader()); break;
    case AwaitProgress:
        // The specification directs the host to restart this batch by header.
        out->append(makeHeader()); m_state = AwaitHeader; break;
    case AwaitEnd: out->append(Frame{kCommandId, QByteArray(1, char(0x03))}); break;
    default: return fail(Language::text("当前阶段不能重试"), error);
    }
    if (error) error->clear();
    return true;
}
