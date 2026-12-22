#include "special-chars-dialog.hpp"

#include <obs-module.h>

#include <QButtonGroup>
#include <QCloseEvent>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QListWidget>
#include <QListView>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>

namespace
{
QString T(const char *key)
{
    return QString::fromUtf8(obs_module_text(key));
}
constexpr int kGridPx = 40;
constexpr int kGridRows = 5;

struct TabIcon {
    const char *glyph;
    int pixelSize;
};
const TabIcon kTabIcons[7] = {
    {"😃", 19},
    {"Ω", 17},
    {"±", 17},
    {"$", 17},
    {"#", 17},
    {"↓", 17},
    {"♫", 17},
};

QIcon glyphIcon(const QString &ch, const QString &family,
                int pixelSize, const QColor &color)
{
    const int cell = 30, dpr = 2;
    QPixmap pm(cell * dpr, cell * dpr);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    QFont f;
    if (!family.isEmpty())
        f.setFamily(family);
    f.setPixelSize(pixelSize * dpr);
    p.setFont(f);
    p.setPen(color);
    p.drawText(pm.rect(), Qt::AlignCenter, ch);
    p.end();
    pm.setDevicePixelRatio(dpr);
    return QIcon(pm);
}

const char *const kEmojis[] = {
    "😃","😁","😂","🤣","😄","😅","😆","😉","😊","😋","😎","😍",
    "😘","🥰","😚","🤩","🤔","😑","😶","😏","😣","😫","😴","😌",
    "😛","😜","😝","😒","😓","😔","😕","😖","😞","😤","😢","😭",
    "😩","😬","😰","😱","😳","😠","😡","👿","😷","👍","👎","👌",
    "✌️","💪","👏","👋","🤚","👐","🙌","👊","🙏","❤️","💛","💚",
    "💙","💔","💕","💞","💓","💖","💘","💀","💩","😻","😺","🐈",
    "🐕","🙈","🙉","🙊","👀","💃","👯","🚶","🙅","🙆","🛒","🎁",
    "💍","🎒","🏫","🏢","🚕","🍼","🌡","💊","💉","✈️","🚄","🚢",
    "⛷️","🏦","🏧","💻","🖨","💿","💾","☀️","☁️","🌥","🌦","🌩",
    "⛈️","🌨","❄️","☃️","🎉","🔮","💋","🌹","🌸","🌚","🎵","🎶",
    "👑","🔥","🎧","💯","🕰","✔️","💡","✉️","💼","📅","📌","ℹ️",
    "📞","📷","🔔","🎫","📒","📃","🔍","📈","💲","✏️","🔑","📎",
};

const char *const kVarious[] = {
    "©","®","™","№","Ω","µ","†","‡","¦","‰","℅","ℓ","‼","ª",
    "^","~","–","—","‗","˝","˜","„","▪","▫","◊","●","◦",
};

const char *const kMath[] = {
    "+","-","×","÷","<",">","=","≠","≈","≤","≥","~",
    "∑","∏","∫","√","∂","∆","∞","℮","½","¼","⅛","⅜",
    "⅝","⅞","¾","¹","²","³","ⁿ","±","¬","′","″","°",
};

const char *const kCurrency[] = {
    "$","¢","€","£","¥","¤","₤","₣","₧","₪","฿","₺",
    "￦","￠","₢","₡","₠","₾","₽","₼","₻","₹","₸","₷",
    "₴","₳","₲","₱","₰","₯","₮","₭","₫","₩","₨","₦",
    "₥","៛","௹","৳","؋","֏",
};

const char *const kPunct[] = {
    "!","“","”","#","%","&","‘","’","*",",",".","/",":",";","?","@",
    "\\","¡","§","¶","·","¿","…","(",")","[","]","{","}","«","»",
};

const char *const kArrows[] = {
    "↙","↘","↗","↖","↕","↔","↓","→","↑","←",
};
const char *const kMusic[] = {
    "♯","♮","♭","♬","♫","♪","♩",
};

class CharDelegate : public QStyledItemDelegate
{
public:
    explicit CharDelegate(const QFont &font, QObject *parent)
        : QStyledItemDelegate(parent)
        , m_font(font)
    {
    }

    void paint(QPainter *painter, const QStyleOptionViewItem &option,
               const QModelIndex &index) const override
    {
        const bool sel = option.state & QStyle::State_Selected;
        if (sel)
            painter->fillRect(
                option.rect,
                option.palette.color(QPalette::Highlight));
        painter->save();
        painter->setFont(m_font);
        painter->setPen(sel ? option.palette.color(QPalette::HighlightedText)
                            : option.palette.color(QPalette::Text));
        painter->drawText(option.rect, Qt::AlignCenter,
                          index.data(Qt::DisplayRole).toString());
        painter->restore();
    }

private:
    QFont m_font;
};
}

