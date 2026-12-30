#pragma once

#include <QWidget>

class Card;

/// Transparent layer covering one monitor, so a click outside the card closes it.
class PopupWindow : public QWidget {
    Q_OBJECT

public:
    explicit PopupWindow(QScreen *screen);

    /// @param centerX horizontal position to centre the card on, in window coordinates
    void setCard(Card *card, int centerX);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;

private:
    Card *m_card = nullptr;
};
