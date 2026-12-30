// 模块说明：根据设备状态和运动数据计算并绘制播种轨迹。
#include "language.h"
#include "seedtrajectorywidget.h"

#include <QMouseEvent>
#include <QOpenGLContext>
#include <QSurfaceFormat>
#include <QImage>
#include <QIcon>
#include <QPainter>
#include <QToolButton>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>
#include <algorithm>

#include <spdlog/spdlog.h>

constexpr int SeedTrajectoryWidget::kMaximumColorRules;

constexpr float kCarSize = 100.0f;
// seeder_1D.png 高 104 像素：后轴位于第 58 行，横梁位于第 88 行。
// 图片局部坐标以中心为 0，前方为正；绘图和落点共用这两个偏移。
constexpr float kRearAxleOffset = 0.5f - 58.0f / 104.0f;
constexpr float kBeamOffset = 0.5f - 88.0f / 104.0f;
constexpr float kSeedSize = 7.0f;
constexpr double kPi = 3.14159265358979323846;
constexpr double kWheelbaseMeters = 2.8; // 沿用原演示的轴距。
constexpr double kHeadingResetRate = 20.0 * kPi / 180.0; // 回正速度上限：20°/秒。
constexpr std::size_t kMaximumSeedPoints = 5000;
constexpr int kNormalSeedPoint = -1; // 内部类别标记，不参与任何数值比较。
// 一万亿米内仍保留亚毫米级double分辨率，超出后停止绘图运动，避免数值继续增长。
constexpr double kMaximumDistanceMeters = 1.0e12;

static bool isValidMeters(double value) {
    return std::isfinite(value) && std::abs(value) <= kMaximumDistanceMeters;
}

// 着色器工具
// 编译指定类型的 OpenGL 着色器并检查结果。
GLuint SeedTrajectoryWidget::compileShader(GLenum type, const char* src) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        spdlog::error("Shader compile error: {}", log);
    }
    return shader;
}

// 链接顶点和片段着色器，生成绘图程序。
GLuint SeedTrajectoryWidget::linkProgram(const char* vsSrc, const char* fsSrc) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fsSrc);

    GLuint program = glCreateProgram();
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);

    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        spdlog::error("Program link error: {}", log);
    }
    glDeleteShader(vs);
    glDeleteShader(fs);
    return program;
}

const char* kCarVertexShader = R"GLSL(#version 300 es
layout (location = 0) in vec2 aOffset;
out vec2 vTexCoord;

uniform vec2 uViewportSizePixel;

uniform float uPixelsPerMeter;
uniform float uSpriteSize;
uniform float uRearAxleOffset;
uniform vec2 uCarPosition;
uniform float uHeading;

void main() {
    float c = cos(uHeading);
    float s = sin(uHeading);
    vec2 center = uViewportSizePixel * 0.5 + uCarPosition * uPixelsPerMeter;
    vec2 offsetFromAxle = aOffset - vec2(0.0, uRearAxleOffset);
    vec2 pixelPosition = center + mat2(c, -s, s, c) * offsetFromAxle * uSpriteSize;
    gl_Position = vec4(pixelPosition / uViewportSizePixel * 2.0 - 1.0, 0.0, 1.0);
    vTexCoord = vec2(aOffset.x + 0.5, 0.5 - aOffset.y);
}
)GLSL";


const char* kCarFragmentShader = R"GLSL(#version 300 es
precision mediump float;
out vec4 FragColor;
in vec2 vTexCoord;
uniform sampler2D uCarTexture;
void main() {
    FragColor = texture(uCarTexture, vTexCoord);
}
)GLSL";

const char* kGridVertexShader = R"GLSL(#version 300 es
void main() {
    vec2 clip[3] = vec2[3](
        vec2(-1.0, -1.0),
        vec2( 3.0, -1.0),
        vec2(-1.0,  3.0)
    );
    gl_Position = vec4(clip[gl_VertexID], 0.0, 1.0);
}
)GLSL";

const char* kGridFragmentShader = R"GLSL(#version 300 es
precision highp float;
out vec4 FragColor;
uniform vec2 uViewportSizePixel;
uniform vec2 uScreenOffset;
uniform float uPixelsPerMeter;
uniform float uDevicePixelRatio;

