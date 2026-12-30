// 模块说明：解析 Intel HEX 并按指定地址规则生成固件二进制数据。
#include "language.h"
#include "firmwareimage.h"

#include <QMap>
#include <limits>

namespace {
const int kMaximumHexFileBytes = 16 * 1024 * 1024;
const int kMaximumDataBytes = 4 * 1024 * 1024;

bool fail(QString *error, int line, const QString &message)
{
    if (error) *error = line > 0 ? Language::text("第 %1 行：%2").arg(line).arg(message) : message;
    return false;
}

int hexDigit(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
}

// 校验 HEX 记录长度、校验和及地址，并整理为连续内存段。
bool FirmwareImage::parseIntelHex(const QByteArray &text, FirmwareImage *image, QString *error)
{
    if (!image) return fail(error, 0, Language::text("无输出对象"));
    if (text.isEmpty() || text.size() > kMaximumHexFileBytes)
        return fail(error, 0, Language::text("HEX 文件为空或超过大小限制"));
    QMap<quint32, quint8> memory;
    quint64 base = 0;
    bool ended = false;
    int lineNumber = 0;
    const QList<QByteArray> lines = text.split('\n');
    for (const QByteArray &inputLine : lines) {
        ++lineNumber;
        const QByteArray line = inputLine.trimmed();
        if (line.isEmpty()) continue;
        if (ended) return fail(error, lineNumber, Language::text("结束记录后还有数据"));
        if (!line.startsWith(':') || line.size() < 11 || ((line.size() - 1) % 2) != 0)
            return fail(error, lineNumber, Language::text("记录格式错误"));
        QByteArray record;
        record.reserve((line.size() - 1) / 2);
        for (int i = 1; i < line.size(); i += 2) {
            const int a = hexDigit(line[i]), b = hexDigit(line[i + 1]);
            if (a < 0 || b < 0) return fail(error, lineNumber, Language::text("存在非十六进制字符"));
            record.append(char((a << 4) | b));
        }
        const auto octet = [&record](int i) { return quint8(record.at(i)); };
        const int length = octet(0);
        if (record.size() != length + 5) return fail(error, lineNumber, Language::text("记录长度不匹配"));
        unsigned int sum = 0;
        for (char ch : record) sum += quint8(ch);
        if ((sum & 0xFFu) != 0) return fail(error, lineNumber, Language::text("记录校验失败"));
        const quint32 address = (quint32(octet(1)) << 8) | octet(2);
        const quint8 type = octet(3);
        // 00 为数据、01 为结束，02/04 切换地址基址，03/05 为启动地址记录。
        if (type == 0) {
            if (base + address + quint64(length) > quint64(std::numeric_limits<quint32>::max()) + 1)
                return fail(error, lineNumber, Language::text("地址越界"));
            if (memory.size() + length > kMaximumDataBytes)
                return fail(error, lineNumber, Language::text("固件数据超过大小限制"));
            for (int i = 0; i < length; ++i) {
                const quint32 absolute = quint32(base + address + i);
                if (memory.contains(absolute)) return fail(error, lineNumber, Language::text("固件地址重复"));
                memory.insert(absolute, octet(4 + i));
            }
        } else if (type == 1) {
            if (length != 0 || address != 0) return fail(error, lineNumber, Language::text("结束记录不正确"));
            ended = true;
        } else if (type == 2 || type == 4) {
            if (length != 2 || address != 0) return fail(error, lineNumber, Language::text("扩展地址记录不正确"));
            const quint64 value = (quint64(octet(4)) << 8) | octet(5);
            base = value << (type == 2 ? 4 : 16);
        } else if (type == 3 || type == 5) {
            if (length != 4 || address != 0) return fail(error, lineNumber, Language::text("启动地址记录不正确"));
        } else {
            return fail(error, lineNumber, Language::text("不支持的记录类型"));
        }
    }
    if (!ended) return fail(error, 0, Language::text("缺少 HEX 结束记录"));
    if (memory.isEmpty()) return fail(error, 0, Language::text("HEX 中没有固件数据"));
    FirmwareImage parsed;
    quint64 expectedNext = quint64(std::numeric_limits<quint32>::max()) + 1;
    for (auto it = memory.cbegin(); it != memory.cend(); ++it) {
        if (quint64(it.key()) != expectedNext)
            parsed.m_segments.append(Segment{it.key(), QByteArray()});
        parsed.m_segments.last().bytes.append(char(it.value()));
        ++parsed.m_byteCount;
        expectedNext = quint64(it.key()) + 1;
    }
    *image = parsed;
    if (error) error->clear();
    return true;
}

// 按调用方指定的闭区间和填充值转换，返回范围外的数据量。
bool FirmwareImage::toBinary(quint32 first, quint32 last, quint8 fill, QByteArray *binary,
                             quint64 *excludedBytes, QString *error) const
{
    if (!binary || !excludedBytes) return fail(error, 0, Language::text("缺少转换输出对象"));
    if (m_segments.isEmpty() || first > last) return fail(error, 0, Language::text("镜像地址范围无效"));
    const quint64 length = quint64(last) - first + 1;
    if (length > 16 * 1024 * 1024) return fail(error, 0, Language::text("转换范围超过大小限制"));
    QByteArray result(static_cast<int>(length), static_cast<char>(fill));
    quint64 included = 0;
    for (const Segment &segment : m_segments) {
        const quint64 begin = segment.address;
        const quint64 end = begin + quint64(segment.bytes.size()); // exclusive
        const quint64 from = qMax(quint64(first), begin);
        const quint64 to = qMin(quint64(last) + 1, end);
        if (from >= to) continue;
        const int count = int(to - from);
        result.replace(int(from - first), count, segment.bytes.constData() + int(from - begin), count);
        included += count;
    }
    if (!included) return fail(error, 0, Language::text("选择的地址范围不包含固件数据"));
    *binary = result;
    *excludedBytes = m_byteCount - included;
    if (error) error->clear();
    return true;
}

// 仅接受指定起始地址的单一连续段，避免猜测空缺填充规则。
bool FirmwareImage::toContiguousBinary(quint32 requiredStart, QByteArray *binary, QString *error) const
{
    if (!binary) return fail(error, 0, Language::text("缺少转换输出对象"));
    binary->clear();
    // 地址有缺口或多段时不猜测填充值，也不静默丢弃任何段。
    if (m_segments.size() != 1)
        return fail(error, 0, Language::text("固件包含多个地址段，空缺与取舍规则尚未确认"));
    if (m_segments[0].address != requiredStart)
        return fail(error, 0, Language::text("固件起始地址不是 0x%1")
                    .arg(requiredStart, 8, 16, QLatin1Char('0')).toUpper());
    *binary = m_segments[0].bytes;
    if (error) error->clear();
    return true;
}
