#include "audio.h"

#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>

#include <pulse/error.h>
#include <pulse/proplist.h>
#include <pulse/subscribe.h>
#include <pulse/volume.h>

#include <algorithm>

namespace {

// Added by Vencord for screen sharing, never a microphone anyone would pick
const QString screenShareSource = QStringLiteral("vencord-screen-share");
// Silent stream that speech-dispatcher keeps open
const QString speechDummyBinary = QStringLiteral("sd_dummy");

QString textProperty(const pa_proplist *properties, const char *key)
{
    return QString::fromUtf8(pa_proplist_gets(properties, key));
}

int toPercent(const pa_cvolume &volume)
{
    return qRound(pa_cvolume_max(&volume) * 100.0 / PA_VOLUME_NORM);
}

/// Keeps the balance between channels.
pa_cvolume scaled(pa_cvolume volume, int percent)
{
    pa_cvolume_scale(&volume, static_cast<pa_volume_t>(PA_VOLUME_NORM * (percent / 100.0)));
    return volume;
}

template<typename Info>
QString deviceLabel(const Info *info)
{
    const QString description = QString::fromUtf8(info->description);
    if (!info->active_port)
        return description;
    // The description names the graphics card, the nick names the monitor
    const QString nick = textProperty(info->proplist, "node.nick");
    if (info->active_port->type == PA_DEVICE_PORT_TYPE_HDMI && !nick.isEmpty())
        return nick + QStringLiteral(" (HDMI)");
    const QString device = textProperty(info->proplist, PA_PROP_DEVICE_DESCRIPTION);
    if (device.isEmpty())
        return description;
    if (info->n_ports < 2)
        return device;
    return QStringLiteral("%1 (%2)").arg(device, QString::fromUtf8(info->active_port->description));
}

/// Steam sets this for everything it launches, Proton games included.
QString steamAppId(const pa_proplist *properties)
{
    const QString process = textProperty(properties, PA_PROP_APPLICATION_PROCESS_ID);
    QFile environment(QStringLiteral("/proc/%1/environ").arg(process));
    if (process.isEmpty() || !environment.open(QIODevice::ReadOnly))
        return {};
    const QByteArray key = "SteamAppId=";
    for (const QByteArray &variable : environment.readAll().split('\0')) {
        const QByteArray id = variable.mid(key.size());
        if (variable.startsWith(key) && id != "0")
            return QString::fromLatin1(id);
    }
    return {};
}

struct DesktopEntry {
    QString name;
    QString icon;
    QString command;
    bool hidden = false;
};

DesktopEntry readDesktopEntry(const QString &path)
{
    DesktopEntry entry;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return entry;
    bool inMainGroup = false;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith(QLatin1Char('['))) {
            if (inMainGroup)
                break;
            inMainGroup = line == QLatin1String("[Desktop Entry]");
            continue;
        }
        const QString key = line.section(QLatin1Char('='), 0, 0).trimmed();
        const QString value = line.section(QLatin1Char('='), 1).trimmed();
        if (key == QLatin1String("Name"))
            entry.name = value;
        else if (key == QLatin1String("Icon"))
            entry.icon = value;
        else if (key == QLatin1String("Exec"))
            entry.command = value;
        else if (key == QLatin1String("NoDisplay") || key == QLatin1String("Hidden"))
            entry.hidden = entry.hidden || value == QLatin1String("true");
    }
    return entry;
}

DesktopEntry entryById(const QString &id)
{
    if (id.isEmpty() || id.contains(QLatin1Char('/')))
        return {};
    const QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation,
                                                id + QStringLiteral(".desktop"));
    return path.isEmpty() ? DesktopEntry() : readDesktopEntry(path);
}

/// Program an Exec line starts, looking past "env NAME=value".
QString launchedProgram(const QString &command)
{
    for (const QString &word : QProcess::splitCommand(command)) {
        if (word != QLatin1String("env") && !word.contains(QLatin1Char('=')))
            return QFileInfo(QStandardPaths::findExecutable(word)).canonicalFilePath();
    }
    return {};
}