void main() {
    vec2 origin = uViewportSizePixel * 0.5 + uScreenOffset * uPixelsPerMeter;
    origin.y -= 56.0 * uDevicePixelRatio;
    float spacing = 48.0 * uDevicePixelRatio;
    vec2 grid = (gl_FragCoord.xy - origin) / spacing;
    vec2 distanceToLine = min(fract(grid), 1.0 - fract(grid)) * spacing;
    float line = clamp(0.5 * uDevicePixelRatio + 0.5
                       - min(distanceToLine.x, distanceToLine.y), 0.0, 1.0);
    vec2 majorGrid = grid / 5.0;
    vec2 majorDistance = min(fract(majorGrid), 1.0 - fract(majorGrid)) * spacing * 5.0;
    float majorLine = clamp(0.5 * uDevicePixelRatio + 0.5
                            - min(majorDistance.x, majorDistance.y), 0.0, 1.0);
    float vertical = clamp(gl_FragCoord.y / uViewportSizePixel.y, 0.0, 1.0);
    vec3 surface = mix(vec3(0.965, 0.978, 0.968), vec3(0.990, 0.994, 0.989), vertical);
    surface -= line * vec3(0.027, 0.030, 0.027);
    surface -= majorLine * vec3(0.018, 0.020, 0.018);
    FragColor = vec4(surface, 1.0);
}
)GLSL";



// Multiply the completed frame by an antialiased 12px rounded rectangle.
// This clips the grid, vehicle and seed points together, including exports.
const char* kFrameFragmentShader = R"GLSL(#version 300 es
precision mediump float;
out vec4 FragColor;
uniform vec2 uViewportSizePixel;
uniform float uDevicePixelRatio;
void main() {
    vec2 halfSize = uViewportSizePixel * 0.5;
    float radius = 12.0 * uDevicePixelRatio;
    vec2 corner = abs(gl_FragCoord.xy - halfSize) - (halfSize - vec2(radius));
    float distance = length(max(corner, vec2(0.0)))
                     + min(max(corner.x, corner.y), 0.0) - radius;
    float coverage = 1.0 - smoothstep(-0.5, 0.5, distance);
    FragColor = vec4(0.0, 0.0, 0.0, coverage);
}
)GLSL";

const char* kSeedVertexShader = R"GLSL(#version 300 es
layout (location = 0) in vec2 aPos;
layout (location = 1) in vec3 aColor;
out vec3 vColor;
uniform vec2  uViewportSizePixel;

uniform float uPixelsPerMeter;
uniform highp float uPointSize;


void main() {

    float pixelX = uViewportSizePixel.x * 0.5 + aPos.x * uPixelsPerMeter;
    float pixelY = uViewportSizePixel.y * 0.5 + aPos.y * uPixelsPerMeter;

    vec2 clipPosition = vec2(pixelX / uViewportSizePixel.x * 2.0 - 1.0, pixelY / uViewportSizePixel.y * 2.0 - 1.0);

    gl_Position  = vec4(clipPosition, 0.0, 1.0);
    gl_PointSize = uPointSize;
    vColor = aColor;
}
)GLSL";


const char* kSeedFragmentShader = R"GLSL(#version 300 es
precision mediump float;
in vec3 vColor;
out vec4 FragColor;
uniform highp float uPointSize;

void main() {
    float distanceFromCenter = length(gl_PointCoord - vec2(0.5));
    float feather = 1.0 / uPointSize;
    if (distanceFromCenter > 0.5)
        discard;
    FragColor = vec4(vColor, 1.0 - smoothstep(0.5 - feather, 0.5, distanceFromCenter));
}
)GLSL";


