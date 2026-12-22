#pragma once

#include <QFont>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <utility>

inline QString letter_spacing_sidecar(QTextDocument *doc)
{
    if (!doc)
        return QString();

    QJsonArray runs;
    auto append = [&runs](int s, int e, qreal px) {
        if (e <= s)
            return;
        QJsonObject o;
        o.insert(QStringLiteral("start"), s);
        o.insert(QStringLiteral("end"), e);
        o.insert(QStringLiteral("px"), px);
        runs.append(o);
    };

    for (QTextBlock blk = doc->begin(); blk.isValid(); blk = blk.next()) {
        const int bp = blk.position();
        const int blen = blk.length() - 1;
        int runStart = -1;
        qreal runPx = 0.0;
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat cf = frag.charFormat();
            qreal px = 0.0;
            if (cf.fontLetterSpacingType() == QFont::AbsoluteSpacing)
                px = cf.fontLetterSpacing();
            const int fs = frag.position();
            if (px != 0.0) {
                if (runStart >= 0 &&
                    qFuzzyCompare(px + 1.0, runPx + 1.0))
                    continue;
                if (runStart >= 0)
                    append(runStart, fs, runPx);
                runStart = fs;
                runPx = px;
            } else if (runStart >= 0) {
                append(runStart, fs, runPx);
                runStart = -1;
            }
        }
        if (runStart >= 0)
            append(runStart, bp + blen, runPx);
    }

    if (runs.isEmpty())
        return QString();
    QJsonObject root;
    root.insert(QStringLiteral("letterSpacing"), runs);
    return QString::fromUtf8(
        QJsonDocument(root).toJson(QJsonDocument::Compact));
}

inline void apply_letter_spacing(QTextDocument *doc, const char *json)
{
    if (!doc || !json || !*json)
        return;
    QJsonParseError err{};
    const QJsonDocument jd =
        QJsonDocument::fromJson(QByteArray(json), &err);
    if (err.error != QJsonParseError::NoError || !jd.isObject())
        return;
    const QJsonArray runs =
        jd.object().value(QStringLiteral("letterSpacing")).toArray();
    if (runs.isEmpty())
        return;

    const int maxPos = doc->characterCount() - 1;
    QTextCursor c(doc);
    c.beginEditBlock();
    for (const QJsonValue &v : std::as_const(runs)) {
        const QJsonObject o = v.toObject();
        int s = o.value(QStringLiteral("start")).toInt(-1);
        int e = o.value(QStringLiteral("end")).toInt(-1);
        const qreal px = o.value(QStringLiteral("px")).toDouble(0.0);
        if (s < 0 || e <= s || px == 0.0)
            continue;
        s = qMin(s, maxPos);
        e = qMin(e, maxPos);
        if (e <= s)
            continue;
        QTextCharFormat f;
        f.setFontLetterSpacingType(QFont::AbsoluteSpacing);
        f.setFontLetterSpacing(px);
        c.setPosition(s);
        c.setPosition(e, QTextCursor::KeepAnchor);
        c.mergeCharFormat(f);
    }
    c.endEditBlock();
}
