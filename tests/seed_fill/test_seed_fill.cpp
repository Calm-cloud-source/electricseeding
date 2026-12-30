// 说明：检查充种页面操作、设备状态及进度行为。
#include "../../src/seedfilldetailpage.h"

#include <QApplication>
#include <QLabel>
#include <QProgressBar>
#include <QScrollArea>
#include <QScrollBar>
#include <QTest>
#include <QToolButton>

#include <cstdio>

int main(int argc, char **argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QApplication app(argc, argv);
    SeedFillDetailPage page;
    page.setRowCount(8);
    page.resize(260, 736);
    page.show();
    QTest::qWait(100);

    QToolButton *fill = page.findChild<QToolButton *>("startSeedFillButton");
    QToolButton *clear = page.findChild<QToolButton *>("clearSeedButton");
    QWidget *overlay = page.findChild<QWidget *>("seedFillProgressOverlay");
    QLabel *title = page.findChild<QLabel *>("seedFillProgressTitle");
    QLabel *detail = page.findChild<QLabel *>("seedFillProgressDetail");
    QProgressBar *bar = page.findChild<QProgressBar *>("seedFillProgressBar");
    QScrollArea *scroll = page.findChild<QScrollArea *>("contentScrollArea");
    if (!fill || !clear || !overlay || !title || !detail || !bar || !scroll) return 2;
    scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
    QTest::qWait(100);

    int failures = 0;
    int actions = 0;
    quint32 lastMask = 0;
    quint8 lastAction = 255;
    QObject::connect(&page, &SeedFillDetailPage::seedActionRequested,
                     [&](quint32 mask, quint8 action) {
        ++actions;
        lastMask = mask;
        lastAction = action;
    });
    const auto check = [&](const char *name, bool ok) {
        std::printf("%s: %s\n", ok ? "PASS" : "FAIL", name);
        if (!ok) ++failures;
    };

    fill->click();
    check("fill sends the existing action for all configured rows immediately",
          actions == 1 && lastMask == 0xFF && lastAction == 0);
    check("progress is visible without disabling the button", !overlay->isHidden() && fill->isEnabled());
    check("progress overlay lets touch events reach the button",
          overlay->testAttribute(Qt::WA_TransparentForMouseEvents));
    QTest::qWait(650);
    check("progress advances with time", bar->value() >= 400 && bar->value() < 2000);
    page.grab().save("/tmp/electricseeding-qa/seed-fill-progress.png");

    const QPoint touchPoint = fill->mapToGlobal(fill->rect().center());
    QWidget *hit = page.childAt(page.mapFromGlobal(touchPoint));
    check("the visible progress does not intercept button input", hit == fill);
    if (hit == fill) {
        QTest::mouseClick(hit, Qt::LeftButton, Qt::NoModifier, hit->mapFromGlobal(touchPoint));
        QTest::qWait(200);
    }
    check("a second fill request restarts progress without blocking commands",
          actions == 2 && lastAction == 0 && bar->value() < 400);
    clear->click();
    check("clear still sends its original action and removes the timer",
          actions == 3 && lastMask == 0xFF && lastAction == 1 && overlay->isHidden());

    fill->click();
    QTest::qWait(5250);
    check("the progress reaches 100% after five seconds", bar->value() == 5000);
    check("completion is labeled as a five-second timer result",
          title->text() == QString::fromUtf8("充种完成")
              && detail->text() == QString::fromUtf8("5秒计时"));
    page.grab().save("/tmp/electricseeding-qa/seed-fill-complete.png");
    QTest::qWait(4300);
    check("completion notice dismisses and restores the fill button",
          overlay->isHidden() && fill->text() == QString::fromUtf8("一键充种"));
    return failures ? 1 : 0;
}
