// 模块说明：按主控或分控要求准备 HEX 固件镜像和内容标识。
#ifndef CONTROLLERFIRMWARE_H
#define CONTROLLERFIRMWARE_H

#include "firmwareimage.h"
#include <QByteArray>
#include <QString>

// Conversion rules are based on the supplied paired MAIN and SUB samples.
class ControllerFirmware
{
public:
    enum Target { Main, Sub };
    // binary 为内存中的待发数据，version 是内容标识，sha256 用于识别文件。
    struct Prepared {
        QByteArray binary;
        QByteArray version;
        QByteArray sha256;
    };
    static bool prepare(Target target, const FirmwareImage &image, Prepared *out, QString *error);
};
#endif
