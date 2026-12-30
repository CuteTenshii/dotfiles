#include "audio_card.h"

#include <QHBoxLayout>
#include <QIcon>
#include <QPainter>
#include <QSet>
#include <QSignalBlocker>
#include <QStandardPaths>
#include <QVBoxLayout>

#include <algorithm>

namespace {

const QString iconVolume = QStringLiteral(u"\uf028");
const QString iconVolumeMuted = QStringLiteral(u"\uf6a9");
const QString iconMicrophone = QStringLiteral(u"\uf130");
const QString iconMicrophoneMuted = QStringLiteral(u"\uf131");
const QString iconUnknownApp = QStringLiteral(u"\uf2d0");

constexpr int appIconSize = 20;
constexpr int appNameWidth = 112;
constexpr int percentWidth = 40;

QLabel *makeHeading(const QString &text)
{
    auto *heading = new ElidedLabel(theme::textFont(13, QFont::DemiBold), theme::secondaryText);
    heading->setText(text);
    return heading;
}

QVBoxLayout *makeColumn(QWidget *parent)
{
    auto *column = new QVBoxLayout(parent);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    return column;
}

QIcon appIcon(const QString &name)
{
    // No desktop theme is loaded, so Qt has to be told where icons are
    [[maybe_unused]] static const bool configured = [] {
        QStringList themes;
        QStringList loose;
        for (const QString &directory : QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
            themes << directory + QStringLiteral("/icons");
            loose << directory + QStringLiteral("/pixmaps");
        }
        QIcon::setThemeSearchPaths(themes);
        QIcon::setFallbackSearchPaths(loose);
        QIcon::setThemeName(QStringLiteral("hicolor"));
        return true;
    }();
    return name.startsWith(QLatin1Char('/')) ? QIcon(name) : QIcon::fromTheme(name);
}

class MixerButton : public QAbstractButton {
public:
    explicit MixerButton(const QString &text)
    {
        setText(text);
        setFont(theme::textFont(14));
        setFocusPolicy(Qt::TabFocus);
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    }

    QSize sizeHint() const override { return {0, 32}; }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const QColor fill = isDown() ? theme::pressedFill : underMouse() ? theme::hoverFill : theme::faintFill;
        painter.fillPath(theme::rounded(rect(), theme::innerRadius), fill);
        if (hasFocus()) {
            painter.setPen(QPen(theme::accent, 2));
            painter.drawPath(theme::rounded(QRectF(rect()).adjusted(1, 1, -1, -1), theme::innerRadius - 1));
        }
        painter.setPen(theme::text);
        painter.drawText(rect(), Qt::AlignCenter, text());
    }
};

} // namespace

VolumeRow::VolumeRow(const QString &icon, const QString &mutedIcon, const QString &subject,
                     QWidget *parent)
    : QWidget(parent)
    , m_icon(icon)
    , m_mutedIcon(mutedIcon)
    , m_subject(subject)
    , m_mute(new IconButton(icon, tr("Mute %1").arg(subject)))
    , m_slider(new VolumeSlider)
    , m_percent(new QLabel)
{
    m_slider->setAccessibleName(tr("%1 volume").arg(subject));
    m_percent->setFont(theme::textFont(13));
    m_percent->setFixedWidth(percentWidth);
    m_percent->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    QPalette colors = m_percent->palette();
    colors.setColor(QPalette::WindowText, theme::secondaryText);
    m_percent->setPalette(colors);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    layout->addWidget(m_mute);
    layout->addWidget(m_slider, 1);
    layout->addWidget(m_percent);

    connect(m_mute, &IconButton::clicked, this, &VolumeRow::muteRequested);
    connect(m_slider, &VolumeSlider::valueChanged, this, &VolumeRow::volumeRequested);
}

