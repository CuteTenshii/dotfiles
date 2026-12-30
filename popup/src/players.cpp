#include "players.h"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusVariant>

namespace {

const QString servicePrefix = QStringLiteral("org.mpris.MediaPlayer2.");
// Mirrors another player, so listing it would show the same one twice
const QString proxyService = QStringLiteral("org.mpris.MediaPlayer2.playerctld");
const QString objectPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString playerInterface = QStringLiteral("org.mpris.MediaPlayer2.Player");
const QString propertiesInterface = QStringLiteral("org.freedesktop.DBus.Properties");
constexpr int replyTimeoutMs = 500;

bool isPlayer(const QString &service)
{
    return service.startsWith(servicePrefix) && service != proxyService;
}

QDBusMessage getAllMessage(const QString &service)
{
    auto message = QDBusMessage::createMethodCall(service, objectPath, propertiesInterface,
                                                  QStringLiteral("GetAll"));
    message << playerInterface;
    return message;
}

Repeat parseRepeat(const QString &status)
{
    if (status == QLatin1String("Playlist"))
        return Repeat::All;
    if (status == QLatin1String("Track"))
        return Repeat::Track;
    return Repeat::Off;
}

QString repeatAfter(Repeat repeat)
{
    switch (repeat) {
    case Repeat::Off:
        return QStringLiteral("Playlist");
    case Repeat::All:
        return QStringLiteral("Track");
    case Repeat::Track:
        break;
    }
    return QStringLiteral("None");
}

bool isPlaying(const QVariantMap &values)
{
    return values.value(QStringLiteral("PlaybackStatus")) == QLatin1String("Playing");
}

} // namespace

Players::Players(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect(QString(), objectPath, propertiesInterface, QStringLiteral("PropertiesChanged"),
                this, SLOT(onPropertiesChanged(QString,QVariantMap,QStringList,QDBusMessage)));

    m_watcher.setConnection(bus);
    m_watcher.setWatchMode(QDBusServiceWatcher::WatchForOwnerChange);
    m_watcher.addWatchedService(QStringLiteral("org.mpris.MediaPlayer2*"));
    connect(&m_watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this](const QString &service, const QString &, const QString &owner) {
                remove(service);
                if (!owner.isEmpty() && isPlayer(service))
                    add(service);
            });

    // Waiting here means the popup never flashes "Nothing playing" on open
    const QStringList services = bus.interface()->registeredServiceNames();
    QMap<QString, QDBusPendingReply<QVariantMap>> replies;
    for (const QString &service : services) {
        if (!isPlayer(service))
            continue;
        m_owners.insert(bus.interface()->serviceOwner(service), service);
        replies.insert(service, bus.asyncCall(getAllMessage(service), replyTimeoutMs));
    }
    for (auto reply = replies.begin(); reply != replies.end(); ++reply) {
        reply->waitForFinished();
        if (reply->isValid())
            merge(reply.key(), reply->value());
        else
            qWarning() << "reading" << reply.key() << "failed:" << reply->error().message();
    }
}

bool Players::hasCurrent() const
{
    return !m_players.isEmpty();
}

PlayerState Players::current() const
{
    const QVariantMap values = m_players.value(currentService());
    const auto metadata = values.value(QStringLiteral("Metadata")).toMap();
    return {
        .title = metadata.value(QStringLiteral("xesam:title")).toString(),
        .artist = metadata.value(QStringLiteral("xesam:artist")).toStringList().join(QStringLiteral(", ")),
        .album = metadata.value(QStringLiteral("xesam:album")).toString(),
        .playing = isPlaying(values),
        .canGoPrevious = values.value(QStringLiteral("CanGoPrevious")).toBool(),
        .canGoNext = values.value(QStringLiteral("CanGoNext")).toBool(),
        .hasShuffle = values.contains(QStringLiteral("Shuffle")),
        .shuffle = values.value(QStringLiteral("Shuffle")).toBool(),
        .hasRepeat = values.contains(QStringLiteral("LoopStatus")),
        .repeat = parseRepeat(values.value(QStringLiteral("LoopStatus")).toString()),
    };
}

void Players::previous()
{
    call(QStringLiteral("Previous"));
}

void Players::playPause()
{
    call(QStringLiteral("PlayPause"));
}

void Players::next()
{
    call(QStringLiteral("Next"));
}

void Players::toggleShuffle()
{
    set(QStringLiteral("Shuffle"), !current().shuffle);
}

void Players::cycleRepeat()
{
    set(QStringLiteral("LoopStatus"), repeatAfter(current().repeat));
}

void Players::onPropertiesChanged(const QString &interface, const QVariantMap &values,
                                  const QStringList &invalidated, const QDBusMessage &message)
{
    const QString service = m_owners.value(message.service());
    if (interface != playerInterface || service.isEmpty())
        return;
    if (!invalidated.isEmpty())
        fetch(service);
    merge(service, values);
    Q_EMIT changed();
}

void Players::add(const QString &service)
{
    m_owners.insert(QDBusConnection::sessionBus().interface()->serviceOwner(service), service);
    fetch(service);
}

void Players::remove(const QString &service)
{
    m_owners.removeIf([&service](const auto &owner) { return owner.value() == service; });
    if (m_players.remove(service) > 0)
        Q_EMIT changed();
}

void Players::fetch(const QString &service)
{
    const auto pending = QDBusConnection::sessionBus().asyncCall(getAllMessage(service), replyTimeoutMs);
    auto *watcher = new QDBusPendingCallWatcher(pending, this);
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, service, watcher] {
        watcher->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *watcher;
        // The player may have quit while the reply was on its way
        if (!reply.isValid() || !m_owners.values().contains(service))
            return;
        merge(service, reply.value());
        Q_EMIT changed();
    });
}

void Players::merge(const QString &service, const QVariantMap &values)
{
    QVariantMap &stored = m_players[service];
    for (auto value = values.begin(); value != values.end(); ++value) {
        if (value.key() == QLatin1String("Metadata"))
            stored.insert(value.key(), qdbus_cast<QVariantMap>(value.value()));
        else
            stored.insert(value.key(), value.value());
    }
}

QString Players::currentService() const
{
    for (auto player = m_players.begin(); player != m_players.end(); ++player) {
        if (isPlaying(player.value()))
            return player.key();
    }
    return m_players.isEmpty() ? QString() : m_players.firstKey();
}

void Players::call(const QString &method)
{
    if (!hasCurrent())
        return;
    QDBusConnection::sessionBus().asyncCall(
        QDBusMessage::createMethodCall(currentService(), objectPath, playerInterface, method));
}

void Players::set(const QString &property, const QVariant &value)
{
    if (!hasCurrent())
        return;
    auto message = QDBusMessage::createMethodCall(currentService(), objectPath, propertiesInterface,
                                                  QStringLiteral("Set"));
    message << playerInterface << property << QVariant::fromValue(QDBusVariant(value));
    QDBusConnection::sessionBus().asyncCall(message);
}
