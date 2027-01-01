#include "widgets.h"

#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QTextDocument>

#include <algorithm>

namespace {
constexpr int cardRadius = 16;
constexpr QColor cardColor(20, 22, 24, 235);
constexpr int knobRadius = 6;
constexpr int trackHeight = 4;
} // namespace

QFont theme::textFont(int pixelSize, QFont::Weight weight)
{
    QFont font;
    font.setFamilies({QStringLiteral("Segoe UI Variable Static Text"), QStringLiteral("Roboto"),
                      QStringLiteral("Helvetica"), QStringLiteral("Arial")});
    font.setPixelSize(pixelSize);
    font.setWeight(weight);
    return font;
}

QFont theme::iconFont(int pixelSize)
{
    QFont font(QStringLiteral("Font Awesome 7 Free"));
    font.setPixelSize(pixelSize);
    font.setWeight(QFont::Black);
    return font;
}

QPainterPath theme::rounded(const QRectF &rect, qreal radius)
{
    QPainterPath path;
    path.addRoundedRect(rect, radius, radius);
    return path;
}

void setPlainToolTip(QWidget *widget, const QString &text)
{
    // Qt guesses the format, and shows entities as is when it finds no tag
    widget->setToolTip(text.isEmpty() ? QString() : Qt::convertFromPlainText(text, Qt::WhiteSpacePre));
}

Card::Card(QWidget *parent)
    : QWidget(parent)
{
    setFixedWidth(cardWidth);
}

void Card::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillPath(theme::rounded(rect(), cardRadius), cardColor);
}

IconButton::IconButton(const QString &icon, const QString &name, QWidget *parent)
    : QAbstractButton(parent)
{
    setText(icon);
    setName(name);
    setFont(theme::iconFont(14));
    setFocusPolicy(Qt::TabFocus);
    setAttribute(Qt::WA_Hover);
}

void IconButton::setName(const QString &name)
{
    setAccessibleName(name);
    setPlainToolTip(this, name);
}

void IconButton::setHighlighted(bool highlighted)
{
    m_highlighted = highlighted;
    update();
}

QSize IconButton::sizeHint() const
{
    return {36, 32};
}

void IconButton::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QPainterPath shape = theme::rounded(rect(), theme::innerRadius);

    if (m_highlighted) {
        constexpr int underline = 3;
        painter.fillPath(shape, theme::accentFill);
        QPainterPath inner = shape.translated(0, -underline);
        painter.fillPath(shape.subtracted(inner), theme::accent);
    }
    if (isDown())
        painter.fillPath(shape, theme::pressedFill);
    else if (isEnabled() && underMouse())
        painter.fillPath(shape, theme::hoverFill);
    if (hasFocus()) {
        painter.setPen(QPen(theme::accent, 2));
        painter.drawPath(theme::rounded(QRectF(rect()).adjusted(1, 1, -1, -1), theme::innerRadius - 1));
    }

    painter.setPen(isEnabled() ? theme::text : theme::disabled);
    painter.drawText(rect(), Qt::AlignCenter, text());
}

void IconButton::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)
        click();
    else
        QAbstractButton::keyPressEvent(event);
}

ElidedLabel::ElidedLabel(const QFont &font, const QColor &color, QWidget *parent)
    : QLabel(parent)
{
    setTextFormat(Qt::PlainText);
    setFont(font);
    QPalette colors = palette();
    colors.setColor(QPalette::WindowText, color);
    setPalette(colors);
}

QSize ElidedLabel::sizeHint() const
{
    return {0, QLabel::sizeHint().height()};
}

QSize ElidedLabel::minimumSizeHint() const
{
    return sizeHint();
}

void ElidedLabel::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setPen(palette().color(QPalette::WindowText));
    painter.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter,
                     fontMetrics().elidedText(text(), Qt::ElideRight, width()));
}

VolumeSlider::VolumeSlider(QWidget *parent)
    : QAbstractSlider(parent)
{
    setOrientation(Qt::Horizontal);
    setRange(0, 100);
    setSingleStep(2);
    setPageStep(10);
    setFocusPolicy(Qt::TabFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void VolumeSlider::setMuted(bool muted)
{
    m_muted = muted;
    update();
}

QSize VolumeSlider::sizeHint() const
{
    return {80, 32};
}

void VolumeSlider::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(Qt::NoPen);

    const bool active = isEnabled() && !m_muted;
    const qreal centerY = height() / 2.0;
    const qreal knobX = knobRadius + (width() - 2.0 * knobRadius) * value() / maximum();
    const QRectF track(knobRadius, centerY - trackHeight / 2.0, width() - 2.0 * knobRadius, trackHeight);
    painter.fillPath(theme::rounded(track, trackHeight / 2.0), theme::pressedFill);
    QRectF filled = track;
    filled.setRight(knobX);
    painter.fillPath(theme::rounded(filled, trackHeight / 2.0), active ? theme::accent : theme::disabled);

    painter.setBrush(active ? theme::text : theme::secondaryText);
    painter.drawEllipse(QPointF(knobX, centerY), knobRadius, knobRadius);
    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(theme::accent, 2));
        painter.drawPath(theme::rounded(QRectF(rect()).adjusted(1, 1, -1, -1), theme::innerRadius));
    }
}

void VolumeSlider::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        event->ignore();
        return;
    }
    setSliderDown(true);
    setValue(valueAt(event->position().x()));
}

void VolumeSlider::mouseMoveEvent(QMouseEvent *event)
{
    if (isSliderDown())
        setValue(valueAt(event->position().x()));
}

void VolumeSlider::mouseReleaseEvent(QMouseEvent *)
{
    setSliderDown(false);
}

int VolumeSlider::valueAt(qreal x) const
{
    const qreal fraction = (x - knobRadius) / std::max(1.0, width() - 2.0 * knobRadius);
    return qRound(std::clamp(fraction, 0.0, 1.0) * maximum());
}
