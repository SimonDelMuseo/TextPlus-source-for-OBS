#pragma once

#include "edit-bar.hpp"

#include <QFontMetrics>
#include <QPaintEvent>
#include <QPainter>

class MenuContext : public FontMenu
{
public:
    explicit MenuContext(TextEditActions *acts, QWidget *parent = nullptr);
    void paintEvent(QPaintEvent *event) override
    {
        QMenu::paintEvent(event);

        const QFont f = font();
        const QFontMetrics fm(f);
        QPainter p(this);
        p.setFont(f);
        for (QAction *act : actions()) {
            if (act->isSeparator() || !act->isVisible())
                continue;
            const QString tip = act->toolTip();
            const QString txt = act->text();
            if (tip.size() <= txt.size() || !tip.startsWith(txt))
                continue;
            const QString accel = tip.mid(txt.size()).trimmed();
            if (accel.isEmpty())
                continue;
            const QRect r = actionGeometry(act);
            if (r.isEmpty())
                continue;
            const int tw = fm.horizontalAdvance(accel);
            p.setPen(palette().color(
                act->isEnabled() ? QPalette::Active : QPalette::Disabled,
                QPalette::Text));
            p.drawText(QRect(r.right() - 16 - tw, r.top(), tw + 2,
                             r.height()),
                       Qt::AlignLeft | Qt::AlignVCenter, accel);
        }
    }
};