VolumeRow::VolumeRow(const AudioApp &app, QWidget *parent)
    : VolumeRow(iconVolume, iconVolumeMuted, app.label, parent)
{
    auto *icon = new QLabel;
    icon->setFixedWidth(appIconSize);
    icon->setAlignment(Qt::AlignCenter);
    const QPixmap image = appIcon(app.icon).pixmap(QSize(appIconSize, appIconSize), devicePixelRatio());
    if (image.isNull()) {
        icon->setFont(theme::iconFont(14));
        icon->setText(iconUnknownApp);
        QPalette colors = icon->palette();
        colors.setColor(QPalette::WindowText, theme::secondaryText);
        icon->setPalette(colors);
    } else {
        icon->setPixmap(image);
    }

    auto *name = new ElidedLabel(theme::textFont(14), theme::text);
    name->setText(app.label);
    name->setToolTip(app.label.toHtmlEscaped());
    name->setFixedWidth(appNameWidth);

    auto *row = static_cast<QHBoxLayout *>(layout());
    row->insertWidget(1, icon);
    row->insertSpacing(2, 2);
    row->insertWidget(3, name);
}

void VolumeRow::setLevel(const AudioLevel &level)
{
    m_percent->setText(QStringLiteral("%1%").arg(level.percent));
    m_mute->setText(level.muted ? m_mutedIcon : m_icon);
    m_mute->setName((level.muted ? tr("Unmute %1") : tr("Mute %1")).arg(m_subject));
    m_slider->setMuted(level.muted);
    // Late replies would pull the knob away from the pointer
    if (m_slider->isSliderDown())
        return;
    const QSignalBlocker blocker(m_slider);
    m_slider->setValue(level.percent);
    m_slider->update();
}

QSize DeviceButton::sizeHint() const
{
    return {0, 30};
}

void DeviceButton::paintEvent(QPaintEvent *)
{
    constexpr int inset = 18;
    constexpr int textLeft = 40;
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    if (underMouse())
        painter.fillPath(theme::rounded(rect(), theme::innerRadius), theme::hoverFill);
    if (hasFocus()) {
        painter.setPen(QPen(theme::accent, 2));
        painter.drawPath(theme::rounded(QRectF(rect()).adjusted(1, 1, -1, -1), theme::innerRadius - 1));
    }

    const QPointF center(inset, height() / 2.0);
    painter.setPen(QPen(isChecked() ? theme::accent : theme::secondaryText, 1.5));
    painter.drawEllipse(center, 6, 6);
    if (isChecked()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(theme::accent);
        painter.drawEllipse(center, 3, 3);
    }

    painter.setPen(isChecked() ? theme::text : theme::secondaryText);
    const QRect area = rect().adjusted(textLeft, 0, -8, 0);
    painter.drawText(area, Qt::AlignLeft | Qt::AlignVCenter,
                     fontMetrics().elidedText(text(), Qt::ElideRight, area.width()));
}

DeviceSection::DeviceSection(Audio *audio, Direction direction, QWidget *parent)
    : QWidget(parent)
    , m_audio(audio)
    , m_direction(direction)
{
    const bool output = direction == Direction::Output;
    m_volume = output ? new VolumeRow(iconVolume, iconVolumeMuted, tr("Output"))
                      : new VolumeRow(iconMicrophone, iconMicrophoneMuted, tr("Input"));
    m_empty = new ElidedLabel(theme::textFont(14), theme::secondaryText);
    m_empty->setText(output ? tr("No output device") : tr("No input device"));

    QVBoxLayout *column = makeColumn(this);
    column->addWidget(makeHeading(output ? tr("Output") : tr("Input")));
    column->addWidget(m_volume);
    column->addWidget(m_empty);

    connect(m_volume, &VolumeRow::volumeRequested, audio,
            [audio, direction](int percent) { audio->setVolume(direction, percent); });
    connect(m_volume, &VolumeRow::muteRequested, audio,
            [audio, direction] { audio->toggleMute(direction); });
}

