#include "../../src/demowarnings.h"
#include "../../src/faultdetailpage.h"
#include "../../src/infodetailpage.h"
#include "../../src/language.h"

#include <QAbstractButton>
#include <QApplication>
#include <QDialog>
#include <QEventLoop>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QTimer>
#include <iostream>

static bool check(bool condition, const char *message)
{
    std::cout << (condition ? "PASS: " : "FAIL: ") << message << std::endl;
    return condition;
}

static void wait(int milliseconds)
{
    QEventLoop loop;
    QTimer::singleShot(milliseconds, &loop, &QEventLoop::quit);
    loop.exec();
}

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    Language::englishFlag() = app.arguments().contains("--english");
    QWidget window;
    window.resize(1280, 800);
    InfoDetailPage info(&window);
    FaultDetailPage faults(&window);
    faults.move(300, 0);
    window.show();
    info.show();
    faults.show();
    int resetRequests = 0;
    QObject::connect(&faults, &FaultDetailPage::machineFaultResetRequested, [&] { ++resetRequests; });
    QObject::connect(&faults, &FaultDetailPage::motorFaultResetRequested, [&] (quint32) { ++resetRequests; });
    info.setRemainingStatus(Language::text("正常"));
    info.setFertilizerWarning(0);
    faults.reportFault(0, 1, 0x000C, 0);
    wait(120);

    bool ok = true;
    QLabel *count = faults.findChild<QLabel *>("faultCount");
    QLabel *seedActual = info.findChild<QLabel *>("remainingStatusValue");
    QLabel *fertilizerActual = info.findChild<QLabel *>("fertilizerWarningValue");
    ok &= check(count && count->text() == "1", "real fault visible before simulated warnings");
    installDemoWarnings(&window, &info, &faults);
    QTimer *timer = window.findChild<QTimer *>("demoBinWarningTimer");
    ok &= check(timer && timer->isActive() && timer->isSingleShot() && timer->interval() == 30000,
                "one-shot 30-second timer starts automatically");
    ok &= check(!window.findChild<QDialog *>("demoBinWarningDialog") &&
                !info.findChild<QLabel *>("demoSeedLowBadge"), "no warning before timer");
    if (!timer || !count || !seedActual || !fertilizerActual) return 1;
    // 保留产品的 30 秒设置，仅在测试中缩短等待时间。
    timer->start(50);
    wait(150);
    QLabel *seedLow = info.findChild<QLabel *>("demoSeedLowBadge");
    QLabel *fertilizerLow = info.findChild<QLabel *>("demoFertilizerLowBadge");
    QPointer<QDialog> dialog = window.findChild<QDialog *>("demoBinWarningDialog");
    ok &= check(seedLow && fertilizerLow && seedLow->text() == Language::text("不足") &&
                fertilizerLow->text() == Language::text("不足"), "both information rows display low");
    ok &= check(seedActual->isHidden() && fertilizerActual->isHidden(), "simulated values cover only the display");
    ok &= check(faults.findChild<QWidget *>("demoSeedFaultCard") &&
                faults.findChild<QWidget *>("demoFertilizerFaultCard") && count->text() == "3",
                "both warning cards and display count coexist with real fault");
    ok &= check(dialog && dialog->isVisible() && !dialog->isModal(), "warning popup is non-modal");
    if (dialog) {
        for (QLabel *label : dialog->findChildren<QLabel *>())
            ok &= check(!label->text().contains(QString::fromUtf8("演示")) &&
                        !label->text().contains("Demo", Qt::CaseInsensitive), "popup has no demo label");
        if (qEnvironmentVariableIsSet("DEMO_TEST_SCREENSHOT")) dialog->grab().save(qgetenv("DEMO_TEST_SCREENSHOT"));
    }
    if (qEnvironmentVariableIsSet("DEMO_TEST_INFO_SCREENSHOT")) {
        auto *scroll = info.findChild<QScrollArea *>("contentScrollArea");
        if (scroll && seedLow) scroll->ensureWidgetVisible(seedLow);
        app.processEvents();
        info.grab().save(qgetenv("DEMO_TEST_INFO_SCREENSHOT"));
    }
    if (qEnvironmentVariableIsSet("DEMO_TEST_FAULT_SCREENSHOT"))
        faults.grab().save(qgetenv("DEMO_TEST_FAULT_SCREENSHOT"));
    info.setRemainingStatus(Language::text("不足"), true);
    info.setFertilizerWarning(1);
    ok &= check(seedActual->text() == Language::text("不足") && fertilizerActual->text() == Language::text("预警") &&
                seedActual->isHidden() && fertilizerActual->isHidden(), "real feedback still updates behind simulated display");
    ok &= check(faults.reportFault(0, 1, 0x000C, 1), "real fault can be cleared independently");
    wait(120);
    ok &= check(count->text() == "2" && faults.findChild<QWidget *>("demoSeedFaultCard") &&
                faults.findChild<QWidget *>("demoFertilizerFaultCard"), "simulated warnings survive real fault clear");
    auto *tabs = faults.findChild<QAbstractButton *>("slideButton");
    if (tabs) {
        tabs->click();
        wait(120);
        ok &= check(faults.findChild<QWidget *>("demoSeedHistoryCard") &&
                    faults.findChild<QWidget *>("demoFertilizerHistoryCard"),
                    "simulated warnings remain visible in history");
        auto *history = faults.findChild<QScrollArea *>("rightFaultList");
        ok &= check(history && history->widget() && history->widget()->findChildren<QLabel *>("faultName").size() == 2,
                    "real occurrence and clear history remain separate");
        tabs->click();
        wait(120);
    }
    ok &= check(tabs && faults.findChild<QWidget *>("demoSeedFaultCard") && count->text() == "2",
                "warning cards survive changing fault tabs");
    QPushButton *close = dialog ? dialog->findChild<QPushButton *>("demoWarningCloseButton") : nullptr;
    ok &= check(close && close->width() >= 44, "popup has touch-size close button");
    if (close) close->click();
    wait(40);
    ok &= check(!dialog || !dialog->isVisible(), "popup closes");
    ok &= check(!timer->isActive() && resetRequests == 0, "warning does not repeat or request device reset");
    return ok ? 0 : 1;
}
