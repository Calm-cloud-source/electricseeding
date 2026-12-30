// 模块说明：测速源选择界面及主控应答期间的状态。
#ifndef SPEEDDETAILPAGE_H
#define SPEEDDETAILPAGE_H

#include <QWidget>
#include <QVector>

class QCheckBox;
class QLabel;

class SpeedDetailPage : public QWidget
{
    Q_OBJECT
public:
    explicit SpeedDetailPage(QWidget *parent = nullptr);
    quint8 sourceMask() const;
    void setSourceMask(quint8 mask);
    void setRequestPending(bool pending);

signals:
    void sourcesChangeRequested(quint8 mask);

private:
    QVector<QCheckBox *> m_sources;
    QLabel *m_pendingLabel = nullptr;
};

#endif
