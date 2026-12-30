// 模块说明：根据设备状态和运动数据计算并绘制播种轨迹。
#ifndef SEEDTRAJECTORYWIDGET_H
#define SEEDTRAJECTORYWIDGET_H

#include "rulecard.h"

#include <QElapsedTimer>
#include <QOpenGLExtraFunctions>
#include <QOpenGLWidget>
#include <QPoint>
#include <QVector>

#include <cstdint>
#include <cstddef>
#include <vector>
#include <array>
#include <deque>

class QMouseEvent;

class SeedTrajectoryWidget : public QOpenGLWidget, protected QOpenGLExtraFunctions {
    Q_OBJECT

public:
    static constexpr int kMaximumColorRules = 10;
    explicit SeedTrajectoryWidget(QWidget *parent = nullptr);
    ~SeedTrajectoryWidget() override;
    void setRules(const QVector<TrajectoryColorRule> &rules);
    void setRoundedFrameEnabled(bool enabled);
    void setSteeringRadians(double steeringRadians);
    void setMotion(double moveSpeedMps, bool seeding);
    void setSeedingParameters(int rows, double rowSpacingMeters, double plantSpacingMeters);
    void setSeedingRows(std::uint32_t mask);
    // 返回是否接收了一个新事件；停车时不绘制，但事件仍有效。
    bool markSeedingEvent(int row, std::uint8_t value, std::uint16_t code, std::uint8_t sequence);
    void resetHeading();

signals:
    void headingResetEnded();

protected:
    void initializeGL() override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;

private:
    unsigned int compileShader(unsigned int type, const char* source);
    unsigned int linkProgram(const char* vertexSource, const char* fragmentSource);
    void followCar();
    void advanceMotion();
    void appendWorldSeedPoint(double x, double y, int value, std::uint16_t code = 0);
    std::uint16_t colorIndexForValue(int value, std::uint16_t code) const;
    std::uint16_t normalColorIndex() const;
    void releaseGL();

    bool dragging_ = false;
    QPoint lastMouse_;
    bool following_ = true;
    double viewCenterX_ = 0.0;
    double viewDistance_ = 0.0;
    // Keep the scene scale independent of the implement's physical width.
    float pixelsPerMeter_ = 100.0f / 4.8f;
    // 后轴中点的世界坐标(米)，车身图片和横梁均以此为基准。
    double carX_ = 0.0;
    double carY_ = 0.0;
    double carHeading_ = 0.0;
    double steeringRadians_ = 0.0;
    bool headingResetting_ = false;
    // 累计有符号行驶距离(米)：前进增加、倒车减少，沿路径累计，转弯时不等于 carY_。
    // 用于累计里程超限检查；按株距生成点使用独立的seedPhase_。
    double carDistance_ = 0.0;
    double moveSpeedMps_ = 0.0;
    bool seeding_ = false; // 仅由主控整机状态1驱动，不单独推断农具位置。
    int seedingRows_ = 8;
    double rowSpacingMeters_ = 0.6;
    double plantSpacingMeters_ = 0.2;
    double seedPhase_ = 0.0; // 一个株距内已走过的比例，所有行共用，启停单行不改变横向对齐。
    std::uint32_t seedingMask_ = 0;
    std::deque<std::array<int, 3>> recentSeedEvents_; // 最近64个事件：行号、序号、故障码。
    QElapsedTimer frameClock_;
    std::vector<double> seeds_; // CPU保留双精度世界坐标。
    std::vector<float> seedVertices_; // GPU只接收相对相机的坐标，最多5000点。
    std::vector<std::array<float, 3>> seedColors_; // 生成时确定RGB，修改规则不改变旧点。
    std::vector<bool> seedAbnormal_; // 异常色最后绘制，避免被正常点遮挡。
    std::size_t firstSeedIndex_ = 0;
    QVector<TrajectoryColorRule> rules_;
    bool seedsDirty_ = false;
    bool glReady_ = false;
    bool roundedFrameEnabled_ = true;

    unsigned int carProgram_ = 0;
    unsigned int gridProgram_ = 0;
    unsigned int seedProgram_ = 0;
    unsigned int frameProgram_ = 0;
    unsigned int carTexture_ = 0;
    unsigned int carVAO_ = 0;
    unsigned int carVBO_ = 0;
    unsigned int gridVAO_ = 0;
    unsigned int seedVAO_ = 0;
    unsigned int seedVBO_ = 0;
    unsigned int seedColorVBO_ = 0;
    unsigned int seedOrderEBO_ = 0;

};

#endif
