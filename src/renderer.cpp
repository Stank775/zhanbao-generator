#include "renderer.h"
#include "textdraw.h"
#include "zberror.h"
#include <QPainter>
#include <QPainterPath>
#include <QtMath>
#include <cmath>
#include <algorithm>

namespace
{
const RegionCfg DEF_PTABLE(91, 695, 894, 1413);
const RegionCfg DEF_PMETA1(114, 572, 860, 50);
const RegionCfg DEF_PMETA2(106, 624, 860, 50);
const RegionCfg DEF_FTABLE(90, 664, 898, 1317);
const RegionCfg DEF_FMETA(114, 580, 860, 60);

struct TableMap
{
    double sx0 = 1, sy0 = 1, S = 1;
    double fx = 1, fy = 1;
    double rxRef = 0, ryRef = 0;
    double defX = 0, defY = 0;
    double LS() const { return S * qMin(fx, fy); }
    double X(double px) const { return (rxRef + (px - defX) * fx) * sx0; }
    double Y(double py) const { return (ryRef + (py - defY) * fy) * sy0; }
    double XL(double len) const { return len * fx * sx0; }
    double YL(double len) const { return len * fy * sy0; }
};

TableMap makeTableMap(double imgW, double imgH, double refW, double refH,
                      const RegionCfg& def, const RegionCfg& cfg)
{
    TableMap m;
    m.sx0 = imgW / refW;
    m.sy0 = imgH / refH;
    m.S = qMin(m.sx0, m.sy0);
    m.defX = def.x;
    m.defY = def.y;
    if (cfg.w <= 1 || cfg.h <= 1)
    {
        m.rxRef = def.x; m.ryRef = def.y;
        m.fx = 1; m.fy = 1;
    }
    else
    {
        double rx = cfg.x / m.sx0, ry = cfg.y / m.sy0;
        double rw = cfg.w / m.sx0, rh = cfg.h / m.sy0;
        m.rxRef = rx; m.ryRef = ry;
        m.fx = qMax(0.05, rw / def.w);
        m.fy = qMax(0.05, rh / def.h);
    }
    return m;
}

void fillRect(QPainter& p, double x, double y, double w, double h, const QColor& c)
{
    if (w <= 0 || h <= 0) return;
    p.fillRect(QRectF(x, y, w, h), c);
}

QColor styleColor(const QString& hex, const QColor& def = QColor(Qt::black))
{
    return TextDraw::parseColor(hex, def);
}

Qt::PenStyle penStyle(const QString& s)
{
    if (s == QLatin1String("dash")) return Qt::DashLine;
    if (s == QLatin1String("dot")) return Qt::DotLine;
    if (s == QLatin1String("dashdot")) return Qt::DashDotLine;
    return Qt::SolidLine;
}

// 按网格样式配置画一条线。base = 该线在默认样式下的像素宽度。
void drawGridLine(QPainter& p, double x1, double y1, double x2, double y2,
                  const GridLineCfg& g, double base, const GridCfg& grid)
{
    if (!grid.show) return;
    QColor c = styleColor(g.color);
    double w = base * g.width * (g.bold ? 2.0 : 1.0);
    if (w < 0.5) w = 0.5;
    QPen pen(c, w, penStyle(g.style), Qt::FlatCap, Qt::MiterJoin);
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(x1, y1), QPointF(x2, y2));
    p.restore();
}

void drawMetaLine(QPainter& p, const QString& text, const StyleCfg& style, double imgW, double imgH,
                  double refW, double refH, const RegionCfg& def, const RegionCfg& cfg, double S)
{
    if (text.trimmed().isEmpty()) return;
    double sx0 = imgW / refW, sy0 = imgH / refH;
    double rx, ry, rw, rh;
    if (cfg.w <= 1 || cfg.h <= 1)
    {
        rx = def.x; ry = def.y; rw = def.w; rh = def.h;
    }
    else
    {
        rx = cfg.x / sx0; ry = cfg.y / sy0;
        rw = cfg.w / sx0; rh = cfg.h / sy0;
    }
    double fx = rw / def.w, fy = rh / def.h;
    double cx = (rx + rw / 2.0) * sx0, cy = (ry + rh / 2.0) * sy0;
    double scale = S * qMin(fx, fy);
    TextDraw::draw(p, text, style, cx, cy, QStringLiteral("mm"), rw * sx0, scale);
}

QRect alphaBounds(const QImage& bmp)
{
    int minX = bmp.width(), minY = bmp.height(), maxX = -1, maxY = -1;
    for (int y = 0; y < bmp.height(); ++y)
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(bmp.constScanLine(y));
        for (int x = 0; x < bmp.width(); ++x)
        {
            if (qAlpha(line[x]) > 8)
            {
                if (x < minX) minX = x;
                if (y < minY) minY = y;
                if (x > maxX) maxX = x;
                if (y > maxY) maxY = y;
            }
        }
    }
    if (maxX < minX) return QRect();
    return QRect(minX, minY, maxX - minX + 1, maxY - minY + 1);
}

