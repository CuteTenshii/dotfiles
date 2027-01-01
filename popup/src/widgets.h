#pragma once

#include <QAbstractButton>
#include <QAbstractSlider>
#include <QLabel>
#include <QPainterPath>
#include <QWidget>

namespace theme {
constexpr int innerRadius = 8;
constexpr QColor accent(0x92, 0x6e, 0xe4);
constexpr QColor accentFill(0x92, 0x6e, 0xe4, 64);
constexpr QColor text(255, 255, 255);
constexpr QColor secondaryText(255, 255, 255, 191);
constexpr QColor disabled(255, 255, 255, 89);
constexpr QColor faintFill(255, 255, 255, 20);
constexpr QColor hoverFill(255, 255, 255, 31);
constexpr QColor pressedFill(255, 255, 255, 51);

QFont textFont(int pixelSize, QFont::Weight weight = QFont::Normal);
QFont iconFont(int pixelSize);
QPainterPath rounded(const QRectF &rect, qreal radius);
} // namespace theme

/// Shows the text literally, whatever markup it seems to contain.
void setPlainToolTip(QWidget *widget, const QString &text);

/// Rounded background shared by every popup.
class Card : public QWidget {
    Q_OBJECT

public:
    static constexpr int cardWidth = 340;
    static constexpr int padding = 12;

    explicit Card(QWidget *parent = nullptr);

protected:
    void paintEvent(QPaintEvent *event) override;
};

/// Icon button drawn like the bar's workspace buttons.
class IconButton : public QAbstractButton {
    Q_OBJECT

public:
    IconButton(const QString &icon, const QString &name, QWidget *parent = nullptr);

    void setName(const QString &name);
    void setHighlighted(bool highlighted);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    bool m_highlighted = false;
};

/// One line of text, cut off with an ellipsis instead of widening the card.
class ElidedLabel : public QLabel {
    Q_OBJECT

public:
    ElidedLabel(const QFont &font, const QColor &color, QWidget *parent = nullptr);
    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
};

class VolumeSlider : public QAbstractSlider {
    Q_OBJECT

public:
    explicit VolumeSlider(QWidget *parent = nullptr);
    void setMuted(bool muted);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    int valueAt(qreal x) const;

    bool m_muted = false;
};
