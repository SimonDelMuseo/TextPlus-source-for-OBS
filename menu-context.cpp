#include "menu-context.hpp"
#include "edit-bar.hpp"

#include <QTextEdit>
#include <QWidgetAction>

MenuContext::MenuContext(TextEditActions *acts, QWidget *parent)
    : FontMenu(parent)
{
    const TextActions &a = acts->actions();

    if (!acts->editor()->isReadOnly()) {
        auto *stripAct = new QWidgetAction(this);
        stripAct->setDefaultWidget(new TextMenuStrip(acts, this));
        addAction(stripAct);
        addSeparator();
    }

    addAction(a.undo);
    addAction(a.redo);
    addSeparator();
    addAction(a.cut);
    addAction(a.copy);
    addAction(a.paste);
    addAction(a.pastePlain);
    addSeparator();
    addAction(a.selectAll);

    if (!acts->editor()->isReadOnly()) {
        addSeparator();
        addAction(a.clearFormat);
    }

    for (QAction *act : actions()) {
        if (act->isSeparator())
            continue;
        const QString t = act->text();
        const qsizetype i = t.indexOf(QLatin1Char('\t'));
        if (i >= 0)
            act->setText(t.left(i));
    }

    connect(this, &QMenu::aboutToShow, this, [acts]() {
        acts->refresh();
    });
}