// ===================================================== 个人积分
void drawPersonalTable(QPainter& p, double W, double H, const TableMap& m,
                       const QVector<Player>& players, const QHash<QString, RosterEntry>& roster,
                       const QHash<QString, QString>& logoIndex,
                       const QMap<QString, StyleCfg>& styles, const LogoCfg& logoCfg, const GridCfg& grid)
{
    const double xb[9] = {91, 119, 290, 371, 448, 530, 588, 923, 985};
    const double ybDef[13] = {778, 901, 1011, 1120, 1228, 1332, 1440, 1553, 1666, 1777, 1888, 1998, 2108};
    const double yTop = 778, yBot = 2108;
    const int N = players.size();
    QVector<double> yb;
    if (N == 12)
    {
        for (double v : ybDef) yb.append(v);
    }
    else
    {
        yb.resize(N + 1);
        for (int i = 0; i <= N; ++i)
            yb[i] = double(qRound(yTop + (yBot - yTop) * i / double(qMax(1, N))));
    }

    const QColor cRank(217, 217, 217);
    const QColor cPlayer(210, 244, 242);
    const QColor cRound(140, 215, 208);
    const QColor cLabel(217, 217, 217);
    const QColor cDetail(210, 244, 242);
    const QColor cTotal(140, 215, 208);
    const double LS = m.LS();
    const double baseLw = qMax(1.0, std::round(LS));

    // 表头
    const double HY0 = 695, HY1 = 778;
    fillRect(p, m.X(90), m.Y(692), m.XL(897), qMax(1.0, m.Y(694) - m.Y(692)), QColor(246, 244, 243));
    fillRect(p, m.X(xb[0]), m.Y(HY0), m.XL(xb[8] - xb[0]), m.Y(HY1) - m.Y(HY0), styleColor(grid.header_bg));
    fillRect(p, m.X(xb[0]), m.Y(HY0), qMax(1.0, m.XL(1)), m.Y(HY1) - m.Y(HY0), QColor(Qt::white));
    fillRect(p, m.X(xb[8]), m.Y(HY0), qMax(1.0, m.XL(2)), m.Y(HY1) - m.Y(HY0), QColor(Qt::white));
    const double seps[4] = {119, 290, 530, 923};
    for (double sx : seps)
        drawGridLine(p, m.X(sx), m.Y(HY0), m.X(sx), m.Y(HY1), grid.header_sep, baseLw, grid);
    const double headerCy = m.Y((HY0 + HY1) / 2.0);
    const StyleCfg& stHdr = styles[Renderer::K_PHEADER];
    const double hdrOff = qMax(16.0 * LS, stHdr.size * LS * 0.94);
    TextDraw::draw(p, QStringLiteral("排"), stHdr, m.X((91 + 119) / 2.0), headerCy - hdrOff, QStringLiteral("mm"), m.XL(119 - 91 - 2), LS);
    TextDraw::draw(p, QStringLiteral("名"), stHdr, m.X((91 + 119) / 2.0), headerCy + hdrOff, QStringLiteral("mm"), m.XL(119 - 91 - 2), LS);
    const QString hdrTexts[6] = {QStringLiteral("选手"), QStringLiteral("第一局"), QStringLiteral("第二局"),
                                 QStringLiteral("第三局"), QStringLiteral("附加分"), QStringLiteral("总分")};
    const double hdrCx[6] = {(119 + 290) / 2.0, (290 + 371) / 2.0, (371 + 448) / 2.0,
                             (448 + 530) / 2.0, (530 + 923) / 2.0, (923 + 985) / 2.0};
    const double hdrW[6] = {290 - 119, 371 - 290, 448 - 371, 530 - 448, 923 - 530, 985 - 923};
    for (int i = 0; i < 6; ++i)
        TextDraw::draw(p, hdrTexts[i], stHdr, m.X(hdrCx[i]), headerCy, QStringLiteral("mm"), m.XL(hdrW[i] - 6), LS);

    // 单元格底色
    for (int i = 0; i < N; ++i)
    {
        double y0 = m.Y(yb[i]), y1 = m.Y(yb[i + 1]);
        fillRect(p, m.X(xb[0]), y0, m.X(xb[1]) - m.X(xb[0]), y1 - y0, cRank);
        fillRect(p, m.X(xb[1]), y0, m.X(xb[2]) - m.X(xb[1]), y1 - y0, cPlayer);
        for (int k = 0; k < 3; ++k)
            fillRect(p, m.X(xb[2 + k]), y0, m.X(xb[3 + k]) - m.X(xb[2 + k]), y1 - y0, cRound);
        fillRect(p, m.X(xb[5]), y0, m.X(xb[6]) - m.X(xb[5]), y1 - y0, cLabel);
        fillRect(p, m.X(xb[6]), y0, m.X(xb[7]) - m.X(xb[6]), y1 - y0, cDetail);
        fillRect(p, m.X(xb[7]), y0, m.X(xb[8]) - m.X(xb[7]), y1 - y0, cTotal);
    }

    // 表格线：外框
    drawGridLine(p, m.X(xb[0]), m.Y(yTop), m.X(xb[0]), m.Y(yBot), grid.outer, baseLw, grid);
    drawGridLine(p, m.X(xb[8]), m.Y(yTop), m.X(xb[8]), m.Y(yBot), grid.outer, baseLw, grid);
    for (int i : {0, N})
        drawGridLine(p, m.X(xb[0]), m.Y(yb[i]), m.X(xb[8]), m.Y(yb[i]), grid.outer, baseLw, grid);
    // 内部竖线
    for (int i = 1; i <= 7; ++i)
        drawGridLine(p, m.X(xb[i]), m.Y(yTop), m.X(xb[i]), m.Y(yBot), grid.inner, baseLw, grid);
    // 内部横线
    for (int i = 1; i < N; ++i)
        drawGridLine(p, m.X(xb[0]), m.Y(yb[i]), m.X(xb[8]), m.Y(yb[i]), grid.inner, baseLw, grid);
    // 附加分小行分隔线
    const double extraLw = qMax(1.0, std::round(LS * 0.8));
    for (int i = 0; i < N; ++i)
    {
        double y0r = yb[i], y1r = yb[i + 1];
        for (int k = 1; k <= 2; ++k)
        {
            double yy = y0r + (y1r - y0r) * k / 3.0;
            drawGridLine(p, m.X(xb[5]), m.Y(yy), m.X(xb[7]), m.Y(yy), grid.extra, extraLw, grid);
        }
    }

    // 文字 + logo
    QHash<QString, QImage> logoCache;
    for (int i = 0; i < N; ++i)
    {
        const Player& pl = players[i];
        double y0r = yb[i], y1r = yb[i + 1];
        double cy = m.Y((y0r + y1r) / 2.0);
        double bh = y1r - y0r;

        TextDraw::draw(p, QString::number(pl.rank), styles[Renderer::K_RANK], m.X((xb[0] + xb[1]) / 2.0), cy,
                       QStringLiteral("mm"), m.XL(xb[1] - xb[0] - 4), LS);

        QString faction, logoPath;
        auto rit = roster.constFind(ReportData::norm(pl.name));
        if (rit != roster.constEnd()) faction = rit.value().faction;
        if (!faction.isEmpty()) logoPath = logoIndex.value(ReportData::norm(faction));
        double nameX = 125.0;
        if (!logoPath.isEmpty())
        {
            try
            {
                bool failed = false;
                if (!logoCache.contains(logoPath))
                {
                    QImage logo0 = Renderer::loadBitmap(logoPath);
                    QRect ab = alphaBounds(logo0);
                    QImage logo = logo0;
                    if (ab.width() > 0 && ab.height() > 0) logo = logo0.copy(ab);
                    logoCache.insert(logoPath, logo);
                }
                QImage logo = logoCache.value(logoPath);
                if (!logo.isNull())
                {
                    double w0 = logo.width(), h0 = logo.height();
                    double fs = LS;
                    double k = std::sqrt(7000.0 * fs * fs / (w0 * h0));
                    k = qMin(k, 92.0 * m.fx * m.sx0 / w0);
                    k = qMin(k, 92.0 * m.fy * m.sy0 / h0);
                    double maxH = qMax(8.0, (y1r - y0r - 12) * m.fy * m.sy0);
                    if (h0 * k > maxH) k = maxH / h0;
                    double zoom = logoCfg.global;
                    QString nf = ReportData::norm(faction);
                    if (logoCfg.overrides.contains(nf)) zoom = logoCfg.overrides.value(nf);
                    k *= zoom;
                    double maxW = 116.0 * m.fx * m.sx0;
                    if (w0 * k > maxW) k = maxW / w0;
                    double maxH2 = qMax(8.0, (y1r - y0r - 8) * m.fy * m.sy0);
                    if (h0 * k > maxH2) k = maxH2 / h0;
                    int tw = qMax(1, int(std::lround(w0 * k)));
                    int th = qMax(1, int(std::lround(h0 * k)));
                    double wRef = double(tw) / (m.fx * m.sx0);
                    double lx;
                    if (wRef <= 96.0)
                    {
                        lx = m.X(169.0) - tw / 2.0;
                        nameX = 221.0;
                    }
                    else
                    {
                        lx = m.X(121.0);
                        nameX = 121.0 + wRef + 5.0;
                    }
                    double ly = cy - th / 2.0;
                    p.save();
                    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
                    p.drawImage(QRectF(lx, ly, tw, th), logo);
                    p.restore();
                }
                if (failed) nameX = 125.0;
            }
            catch (...)
            {
                nameX = 125.0;
            }
        }

        TextDraw::draw(p, pl.name, styles[Renderer::K_NAME], m.X(nameX), cy, QStringLiteral("lm"),
                       qMax(10.0, m.XL(288 - nameX)), LS);

        // 三局
        const StyleCfg& stRole = styles[Renderer::K_ROLE];
        const StyleCfg& stScore = styles[Renderer::K_SCORE];
        for (int k2 = 0; k2 < 3 && k2 < pl.rounds.size(); ++k2)
        {
            double cx = m.X((xb[2 + k2] + xb[3 + k2]) / 2.0);
            double cellW = m.XL(xb[3 + k2] - xb[2 + k2] - 8);
            double offR = stRole.size * LS * 0.76;
            double offS = stScore.size * LS * 0.76;
            if (bh < 110.0) { offR *= bh / 110.0; offS *= bh / 110.0; }
            if (!pl.rounds[k2].role.isEmpty())
                TextDraw::draw(p, pl.rounds[k2].role, stRole, cx, cy - offR, QStringLiteral("mm"), cellW, LS);
            if (!pl.rounds[k2].score.isEmpty())
                TextDraw::draw(p, pl.rounds[k2].score, stScore, cx, cy + offS, QStringLiteral("mm"), cellW, LS);
        }

        // 附加分
        for (int k3 = 0; k3 < 3 && k3 < pl.extras.size(); ++k3)
        {
            const QString lab = pl.extras[k3].value(0);
            const QString det = pl.extras[k3].value(1);
            double subCy = m.Y(y0r + bh * (k3 + 0.5) / 3.0);
            TextDraw::draw(p, lab, styles[Renderer::K_LABEL], m.X((xb[5] + xb[6]) / 2.0), subCy,
                           QStringLiteral("mm"), m.XL(xb[6] - xb[5] - 6), LS);
            if (!det.isEmpty())
                TextDraw::draw(p, det, styles[Renderer::K_DETAIL], m.X((xb[6] + xb[7]) / 2.0), subCy,
                               QStringLiteral("mm"), m.XL(xb[7] - xb[6] - 14), LS);
        }

        TextDraw::draw(p, ReportData::fmtNum(pl.total), styles[Renderer::K_TOTAL], m.X((xb[7] + xb[8]) / 2.0), cy,
                       QStringLiteral("mm"), m.XL(xb[8] - xb[7] - 6), LS);
    }
}