SpecialCharsDialog::SpecialCharsDialog(QTextEdit *editor, QWidget *parent)
    : QDialog(parent)
    , m_editor(editor)
{
    setWindowTitle(T("TextSpecialChars"));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    setWindowFlag(Qt::WindowMaximizeButtonHint, false);
    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(6);

    m_row = new QHBoxLayout;
    m_row->setContentsMargins(0, 0, 0, 0);
    m_row->setSpacing(0);
    lay->addLayout(m_row);
    m_group = new QButtonGroup(this);
    m_group->setExclusive(true);
    m_stack = new QStackedWidget(this);
    lay->addWidget(m_stack);

    addPage(T("TextSpecialTabEmojis"), kEmojis,
            int(sizeof(kEmojis) / sizeof(*kEmojis)),
            QStringLiteral("Segoe UI Emoji"), 20);
    addPage(T("TextSpecialTabVarious"), kVarious,
            int(sizeof(kVarious) / sizeof(*kVarious)), QString(), 18);
    addPage(T("TextSpecialTabMath"), kMath,
            int(sizeof(kMath) / sizeof(*kMath)), QString(), 18);
    addPage(T("TextSpecialTabCurrency"), kCurrency,
            int(sizeof(kCurrency) / sizeof(*kCurrency)), QString(), 18);
    addPage(T("TextSpecialTabPunctuation"), kPunct,
            int(sizeof(kPunct) / sizeof(*kPunct)), QString(), 18);
    addPage(T("TextSpecialTabArrows"), kArrows,
            int(sizeof(kArrows) / sizeof(*kArrows)), QString(), 18);
    addPage(T("TextSpecialTabMusic"), kMusic,
            int(sizeof(kMusic) / sizeof(*kMusic)), QString(), 18);

    const int h = lay->contentsMargins().top() +
                  lay->contentsMargins().bottom() + 41 +
                  lay->spacing() + kGridPx * kGridRows;
    setFixedSize(287, h);
}

void SpecialCharsDialog::addPage(const QString &label,
                                 const char *const *chars, int count,
                                 const QString &fontFamily, int pixelSize)
{
    auto *lv = new QListWidget;
    lv->setViewMode(QListView::IconMode);
    lv->setMovement(QListView::Static);
    lv->setResizeMode(QListView::Adjust);
    lv->setUniformItemSizes(true);
    lv->setGridSize(QSize(kGridPx, kGridPx));
    lv->setWrapping(true);
    lv->setFlow(QListView::LeftToRight);
    lv->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    lv->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    lv->setFrameShape(QFrame::NoFrame);
    lv->setFixedHeight(kGridPx * kGridRows);

    QFont f;
    if (!fontFamily.isEmpty())
        f.setFamily(fontFamily);
    f.setPixelSize(pixelSize);
    lv->setItemDelegate(new CharDelegate(f, lv));
    for (int i = 0; i < count; ++i)
        new QListWidgetItem(QString::fromUtf8(chars[i]), lv);

    connect(lv, &QListWidget::itemClicked, this,
            [this](QListWidgetItem *item) {
                if (m_editor && item)
                    m_editor->textCursor().insertText(item->text());
            });
    lv->installEventFilter(this);
    const int idx = m_stack->count();
    m_stack->addWidget(lv);

    const TabIcon &ti = kTabIcons[idx];
    auto *btn = new QToolButton;
    btn->setObjectName(QStringLiteral("textCharsTab"));
    btn->setFixedSize(41, 41);
    btn->setIconSize(QSize(30, 30));
    btn->setCheckable(true);
    btn->setAutoRaise(true);
    btn->setToolTip(label);
    btn->setAccessibleName(label);
    btn->setStyleSheet(QStringLiteral(
        "#textCharsTab { width: 41px; min-width: 41px; max-width: 41px;"
        " height: 41px; min-height: 41px; max-height: 41px;"
        " margin: 0; padding: 0; border: none; }"
        "#textCharsTab:checked { background-color: rgba(120,120,120,70);"
        " border: 1px solid rgba(120,120,120,150); }"));
    btn->setProperty("glyph", QString::fromUtf8(ti.glyph));
    btn->setProperty("glyphFamily", fontFamily);
    btn->setProperty("glyphSize", ti.pixelSize);
    connect(btn, &QToolButton::clicked, this, [this, idx]() {
        m_stack->setCurrentIndex(idx);
    });
    m_group->addButton(btn, idx);
    m_row->addWidget(btn);
    if (idx == 0)
        btn->setChecked(true);
    btn->setIcon(glyphIcon(QString::fromUtf8(ti.glyph), fontFamily,
                           ti.pixelSize,
                           palette().color(QPalette::ButtonText)));
}

void SpecialCharsDialog::closeEvent(QCloseEvent *event)
{
    event->ignore();
    hide();
}

void SpecialCharsDialog::changeEvent(QEvent *event)
{
    QDialog::changeEvent(event);
    switch (event->type()) {
    case QEvent::StyleChange:
    case QEvent::PaletteChange:
    case QEvent::ThemeChange:
        updateTabIcons();
        break;
    default:
        break;
    }
}

void SpecialCharsDialog::updateTabIcons()
{
    const auto btns = findChildren<QToolButton *>();
    for (QToolButton *b : btns) {
        if (!b->property("glyph").isValid())
            continue;
        b->setIcon(glyphIcon(
            b->property("glyph").toString(),
            b->property("glyphFamily").toString(),
            b->property("glyphSize").toInt(),
            palette().color(QPalette::ButtonText)));
    }
}

bool SpecialCharsDialog::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::KeyPress && m_editor) {
        auto *ke = static_cast<QKeyEvent *>(event);
        if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
            auto *lv = qobject_cast<QListWidget *>(watched);
            if (lv && lv->currentItem()) {
                m_editor->textCursor().insertText(lv->currentItem()->text());
                return true;
            }
        }
    }
    return QDialog::eventFilter(watched, event);
}
