#include "demowarnings.h"
#include "faultdetailpage.h"
#include "infodetailpage.h"
#include "language.h"

#include <QDialog>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

namespace {

// 隐藏原始反馈标签，模拟值只覆盖界面，原始标签仍可接收更新。
void addInfoBadge(QLabel *value, const char *name)
{
    if (!value || !value->parentWidget()) return;
    auto *layout = qobject_cast<QHBoxLayout *>(value->parentWidget()->layout());
    if (!layout) return;
    auto *badge = new QLabel(Language::text("不足"), value->parentWidget());
    badge->setObjectName(name);
    badge->setAlignment(Qt::AlignCenter);
    badge->setStyleSheet(
        "background: transparent; color: #EB292F; border: none;"
        "font-family: MiSans; font-size: 16px; font-weight: 380;");
    value->hide();
    layout->insertWidget(layout->indexOf(value), badge);
    badge->show();
}

// 演示卡片只放进页面布局，不写入真实故障表或历史。
void addFaultCard(QVBoxLayout *layout, const QString &message, const char *name, quint16 code)
{
    auto *card = new QWidget(layout->parentWidget());
    card->setObjectName(name);
    card->setProperty("demoWarningCard", true);
    card->setFixedSize(236, Language::englishFlag() ? 108 : 69);
    card->setStyleSheet(
        QString("#%1 { background: white; border: none;"
                "border-bottom: 1px solid rgba(0, 0, 0, 38); }").arg(name));
    auto *body = new QVBoxLayout(card);
    body->setContentsMargins(0, 12, 0, 12);
    body->setSpacing(4);
    auto *row = new QHBoxLayout;
    auto *machine = new QLabel(Language::text("整机") + " |", card);
    machine->setStyleSheet("background: transparent; border: none; color: black; font-size: 16px;");
    auto *title = new QLabel(message, card);
    title->setWordWrap(Language::englishFlag());
    title->setStyleSheet("background: transparent; border: none; color: black; font-size: 15px;");
    auto *level = new QLabel(Language::text("预警"), card);
    level->setStyleSheet("background: transparent; border: none; color: #FCB529; font-size: 16px;");
    row->addWidget(machine);
    row->addWidget(title, 1);
    row->addWidget(level);
    body->addLayout(row);
    const QString time = QDateTime::currentDateTime().toString("MM/dd HH:mm:ss") +
        QString("  0x%1").arg(code, 4, 16, QLatin1Char('0')).toUpper();
    auto *timeLabel = new QLabel(time, card);
    timeLabel->setStyleSheet("background: transparent; border: none; color: rgba(0, 0, 0, 102); font-size: 14px;");
    body->addWidget(timeLabel);
    layout->addWidget(card);
}

void showWarning(QWidget *window)
{
    auto *dialog = new QDialog(window, Qt::Dialog | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    dialog->setObjectName("demoBinWarningDialog");
    dialog->setWindowTitle(Language::text("余量不足提醒"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowModality(Qt::NonModal);
    dialog->setFixedSize(460, 290);
    dialog->setStyleSheet(
        "QDialog#demoBinWarningDialog { background: white; border: 2px solid #E9D8B6; border-radius: 14px; }");

    auto *body = new QVBoxLayout(dialog);
    body->setContentsMargins(24, 20, 24, 20);
    body->setSpacing(10);
    auto *header = new QHBoxLayout;
    auto *symbol = new QLabel("!", dialog);
    symbol->setFixedSize(38, 38);
    symbol->setAlignment(Qt::AlignCenter);
    symbol->setStyleSheet("background: #FFF0D6; color: #C97700; border: none; border-radius: 19px; font-size: 24px; font-weight: 700;");
    auto *heading = new QLabel(Language::text("余量不足提醒"), dialog);
    heading->setStyleSheet("color: #252525; border: none; font-size: 21px; font-weight: 600;");
    auto *close = new QPushButton(QString::fromUtf8("×"), dialog);
    close->setObjectName("demoWarningCloseButton");
    close->setAccessibleName(Language::text("关闭"));
    close->setFixedSize(44, 44);
    close->setStyleSheet("QPushButton { background: #F3F4F5; color: #59636C; border: none; border-radius: 22px; font-size: 26px; } QPushButton:pressed { background: #DDE2E5; }");
    QObject::connect(close, &QPushButton::clicked, dialog, &QDialog::close);
    header->addWidget(symbol);
    header->addSpacing(5);
    header->addWidget(heading, 1);
    header->addWidget(close);
    body->addLayout(header);

    body->addSpacing(8);
    for (const char *message : {"种箱余量不足", "肥箱余量不足"}) {
        auto *line = new QLabel(QString::fromUtf8("●  ") + Language::text(message), dialog);
        line->setStyleSheet("background: #FFF9EE; color: #7B4C0D; border: none; border-radius: 7px; padding: 7px 12px; font-size: 16px;");
        body->addWidget(line);
    }
    auto *explanation = new QLabel(Language::text("请检查种箱和肥箱余量。"), dialog);
    explanation->setWordWrap(true);
    explanation->setStyleSheet("color: #7C8287; border: none; font-size: 13px;");
    body->addWidget(explanation);
    dialog->move(window->mapToGlobal(QPoint((window->width() - dialog->width()) / 2,
                                            (window->height() - dialog->height()) / 2)));
    dialog->show();
}
}

void installDemoWarnings(QWidget *window, InfoDetailPage *info, FaultDetailPage *faults)
{
    QPointer<InfoDetailPage> guardedInfo(info);
    QPointer<FaultDetailPage> guardedFaults(faults);
    auto *timer = new QTimer(window);
    timer->setObjectName("demoBinWarningTimer");
    timer->setSingleShot(true);
    timer->setTimerType(Qt::PreciseTimer);
    timer->setInterval(30000);
    QObject::connect(timer, &QTimer::timeout, window, [window, guardedInfo, guardedFaults] {
        if (guardedInfo) {
            addInfoBadge(guardedInfo->findChild<QLabel *>("remainingStatusValue"), "demoSeedLowBadge");
            addInfoBadge(guardedInfo->findChild<QLabel *>("fertilizerWarningValue"), "demoFertilizerLowBadge");
        }
        if (guardedFaults) {
            auto *list = guardedFaults->findChild<QScrollArea *>("leftFaultList");
            auto *layout = list && list->widget() ? qobject_cast<QVBoxLayout *>(list->widget()->layout()) : nullptr;
            if (layout) {
                addFaultCard(layout, Language::text("种箱余量不足"), "demoSeedFaultCard", 0x000C);
                addFaultCard(layout, Language::text("肥箱余量不足"), "demoFertilizerFaultCard", 0x000D);
                auto *history = guardedFaults->findChild<QScrollArea *>("rightFaultList");
                auto *historyLayout = history && history->widget()
                    ? qobject_cast<QVBoxLayout *>(history->widget()->layout()) : nullptr;
                if (historyLayout) {
                    addFaultCard(historyLayout, Language::text("种箱余量不足"), "demoSeedHistoryCard", 0x000C);
                    addFaultCard(historyLayout, Language::text("肥箱余量不足"), "demoFertilizerHistoryCard", 0x000D);
                }
                auto *count = guardedFaults->findChild<QLabel *>("faultCount");
                const QString actual = count ? count->text() : QStringLiteral("0");
                guardedFaults->setProperty("demoDisplayFaultCount", 2);
                guardedFaults->setFaultCount(actual);
                auto *lastReport = guardedFaults->findChild<QLabel *>("lastFaultReportValue");
                if (lastReport) lastReport->setText(QDateTime::currentDateTime().toString("MM/dd\nHH:mm:ss"));
            }
        }
        showWarning(window);
    });
    timer->start();
}
