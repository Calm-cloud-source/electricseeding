// 模块说明：按键音效的事件过滤、音效分类与播放。
#include "buttonsound.h"

#include <QAbstractButton>
#include <QEvent>

#include <utility>

// 保存音效播放回调，供按钮事件触发。
ButtonSoundFeedback::ButtonSoundFeedback(std::function<void(ButtonSoundType)> play, QObject *parent)
    : QObject(parent), m_play(std::move(play))
{
}

// 按控件事件和按钮类型触发对应声音，不改变按钮业务动作。
bool ButtonSoundFeedback::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Polish) {
        QAbstractButton *button = qobject_cast<QAbstractButton *>(watched);
        if (button && !m_buttons.contains(button)) {
            m_buttons.insert(button);
            connect(button, &QAbstractButton::pressed, this, [this, button] {
                if (button->isEnabled() && !button->testAttribute(Qt::WA_TransparentForMouseEvents)) {
                    const QString name = button->objectName();
                    ButtonSoundType type = ButtonSoundType::Click;
                    if (name == QLatin1String("openAllButton")) {
                        type = ButtonSoundType::AllOn;
                    } else if (name == QLatin1String("closeAllButton")) {
                        type = ButtonSoundType::AllOff;
                    } else if (name == QLatin1String("emergencyStopButton")) {
                        type = ButtonSoundType::Emergency;
                    }
                    m_play(type);
                }
            });
            connect(button, &QObject::destroyed, this, [this, button] {
                m_buttons.remove(button);
            });
        }
    }
    return false;
}

#ifdef HAVE_ALSA_SOUND

#include <QAtomicInt>
#include <QByteArray>
#include <QDebug>
#include <QElapsedTimer>
#include <QLibrary>
#include <QMetaObject>
#include <QThread>
#include <QTimer>
#include <QtEndian>

#include <alsa/asoundlib.h>

#include <cerrno>
#include <cmath>

namespace {
const int kSampleRate = 48000;
const int kChannels = 2;
const int kBytesPerFrame = kChannels * sizeof(qint16);
const int kMaxQueuedBytes = kSampleRate * kBytesPerFrame / 4;

void appendTone(QByteArray &pcm, double frequency, int durationMs, double amplitude)
{
    const int frames = kSampleRate * durationMs / 1000;
    const int start = pcm.size();
    pcm.resize(start + frames * kBytesPerFrame);
    for (int i = 0; i < frames; ++i) {
        // 5 ms 淡入、15 ms 淡出，避免短音两端产生爆音。
        const double attack = qMin(1.0, i / (kSampleRate * 0.005));
        const double release = qMin(1.0, (frames - 1 - i) / (kSampleRate * 0.015));
        const double wave = std::sin(2.0 * 3.141592653589793 * frequency * i / kSampleRate);
        const qint16 sample = static_cast<qint16>(wave * attack * release * amplitude);
        for (int channel = 0; channel < kChannels; ++channel) {
            qToLittleEndian<qint16>(sample,
                reinterpret_cast<uchar *>(pcm.data() + start + i * kBytesPerFrame + channel * sizeof(qint16)));
        }
    }
}

void appendSilence(QByteArray &pcm, int durationMs)
{
    pcm.append(QByteArray(kSampleRate * durationMs / 1000 * kBytesPerFrame, '\0'));
}

QByteArray makeSound(ButtonSoundType type)
{
    QByteArray pcm;
    switch (type) {
    case ButtonSoundType::Click:
        appendTone(pcm, 1000.0, 60, 12000.0);
        break;
    case ButtonSoundType::AllOn:
        appendTone(pcm, 740.0, 75, 13000.0);
        appendSilence(pcm, 25);
        appendTone(pcm, 1047.0, 110, 13000.0);
        break;
    case ButtonSoundType::AllOff:
        appendTone(pcm, 1047.0, 75, 13000.0);
        appendSilence(pcm, 25);
        appendTone(pcm, 740.0, 110, 13000.0);
        break;
    case ButtonSoundType::Emergency:
        appendTone(pcm, 1500.0, 90, 16000.0);
        appendSilence(pcm, 70);
        appendTone(pcm, 1200.0, 90, 16000.0);
        appendSilence(pcm, 70);
        appendTone(pcm, 1500.0, 120, 16000.0);
        break;
    }
    return pcm;
}

class AudioWorker : public QObject
{
public:
    AudioWorker()
        : m_library("asound", 2),
          m_clickSound(makeSound(ButtonSoundType::Click)),
          m_allOnSound(makeSound(ButtonSoundType::AllOn)),
          m_allOffSound(makeSound(ButtonSoundType::AllOff)),
          m_emergencySound(makeSound(ButtonSoundType::Emergency))
    {
        m_retryTimer.setParent(this);
        m_retryTimer.setSingleShot(true);
        connect(&m_retryTimer, &QTimer::timeout, this, [this] { flush(); });
        m_closeTimer.setParent(this);
        m_closeTimer.setSingleShot(true);
        connect(&m_closeTimer, &QTimer::timeout, this, [this] { closeDevice(); });
        m_clock.start();
    }

    ~AudioWorker() override
    {
        closeDevice();
    }

