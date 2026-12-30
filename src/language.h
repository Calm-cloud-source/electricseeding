// 模块说明：应用语言配置及中文到英文的界面文本转换。
#pragma once

#include <QDir>
#include <QFile>
#include <QHash>
#include <QRegularExpression>
#include <QSaveFile>
#include <QString>

// Language is selected once at startup. Changing the preference never restarts
// the application or changes device state.
// 语言设置在启动时读取；保存选择后由下一次启动应用。
namespace Language {
inline bool &englishFlag()
{
    static bool english = false;
    return english;
}

inline QString defaultPath()
{
#ifdef Q_OS_LINUX
    return QStringLiteral("/var/lib/electricseeding/language.conf");
#else
    return QDir::current().filePath(QStringLiteral("language.conf"));
#endif
}

inline QString storedLanguage(const QString &path = defaultPath())
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 16) return QStringLiteral("zh");
    return file.readAll().trimmed() == "en" ? QStringLiteral("en") : QStringLiteral("zh");
}

inline void initialize(const QString &path = defaultPath())
{
    englishFlag() = storedLanguage(path) == QLatin1String("en");
}

inline bool save(const QString &language, const QString &path = defaultPath())
{
    if (language != QLatin1String("zh") && language != QLatin1String("en")) return false;
    QSaveFile file(path);
    const QByteArray contents = language.toLatin1() + '\n';
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size() && file.commit();
}

inline QString text(const QString &source)
{
    if (!englishFlag()) return source;
    static const QHash<QString, QString> translations = [] {
        struct Entry { const char *source; const char *translation; };
        static const Entry entries[] = {
#include "translations_en.inc"
        };
        QHash<QString, QString> result;
        for (const Entry &entry : entries)
            result.insert(QString::fromUtf8(entry.source), QString::fromUtf8(entry.translation));
        return result;
    }();
    return translations.value(source, source);
}
inline QString text(const char *source) { return text(QString::fromUtf8(source)); }

// The privileged updater is a separate process and writes Chinese status data.
// Translate at the UI boundary without changing its protocol or log messages.
// 安装服务的中文状态在显示边界翻译，不修改服务消息或日志协议。
inline QString serviceMessage(const QString &message)
{
    if (!englishFlag() || message.isEmpty()) return message;
    const QString direct = text(message);
    if (direct != message) return direct;
    const QString suffix = QString::fromUtf8("；APP 未能自动打开，请手动启动");
    if (message.endsWith(suffix))
        return serviceMessage(message.left(message.size() - suffix.size())) +
            QStringLiteral("; the app did not open automatically. Start it manually.");
    struct Pattern { const char *expression; const char *format; };
    static const Pattern patterns[] = {
        { "^执行升级工具失败：(.+)$", "Update tool failed: %1" },
        { "^无法读取升级文件：(.+)$", "Cannot read update file: %1" },
        { "^安装包架构不匹配：需要 (.+)，收到 (.+)$", "Package architecture mismatch: expected %1, got %2" },
        { "^只允许安装比当前版本更新的安装包（当前：(.+)）$", "Only newer packages can be installed (current: %1)" },
        { "^APT 错误码 (.+)$", "APT error code %1" },
        { "^安装失败：(.+)。详情请查看安装日志$", "Installation failed: %1. See installation log for details." }
    };
    for (const Pattern &pattern : patterns) {
        const QRegularExpressionMatch match = QRegularExpression(QString::fromUtf8(pattern.expression)).match(message);
        if (!match.hasMatch()) continue;
        QString result = QString::fromUtf8(pattern.format);
        for (int i = 1; i <= match.lastCapturedIndex(); ++i)
            result = result.arg(i == 1 && message.startsWith(QString::fromUtf8("安装失败："))
                                    ? serviceMessage(match.captured(i)) : match.captured(i));
        return result;
    }
    return message;
}
}
