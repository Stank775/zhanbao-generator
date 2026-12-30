#pragma once
#include <QString>
#include <QStringList>
#include <QVector>
#include <QMap>
#include <QHash>
#include <QImage>
#include "config.h"
#include "reportdata.h"
#include "lineup.h"

struct KeyLabel
{
    QString key;
    QString label;
};

namespace Renderer
{
// 文字样式区域 key（与旧版 17 个区域保持一致）
inline const QString K_META1 = QStringLiteral("meta_line1");
inline const QString K_META2 = QStringLiteral("meta_line2");
inline const QString K_PHEADER = QStringLiteral("personal_header");
inline const QString K_RANK = QStringLiteral("rank");
inline const QString K_NAME = QStringLiteral("player_name");
inline const QString K_ROLE = QStringLiteral("round_role");
inline const QString K_SCORE = QStringLiteral("round_score");
inline const QString K_LABEL = QStringLiteral("extra_label");
inline const QString K_DETAIL = QStringLiteral("extra_detail");
inline const QString K_TOTAL = QStringLiteral("total");
inline const QString K_FMETA = QStringLiteral("faction_meta");
inline const QString K_FHEADER = QStringLiteral("faction_header");
inline const QString K_FGROUP = QStringLiteral("faction_group_title");
inline const QString K_FGROUPSUB = QStringLiteral("faction_group_sub");
inline const QString K_FRANK = QStringLiteral("faction_rank");
inline const QString K_FNAME = QStringLiteral("faction_name");
inline const QString K_FPOINTS = QStringLiteral("faction_points");
// 出战表文字样式区域
inline const QString K_LINEUP_META1 = QStringLiteral("lineup_meta1");
inline const QString K_LINEUP_META2 = QStringLiteral("lineup_meta2");
inline const QString K_LINEUP_NAME = QStringLiteral("lineup_name");

// 生成区域 key
inline const QString R_PTABLE = QStringLiteral("personal_table");
inline const QString R_PMETA1 = QStringLiteral("personal_meta1");
inline const QString R_PMETA2 = QStringLiteral("personal_meta2");
inline const QString R_FTABLE = QStringLiteral("faction_table");
inline const QString R_FMETA = QStringLiteral("faction_meta");

const QVector<KeyLabel>& regionList();
const QVector<KeyLabel>& styleRegionList();
RegionCfg defaultRegion(const QString& key);
RegionCfg regionOf(const QMap<QString, RegionCfg>& regions, const QString& key);
QMap<QString, RegionCfg> defaultRegions();
QString regionKeyByLabel(const QString& label);

QMap<QString, StyleCfg> defaultStyles();
QMap<QString, StyleCfg> mergeStyles(const QMap<QString, StyleCfg>& styles);
LogoCfg normalizeLogo(const LogoCfg& cfg);

QImage loadBitmap(const QString& path);

QImage renderPersonal(const QString& basePath, const QVector<Player>& players,
                      const QHash<QString, RosterEntry>& roster, const QHash<QString, QString>& logoIndex,
                      const QString& line1, const QString& line2, bool drawMeta,
                      const QMap<QString, StyleCfg>& styles, const LogoCfg& logoCfg,
                      const QMap<QString, RegionCfg>& regions, const GridCfg& grid);

QImage renderFaction(const QString& basePath, const QVector<FactionGroup>& groups, const QString& line1,
                     bool drawMeta, const QMap<QString, StyleCfg>& styles,
                     const QMap<QString, RegionCfg>& regions, const GridCfg& grid);

// 出战表：绘制顺序为 底图 → 照片（裁剪在各自槽位内）→ 两行文字 → 门派logo → 姓名，
// 与参考成品一致（木牌、logo、姓名位于照片上层）。
// includePhotos=false 用于预览背景；includeFront=false 时不含门派logo与姓名
// （预览用 renderLineupFront 取得透明前景层，按 照片 → logo/姓名 的顺序叠加，保证所见即所得）。
QImage renderLineup(const QString& basePath, const LineupRenderData& data, bool drawMeta,
                    const QMap<QString, StyleCfg>& styles, bool includePhotos, bool includeFront = true);
QImage renderLineupFront(const LineupRenderData& data, const QMap<QString, StyleCfg>& styles);
}
