// 模块说明：故障事件显示、历史列表和故障复位操作。
#ifndef FAULTDETAILPAGE_H
#define FAULTDETAILPAGE_H

#include <QWidget>
#include <QMap>
#include <QVector>

class QLabel;
class QVBoxLayout;
class QToolButton;
class QTimer;
class QShowEvent;

class FaultDetailPage : public QWidget
{
    Q_OBJECT
public:
    explicit FaultDetailPage(QWidget *parent = nullptr);

    void setFaultCount(const QString &value);
    void setAbnormalRowCount(const QString &value);
    bool reportFault(int row, int severity, quint16 code, quint8 event);

signals:
    void motorFaultResetRequested(quint32 motorMask);
    void machineFaultResetRequested();

protected:
    void showEvent(QShowEvent *event) override;

private:
    void refreshFaultLists();
    struct FaultEvent {
        int row;
        int severity;
        quint16 code;
        bool cleared;
        QString receivedTime;
    };
    QMap<quint32, FaultEvent> m_faults;
    QMap<quint32, QWidget *> m_currentCards;
    QTimer *m_refreshTimer;
    bool m_listsDirty = false;
    QToolButton *m_resetAllButton;
    QVector<FaultEvent> m_recentFaults;
    QLabel *m_faultCountLabel;
    QLabel *m_abnormalRowCountLabel;
    QLabel *m_severeFaultCountLabel;
    QLabel *m_lastReportLabel;
    QVBoxLayout *m_currentFaultLayout;
    QVBoxLayout *m_recentFaultLayout;
};

#endif
