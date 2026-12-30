#include "lineup.h"
#include "reportdata.h"
#include <QPainter>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtMath>
#include <cmath>

namespace
{
// 参考「出战表12.31」量得的版式（1080×2191 底图）
// 各行的姓名木牌中心 X（列 0/1/2）
const double kLabelCx[4][3] = {
    {240, 540, 841},
    {240, 540, 841},
    {243, 542, 843},
    {243, 543, 846}};
const double kLabelCy[4] = {958, 1275, 1586, 1903};
const double kLogoX[3] = {300, 600, 889};
const double kLogoY[4] = {658, 988, 1318, 1628};
// 姓名木牌（暗色条）上/下边缘 y（底图量取）
const double kBarTop[4] = {925, 1241, 1555, 1869};
const double kBarBottom[4] = {991, 1307, 1623, 1935};
// 每个槽位可用区域的上边界：第 1 行标题木牌底边（约 668），其余行为上一行木牌下边缘
const double kCellTop[4] = {670, 991, 1307, 1623};
const double kCellLeft[3] = {0, 390, 690};
const double kCellRight[3] = {390, 690, 1080};
} // namespace

namespace Lineup
{
QPointF labelCenter(int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    int row = slot / 3, col = slot % 3;
    return QPointF(kLabelCx[row][col], kLabelCy[row]);
}

double labelBarTop(int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    return kBarTop[slot / 3];
}

double cellTop(int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    return kCellTop[slot / 3];
}

QRectF clipRect(int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    int row = slot / 3, col = slot % 3;
    return QRectF(kCellLeft[col], kCellTop[row], kCellRight[col] - kCellLeft[col], kBarTop[row] - kCellTop[row]);
}

QRectF defaultPhotoRect(int slot, const QSize& src, double scale, int opaqueTop, int opaqueBottom)
{
    slot = qBound(0, slot, kSlots - 1);
    if (!(scale > 0.0)) scale = 1.0;
    double w = src.isValid() && src.width() > 0 ? src.width() : 240.0;
    double h = src.isValid() && src.height() > 0 ? src.height() : 261.0;
    double cx = labelCenter(slot).x();
    double bt = labelBarTop(slot);
    // 源图不透明内容的首/末行（缺省按整张图处理）
    int top = opaqueTop >= 0 ? opaqueTop : 0;
    int bottom = (opaqueBottom >= 0 && opaqueBottom < h) ? opaqueBottom : int(h) - 1;
    if (bottom < top) { top = 0; bottom = int(h) - 1; }
    // 默认：内容底边贴住姓名木牌上边缘（左右以槽位中心居中）；
    // 如果按此缩放内容高于可用区域，则改为内容顶边贴住可用区域上边界，
    // 照片底部多出的部分由槽位裁剪隐藏（木牌在照片前方），不会遮住木牌/标题牌。
    double yBottom = bt - (bottom + 1) * scale;
    double yTop = cellTop(slot) - top * scale;
    double y = qMax(yBottom, yTop);
    return QRectF(cx - w * scale / 2.0, y, w * scale, h * scale);
}

QSize sourceSize(const LineupPhoto& p)
{
    if (!p.image.isNull()) return p.image.size();
    return QSize(240, 261);
}

void opaqueBounds(const QImage& img, int& top, int& bottom)
{
    top = -1;
    bottom = -1;
    if (img.isNull() || img.width() <= 0 || img.height() <= 0) return;
    const QImage im = img.format() == QImage::Format_ARGB32 ? img : img.convertToFormat(QImage::Format_ARGB32);
    for (int y = 0; y < im.height(); ++y)
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(im.constScanLine(y));
        bool any = false;
        for (int x = 0; x < im.width(); ++x)
        {
            if (qAlpha(line[x]) > 16) { any = true; break; }
        }
        if (any)
        {
            if (top < 0) top = y;
            bottom = y;
        }
    }
}