// ===================================================== 门派积分
void drawFactionTable(QPainter& p, const TableMap& m, const QVector<FactionGroup>& groups,
                      const QMap<QString, StyleCfg>& styles, const GridCfg& grid)
{
    const double xb[8] = {90, 254, 323, 472, 621, 690, 841, 988};
    const double ybDef[13] = {765, 867, 968, 1069, 1170, 1272, 1373, 1474, 1576, 1677, 1778, 1879, 1981};
    const double yTop = 765, yBot = 1981;
    int rowsTotal = 0;
    for (const FactionGroup& g : groups) rowsTotal += g.rows.size();
    QVector<double> yb;
    if (rowsTotal == 12)
    {
        for (double v : ybDef) yb.append(v);
    }
    else
    {
        yb.resize(rowsTotal + 1);
        for (int i = 0; i <= rowsTotal; ++i)
            yb[i] = double(qRound(yTop + (yBot - yTop) * i / double(qMax(1, rowsTotal))));
    }
    const double LS = m.LS();
    const double baseLw = qMax(1.0, std::round(LS));

    const QColor cGroup(210, 244, 242);
    const QColor black(Qt::black);

    // 表头
    const double HY0 = 664, HY1 = 765;
    fillRect(p, m.X(xb[0]), m.Y(HY0), m.X(xb[7]) - m.X(xb[0]), m.Y(HY1) - m.Y(HY0), styleColor(grid.header_bg));
    const QString hdr[7] = {QStringLiteral("组别"), QStringLiteral("名次"), QStringLiteral("门派"),
                            QStringLiteral("积分"), QStringLiteral("名次"), QStringLiteral("门派"), QStringLiteral("积分")};
    const double headerCy = m.Y((HY0 + HY1) / 2.0);
    for (int i = 0; i < 7; ++i)
    {
        double cx = m.X((xb[i] + xb[i + 1]) / 2.0);
        TextDraw::draw(p, hdr[i], styles[Renderer::K_FHEADER], cx, headerCy, QStringLiteral("mm"),
                       m.XL(xb[i + 1] - xb[i] - 6), LS);
    }

    // 组结构
    struct Span { int r0, r1, gi; };
    QVector<Span> spans;
    int idx = 0;
    for (int gi = 0; gi < groups.size(); ++gi)
    {
        int n = groups[gi].rows.size();
        spans.append(Span{idx, idx + n, gi});
        idx += n;
    }

    // 底色
    for (const Span& s : spans)
    {
        bool cyan = (s.gi % 2 == 0);
        QColor cRank = cyan ? QColor(124, 222, 215) : QColor(217, 217, 217);
        QColor cFac = cyan ? QColor(210, 244, 242) : QColor(255, 255, 255);
        fillRect(p, m.X(xb[0]), m.Y(yb[s.r0]), m.X(xb[1]) - m.X(xb[0]), m.Y(yb[s.r1]) - m.Y(yb[s.r0]), cGroup);
        for (int r = s.r0; r < s.r1; ++r)
        {
            double y0 = m.Y(yb[r]), y1 = m.Y(yb[r + 1]);
            fillRect(p, m.X(xb[1]), y0, m.X(xb[2]) - m.X(xb[1]), y1 - y0, cRank);
            fillRect(p, m.X(xb[2]), y0, m.X(xb[3]) - m.X(xb[2]), y1 - y0, cFac);
            fillRect(p, m.X(xb[3]), y0, m.X(xb[4]) - m.X(xb[3]), y1 - y0, cFac);
            fillRect(p, m.X(xb[4]), y0, m.X(xb[5]) - m.X(xb[4]), y1 - y0, cRank);
            fillRect(p, m.X(xb[5]), y0, m.X(xb[6]) - m.X(xb[5]), y1 - y0, cFac);
            fillRect(p, m.X(xb[6]), y0, m.X(xb[7]) - m.X(xb[6]), y1 - y0, cFac);
        }
    }

    // 表格线
    // 外框
    drawGridLine(p, m.X(xb[0]), m.Y(yTop), m.X(xb[0]), m.Y(yBot), grid.outer, baseLw, grid);
    drawGridLine(p, m.X(xb[7]), m.Y(yTop), m.X(xb[7]), m.Y(yBot), grid.outer, baseLw, grid);
    drawGridLine(p, m.X(xb[0]), m.Y(yb[0]), m.X(xb[7]), m.Y(yb[0]), grid.outer, baseLw, grid);
    drawGridLine(p, m.X(xb[0]), m.Y(yb[yb.size() - 1]), m.X(xb[7]), m.Y(yb[yb.size() - 1]), grid.outer, baseLw, grid);
    // 内竖线
    for (int i = 1; i <= 6; ++i)
        drawGridLine(p, m.X(xb[i]), m.Y(yTop), m.X(xb[i]), m.Y(yBot), grid.inner, baseLw, grid);
    // 组分隔线（全宽）与组内小行线
    for (int si = 0; si < spans.size(); ++si)
    {
        const Span& s = spans[si];
        if (si > 0)
            drawGridLine(p, m.X(xb[0]), m.Y(yb[s.r0]), m.X(xb[7]), m.Y(yb[s.r0]), grid.inner, baseLw, grid);
        for (int r = s.r0 + 1; r < s.r1; ++r)
            drawGridLine(p, m.X(xb[1]), m.Y(yb[r]), m.X(xb[7]), m.Y(yb[r]), grid.inner, baseLw, grid);
    }

    // 文字
    for (const Span& s : spans)
    {
        const FactionGroup& grp = groups[s.gi];
        double cy = (m.Y(yb[s.r0]) + m.Y(yb[s.r1])) / 2.0;
        QString lbl = grp.label;
        lbl.remove('\r');
        QStringList lines = lbl.split('\n', Qt::SkipEmptyParts);
        for (QString& l : lines) l = l.trimmed();
        lines.removeAll(QString());
        if (lines.size() >= 2)
        {
            const StyleCfg& stT = styles[Renderer::K_FGROUP];
            const StyleCfg& stS = styles[Renderer::K_FGROUPSUB];
            double offT = qMax(16.0 * LS, stT.size * LS * 0.55);
            double offS = qMax(16.0 * LS, stS.size * LS * 0.55);
            TextDraw::draw(p, lines[0], stT, m.X((xb[0] + xb[1]) / 2.0), cy - offT, QStringLiteral("mm"),
                           m.XL(xb[1] - xb[0] - 12), LS);
            TextDraw::draw(p, lines[1], stS, m.X((xb[0] + xb[1]) / 2.0), cy + offS, QStringLiteral("mm"),
                           m.XL(xb[1] - xb[0] - 12), LS);
        }
        else if (lines.size() == 1)
        {
            TextDraw::draw(p, lines[0], styles[Renderer::K_FGROUP], m.X((xb[0] + xb[1]) / 2.0), cy,
                           QStringLiteral("mm"), m.XL(xb[1] - xb[0] - 12), LS);
        }

        for (int ri = 0; ri < grp.rows.size(); ++ri)
        {
            int r = s.r0 + ri;
            double rowCy = (m.Y(yb[r]) + m.Y(yb[r + 1])) / 2.0;
            const QVector<FactionSide>& sides = grp.rows[ri];
            for (int si = 0; si < sides.size(); ++si)
            {
                const FactionSide& side = sides[si];
                if (side.faction.isEmpty()) continue;
                int c0 = 1 + si * 3;
                if (c0 + 3 >= 8) continue;
                TextDraw::draw(p, side.rank, styles[Renderer::K_FRANK], m.X((xb[c0] + xb[c0 + 1]) / 2.0), rowCy,
                               QStringLiteral("mm"), m.XL(xb[c0 + 1] - xb[c0] - 6), LS);
                TextDraw::draw(p, side.faction, styles[Renderer::K_FNAME], m.X((xb[c0 + 1] + xb[c0 + 2]) / 2.0), rowCy,
                               QStringLiteral("mm"), m.XL(xb[c0 + 2] - xb[c0 + 1] - 14), LS);
                if (side.hasPoints)
                    TextDraw::draw(p, ReportData::fmtNum(side.points), styles[Renderer::K_FPOINTS],
                                   m.X((xb[c0 + 2] + xb[c0 + 3]) / 2.0), rowCy, QStringLiteral("mm"),
                                   m.XL(xb[c0 + 3] - xb[c0 + 2] - 6), LS);
            }
        }
    }
    Q_UNUSED(black);
}
} // namespace