// 初始化轨迹数据、颜色规则、控制按钮和刷新计时器。
SeedTrajectoryWidget::SeedTrajectoryWidget(QWidget *parent)
    : QOpenGLWidget(parent)
{
    setObjectName("seedingTrackChart");
    setUpdateBehavior(QOpenGLWidget::NoPartialUpdate);
    setCursor(Qt::OpenHandCursor);
    seeds_.reserve(kMaximumSeedPoints * 2);
    seedVertices_.reserve(kMaximumSeedPoints * 2);
    seedColors_.reserve(kMaximumSeedPoints);
    seedAbnormal_.reserve(kMaximumSeedPoints);
    rules_.append(TrajectoryColorRule(QColor("#9DA2A8"))); // 尚未设置规则时的默认兜底色。

    QSurfaceFormat format;
    format.setRenderableType(QSurfaceFormat::OpenGLES);
    format.setVersion(3, 0);
    format.setAlphaBufferSize(8);
    setFormat(format);

    QToolButton *centerButton = new QToolButton(this);
    centerButton->setObjectName("centerVehicleButton");
    centerButton->setIcon(QIcon(":/images/location.png"));
    centerButton->setIconSize(QSize(24, 24));
    centerButton->setAccessibleName(Language::text("小车回中"));
    centerButton->setFixedSize(48, 40);
    centerButton->setCursor(Qt::PointingHandCursor);
    centerButton->setAttribute(Qt::WA_NoMousePropagation);
    centerButton->setStyleSheet(
        "QToolButton { background: white; color: #294B39; border: 1px solid #C7DBCE;"
        "border-radius: 8px; font-family: MiSans; font-size: 16px; }"
        "QToolButton:hover { background: #F9F9F9; }"
        "QToolButton:pressed { background: #EAEFF2; }");
    connect(centerButton, &QToolButton::clicked, this, &SeedTrajectoryWidget::followCar);

    QVBoxLayout *controls = new QVBoxLayout(this);
    controls->setContentsMargins(16, 16, 16, 16);
    controls->addStretch();
    controls->addWidget(centerButton, 0, Qt::AlignRight);

    QTimer *refreshTimer = new QTimer(this);
    connect(refreshTimer, &QTimer::timeout, this, [this] { update(); });
    refreshTimer->start(16);
}

SeedTrajectoryWidget::~SeedTrajectoryWidget()
{
    if (context()) {
        makeCurrent();
        releaseGL();
        doneCurrent();
    }
}

// 应用轨迹颜色规则并保留默认颜色。
void SeedTrajectoryWidget::setRules(const QVector<TrajectoryColorRule> &rules)
{
    // 最后一项为兜底色；最多10条比较规则，始终保留调用方指定的兜底色。
    rules_ = rules.mid(0, qMin(kMaximumColorRules, qMax(0, rules.size() - 1)));
    rules_.append(rules.isEmpty() ? TrajectoryColorRule(QColor("#9DA2A8")) : rules.last());
    update();
}

// 保存世界坐标中的播种点；缓存满时复用最早位置。
void SeedTrajectoryWidget::appendWorldSeedPoint(double x, double y, int value, std::uint16_t code)
{
    if (!isValidMeters(x) || !isValidMeters(y)) return;
    const auto colorIndex = colorIndexForValue(value, code);
    const QColor &color = rules_[colorIndex].color;
    const std::array<float, 3> rgb{{float(color.redF()), float(color.greenF()), float(color.blueF())}};
    const bool abnormal = colorIndex != normalColorIndex();
    if (seedColors_.empty())
        spdlog::info("Trajectory first point: x={} y={} color={} rows={} mask=0x{:05X}",
                     x, y, colorIndex, seedingRows_, seedingMask_);

    if (seedColors_.size() < kMaximumSeedPoints) {
        seeds_.push_back(x);
        seeds_.push_back(y);
        seedColors_.push_back(rgb);
        seedAbnormal_.push_back(abnormal);
    } else {
        // Reuse the oldest slot so the trajectory cache stays bounded.
        seeds_[firstSeedIndex_ * 2] = x;
        seeds_[firstSeedIndex_ * 2 + 1] = y;
        seedColors_[firstSeedIndex_] = rgb;
        seedAbnormal_[firstSeedIndex_] = abnormal;
        firstSeedIndex_ = (firstSeedIndex_ + 1) % kMaximumSeedPoints;
    }
    seedsDirty_ = true;
}

// 先结算旧运动状态，再应用新的转向角。
void SeedTrajectoryWidget::setSteeringRadians(double steeringRadians)
{
    if (!std::isfinite(steeringRadians)) return;
    advanceMotion();
    if (steeringRadians != steeringRadians_) headingResetting_ = false;
    steeringRadians_ = steeringRadians;
    update();
}

// 切换轨迹区域边框样式。
void SeedTrajectoryWidget::setRoundedFrameEnabled(bool enabled)
{
    roundedFrameEnabled_ = enabled;
    update();
}

// 先结算旧速度，再更新速度与播种状态。
void SeedTrajectoryWidget::setMotion(double moveSpeedMps, bool seeding)
{
    if (!std::isfinite(moveSpeedMps)) return;
    // 先用旧车速结算到此刻，再切换，避免新车速覆盖变速前的时间。
    advanceMotion();
    if (moveSpeedMps_ != moveSpeedMps || seeding_ != seeding)
        spdlog::info("Trajectory motion: speed_mps={} seeding={} rows={} mask=0x{:05X}",
                     moveSpeedMps, seeding, seedingRows_, seedingMask_);
    const bool stopReset = headingResetting_
        && (std::abs(moveSpeedMps) < std::abs(moveSpeedMps_)
            || (moveSpeedMps < 0) != (moveSpeedMps_ < 0));
    moveSpeedMps_ = moveSpeedMps;
    seeding_ = seeding;
    if (stopReset) {
        headingResetting_ = false;
        steeringRadians_ = 0.0f;
        emit headingResetEnded();
    }
    update();
}

