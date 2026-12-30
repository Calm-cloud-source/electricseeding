// 仅供演示版使用：在界面上显示模拟的余量不足提醒。
#pragma once

class QWidget;
class InfoDetailPage;
class FaultDetailPage;

void installDemoWarnings(QWidget *window, InfoDetailPage *info, FaultDetailPage *faults);