namespace Renderer
{
const QVector<KeyLabel>& regionList()
{
    static const QVector<KeyLabel> list = {
        {R_PTABLE, QStringLiteral("个人积分 · 表格区域（含表头）")},
        {R_PMETA1, QStringLiteral("个人积分 · 木牌第一行")},
        {R_PMETA2, QStringLiteral("个人积分 · 木牌第二行（三局版型）")},
        {R_FTABLE, QStringLiteral("门派积分 · 表格区域（含表头）")},
        {R_FMETA, QStringLiteral("门派积分 · 木牌行")},
    };
    return list;
}

const QVector<KeyLabel>& styleRegionList()
{
    static const QVector<KeyLabel> list = {
        {K_META1, QStringLiteral("个人积分 · 木牌第一行（日期/轮次/组别）")},
        {K_META2, QStringLiteral("个人积分 · 木牌第二行（三局版型）")},
        {K_PHEADER, QStringLiteral("个人积分 · 表头文字")},
        {K_RANK, QStringLiteral("个人积分 · 排名")},
        {K_NAME, QStringLiteral("个人积分 · 选手ID/名字")},
        {K_ROLE, QStringLiteral("个人积分 · 每局身份")},
        {K_SCORE, QStringLiteral("个人积分 · 每局分数")},
        {K_LABEL, QStringLiteral("个人积分 · 附加分标签（第一局…）")},
        {K_DETAIL, QStringLiteral("个人积分 · 附加分明细")},
        {K_TOTAL, QStringLiteral("个人积分 · 总分")},
        {K_FMETA, QStringLiteral("门派积分 · 木牌第一行")},
        {K_FHEADER, QStringLiteral("门派积分 · 表头文字")},
        {K_FGROUP, QStringLiteral("门派积分 · 组别（A组）")},
        {K_FGROUPSUB, QStringLiteral("门派积分 · 组别副标题（第X天）")},
        {K_FRANK, QStringLiteral("门派积分 · 名次（一~六）")},
        {K_FNAME, QStringLiteral("门派积分 · 门派名")},
        {K_FPOINTS, QStringLiteral("门派积分 · 积分")},
        {K_LINEUP_META1, QStringLiteral("出战表 · 木牌第一行（日期/时间/阶段/轮次/组别）")},
        {K_LINEUP_META2, QStringLiteral("出战表 · 木牌第二行（三局版型）")},
        {K_LINEUP_NAME, QStringLiteral("出战表 · 选手姓名")},
    };
    return list;
}

RegionCfg defaultRegion(const QString& key)
{
    if (key == R_PTABLE) return DEF_PTABLE;
    if (key == R_PMETA1) return DEF_PMETA1;
    if (key == R_PMETA2) return DEF_PMETA2;
    if (key == R_FTABLE) return DEF_FTABLE;
    return DEF_FMETA;
}

RegionCfg regionOf(const QMap<QString, RegionCfg>& regions, const QString& key)
{
    auto it = regions.constFind(key);
    if (it != regions.constEnd()) return it.value();
    return defaultRegion(key);
}

QMap<QString, RegionCfg> defaultRegions()
{
    QMap<QString, RegionCfg> d;
    for (const KeyLabel& kl : regionList())
        d.insert(kl.key, defaultRegion(kl.key));
    return d;
}

QString regionKeyByLabel(const QString& label)
{
    for (const KeyLabel& kl : regionList())
        if (kl.label == label) return kl.key;
    return R_PTABLE;
}

QMap<QString, StyleCfg> defaultStyles()
{
    QMap<QString, StyleCfg> d;
    auto S = [&d](const QString& key, double size, bool bold, const QString& color, double sw, const QString& sc) {
        StyleCfg s = StyleCfg();
        s.size = size; s.bold = bold; s.color = color; s.stroke_width = sw; s.stroke_color = sc;
        d.insert(key, s);
    };
    S(K_META1, 36, true, QStringLiteral("#FFE5B7"), 2, QStringLiteral("#401E10"));
    S(K_META2, 30, true, QStringLiteral("#FFE5B7"), 2, QStringLiteral("#401E10"));
    S(K_PHEADER, 17, false, QStringLiteral("#FFFFFF"), 0, QStringLiteral("#000000"));
    S(K_RANK, 21, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_NAME, 16, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_ROLE, 21, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_SCORE, 21, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_LABEL, 18, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_DETAIL, 19, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_TOTAL, 21, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_FMETA, 52, true, QStringLiteral("#FFE5B7"), 2, QStringLiteral("#401E10"));
    S(K_FHEADER, 25, false, QStringLiteral("#FFFFFF"), 0, QStringLiteral("#000000"));
    S(K_FGROUP, 21, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_FGROUPSUB, 17, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_FRANK, 22, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_FNAME, 21, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_FPOINTS, 21, false, QStringLiteral("#000000"), 0, QStringLiteral("#000000"));
    S(K_LINEUP_META1, 36, true, QStringLiteral("#FFE5B7"), 3, QStringLiteral("#4B2213"));
    S(K_LINEUP_META2, 30, true, QStringLiteral("#FFE5B7"), 3, QStringLiteral("#4B2213"));
    S(K_LINEUP_NAME, 43, true, QStringLiteral("#FDF5E5"), 0, QStringLiteral("#4B2213"));
    return d;
}

QMap<QString, StyleCfg> mergeStyles(const QMap<QString, StyleCfg>& styles)
{
    QMap<QString, StyleCfg> d = defaultStyles();
    for (auto it = styles.constBegin(); it != styles.constEnd(); ++it)
    {
        if (!d.contains(it.key())) continue;
        StyleCfg s = it.value();
        const StyleCfg& def = d[it.key()];
        if (s.font.trimmed().isEmpty()) s.font = def.font;
        if (s.color.trimmed().isEmpty()) s.color = def.color;
        if (s.stroke_color.trimmed().isEmpty()) s.stroke_color = def.stroke_color;
        if (s.size <= 0) s.size = def.size;
        d[it.key()] = s;
    }
    return d;
}

LogoCfg normalizeLogo(const LogoCfg& cfg)
{
    LogoCfg r;
    r.global = 1.0;
    double g = cfg.global;
    if (g <= 0) g = 1.0;
    r.global = qMax(0.2, qMin(2.0, g));
    for (auto it = cfg.overrides.constBegin(); it != cfg.overrides.constEnd(); ++it)
        r.overrides.insert(ReportData::norm(it.key()), qMax(0.2, qMin(2.0, it.value())));
    return r;
}

QImage loadBitmap(const QString& path)
{
    QImage img(path);
    if (img.isNull()) throw ZbError(QStringLiteral("无法加载图片：") + path);
    return img.convertToFormat(QImage::Format_ARGB32);
}

QImage renderPersonal(const QString& basePath, const QVector<Player>& players,
                      const QHash<QString, RosterEntry>& roster, const QHash<QString, QString>& logoIndex,
                      const QString& line1, const QString& line2, bool drawMeta,
                      const QMap<QString, StyleCfg>& stylesIn, const LogoCfg& logoCfgIn,
                      const QMap<QString, RegionCfg>& regions, const GridCfg& grid)
{
    const QMap<QString, StyleCfg> styles = mergeStyles(stylesIn);
    const LogoCfg logoCfg = normalizeLogo(logoCfgIn);
    const QImage src = loadBitmap(basePath);
    const int W = src.width(), H = src.height();
    QImage bmp(W, H, QImage::Format_ARGB32_Premultiplied);
    bmp.fill(Qt::transparent);
    QPainter p(&bmp);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.drawImage(0, 0, src);
    TableMap m = makeTableMap(W, H, 1080.0, 2320.0, DEF_PTABLE, regionOf(regions, R_PTABLE));
    drawPersonalTable(p, W, H, m, players, roster, logoIndex, styles, logoCfg, grid);
    if (drawMeta)
    {
        drawMetaLine(p, line1, styles[K_META1], W, H, 1080.0, 2320.0, DEF_PMETA1, regionOf(regions, R_PMETA1), m.S);
        drawMetaLine(p, line2, styles[K_META2], W, H, 1080.0, 2320.0, DEF_PMETA2, regionOf(regions, R_PMETA2), m.S);
    }
    p.end();
    return bmp;
}

QImage renderFaction(const QString& basePath, const QVector<FactionGroup>& groups, const QString& line1,
                     bool drawMeta, const QMap<QString, StyleCfg>& stylesIn,
                     const QMap<QString, RegionCfg>& regions, const GridCfg& grid)
{
    const QMap<QString, StyleCfg> styles = mergeStyles(stylesIn);
    const QImage src = loadBitmap(basePath);
    const int W = src.width(), H = src.height();
    QImage bmp(W, H, QImage::Format_ARGB32_Premultiplied);
    bmp.fill(Qt::transparent);
    QPainter p(&bmp);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.drawImage(0, 0, src);
    TableMap m = makeTableMap(W, H, 1080.0, 2199.0, DEF_FTABLE, regionOf(regions, R_FTABLE));
    drawFactionTable(p, m, groups, styles, grid);
    if (drawMeta)
        drawMetaLine(p, line1, styles[K_FMETA], W, H, 1080.0, 2199.0, DEF_FMETA, regionOf(regions, R_FMETA), m.S);
    p.end();
    return bmp;
}

namespace
{
void drawLineupFront(QPainter& p, const LineupRenderData& data, const QMap<QString, StyleCfg>& styles)
{
    const int n = qMin(data.photos.size(), Lineup::kSlots);
    for (int i = 0; i < n; ++i)
    {
        const LineupPhoto& ph = data.photos[i];
        const QImage& logo = data.logos.value(i);
        if (!logo.isNull())
        {
            QPointF tl = Lineup::logoTopLeft(i);
            QSizeF sz = Lineup::logoSize(logo.size());
            p.save();
            p.setRenderHint(QPainter::SmoothPixmapTransform, true);
            p.drawImage(QRectF(tl, sz), logo);
            p.restore();
        }
        QPointF c = Lineup::labelCenter(i);
        TextDraw::draw(p, ph.name, styles[K_LINEUP_NAME], c.x(), c.y(), QStringLiteral("mm"), 210.0, 1.0);
    }
}
} // namespace

QImage renderLineupFront(const LineupRenderData& data, const QMap<QString, StyleCfg>& stylesIn)
{
    const QMap<QString, StyleCfg> styles = mergeStyles(stylesIn);
    QImage bmp(1080, 2191, QImage::Format_ARGB32_Premultiplied);
    bmp.fill(Qt::transparent);
    QPainter p(&bmp);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    drawLineupFront(p, data, styles);
    p.end();
    return bmp;
}

QImage renderLineup(const QString& basePath, const LineupRenderData& data, bool drawMeta,
                    const QMap<QString, StyleCfg>& stylesIn, bool includePhotos, bool includeFront)
{
    const QMap<QString, StyleCfg> styles = mergeStyles(stylesIn);
    const QImage src = loadBitmap(basePath);
    if (src.width() != 1080 || src.height() != 2191)
        throw ZbError(QStringLiteral("出战表底图尺寸应为 1080×2191（当前 %1×%2）").arg(src.width()).arg(src.height()));
    QImage bmp(src.size(), QImage::Format_ARGB32_Premultiplied);
    bmp.fill(Qt::transparent);
    QPainter p(&bmp);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    p.drawImage(0, 0, src);
    // 照片先画（各自裁剪在槽位内），标题木牌、姓名木牌、logo 与姓名都在照片上层
    if (includePhotos)
    {
        const int n = qMin(data.photos.size(), Lineup::kSlots);
        for (int i = 0; i < n; ++i) Lineup::drawPhoto(p, data.photos[i]);
    }
    if (drawMeta)
    {
        QPointF c1 = Lineup::metaCenter(1), c2 = Lineup::metaCenter(2);
        TextDraw::draw(p, data.line1, styles[K_LINEUP_META1], c1.x(), c1.y(), QStringLiteral("mm"), 800.0, 1.0);
        TextDraw::draw(p, data.line2, styles[K_LINEUP_META2], c2.x(), c2.y(), QStringLiteral("mm"), 820.0, 1.0);
    }
    if (includeFront) drawLineupFront(p, data, styles);
    p.end();
    return bmp;
}
} // namespace Renderer
