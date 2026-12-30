#include "lineup.h"
#include "reportdata.h"
#include <QPainter>
#include <QDir>
#include <QFileInfo>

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
} // namespace

namespace Lineup
{
QPointF labelCenter(int slot)
{
    slot = qBound(0, slot, kSlots - 1);
    int row = slot / 3, col = slot % 3;
    return QPointF(kLabelCx[row][col], kLabelCy[row]);
}

QRectF defaultPhotoRect(int slot, const QSize& src)
{
    QPointF c = labelCenter(slot);
    double w = src.isValid() && src.width() > 0 ? src.width() : 240.0;
    double h = src.isValid() && src.height() > 0 ? src.height() : 261.0;
    // 照片底边在姓名木牌上方 22px，左右以槽位中心居中
    return QRectF(c.x() - w / 2.0, c.y() - 22.0 - h, w, h);
}

QSize sourceSize(const LineupPhoto& p)
{
    if (!p.image.isNull()) return p.image.size();
    return QSize(240, 261);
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
