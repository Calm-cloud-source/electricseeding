// 检查主控和分控使用同一套报文流程，仅触发标识不同。
#include "controllerotaprotocol.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <cstdio>

int failures = 0;
void check(const char *name, bool ok) { std::printf("%s: %s\n", ok ? "PASS" : "FAIL", name); if (!ok) ++failures; }
QByteArray progress(int written, int total) {
    QByteArray b(8, '\0'); b[0]=0x23;
    for (int i=0;i<4;++i) b[1+i]=char(written>>(8*i));
    for (int i=0;i<3;++i) b[5+i]=char(total>>(8*i));
    return b;
}
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QByteArray image;
    for (int i=0;i<1025;++i) image.append(char(i % 251));
    QVector<ControllerOtaProtocol::Frame> traces[2];
    for (int target=0;target<2;++target) {
        const bool sub = target != 0;
        const QByteArray ack(1, char(0));
        ControllerOtaProtocol p;
        QVector<ControllerOtaProtocol::Frame> f;
        QString error;
        check("start listens without sending", p.start(sub ? ControllerOtaProtocol::SubControllers : ControllerOtaProtocol::MainController,
              image, "FPS100MCR01A01V03", &f, &error) && f.isEmpty() && p.state()==ControllerOtaProtocol::AwaitBootloaderProbe);
        check("no bootloader triggers offer", p.triggerAfterProbe(&f, &error) && f.size()==4 &&
              f[0].id==0x700 && f[0].data.toHex()==(sub ? "0153550104000000" : "0153560104000000"));
        check("version frames use indexes 1..3 and six bytes", f.size()==4 &&
              f[1].id==0x700 && f[1].data.toHex()=="0601465053313030" &&
              f[2].id==0x700 && f[2].data.toHex()=="06024d4352303141" &&
              f[3].id==0x700 && f[3].data.toHex()=="0603303156303300");
        traces[target] += f;
        check("old response ID is ignored", p.accept(0x200, ack, &f, &error) && f.isEmpty() && p.state()==ControllerOtaProtocol::AwaitBootloader);
        check("old sub ACK type is ignored", p.accept(0x7f0, QByteArray::fromHex("20"), &f, &error) && f.isEmpty() && p.state()==ControllerOtaProtocol::AwaitBootloader);
        check("bootloader heartbeat causes start", p.accept(0x7f0, QByteArray::fromHex("250001"), &f, &error) &&
              f.size()==1 && f[0].id==0x700 && f[0].data.left(3)==QByteArray::fromHex(sub ? "015355" : "015356") && p.state()==ControllerOtaProtocol::AwaitStart);
        traces[target] += f;
        const QByteArray md5=QCryptographicHash::hash(image,QCryptographicHash::Md5);
        check("MD5 uses 6/6/4 with actual DLC", p.accept(0x7f0,ack,&f,&error) && f.size()==3 && f[0].id==0x700 &&
              f[0].data==QByteArray::fromHex("0201")+md5.left(6) &&
              f[1].data==QByteArray::fromHex("0202")+md5.mid(6,6) &&
              f[2].data==QByteArray::fromHex("0203")+md5.mid(12,4));
        traces[target] += f;
        check("first batch header", p.accept(0x7f0,ack,&f,&error) && f.size()==1 &&
              f[0].id==0x700 && f[0].data.toHex()=="07020140");
        traces[target] += f;
        QByteArray wire;
        for (int batch=0;batch<3;++batch) {
            check("header acknowledged", p.accept(0x7f0,ack,&f,&error));
            const int n=batch<2 ? 64 : 1;
            bool correct=f.size()==n;
            for (int i=0;i<f.size();++i) { correct &= f[i].id==quint32(0x710+i) && f[i].data.size()==8; wire+=f[i].data; }
            check("batch data IDs and length", correct);
            traces[target] += f;
            if (batch==0) {
                check("selective gap resend", p.accept(0x7f0,QByteArray::fromHex("01000805000000"),&f,&error) &&
                      f.size()==2 && f[0].id==0x710 && f[1].id==0x712);
                traces[target] += f;
                check("stale ACK does not finish batch", p.accept(0x7f0,ack,&f,&error) && f.isEmpty() && p.state()==ControllerOtaProtocol::AwaitProgress);
            }
            const int written=batch<2 ? (batch+1)*512 : image.size();
            check("progress acknowledged", p.accept(0x7f0,progress(written,image.size()),&f,&error));
            if (batch<2) check("next header sequence", f.size()==1 && f[0].id==0x700 && quint8(f[0].data[1])==batch+3);
            traces[target] += f;
        }
        check("last data padded with FF", wire==image+QByteArray(7,char(0xff)));
        check("END after final progress", f.size()==1 && f[0].id==0x700 && f[0].data.toHex()=="0300000000");
        check("END ACK only confirms transfer", p.accept(0x7f0,ack,&f,&error) && p.state()==ControllerOtaProtocol::Transferred);
        ControllerOtaProtocol existing;
        check("existing bootloader probe starts silently", existing.start(sub ? ControllerOtaProtocol::SubControllers : ControllerOtaProtocol::MainController,"a","v1",&f,&error) && f.isEmpty());
        check("existing bootloader is observed without retrigger", existing.accept(0x7f0,QByteArray::fromHex("250001"),&f,&error) && f.isEmpty() && existing.state()==ControllerOtaProtocol::AwaitBootloader);
        check("next heartbeat starts selected target", existing.accept(0x7f0,QByteArray::fromHex("250001"),&f,&error) && f.size()==1 && f[0].data.left(3)==QByteArray::fromHex(sub ? "015355" : "015356"));
    }
    bool onlyMagicDiffers=traces[0].size()==traces[1].size();
    int triggers=0;
    for (int i=0;onlyMagicDiffers && i<traces[0].size();++i) {
        const auto &main=traces[0][i]; const auto &sub=traces[1][i];
        QByteArray a=main.data, b=sub.data;
        if (main.id==0x700 && a.size()==8 && quint8(a[0])==0x01) {
            ++triggers;
            onlyMagicDiffers &= a.mid(1,2)==QByteArray::fromHex("5356") && b.mid(1,2)==QByteArray::fromHex("5355");
            a[2]=b[2];
        }
        onlyMagicDiffers &= main.id==sub.id && a==b;
    }
    check("entire exchange differs only by the target magic bytes", onlyMagicDiffers && triggers==2);
    ControllerOtaProtocol bad;
    QVector<ControllerOtaProtocol::Frame> f; QString error;
    check("reject unconfirmed sequence rollover", !bad.start(ControllerOtaProtocol::MainController,QByteArray(254*512+1,'x'),"v1",&f,&error));
    ControllerOtaProtocol rejected;
    rejected.start(ControllerOtaProtocol::MainController,"a","v1",&f,&error);
    check("NACK terminates trigger", !rejected.accept(0x7f0,QByteArray::fromHex("010002"),&f,&error));
    ControllerOtaProtocol retry;
    retry.start(ControllerOtaProtocol::SubControllers,"a","v1",&f,&error);
    retry.triggerAfterProbe(&f,&error);
    retry.accept(0x7f0,QByteArray::fromHex("25"),&f,&error);
    retry.accept(0x7f0,QByteArray::fromHex("00"),&f,&error);
    retry.accept(0x7f0,QByteArray::fromHex("00"),&f,&error);
    for(int i=0;i<3;++i) check("batch retries bounded", retry.accept(0x7f0,QByteArray::fromHex("010006"),&f,&error) && f.size()==1 && f[0].id==0x700);
    check("fourth retry fails", !retry.accept(0x7f0,QByteArray::fromHex("010006"),&f,&error));
    ControllerOtaProtocol incomplete;
    incomplete.start(ControllerOtaProtocol::SubControllers,"a","v1",&f,&error);
    incomplete.triggerAfterProbe(&f,&error);
    incomplete.accept(0x7f0,QByteArray::fromHex("25"),&f,&error);
    incomplete.accept(0x7f0,QByteArray::fromHex("00"),&f,&error);
    incomplete.accept(0x7f0,QByteArray::fromHex("00"),&f,&error);
    incomplete.accept(0x7f0,QByteArray::fromHex("00"),&f,&error);
    check("short progress cannot advance transfer", !incomplete.accept(0x7f0,QByteArray::fromHex("2301"),&f,&error) && incomplete.state()==ControllerOtaProtocol::Failed);
    return failures ? 1 : 0;
}
