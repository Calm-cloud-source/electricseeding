#include "speeddetailpage.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QCheckBox>
#include <QPropertyAnimation>
#include <QScrollArea>
#include <QScroller>

namespace {

class SpeedSourceCheckBox : public QCheckBox
{
public:
    using QCheckBox::QCheckBox;

protected:
    void nextCheckState() override
    {
        // 点击只请求修改，收到主控成功应答后由setSourceMask更新状态。
    }

    bool hitButton(const QPoint &position) const override
    {
        return rect().contains(position);
    }
};

} // namespace

SpeedDetailPage::SpeedDetailPage(QWidget *parent)
    : QWidget(parent)
{
    setObjectName("speedDetailPage");

    QVBoxLayout *containerLayout = new QVBoxLayout(this);
    containerLayout->setContentsMargins(0, 0, 0, 0);
    containerLayout->setSpacing(0);

    QWidget *titleBar = new QWidget(this);
    titleBar->setObjectName("titleBar");
    titleBar->setFixedSize(260, 52);
    titleBar->setStyleSheet(
        "#titleBar {"
        "    background-color: rgba(46, 137, 201, 255);"
        "    border: none;"
        "    border-bottom: 1px solid rgba(0, 0, 0, 38);"
        "    border-top-left-radius: 12px;"
        "    border-top-right-radius: 12px;"
        "}"
    );

    QHBoxLayout *titleLayout = new QHBoxLayout(titleBar);
    titleLayout->setContentsMargins(16, 12, 16, 12);
    titleLayout->setSpacing(10);

    QLabel *title = new QLabel("测速", titleBar);
    title->setObjectName("title");
    title->setFixedSize(80, 28);
    title->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    title->setStyleSheet(
        "#title {"
        "    background-color: transparent;"
        "    border: none;"
        "    color: rgba(255, 255, 255, 255);"
        "    font-family: MiSans;"
        "    font-size: 20px;"
        "    font-weight: 520;"
        "    font-style: normal;"
        "}"
    );
    titleLayout->addWidget(title);
    titleLayout->addStretch();

    QScrollArea *contentScrollArea = new QScrollArea(this);
    contentScrollArea->setObjectName("contentScrollArea");
    contentScrollArea->setFixedSize(260, 684);

    contentScrollArea->setWidgetResizable(true);
    contentScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setStyleSheet(
        "#contentScrollArea {"
        "    background-color: rgba(255, 255, 255, 255);"
        "    border: none;"
        "    border-bottom-left-radius: 12px;"
        "    border-bottom-right-radius: 12px;"
        "}"
    );

    QScroller::grabGesture(contentScrollArea->viewport(), QScroller::LeftMouseButtonGesture);

    containerLayout->addWidget(titleBar);
    containerLayout->addWidget(contentScrollArea);


    QWidget *contentArea = new QWidget(contentScrollArea);
    contentArea->setObjectName("contentArea");
    contentArea->setStyleSheet(
        "#contentArea {"
        "    background-color: transparent;"
        "    border: none;"
        "}"
    );
    QVBoxLayout *contentLayout = new QVBoxLayout(contentArea);
    contentLayout->setContentsMargins(12, 12, 12, 12);
    contentLayout->setSpacing(8);

    const QString names[] = {"地轮", "雷达", "RTK"};
    const QString objectNames[] = {"wheelSpeedSource", "radarSpeedSource", "rtkSpeedSource"};
    const QString descriptions[] = {"轮速编码器测速", "地速雷达测速", "卫星 RTK 测速"};
    for (int i = 0; i < 3; ++i) {
        QCheckBox *source = new SpeedSourceCheckBox(contentArea);
        source->setObjectName(objectNames[i]);
        source->setFixedSize(236, 76);
        source->setChecked(i == 2);
        source->setAccessibleDescription(descriptions[i]);
        source->setAccessibleName(names[i] + "测速源");
        source->setCursor(Qt::PointingHandCursor);
        source->setStyleSheet(
            "QCheckBox {"
            "    background-color: #F5F5F5; border: none; outline: none;"
            "    border-radius: 12px; padding: 0;"
            "    color: #111111; font-family: MiSans; font-size: 20px; font-weight: 450;"
            "}"
            "QCheckBox:hover, QCheckBox:focus { background-color: #E6F1F9; }"
            "QCheckBox:checked { background-color: #E8F3FB; }"
            "QCheckBox:checked:hover, QCheckBox:checked:focus, QCheckBox:pressed {"
            "    background-color: #D9ECF9;"
            "}"
            "QCheckBox::indicator {"
            "    width: 0; height: 0; border: none; image: none;"
            "}"
        );
        QHBoxLayout *sourceLayout = new QHBoxLayout(source);
        sourceLayout->setContentsMargins(16, 0, 16, 0);
        sourceLayout->setSpacing(12);
        QLabel *name = new QLabel(names[i], source);
        name->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        name->setAttribute(Qt::WA_TransparentForMouseEvents);
        QLabel *toggle = new QLabel(source);
        toggle->setObjectName("speedSourceSwitch");
        toggle->setFixedSize(44, 26);
        toggle->setAttribute(Qt::WA_TransparentForMouseEvents);

        QLabel *thumb = new QLabel(toggle);
        thumb->setObjectName("speedSourceSwitchThumb");
        thumb->setFixedSize(20, 20);
        thumb->setStyleSheet(
            "#speedSourceSwitchThumb { background: #FFFFFF; border: none; border-radius: 10px; }"
        );
        thumb->move(source->isChecked() ? 21 : 3, 3);
        QPropertyAnimation *slide = new QPropertyAnimation(thumb, "pos", source);
        slide->setDuration(150);
        slide->setEasingCurve(QEasingCurve::OutCubic);

        auto updateAppearance = [name, toggle](bool checked) {
            name->setStyleSheet(QString(
                "background: transparent; border: none; color: %1;"
                "font-family: MiSans; font-size: 20px; font-weight: 450;"
            ).arg(checked ? "#2479B5" : "#111111"));
            toggle->setStyleSheet(QString(
                "#speedSourceSwitch { background: %1; border: none; border-radius: 13px; }"
            ).arg(checked ? "#2E89C9" : "#CBD3D9"));
        };
        connect(source, &QCheckBox::toggled, source,
                [updateAppearance, slide, thumb](bool checked) {
            updateAppearance(checked);
            slide->stop();
            slide->setStartValue(thumb->pos());
            slide->setEndValue(QPoint(checked ? 21 : 3, 3));
            slide->start();
        });
        updateAppearance(source->isChecked());
        QVBoxLayout *nameLayout = new QVBoxLayout;
        nameLayout->setSpacing(2);
        nameLayout->addWidget(name);
        QLabel *availability = new QLabel("未上报", source);
        availability->setAttribute(Qt::WA_TransparentForMouseEvents);
        availability->setStyleSheet("background: transparent; border: none; color: #888888; font-size: 13px;");
        nameLayout->addWidget(availability);
        m_availability.append(availability);
        sourceLayout->addLayout(nameLayout, 1);
        sourceLayout->addWidget(toggle);
        contentLayout->addWidget(source);
        m_sources.append(source);
        connect(source, &QCheckBox::clicked, this, [this, i] {
            emit sourcesChangeRequested(sourceMask() ^ (1u << i));
        });
    }
    contentLayout->addStretch();

    contentScrollArea->setWidget(contentArea);
    // Keep the viewport from covering the rounded bottom corners.
    contentArea->setAutoFillBackground(false);
    contentScrollArea->viewport()->setAutoFillBackground(false);
}

quint8 SpeedDetailPage::sourceMask() const
{
    quint8 mask = 0;
    for (int i = 0; i < m_sources.size(); ++i) {
        if (m_sources[i]->isChecked()) mask |= 1u << i;
    }
    return mask;
}

void SpeedDetailPage::setSourceMask(quint8 mask)
{
    for (int i = 0; i < m_sources.size(); ++i)
        m_sources[i]->setChecked((mask & (1u << i)) != 0);
}

void SpeedDetailPage::setEffectiveSources(quint8 mask)
{
    for (int i = 0; i < m_availability.size(); ++i)
        m_availability[i]->setText(mask & (1u << i) ? "有效" : "不可用");
}