/// For apps whose name matches no desktop entry, such as Firefox Nightly,
/// which only calls itself "Nightly".
DesktopEntry entryForProcess(const QString &process)
{
    QString program = QFile::symLinkTarget(QStringLiteral("/proc/%1/exe").arg(process));
    // Added by the kernel when an update replaces a running program
    const QString replaced = QStringLiteral(" (deleted)");
    if (program.endsWith(replaced))
        program.chop(replaced.size());
    if (process.isEmpty() || program.isEmpty())
        return {};

    const QString fileName = program.section(QLatin1Char('/'), -1);
    for (const QString &directory : QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation)) {
        QDirIterator files(directory, {QStringLiteral("*.desktop")}, QDir::Files, QDirIterator::Subdirectories);
        while (files.hasNext()) {
            const DesktopEntry entry = readDesktopEntry(files.next());
            if (!entry.hidden && !entry.name.isEmpty() && !entry.icon.isEmpty()
                && entry.command.contains(fileName) && launchedProgram(entry.command) == program)
                return entry;
        }
    }
    return {};
}

struct AppIdentity {
    QString label;
    QString icon;
};

AppIdentity identify(const pa_proplist *properties, const QString &name)
{
    const QString iconName = textProperty(properties, PA_PROP_APPLICATION_ICON_NAME);
    const QString steamId = steamAppId(properties);
    QStringList ids{iconName, name};
    if (!steamId.isEmpty())
        ids.prepend(QStringLiteral("steam_app_") + steamId);

    for (const QString &id : std::as_const(ids)) {
        const DesktopEntry entry = entryById(id);
        if (!entry.name.isEmpty())
            return {entry.name, entry.icon};
    }
    if (steamId.isEmpty()) {
        // The program comes before its bare name, which several apps can share
        for (const DesktopEntry &entry : {entryForProcess(textProperty(properties, PA_PROP_APPLICATION_PROCESS_ID)),
                                          entryById(textProperty(properties, PA_PROP_APPLICATION_PROCESS_BINARY))}) {
            if (!entry.name.isEmpty())
                return {entry.name, entry.icon};
        }
    }
    return {name.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive) ? name.chopped(4) : name,
            steamId.isEmpty() ? iconName : QStringLiteral("steam_icon_") + steamId};
}

} // namespace

Audio::Audio(QObject *parent)
    : QObject(parent)
    , m_loop(pa_glib_mainloop_new(nullptr))
    , m_context(pa_context_new(pa_glib_mainloop_get_api(m_loop), "waybar-popup"))
{
    pa_context_set_state_callback(m_context, &Audio::onState, this);
    pa_context_set_subscribe_callback(m_context, &Audio::onEvent, this);
    pa_context_connect(m_context, nullptr, PA_CONTEXT_NOAUTOSPAWN, nullptr);
}

Audio::~Audio()
{
    pa_context_set_state_callback(m_context, nullptr, nullptr);
    pa_context_set_subscribe_callback(m_context, nullptr, nullptr);
    pa_context_disconnect(m_context);
    pa_context_unref(m_context);
    pa_glib_mainloop_free(m_loop);
}

QList<AudioDevice> Audio::devices(Direction direction) const
{
    QList<AudioDevice> result;
    for (const Device &device : all(direction)) {
        const bool isDefault = device.id == defaultId(direction);
        if (device.id != screenShareSource || isDefault)
            result.append({device.id, device.label, isDefault});
    }
    return result;
}

AudioLevel Audio::level(Direction direction) const
{
    const auto device = defaultDevice(direction);
    if (device == all(direction).end())
        return {};
    return {toPercent(device->volume), device->muted};
}

QList<AudioApp> Audio::apps() const
{
    QMap<QString, AudioApp> result;
    for (const Stream &stream : m_streams) {
        const int percent = toPercent(stream.volume);
        const auto app = result.find(stream.app);
        if (app == result.end()) {
            result.insert(stream.app, {stream.app, stream.label, stream.icon, {percent, stream.muted}});
            continue;
        }
        app->level.percent = std::max(app->level.percent, percent);
        app->level.muted = app->level.muted && stream.muted;
    }
    return result.values();
}

