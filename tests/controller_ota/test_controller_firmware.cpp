// 说明：检查主控与分控固件地址、转换及内容标识。
#include "controllerfirmware.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QFile>
#include <cstdio>

namespace {
int failures = 0;
void check(const char *name, bool ok)
{
    std::printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) ++failures;
}
QByteArray record(int address, int type, const QByteArray &payload)
{
    QByteArray bytes;
    bytes.append(char(payload.size())); bytes.append(char(address >> 8)); bytes.append(char(address));
    bytes.append(char(type)); bytes.append(payload);
    unsigned sum = 0; for (char c : bytes) sum += quint8(c);
    bytes.append(char(0u - sum));
    return ':' + bytes.toHex().toUpper() + '\n';
}
QByteArray hexImage(quint32 start, const QByteArray &binary)
{
    QByteArray hex;
    int lastUpper = -1;
    for (int pos = 0; pos < binary.size();) {
        const quint32 address = start + quint32(pos);
        const int upper = int(address >> 16);
        if (upper != lastUpper) {
            QByteArray upperBytes; upperBytes.append(char(upper >> 8)); upperBytes.append(char(upper));
            hex += record(0, 4, upperBytes);
            lastUpper = upper;
        }
        const int count = qMin(qMin(16, binary.size() - pos), 0x10000 - int(address & 0xffff));
        hex += record(int(address & 0xffff), 0, binary.mid(pos, count));
        pos += count;
    }
    return hex + record(0, 1, {});
}
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    FirmwareImage image;
    QString error;
    ControllerFirmware::Prepared a, b;
    const QByteArray binary = QByteArray::fromHex("1020304050");
    check("synthetic main HEX parses", FirmwareImage::parseIntelHex(hexImage(0x08020000, binary), &image, &error));
    check("main image converted exactly", ControllerFirmware::prepare(ControllerFirmware::Main, image, &a, &error) && a.binary == binary);
    check("version uses 17 ASCII bytes derived from SHA-256", a.version.size() == 17 &&
          a.version == "M-" + QCryptographicHash::hash(binary, QCryptographicHash::Sha256).toHex().left(15));
    check("same image has stable version", ControllerFirmware::prepare(ControllerFirmware::Main, image, &b, &error) && a.version == b.version);
    check("main firmware rejected for sub target", !ControllerFirmware::prepare(ControllerFirmware::Sub, image, &b, &error) && b.binary.isEmpty());
    check("sub base parses", FirmwareImage::parseIntelHex(hexImage(0x08000000, binary), &image, &error));
    check("sub firmware converted exactly", ControllerFirmware::prepare(ControllerFirmware::Sub, image, &b, &error) && b.binary == binary);
    check("sub version has target-specific identifier", b.version.size() == 17 &&
          b.version == "S-" + QCryptographicHash::hash(binary, QCryptographicHash::Sha256).toHex().left(15));
    check("sub firmware rejected for main target", !ControllerFirmware::prepare(ControllerFirmware::Main, image, &b, &error) && b.binary.isEmpty());
    check("unknown target rejected", !ControllerFirmware::prepare(static_cast<ControllerFirmware::Target>(-1), image, &b, &error));
    check("oversize image parses", FirmwareImage::parseIntelHex(hexImage(0x08020000, QByteArray(255 * 512 + 1, 'x')), &image, &error));
    check("unconfirmed batch rollover is rejected", !ControllerFirmware::prepare(ControllerFirmware::Main, image, &b, &error) && b.binary.isEmpty());

    check("oversize sub image parses", FirmwareImage::parseIntelHex(hexImage(0x08000000, QByteArray(255 * 512 + 1, 'x')), &image, &error));
    check("sub rollover is also rejected", !ControllerFirmware::prepare(ControllerFirmware::Sub, image, &b, &error) && b.binary.isEmpty());

    if (argc > 2) {
        const bool sub = argc > 3 && QByteArray(argv[3]) == "sub";
        const auto target = sub ? ControllerFirmware::Sub : ControllerFirmware::Main;
        const auto other = sub ? ControllerFirmware::Main : ControllerFirmware::Sub;
        QFile hex(QString::fromLocal8Bit(argv[1])), reference(QString::fromLocal8Bit(argv[2]));
        const bool opened = hex.open(QIODevice::ReadOnly) && reference.open(QIODevice::ReadOnly);
        check("reference HEX and BIN open", opened);
        const bool parsed = opened && FirmwareImage::parseIntelHex(hex.readAll(), &image, &error);
        check("reference HEX parses", parsed);
        const bool prepared = parsed && ControllerFirmware::prepare(target, image, &a, &error);
        check("reference HEX converts", prepared);
        check("converted stream equals every reference BIN byte", prepared && a.binary == reference.readAll());
        check("reference identifier is deterministic", prepared &&
              a.version == QByteArray(sub ? "S-" : "M-") + QCryptographicHash::hash(a.binary, QCryptographicHash::Sha256).toHex().left(15));
        check("reference firmware rejected for other target", parsed && !ControllerFirmware::prepare(other, image, &b, &error));
    }
    return failures ? 1 : 0;
}
