// 说明：检查控制器 OTA 构帧、阶段转换及异常应答。
#include "controllerotaprotocol.h"
#include <QCoreApplication>
#include <QCryptographicHash>
#include <cstdio>

int failures = 0;
void check(const char *name, bool ok) { std::printf("%s: %s\n", ok ? "PASS" : "FAIL", name); if (!ok) ++failures; }
QByteArray ack(int sequence, int opcode, int status = 0, int echo = 0, int count = 0) {
    QByteArray b(8, '\0'); b[0]=char(sequence); b[1]=char(opcode); b[2]=char(status); b[3]=char(echo); b[4]=char(count); return b;
}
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
    ControllerOtaProtocol p;
    QVector<ControllerOtaProtocol::Frame> frames;
    QString error;
    check("start MAIN", p.start(ControllerOtaProtocol::MainController, image, "1.2.3", &frames, &error));
    check("trigger includes MAIN magic and little-endian exact size", frames.size()==1 && frames[0].id==0x700 && frames[0].data.toHex()=="0153560104000000");
    check("trigger accepted", p.accept(0x7F0, ack(0,1), &frames, &error));
    check("version has three ordered padded frames", frames.size()==3 && frames[0].data.toHex()=="0600312e322e3300"
        && frames[1].data.toHex()=="0601000000000000" && frames[2].data.toHex()=="0602000000000000");
    check("version accepted", p.accept(0x7F0, ack(0,6), &frames, &error));
    QByteArray md5 = QCryptographicHash::hash(image, QCryptographicHash::Md5);
    check("MD5 split 6/6/4, last DLC 6", frames.size()==3 && frames[0].data==QByteArray::fromHex("0201")+md5.mid(0,6)
        && frames[1].data==QByteArray::fromHex("0202")+md5.mid(6,6)
        && frames[2].data==QByteArray::fromHex("0203")+md5.mid(12,4));
    check("digest accepted", p.accept(0x7F0, ack(0,2), &frames, &error));
    check("first batch header", frames.size()==1 && frames[0].data.toHex()=="0701014000000000");
    QByteArray received;
    for (int batch=1;batch<=3;++batch) {
        const int n = batch<3 ? 64 : 1;
        check("batch accepted", p.accept(0x7F0, ack(batch,7,0,batch,n), &frames, &error));
        bool framesOk=frames.size()==n;
        for (int i=0;i<frames.size();++i) { framesOk &= frames[i].id==quint32(0x710+i); received+=frames[i].data; }
        if (batch==3) framesOk &= frames[0].data.size()==1;
        check("data IDs and lengths", framesOk);
        const int written = batch<3 ? batch*512 : image.size();
        check("progress accepted", p.accept(0x7F0, progress(written,image.size()), &frames, &error));
        if (batch<3) check("next header waits for progress", frames.size()==1 && quint8(frames[0].data[0])==7 && quint8(frames[0].data[2])==batch+1);
    }
    check("reconstructed stream matches input", received==image);
    check("END is DLC 1", frames.size()==1 && frames[0].data==QByteArray(1,3));
    check("end ack means transferred only", p.accept(0x7F0,ack(0,3),&frames,&error) && p.state()==ControllerOtaProtocol::Transferred);
    ControllerOtaProtocol sub;
    check("SUB magic", sub.start(ControllerOtaProtocol::SubControllers, "a", "v1", &frames, &error)
        && frames[0].data.toHex()=="0153550100000000");
    ControllerOtaProtocol bad;
    check("unknown rollover size rejected", !bad.start(ControllerOtaProtocol::MainController, QByteArray(255*512+1,'x'),"1",&frames,&error));
    ControllerOtaProtocol rejected;
    rejected.start(ControllerOtaProtocol::MainController,"a","1",&frames,&error);
    check("controller rejection stops session", !rejected.accept(0x7F0,ack(0,1,2),&frames,&error) && rejected.state()==ControllerOtaProtocol::Failed);
    return failures ? 1 : 0;
}
