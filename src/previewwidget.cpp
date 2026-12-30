#include "previewwidget.h"
#include "renderer.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QFontMetricsF>
#include <QtMath>
#include <algorithm>
#include <cmath>

namespace
{
const QColor kPreviewBg(47, 40, 35);
const QColor kRegionColors[5] = {
    QColor(255, 215, 64), QColor(86, 204, 242), QColor(255, 159, 67),
    QColor(186, 120, 255), QColor(120, 230, 120)
};
}

PreviewWidget::PreviewWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumSize(80, 80);
    setAttribute(Qt::WA_OpaquePaintEvent, false);
    setFocusPolicy(Qt::ClickFocus);
    setCursor(Qt::OpenHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

void PreviewWidget::setImage(const QImage& img, double zoom, double panx, double pany)
{
    m_image = img;
    if (zoom > 0 && zoom <= 8.0)
    {
        m_zoom = zoom;
        m_panX = panx;
        m_panY = pany;
        m_userAdjusted = true;
        update();
    }
    else
    {
        m_zoom = 0;
        m_panX = 0;
        m_panY = 0;
        m_userAdjusted = false;
        fitToWindow();
    }
}

void PreviewWidget::clearImage()
{
    m_image = QImage();
    m_logos.clear();
    m_numbers = QImage();
    m_zoom = 0;
    m_panX = m_panY = 0;
    m_userAdjusted = false;
    m_panning = false;
    m_rubber = false;
    m_dragPhoto = -1;
    m_dragLogo = -1;
    m_selectedLogo = -1;
    m_cropDrag = false;
    update();
}

void PreviewWidget::fitToWindow()
{
    if (m_image.isNull() || width() <= 10 || height() <= 10) return;
    double z = qMin((width() - 24.0) / m_image.width(), (height() - 24.0) / m_image.height());
    m_zoom = qMax(0.02, z);
    m_panX = 0;
    m_panY = 0;
    m_userAdjusted = false;
    update();
    emit viewChanged();
}

double PreviewWidget::offX() const
{
    if (m_image.isNull()) return 0;
    return (width() - m_image.width() * m_zoom) / 2.0 + m_panX;
}

double PreviewWidget::offY() const
{
    if (m_image.isNull()) return 0;
    return (height() - m_image.height() * m_zoom) / 2.0 + m_panY;
}

QPointF PreviewWidget::toImage(const QPointF& widgetPos) const
{
    if (m_zoom <= 0) return widgetPos;
    return QPointF((widgetPos.x() - offX()) / m_zoom, (widgetPos.y() - offY()) / m_zoom);
}

QPointF PreviewWidget::toWidget(const QPointF& imagePos) const
{
    return QPointF(offX() + imagePos.x() * m_zoom, offY() + imagePos.y() * m_zoom);
}

int PreviewWidget::photoAt(const QPointF& widgetPos) const
{
    if (!m_lineupMode || m_zoom <= 0) return -1;
    QPointF ip = toImage(widgetPos);
    for (int i = m_photos.size() - 1; i >= 0; --i)
    {
        const LineupPhoto& ph = m_photos[i];
        if (ph.image.isNull()) continue;
        QRectF r = Lineup::photoRect(ph);
        if (ph.slot >= 0 && !Lineup::clipRect(ph.slot).contains(ip)) continue;
        if (!r.contains(ip)) continue;
        // 映射回源图，透明像素不命中（方便点到透明区域时拖动画布）
        double sx = ph.cropX * ph.image.width() + (ip.x() - r.left()) / qMax(0.0001, ph.scale);
        double sy = ph.cropY * ph.image.height() + (ip.y() - r.top()) / qMax(0.0001, ph.scale);
        int ix = qBound(0, int(sx), ph.image.width() - 1);
        int iy = qBound(0, int(sy), ph.image.height() - 1);
        if (qAlpha(ph.image.pixel(ix, iy)) > 16) return i;
    }
    return -1;
}

int PreviewWidget::logoAt(const QPointF& widgetPos) const
{
    if (!m_lineupMode || m_zoom <= 0) return -1;
    const QPointF ip = toImage(widgetPos);
    for (int i = m_photos.size() - 1; i >= 0; --i)
    {
        const LineupPhoto& ph = m_photos[i];
        if (i >= m_logos.size() || m_logos[i].isNull() || ph.logoRect.isEmpty()) continue;
        if (!ph.logoRect.contains(ip)) continue;
        const QImage& lg = m_logos[i];
        const double sx = (ip.x() - ph.logoRect.left()) / qMax(0.0001, ph.logoRect.width()) * lg.width();
        const double sy = (ip.y() - ph.logoRect.top()) / qMax(0.0001, ph.logoRect.height()) * lg.height();
        const int ix = qBound(0, int(sx), lg.width() - 1);
        const int iy = qBound(0, int(sy), lg.height() - 1);
        if (qAlpha(lg.pixel(ix, iy)) > 16) return i;
    }
    return -1;
}

void PreviewWidget::zoomBy(double factor, const QPointF& around)
{
    if (m_image.isNull()) return;
    double oldZ = m_zoom;
    if (oldZ <= 0) { fitToWindow(); oldZ = m_zoom; }
    double newZ = qMax(0.05, qMin(8.0, oldZ * factor));
    double ox = offX(), oy = offY();
    double ix = (around.x() - ox) / oldZ;
    double iy = (around.y() - oy) / oldZ;
    m_zoom = newZ;
    double baseOx = (width() - m_image.width() * newZ) / 2.0;
    double baseOy = (height() - m_image.height() * newZ) / 2.0;
    m_panX = around.x() - ix * newZ - baseOx;
    m_panY = around.y() - iy * newZ - baseOy;
    m_userAdjusted = true;
    update();
    emit viewChanged();
}

void PreviewWidget::setRegionMode(bool on)
{
    m_regionMode = on;
    updateCursor();
    update();
}

void PreviewWidget::setShowRegions(bool on)
{
    m_showRegions = on;
    update();
}

void PreviewWidget::setRegions(const QMap<QString, RegionCfg>& regions)
{
    m_regions = regions;
    update();
}

void PreviewWidget::setSelectedRegion(const QString& key)
{
    m_selectedRegion = key;
    update();
}

void PreviewWidget::setLineupMode(bool on)
{
    if (m_lineupMode == on) return;
    m_lineupMode = on;
    if (!on) { m_logos.clear(); m_numbers = QImage(); }
    m_panning = false;
    m_rubber = false;
    m_dragPhoto = -1;
    m_dragLogo = -1;
    m_selectedLogo = -1;
    m_cropDrag = false;
    m_snappedX = m_snappedY = false;
    updateCursor();
    update();
}

void PreviewWidget::setLineupCropMode(bool on)
{
    m_cropMode = on;
    if (m_cropDrag) { m_cropDrag = false; m_dragPhoto = -1; }
    updateCursor();
    update();
}

void PreviewWidget::setLineupPhotos(const QVector<LineupPhoto>& photos)
{
    m_photos = photos;
    if (m_selectedPhoto >= m_photos.size()) m_selectedPhoto = -1;
    if (m_dragPhoto >= m_photos.size()) { m_dragPhoto = -1; m_cropDrag = false; m_snappedX = m_snappedY = false; }
    if (m_dragLogo >= m_photos.size()) m_dragLogo = -1;
    if (!m_photos.isEmpty() && m_selectedLogo >= m_photos.size()) m_selectedLogo = -1;
    update();
}

void PreviewWidget::setLineupLogos(const QVector<QImage>& logos)
{
    m_logos = logos;
    update();
}

void PreviewWidget::setLineupNumbers(const QImage& overlay)
{
    m_numbers = overlay;
    update();
}

void PreviewWidget::setSelectedPhoto(int index)
{
    if (index < 0 || index >= m_photos.size()) index = -1;
    m_selectedPhoto = index;
    m_selectedLogo = -1;
    update();
}

void PreviewWidget::setSelectedLogo(int index)
{
    if (index < 0 || index >= m_photos.size()) index = -1;
    m_selectedLogo = index;
    if (index >= 0) m_selectedPhoto = index;
    update();
}

void PreviewWidget::updateCursor()
{
    if (m_panning) { setCursor(Qt::ClosedHandCursor); return; }
    if (m_lineupMode) setCursor(m_cropMode ? Qt::CrossCursor : Qt::OpenHandCursor);
    else setCursor(m_regionMode ? Qt::CrossCursor : Qt::OpenHandCursor);
}

void PreviewWidget::resizeEvent(QResizeEvent* e)
{
    QWidget::resizeEvent(e);
    if (!m_image.isNull())
    {
        if (!m_userAdjusted) fitToWindow();
        else update();
    }
}

void PreviewWidget::mousePressEvent(QMouseEvent* e)
{
    if (m_image.isNull()) { QWidget::mousePressEvent(e); return; }

    if (m_lineupMode)
    {
        if (e->button() == Qt::LeftButton)
        {
            if (m_cropMode)
            {
                m_selectedLogo = -1;
                // 裁切模式：只要起点在当前选中照片的显示矩形内即可开始（允许从透明区域起笔）
                QPointF ip = toImage(e->position());
                int target = -1;
                if (m_selectedPhoto >= 0 && m_selectedPhoto < m_photos.size())
                {
                    if (!m_photos[m_selectedPhoto].image.isNull() &&
                        Lineup::photoRect(m_photos[m_selectedPhoto]).contains(ip))
                        target = m_selectedPhoto;
                }
                if (target < 0) target = photoAt(e->position());
                if (target >= 0)
                {
                    if (target != m_selectedPhoto)
                    {
                        m_selectedPhoto = target;
                        emit lineupPhotoSelected(target);
                    }
                    m_dragPhoto = target;
                    m_cropDrag = true;
                    m_cropStartImg = m_cropCurImg = ip;
                    update();
                    e->accept();
                    return;
                }
            }
            else
            {
                const int lhit = logoAt(e->position());
                if (lhit >= 0)
                {
                    if (lhit != m_selectedPhoto)
                    {
                        m_selectedPhoto = lhit;
                        emit lineupPhotoSelected(lhit);
                    }
                    m_selectedLogo = lhit;
                    m_dragLogo = lhit;
                    m_logoDragStartImg = toImage(e->position());
                    m_logoStartRect = m_photos[lhit].logoRect;
                    emit lineupLogoSelected(lhit);
                    update();
                    e->accept();
                    return;
                }
                int hit = photoAt(e->position());
                if (hit >= 0)
                {
                    m_selectedLogo = -1;
                    if (hit != m_selectedPhoto)
                    {
                        m_selectedPhoto = hit;
                        emit lineupPhotoSelected(hit);
                    }
                    m_dragPhoto = hit;
                    m_dragStartImg = toImage(e->position());
                    m_photoStart = QPointF(m_photos[hit].x, m_photos[hit].y);
                    m_snappedX = m_snappedY = false;
                    update();
                    e->accept();
                    return;
                }
            }
        }
        else if (e->button() != Qt::MiddleButton)
        {
            QWidget::mousePressEvent(e);
            return;
        }
        // 空白处左键 / 中键：平移画布
        m_panning = true;
        m_lastPan = e->position();
        setCursor(Qt::ClosedHandCursor);
        e->accept();
        return;
    }

    if (e->button() == Qt::LeftButton && m_regionMode)
    {
        m_rubber = true;
        m_startPt = m_curPt = e->position();
        update();
        e->accept();
    }
    else if (e->button() == Qt::LeftButton || e->button() == Qt::MiddleButton)
    {
        m_panning = true;
        m_lastPan = e->position();
        setCursor(Qt::ClosedHandCursor);
        e->accept();
    }
    else QWidget::mousePressEvent(e);
}

void PreviewWidget::mouseMoveEvent(QMouseEvent* e)
{
    if (m_lineupMode)
    {
        if (m_cropDrag)
        {
            m_cropCurImg = toImage(e->position());
            update();
            e->accept();
            return;
        }
        if (m_dragLogo >= 0 && m_dragLogo < m_photos.size())
        {
            QPointF d = toImage(e->position()) - m_logoDragStartImg;
            LineupPhoto& ph = m_photos[m_dragLogo];
            ph.logoRect = m_logoStartRect.translated(d);
            ph.logoAdjusted = false;
            update();
            const double scale = ph.logoRect.width() / qMax(0.0001, double(m_logos.value(m_dragLogo).width()));
            emit lineupLogoChanged(m_dragLogo, ph.logoRect.x(), ph.logoRect.y(), scale);
            e->accept();
            return;
        }
        if (m_dragPhoto >= 0 && m_dragPhoto < m_photos.size())
        {
            QPointF ip = toImage(e->position());
            QPointF d = ip - m_dragStartImg;
            LineupPhoto& ph = m_photos[m_dragPhoto];
            ph.x = m_photoStart.x() + d.x();
            ph.y = m_photoStart.y() + d.y();
            m_snappedX = m_snappedY = false;
            // 拖动吸附：照片内容底边 ↔ 姓名木牌上边缘；照片中心 ↔ 槽位中线。
            // 阈值按屏幕像素换算为图像像素（12 屏幕像素），按住 Alt 可临时关闭吸附。
            if (ph.slot >= 0 && m_zoom > 0 && !(e->modifiers() & Qt::AltModifier))
            {
                const double thr = qBound(8.0, 12.0 / m_zoom, 120.0);
                const QRectF r = Lineup::photoRect(ph);
                const double cx = r.center().x();
                const double targetCx = Lineup::labelCenter(ph.slot).x();
                const double bottom = Lineup::contentBottomY(ph);
                const double targetBottom = Lineup::labelBarTop(ph.slot);
                if (std::abs(cx - targetCx) <= thr)
                {
                    ph.x += targetCx - cx;
                    m_snappedX = true;
                }
                if (std::abs(bottom - targetBottom) <= thr)
                {
                    ph.y += targetBottom - bottom;
                    m_snappedY = true;
                }
            }
            update();
            emit lineupPhotoChanged(m_dragPhoto, ph.x, ph.y, ph.scale, ph.cropX, ph.cropY, ph.cropW, ph.cropH);
            e->accept();
            return;
        }
    }

    if (m_rubber)
    {
        m_curPt = e->position();
        update();
        e->accept();
    }
    else if (m_panning)
    {
        QPointF d = e->position() - m_lastPan;
        m_panX += d.x();
        m_panY += d.y();
        m_lastPan = e->position();
        m_userAdjusted = true;
        update();
        e->accept();
    }
    else QWidget::mouseMoveEvent(e);
}

void PreviewWidget::mouseReleaseEvent(QMouseEvent* e)
{
    if (m_lineupMode && m_cropDrag)
    {
        m_cropDrag = false;
        int idx = m_dragPhoto;
        m_dragPhoto = -1;
        if (idx >= 0 && idx < m_photos.size() && m_cropCurImg != m_cropStartImg)
        {
            LineupPhoto& ph = m_photos[idx];
            QRectF disp = Lineup::photoRect(ph);
            QRectF want = QRectF(m_cropStartImg, m_cropCurImg).normalized();
            QRectF sel = want.intersected(disp);
            QSize s = ph.image.size();
            if (!ph.image.isNull() && sel.width() >= 2.0 && sel.height() >= 2.0 && ph.scale > 0.0001)
            {
                double sx1 = ph.cropX * s.width() + (sel.left() - disp.left()) / ph.scale;
                double sy1 = ph.cropY * s.height() + (sel.top() - disp.top()) / ph.scale;
                double sx2 = ph.cropX * s.width() + (sel.right() - disp.left()) / ph.scale;
                double sy2 = ph.cropY * s.height() + (sel.bottom() - disp.top()) / ph.scale;
                double nx = qBound(0.0, sx1 / s.width(), 1.0);
                double ny = qBound(0.0, sy1 / s.height(), 1.0);
                double nw = qBound(0.01, (sx2 - sx1) / s.width(), 1.0 - nx);
                double nh = qBound(0.01, (sy2 - sy1) / s.height(), 1.0 - ny);
                ph.cropX = nx; ph.cropY = ny; ph.cropW = nw; ph.cropH = nh;
                ph.x = sel.left();
                ph.y = sel.top();
                emit lineupPhotoChanged(idx, ph.x, ph.y, ph.scale, ph.cropX, ph.cropY, ph.cropW, ph.cropH);
            }
        }
        update();
        e->accept();
        return;
    }
    if (m_lineupMode && m_dragPhoto >= 0)
    {
        m_dragPhoto = -1;
        m_snappedX = m_snappedY = false;
        update();
        e->accept();
        return;
    }
    if (m_lineupMode && m_dragLogo >= 0)
    {
        m_dragLogo = -1;
        update();
        e->accept();
        return;
    }

    if (m_rubber)
    {
        m_rubber = false;
        QRectF r = QRectF(m_startPt, e->position()).normalized();
        if (r.width() >= 4 && r.height() >= 4 && !m_image.isNull() && m_zoom > 0)
        {
            double ox = offX(), oy = offY();
            double x1 = (r.left() - ox) / m_zoom, y1 = (r.top() - oy) / m_zoom;
            double x2 = (r.right() - ox) / m_zoom, y2 = (r.bottom() - oy) / m_zoom;
            x1 = qBound(0.0, x1, double(m_image.width())); x2 = qBound(0.0, x2, double(m_image.width()));
            y1 = qBound(0.0, y1, double(m_image.height())); y2 = qBound(0.0, y2, double(m_image.height()));
            QRectF rect(qMin(x1, x2), qMin(y1, y2), qAbs(x2 - x1), qAbs(y2 - y1));
            if (rect.width() > 4 && rect.height() > 4)
                emit regionRectSelected(rect);
        }
        update();
        e->accept();
    }
    else if (m_panning)
    {
        m_panning = false;
        updateCursor();
        emit viewChanged();
        e->accept();
    }
    else QWidget::mouseReleaseEvent(e);
}

void PreviewWidget::wheelEvent(QWheelEvent* e)
{
    if (m_image.isNull()) { e->ignore(); return; }
    if ((e->modifiers() & Qt::ControlModifier))
    {
        double factor = std::pow(1.15, e->angleDelta().y() / 120.0);
        zoomBy(factor, e->position());
        e->accept();
        return;
    }
    if (m_lineupMode)
    {
        if (!m_cropMode)
        {
            const int lhit = logoAt(e->position());
            if (lhit >= 0 && lhit < m_photos.size() && lhit < m_logos.size() && !m_logos.at(lhit).isNull())
            {
                LineupPhoto& ph = m_photos[lhit];
                const double factor = std::pow(1.1, e->angleDelta().y() / 120.0);
                const double oldW = qMax(1.0, ph.logoRect.width());
                const double newW = qBound(12.0, oldW * factor, 900.0);
                const double f = newW / oldW;
                const QPointF ip = toImage(e->position());
                const QPointF tl = ip - (ip - ph.logoRect.topLeft()) * f;
                ph.logoRect = QRectF(tl, QSizeF(newW, ph.logoRect.height() * f));
                ph.logoAdjusted = false;
                if (lhit != m_selectedPhoto)
                {
                    m_selectedPhoto = lhit;
                    emit lineupPhotoSelected(lhit);
                }
                m_selectedLogo = lhit;
                emit lineupLogoSelected(lhit);
                update();
                emit lineupLogoChanged(lhit, ph.logoRect.x(), ph.logoRect.y(),
                                       ph.logoRect.width() / qMax(0.0001, double(m_logos.at(lhit).width())));
                e->accept();
                return;
            }
        }
        int hit = photoAt(e->position());
        if (hit >= 0)
        {
            LineupPhoto& ph = m_photos[hit];
            double oldScale = ph.scale;
            double factor = std::pow(1.1, e->angleDelta().y() / 120.0);
            double newScale = qBound(0.05, oldScale * factor, 8.0);
            double f = newScale / oldScale;
            QPointF ip = toImage(e->position());
            ph.x = ip.x() - (ip.x() - ph.x) * f;
            ph.y = ip.y() - (ip.y() - ph.y) * f;
            ph.scale = newScale;
            if (hit != m_selectedPhoto)
            {
                m_selectedPhoto = hit;
                emit lineupPhotoSelected(hit);
            }
            update();
            emit lineupPhotoChanged(hit, ph.x, ph.y, ph.scale, ph.cropX, ph.cropY, ph.cropW, ph.cropH);
            e->accept();
            return;
        }
    }
    e->ignore();
}

void PreviewWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.fillRect(rect(), kPreviewBg);
    if (m_image.isNull())
    {
        p.setPen(QColor(170, 160, 145));
        QFont f = font();
        f.setPointSizeF(9.5);
        p.setFont(f);
        p.drawText(rect(), Qt::AlignCenter, QStringLiteral("预览加载中…"));
        return;
    }
    if (m_zoom <= 0) fitToWindow();

    const double w = m_image.width() * m_zoom;
    const double h = m_image.height() * m_zoom;
    const double ox = offX(), oy = offY();

    p.setRenderHint(QPainter::SmoothPixmapTransform, m_zoom < 1.6);
    p.fillRect(QRectF(ox + 8, oy + 8, w, h), QColor(23, 19, 16));
    p.drawImage(QRectF(ox, oy, w, h), m_image);

    if (m_lineupMode)
    {
        // 照片（与最终生成使用同一套坐标/缩放/裁切/底部贴合逻辑）
        p.save();
        p.translate(ox, oy);
        p.scale(m_zoom, m_zoom);
        for (const LineupPhoto& ph : m_photos) Lineup::drawPhoto(p, ph);
        p.restore();
        // 门派 logo（位于照片上方；位置/缩放由 LineupPhoto::logoRect 给出，已避让人脸）
        for (int i = 0; i < m_photos.size(); ++i)
        {
            const LineupPhoto& ph = m_photos[i];
            if (i >= m_logos.size() || m_logos[i].isNull() || ph.logoRect.isEmpty()) continue;
            QRectF lr(ox + ph.logoRect.x() * m_zoom, oy + ph.logoRect.y() * m_zoom,
                      ph.logoRect.width() * m_zoom, ph.logoRect.height() * m_zoom);
            p.save();
            p.setRenderHint(QPainter::SmoothPixmapTransform, m_zoom < 2.0);
            p.drawImage(lr, m_logos[i]);
            p.restore();
        }
        // 数字标号覆盖在照片之上
        if (!m_numbers.isNull()) p.drawImage(QRectF(ox, oy, w, h), m_numbers);
        // 选中的门派 Logo 高亮框 + 标签（优先于照片框，避免两个框同时干扰）
        const bool logoSelected = m_selectedLogo >= 0 && m_selectedLogo < m_photos.size() &&
                                  m_selectedLogo < m_logos.size() && !m_logos.at(m_selectedLogo).isNull() &&
                                  !m_photos.at(m_selectedLogo).logoRect.isEmpty();
        if (logoSelected)
        {
            const LineupPhoto& ph = m_photos[m_selectedLogo];
            QRectF wr(ox + ph.logoRect.x() * m_zoom, oy + ph.logoRect.y() * m_zoom,
                      ph.logoRect.width() * m_zoom, ph.logoRect.height() * m_zoom);
            QPen pen(QColor(255, 215, 0), 2.2);
            pen.setStyle(Qt::DashLine);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawRect(wr.adjusted(-2, -2, 2, 2));
            QFont f = font();
            f.setPointSizeF(8.5);
            f.setBold(true);
            p.setFont(f);
            const QString tag = QStringLiteral("Logo %1 · %2").arg(m_selectedLogo + 1).arg(ph.faction);
            QFontMetricsF fm(f);
            const double tw = fm.horizontalAdvance(tag);
            const double lh = fm.height() + 2;
            const double ly = (wr.top() - lh - 2 >= 0) ? wr.top() - lh - 2 : wr.bottom() + 2;
            QRectF lr(wr.left(), ly, tw + 10, lh);
            p.fillRect(lr, QColor(20, 18, 16, 220));
            p.setPen(QColor(255, 255, 255));
            p.drawText(lr.adjusted(5, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, tag);
        }
        // 选中照片的高亮框 + 标签
        else if (m_selectedPhoto >= 0 && m_selectedPhoto < m_photos.size())
        {
            const LineupPhoto& ph = m_photos[m_selectedPhoto];
            QRectF ir = Lineup::photoRect(ph);
            if (ph.slot >= 0) ir = ir.intersected(Lineup::clipRect(ph.slot));
            QRectF wr(ox + ir.x() * m_zoom, oy + ir.y() * m_zoom, ir.width() * m_zoom, ir.height() * m_zoom);
            QPen pen(QColor(86, 204, 242), 2.2);
            pen.setStyle(Qt::DashLine);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawRect(wr.adjusted(-2, -2, 2, 2));
            QFont f = font();
            f.setPointSizeF(8.5);
            f.setBold(true);
            p.setFont(f);
            QString tag = QStringLiteral("照片 %1 · %2").arg(m_selectedPhoto + 1).arg(ph.name);
            QFontMetricsF fm(f);
            double tw = fm.horizontalAdvance(tag);
            QRectF lr(wr.left(), qMax(0.0, wr.top() - fm.height() - 2), tw + 10, fm.height() + 2);
            p.fillRect(lr, QColor(20, 18, 16, 220));
            p.setPen(QColor(255, 255, 255));
            p.drawText(lr.adjusted(5, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, tag);
        }
        // 裁切框
        if (m_cropDrag)
        {
            QPointF a = toWidget(m_cropStartImg), b = toWidget(m_cropCurImg);
            QRectF cr = QRectF(a, b).normalized();
            p.fillRect(cr, QColor(255, 215, 0, 40));
            QPen pen(QColor(255, 215, 0), 1.8);
            pen.setStyle(Qt::DashLine);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawRect(cr);
        }
        // 拖动吸附参考线（金色虚线）
        if (m_dragPhoto >= 0 && m_dragPhoto < m_photos.size() && (m_snappedX || m_snappedY))
        {
            const LineupPhoto& ph = m_photos[m_dragPhoto];
            if (ph.slot >= 0)
            {
                QPointF c = Lineup::labelCenter(ph.slot);
                QPen gp(QColor(255, 215, 0, 230), 1.6);
                gp.setStyle(Qt::DashLine);
                p.setPen(gp);
                p.setBrush(Qt::NoBrush);
                if (m_snappedY)
                {
                    double y = Lineup::labelBarTop(ph.slot);
                    QPointF a = toWidget(QPointF(c.x() - 165, y));
                    QPointF b = toWidget(QPointF(c.x() + 165, y));
                    p.drawLine(a, b);
                }
                if (m_snappedX)
                {
                    QPointF a = toWidget(QPointF(c.x(), Lineup::cellTop(ph.slot)));
                    QPointF b = toWidget(QPointF(c.x(), Lineup::labelBarTop(ph.slot)));
                    p.drawLine(a, b);
                }
            }
        }
    }
    else if (m_showRegions)
    {
        const auto& list = Renderer::regionList();
        for (int i = 0; i < list.size(); ++i)
        {
            const QString& key = list[i].key;
            auto it = m_regions.constFind(key);
            if (it == m_regions.constEnd()) continue;
            const RegionCfg& rc = it.value();
            QColor col = kRegionColors[i % 5];
            QRectF rr(ox + rc.x * m_zoom, oy + rc.y * m_zoom, rc.w * m_zoom, rc.h * m_zoom);
            bool sel = (key == m_selectedRegion);
            QColor fillCol = col;
            fillCol.setAlpha(sel ? 50 : 22);
            p.fillRect(rr, fillCol);
            QColor lineCol = col;
            QPen pen(lineCol, sel ? 2.6 : 1.3);
            if (!sel) pen.setStyle(Qt::DashLine);
            p.setPen(pen);
            p.setBrush(Qt::NoBrush);
            p.drawRect(rr);
            if (sel)
            {
                const QString label = list[i].label;
                QFont f = font();
                f.setPointSizeF(8.5);
                p.setFont(f);
                QFontMetricsF fm(f);
                double tw = fm.horizontalAdvance(label);
                double th = fm.height();
                QRectF lr(rr.x(), qMax(0.0, rr.y() - th - 1), tw + 8, th + 1);
                p.fillRect(lr, QColor(20, 18, 16, 230));
                p.setPen(Qt::white);
                p.drawText(lr.adjusted(4, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, label);
            }
        }
    }

    if (m_rubber && !m_lineupMode)
    {
        QRectF r = QRectF(m_startPt, m_curPt).normalized();
        QPen pen(QColor(255, 215, 0), 1.6);
        pen.setStyle(Qt::DashLine);
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(r);
    }

    QFont small = font();
    small.setPointSizeF(8.5);
    p.setFont(small);
    const QString zt = QStringLiteral("缩放 %1%").arg(qRound(m_zoom * 100));
    p.fillRect(QRectF(12, height() - 30, 96, 20), QColor(20, 18, 16, 160));
    p.setPen(Qt::white);
    p.drawText(QRectF(18, height() - 31, 100, 22), Qt::AlignLeft | Qt::AlignVCenter, zt);

    QString hint;
    QColor hintColor = QColor(255, 215, 0);
    if (m_lineupMode)
    {
        hint = m_cropMode ? QStringLiteral("裁切模式：在选中照片上拖拽选择保留区域 · Ctrl+滚轮缩放画布")
                          : QStringLiteral("照片/Logo：拖动移动 · 滚轮缩放（照片吸附木牌上边缘/槽位中线，Alt 暂停）· Ctrl+滚轮缩放画布");
        hintColor = QColor(255, 255, 255);
    }
    else if (m_regionMode)
    {
        hint = QStringLiteral("框选模式：按住左键拖拽选择区域");
    }
    if (!hint.isEmpty())
    {
        QFontMetricsF fm(small);
        double tw = fm.horizontalAdvance(hint);
        p.fillRect(QRectF(width() - tw - 28, height() - 30, tw + 18, 20), QColor(20, 18, 16, 170));
        p.setPen(hintColor);
        p.drawText(QRectF(width() - tw - 20, height() - 31, tw + 10, 22), Qt::AlignLeft | Qt::AlignVCenter, hint);
    }
}
