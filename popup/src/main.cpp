#include "audio.h"
#include "audio_card.h"
#include "media_card.h"
#include "players.h"
#include "popup.h"

#include <QApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QEventLoop>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QProcess>
#include <QScreen>
#include <QTimer>
#include <QToolTip>

#include <cstdio>
#include <memory>
#include <vector>

namespace {

const QString mediaKind = QStringLiteral("media");
const QString audioKind = QStringLiteral("audio");
const QString interfaceName = QStringLiteral("local.waybar.Popup");
const QString objectPath = QStringLiteral("/");
constexpr int socketTimeoutMs = 200;
constexpr int audioTimeoutMs = 500;

QString serviceName(const QString &kind)
{
    return interfaceName + QLatin1Char('.') + kind;
}

QDBusMessage closeMessage(const QString &kind)
{
    auto message = QDBusMessage::createMethodCall(serviceName(kind), objectPath, interfaceName,
                                                  QStringLiteral("Close"));
    message.setAutoStartService(false);
    return message;
}

/// Wayland hides the global pointer position, so Hyprland has to be asked.
QPoint cursorPosition()
{
    QLocalSocket socket;
    socket.connectToServer(QStringLiteral("%1/hypr/%2/.socket.sock")
                               .arg(qEnvironmentVariable("XDG_RUNTIME_DIR"),
                                    qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE")));
    if (!socket.waitForConnected(socketTimeoutMs))
        return {};
    socket.write("j/cursorpos");
    QByteArray reply;
    while (socket.waitForReadyRead(socketTimeoutMs))
        reply += socket.readAll();
    const QJsonObject position = QJsonDocument::fromJson(reply).object();
    return {position[QStringLiteral("x")].toInt(), position[QStringLiteral("y")].toInt()};
}

Card *makeMediaCard(QObject *owner)
{
    return new MediaCard(new Players(owner),
                         qEnvironmentVariable("XDG_RUNTIME_DIR") + QStringLiteral("/waybar-media-cover"));
}

Card *makeAudioCard(QObject *owner)
{
    auto *audio = new Audio(owner);
    if (!audio->isLoaded()) {
        // Opening before the first reply would show an empty card
        QEventLoop loop;
        QObject::connect(audio, &Audio::loaded, &loop, &QEventLoop::quit);
        QTimer::singleShot(audioTimeoutMs, &loop, &QEventLoop::quit);
        loop.exec();
    }
    auto *card = new AudioCard(audio);
    QObject::connect(card, &AudioCard::mixerRequested, owner, [] {
        if (!QProcess::startDetached(QStringLiteral("pwvucontrol"), {}))
            qWarning("could not start pwvucontrol");
        QCoreApplication::quit();
    });
    return card;
}

/// Lets a later launch close this one.
class Remote : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "local.waybar.Popup")

public Q_SLOTS:
    Q_SCRIPTABLE void Close() { QCoreApplication::quit(); }
};

} // namespace

int main(int argc, char *argv[])
{
    const QString kind = argc == 2 ? QString::fromLocal8Bit(argv[1]) : QString();
    if (kind != mediaKind && kind != audioKind) {
        std::fputs("usage: waybar-popup media|audio\n", stderr);
        return 2;
    }

    qputenv("QT_QPA_PLATFORM", "wayland");
    // The cards draw themselves, so loading a desktop theme would only slow them down
    qputenv("QT_QPA_PLATFORMTHEME", "");
    QApplication::setStyle(QStringLiteral("Fusion"));
    QApplication app(argc, argv);

    QPalette tooltip = QToolTip::palette();
    tooltip.setColor(QPalette::ToolTipBase, QColor(38, 41, 44));
    tooltip.setColor(QPalette::ToolTipText, Qt::white);
    QToolTip::setPalette(tooltip);

    auto bus = QDBusConnection::sessionBus();
    Remote remote;
    bus.registerObject(objectPath, &remote, QDBusConnection::ExportScriptableSlots);
    if (!bus.registerService(serviceName(kind))) {
        bus.call(closeMessage(kind));
        return 0;
    }
    bus.send(closeMessage(kind == mediaKind ? audioKind : mediaKind));

    const QPoint cursor = cursorPosition();
    QScreen *active = QGuiApplication::screenAt(cursor);
    if (!active)
        active = QGuiApplication::primaryScreen();

    Card *card = kind == mediaKind ? makeMediaCard(&app) : makeAudioCard(&app);
    std::vector<std::unique_ptr<PopupWindow>> windows;
    for (QScreen *screen : QGuiApplication::screens()) {
        auto window = std::make_unique<PopupWindow>(screen);
        if (screen == active)
            window->setCard(card, cursor.x() - screen->geometry().x());
        window->show();
        windows.push_back(std::move(window));
    }
    return app.exec();
}

#include "main.moc"
