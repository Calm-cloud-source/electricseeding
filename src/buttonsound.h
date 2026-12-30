// 模块说明：按键音效的事件过滤、音效分类与播放。
#pragma once

#include <QObject>
#include <QSet>

#include <functional>
#include <memory>

class QAbstractButton;

enum class ButtonSoundType {
    Click,
    AllOn,
    AllOff,
    Emergency
};

// 只订阅按钮的按下信号，不拦截或改变原有的界面事件。
class ButtonSoundFeedback : public QObject
{
public:
    explicit ButtonSoundFeedback(std::function<void(ButtonSoundType)> play, QObject *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    std::function<void(ButtonSoundType)> m_play;
    QSet<QAbstractButton *> m_buttons;
};

// 音频设备的访问在后台线程进行；不可用时按钮操作仍保持正常。
class ButtonSoundPlayer
{
public:
    ButtonSoundPlayer();
    ~ButtonSoundPlayer();
    void play(ButtonSoundType type);

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};
