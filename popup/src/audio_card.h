#pragma once

#include "audio.h"
#include "widgets.h"

#include <QRadioButton>

class QVBoxLayout;

/// Mute button, slider and percentage, with the app's icon and name if given.
class VolumeRow : public QWidget {
    Q_OBJECT

public:
    /// @param subject what the row controls, for tooltips and screen readers
    VolumeRow(const QString &icon, const QString &mutedIcon, const QString &subject,
              QWidget *parent = nullptr);
    explicit VolumeRow(const AudioApp &app, QWidget *parent = nullptr);

    void setLevel(const AudioLevel &level);

Q_SIGNALS:
    void volumeRequested(int percent);
    void muteRequested();

private:
    QString m_icon;
    QString m_mutedIcon;
    QString m_subject;
    IconButton *m_mute;
    VolumeSlider *m_slider;
    QLabel *m_percent;
};

class DeviceButton : public QRadioButton {
    Q_OBJECT

public:
    using QRadioButton::QRadioButton;
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override { return sizeHint(); }

protected:
    // Qt lets the only button of a group be unchecked
    void nextCheckState() override { setChecked(true); }
    void paintEvent(QPaintEvent *event) override;
    bool hitButton(const QPoint &position) const override { return rect().contains(position); }
};

/// Volume of the default device, with the devices to choose from.
class DeviceSection : public QWidget {
    Q_OBJECT

public:
    DeviceSection(Audio *audio, Direction direction, QWidget *parent = nullptr);
    void refresh();

private:
    void rebuild(const QList<AudioDevice> &devices);

    Audio *m_audio;
    Direction m_direction;
    VolumeRow *m_volume;
    QLabel *m_empty;
    QWidget *m_list = nullptr;
    QList<AudioDevice> m_shown;
};

class AppSection : public QWidget {
    Q_OBJECT

public:
    explicit AppSection(Audio *audio, QWidget *parent = nullptr);
    void refresh();

private:
    Audio *m_audio;
    QVBoxLayout *m_layout;
    QMap<QString, VolumeRow *> m_rows;
};

class AudioCard : public Card {
    Q_OBJECT

public:
    explicit AudioCard(Audio *audio, QWidget *parent = nullptr);

Q_SIGNALS:
    void mixerRequested();

private:
    void refresh();

    Audio *m_audio;
    QLabel *m_unavailable;
    DeviceSection *m_output;
    DeviceSection *m_input;
    AppSection *m_apps;
};
