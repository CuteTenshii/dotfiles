#pragma once

#include "widgets.h"

#include <QFileSystemWatcher>
#include <QPixmap>

class Players;

class Cover : public QWidget {
    Q_OBJECT

public:
    /// @param stateFile file in which media.sh writes the current cover's path
    explicit Cover(const QString &stateFile, QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    void reload();

    QString m_stateFile;
    QFileSystemWatcher m_watcher;
    QPixmap m_image;
};

/// Current track with playback controls.
class MediaCard : public Card {
    Q_OBJECT

public:
    MediaCard(Players *players, const QString &coverStateFile, QWidget *parent = nullptr);

private:
    void refresh();

    Players *m_players;
    ElidedLabel *m_title;
    ElidedLabel *m_artist;
    ElidedLabel *m_album;
    IconButton *m_shuffle;
    IconButton *m_previous;
    IconButton *m_toggle;
    IconButton *m_next;
    IconButton *m_repeat;
};
