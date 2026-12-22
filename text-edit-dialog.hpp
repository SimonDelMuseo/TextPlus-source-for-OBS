#pragma once

#include <obs.h>

#include <QDialog>

class QTextEdit;
class TextEditActions;
class EditTextBar;
class QShowEvent;
class QTimer;

class TextEditDialog : public QDialog
{
    Q_OBJECT
public:
    explicit TextEditDialog(obs_source_t *source, QWidget *parent = nullptr);
    ~TextEditDialog() override;

private:
    void save();
    void syncNaturalWidth();
    void adjustNavWidth(bool growOnly);
    void showEvent(QShowEvent *ev) override;

    obs_source_t *m_source = nullptr;
    QTextEdit *m_editor = nullptr;
    TextEditActions *m_acts = nullptr;
    EditTextBar *m_bar = nullptr;
    bool m_navSized = false;
    bool m_layoutSync = false;
    QTimer *m_liveTimer = nullptr;
};

void text_show_editor(obs_source_t *source);
