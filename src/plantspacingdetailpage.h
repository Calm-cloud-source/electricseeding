// 模块说明：株距调整与相关播种参数显示。
#ifndef PLANTSPACINGDETAILPAGE_H
#define PLANTSPACINGDETAILPAGE_H

#include <QWidget>

class QLabel;

class PlantSpacingDetailPage : public QWidget
{
    Q_OBJECT
public:
    explicit PlantSpacingDetailPage(QWidget *parent = nullptr);
    int plantSpacingTenthsCm() const;
    void setParameters(int spacingTenthsCm, double rowSpacingCm);
    void setVehicleStopped(bool stopped);

signals:
    void spacingChangeRequested(int spacingTenthsCm);

private:
    void updateValues();

    int m_spacingTenthsCm = 200;
    int m_previousSpacingTenthsCm = 200;
    int m_stepTenthsCm = 10;
    bool m_parametersInitialized = false;
    bool m_vehicleStopped = false;
    double m_rowSpacingCm = 60.0;
    double m_previousRowSpacingCm = 60.0;
    QLabel *m_targetSpacing;
    QLabel *m_lastChange;
    QWidget *m_densityCard;
    QWidget *m_singleRowCard;
};

#endif
