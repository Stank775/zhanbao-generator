#pragma once
#include <QString>
#include <QStringList>
#include <QMap>

// 与旧版（C#/Python）config.json 字段完全同名，保证旧配置可直接沿用；
// 新增 grid 字段（表格网格样式）为可选，缺失时使用默认值。
struct FilesCfg
{
    QString daily, roster, faction_xlsx, base_personal, base_faction;
    QString logo_dir;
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
    int workspace_mode = -1; // 新版三大工作区：0 个人积分 / 1 门派积分 / 2 出战表；-1 表示从旧配置迁移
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

// 出战表：单个选手照片的位置 / 缩放 / 裁切（坐标为 1080×2191 底图像素；裁切为源图归一化比例 0..1）
struct LineupPhotoCfg
{
    double x = 0, y = 0;
    double scale = 1.0;
    double crop_x = 0, crop_y = 0, crop_w = 1.0, crop_h = 1.0;
};

// 出战表：单个门派 Logo 的手动位置 / 缩放（画布坐标；scale 为 Logo 像素到画布像素的倍数）
struct LineupLogoCfg
{
    double x = 0, y = 0;
    double scale = 1.0;
};

struct LineupCfg
{
    QString base_plain;                      // 底图：无投食二维码
    QString base_feed;                       // 底图：底部带投食二维码
    QString photo_dir;                       // 选手照片索引目录
    QString photo_suffix = QStringLiteral("-彩"); // 只索引文件名以此后缀结尾的照片
    QString output_dir;                      // 出战表输出目录
    bool use_feed = false;                   // 预览/主输出使用“带投食二维码”底图
    bool make_feed = true;                   // 生成时同时输出带投食二维码版本
    bool auto_face_size = true;              // 未手动调整的照片按人脸宽度自动统一缩放
    bool auto_face_height = true;            // 人像脸部中心统一到木牌上方固定高度
    bool auto_center_person = true;          // 人物可见内容水平居中到 ID 名条
    bool auto_logo_size = true;              // 门派 logo 自动统一可见面积并避让人脸
    QString lineup_xlsx;                     // 出战名单表（出战表.xlsx），按出战日期读取选手
    bool use_manual_ids = false;             // true=使用手动输入的12个选手ID；false=读取上表
    QStringList manual_ids;                  // 12个槽位的手动选手ID（空字符串表示空位），与表格名单分别保存
    bool custom_meta = false;                // 出战表木牌内容独立于「内容」页
    QString meta1, meta2;                    // 独立的出战表木牌两行文字
    QMap<QString, LineupPhotoCfg> photos;    // key = 归一化选手名
    QMap<QString, LineupLogoCfg> logos;      // key = 归一化选手名；仅保存手动调整过的门派 Logo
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
    LineupCfg lineup;
};

namespace ConfigStore
{
    Config makeDefault(const QString& appDir);
    Config load(const QString& path, const QString& appDir);
    bool save(const Config& c, const QString& path);
}