// 校验并更新行数、行距、株距，处理行数变化后的旧事件。
void SeedTrajectoryWidget::setSeedingParameters(int rows, double rowSpacingMeters, double plantSpacingMeters)
{
    if (rows < 1 || rows > 18 || !isValidMeters(rowSpacingMeters) || rowSpacingMeters <= 0
        || !std::isfinite(plantSpacingMeters) || plantSpacingMeters < 0.001 || plantSpacingMeters > 65.534) return;
    advanceMotion();
    if (plantSpacingMeters_ != plantSpacingMeters) seedPhase_ = 0.0;
    if (rows != seedingRows_) {
        const int retainedRows = qMin(rows, seedingRows_);
        // 行状态由MainContentWidget统一失效；这里只限制有效行范围，不能重复清掉已收到的新行反馈。
        seedingMask_ &= (1u << rows) - 1u;
        recentSeedEvents_.erase(std::remove_if(recentSeedEvents_.begin(), recentSeedEvents_.end(),
            [retainedRows](const std::array<int, 3> &event) { return event[0] > retainedRows; }),
            recentSeedEvents_.end());
    }
    seedingRows_ = rows;
    rowSpacingMeters_ = rowSpacingMeters;
    plantSpacingMeters_ = plantSpacingMeters;
    spdlog::info("Trajectory parameters: rows={} row_spacing_m={} plant_spacing_m={} mask=0x{:05X}",
                 rows, rowSpacingMeters, plantSpacingMeters, seedingMask_);
}

// 更新允许产生轨迹点的行位图。
void SeedTrajectoryWidget::setSeedingRows(std::uint32_t mask)
{
    if (seedingMask_ == mask) return;
    advanceMotion();
    seedingMask_ = mask & 0x3FFFFu;
    spdlog::info("Trajectory rows: mask=0x{:05X} rows={} seeding={} speed_mps={}",
                 seedingMask_, seedingRows_, seeding_, moveSpeedMps_);
}

// 按漏播或多播事件匹配颜色规则。
std::uint16_t SeedTrajectoryWidget::colorIndexForValue(int value, std::uint16_t code) const
{
    if (value == kNormalSeedPoint || (code != 0x0011 && code != 0x0012)) return normalColorIndex();
    // 漏播只比较“小于”，多播只比较“大于”，两类事件不串用颜色规则。
    const int comparison = code == 0x0011 ? 1 : 0;
    const int ruleCount = qMin(kMaximumColorRules, qMax(0, rules_.size() - 1));
    for (int i = 0; i < ruleCount; ++i) {
        const auto &rule = rules_[i];
        if (rule.comparison != comparison) continue;
        if (comparison == 0 ? value > rule.value : value < rule.value) return i;
    }
    return normalColorIndex(); // 异常报文也没有匹配时，按正常点处理。
}

// 查找正常播种点颜色，缺省时使用备用颜色。
std::uint16_t SeedTrajectoryWidget::normalColorIndex() const
{
    const int ruleCount = qMin(kMaximumColorRules, qMax(0, rules_.size() - 1));
    for (int i = 0; i < ruleCount; ++i)
        if (rules_[i].comparison == 2) return i; // 等于规则只指定正常色，其数值不参与判断。
    return ruleCount; // 没有等于规则时，使用配置中的备用颜色。
}

// 对异常事件去重，在满足播种、行驶和行运行条件时画点。
bool SeedTrajectoryWidget::markSeedingEvent(int row, std::uint8_t value, std::uint16_t code, std::uint8_t sequence)
{
    if (row < 1 || row > seedingRows_) return false;
    const int index = row - 1;
    const std::array<int, 3> key{{row, sequence, code}};
    if (std::find(recentSeedEvents_.begin(), recentSeedEvents_.end(), key) != recentSeedEvents_.end()) return false;
    advanceMotion(); // 已经走过的距离仍按此前状态绘制，不把刚收到的异常涂到过去。
    recentSeedEvents_.push_back(key);
    if (recentSeedEvents_.size() > 64) recentSeedEvents_.pop_front();
    // 非播种、停车或该行未运行时只保留故障记录，不画点，也不延迟到起步后补画。
    if (!seeding_ || moveSpeedMps_ <= 0.0 || !(seedingMask_ & (1u << index))) return true;
    const double s = std::sin(carHeading_), c = std::cos(carHeading_);
    const double beam = (kBeamOffset - kRearAxleOffset) * kCarSize / pixelsPerMeter_;
    const double lateral = (index - (seedingRows_ - 1) * 0.5) * rowSpacingMeters_;
    appendWorldSeedPoint(carX_ + beam * s + lateral * c,
                         carY_ + beam * c - lateral * s, value, code);
    update();
    return true;
}

