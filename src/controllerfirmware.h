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
    struct Prepared {
        QByteArray binary;
        QByteArray version;
        QByteArray sha256;
    };
    static bool prepare(Target target, const FirmwareImage &image, Prepared *out, QString *error);
};
#endif
