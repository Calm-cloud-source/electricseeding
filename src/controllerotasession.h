// 模块说明：控制器 OTA 发送队列、应答、超时重试和分控分发状态管理。
#ifndef CONTROLLEROTASESSION_H
#define CONTROLLEROTASESSION_H

#include "controllerotaprotocol.h"
#include <QObject>
#include <QElapsedTimer>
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

private:
    void sendFrames(const QVector<ControllerOtaProtocol::Frame> &frames);
    void sendNext();
    void onSent(quint64 generation, bool sent);
    void onTimeout();
    void startWait();
    void updateRetryKey();
    QString phaseName() const;
    int waitMs() const;
    bool markDistributionPending(QString *error);

    struct CompletionDispatch;
    std::shared_ptr<CompletionDispatch> m_dispatch;
    Sender m_sender;
    ControllerOtaProtocol m_protocol;
    ControllerOtaProtocol::Target m_target = ControllerOtaProtocol::MainController;
    QString m_distributionMarkerPath;
    QTimer m_timer;
    QElapsedTimer m_lastAbort;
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
};
#endif
