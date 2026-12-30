// 模块说明：按主控或分控要求准备 HEX 固件镜像和内容标识。
#include "language.h"
#include "controllerfirmware.h"
#include <QCryptographicHash>

// 检查目标和固件地址，生成待发送二进制及稳定的内容标识。
bool ControllerFirmware::prepare(Target target, const FirmwareImage &image, Prepared *out, QString *error)
{
    if (!out) {
        if (error) *error = Language::text("缺少固件转换结果");
        return false;
    }
    *out = Prepared();
    if (target != Main && target != Sub) {
        if (error) *error = Language::text("无效的固件目标");
        return false;
    }
    QByteArray binary;
    // 根据当前提供的主控、分控样本分别限定连续镜像的起始地址。
    const quint32 start = target == Main ? 0x08020000u : 0x08000000u;
    if (!image.toContiguousBinary(start, &binary, error)) return false;
    // The device's one-byte batch-number rollover is unspecified. Refuse a
    // stream that would require a 256th batch, even if the HEX is otherwise valid.
    if (binary.isEmpty() || binary.size() > 255 * 512) {
        if (error) *error = Language::text("固件为空或超过当前协议可确认的批次数上限（130560 字节）");
        return false;
    }
    const QByteArray sha = QCryptographicHash::hash(binary, QCryptographicHash::Sha256).toHex();
    out->binary = binary;
    out->sha256 = sha;
    // Content-based, stable across devices/build machines, exactly 18 ASCII
    // bytes. This identifier cannot prove installation or establish ordering.
    // 此标识用于区分内容，不用于判断版本新旧或证明设备安装成功。
    out->version = QByteArray(target == Main ? "M-" : "S-") + sha.left(16);
    if (error) error->clear();
    return true;
}
