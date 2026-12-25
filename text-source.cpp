#include <obs-module.h>

#include <graphics/graphics.h>

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QScreen>
#include <QString>
#include <QTextDocument>
#include <QtMath>

#include "text-edit-dialog.hpp"
#include "text-source.hpp"
#include "vertical-align-recalc.hpp"
#include "letter-spacing-sidecar.hpp"
#include "stroke-margin.hpp"

#define TEXT_CX 320
#define TEXT_CY 180

#define TEXTPLUS_VERSION "1.0.0"

struct TextSource {
    obs_source_t *source = nullptr;
    gs_texture_t *tex = nullptr;
    uint32_t cx = TEXT_CX;
    uint32_t cy = TEXT_CY;
    explicit TextSource(obs_source_t *source_) : source(source_) {}

    ~TextSource()
    {
        if (!tex)
            return;
        obs_enter_graphics();
        gs_texture_destroy(tex);
        tex = nullptr;
        obs_leave_graphics();
    }
};

static const char *text_get_name(void *)
{
    return obs_module_text("TextSource");
}

static double text_raster_scale(void)
{
    double scale = 2.0;
    const auto screens = QGuiApplication::screens();
    for (const QScreen *scr : screens) {
        if (scr)
            scale = qMax(scale, (double)scr->devicePixelRatio());
    }
    return scale;
}

static void text_render_html(TextSource *s, const char *html,
                                 const char *effects)
{
    QImage img;
    uint32_t lw = TEXT_CX;
    uint32_t lh = TEXT_CY;
    const QString src = QString::fromUtf8(html ? html : "");

    if (!src.trimmed().isEmpty()) {
        QTextDocument doc;
        doc.setDocumentMargin(4.0);
        doc.setHtml(src);
        apply_letter_spacing(&doc, effects);
        recalc_vertical_align(&doc);
        update_stroke_margin(&doc);

        const int natW = qCeil(doc.size().width());
        if (natW > 0)
            doc.setTextWidth(natW);
        const QSize sz(qMax(1, qCeil(doc.size().width())),
                       qMax(1, qCeil(doc.size().height())));
        lw = (uint32_t)sz.width();
        lh = (uint32_t)sz.height();

        const double scale = text_raster_scale();
        const QSize texSz(qMax(1, qCeil((double)sz.width() * scale)),
                          qMax(1, qCeil((double)sz.height() * scale)));
        img = QImage(texSz, QImage::Format_ARGB32_Premultiplied);
        img.fill(Qt::transparent);

        QPainter p(&img);
        p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing |
                         QPainter::SmoothPixmapTransform);
        p.scale(scale, scale);
        doc.drawContents(&p);
        p.end();
        img = img.convertToFormat(QImage::Format_ARGB32);
    }
    obs_enter_graphics();

    if (s->tex) {
        gs_texture_destroy(s->tex);
        s->tex = nullptr;
    }

    if (!img.isNull()) {
        const uint8_t *data = img.bits();
        s->tex = gs_texture_create((uint32_t)img.width(),
                                   (uint32_t)img.height(), GS_BGRA, 1, &data,
                                   GS_DYNAMIC);
        s->cx = lw;
        s->cy = lh;
    } else {
        s->cx = TEXT_CX;
        s->cy = TEXT_CY;
    }
    obs_leave_graphics();
}

static void text_update(void *data, obs_data_t *settings)
{
    TextSource *s = static_cast<TextSource *>(data);
    text_render_html(s, obs_data_get_string(settings, "text"),
                         obs_data_get_string(settings, "text_effects"));
}

static void *text_create(obs_data_t *settings, obs_source_t *source)
{
    TextSource *s = new TextSource(source);
    text_update(s, settings);
    return s;
}

static void text_destroy(void *data)
{
    delete static_cast<TextSource *>(data);
}

static uint32_t text_get_width(void *data)
{
    return static_cast<TextSource *>(data)->cx;
}

static uint32_t text_get_height(void *data)
{
    return static_cast<TextSource *>(data)->cy;
}

static void text_render(void *data, gs_effect_t *effect)
{
    UNUSED_PARAMETER(effect);
    TextSource *s = static_cast<TextSource *>(data);
    if (!s->tex)
        return;

    gs_effect_t *def = obs_get_base_effect(OBS_EFFECT_DEFAULT);
    gs_technique_t *tech = gs_effect_get_technique(def, "Draw");
    const bool previous = gs_framebuffer_srgb_enabled();
    gs_enable_framebuffer_srgb(true);

    gs_technique_begin(tech);
    gs_technique_begin_pass(tech, 0);
    gs_effect_set_texture_srgb(gs_effect_get_param_by_name(def, "image"),
                               s->tex);
    gs_draw_sprite(s->tex, 0, s->cx, s->cy);

    gs_technique_end_pass(tech);
    gs_technique_end(tech);
    gs_enable_framebuffer_srgb(previous);
}

static bool text_edit_clicked(obs_properties_t *props,
                                  obs_property_t *property, void *data)
{
    UNUSED_PARAMETER(props);
    UNUSED_PARAMETER(property);

    auto *s = static_cast<TextSource *>(data);
    if (s)
        text_show_editor(s->source);
    return false;
}

static obs_properties_t *text_get_properties(void *data)
{
    UNUSED_PARAMETER(data);
    obs_properties_t *props = obs_properties_create();
    obs_properties_add_button(props, "edit_text", obs_module_text("EditText"),
                               text_edit_clicked);

    obs_properties_add_text(
        props, "signature",
        "<a href=\"https://github.com/SimonDelMuseo/TextPlus-source-for-OBS/\""
        "releases\">Text+</a> (" TEXTPLUS_VERSION ") by "
        "<a href=\"https://simondelmuseo.github.io/estudio33/\">"
        "SimónDelMuseo</a>",
        OBS_TEXT_INFO);
    return props;
}

void text_source_register(void)
{
    obs_source_info info = {};
    info.id = "text_source";
    info.type = OBS_SOURCE_TYPE_INPUT;
    info.output_flags = OBS_SOURCE_VIDEO | OBS_SOURCE_CUSTOM_DRAW;
    info.get_name = text_get_name;
    info.create = text_create;
    info.destroy = text_destroy;
    info.update = text_update;
    info.get_width = text_get_width;
    info.get_height = text_get_height;
    info.video_render = text_render;
    info.get_properties = text_get_properties;
    info.icon_type = OBS_ICON_TYPE_TEXT;
    obs_register_source(&info);
}
