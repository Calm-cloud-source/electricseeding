// 说明：检查测速源页面选择和应答期间的行为。
#include "../../src/speeddetailpage.h"

#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QScrollArea>
#include <QScroller>
#include <QtTest/QTest>
#include <iostream>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    SpeedDetailPage page;
    page.show();
    app.processEvents();
    auto *scroll = page.findChild<QScrollArea *>("contentScrollArea");
    if (!scroll || QScroller::hasScroller(scroll->viewport())) return 1;
    auto *pending = page.findChild<QLabel *>("speedSourcePendingLabel");
    if (!pending || !pending->isHidden()) return 1;
    page.setRequestPending(true);
    if (pending->isHidden()) return 1;
    page.setRequestPending(false);
    if (!pending->isHidden()) return 1;
    const char *names[] = {"wheelSpeedSource", "radarSpeedSource", "rtkSpeedSource"};
    QList<quint8> requests;
    QObject::connect(&page, &SpeedDetailPage::sourcesChangeRequested,
                     [&requests](quint8 mask) { requests.append(mask); });
    if (page.sourceMask() != 4) return 2;
    for (int i = 0; i < 3; ++i) {
        QCheckBox *source = page.findChild<QCheckBox *>(names[i]);
        QLabel *toggle = source ? source->findChild<QLabel *>("speedSourceSwitch") : nullptr;
        if (!source || source->width() < 230 || source->height() < 100 ||
            !toggle || toggle->width() < 60 || toggle->height() < 36) return 3;
        const QPoint points[] = {QPoint(5, 5), QPoint(40, 54), toggle->geometry().center()};
        for (const QPoint &point : points) {
            const QPoint global = source->mapToGlobal(point);
            QWidget *target = QApplication::widgetAt(global);
            if (target != source) return 4;
            const int before = requests.size();
            QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, target->mapFromGlobal(global));
            app.processEvents();
            if (requests.size() != before + 1 || requests.last() != (4 ^ (1u << i)) ||
                page.sourceMask() != 4) return 5;
        }
    }
    page.setSourceMask(3);
    if (page.sourceMask() != 3) return 6;
    if (app.arguments().contains("--preview") && !page.grab().save("/tmp/electricseeding-speed-29.png")) return 7;
    std::cout << "Speed source touch targets and request masks passed." << std::endl;
    return 0;
}