    void play(ButtonSoundType type)
    {
        if (!openDevice()) return;
        // 急停提示优先于尚未写入音频设备的普通按键音。
        if (type == ButtonSoundType::Emergency) {
            m_retryTimer.stop();
            m_queue.clear();
        } else if (m_queue.size() >= kMaxQueuedBytes) {
            // 避免音频设备繁忙时积压旧按键音。
            return;
        }
        if (m_queue.isEmpty()) m_writeDeadline.start();
        m_closeTimer.stop();
        switch (type) {
        case ButtonSoundType::Click: m_queue.append(m_clickSound); break;
        case ButtonSoundType::AllOn: m_queue.append(m_allOnSound); break;
        case ButtonSoundType::AllOff: m_queue.append(m_allOffSound); break;
        case ButtonSoundType::Emergency: m_queue.append(m_emergencySound); break;
        }
        flush();
    }

private:
    bool loadLibrary()
    {
        if (m_open) return true;
        if (!m_library.load()) return false;
        m_open = reinterpret_cast<decltype(m_open)>(m_library.resolve("snd_pcm_open"));
        m_close = reinterpret_cast<decltype(m_close)>(m_library.resolve("snd_pcm_close"));
        m_setParams = reinterpret_cast<decltype(m_setParams)>(m_library.resolve("snd_pcm_set_params"));
        m_write = reinterpret_cast<decltype(m_write)>(m_library.resolve("snd_pcm_writei"));
        m_recover = reinterpret_cast<decltype(m_recover)>(m_library.resolve("snd_pcm_recover"));
        if (!m_open || !m_close || !m_setParams || !m_write || !m_recover) {
            m_open = nullptr;
            return false;
        }
        return true;
    }

    bool openDevice()
    {
        if (m_pcm) return true;
        if (m_clock.elapsed() < m_retryAfter) return false;
        if (!loadLibrary()) {
            qWarning("Button sound: ALSA library is unavailable");
            m_retryAfter = m_clock.elapsed() + 5000;
            return false;
        }
        int result = m_open(&m_pcm, "default", SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK);
        if (result >= 0) {
            result = m_setParams(m_pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED,
                                 kChannels, kSampleRate, 1, 100000);
        }
        if (result < 0) {
            qWarning("Button sound: default audio output is unavailable (error %d)", result);
            closeDevice();
            m_retryAfter = m_clock.elapsed() + 5000;
            return false;
        }
        return true;
    }

    void flush()
    {
        if (!m_pcm || m_queue.isEmpty()) return;
        if (m_writeDeadline.elapsed() > 1500) {
            qWarning("Button sound: audio output timed out");
            closeDevice();
            m_retryAfter = m_clock.elapsed() + 5000;
            return;
        }
        const snd_pcm_sframes_t written = m_write(
            m_pcm, m_queue.constData(), static_cast<snd_pcm_uframes_t>(m_queue.size() / kBytesPerFrame));
        if (written > 0) {
            m_queue.remove(0, static_cast<int>(written) * kBytesPerFrame);
            m_recoveryAttempts = 0;
        } else if (written < 0 && written != -EAGAIN && written != -EINTR) {
            if (++m_recoveryAttempts > 3 || m_recover(m_pcm, static_cast<int>(written), 1) < 0) {
                qWarning("Button sound: audio playback failed (error %ld)", static_cast<long>(written));
                closeDevice();
                m_retryAfter = m_clock.elapsed() + 5000;
                return;
            }
        }
        if (m_queue.isEmpty()) {
            // 等待设备播完缓冲区，再释放设备给其他程序使用。
            m_closeTimer.start(350);
        } else {
            m_retryTimer.start(5);
        }
    }

    void closeDevice()
    {
        m_retryTimer.stop();
        m_closeTimer.stop();
        m_queue.clear();
        m_recoveryAttempts = 0;
        if (m_pcm) {
            m_close(m_pcm);
            m_pcm = nullptr;
        }
    }

    QLibrary m_library;
    decltype(&snd_pcm_open) m_open = nullptr;
    decltype(&snd_pcm_close) m_close = nullptr;
    decltype(&snd_pcm_set_params) m_setParams = nullptr;
    decltype(&snd_pcm_writei) m_write = nullptr;
    decltype(&snd_pcm_recover) m_recover = nullptr;
    snd_pcm_t *m_pcm = nullptr;
    const QByteArray m_clickSound;
    const QByteArray m_allOnSound;
    const QByteArray m_allOffSound;
    const QByteArray m_emergencySound;
    QByteArray m_queue;
    QTimer m_retryTimer;
    QTimer m_closeTimer;
    QElapsedTimer m_clock;
    QElapsedTimer m_writeDeadline;
    qint64 m_retryAfter = 0;
    int m_recoveryAttempts = 0;
};
}

class ButtonSoundPlayer::Impl
{
public:
    Impl() : m_worker(new AudioWorker)
    {
        m_worker->moveToThread(&m_thread);
        QObject::connect(&m_thread, &QThread::finished, m_worker, &QObject::deleteLater);
        m_thread.start();
    }

    ~Impl()
    {
        m_thread.quit();
        m_thread.wait();
    }

    void play(ButtonSoundType type)
    {
        // 普通按键只保留一个待处理事件；急停提示不受此限制。
        const bool emergency = type == ButtonSoundType::Emergency;
        if (!emergency && !m_pending.testAndSetOrdered(0, 1)) return;
        QMetaObject::invokeMethod(m_worker, [this, type, emergency] {
            if (!emergency) m_pending.storeRelease(0);
            m_worker->play(type);
        }, Qt::QueuedConnection);
    }

private:
    QThread m_thread;
    AudioWorker *m_worker;
    QAtomicInt m_pending {0};
};

#else

class ButtonSoundPlayer::Impl
{
public:
    void play(ButtonSoundType) {}
};

#endif

// 初始化按钮音效播放器。
ButtonSoundPlayer::ButtonSoundPlayer() : m_impl(new Impl)
{
}

ButtonSoundPlayer::~ButtonSoundPlayer() = default;

// 播放指定类别的按键声音。
void ButtonSoundPlayer::play(ButtonSoundType type)
{
    m_impl->play(type);
}
