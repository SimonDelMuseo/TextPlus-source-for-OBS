#include "text-edit-dialog.hpp"

#include "edit-bar.hpp"
#include "menu-context.hpp"
#include "letter-spacing-sidecar.hpp"
#include "stroke-margin.hpp"

#include <obs-module.h>
#include <obs-frontend-api.h>

#include <QHash>
#include <QPointer>
#include <QShowEvent>
#include <QString>
#include <QTextDocument>
#include <QTextEdit>
#include <QTimer>
#include <QVBoxLayout>

namespace
{
QString T(const char *key)
{
    return QString::fromUtf8(obs_module_text(key));
}

void loadText(QTextEdit *ed, const QString &text)
{
    const QString t = text.trimmed();
    if (t.isEmpty()) {
        ed->clear();
    } else if (t.startsWith(QLatin1String("<!DOCTYPE")) ||
               t.startsWith(QLatin1String("<html")) ||
               t.contains(QLatin1String("<meta name=\"qrichtext\""))) {
        ed->setHtml(text);
    } else {
        ed->setPlainText(text);
    }
}

void source_removed_cb(void *data, calldata_t *)
{
    auto *dlg = static_cast<TextEditDialog *>(data);
    QMetaObject::invokeMethod(dlg, [dlg]() { dlg->close(); },
                              Qt::QueuedConnection);
}
}

TextEditDialog::TextEditDialog(obs_source_t *source, QWidget *parent)
    : QDialog(parent),
      m_source(source ? obs_source_get_ref(source) : nullptr)
{
    setWindowTitle(T("EditText"));
    setAttribute(Qt::WA_DeleteOnClose);
    connect(this, &QDialog::finished, this, [this]() { save(); });

    if (m_source) {
        signal_handler_connect(obs_source_get_signal_handler(m_source),
                               "remove", source_removed_cb, this);
    }

    m_editor = new QTextEdit(this);
    m_editor->setObjectName(QStringLiteral("textEditor"));
    m_editor->setAcceptRichText(true);
    m_editor->setPlaceholderText(T("TextPlaceholder"));
    m_editor->setLineWrapMode(QTextEdit::NoWrap);

    if (m_source) {
        obs_data_t *settings = obs_source_get_settings(m_source);
        if (settings) {
            loadText(m_editor,
                     QString::fromUtf8(obs_data_get_string(settings, "text")));
            apply_letter_spacing(
                m_editor->document(),
                obs_data_get_string(settings, "text_effects"));
            obs_data_release(settings);
        }
    }
    syncNaturalWidth();
    m_acts = new TextEditActions(m_editor, this);
    m_bar = new EditTextBar(m_acts, this);

    m_editor->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_editor, &QWidget::customContextMenuRequested, this,
            [this](const QPoint &pos) {
                MenuContext menu(m_acts, this);
                menu.exec(m_editor->mapToGlobal(pos));
            });

    m_liveTimer = new QTimer(this);
    m_liveTimer->setSingleShot(true);
    m_liveTimer->setInterval(250);
    connect(m_liveTimer, &QTimer::timeout, this, &TextEditDialog::save);
    connect(m_editor->document(), &QTextDocument::contentsChanged, this,
            [this]() {
                syncNaturalWidth();
                m_liveTimer->start();
            });

    auto *lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    lay->addWidget(m_bar);
    lay->addWidget(m_editor, 1);
    resize(760, 540);
}

void TextEditDialog::syncNaturalWidth()
{
    if (m_layoutSync || !m_editor)
        return;
    m_layoutSync = true;
    QTextDocument *doc = m_editor->document();
    update_stroke_margin(doc);
    doc->setTextWidth(-1);
    const int natW = qCeil(doc->size().width());
    doc->setTextWidth(natW > 0 ? natW : -1);
    m_layoutSync = false;
}

TextEditDialog::~TextEditDialog()
{
    if (m_source) {
        signal_handler_disconnect(obs_source_get_signal_handler(m_source),
                                  "remove", source_removed_cb, this);
    }

    save();
    if (m_source)
        obs_source_release(m_source);
}

void TextEditDialog::save()
{
    if (!m_source || !m_editor)
        return;
    if (m_liveTimer)
        m_liveTimer->stop();

    const QByteArray html = m_editor->toHtml().toUtf8();
    const QByteArray fx =
        letter_spacing_sidecar(m_editor->document()).toUtf8();
    obs_data_t *settings = obs_source_get_settings(m_source);
    if (!settings)
        return;

    const bool textChanged =
        qstrcmp(obs_data_get_string(settings, "text"), html.constData()) !=
        0;
    const bool fxChanged =
        qstrcmp(obs_data_get_string(settings, "text_effects"),
                fx.constData()) != 0;
    if (textChanged || fxChanged) {
        obs_data_set_string(settings, "text", html.constData());
        obs_data_set_string(settings, "text_effects", fx.constData());
        obs_source_update(m_source, settings);
    }
    obs_data_release(settings);
}

void TextEditDialog::adjustNavWidth(bool growOnly)
{
    if (!m_bar)
        return;

    const int navW = m_bar->sizeHint().width();
    if (navW <= 0)
        return;
    if (growOnly && width() >= navW)
        return;
    resize(navW, height());
}

void TextEditDialog::showEvent(QShowEvent *ev)
{
    QDialog::showEvent(ev);

    syncNaturalWidth();
    if (m_navSized)
        return;
    m_navSized = true;

    adjustNavWidth(false);
    QMetaObject::invokeMethod(this, [this]() { adjustNavWidth(true); },
                              Qt::QueuedConnection);
}

void text_show_editor(obs_source_t *source)
{
    if (!source)
        return;
    static QHash<obs_source_t *, QPointer<TextEditDialog>> open;

    for (auto it = open.begin(); it != open.end();) {
        if (it.value().isNull())
            it = open.erase(it);
        else
            ++it;
    }

    QPointer<TextEditDialog> &dlg = open[source];
    if (dlg) {
        if (dlg->isVisible()) {
            if (dlg->isMinimized())
                dlg->showNormal();
            dlg->raise();
            dlg->activateWindow();
            return;
        }
        delete dlg.data();
    }
    QWidget *parent =
        reinterpret_cast<QWidget *>(obs_frontend_get_main_window());

    dlg = new TextEditDialog(source, parent);
    dlg->show();
    dlg->raise();
    dlg->activateWindow();
}
