// 模块说明：播种轨迹颜色规则的编辑卡片。
#ifndef RULECARD_H
#define RULECARD_H

#include <QColor>
#include <QPointer>
#include <QWidget>

class QEvent;
class QSpinBox;

struct TrajectoryColorRule
{
    TrajectoryColorRule(const QColor &ruleColor = QColor(),
                        int ruleValue = 0,
                        int ruleComparison = 0)
        : color(ruleColor),
          value(ruleValue),
          comparison(ruleComparison)
    {
    }

    QColor color;
    int value;
    int comparison;
};

class RuleCard : public QWidget
{
    Q_OBJECT

public:
    explicit RuleCard(const QString &name,
                      const QColor &color,
                      int value,
                      int comparison,
                      QWidget *parent = nullptr);


    QString name() const;
    QColor color() const;
    int value() const;
    int comparison() const;
    TrajectoryColorRule rule() const;

signals:
    void ruleChanged();
    void removalRequested(RuleCard *card);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    QWidget *createPopup(QWidget *anchor, int width, int height);
    QPointer<QWidget> m_popup;
    QString m_name;
    QColor m_color;
    int m_value;
    int m_comparison;
    QSpinBox *m_valueSpinBox;
};

#endif
