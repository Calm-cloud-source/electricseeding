// 模块说明：解析 Intel HEX 并按指定地址规则生成固件二进制数据。
#ifndef FIRMWAREIMAGE_H
#define FIRMWAREIMAGE_H

#include <QByteArray>
#include <QString>
#include <QVector>
#include <QtGlobal>

// Intel HEX describes addresses, not the byte stream expected by a bootloader.
// Parsing does not choose or generate an OTA image.
class FirmwareImage
{
public:
    struct Segment {
        quint32 address;
        QByteArray bytes;
    };

    // 仅解析文件和地址；真正选择的转换规则由调用方决定。
    static bool parseIntelHex(const QByteArray &text, FirmwareImage *image, QString *error);
    // Range and padding must be supplied by the firmware's owner; no default
    // is inferred from an Intel HEX file containing multiple address ranges.
    bool toBinary(quint32 first, quint32 last, quint8 fill, QByteArray *binary,
                  quint64 *excludedBytes, QString *error) const;
    // Fail closed for this sample-derived layout: the HEX must contain one
    // uninterrupted region beginning at the required address. No implicit
    // gap fill, discarded segments or extra bytes are permitted.
    // 严格要求单个连续段及指定起始地址，不自动填补缺口。
    bool toContiguousBinary(quint32 requiredStart, QByteArray *binary, QString *error) const;
    const QVector<Segment> &segments() const { return m_segments; }
    quint64 byteCount() const { return m_byteCount; }

private:
    QVector<Segment> m_segments;
    quint64 m_byteCount = 0;
};

#endif
