#pragma once

#include <QList>
#include <QMap>
#include <QObject>
#include <QString>

#include <pulse/context.h>
#include <pulse/glib-mainloop.h>
#include <pulse/introspect.h>

enum class Direction { Output, Input };

struct AudioLevel {
    int percent = 0;
    bool muted = false;
};

struct AudioDevice {
    QString id;
    QString label;
    bool isDefault = false;
};

struct AudioApp {
    QString id;
    QString label;
    /// Icon theme name or absolute path, empty when unknown.
    QString icon;
    AudioLevel level;
};

/// Devices and per-app volumes of the PulseAudio (or PipeWire) server.
class Audio : public QObject {
    Q_OBJECT

public:
    explicit Audio(QObject *parent = nullptr);
    ~Audio() override;

    /// True once the first state has arrived or the connection has failed.
    bool isLoaded() const { return m_loaded; }
    bool isConnected() const { return m_connected; }

    QList<AudioDevice> devices(Direction direction) const;
    /// Level of the default device.
    AudioLevel level(Direction direction) const;
    /// One entry per app, however many streams it plays.
    QList<AudioApp> apps() const;

    void setVolume(Direction direction, int percent);
    void toggleMute(Direction direction);
    void setDefault(Direction direction, const QString &id);
    void setAppVolume(const QString &id, int percent);
    void toggleAppMute(const QString &id);

Q_SIGNALS:
    void changed();
    void loaded();

private:
    struct Device {
        QString id;
        QString label;
        pa_cvolume volume;
        bool muted;
    };
    struct Stream {
        QString app;
        QString label;
        QString icon;
        pa_cvolume volume;
        bool muted;
    };
    using Devices = QMap<uint32_t, Device>;

    static void onState(pa_context *context, void *self);
    static void onEvent(pa_context *context, pa_subscription_event_type_t type, uint32_t index, void *self);
    static void onServer(pa_context *context, const pa_server_info *info, void *self);
    static void onSink(pa_context *context, const pa_sink_info *info, int end, void *self);
    static void onSource(pa_context *context, const pa_source_info *info, int end, void *self);
    static void onStream(pa_context *context, const pa_sink_input_info *info, int end, void *self);

    void requestEverything();
    void replyFinished();
    void finishLoading();
    void run(pa_operation *operation);

    const Devices &all(Direction direction) const;
    const QString &defaultId(Direction direction) const;
    Devices::const_iterator defaultDevice(Direction direction) const;

    pa_glib_mainloop *m_loop;
    pa_context *m_context;
    Devices m_sinks;
    Devices m_sources;
    QMap<uint32_t, Stream> m_streams;
    QString m_defaultSink;
    QString m_defaultSource;
    int m_pendingReplies = 0;
    bool m_loaded = false;
    bool m_connected = false;
};
