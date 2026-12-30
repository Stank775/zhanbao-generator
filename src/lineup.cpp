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
// 出战表 logo 首选可见内容右边缘（原 126 宽 logo 的左 300/600/889 + 126）
const double kLogoRight[3] = {426, 726, 1015};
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

double alignedFaceY(const LineupPhoto& p, int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    const QSize s = sourceSize(p);
    double faceCy = s.height() * 0.33;
    if (!p.faceSrc.isEmpty()) faceCy = p.faceSrc.center().y();
    const double target = labelBarTop(slot) - kFaceCenterAboveBar;
    double y = target - (faceCy - p.cropY * s.height()) * p.scale;
    // 不允许把照片可见内容的顶部裁掉
    const int ot = p.opaqueTop >= 0 ? p.opaqueTop : 0;
    const double yTop = cellTop(slot) - (ot - p.cropY * s.height()) * p.scale;
    if (y < yTop) y = yTop;
    return y;
}

namespace
{
int lastOpaqueRowInCrop(const LineupPhoto& p)
{
    if (p.image.isNull()) return -1;
    const QImage& im = p.image;
    const int w = im.width(), h = im.height();
    const double sx0 = p.cropX * w, sy0 = p.cropY * h;
    const double sx1 = (p.cropX + p.cropW) * w, sy1 = (p.cropY + p.cropH) * h;
    const int x0 = qBound(0, int(std::floor(sx0)), w - 1);
    const int x1 = qBound(1, int(std::ceil(sx1)), w);
    const int y0 = qBound(0, int(std::floor(sy0)), h - 1);
    const int y1 = qBound(1, int(std::ceil(sy1)), h);
    for (int y = y1 - 1; y >= y0; --y)
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(im.constScanLine(y));
        for (int x = x0; x < x1; ++x)
            if (qAlpha(line[x]) > 16) return y;
    }
    return -1;
}
} // namespace

void applyAutoFaceHeight(LineupPhoto& p, int slot)
{
    p.y = alignedFaceY(p, slot);
    p.stretchToBar = false;
    p.stretchSplitRow = -1;
    p.stretchBottomRow = -1;
    if (p.image.isNull() || !(p.scale > 0.0)) return;
    const QSize s = sourceSize(p);
    const int h = s.height();
    const int bottomRow = lastOpaqueRowInCrop(p);
    if (bottomRow < 0) return;
    const double bottomY = p.y + (bottomRow + 1 - p.cropY * h) * p.scale;
    const double barY = labelBarTop(slot);
    if (bottomY >= barY - 0.5) return;
    // 保持脸部大小与高度不变，只把“人脸以下”的身体区域纵向拉伸到木牌上边缘，消除底部空白
    const double faceBottomSrc = p.faceSrc.isEmpty() ? h * 0.45 : (p.faceSrc.y() + p.faceSrc.height());
    const double cropTop = p.cropY * h;
    int split = int(std::ceil(faceBottomSrc)) + 1;
    const int minSplit = int(std::floor(cropTop)) + 1;
    if (split < minSplit) split = minSplit;
    if (split > bottomRow) split = bottomRow;
    if (split <= int(std::floor(cropTop)) || split > bottomRow) return;
    p.stretchToBar = true;
    p.stretchSplitRow = split;
    p.stretchBottomRow = bottomRow;
}

void applyAutoCenter(LineupPhoto& p, int slot)
{
    if (p.image.isNull() || !(p.scale > 0.0)) return;
    slot = qBound(0, slot, kSlots - 1);
    const QImage& im = p.image;
    const int w = im.width(), h = im.height();
    const int x0 = qBound(0, int(std::floor(p.cropX * w)), w - 1);
    const int x1 = qBound(1, int(std::ceil((p.cropX + p.cropW) * w)), w);
    const int y0 = qBound(0, int(std::floor(p.cropY * h)), h - 1);
    const int y1 = qBound(1, int(std::ceil((p.cropY + p.cropH) * h)), h);
    int minX = w, maxX = -1;
    for (int y = y0; y < y1; ++y)
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(im.constScanLine(y));
        for (int x = x0; x < x1; ++x)
            if (qAlpha(line[x]) > 16)
            {
                if (x < minX) minX = x;
                if (x > maxX) maxX = x;
            }
    }
    const double contentCx = (maxX >= minX) ? (minX + maxX + 1) / 2.0 : w / 2.0;
    p.x = labelCenter(slot).x() - (contentCx - p.cropX * w) * p.scale;
}

