// 模块说明：控制器 CAN OTA 报文编解码及升级协议状态机。
#ifndef CONTROLLEROTAPROTOCOL_H
#define CONTROLLEROTAPROTOCOL_H

#include <QByteArray>
#include <QString>
#include <QVector>
#include <QtGlobal>

// Pure framing/response state machine. The transport is responsible for timeouts,
// serialization and responding to a failed send. It never accesses CAN itself.
// 此类只负责构帧和协议状态，不直接收发 CAN 或负责超时。
class ControllerOtaProtocol
{
public:
    enum Target { MainController, SubControllers };
    enum State { Idle, AwaitTrigger, AwaitVersion, AwaitBootloaderProbe, AwaitBootloader, AwaitStart, AwaitDigest, AwaitHeader,
                 AwaitProgress, AwaitEnd, Transferred, Failed };
    struct Frame { quint32 id; QByteArray data; };

    bool start(Target target, const QByteArray &image, const QByteArray &version,
               QVector<Frame> *out, QString *error);
    bool accept(quint32 id, const QByteArray &data, QVector<Frame> *out, QString *error);
    bool triggerAfterProbe(QVector<Frame> *out, QString *error);
    bool retry(QVector<Frame> *out, QString *error);
    quint32 responseId() const { return 0x7F0; }
    State state() const { return m_state; }
    int bytesAcknowledged() const { return m_offset; }
    int totalBytes() const { return m_image.size(); }

private:
    QVector<Frame> makeVersionFrames() const;
    Frame makeTrigger() const;
    QVector<Frame> makeDigestFrames() const;
    Frame makeHeader() const;
    Frame makeEnd() const;
    QVector<Frame> makeDataFrames() const;
    bool acceptResponse(const QByteArray &data, QVector<Frame> *out, QString *error);
    bool fail(const QString &message, QString *error);
    State m_state = Idle;
    Target m_target = MainController;
    QByteArray m_image;
    QByteArray m_wireImage;
    QByteArray m_version;
    QByteArray m_digest;
    int m_offset = 0;
    int m_batchBytes = 0;
    quint8 m_batchSequence = 2;
    int m_gapRetries = 0;
    int m_batchRetries = 0;
};

#endif
