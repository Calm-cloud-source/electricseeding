// 模块说明：播种参数编辑、触屏输入和参数保存请求。
#ifndef PARAMETERPAGE_H
#define PARAMETERPAGE_H

#include <QWidget>

class ParameterPage : public QWidget
{
    Q_OBJECT
public:
    explicit ParameterPage(QWidget *parent = nullptr);

    QWidget *sidePanel() const;
    int widthCm() const;
    int rowCount() const;
    int plantSpacingTenthsCm() const;
    int holesPerRotation() const;
    double rowSpacingCm() const;
    void setPlantSpacingTenthsCm(int spacingTenthsCm);
    void setParameters(int widthCm, int rowCount, int spacingTenthsCm, int holes);
    void restoreDefaults();
    static void openNumericKeypad(class QAbstractSpinBox *box);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

signals:
    void saveRequested();
    void plantSpacingChanged(int spacingTenthsCm);
    void rowSpacingChanged(double rowSpacingCm);

private:
    void updateRowSpacing();

    QWidget *m_sidePanel;
    class QDoubleSpinBox *m_rowSpacing;
    class QSpinBox *m_rowCount;
    class QSpinBox *m_width;
    class QDoubleSpinBox *m_plantSpacing;
    class QSpinBox *m_holes;
};

#endif