void Audio::setVolume(Direction direction, int percent)
{
    const auto device = defaultDevice(direction);
    if (device == all(direction).end())
        return;
    const pa_cvolume volume = scaled(device->volume, percent);
    run(direction == Direction::Output
            ? pa_context_set_sink_volume_by_index(m_context, device.key(), &volume, nullptr, nullptr)
            : pa_context_set_source_volume_by_index(m_context, device.key(), &volume, nullptr, nullptr));
}

void Audio::toggleMute(Direction direction)
{
    const auto device = defaultDevice(direction);
    if (device == all(direction).end())
        return;
    run(direction == Direction::Output
            ? pa_context_set_sink_mute_by_index(m_context, device.key(), !device->muted, nullptr, nullptr)
            : pa_context_set_source_mute_by_index(m_context, device.key(), !device->muted, nullptr, nullptr));
}

void Audio::setDefault(Direction direction, const QString &id)
{
    const QByteArray name = id.toUtf8();
    run(direction == Direction::Output
            ? pa_context_set_default_sink(m_context, name.constData(), nullptr, nullptr)
            : pa_context_set_default_source(m_context, name.constData(), nullptr, nullptr));
}

void Audio::setAppVolume(const QString &id, int percent)
{
    for (auto stream = m_streams.cbegin(); stream != m_streams.cend(); ++stream) {
        if (stream->app != id)
            continue;
        const pa_cvolume volume = scaled(stream->volume, percent);
        run(pa_context_set_sink_input_volume(m_context, stream.key(), &volume, nullptr, nullptr));
    }
}

void Audio::toggleAppMute(const QString &id)
{
    const QList<AudioApp> current = apps();
    const auto app = std::find_if(current.begin(), current.end(),
                                  [&id](const AudioApp &candidate) { return candidate.id == id; });
    if (app == current.end())
        return;
    for (auto stream = m_streams.cbegin(); stream != m_streams.cend(); ++stream) {
        if (stream->app == id)
            run(pa_context_set_sink_input_mute(m_context, stream.key(), !app->level.muted, nullptr, nullptr));
    }
}

void Audio::onState(pa_context *context, void *self)
{
    auto *audio = static_cast<Audio *>(self);
    switch (pa_context_get_state(context)) {
    case PA_CONTEXT_READY:
        audio->m_connected = true;
        audio->requestEverything();
        break;
    case PA_CONTEXT_FAILED:
    case PA_CONTEXT_TERMINATED:
        qWarning("sound server: %s", pa_strerror(pa_context_errno(context)));
        audio->m_connected = false;
        audio->m_sinks.clear();
        audio->m_sources.clear();
        audio->m_streams.clear();
        audio->finishLoading();
        Q_EMIT audio->changed();
        break;
    default:
        break;
    }
}

void Audio::onEvent(pa_context *context, pa_subscription_event_type_t type, uint32_t index, void *self)
{
    auto *audio = static_cast<Audio *>(self);
    const bool removed = (type & PA_SUBSCRIPTION_EVENT_TYPE_MASK) == PA_SUBSCRIPTION_EVENT_REMOVE;
    switch (type & PA_SUBSCRIPTION_EVENT_FACILITY_MASK) {
    case PA_SUBSCRIPTION_EVENT_SINK:
        if (removed)
            audio->m_sinks.remove(index);
        else
            audio->run(pa_context_get_sink_info_by_index(context, index, &Audio::onSink, self));
        break;
    case PA_SUBSCRIPTION_EVENT_SOURCE:
        if (removed)
            audio->m_sources.remove(index);
        else
            audio->run(pa_context_get_source_info_by_index(context, index, &Audio::onSource, self));
        break;
    case PA_SUBSCRIPTION_EVENT_SINK_INPUT:
        if (removed)
            audio->m_streams.remove(index);
        else
            audio->run(pa_context_get_sink_input_info(context, index, &Audio::onStream, self));
        break;
    case PA_SUBSCRIPTION_EVENT_SERVER:
        audio->run(pa_context_get_server_info(context, &Audio::onServer, self));
        break;
    default:
        break;
    }
    if (removed)
        Q_EMIT audio->changed();
}