// 开始航向回正过程。
void SeedTrajectoryWidget::resetHeading()
{
    advanceMotion();
    headingResetting_ = moveSpeedMps_ != 0.0f;
    update();
}

// 让视角重新跟随车辆位置。
void SeedTrajectoryWidget::followCar()
{
    following_ = true;
    viewCenterX_ = -carX_;
    viewDistance_ = carY_;
    update();
}


// 创建着色器、纹理和轨迹绘制所需的 GPU 资源。
void SeedTrajectoryWidget::initializeGL()
{

    initializeOpenGLFunctions();

    spdlog::info("OpenGL Version : {}", reinterpret_cast<const char *>(glGetString(GL_VERSION)));
    spdlog::info("GLSL Version   : {}", reinterpret_cast<const char *>(glGetString(GL_SHADING_LANGUAGE_VERSION)));
    spdlog::info("Vendor         : {}", reinterpret_cast<const char *>(glGetString(GL_VENDOR)));
    spdlog::info("Renderer       : {}", reinterpret_cast<const char *>(glGetString(GL_RENDERER)));

    connect(context(), &QOpenGLContext::aboutToBeDestroyed, this, [this] {
        makeCurrent();
        releaseGL();
        doneCurrent();
    }, Qt::DirectConnection);

    carProgram_ = linkProgram(kCarVertexShader, kCarFragmentShader);
    gridProgram_ = linkProgram(kGridVertexShader, kGridFragmentShader);
    seedProgram_ = linkProgram(kSeedVertexShader, kSeedFragmentShader);
    frameProgram_ = linkProgram(kGridVertexShader, kFrameFragmentShader);

    QImage image(":/images/seeder_1D.png");
    if (image.isNull()) {
        spdlog::error("Cannot load :/images/seeder_1D.png");
    } else {
        image = image.convertToFormat(QImage::Format_RGBA8888);
        glGenTextures(1, &carTexture_);
        glBindTexture(GL_TEXTURE_2D, carTexture_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width(), image.height(), 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }

    glGenVertexArrays(1, &carVAO_);
    glGenBuffers(1, &carVBO_);
    glBindVertexArray(carVAO_);
    glBindBuffer(GL_ARRAY_BUFFER, carVBO_);
    // Rotate the sprite's geometry so the implement can extend beyond its
    // unrotated 100px square without being clipped by point rasterization.
    const float carVertices[] = {
        -0.5f, -0.5f, 0.5f, -0.5f, 0.5f, 0.5f,
        -0.5f, -0.5f, 0.5f,  0.5f, -0.5f, 0.5f
    };
    glBufferData(GL_ARRAY_BUFFER, sizeof(carVertices), carVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);

    glGenVertexArrays(1, &gridVAO_);

    glGenVertexArrays(1, &seedVAO_);
    glGenBuffers(1, &seedVBO_);
    glGenBuffers(1, &seedColorVBO_);
    glGenBuffers(1, &seedOrderEBO_);
    glBindVertexArray(seedVAO_);
    glBindBuffer(GL_ARRAY_BUFFER, seedVBO_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, seedColorVBO_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(std::array<float, 3>), nullptr);
    glEnableVertexAttribArray(1);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, seedOrderEBO_);

    glUseProgram(carProgram_);
    glUniform1i(glGetUniformLocation(carProgram_, "uCarTexture"), 0);
    glUniform1f(glGetUniformLocation(carProgram_, "uPixelsPerMeter"), pixelsPerMeter_);
    glUniform1f(glGetUniformLocation(carProgram_, "uSpriteSize"), kCarSize);
    glUniform1f(glGetUniformLocation(carProgram_, "uRearAxleOffset"), kRearAxleOffset);
    glUseProgram(gridProgram_);
    glUniform1f(glGetUniformLocation(gridProgram_, "uPixelsPerMeter"), pixelsPerMeter_);
    glUseProgram(seedProgram_);
    glUniform1f(glGetUniformLocation(seedProgram_, "uPixelsPerMeter"), pixelsPerMeter_);
    glUniform1f(glGetUniformLocation(seedProgram_, "uPointSize"), kSeedSize);
    glReady_ = true;
}

