// 模块说明：控制器 OTA 发送队列、应答、超时重试和分控分发状态管理。
#ifndef CONTROLLEROTASESSION_H
#define CONTROLLEROTASESSION_H

#include "controllerotaprotocol.h"
#include <QObject>
#include <QElapsedTimer>
#include <QStringList>
#include <QTimer>
#include <functional>
#include <memory>

// Executes one OTA transfer; the actual CAN sender is injected for testing.
class ControllerOtaSession : public QObject
{
    Q_OBJECT
public:
    using Completion = std::function<void(bool)>;
    using Sender = std::function<bool(quint32, const QByteArray &, Completion)>;
    explicit ControllerOtaSession(Sender sender, QObject *parent = nullptr,
                                  const QString &distributionMarkerPath = QString());
    ~ControllerOtaSession() override;
    bool start(ControllerOtaProtocol::Target target, const QByteArray &image,
               const QByteArray &version, QString *error);
    void receive(quint32 id, const QByteArray &data);
    // 收集通过应用接收链路的升级应答，供界面显示和现场联调查证。
    void observeCanFrame(quint32 id, const QByteArray &data);
    bool active() const { return m_active; }
    bool distributionPending() const { return m_distributionPending; }
    // Only call after the operator has checked that distribution is no longer active.
    bool confirmDistributionStopped(QString *error);
    void stop(const QString &reason);

signals:
    void statusChanged(const QString &status);
    void progressChanged(int written, int total);
    // This means only the transfer/END was accepted, not that installation or
    // redistribution has completed.
    // accepted 表示传输及结束应答被接受，不能证明设备安装或分控分发完成。
    void transferFinished(bool accepted, const QString &message);
    void traceLine(const QString &message);
    // 设备上报进度；不表示协议校验已通过。
    void responseTraceBatch(const QString &message);

private:
    void sendFrames(const QVector<ControllerOtaProtocol::Frame> &frames);
    void startDataPump();
    void sendNext();
    void onSent(quint64 generation, bool sent);
    void onDataPumpFinished(quint64 generation, bool sent, int frames,
                            qint64 totalMicros, qint64 maxMicros);
    void finishSending(quint64 generation);
    void onTimeout();
    void startWait();
    void updateRetryKey();
    QString phaseName() const;
    int waitMs() const;
    bool markDistributionPending(QString *error);
    void addEndTrace(const QString &message);
    void flushEndTrace();
    void flushResponseTrace();

    struct CompletionDispatch;
    struct DataPump;
    std::shared_ptr<CompletionDispatch> m_dispatch;
    std::shared_ptr<DataPump> m_dataPump;
    Sender m_sender;
    ControllerOtaProtocol m_protocol;
    ControllerOtaProtocol::Target m_target = ControllerOtaProtocol::MainController;
    QString m_distributionMarkerPath;
    QTimer m_timer;
    QTimer m_responseTraceFlushTimer;
    QElapsedTimer m_lastAbort;
    QElapsedTimer m_endTraceTimer;
    QStringList m_endTrace;
    QStringList m_responseTrace;
    QVector<ControllerOtaProtocol::Frame> m_frames;
    QVector<QByteArray> m_bufferedResponses;
    int m_frameIndex = 0;
    int m_retryCount = 0;
    int m_retryKey = -1;
    int m_retryOffset = -1;
    quint64 m_generation = 0;
    bool m_active = false;
    bool m_sending = false;
    bool m_distributionPending = false;
    bool m_endSubmitted = false;
    int m_lateEndTraceCount = 0;
    qint64 m_dataFramesSent = 0;
    qint64 m_dataTotalMicros = 0;
    qint64 m_dataMaxMicros = 0;
};
#endif
