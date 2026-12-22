#include "edit-bar.hpp"
#include "special-chars-dialog.hpp"

#include <obs-module.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColorDialog>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QKeyEvent>
#include <QFile>
#include <QFontDialog>
#include <QFontInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPolygonF>
#include <QPushButton>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QShortcut>
#include <QStyleOptionButton>
#include <QStyleOptionMenuItem>
#include <QStylePainter>
#include <QSvgRenderer>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFormat>
#include <QTextLayout>
#include <QTextList>
#include <QTextListFormat>
#include <QTime>
#include <QTimer>
#include <QValidator>
#include <QVector>
#include <QWidgetAction>
#include <functional>

void FontMenu::initStyleOption(QStyleOptionMenuItem *option,
                               const QAction *action) const
{
    QMenu::initStyleOption(option, action);
    if (option && action && !action->font().family().isEmpty())
        option->font = action->font();
}

FontSizeGroup::FontSizeGroup(TextEditActions *acts, QWidget *parent)
    : QWidget(parent)
    , m_acts(acts)
{
    setObjectName(QStringLiteral("textFontSizeGroup"));

    auto *lay = new QHBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    const TextActions &a = acts->actions();

    m_minus = new QPushButton(this);
    m_minus->setObjectName(QStringLiteral("textFontSizeMinus"));
    m_minus->setFixedSize(24, 26);
    m_minus->setIconSize(QSize(18, 18));
    m_minus->setAutoRepeat(true);
    m_minus->setAutoRepeatDelay(400);
    m_minus->setAutoRepeatInterval(100);
    m_minus->setStyleSheet(QStringLiteral(
        "#textFontSizeMinus { height: 24px; min-height: 24px;"
        " max-height: 24px; margin: 0px; padding: 0px;"
        " border-right-width: 0px;"
        " border-top-right-radius: 0px;"
        " border-bottom-right-radius: 0px; }"));

    m_plus = new QPushButton(this);
    m_plus->setObjectName(QStringLiteral("textFontSizePlus"));
    m_plus->setFixedSize(24, 26);
    m_plus->setIconSize(QSize(18, 18));
    m_plus->setAutoRepeat(true);
    m_plus->setAutoRepeatDelay(400);
    m_plus->setAutoRepeatInterval(100);
    m_plus->setStyleSheet(QStringLiteral(
        "#textFontSizePlus { height: 24px; min-height: 24px;"
        " max-height: 24px; margin: 0px; padding: 0px;"
        " border-left-width: 0px;"
        " border-top-left-radius: 0px;"
        " border-bottom-left-radius: 0px; }"));
    const QColor tint = palette().color(QPalette::Text);
    m_minus->setIcon(fluentIcon("subtract-16-regular", tint));
    m_plus->setIcon(fluentIcon("add-16-regular", tint));

    m_edit = new SizeEdit(this);
    m_edit->setObjectName(QStringLiteral("textFontSizeEdit"));
    m_edit->setFixedWidth(48);
    m_edit->setAlignment(Qt::AlignCenter);
    m_edit->setValidator(new QIntValidator(1, 999, m_edit));
    m_edit->setStyleSheet(QStringLiteral(
        "#textFontSizeEdit { border: 1px solid palette(button); }"));

    const QString tip = T("TextFontSize");
    m_minus->setToolTip(tip);
    m_edit->setToolTip(tip);
    m_plus->setToolTip(tip);
    lay->addWidget(m_minus);
    lay->addWidget(m_edit);
    lay->addWidget(m_plus);

    connect(m_minus, &QPushButton::clicked, this, [this]() {
        if (!m_acts)
            return;
        m_acts->applyFontSize(m_acts->currentFontSize() - 1);
        syncFromEditor();
    });
    connect(m_plus, &QPushButton::clicked, this, [this]() {
        if (!m_acts)
            return;
        m_acts->applyFontSize(m_acts->currentFontSize() + 1);
        syncFromEditor();
    });

    auto commit = [this]() {
        if (!m_acts)
            return;
        bool ok = false;
        const int v = m_edit->text().trimmed().toInt(&ok);
        if (ok)
            m_acts->applyFontSize(v);
        const int real = m_acts->currentFontSize();
        if (m_edit->text() != QString::number(real))
            m_edit->setText(QString::number(real));
    };
    connect(m_edit, &QLineEdit::editingFinished, this, commit);
    static_cast<SizeEdit *>(m_edit)->onEnter = commit;

    if (a.moreFonts) {
        setEnabled(a.moreFonts->isEnabled());
        connect(a.moreFonts, &QAction::changed, this, [this]() {
            if (m_acts && m_acts->actions().moreFonts)
                setEnabled(m_acts->actions().moreFonts->isEnabled());
        });
    }

    m_syncTimer = new QTimer(this);
    m_syncTimer->setSingleShot(true);
    m_syncTimer->setInterval(0);
    connect(m_syncTimer, &QTimer::timeout, this,
            &FontSizeGroup::syncFromEditor);
    if (QTextEdit *ed = acts->editor()) {
        auto req = [this]() {
            if (m_syncTimer && !m_syncTimer->isActive())
                m_syncTimer->start();
        };
        connect(ed, &QTextEdit::currentCharFormatChanged, this,
                [req](const QTextCharFormat &) { req(); });
        connect(ed, &QTextEdit::cursorPositionChanged, this, req);
        connect(ed, &QTextEdit::textChanged, this, req);
    }
    syncFromEditor();
}

void FontSizeGroup::syncFromEditor()
{
    if (!m_acts || !m_acts->editor() || !m_edit)
        return;
    if (m_edit->hasFocus())
        return;
    const QString want = QString::number(m_acts->currentFontSize());
    if (m_edit->text() != want)
        m_edit->setText(want);
}

void FontSizeGroup::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    switch (event->type()) {
    case QEvent::StyleChange:
    case QEvent::PaletteChange:
    case QEvent::ThemeChange: {
        const QColor c = palette().color(QPalette::Text);
        if (m_minus)
            m_minus->setIcon(fluentIcon("subtract-16-regular", c));
        if (m_plus)
            m_plus->setIcon(fluentIcon("add-16-regular", c));
        break;
    }
    default:
        break;
    }
}
