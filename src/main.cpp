// 模块说明：应用程序入口：初始化配置、日志、字体、单实例和主窗口。
#include "language.h"
#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFontDatabase>
#include <QMessageBox>
#include <QStringList>

#include <spdlog/logger.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <memory>
#include <cstdio>
#include <cstring>
#include <vector>

#ifdef Q_OS_LINUX
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

#include "profile.h"
#include "mainwindow.h"
#include "buttonsound.h"
#include "applicationinstance.h"

namespace {
const char kAppBuildIdentity[] =
    "electricseeding " APP_VERSION " built=" __DATE__ " " __TIME__;

// 尝试读取升级锁；安装期间启动等待窗口，避免并发运行旧版 APP。
bool updateInProgress()
{
#ifdef Q_OS_LINUX
    const int fd = ::open("/var/lib/electricseeding-ota/update.lock", O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    const int result = ::flock(fd, LOCK_SH | LOCK_NB);
    const int error = errno;
    ::close(fd);
    return result != 0 && (error == EWOULDBLOCK || error == EAGAIN);
#else
    return false;
#endif
}

struct LoggingSettings
{
    QString level;
    int fileSizeMb;
    int retainedFiles;
};

LoggingSettings loadLoggingSettings(const Profile &profile)
{
    QString level = QString::fromStdString(
        profile.get_string("logging", "level", "info")).toLower();
    const QStringList validLevels = {
        "trace", "debug", "info", "warning", "error", "critical", "off"
    };
    if (!validLevels.contains(level)) {
        level = "info";
    }

    return {
        level,
        qBound(1, profile.get_int("logging", "fileSizeMb", 5), 1024),
        qBound(1, profile.get_int("logging", "retainedFiles", 3), 20)
    };
}

void initializeLogging(const LoggingSettings &settings)
{
#ifdef Q_OS_LINUX
    const QDir logDirectory("/var/log/electricseeding");
#else
    const QDir logDirectory(QCoreApplication::applicationDirPath());
#endif
    const QString logFile = logDirectory.filePath("electricseeding.log");
    if (!logDirectory.mkpath(".")) {
        spdlog::error("Unable to create log directory: {}", logDirectory.path().toStdString());
        return;
    }

    try {
        const auto consoleSink =
            std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        const auto fileSink =
            std::make_shared<spdlog::sinks::rotating_file_sink_mt>(
                logFile.toStdString(),
                static_cast<std::size_t>(settings.fileSizeMb) * 1024 * 1024,
                static_cast<std::size_t>(settings.retainedFiles));
        const std::vector<spdlog::sink_ptr> sinks = {consoleSink, fileSink};
        const auto logger = std::make_shared<spdlog::logger>(
            "electricseeding", sinks.begin(), sinks.end());
        logger->set_pattern("%Y-%m-%d %H:%M:%S.%e [%^%l%$] [%t] %v");
        logger->set_level(spdlog::level::from_str(settings.level.toStdString()));
        logger->flush_on(spdlog::level::info);
        spdlog::set_default_logger(logger);
        spdlog::info("Logging initialized: {}", logFile.toStdString());
    } catch (const spdlog::spdlog_ex &error) {
        spdlog::error("Failed to initialize file logging: {}", error.what());
    }
}

QString loadApplicationFonts()
{
    const QStringList fontFiles = {
        "MiSans-Normal.ttf",
        "MiSans-Regular.ttf",
        "MiSans-Medium.ttf",
        "MiSans-Demibold.ttf",
        "BebasNeue-Regular.ttf"
    };
#ifdef Q_OS_LINUX
    const QDir fontDirectory("/usr/share/electricseeding/fonts");
#else
    const QDir fontDirectory(QDir(QCoreApplication::applicationDirPath()).filePath("../resources/fonts"));
#endif
    QString fontFamily;

    for (const QString &fontFile : fontFiles) {
        QString fontPath = fontDirectory.filePath(fontFile);
        int fontId = QFontDatabase::addApplicationFont(fontPath);
        if (fontId < 0) {
            fontPath = QDir::current().filePath("resources/fonts/" + fontFile);
            fontId = QFontDatabase::addApplicationFont(fontPath);
        }
        if (fontId < 0) {
            spdlog::warn("Failed to load application font: {}",
                         fontFile.toStdString());
        } else if (fontFamily.isEmpty()) {
            const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
            if (!families.isEmpty()) {
                fontFamily = families.first();
            }
        }
    }

    return fontFamily;
}
}

// 处理版本查询及升级锁，再初始化配置、语言和应用界面。
int main(int argc, char *argv[])
{
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--version") == 0) {
            return std::puts(kAppBuildIdentity) < 0 ? 1 : 0;
        }
    }

    if (updateInProgress()) {
#ifdef Q_OS_LINUX
        // Replace this process so the installer never sees a second APP instance.
        ::execl("/usr/lib/electricseeding/electricseeding-update-wait",
                "electricseeding-update-wait", static_cast<char *>(nullptr));
#endif
        std::fputs("APP update in progress; please wait before starting.\n", stderr);
        return 1;
    }

    QCoreApplication::setAttribute(Qt::AA_UseDesktopOpenGL);
    QApplication app(argc, argv);
    QCoreApplication::setApplicationName("electricseeding");

