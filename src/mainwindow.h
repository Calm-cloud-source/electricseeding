// 模块说明：连接各业务界面、CAN 通信、设备反馈与参数管理。
#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#ifdef USE_CPCOMM
#include "cpcomm_can.h"
using CanDevice = cpcomm_can;
#else
#include "socket_can.h"
using CanDevice = socket_can;
#endif

#include <QMainWindow>
#include <QPointer>
#include <QElapsedTimer>
#include <QString>
#include <QVector>
#include <QtGlobal>

class MainContentWidget;
class InfoDetailPage;
class ParameterPage;
class PlantSpacingDetailPage;
class FaultDetailPage;
class SeedFillDetailPage;
class SpeedDetailPage;
class QParallelAnimationGroup;
class QCloseEvent;
class QLabel;
class Sidebar;
class SideDetailPanel;
class TitleBar;
class Profile;
class UpdateNotifier;
class ControllerOtaSession;

class MainWindow : public QMainWindow
{
public:
    explicit MainWindow(Profile *profile,
                        const QString &configFilePath,
                        QWidget *parent = nullptr,
#ifdef USE_CPCOMM
                        const char *canInterface = "can1"); // 设备 CAN2。
#else
                        const char *canInterface = "can0");
#endif
    void setRowSeedingCoefficient(int row, int percent);
    void setControllerPermission(int level);

protected:
    void closeEvent(QCloseEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void restoreHomePage();
    void showParameterPage();
    bool canOpenSettings() const;
    void updateSettingsAccess();
    void updateWorkStatistics();
    void applyParameters(int widthCm, int rowCount, int spacingTenthsCm, int holes);
    void saveParameters(int widthCm, int rowCount, int spacingTenthsCm, int holes);
    void handleParameterSaveResult(int result);
    void handleSpeedSourceResult(int result);
    void showSideDetailPage(int buttonId, int pageIndex);
    void hideSideDetailPage();

    void stopPageAnimation();
    void stopPanelAnimation();
    void sendMotorAction(quint32 mask, quint8 action);
    void showMotorCoefficientEditor(int row);
    void finishRowSeedingCoefficient(int result);
    void queryControllerInfo();
    QString controllerUpgradeReadiness() const;
    void handleCanFrame(uint32_t id, const std::array<uint8_t, 8> &data, uint8_t dlc);

    Profile *m_profile;
    UpdateNotifier *m_updateNotifier;
    ControllerOtaSession *m_controllerOtaSession = nullptr;
    QString m_configFilePath;
    TitleBar *m_titleBar;
    Sidebar *m_sidebar;
    MainContentWidget *m_content;
    InfoDetailPage *m_infoPage;
    FaultDetailPage *m_faultPage;
    SeedFillDetailPage *m_seedFillPage;
    PlantSpacingDetailPage *m_plantSpacingPage;
    SpeedDetailPage *m_speedPage;
    SideDetailPanel *m_sideDetailPanel;
    ParameterPage *m_parameterPage;
    QVector<int> m_detailPageIndexes;
    QParallelAnimationGroup *m_pageAnimation;
    QParallelAnimationGroup *m_panelAnimation;
    double m_controllerSpeedKmh; // 主控实际车速，-1表示尚未收到有效值。
    bool m_controllerSeeding = false;
    bool m_controllerHeartbeatLost = false;
    int m_controllerMachineState = -1;
    QElapsedTimer m_lastControllerHeartbeat;
    bool m_canAvailable = false;
    QElapsedTimer m_workClock;
    double m_workAreaMu = 0.0;
    double m_workSeconds = 0.0;
    quint64 m_abnormalCount = 0; // 本次APP运行期间，配置行内漏播／多播发生次数。
    QLabel *m_autoChargeNotice;
    int m_parameterSaveSequence = -1;
    int m_parameterQuerySequence = -1;
    int m_versionQuerySequence = -1;
    int m_speedSourceSequence = -1;
    int m_permissionSequence = -1;
    int m_coefficientSequence = -1;
    int m_pendingCoefficientRow = 0;
    int m_pendingCoefficientPercent = 0;
    QVector<int> m_rowSeedingCoefficients = QVector<int>(18, 0x7F); // 上次成功设置值；0x7F表示无记录，不代表主控当前值。
    QPointer<QWidget> m_coefficientEditor;
    int m_pendingPermissionLevel = 0;
    quint8 m_pendingSpeedSources = 0;
    struct {
        int widthCm;
        int rowCount;
        int spacingTenthsCm;
        int holes;
    } m_pendingParameters = {};
    int m_appliedWidthCm;
    int m_appliedRowCount;
    int m_appliedSpacingTenthsCm;
    int m_appliedHolesPerRotation;
    CanDevice m_can;
};

#endif
