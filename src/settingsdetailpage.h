// 模块说明：轨迹颜色规则与界面语言等设置。
#ifndef SETTINGSDETAILPAGE_H
#define SETTINGSDETAILPAGE_H

#include "rulecard.h"

#include <QColor>
#include <QVector>
#include <QWidget>

class QToolButton;
class QVBoxLayout;
class QLabel;
class SettingsDetailPage : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsDetailPage(QWidget *parent = nullptr, const QString &languagePath = QString());

    QVector<TrajectoryColorRule> rules() const;
    QColor shutdownColor() const;
    void setRules(const QVector<TrajectoryColorRule> &rules,
                  const QColor &shutdownColor);

signals:
    void rulesChanged();
    void saveRequested();
    void returnRequested();

private:
    void addRule(const QString &name,
                 const QColor &color,
                 int value,
                 int comparison);
    void updateRuleSummary();

    QVector<RuleCard *> m_ruleCards;
    QVBoxLayout *m_ruleListLayout;
    QToolButton *m_addButton;
    QLabel *m_ruleSummaryText;
    QLabel *m_shutdownColorSwatch;
    QColor m_shutdownColor;
};

#endif