// 按经过时间、速度和转向推进位置，并根据株距生成轨迹点。
void SeedTrajectoryWidget::advanceMotion()
{
    const double dt = frameClock_.isValid()
        ? frameClock_.nsecsElapsed() / 1000000000.0 : 0.0;
    frameClock_.start();
    if (dt <= 0.0) return;

    const double distance = moveSpeedMps_ * dt;
    const double startX = carX_;
    const double startY = carY_;
    const double startHeading = carHeading_;

    // 转向角 δ 控制持续转弯：朝向增量 Δθ = (v / 轴距) * tan(δ) * dt。
    // 以后轴中点计算位移，使用本帧中间朝向；δ=0 沿当前朝向直行，v=0 不转动。
    double headingDelta = distance * std::tan(steeringRadians_) / kWheelbaseMeters;
    if (headingResetting_) {
        // 每帧回正量受速度上限约束，也不超过当前车速以最大转向角 25° 能转过的角度。
        const double maxStep = qMin(kHeadingResetRate * dt,
            std::abs(distance) * std::tan(25.0 * kPi / 180.0) / kWheelbaseMeters);
        headingDelta = qBound(-maxStep, -carHeading_, maxStep);
        if (std::abs(carHeading_) <= maxStep) {
            headingResetting_ = false;
            steeringRadians_ = 0.0f;
            emit headingResetEnded();
        }
    }
    const double movementHeading = carHeading_ + headingDelta * 0.5;
    // 累计距离 += 速度(米/秒) * dt(秒)，保留速度符号，与转弯后的世界坐标分开计算。
    const double nextDistance = carDistance_ + distance;
    const double nextX = carX_ + distance * std::sin(movementHeading);
    const double nextY = carY_ + distance * std::cos(movementHeading);
    // 先检查再提交，NaN/Inf及越界值都不能污染已有坐标和轨迹。
    if (!isValidMeters(nextDistance) || !isValidMeters(nextX) || !isValidMeters(nextY)) {
        moveSpeedMps_ = 0.0;
        if (headingResetting_) {
            headingResetting_ = false;
            emit headingResetEnded();
        }
        spdlog::error("Trajectory motion stopped: coordinate or distance out of range");
        return;
    }
    carDistance_ = nextDistance;
    carX_ = nextX;
    carY_ = nextY;
    carHeading_ = std::remainder(carHeading_ + headingDelta, 2.0 * kPi);

    // 只有播种状态且向前行驶时才按距离推算正常轨迹点。
    if (seeding_ && distance > 0.0) {
        // T=L/v，等价于每帧推进 distance/L 个下种周期。按实际跨过的株距补点，不依赖CAN包间隔。
        const double oldPhase = seedPhase_;
        const double cycles = oldPhase + distance / plantSpacingMeters_;
        const double wholeCycles = std::floor(cycles + 1.0e-9);
        seedPhase_ = qMax(0.0, cycles - wholeCycles);
        int activeRows = 0;
        for (int row = 0; row < seedingRows_; ++row)
            if (seedingMask_ & (1u << row)) ++activeRows;
        if (activeRows && wholeCycles >= 1.0) {
            // 恢复窗口或长帧只生成缓存能保留的最新批次，避免一次补点阻塞界面。
            const int batches = static_cast<int>(qMin(wholeCycles,
                std::ceil(double(kMaximumSeedPoints) / activeRows)));
            const double beam = (kBeamOffset - kRearAxleOffset) * kCarSize / pixelsPerMeter_;
            for (int batch = 0; batch < batches; ++batch) {
                const double traveled = (wholeCycles - batches + 1 + batch - oldPhase) * plantSpacingMeters_;
                const double fraction = qBound(0.0, traveled / distance, 1.0);
                const double heading = startHeading + headingDelta * fraction;
                const double s = std::sin(heading), c = std::cos(heading);
                const double x = startX + (carX_ - startX) * fraction;
                const double y = startY + (carY_ - startY) * fraction;
                for (int row = 0; row < seedingRows_; ++row) {
                    if (!(seedingMask_ & (1u << row))) continue;
                    const double lateral = (row - (seedingRows_ - 1) * 0.5) * rowSpacingMeters_;
                    appendWorldSeedPoint(x + beam * s + lateral * c,
                                         y + beam * c - lateral * s, kNormalSeedPoint);
                }
            }
        }
    }

    if (following_) {
        // 视角用约 0.2 秒追随车辆，保留可见位移，避免后轴像钉在屏幕中心。
        const double followFactor = 1.0 - std::exp(-5.0 * dt);
        viewCenterX_ += (-carX_ - viewCenterX_) * followFactor;
        viewDistance_ += (carY_ - viewDistance_) * followFactor;
    }

}