void Audio::onServer(pa_context *, const pa_server_info *info, void *self)
{
    auto *audio = static_cast<Audio *>(self);
    if (info) {
        audio->m_defaultSink = QString::fromUtf8(info->default_sink_name);
        audio->m_defaultSource = QString::fromUtf8(info->default_source_name);
    }
    audio->replyFinished();
}

void Audio::onSink(pa_context *, const pa_sink_info *info, int end, void *self)
{
    auto *audio = static_cast<Audio *>(self);
    if (end) {
        audio->replyFinished();
        return;
    }
    audio->m_sinks.insert(info->index, {QString::fromUtf8(info->name), deviceLabel(info),
                                        info->volume, info->mute != 0});
}

void Audio::onSource(pa_context *, const pa_source_info *info, int end, void *self)
{
    auto *audio = static_cast<Audio *>(self);
    if (end) {
        audio->replyFinished();
        return;
    }
    if (info->monitor_of_sink != PA_INVALID_INDEX)
        return;
    audio->m_sources.insert(info->index, {QString::fromUtf8(info->name), deviceLabel(info),
                                          info->volume, info->mute != 0});
}

void Audio::onStream(pa_context *, const pa_sink_input_info *info, int end, void *self)
{
    auto *audio = static_cast<Audio *>(self);
    if (end) {
        audio->replyFinished();
        return;
    }
    const QString name = textProperty(info->proplist, PA_PROP_APPLICATION_NAME);
    // Loopbacks have no application name
    if (name.isEmpty() || !info->has_volume || !info->volume_writable
        || textProperty(info->proplist, PA_PROP_APPLICATION_PROCESS_BINARY) == speechDummyBinary)
        return;
    // Volume changes arrive here too, and an app's identity never changes
    const auto known = audio->m_streams.constFind(info->index);
    const AppIdentity identity = known != audio->m_streams.cend()
        ? AppIdentity{known->label, known->icon} : identify(info->proplist, name);
    audio->m_streams.insert(info->index, {name, identity.label, identity.icon, info->volume, info->mute != 0});
}

void Audio::requestEverything()
{
    const auto mask = static_cast<pa_subscription_mask_t>(
        PA_SUBSCRIPTION_MASK_SINK | PA_SUBSCRIPTION_MASK_SOURCE
        | PA_SUBSCRIPTION_MASK_SINK_INPUT | PA_SUBSCRIPTION_MASK_SERVER);
    run(pa_context_subscribe(m_context, mask, nullptr, nullptr));
    m_pendingReplies = 4;
    run(pa_context_get_server_info(m_context, &Audio::onServer, this));
    run(pa_context_get_sink_info_list(m_context, &Audio::onSink, this));
    run(pa_context_get_source_info_list(m_context, &Audio::onSource, this));
    run(pa_context_get_sink_input_info_list(m_context, &Audio::onStream, this));
}

void Audio::replyFinished()
{
    if (!m_loaded && --m_pendingReplies > 0)
        return;
    finishLoading();
    Q_EMIT changed();
}

void Audio::finishLoading()
{
    if (m_loaded)
        return;
    m_loaded = true;
    Q_EMIT loaded();
}

void Audio::run(pa_operation *operation)
{
    if (operation)
        pa_operation_unref(operation);
    else
        qWarning("sound server request failed: %s", pa_strerror(pa_context_errno(m_context)));
}

const Audio::Devices &Audio::all(Direction direction) const
{
    return direction == Direction::Output ? m_sinks : m_sources;
}

const QString &Audio::defaultId(Direction direction) const
{
    return direction == Direction::Output ? m_defaultSink : m_defaultSource;
}

Audio::Devices::const_iterator Audio::defaultDevice(Direction direction) const
{
    const Devices &devices = all(direction);
    return std::find_if(devices.begin(), devices.end(), [this, direction](const Device &device) {
        return device.id == defaultId(direction);
    });
}
