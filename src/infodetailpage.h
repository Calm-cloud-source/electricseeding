// 模块说明：整机信息、作业统计和升级入口显示。
#ifndef INFODETAILPAGE_H
#define INFODETAILPAGE_H

#include <QWidget>

class QLabel;

class InfoDetailPage : public QWidget
{
    Q_OBJECT
public:
    explicit InfoDetailPage(QWidget *parent = nullptr);

    void setWidthValue(const QString &value);
    void setRowCountValue(const QString &value);
    void setPlantSpacingValue(const QString &value);
    void setAreaValue(const QString &value);
    void setDurationValue(const QString &value);
    void setSpeedValue(const QString &value);
    void setMachineState(int state);
    void setPressureValue(const QString &value);
    void setSeededAmountValue(const QString &value);
    void setSeedingRateValue(const QString &value);
    void setRemainingStatus(const QString &value, bool insufficient = false);
    void setFertilizerWarning(int warningMask); // -1未收到，0正常，非零预警。
    void setAbnormalValue(const QString &value);
    void setControllerVersion(int major, int minor, int build, int protocol);

signals:
    void upgradeRequested();

private:
    QLabel *m_widthValueLabel;
    QLabel *m_rowCountValueLabel;
    QLabel *m_plantSpacingValueLabel;
    QLabel *m_areaValueLabel;
    QLabel *m_durationValueLabel;
    QLabel *m_speedValueLabel;
    QLabel *m_machineStateValueLabel;
    QLabel *m_pressureValueLabel;
    QLabel *m_seededAmountValueLabel;
    QLabel *m_seedingRateValueLabel;
    QLabel *m_remainingValueLabel;
    QLabel *m_fertilizerWarningLabel;
    QLabel *m_abnormalValueLabel;
    QLabel *m_controllerVersionLabel;
    QLabel *m_controllerBuildLabel;
    QLabel *m_protocolVersionLabel;
};

#endif
