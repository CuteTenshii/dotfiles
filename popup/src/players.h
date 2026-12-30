#pragma once

#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QMap>
#include <QObject>
#include <QVariantMap>

enum class Repeat { Off, All, Track };

struct PlayerState {
    QString title;
    QString artist;
    QString album;
    bool playing = false;
    bool canGoPrevious = false;
    bool canGoNext = false;
    bool hasShuffle = false;
    bool shuffle = false;
    bool hasRepeat = false;
    Repeat repeat = Repeat::Off;
};

/// Follows every MPRIS player on the session bus and controls the current one:
/// the first that is playing, or else the first found.
class Players : public QObject {
    Q_OBJECT

public:
    explicit Players(QObject *parent = nullptr);

    bool hasCurrent() const;
    PlayerState current() const;

    void previous();
    void playPause();
    void next();
    void toggleShuffle();
    void cycleRepeat();

Q_SIGNALS:
    void changed();

private Q_SLOTS:
    void onPropertiesChanged(const QString &interface, const QVariantMap &values,
                             const QStringList &invalidated, const QDBusMessage &message);

private:
    void add(const QString &service);
    void remove(const QString &service);
    void fetch(const QString &service);
    void merge(const QString &service, const QVariantMap &values);
    QString currentService() const;
    void call(const QString &method);
    void set(const QString &property, const QVariant &value);

    QDBusServiceWatcher m_watcher;
    // Signals carry the sender's unique name, not the MPRIS service name
    QMap<QString, QString> m_owners;
    QMap<QString, QVariantMap> m_players;
};
