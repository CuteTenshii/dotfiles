#include "media_card.h"

#include "players.h"

#include <QFile>
#include <QHBoxLayout>
#include <QPainter>
#include <QVBoxLayout>

namespace {

const QString iconPrevious = QStringLiteral(u"\uf048");
const QString iconPlay = QStringLiteral(u"\uf04b");
const QString iconPause = QStringLiteral(u"\uf04c");
const QString iconNext = QStringLiteral(u"\uf051");
const QString iconMusic = QStringLiteral(u"\uf001");
const QString iconShuffle = QStringLiteral(u"\uf074");
const QString iconRepeat = QStringLiteral(u"\uf363");
const QString iconRepeatTrack = QStringLiteral(u"\uf363 1");

constexpr int coverSize = 96;

} // namespace

Cover::Cover(const QString &stateFile, QWidget *parent)
    : QWidget(parent)
    , m_stateFile(stateFile)
{
    setFixedSize(coverSize, coverSize);
    setFont(theme::iconFont(28));
    m_watcher.addPath(m_stateFile);
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Cover::reload);
    reload();
}

void Cover::reload()
{
    QFile state(m_stateFile);
    m_image = {};
    if (state.open(QIODevice::ReadOnly)) {
        QString path = QString::fromUtf8(state.readAll()).trimmed();
        if (path.endsWith(QLatin1String(".png"))) {
            path.replace(path.size() - 4, 4, QStringLiteral(".large.png"));
            m_image.load(path);
        }
    }
    update();
}

void Cover::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    const QPainterPath shape = theme::rounded(rect(), theme::innerRadius);

    if (m_image.isNull()) {
        painter.fillPath(shape, theme::faintFill);
        painter.setPen(theme::text);
        painter.drawText(rect(), Qt::AlignCenter, iconMusic);
        return;
    }
    // Clip paths aren't antialiased, but a textured fill is
    QBrush brush(m_image);
    brush.setTransform(QTransform::fromScale(qreal(width()) / m_image.width(),
                                             qreal(height()) / m_image.height()));
    painter.fillPath(shape, brush);
}

MediaCard::MediaCard(Players *players, const QString &coverStateFile, QWidget *parent)
    : Card(parent)
    , m_players(players)
    , m_title(new ElidedLabel(theme::textFont(16, QFont::DemiBold), theme::text))
    , m_artist(new ElidedLabel(theme::textFont(14), theme::secondaryText))
    , m_album(new ElidedLabel(theme::textFont(13), theme::secondaryText))
    , m_shuffle(new IconButton(iconShuffle, tr("Shuffle: off")))
    , m_previous(new IconButton(iconPrevious, tr("Previous")))
    , m_toggle(new IconButton(iconPlay, tr("Play")))
    , m_next(new IconButton(iconNext, tr("Next")))
    , m_repeat(new IconButton(iconRepeat, tr("Repeat: off")))
{
    auto *controls = new QHBoxLayout;
    controls->setSpacing(4);
    for (IconButton *button : {m_shuffle, m_previous, m_toggle, m_next, m_repeat})
        controls->addWidget(button);
    controls->addStretch();

    auto *details = new QVBoxLayout;
    details->setSpacing(2);
    details->addWidget(m_title);
    details->addWidget(m_artist);
    details->addWidget(m_album);
    details->addStretch();
    details->addLayout(controls);

    auto *layout = new QHBoxLayout(this);
    layout->setContentsMargins(padding, padding, padding, padding);
    layout->setSpacing(14);
    layout->addWidget(new Cover(coverStateFile), 0, Qt::AlignTop);
    layout->addLayout(details, 1);

    connect(m_shuffle, &IconButton::clicked, players, &Players::toggleShuffle);
    connect(m_previous, &IconButton::clicked, players, &Players::previous);
    connect(m_toggle, &IconButton::clicked, players, &Players::playPause);
    connect(m_next, &IconButton::clicked, players, &Players::next);
    connect(m_repeat, &IconButton::clicked, players, &Players::cycleRepeat);
    connect(players, &Players::changed, this, &MediaCard::refresh);
    refresh();
}

void MediaCard::refresh()
{
    const bool active = m_players->hasCurrent();
    const PlayerState state = m_players->current();

    m_title->setText(!active ? tr("Nothing playing")
                             : state.title.isEmpty() ? tr("Unknown title") : state.title);
    m_title->setToolTip(state.title.toHtmlEscaped());
    m_artist->setText(state.artist);
    m_artist->setToolTip(state.artist.toHtmlEscaped());
    m_artist->setVisible(!state.artist.isEmpty());
    m_album->setText(state.album);
    m_album->setToolTip(state.album.toHtmlEscaped());
    m_album->setVisible(!state.album.isEmpty());

    m_previous->setEnabled(state.canGoPrevious);
    m_toggle->setEnabled(active);
    m_toggle->setText(state.playing ? iconPause : iconPlay);
    m_toggle->setName(state.playing ? tr("Pause") : tr("Play"));
    m_next->setEnabled(state.canGoNext);

    m_shuffle->setVisible(state.hasShuffle);
    m_shuffle->setHighlighted(state.shuffle);
    m_shuffle->setName(state.shuffle ? tr("Shuffle: on") : tr("Shuffle: off"));

    m_repeat->setVisible(state.hasRepeat);
    m_repeat->setHighlighted(state.repeat != Repeat::Off);
    m_repeat->setText(state.repeat == Repeat::Track ? iconRepeatTrack : iconRepeat);
    switch (state.repeat) {
    case Repeat::Off:
        m_repeat->setName(tr("Repeat: off"));
        break;
    case Repeat::All:
        m_repeat->setName(tr("Repeat: all"));
        break;
    case Repeat::Track:
        m_repeat->setName(tr("Repeat: this song"));
        break;
    }
}
