#pragma once
#include <QString>
#include <QMap>

// 与旧版（C#/Python）config.json 字段完全同名，保证旧配置可直接沿用；
// 新增 grid 字段（表格网格样式）为可选，缺失时使用默认值。
struct FilesCfg
{
    QString daily, roster, faction_xlsx, base_personal, base_faction;
};

struct MetaCfg
{
    QString date, time = QStringLiteral("20:00"), stage = QStringLiteral("常规赛"), round, group, setup1, setup2, setup3;
};

struct OptionsCfg
{
    bool draw_meta = true;
    bool make_faction = true;
};

struct OutputsCfg
{
    QString personal_dir, faction_dir;
};

struct LogoCfg
{
    double global = 1.0;
    QMap<QString, double> overrides;
};

struct StyleCfg
{
    QString font = QStringLiteral("Microsoft YaHei");
    QString font_file;
    double size = 21;
    bool bold = false, italic = false, underline = false;
    QString color = QStringLiteral("#000000");
    double stroke_width = 0;
    QString stroke_color = QStringLiteral("#000000");
};

struct RegionCfg
{
    double x = 0, y = 0, w = 0, h = 0;
    RegionCfg() = default;
    RegionCfg(double x_, double y_, double w_, double h_) : x(x_), y(y_), w(w_), h(h_) {}
};

struct ViewCfg
{
    double zoom = 0, panx = 0, pany = 0;
    int selected_tab = 0;
    QString selected_region = QStringLiteral("personal_table");
    bool auto_refresh = true;
    bool show_regions = true;
};

// 表格网格线样式（新增）
struct GridLineCfg
{
    QString color = QStringLiteral("#000000");
    double width = 1.0;                  // 基准宽度倍数：1 = 原版宽度
    QString style = QStringLiteral("solid"); // solid / dash / dot / dashdot
    bool bold = false;                   // 加粗：宽度再 ×2
};

struct GridCfg
{
    GridLineCfg inner;        // 单元格分隔线（内网格）
    GridLineCfg outer;        // 表格外框
    GridLineCfg extra;        // 附加分小行分隔线（个人积分）
    GridLineCfg header_sep;   // 个人表头内的浅色分隔线
    QString header_bg = QStringLiteral("#000000"); // 表头黑条底色
    bool show = true;         // 是否显示网格线
    GridCfg()
    {
        extra.color = QStringLiteral("#2D3434");
        header_sep.color = QStringLiteral("#F0F0F0");
    }
};

struct Config
{
    FilesCfg files;
    MetaCfg meta;
    OptionsCfg options;
    OutputsCfg outputs;
    LogoCfg logo;
    QMap<QString, StyleCfg> styles;
    QMap<QString, RegionCfg> regions;
    ViewCfg view;
    GridCfg grid;
};

namespace ConfigStore
{
    Config makeDefault(const QString& appDir);
    Config load(const QString& path, const QString& appDir);
    bool save(const Config& c, const QString& path);
}
