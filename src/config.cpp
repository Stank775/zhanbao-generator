#include "config.h"
#include "renderer.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QFile>
#include <QSaveFile>
#include <QDir>

namespace
{
QString jstr(const QJsonObject& o, const QString& key, const QString& def)
{
    QJsonValue v = o.value(key);
    return v.isString() ? v.toString() : def;
}

double jnum(const QJsonObject& o, const QString& key, double def)
{
    QJsonValue v = o.value(key);
    return v.isDouble() ? v.toDouble() : def;
}

bool jbool(const QJsonObject& o, const QString& key, bool def)
{
    QJsonValue v = o.value(key);
    return v.isBool() ? v.toBool() : def;
}

QJsonObject styleToJson(const StyleCfg& s)
{
    QJsonObject o;
    o.insert("font", s.font);
    o.insert("font_file", s.font_file);
    o.insert("size", s.size);
    o.insert("bold", s.bold);
    o.insert("italic", s.italic);
    o.insert("underline", s.underline);
    o.insert("color", s.color);
    o.insert("stroke_width", s.stroke_width);
    o.insert("stroke_color", s.stroke_color);
    return o;
}

StyleCfg styleFromJson(const QJsonObject& o, const StyleCfg& def)
{
    StyleCfg s = def;
    s.font = jstr(o, "font", def.font);
    if (s.font.trimmed().isEmpty()) s.font = def.font;
    s.font_file = jstr(o, "font_file", "");
    s.size = jnum(o, "size", def.size);
    if (s.size <= 0) s.size = def.size;
    s.bold = jbool(o, "bold", false);
    s.italic = jbool(o, "italic", false);
    s.underline = jbool(o, "underline", false);
    s.color = jstr(o, "color", def.color);
    if (s.color.trimmed().isEmpty()) s.color = def.color;
    s.stroke_width = jnum(o, "stroke_width", 0);
    s.stroke_color = jstr(o, "stroke_color", def.stroke_color);
    if (s.stroke_color.trimmed().isEmpty()) s.stroke_color = def.stroke_color;
    return s;
}

QJsonObject regionToJson(const RegionCfg& r)
{
    QJsonObject o;
    o.insert("x", r.x);
    o.insert("y", r.y);
    o.insert("w", r.w);
    o.insert("h", r.h);
    return o;
}

RegionCfg regionFromJson(const QJsonObject& o, const RegionCfg& def)
{
    RegionCfg r = def;
    r.x = jnum(o, "x", def.x);
    r.y = jnum(o, "y", def.y);
    r.w = jnum(o, "w", def.w);
    r.h = jnum(o, "h", def.h);
    return r;
}

QJsonObject gridLineToJson(const GridLineCfg& g)
{
    QJsonObject o;
    o.insert("color", g.color);
    o.insert("width", g.width);
    o.insert("style", g.style);
    o.insert("bold", g.bold);
    return o;
}

GridLineCfg gridLineFromJson(const QJsonObject& o, const GridLineCfg& def)
{
    GridLineCfg g = def;
    g.color = jstr(o, "color", def.color);
    if (g.color.trimmed().isEmpty()) g.color = def.color;
    g.width = jnum(o, "width", def.width);
    if (g.width <= 0) g.width = def.width;
    g.style = jstr(o, "style", def.style);
    if (g.style != "solid" && g.style != "dash" && g.style != "dot" && g.style != "dashdot")
        g.style = def.style;
    g.bold = jbool(o, "bold", def.bold);
    return g;
}

QJsonObject lineupPhotoToJson(const LineupPhotoCfg& p)
{
    QJsonObject o;
    o.insert("x", p.x);
    o.insert("y", p.y);
    o.insert("scale", p.scale);
    o.insert("crop_x", p.crop_x);
    o.insert("crop_y", p.crop_y);
    o.insert("crop_w", p.crop_w);
    o.insert("crop_h", p.crop_h);
    return o;
}

LineupPhotoCfg lineupPhotoFromJson(const QJsonObject& o)
{
    LineupPhotoCfg p;
    p.x = jnum(o, "x", 0);
    p.y = jnum(o, "y", 0);
    p.scale = jnum(o, "scale", 1.0);
    if (p.scale < 0.05) p.scale = 0.05;
    if (p.scale > 8.0) p.scale = 8.0;
    p.crop_x = qBound(0.0, jnum(o, "crop_x", 0.0), 1.0);
    p.crop_y = qBound(0.0, jnum(o, "crop_y", 0.0), 1.0);
    p.crop_w = qBound(0.01, jnum(o, "crop_w", 1.0), 1.0 - p.crop_x);
    p.crop_h = qBound(0.01, jnum(o, "crop_h", 1.0), 1.0 - p.crop_y);
    return p;
}

QJsonObject lineupLogoToJson(const LineupLogoCfg& p)
{
    QJsonObject o;
    o.insert("x", p.x);
    o.insert("y", p.y);
    o.insert("scale", p.scale);
    return o;
}

LineupLogoCfg lineupLogoFromJson(const QJsonObject& o)
{
    LineupLogoCfg p;
    p.x = jnum(o, "x", 0);
    p.y = jnum(o, "y", 0);
    p.scale = qBound(0.05, jnum(o, "scale", 1.0), 12.0);
    return p;
}
} // namespace