QImage numberOverlay(const QImage& base)
{
    if (base.isNull() || base.width() != 1080 || base.height() != 2191) return QImage();
    const QImage b = base.format() == QImage::Format_ARGB32 ? base : base.convertToFormat(QImage::Format_ARGB32);
    // 1–12 数字白色填充的紧包围盒（底图量取；深色描边由邻近生长得到）
    static const struct { int x, y, w, h; } boxes[12] = {
        {107, 843, 28, 72}, {397, 841, 48, 74}, {699, 841, 49, 76},
        {93, 1158, 60, 72}, {397, 1159, 50, 74}, {696, 1158, 54, 76},
        {103, 1475, 50, 74}, {398, 1474, 54, 76}, {700, 1472, 54, 76},
        {77, 1786, 110, 76}, {376, 1786, 93, 76}, {679, 1786, 106, 74}};
    QImage ov(base.size(), QImage::Format_ARGB32_Premultiplied);
    ov.fill(Qt::transparent);
    const int margin = 8;
    for (int i = 0; i < 12; ++i)
    {
        const int bx = boxes[i].x, by = boxes[i].y, bw = boxes[i].w, bh = boxes[i].h;
        const int x0 = qMax(0, bx - margin), y0 = qMax(0, by - margin);
        const int x1 = qMin(1080, bx + bw + margin), y1 = qMin(2191, by + bh + margin);
        const int rw = x1 - x0, rh = y1 - y0;
        QVector<uchar> mask(rw * rh, 0);
        auto isWhite = [&](int x, int y) {
            const QRgb c = reinterpret_cast<const QRgb*>(b.constScanLine(y))[x];
            const int r = qRed(c), g = qGreen(c), bl = qBlue(c);
            const int mn = qMin(r, qMin(g, bl)), mx = qMax(r, qMax(g, bl));
            return mn > 195 && (mx - mn) < 40 && (r + g + bl) / 3 > 215;
        };
        auto isDark = [&](int x, int y) {
            const QRgb c = reinterpret_cast<const QRgb*>(b.constScanLine(y))[x];
            return (qRed(c) + qGreen(c) + qBlue(c)) / 3 < 160;
        };
        for (int y = by; y < by + bh; ++y)
            for (int x = bx; x < bx + bw; ++x)
                if (isWhite(x, y)) mask[(y - y0) * rw + (x - x0)] = 1;
        for (int it = 0; it < 6; ++it)
        {
            QVector<uchar> add = mask;
            for (int y = 0; y < rh; ++y)
                for (int x = 0; x < rw; ++x)
                {
                    if (mask[y * rw + x]) continue;
                    bool near = false;
                    for (int dy = -1; dy <= 1 && !near; ++dy)
                        for (int dx = -1; dx <= 1; ++dx)
                        {
                            if (dx == 0 && dy == 0) continue;
                            const int xx = x + dx, yy = y + dy;
                            if (xx < 0 || yy < 0 || xx >= rw || yy >= rh) continue;
                            if (mask[yy * rw + xx]) { near = true; break; }
                        }
                    if (near && isDark(x + x0, y + y0)) add[y * rw + x] = 1;
                }
            if (add == mask) break;
            mask = add;
        }
        for (int y = 0; y < rh; ++y)
            for (int x = 0; x < rw; ++x)
                if (mask[y * rw + x])
                {
                    const QRgb c = reinterpret_cast<const QRgb*>(b.constScanLine(y + y0))[x + x0];
                    ov.setPixel(x + x0, y + y0, qRgba(qRed(c), qGreen(c), qBlue(c), 255));
                }
    }
    return ov;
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

double logoRight(int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    return kLogoRight[slot % 3];
}

double logoTop(int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    return kLogoY[slot / 3];
}

QRectF opaqueRect(const QImage& img)
{
    if (img.isNull() || img.width() <= 0 || img.height() <= 0) return QRectF();
    const QImage im = img.format() == QImage::Format_ARGB32 ? img : img.convertToFormat(QImage::Format_ARGB32);
    int left = im.width(), right = -1, top = im.height(), bottom = -1;
    for (int y = 0; y < im.height(); ++y)
    {
        const QRgb* line = reinterpret_cast<const QRgb*>(im.constScanLine(y));
        for (int x = 0; x < im.width(); ++x)
        {
            if (qAlpha(line[x]) > 16)
            {
                if (x < left) left = x;
                if (x > right) right = x;
                if (y < top) top = y;
                if (y > bottom) bottom = y;
            }
        }
    }
    if (right < left || bottom < top) return QRectF();
    return QRectF(left, top, right - left + 1, bottom - top + 1);
}

QRectF defaultFaceSrc(const QSize& src, int opaqueTop, int opaqueBottom)
{
    int w = src.width() > 0 ? src.width() : 240;
    int h = src.height() > 0 ? src.height() : 261;
    int top = (opaqueTop >= 0 && opaqueTop < h) ? opaqueTop : 0;
    int bottom = (opaqueBottom >= 0 && opaqueBottom < h) ? opaqueBottom : h - 1;
    if (bottom < top) { top = 0; bottom = h - 1; }
    double contentH = double(bottom - top + 1);
    double side = w * 0.30; // 240 宽照片约 72px，与统一后的脸宽一致
    double fy = top + contentH * 0.10;
    if (fy + side > bottom + 1.0) fy = bottom + 1.0 - side;
    if (fy < top) fy = top;
    return QRectF((w - side) / 2.0, fy, side, side);
}

QRectF faceRect(const LineupPhoto& p)
{
    if (p.image.isNull() || p.faceSrc.isEmpty() || !(p.scale > 0.0)) return QRectF();
    const QSize s = p.image.size();
    QRectF r(p.x + (p.faceSrc.x() - p.cropX * s.width()) * p.scale,
             p.y + (p.faceSrc.y() - p.cropY * s.height()) * p.scale,
             p.faceSrc.width() * p.scale, p.faceSrc.height() * p.scale);
    r = r.intersected(photoRect(p));
    if (p.slot >= 0) r = r.intersected(clipRect(p.slot));
    return r;
}

QRectF layoutLogo(int slot, const QSize& logoPx, bool autoUniform, double manualScale,
                  const QRectF& face, bool& adjusted)
{
    adjusted = false;
    slot = qBound(0, slot, kSlots - 1);
    const double lw = logoPx.width(), lh = logoPx.height();
    if (!(lw > 0.0) || !(lh > 0.0)) return QRectF();
    double k;
    if (autoUniform)
        k = kLogoTargetSize / std::sqrt(lw * lh); // 可见面积统一：sqrt(w*h) = 105
    else
    {
        k = 126.0 / lw; // 关闭自动统一时：沿用原规则（宽 126，高不超过 140）
        if (lh * k > 140.0) k = 140.0 / lh;
    }
    k *= qBound(0.2, manualScale, 2.0);
    double w = lw * k, h = lh * k;
    const double margin = 8.0;
    const double rightLimit = 1080.0 - margin;
    double right = qMin(logoRight(slot), rightLimit);
    double x = right - w;
    double y = logoTop(slot);
    // 避让人脸：auto 模式下若与可见人脸重叠，优先把 logo 向右移出人脸，右侧空间不足时缩小
    if (autoUniform && face.isValid() && !face.isEmpty())
    {
        const double gap = kLogoFaceGap;
        auto overlaps = [&](const QRectF& lr) {
            return !(lr.right() + gap <= face.left() || lr.left() >= face.right() + gap ||
                     lr.bottom() + gap <= face.top() || lr.top() >= face.bottom() + gap);
        };
        QRectF lr(x, y, w, h);
        if (overlaps(lr))
        {
            const double nx = face.right() + gap;
            const double avail = rightLimit - nx;
            if (avail > 20.0)
            {
                if (w > avail)
                {
                    const double f = avail / w;
                    w *= f;
                    h *= f;
                }
                x = nx;
                lr = QRectF(x, y, w, h);
                adjusted = true;
            }
            else
            {
                // 右侧放不下，再检查是否能放在人脸左侧（仍保持在槽位内）
                const double lx = face.left() - gap - w;
                const double minLeft = qMax(margin, logoRight(slot) - 240.0);
                if (lx >= minLeft)
                {
                    x = lx;
                    lr = QRectF(x, y, w, h);
                    adjusted = true;
                }
                else
                {
                    return QRectF(); // 没有不遮挡的位置则不绘制该 logo
                }
            }
        }
    }
    if (x < margin)
    {
        x = margin;
    }
    if (x + w > rightLimit)
    {
        const double f = (rightLimit - x) / w;
        if (!(f > 0.05)) return QRectF();
        w *= f;
        h *= f;
        adjusted = true;
    }
    if (y < 0) y = 0;
    return QRectF(x, y, w, h);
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
    if (photo.stretchToBar && photo.slot >= 0 && photo.stretchSplitRow > 0
        && photo.stretchBottomRow >= photo.stretchSplitRow)
    {
        const QImage& im = photo.image;
        const int w = im.width(), h = im.height();
        const double sx0 = photo.cropX * w, sy0 = photo.cropY * h, sw = photo.cropW * w;
        const int split = photo.stretchSplitRow;
        const int bottom = photo.stretchBottomRow + 1;
        const double left = photo.x;
        const double width = sw * photo.scale;
        const double splitY = photo.y + (split - sy0) * photo.scale;
        const double barY = labelBarTop(photo.slot);
        // 上半部分（含脸）保持等比；下半部分（脸以下）只纵向拉伸到木牌上边缘
        const QRectF dstTop(left, photo.y, width, splitY - photo.y);
        const QRectF srcTop(sx0, sy0, sw, split - sy0);
        if (dstTop.height() > 0.001 && srcTop.height() > 0.001)
            painter.drawImage(dstTop, im, srcTop);
        const QRectF dstLower(left, splitY, width, barY - splitY);
        const QRectF srcLower(sx0, split, sw, bottom - split);
        if (dstLower.height() > 0.001 && srcLower.height() > 0.001)
            painter.drawImage(dstLower, im, srcLower);
    }
    else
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
