// 模块说明：主控、分控固件选择、检查、转换与 CAN 升级操作界面。
#ifndef CONTROLLERFIRMWAREDIALOG_H
#define CONTROLLERFIRMWAREDIALOG_H

#include <QDialog>
#include <QPointer>
#include "controllerfirmware.h"
#include <functional>

class QLabel;
class QPushButton;
class QProgressBar;
class QPlainTextEdit;
class QCloseEvent;
class ControllerOtaSession;

// Each controller target has its own sample-based conversion rule.
class ControllerFirmwareDialog : public QDialog
{
public:
    enum Target { MainController, SubControllers };
    explicit ControllerFirmwareDialog(Target target, QWidget *parent = nullptr,
                                      ControllerOtaSession *session = nullptr,
                                      const std::function<QString()> &readiness = {});
    bool loadHex(const QString &path);
    bool saveConvertedBinary(const QString &path, QString *error) const;

private:
    void chooseFile();
    void exportBinary();
    void beginUpgrade();
    void updateControls();
    void appendResponseTrace(const QString &message);
    void done(int result) override;
    void reject() override;
    void closeEvent(QCloseEvent *event) override;
    Target m_target;
    QPointer<ControllerOtaSession> m_session;
    std::function<QString()> m_readiness;
    ControllerFirmware::Prepared m_prepared;
    QString m_hexPath;
    bool m_transferCompleted = false;
    QLabel *m_fileLabel = nullptr;
    QLabel *m_detailsLabel = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_percentLabel = nullptr;
    QLabel *m_transferLockHint = nullptr;
    QPushButton *m_exportButton = nullptr;
    QPushButton *m_chooseButton = nullptr;
    QPushButton *m_startButton = nullptr;
    QPushButton *m_closeButton = nullptr;
    QProgressBar *m_progress = nullptr;
    QPlainTextEdit *m_responseTraceView = nullptr;
};

#endif