#ifdef Q_OS_LINUX
    const QDir configDirectory("/var/lib/electricseeding");
#else
    const QDir configDirectory(QCoreApplication::applicationDirPath());
#endif
    Language::initialize(configDirectory.filePath("language.conf"));
    if (!configDirectory.mkpath(".")) {
        spdlog::critical("Unable to create configuration directory: {}", configDirectory.path().toStdString());
        return 1;
    }
#ifdef Q_OS_LINUX
    ApplicationInstance instance(configDirectory.path());
    const ApplicationInstance::Result instanceResult = instance.acquire();
    if (instanceResult == ApplicationInstance::AlreadyRunning) return 42;
    if (instanceResult == ApplicationInstance::Error) {
        QMessageBox::critical(nullptr, Language::text("无法启动"), Language::text("无法访问 APP 运行目录，请检查目录权限。"));
        return 1;
    }
#endif

    ButtonSoundPlayer buttonSound;
    ButtonSoundFeedback buttonSoundFeedback([&buttonSound](ButtonSoundType type) { buttonSound.play(type); });
    app.installEventFilter(&buttonSoundFeedback);

    Profile &profile = Profile::get_instance();
    const QString configFilePath = configDirectory.filePath("electricseeding.ini");
    const bool configMissing = !QFileInfo::exists(configFilePath);
    if (configMissing) {
        profile.set_string("logging", "level", "info");
        profile.set_int("logging", "fileSizeMb", 5);
        profile.set_int("logging", "retainedFiles", 3);
        profile.set_int("seeding", "widthCm", 480);
        profile.set_int("seeding", "rowCount", 8);
        profile.set_int("seeding", "spacingTenthsCm", 200);
        profile.set_int("seeding", "holesPerRotation", 24);
        profile.set_int("rule", "count", 3);
        profile.set_string("rule", "0", "#00C817,=,1");
        profile.set_string("rule", "1", "#FCB529,>,1");
        profile.set_string("rule", "2", "#EB292F,<,1");
    }
    const bool configLoaded = configMissing
        ? profile.save(configFilePath.toStdString())
        : profile.load(configFilePath.toStdString());
    initializeLogging(loadLoggingSettings(profile));
    spdlog::info("APP build: {}", kAppBuildIdentity);
    if (!configLoaded) {
        spdlog::critical("Unable to {} configuration: {}",
                         configMissing ? "create default" : "load",
                         configFilePath.toStdString());
        spdlog::shutdown();
        return 1;
    }
    spdlog::info("Configuration {}: {}", configMissing ? "created" : "loaded",
                 configFilePath.toStdString());

    const QString fontFamily = loadApplicationFonts();
    if (!fontFamily.isEmpty()) {
        QFont applicationFont = app.font();
        applicationFont.setFamily(fontFamily);
        app.setFont(applicationFont);
    }

    MainWindow window(&profile, configFilePath);
#ifdef Q_OS_LINUX
    instance.setActivationHandler([&window] {
        QWidget *target = QApplication::activeModalWidget();
        if (!target) target = &window;
        if (target->isMinimized()) target->showNormal();
        target->raise();
        target->activateWindow();
    });
#endif
    window.showFullScreen();

    const int exitCode = app.exec();
    spdlog::shutdown();
    return exitCode;
}
