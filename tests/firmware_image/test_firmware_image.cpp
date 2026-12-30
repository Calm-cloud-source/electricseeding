// 说明：检查 HEX 解析、地址范围和二进制转换。
#include "firmwareimage.h"
#include <QCoreApplication>
#include <QFile>
#include <cstdio>

static int failures = 0;
static void check(const char *name, bool result)
{
    std::printf("%s: %s\n", result ? "PASS" : "FAIL", name);
    if (!result) ++failures;
}
int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QString error;
    FirmwareImage image;
    const QByteArray twoSegments =
        ":020000040800F2\n:020000000102FB\n:020010000304E7\n:00000001FF\n";
    check("accepts valid separated segments", FirmwareImage::parseIntelHex(twoSegments, &image, &error));
    check("preserves addresses and bytes without filling gaps", image.segments().size() == 2
        && image.segments()[0].address == 0x08000000 && image.segments()[0].bytes.toHex() == "0102"
        && image.segments()[1].address == 0x08000010 && image.segments()[1].bytes.toHex() == "0304");
    QByteArray binary;
    quint64 excluded = 0;
    check("conversion uses explicit range and fill", image.toBinary(0x08000000, 0x08000011, 0xFF, &binary, &excluded, &error)
        && binary.toHex() == QByteArray("0102") + QByteArray(28, 'f') + "0304" && excluded == 0);
    check("conversion reports excluded data", image.toBinary(0x08000010, 0x08000011, 0xFF, &binary, &excluded, &error)
        && binary.toHex() == "0304" && excluded == 2);
    check("separated segments cannot be silently combined", !image.toContiguousBinary(0x08000000, &binary, &error) && binary.isEmpty());
    check("empty conversion range is refused", !image.toBinary(0x09000000, 0x09000001, 0xFF, &binary, &excluded, &error));
    check("rejects checksum errors", !FirmwareImage::parseIntelHex(":020000000102FC\n:00000001FF\n", &image, &error));
    check("rejects missing EOF", !FirmwareImage::parseIntelHex(":020000000102FB\n", &image, &error));
    check("rejects overlapping bytes", !FirmwareImage::parseIntelHex(":020000000102FB\n:020000000102FB\n:00000001FF\n", &image, &error));
    check("rejects bad hex digit", !FirmwareImage::parseIntelHex(":02000000010ZFB\n:00000001FF\n", &image, &error));
    check("rejects content after EOF", !FirmwareImage::parseIntelHex(":020000000102FB\n:00000001FF\n:00000001FF\n", &image, &error));
    if (argc > 1) {
        QFile file(QString::fromLocal8Bit(argv[1]));
        const bool opened = file.open(QIODevice::ReadOnly);
        check("sample file opens", opened);
        const bool parsed = opened && FirmwareImage::parseIntelHex(file.readAll(), &image, &error);
        check("provided HEX passes checksums", parsed);
        if (parsed) {
            check("sample HEX is one contiguous region beginning at 0x08020000",
                  image.segments().size() == 1 && image.segments()[0].address == 0x08020000);
            check("wrong start address rejected", !image.toContiguousBinary(0x08000000, &binary, &error) && binary.isEmpty());
            check("sample HEX converted without padding", image.toContiguousBinary(0x08020000, &binary, &error));
            if (argc > 2) {
                QFile expected(QString::fromLocal8Bit(argv[2]));
                const bool expectedOpen = expected.open(QIODevice::ReadOnly);
                check("reference BIN opens", expectedOpen);
                check("converted BIN exactly equals supplied reference", expectedOpen && binary == expected.readAll());
            }
        } else {
            std::printf("error: %s\n", error.toUtf8().constData());
        }
    }
    return failures ? 1 : 0;
}
