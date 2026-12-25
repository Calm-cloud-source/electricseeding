#ifndef SPEEDDETAILPAGE_H
#define SPEEDDETAILPAGE_H

#include <QWidget>
#include <QVector>

class QCheckBox;

class SpeedDetailPage : public QWidget
{
    Q_OBJECT
public:
    explicit SpeedDetailPage(QWidget *parent = nullptr);
    quint8 sourceMask() const;
    void setSourceMask(quint8 mask);

signals:
    void sourcesChangeRequested(quint8 mask);

private:
    QVector<QCheckBox *> m_sources;
};

#endif