// 绘制网格、车辆和播种点，并更新必要的 GPU 数据。
void SeedTrajectoryWidget::paintGL()
{
    advanceMotion();
    if (!glReady_) return;
    const float scale = static_cast<float>(devicePixelRatioF());
    const float viewportWidth = width() * scale;
    const float viewportHeight = height() * scale;
    if (viewportWidth <= 0 || viewportHeight <= 0) return;

    glViewport(0, 0, static_cast<int>(viewportWidth), static_cast<int>(viewportHeight));
    glClearColor(0.957f, 0.957f, 0.957f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_BLEND);

    if (seedsDirty_) {
        // 异常颜色后画，避免密集的正常点盖住漏播、多播标记。
        // Visit retained points from oldest to newest, including after the cache wraps.
        std::vector<GLuint> drawOrder;
        drawOrder.reserve(seedColors_.size());
        for (int pass = 0; pass < 2; ++pass) {
            for (std::size_t offset = 0; offset < seedColors_.size(); ++offset) {
                const std::size_t index = (firstSeedIndex_ + offset) % seedColors_.size();
                if (seedAbnormal_[index] == (pass == 1))
                    drawOrder.push_back(static_cast<GLuint>(index));
            }
        }
        glBindVertexArray(seedVAO_);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, seedOrderEBO_);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, static_cast<GLsizeiptr>(drawOrder.size() * sizeof(GLuint)),
                     drawOrder.data(), GL_DYNAMIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, seedColorVBO_);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(seedColors_.size() * sizeof(std::array<float, 3>)),
                     seedColors_.data(), GL_DYNAMIC_DRAW);
        seedsDirty_ = false;
    }
    // 在CPU用double先减去相机位置，再转float，避免GPU对两个大数做减法丢失精度。
    // 屏外点限制在可视范围之外，防止极远坐标转float或乘像素比例时溢出。
    const double clipDistance = (qMax(viewportWidth, viewportHeight) + kCarSize * scale)
                              / (pixelsPerMeter_ * scale);
    const auto toVertex = [clipDistance](double value) {
        return static_cast<float>(qBound(-clipDistance, value, clipDistance));
    };
    seedVertices_.resize(seeds_.size());
    for (std::size_t index = 0; index < seeds_.size(); index += 2) {
        seedVertices_[index] = toVertex(seeds_[index] + viewCenterX_);
        seedVertices_[index + 1] = toVertex(seeds_[index + 1] - viewDistance_);
    }
    glBindBuffer(GL_ARRAY_BUFFER, seedVBO_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(seedVertices_.size() * sizeof(float)),
                 seedVertices_.data(), GL_STREAM_DRAW);

    glUseProgram(gridProgram_);
    glUniform2f(glGetUniformLocation(gridProgram_, "uViewportSizePixel"), viewportWidth, viewportHeight);
    // 网格每48逻辑像素重复，只传一个周期内的偏移，避免长距离行驶后精度下降。
    const double gridPeriodMeters = 48.0 / pixelsPerMeter_;
    glUniform2f(glGetUniformLocation(gridProgram_, "uScreenOffset"),
                std::fmod(viewCenterX_, gridPeriodMeters),
                std::fmod(-viewDistance_, gridPeriodMeters));
    glUniform1f(glGetUniformLocation(gridProgram_, "uPixelsPerMeter"), pixelsPerMeter_ * scale);
    glUniform1f(glGetUniformLocation(gridProgram_, "uDevicePixelRatio"), scale);
    glBindVertexArray(gridVAO_);
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // Blend the circular edge coverage over the grid instead of writing a hard pixel edge.
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(seedProgram_);
    glUniform2f(glGetUniformLocation(seedProgram_, "uViewportSizePixel"), viewportWidth, viewportHeight);
    glUniform1f(glGetUniformLocation(seedProgram_, "uPixelsPerMeter"), pixelsPerMeter_ * scale);
    glUniform1f(glGetUniformLocation(seedProgram_, "uPointSize"), kSeedSize * scale);
    glBindVertexArray(seedVAO_);
    glDrawElements(GL_POINTS, static_cast<GLsizei>(seedColors_.size()), GL_UNSIGNED_INT, nullptr);

    glUseProgram(carProgram_);
    glUniform2f(glGetUniformLocation(carProgram_, "uViewportSizePixel"), viewportWidth, viewportHeight);
    glUniform1f(glGetUniformLocation(carProgram_, "uPixelsPerMeter"), pixelsPerMeter_ * scale);
    glUniform1f(glGetUniformLocation(carProgram_, "uSpriteSize"), kCarSize * scale);
    glUniform2f(glGetUniformLocation(carProgram_, "uCarPosition"),
                toVertex(carX_ + viewCenterX_), toVertex(carY_ - viewDistance_));
    glUniform1f(glGetUniformLocation(carProgram_, "uHeading"), carHeading_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, carTexture_);
    glBindVertexArray(carVAO_);
    glDrawArrays(GL_TRIANGLES, 0, 6);


    if (roundedFrameEnabled_) {
        glUseProgram(frameProgram_);
        glUniform2f(glGetUniformLocation(frameProgram_, "uViewportSizePixel"), viewportWidth, viewportHeight);
        glUniform1f(glGetUniformLocation(frameProgram_, "uDevicePixelRatio"), scale);
        glBlendFunc(GL_ZERO, GL_SRC_ALPHA);
        glBindVertexArray(gridVAO_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    glDisable(GL_BLEND);

    if (roundedFrameEnabled_) {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(Qt::white, 3));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(QRectF(1.5, 1.5, width() - 3, height() - 3), 10.5, 10.5);
    }
}