double contentBottomY(const LineupPhoto& p)
{
    if (p.image.isNull()) return photoRect(p).bottom();
    const QImage& im = p.image;
    const int w = im.width(), h = im.height();
    const double sx0 = p.cropX * w, sy0 = p.cropY * h;
    const double sx1 = (p.cropX + p.cropW) * w, sy1 = (p.cropY + p.cropH) * h;
    int x0 = qBound(0, int(std::floor(sx0)), w - 1);
    int x1 = qBound(1, int(std::ceil(sx1)), w);
    int y0 = qBound(0, int(std::floor(sy0)), h - 1);
    int y1 = qBound(1, int(std::ceil(sy1)), h);
    for (int y = y1 - 1; y >= y0; --y)
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(im.constScanLine(y));
        bool any = false;
        for (int x = x0; x < x1; ++x)
        {
            if (qAlpha(line[x]) > 16) { any = true; break; }
        }
        if (any)
        {
            // 内容底边（不含该行以下的透明留白）
            return p.y + (y + 1 - sy0) * p.scale;
        }
    }
    return photoRect(p).bottom();
}

double faceAutoScale(double faceW)
{
    if (!(faceW > 0.0)) return 1.0;
    return qBound(kFaceMinScale, kFaceTargetWidth / faceW, kFaceMaxScale);
}

QHash<QString, LineupFace> loadFaces(const QString& photoDir)
{
    QHash<QString, LineupFace> out;
    if (photoDir.trimmed().isEmpty()) return out;
    QFile f(QDir(photoDir).filePath(QStringLiteral("faces.json")));
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return out;
    QJsonParseError perr;
    QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &perr);
    f.close();
    if (perr.error != QJsonParseError::NoError || !doc.isObject()) return out;
    QJsonObject faces = doc.object().value("faces").toObject();
    for (auto it = faces.constBegin(); it != faces.constEnd(); ++it)
    {
        if (!it.value().isObject()) continue;
        QJsonObject o = it.value().toObject();
        LineupFace fi;
        fi.x = o.value("x").toDouble(0);
        fi.y = o.value("y").toDouble(0);
        fi.w = o.value("w").toDouble(0);
        fi.h = o.value("h").toDouble(0);
        if (fi.isValid()) out.insert(it.key(), fi);
    }
    return out;
}

QRectF photoRect(const LineupPhoto& p)
{
    QSize s = sourceSize(p);
    return QRectF(p.x, p.y, p.cropW * s.width() * p.scale, p.cropH * s.height() * p.scale);
}

QRectF sourceRect(const LineupPhoto& p)
{
    QSize s = sourceSize(p);
    return QRectF(p.cropX * s.width(), p.cropY * s.height(), p.cropW * s.width(), p.cropH * s.height());
}

QPointF logoTopLeft(int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    int row = slot / 3, col = slot % 3;
    return QPointF(kLogoX[col], kLogoY[row]);
}

QSizeF logoSize(const QSize& logoPx)
{
    if (logoPx.width() <= 0 || logoPx.height() <= 0) return QSizeF(0, 0);
    double w = 126.0;
    double h = w * logoPx.height() / double(logoPx.width());
    if (h > 140.0)
    {
        h = 140.0;
        w = h * logoPx.width() / double(logoPx.height());
    }
    return QSizeF(w, h);
}

QPointF metaCenter(int line)
{
    // 木牌两行：参考图中心约 (553.5,575) / (546,626.5)，统一取木牌中轴 549
    return line == 1 ? QPointF(549.0, 575.0) : QPointF(549.0, 627.0);
}

void drawPhoto(QPainter& painter, const LineupPhoto& photo)
{
    if (photo.image.isNull()) return;
    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    if (photo.slot >= 0) painter.setClipRect(clipRect(photo.slot), Qt::IntersectClip);
    painter.drawImage(photoRect(photo), photo.image, sourceRect(photo));
    painter.restore();
}

QHash<QString, QString> buildPhotoIndex(const QString& dir, const QString& suffix)
{
    QHash<QString, QString> idx;
    QDir d(dir);
    if (dir.trimmed().isEmpty() || !d.exists()) return idx;
    QFileInfoList files = d.entryInfoList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& fi : files)
    {
        QString ext = fi.suffix().toLower();
        if (ext != "png" && ext != "jpg" && ext != "jpeg" && ext != "webp" && ext != "bmp") continue;
        QString base = fi.completeBaseName();
        if (!suffix.isEmpty())
        {
            if (!base.endsWith(suffix, Qt::CaseInsensitive)) continue;
            base.chop(suffix.size());
        }
        QString key = ReportData::norm(base);
        if (!key.isEmpty() && !idx.contains(key)) idx.insert(key, fi.absoluteFilePath());
    }
    return idx;
}
} // namespace Lineup