void DeviceSection::refresh()
{
    const QList<AudioDevice> devices = m_audio->devices(m_direction);
    const bool unchanged = m_list && std::ranges::equal(devices, m_shown, [](const auto &a, const auto &b) {
        return a.id == b.id && a.label == b.label && a.isDefault == b.isDefault;
    });
    if (!unchanged)
        rebuild(devices);
    m_volume->setVisible(!devices.isEmpty());
    m_empty->setVisible(devices.isEmpty());
    m_volume->setLevel(m_audio->level(m_direction));
}

void DeviceSection::rebuild(const QList<AudioDevice> &devices)
{
    if (m_list) {
        // Runs inside a click on one of these buttons, so they can't go yet
        m_list->hide();
        layout()->removeWidget(m_list);
        m_list->deleteLater();
    }
    m_shown = devices;
    m_list = new QWidget;
    QVBoxLayout *column = makeColumn(m_list);
    for (const AudioDevice &device : devices) {
        auto *button = new DeviceButton(device.label);
        button->setFont(theme::textFont(14));
        button->setFocusPolicy(Qt::TabFocus);
        button->setToolTip(device.label.toHtmlEscaped());
        button->setChecked(device.isDefault);
        connect(button, &DeviceButton::clicked, m_audio,
                [this, id = device.id] { m_audio->setDefault(m_direction, id); });
        column->addWidget(button);
    }
    layout()->addWidget(m_list);
}

AppSection::AppSection(Audio *audio, QWidget *parent)
    : QWidget(parent)
    , m_audio(audio)
    , m_layout(makeColumn(this))
{
    m_layout->addWidget(makeHeading(tr("Apps")));
}

void AppSection::refresh()
{
    const QList<AudioApp> apps = m_audio->apps();
    QSet<QString> current;
    for (const AudioApp &app : apps) {
        current.insert(app.id);
        VolumeRow *&row = m_rows[app.id];
        if (!row) {
            row = new VolumeRow(app);
            connect(row, &VolumeRow::volumeRequested, m_audio,
                    [audio = m_audio, id = app.id](int percent) { audio->setAppVolume(id, percent); });
            connect(row, &VolumeRow::muteRequested, m_audio,
                    [audio = m_audio, id = app.id] { audio->toggleAppMute(id); });
            m_layout->addWidget(row);
        }
        row->setLevel(app.level);
    }
    for (auto row = m_rows.begin(); row != m_rows.end();) {
        if (current.contains(row.key())) {
            ++row;
            continue;
        }
        row.value()->hide();
        row.value()->deleteLater();
        row = m_rows.erase(row);
    }
    setVisible(!apps.isEmpty());
}

AudioCard::AudioCard(Audio *audio, QWidget *parent)
    : Card(parent)
    , m_audio(audio)
    , m_unavailable(new ElidedLabel(theme::textFont(14), theme::text))
    , m_output(new DeviceSection(audio, Direction::Output))
    , m_input(new DeviceSection(audio, Direction::Input))
    , m_apps(new AppSection(audio))
{
    m_unavailable->setText(tr("Can't reach the sound server"));
    auto *mixer = new MixerButton(tr("Open mixer"));

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(padding, padding, padding, padding);
    layout->setSpacing(12);
    layout->addWidget(m_unavailable);
    layout->addWidget(m_output);
    layout->addWidget(m_input);
    layout->addWidget(m_apps);
    layout->addWidget(mixer);

    connect(mixer, &QAbstractButton::clicked, this, &AudioCard::mixerRequested);
    connect(audio, &Audio::changed, this, &AudioCard::refresh);
    refresh();
}

void AudioCard::refresh()
{
    const bool connected = m_audio->isConnected();
    m_unavailable->setVisible(!connected);
    m_output->refresh();
    m_input->refresh();
    m_apps->refresh();
    m_output->setVisible(connected);
    m_input->setVisible(connected);
}