// 开始处理用户拖动画面的操作。
void SeedTrajectoryWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragging_ = true;
        lastMouse_ = event->pos();
        event->accept();
    } else {
        QOpenGLWidget::mousePressEvent(event);
    }
}

// 根据拖动距离平移轨迹视图。
void SeedTrajectoryWidget::mouseMoveEvent(QMouseEvent* event) {
    if (dragging_) {
        const QPoint delta = event->pos() - lastMouse_;
        lastMouse_ = event->pos();
        const float scale = static_cast<float>(devicePixelRatioF());
        viewCenterX_ += delta.x() * scale / pixelsPerMeter_;
        viewDistance_ += delta.y() * scale / pixelsPerMeter_;
        following_ = false;
        update();
        event->accept();
    } else {
        QOpenGLWidget::mouseMoveEvent(event);
    }
}

// 结束当前视图拖动。
void SeedTrajectoryWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragging_ = false;
        event->accept();
    } else {
        QOpenGLWidget::mouseReleaseEvent(event);
    }
}

// 双击轨迹区域后恢复跟随车辆的视角。
void SeedTrajectoryWidget::mouseDoubleClickEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        followCar();
        event->accept();
    } else {
        QOpenGLWidget::mouseDoubleClickEvent(event);
    }
}

// 释放轨迹绘图使用的 OpenGL 资源。
void SeedTrajectoryWidget::releaseGL() {
    if (!glReady_) return;
    if (gridVAO_) glDeleteVertexArrays(1, &gridVAO_);
    if (carVAO_) glDeleteVertexArrays(1, &carVAO_);
    if (carVBO_) glDeleteBuffers(1, &carVBO_);
    if (seedVAO_) glDeleteVertexArrays(1, &seedVAO_);
    if (seedVBO_) glDeleteBuffers(1, &seedVBO_);
    if (seedColorVBO_) glDeleteBuffers(1, &seedColorVBO_);
    if (seedOrderEBO_) glDeleteBuffers(1, &seedOrderEBO_);
    if (carProgram_) glDeleteProgram(carProgram_);
    if (gridProgram_) glDeleteProgram(gridProgram_);
    if (seedProgram_) glDeleteProgram(seedProgram_);
    if (frameProgram_) glDeleteProgram(frameProgram_);
    if (carTexture_) glDeleteTextures(1, &carTexture_);
    gridVAO_ = carVAO_ = seedVAO_ = 0;
    carVBO_ = seedVBO_ = seedColorVBO_ = seedOrderEBO_ = 0;
    carProgram_ = gridProgram_ = seedProgram_ = frameProgram_ = carTexture_ = 0;
    glReady_ = false;

}
