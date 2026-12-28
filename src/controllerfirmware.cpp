#include "controllerfirmware.h"
#include <QCryptographicHash>

bool ControllerFirmware::prepare(Target target, const FirmwareImage &image, Prepared *out, QString *error)
{
    if (!out) {
        if (error) *error = "缺少固件转换结果";
        return false;
    }
    *out = Prepared();
    if (target != Main && target != Sub) {
        if (error) *error = "无效的固件目标";
        return false;
    }
    QByteArray binary;
    const quint32 start = target == Main ? 0x08020000u : 0x08000000u;
    if (!image.toContiguousBinary(start, &binary, error)) return false;
    // The device's one-byte batch-number rollover is unspecified. Refuse a
    // stream that would require a 256th batch, even if the HEX is otherwise valid.
    if (binary.isEmpty() || binary.size() > 255 * 512) {
        if (error) *error = "固件为空或超过当前协议可确认的批次数上限（130560 字节）";
        return false;
    }
    const QByteArray sha = QCryptographicHash::hash(binary, QCryptographicHash::Sha256).toHex();
    out->binary = binary;
    out->sha256 = sha;
    // Content-based, stable across devices/build machines, exactly 18 ASCII
    // bytes. This identifier cannot prove installation or establish ordering.
    out->version = QByteArray(target == Main ? "M-" : "S-") + sha.left(16);
    if (error) error->clear();
    return true;
}