namespace ConfigStore
{
Config makeDefault(const QString& appDir)
{
    Config c;
    c.outputs.personal_dir = QDir(appDir).filePath(QStringLiteral("输出"));
    c.outputs.faction_dir = QDir(appDir).filePath(QStringLiteral("输出"));
    c.styles = Renderer::defaultStyles();
    c.regions = Renderer::defaultRegions();
    return c;
}

Config load(const QString& path, const QString& appDir)
{
    Config def = makeDefault(appDir);
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return def;
    QByteArray data = f.readAll();
    f.close();
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return def;
    QJsonObject o = doc.object();
    Config c = def;

    // files
    if (o.value("files").isObject())
    {
        QJsonObject fo = o.value("files").toObject();
        c.files.daily = jstr(fo, "daily", "");
        c.files.roster = jstr(fo, "roster", "");
        c.files.faction_xlsx = jstr(fo, "faction_xlsx", "");
        c.files.base_personal = jstr(fo, "base_personal", "");
        c.files.base_faction = jstr(fo, "base_faction", "");
        c.files.logo_dir = jstr(fo, "logo_dir", "");
    }
    // meta
    if (o.value("meta").isObject())
    {
        QJsonObject mo = o.value("meta").toObject();
        c.meta.date = jstr(mo, "date", "");
        c.meta.time = jstr(mo, "time", "20:00");
        if (c.meta.time.trimmed().isEmpty()) c.meta.time = "20:00";
        c.meta.stage = jstr(mo, "stage", "常规赛");
        if (c.meta.stage.trimmed().isEmpty()) c.meta.stage = "常规赛";
        c.meta.round = jstr(mo, "round", "");
        c.meta.group = jstr(mo, "group", "");
        c.meta.setup1 = jstr(mo, "setup1", "");
        c.meta.setup2 = jstr(mo, "setup2", "");
        c.meta.setup3 = jstr(mo, "setup3", "");
    }
    // options
    if (o.value("options").isObject())
    {
        QJsonObject oo = o.value("options").toObject();
        c.options.draw_meta = jbool(oo, "draw_meta", true);
        c.options.make_faction = jbool(oo, "make_faction", true);
    }
    // outputs
    if (o.value("outputs").isObject())
    {
        QJsonObject oo = o.value("outputs").toObject();
        c.outputs.personal_dir = jstr(oo, "personal_dir", "");
        c.outputs.faction_dir = jstr(oo, "faction_dir", "");
        if (c.outputs.personal_dir.trimmed().isEmpty()) c.outputs.personal_dir = def.outputs.personal_dir;
        if (c.outputs.faction_dir.trimmed().isEmpty()) c.outputs.faction_dir = def.outputs.faction_dir;
    }
    // logo
    if (o.value("logo").isObject())
    {
        QJsonObject lo = o.value("logo").toObject();
        double g = jnum(lo, "global", 1.0);
        if (g <= 0) g = 1.0;
        c.logo.global = g;
        c.logo.overrides.clear();
        if (lo.value("overrides").isObject())
        {
            QJsonObject ov = lo.value("overrides").toObject();
            for (auto it = ov.constBegin(); it != ov.constEnd(); ++it)
            {
                if (it.value().isDouble()) c.logo.overrides.insert(it.key(), it.value().toDouble());
            }
        }
    }
    // styles: 合并默认值，补齐缺失键
    c.styles = def.styles;
    if (o.value("styles").isObject())
    {
        QJsonObject so = o.value("styles").toObject();
        for (auto it = def.styles.constBegin(); it != def.styles.constEnd(); ++it)
        {
            if (so.value(it.key()).isObject())
                c.styles[it.key()] = styleFromJson(so.value(it.key()).toObject(), it.value());
        }
    }
    // regions
    c.regions = def.regions;
    if (o.value("regions").isObject())
    {
        QJsonObject ro = o.value("regions").toObject();
        for (auto it = def.regions.constBegin(); it != def.regions.constEnd(); ++it)
        {
            if (ro.value(it.key()).isObject())
                c.regions[it.key()] = regionFromJson(ro.value(it.key()).toObject(), it.value());
        }
    }
    // view
    if (o.value("view").isObject())
    {
        QJsonObject vo = o.value("view").toObject();
        c.view.zoom = jnum(vo, "zoom", 0);
        c.view.panx = jnum(vo, "panx", 0);
        c.view.pany = jnum(vo, "pany", 0);
        c.view.selected_tab = int(jnum(vo, "selected_tab", 0));
        c.view.workspace_mode = int(jnum(vo, "workspace_mode", -1));
        c.view.selected_region = jstr(vo, "selected_region", "personal_table");
        if (c.view.selected_region.isEmpty()) c.view.selected_region = "personal_table";
        c.view.auto_refresh = jbool(vo, "auto_refresh", true);
        c.view.show_regions = jbool(vo, "show_regions", true);
    }
    // grid（新增；缺失时保留默认）
    c.grid = GridCfg();
    if (o.value("grid").isObject())
    {
        QJsonObject go = o.value("grid").toObject();
        GridCfg gdef;
        if (go.value("inner").isObject()) c.grid.inner = gridLineFromJson(go.value("inner").toObject(), gdef.inner);
        if (go.value("outer").isObject()) c.grid.outer = gridLineFromJson(go.value("outer").toObject(), gdef.outer);
        if (go.value("extra").isObject()) c.grid.extra = gridLineFromJson(go.value("extra").toObject(), gdef.extra);
        if (go.value("header_sep").isObject()) c.grid.header_sep = gridLineFromJson(go.value("header_sep").toObject(), gdef.header_sep);
        c.grid.header_bg = jstr(go, "header_bg", gdef.header_bg);
        if (c.grid.header_bg.trimmed().isEmpty()) c.grid.header_bg = gdef.header_bg;
        c.grid.show = jbool(go, "show", true);
    }
    // lineup（出战表；旧配置缺失时使用默认）
    c.lineup = LineupCfg();
    if (o.value("lineup").isObject())
    {
        QJsonObject lo = o.value("lineup").toObject();
        c.lineup.base_plain = jstr(lo, "base_plain", "");
        c.lineup.base_feed = jstr(lo, "base_feed", "");
        c.lineup.photo_dir = jstr(lo, "photo_dir", "");
        c.lineup.photo_suffix = jstr(lo, "photo_suffix", "-彩");
        c.lineup.output_dir = jstr(lo, "output_dir", "");
        c.lineup.use_feed = jbool(lo, "use_feed", false);
        c.lineup.make_feed = jbool(lo, "make_feed", true);
        c.lineup.auto_face_size = jbool(lo, "auto_face_size", true);
        c.lineup.auto_face_height = jbool(lo, "auto_face_height", true);
        c.lineup.auto_center_person = jbool(lo, "auto_center_person", true);
        c.lineup.auto_logo_size = jbool(lo, "auto_logo_size", true);
        c.lineup.lineup_xlsx = jstr(lo, "lineup_xlsx", "");
        c.lineup.use_manual_ids = jbool(lo, "use_manual_ids", false);
        if (lo.value("manual_ids").isArray())
        {
            const QJsonArray arr = lo.value("manual_ids").toArray();
            for (const QJsonValue& v : arr)
            {
                if (v.isString()) c.lineup.manual_ids << v.toString();
                else if (v.isDouble()) c.lineup.manual_ids << QString::number(v.toDouble(), 'f', 0);
                else c.lineup.manual_ids << QString();
            }
            while (c.lineup.manual_ids.size() < 12) c.lineup.manual_ids << QString();
            if (c.lineup.manual_ids.size() > 12) c.lineup.manual_ids = c.lineup.manual_ids.mid(0, 12);
        }
        c.lineup.custom_meta = jbool(lo, "custom_meta", false);
        c.lineup.meta1 = jstr(lo, "meta1", "");
        c.lineup.meta2 = jstr(lo, "meta2", "");
        if (lo.value("photos").isObject())
        {
            QJsonObject po = lo.value("photos").toObject();
            for (auto it = po.constBegin(); it != po.constEnd(); ++it)
            {
                if (it.value().isObject())
                    c.lineup.photos.insert(it.key(), lineupPhotoFromJson(it.value().toObject()));
            }
        }
        if (lo.value("logos").isObject())
        {
            const QJsonObject lg = lo.value("logos").toObject();
            for (auto it = lg.constBegin(); it != lg.constEnd(); ++it)
            {
                if (it.value().isObject())
                    c.lineup.logos.insert(it.key(), lineupLogoFromJson(it.value().toObject()));
            }
        }
    }
    return c;
}

bool save(const Config& c, const QString& path)
{
    QJsonObject root;
    {
        QJsonObject o;
        o.insert("daily", c.files.daily);
        o.insert("roster", c.files.roster);
        o.insert("faction_xlsx", c.files.faction_xlsx);
        o.insert("base_personal", c.files.base_personal);
        o.insert("base_faction", c.files.base_faction);
        o.insert("logo_dir", c.files.logo_dir);
        root.insert("files", o);
    }
    {
        QJsonObject o;
        o.insert("date", c.meta.date);
        o.insert("time", c.meta.time);
        o.insert("stage", c.meta.stage);
        o.insert("round", c.meta.round);
        o.insert("group", c.meta.group);
        o.insert("setup1", c.meta.setup1);
        o.insert("setup2", c.meta.setup2);
        o.insert("setup3", c.meta.setup3);
        root.insert("meta", o);
    }
    {
        QJsonObject o;
        o.insert("draw_meta", c.options.draw_meta);
        o.insert("make_faction", c.options.make_faction);
        root.insert("options", o);
    }
    {
        QJsonObject o;
        o.insert("personal_dir", c.outputs.personal_dir);
        o.insert("faction_dir", c.outputs.faction_dir);
        root.insert("outputs", o);
    }
    {
        QJsonObject o;
        o.insert("global", c.logo.global);
        QJsonObject ov;
        for (auto it = c.logo.overrides.constBegin(); it != c.logo.overrides.constEnd(); ++it)
            ov.insert(it.key(), it.value());
        o.insert("overrides", ov);
        root.insert("logo", o);
    }
    {
        QJsonObject o;
        for (auto it = c.styles.constBegin(); it != c.styles.constEnd(); ++it)
            o.insert(it.key(), styleToJson(it.value()));
        root.insert("styles", o);
    }
    {
        QJsonObject o;
        for (auto it = c.regions.constBegin(); it != c.regions.constEnd(); ++it)
            o.insert(it.key(), regionToJson(it.value()));
        root.insert("regions", o);
    }
    {
        QJsonObject o;
        o.insert("zoom", c.view.zoom);
        o.insert("panx", c.view.panx);
        o.insert("pany", c.view.pany);
        o.insert("selected_tab", c.view.selected_tab);
        o.insert("workspace_mode", c.view.workspace_mode);
        o.insert("selected_region", c.view.selected_region);
        o.insert("auto_refresh", c.view.auto_refresh);
        o.insert("show_regions", c.view.show_regions);
        root.insert("view", o);
    }
    {
        QJsonObject o;
        o.insert("inner", gridLineToJson(c.grid.inner));
        o.insert("outer", gridLineToJson(c.grid.outer));
        o.insert("extra", gridLineToJson(c.grid.extra));
        o.insert("header_sep", gridLineToJson(c.grid.header_sep));
        o.insert("header_bg", c.grid.header_bg);
        o.insert("show", c.grid.show);
        root.insert("grid", o);
    }
    {
        QJsonObject o;
        o.insert("base_plain", c.lineup.base_plain);
        o.insert("base_feed", c.lineup.base_feed);
        o.insert("photo_dir", c.lineup.photo_dir);
        o.insert("photo_suffix", c.lineup.photo_suffix);
        o.insert("output_dir", c.lineup.output_dir);
        o.insert("use_feed", c.lineup.use_feed);
        o.insert("make_feed", c.lineup.make_feed);
        o.insert("auto_face_size", c.lineup.auto_face_size);
        o.insert("auto_face_height", c.lineup.auto_face_height);
        o.insert("auto_center_person", c.lineup.auto_center_person);
        o.insert("auto_logo_size", c.lineup.auto_logo_size);
        o.insert("lineup_xlsx", c.lineup.lineup_xlsx);
        o.insert("use_manual_ids", c.lineup.use_manual_ids);
        QJsonArray manualIds;
        for (int i = 0; i < 12; ++i) manualIds.append(c.lineup.manual_ids.value(i));
        o.insert("manual_ids", manualIds);
        o.insert("custom_meta", c.lineup.custom_meta);
        o.insert("meta1", c.lineup.meta1);
        o.insert("meta2", c.lineup.meta2);
        QJsonObject po;
        for (auto it = c.lineup.photos.constBegin(); it != c.lineup.photos.constEnd(); ++it)
            po.insert(it.key(), lineupPhotoToJson(it.value()));
        o.insert("photos", po);
        QJsonObject lg;
        for (auto it = c.lineup.logos.constBegin(); it != c.lineup.logos.constEnd(); ++it)
            lg.insert(it.key(), lineupLogoToJson(it.value()));
        o.insert("logos", lg);
        root.insert("lineup", o);
    }

    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (f.write(data) != data.size()) { f.cancelWriting(); return false; }
    return f.commit();
}
} // namespace ConfigStore
