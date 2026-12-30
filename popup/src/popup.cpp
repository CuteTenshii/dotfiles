#include "popup.h"

#include "widgets.h"

#include <LayerShellQt/Window>
#include <QCoreApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScreen>

#include <algorithm>

using LayerWindow = LayerShellQt::Window;

namespace {
constexpr int screenMargin = 6;
}

PopupWindow::PopupWindow(QScreen *screen)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setWindowFlag(Qt::FramelessWindowHint);
    setScreen(screen);
    resize(screen->size());
    winId();

    auto *layer = LayerWindow::get(windowHandle());
    // Shares the bar's namespace to get its Hyprland blur rule
    layer->setScope(QStringLiteral("waybar"));
    layer->setLayer(LayerWindow::LayerTop);
    layer->setScreen(screen);
    layer->setAnchors({LayerWindow::AnchorTop, LayerWindow::AnchorBottom,
                       LayerWindow::AnchorLeft, LayerWindow::AnchorRight});
    layer->setKeyboardInteractivity(LayerWindow::KeyboardInteractivityNone);
}

void PopupWindow::setCard(Card *card, int centerX)
{
    m_card = card;
    card->setParent(this);
    card->installEventFilter(this);
    card->adjustSize();
    const int rightmost = width() - card->width() - screenMargin;
    card->move(std::max(screenMargin, std::min(centerX - card->width() / 2, rightmost)), screenMargin);
    // Otherwise the first button opens with a focus ring
    setFocusPolicy(Qt::ClickFocus);
    setFocus();
    LayerWindow::get(windowHandle())
        ->setKeyboardInteractivity(LayerWindow::KeyboardInteractivityExclusive);
}

bool PopupWindow::eventFilter(QObject *watched, QEvent *event)
{
    // Rows come and go while the popup is open
    if (watched == m_card && event->type() == QEvent::LayoutRequest)
        m_card->adjustSize();
    return QWidget::eventFilter(watched, event);
}

void PopupWindow::mousePressEvent(QMouseEvent *event)
{
    if (!m_card || !m_card->geometry().contains(event->position().toPoint()))
        QCoreApplication::quit();
}

void PopupWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->key() == Qt::Key_Escape)
        QCoreApplication::quit();
    else
        QWidget::keyPressEvent(event);
}
