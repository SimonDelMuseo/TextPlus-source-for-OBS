#include "edit-bar.hpp"
#include "special-chars-dialog.hpp"

#include <obs-module.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColorDialog>
#include <QCoreApplication>
#include <QCursor>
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
#include <QVariant>
#include <QVector>
#include <QWidgetAction>
#include <functional>

namespace
{
QString T(const char *key)
{
    return QString::fromUtf8(obs_module_text(key));
}

QString accel(QKeySequence::StandardKey key)
{
    if (QCoreApplication::testAttribute(
            Qt::AA_DontShowShortcutsInContextMenus))
        return QString();
    return QLatin1Char('\t') +
           QKeySequence(key).toString(QKeySequence::NativeText);
}

QString accelSeq(const QKeySequence &seq)
{
    if (QCoreApplication::testAttribute(
            Qt::AA_DontShowShortcutsInContextMenus))
        return QString();
    return QLatin1Char('\t') + seq.toString(QKeySequence::NativeText);
}

const QTextListFormat::Style kListStyles[8] = {
    QTextListFormat::ListDisc,
    QTextListFormat::ListCircle,
    QTextListFormat::ListSquare,
    QTextListFormat::ListDecimal,
    QTextListFormat::ListLowerAlpha,
    QTextListFormat::ListUpperAlpha,
    QTextListFormat::ListLowerRoman,
    QTextListFormat::ListUpperRoman,
};
const char *const kListKeys[8] = {
    "TextListDisc",       "TextListCircle",       "TextListSquare",
    "TextListDecimal",    "TextListLowerAlpha",   "TextListUpperAlpha",
    "TextListLowerRoman", "TextListUpperRoman",
};

const int kSpacingPcts[10] = {100, 110, 120, 130, 140,
                              150, 200, 250, 300, 400};
const char *const kSpacingKeys[10] = {
    "TextLineSpacing1",  "TextLineSpacing11", "TextLineSpacing12",
    "TextLineSpacing13", "TextLineSpacing14", "TextLineSpacing15",
    "TextLineSpacing2",  "TextLineSpacing25", "TextLineSpacing3",
    "TextLineSpacing4",
};
const qreal kWordSpacingPx[] = {0, 1, 5, 10, 20, 30, 40};
const qreal kLetterSpacingPx[] = {0, 0.5, 1, 2, 3, 5, 10};

const char *const kFontFamilies[14] = {
    "Cambria Math",   "Arial",        "Calibri",   "Comic Sans MS",
    "Consolas",       "Courier New",  "Georgia",   "Impact",
    "Segoe Print",    "Segoe Script", "Segoe UI",  "Tahoma",
    "Times New Roman", "Verdana",
};

QIcon fluentIcon(const char *name, const QColor &color)
{
    QFile f(QStringLiteral(":/icons/fluent/") +
            QString::fromLatin1(name) + QStringLiteral(".svg"));
    if (!f.open(QIODevice::ReadOnly))
        return QIcon();
    QSvgRenderer renderer(f.readAll());
    if (!renderer.isValid())
        return QIcon();
    QIcon icon;
    const int px = 18;
    for (int dpr = 1; dpr <= 2; ++dpr) {
        QPixmap pm(px * dpr, px * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        renderer.render(&p, QRectF(0, 0, px * dpr, px * dpr));
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        p.fillRect(QRectF(0, 0, px * dpr, px * dpr), color);
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

QIcon textColorIcon(const QColor &tint, const QColor &barColor)
{
    QFile f(QStringLiteral(":/icons/fluent/text-color-16-regular.svg"));
    if (!f.open(QIODevice::ReadOnly))
        return QIcon();
    QSvgRenderer renderer(f.readAll());
    if (!renderer.isValid())
        return QIcon();
    QIcon icon;
    const int px = 18;
    for (int dpr = 1; dpr <= 2; ++dpr) {
        QPixmap pm(px * dpr, px * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        renderer.render(&p, QRectF(0, 0, px * dpr, px * dpr));
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        p.fillRect(QRectF(0, 0, px * dpr, px * dpr), tint);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        if (barColor.isValid()) {
            const qreal s = qreal(px * dpr) / 16.0;
            p.setPen(Qt::NoPen);
            p.setBrush(barColor);
            p.drawRoundedRect(QRectF(3.0 * s, 11.0 * s,
                                     10.0 * s, 3.0 * s),
                              0.5 * s, 0.5 * s);
        }
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

QIcon underlineColorIcon(const QColor &tint, const QColor &barColor)
{
    QFile f(QStringLiteral(
        ":/icons/fluent/align-end-vertical-20-regular.svg"));
    if (!f.open(QIODevice::ReadOnly))
        return QIcon();
    QSvgRenderer renderer(f.readAll());
    if (!renderer.isValid())
        return QIcon();
    QIcon icon;
    const int px = 18;
    for (int dpr = 1; dpr <= 2; ++dpr) {
        QPixmap pm(px * dpr, px * dpr);
        pm.setDevicePixelRatio(dpr);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing);
        renderer.render(&p, QRectF(0, 0, px * dpr, px * dpr));
        p.setCompositionMode(QPainter::CompositionMode_SourceIn);
        p.fillRect(QRectF(0, 0, px * dpr, px * dpr), tint);
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        if (barColor.isValid()) {
            const qreal s = qreal(px * dpr) / 20.0;
            p.setPen(Qt::NoPen);
            p.setBrush(barColor);
            p.drawRoundedRect(QRectF(5.0 * s, 9.0 * s,
                                     10.0 * s, 4.0 * s),
                              1.0 * s, 1.0 * s);
        }
        p.end();
        icon.addPixmap(pm);
    }
    return icon;
}

void syncFontBtn(QPushButton *btn, TextEditActions *acts,
                 const QFont &baseFont)
{
    if (!btn || !acts || !acts->editor())
        return;
    const QString fam = acts->editor()->currentFont().family();
    if (fam.isEmpty())
        return;
    if (btn->text() != fam) {
        QFont f = baseFont;
        f.setFamily(fam);
        btn->setFont(f);
        btn->setText(fam);
        btn->setToolTip(
            T("TextFontMenu") + QStringLiteral(": ") + fam);
    }
    QFont ref = btn->font();
    ref.setFamily(QStringLiteral("Segoe Print"));
    const int w = QFontMetrics(ref)
                      .horizontalAdvance(QStringLiteral("Segoe Print")) +
                  19;
    if (btn->width() != w)
        btn->setFixedWidth(w);
}

void syncHlIcon(QPushButton *btn, TextEditActions *acts,
                const QPalette &pal)
{
    if (!btn || !acts || !acts->editor())
        return;
    QColor tint = pal.color(QPalette::Text);
    const QBrush b =
        acts->editor()->textCursor().charFormat().background();
    if (b.style() == Qt::SolidPattern && b.color().isValid())
        tint = b.color();
    if (btn->property("hlTint").value<QColor>() == tint)
        return;
    const QIcon ic = fluentIcon("highlight-16-regular", tint);
    if (!ic.isNull()) {
        btn->setIcon(ic);
        btn->setProperty("hlTint", tint);
    }
}

class FontBtn : public QPushButton
{
public:
    explicit FontBtn(QWidget *parent = nullptr) : QPushButton(parent) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        const int pad = 3;
        const int arrowW = 10;
        QStyleOptionButton opt;
        initStyleOption(&opt);

        QStyleOptionButton base = opt;
        base.text.clear();
        QStylePainter p(this);
        p.drawControl(QStyle::CE_PushButton, base);

        QFontMetrics fm(font());
        const int avail = width() - (pad + arrowW + pad) - pad;
        const QString txt =
            fm.elidedText(opt.text, Qt::ElideRight, qMax(0, avail));
        const int tw = txt.isEmpty() ? 0 : fm.horizontalAdvance(txt);
        QStyleOptionButton lbl = opt;
        lbl.rect = QRect(pad, 0, tw, height());
        lbl.text = txt;
        p.drawControl(QStyle::CE_PushButtonLabel, lbl);

        const QRect arrowR(width() - pad - arrowW, 0, arrowW, height());
        const QPointF c(arrowR.center());
        QPolygonF tri;
        tri << QPointF(c.x() - arrowW / 2.0, c.y() - 2.5)
            << QPointF(c.x() + arrowW / 2.0, c.y() - 2.5)
            << QPointF(c.x(), c.y() + 2.5);
        p.setPen(Qt::NoPen);
        p.setBrush(palette().color(
            isEnabled() ? QPalette::Active : QPalette::Disabled,
            QPalette::Text));
        p.drawPolygon(tri);
    }
};

class SizeEdit : public QLineEdit
{
public:
    explicit SizeEdit(QWidget *parent = nullptr) : QLineEdit(parent) {}
    std::function<void()> onEnter;

protected:
    void focusInEvent(QFocusEvent *ev) override
    {
        QLineEdit::focusInEvent(ev);
        selectAll();
    }

    void mousePressEvent(QMouseEvent *ev) override
    {
        QLineEdit::mousePressEvent(ev);
        selectAll();
    }

    void keyPressEvent(QKeyEvent *ev) override
    {
        if ((ev->key() == Qt::Key_Return || ev->key() == Qt::Key_Enter) &&
            onEnter) {
            onEnter();
            focusNextPrevChild(true);
            ev->accept();
            return;
        }
        QLineEdit::keyPressEvent(ev);
    }
};

class SpacingSpinEdit : public QDoubleSpinBox
{
public:
    explicit SpacingSpinEdit(QWidget *parent = nullptr)
        : QDoubleSpinBox(parent)
    {
    }

protected:
    void focusInEvent(QFocusEvent *ev) override
    {
        QDoubleSpinBox::focusInEvent(ev);
        lineEdit()->selectAll();
    }

    void mousePressEvent(QMouseEvent *ev) override
    {
        QDoubleSpinBox::mousePressEvent(ev);
        lineEdit()->selectAll();
    }
};

class LineSpacingEdit : public QWidget
{
public:
    explicit LineSpacingEdit(TextEditActions *acts, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_acts(acts)
    {
        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(8, 2, 8, 2);
        lay->setSpacing(6);

        m_label = new QLabel(T("TextLineSpacingCustom"), this);
        m_spin = new SpacingSpinEdit(this);
        m_spin->setObjectName(QStringLiteral("textSpacingEdit"));
        m_spin->setLocale(QLocale());
        m_spin->setRange(0.1, 10.0);
        m_spin->setSingleStep(0.1);
        m_spin->setDecimals(1);
        m_spin->setAlignment(Qt::AlignCenter);
        const QString tip = T("TextLineSpacing");
        m_label->setToolTip(tip);
        m_spin->setToolTip(tip);
        lay->addWidget(m_label);
        lay->addWidget(m_spin);
        lay->addStretch(1);

        connect(m_spin, &QDoubleSpinBox::valueChanged, this,
                [this](double v) {
                    if (m_acts)
                        m_acts->applyLineSpacing(v);
                });

        m_syncTimer = new QTimer(this);
        m_syncTimer->setSingleShot(true);
        m_syncTimer->setInterval(0);
        connect(m_syncTimer, &QTimer::timeout, this,
                &LineSpacingEdit::syncFromEditor);
        if (QTextEdit *ed = acts ? acts->editor() : nullptr) {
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

    void syncFromEditor()
    {
        if (!m_acts || !m_spin || m_spin->hasFocus())
            return;
        const double v = m_acts->currentLineSpacing();
        if (v <= 0.0)
            return;
        if (!qFuzzyCompare(m_spin->value(), v)) {
            const QSignalBlocker blk(m_spin);
            m_spin->setValue(v);
        }
    }

private:
    TextEditActions *m_acts = nullptr;
    QLabel *m_label = nullptr;
    QDoubleSpinBox *m_spin = nullptr;
    QTimer *m_syncTimer = nullptr;
};

class WordSpacingEdit : public QWidget
{
public:
    explicit WordSpacingEdit(TextEditActions *acts, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_acts(acts)
    {
        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(8, 2, 8, 2);
        lay->setSpacing(6);

        m_label = new QLabel(T("TextLineSpacingCustom"), this);
        m_spin = new SpacingSpinEdit(this);
        m_spin->setObjectName(QStringLiteral("textWordSpacingEdit"));
        m_spin->setLocale(QLocale());
        m_spin->setRange(-20.0, 100.0);
        m_spin->setSingleStep(1.0);
        m_spin->setDecimals(1);
        m_spin->setAlignment(Qt::AlignCenter);
        const QString tip = T("TextWordSpacing");
        m_label->setToolTip(tip);
        m_spin->setToolTip(tip);
        lay->addWidget(m_label);
        lay->addWidget(m_spin);
        lay->addStretch(1);

        connect(m_spin, &QDoubleSpinBox::valueChanged, this,
                [this](double v) {
                    if (m_acts)
                        m_acts->applyWordSpacing(qreal(v));
                });

        m_syncTimer = new QTimer(this);
        m_syncTimer->setSingleShot(true);
        m_syncTimer->setInterval(0);
        connect(m_syncTimer, &QTimer::timeout, this,
                &WordSpacingEdit::syncFromEditor);
        if (QTextEdit *ed = acts ? acts->editor() : nullptr) {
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

    void syncFromEditor()
    {
        if (!m_acts || !m_spin || m_spin->hasFocus())
            return;
        const double v = m_acts->currentWordSpacing();
        if (!qFuzzyCompare(m_spin->value() + 1.0, v + 1.0)) {
            const QSignalBlocker blk(m_spin);
            m_spin->setValue(v);
        }
    }

private:
    TextEditActions *m_acts = nullptr;
    QLabel *m_label = nullptr;
    QDoubleSpinBox *m_spin = nullptr;
    QTimer *m_syncTimer = nullptr;
};

class LetterSpacingEdit : public QWidget
{
public:
    explicit LetterSpacingEdit(TextEditActions *acts, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_acts(acts)
    {
        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(8, 2, 8, 2);
        lay->setSpacing(6);

        m_label = new QLabel(T("TextLineSpacingCustom"), this);
        m_spin = new SpacingSpinEdit(this);
        m_spin->setObjectName(QStringLiteral("textLetterSpacingEdit"));
        m_spin->setLocale(QLocale());
        m_spin->setRange(-10.0, 50.0);
        m_spin->setSingleStep(0.5);
        m_spin->setDecimals(1);
        m_spin->setAlignment(Qt::AlignCenter);
        const QString tip = T("TextLetterSpacing");
        m_label->setToolTip(tip);
        m_spin->setToolTip(tip);
        lay->addWidget(m_label);
        lay->addWidget(m_spin);
        lay->addStretch(1);

        connect(m_spin, &QDoubleSpinBox::valueChanged, this,
                [this](double v) {
                    if (m_acts)
                        m_acts->applyLetterSpacing(qreal(v));
                });

        m_syncTimer = new QTimer(this);
        m_syncTimer->setSingleShot(true);
        m_syncTimer->setInterval(0);
        connect(m_syncTimer, &QTimer::timeout, this,
                &LetterSpacingEdit::syncFromEditor);
        if (QTextEdit *ed = acts ? acts->editor() : nullptr) {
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

    void syncFromEditor()
    {
        if (!m_acts || !m_spin || m_spin->hasFocus())
            return;
        const double v = m_acts->currentLetterSpacing();
        if (!qFuzzyCompare(m_spin->value() + 1.0, v + 1.0)) {
            const QSignalBlocker blk(m_spin);
            m_spin->setValue(v);
        }
    }

private:
    TextEditActions *m_acts = nullptr;
    QLabel *m_label = nullptr;
    QDoubleSpinBox *m_spin = nullptr;
    QTimer *m_syncTimer = nullptr;
};

class ColorSwatch : public QWidget
{
public:
    explicit ColorSwatch(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(16, 16);
    }

    void setColor(const QColor &color)
    {
        m_color = color;
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(palette().color(QPalette::Text), 1.0));
        p.setBrush(m_color);
        p.drawRoundedRect(QRectF(rect()).adjusted(1.0, 1.0, -1.0, -1.0),
                          3.0, 3.0);
    }
private:
    QColor m_color;
};

class GradientMenuRow : public QWidget
{
public:
    GradientMenuRow(const QString &text, const QColor &swatchColor,
                    bool checked, QWidget *parent = nullptr)
        : QWidget(parent)
    {
        auto *lay = new QHBoxLayout(this);
        lay->setContentsMargins(8, 2, 8, 2);
        lay->setSpacing(6);

        auto *lbl = new QLabel(text, this);
        lbl->setToolTip(text);
        lay->addWidget(lbl);
        lay->addStretch(1);

        m_check = new QLabel(this);
        m_check->setFixedWidth(14);
        m_check->setAlignment(Qt::AlignCenter);
        m_check->setFont(QFont(QStringLiteral("Segoe UI"), 10,
                               QFont::DemiBold));
        lay->addWidget(m_check, 0, Qt::AlignVCenter);
        setChecked(checked);
        m_check->setVisible(checked);

        if (swatchColor.isValid()) {
            m_swatch = new ColorSwatch(this);
            m_swatch->setColor(swatchColor);
            lay->addWidget(m_swatch, 0, Qt::AlignVCenter);
        }
        setCursor(Qt::PointingHandCursor);
    }

    void setChecked(bool checked)
    {
        m_checked = checked;
        if (m_check) {
            m_check->setText(checked ? QStringLiteral("✓") : QString());
            m_check->setVisible(checked);
        }
    }

    void setSwatch(const QColor &color)
    {
        if (m_swatch)
            m_swatch->setColor(color);
    }
    std::function<void()> onActivate;

protected:
    void mousePressEvent(QMouseEvent *ev) override
    {
        if (ev->button() == Qt::LeftButton)
            ev->accept();
        else
            QWidget::mousePressEvent(ev);
    }

    void mouseReleaseEvent(QMouseEvent *ev) override
    {
        if (ev->button() != Qt::LeftButton || !onActivate) {
            QWidget::mouseReleaseEvent(ev);
            return;
        }
        ev->accept();
        const std::function<void()> fn = onActivate;
        QMetaObject::invokeMethod(this, [fn]() { fn(); },
                                  Qt::QueuedConnection);
    }

private:
    QLabel *m_check = nullptr;
    ColorSwatch *m_swatch = nullptr;
    bool m_checked = false;
};

class MenuRowShell : public QWidget
{
public:
    using QWidget::QWidget;

protected:
    void mousePressEvent(QMouseEvent *ev) override
    {
        if (ev->button() == Qt::LeftButton)
            ev->accept();
        else
            QWidget::mousePressEvent(ev);
    }
    void mouseReleaseEvent(QMouseEvent *ev) override
    {
        if (ev->button() == Qt::LeftButton)
            ev->accept();
        else
            QWidget::mouseReleaseEvent(ev);
    }
};

class MenuCloseOnLeave : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject *obj, QEvent *ev) override
    {
        if (ev->type() == QEvent::Leave) {
            auto *menu = qobject_cast<QMenu *>(obj);
            if (menu)
                QTimer::singleShot(160, menu, [menu]() {
                    if (menu && menu->isVisible() &&
                        !menu->geometry().contains(QCursor::pos()))
                        menu->close();
                });
        }
        return QObject::eventFilter(obj, ev);
    }
};

class MenuHoverOpen : public QObject
{
public:
    MenuHoverOpen(QObject *target, int delayMs,
                  std::function<void()> opener,
                  QObject *parent = nullptr)
        : QObject(parent)
        , m_target(target)
        , m_opener(std::move(opener))
    {
        m_timer.setSingleShot(true);
        m_timer.setInterval(delayMs);
        connect(&m_timer, &QTimer::timeout, this,
                [this]() { if (m_opener) m_opener(); });
        if (m_target)
            m_target->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *o, QEvent *ev) override
    {
        if (o == m_target) {
            switch (ev->type()) {
            case QEvent::Enter:
                m_timer.start();
                break;
            case QEvent::Leave:
            case QEvent::MouseButtonPress:
                m_timer.stop();
                break;
            default:
                break;
            }
        }
        return QObject::eventFilter(o, ev);
    }

private:
    QObject *m_target = nullptr;
    std::function<void()> m_opener;
    QTimer m_timer;
};

class BarFlowLayout : public QLayout
{
public:
    explicit BarFlowLayout(QWidget *parent) : QLayout(parent) {}

    void addItem(QLayoutItem *item) override { m_items.append(item); }
    int count() const override { return m_items.size(); }
    QLayoutItem *itemAt(int i) const override { return m_items.value(i); }
    QLayoutItem *takeAt(int i) override
    {
        return (i >= 0 && i < m_items.size()) ? m_items.takeAt(i)
                                              : nullptr;
    }

    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override
    {
        return doLayout(QRect(0, 0, w, 0), false);
    }

    QSize sizeHint() const override
    {
        return QSize(singleRowWidth(), doLayout(
                         QRect(0, 0, 1000000, 0), false));
    }

    QSize minimumSize() const override
    {
        int maxW = 0;
        for (QLayoutItem *it : m_items)
            maxW = qMax(maxW, it->sizeHint().width());
        return QSize(maxW + contentsMargins().left() +
                         contentsMargins().right(),
                     doLayout(QRect(0, 0, 1000000, 0), false));
    }

    void setGeometry(const QRect &rect) override
    {
        QLayout::setGeometry(rect);
        doLayout(rect, true);
    }

private:
    int singleRowWidth() const
    {
        int w = 0;
        for (int i = 0; i < m_items.size(); ++i)
            w += m_items.at(i)->sizeHint().width() +
                 (i > 0 ? qMax(0, spacing()) : 0);
        return w + contentsMargins().left() + contentsMargins().right();
    }

    int doLayout(const QRect &rect, bool place) const
    {
        const QMargins m = contentsMargins();
        const int sp = qMax(0, spacing());
        const int avail = rect.width() - m.left() - m.right();

        struct Entry { QLayoutItem *item; int w; int h; };
        QVector<Entry> row;
        int rowW = 0;
        int rowH = 0;
        int y = rect.y() + m.top();

        auto flushRow = [&]() {
            if (row.isEmpty())
                return;
            const int startX =
                rect.x() + m.left() + qMax(0, (avail - rowW) / 2);
            if (place) {
                int cx = startX;
                for (const Entry &e : row) {
                    e.item->setGeometry(
                        QRect(cx, y + (rowH - e.h) / 2, e.w, e.h));
                    cx += e.w + sp;
                }
            }
            y += rowH;
            row.clear();
            rowW = 0;
            rowH = 0;
        };

        for (QLayoutItem *it : m_items) {
            const QSize sh = it->sizeHint();
            if (!row.isEmpty() && rowW + sp + sh.width() > avail)
                flushRow();
            const int gap = row.isEmpty() ? 0 : sp;
            row.append({it, sh.width(), sh.height()});
            rowW += gap + sh.width();
            rowH = qMax(rowH, sh.height());
        }
        flushRow();

        return y + m.bottom() - rect.y();
    }
    QList<QLayoutItem *> m_items;
};
}
