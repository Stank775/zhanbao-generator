#include "previewwidget.h"
#include "renderer.h"
#include <QPainter>
#include <QMouseEvent>
#include <QWheelEvent>
#include <QFontMetricsF>
#include <QtMath>
#include <algorithm>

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
    m_zoom = 0;
    m_panX = m_panY = 0;
    m_userAdjusted = false;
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
    setCursor(on ? Qt::CrossCursor : Qt::OpenHandCursor);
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
        setCursor(m_regionMode ? Qt::CrossCursor : Qt::OpenHandCursor);
        emit viewChanged();
        e->accept();
    }
    else QWidget::mouseReleaseEvent(e);
}

void PreviewWidget::wheelEvent(QWheelEvent* e)
{
    if ((e->modifiers() & Qt::ControlModifier) && !m_image.isNull())
    {
        double factor = std::pow(1.15, e->angleDelta().y() / 120.0);
        zoomBy(factor, e->position());
        e->accept();
    }
    else e->ignore();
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

    if (m_showRegions)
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

    if (m_rubber)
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

    if (m_regionMode)
    {
        const QString hint = QStringLiteral("框选模式：按住左键拖拽选择区域");
        QFontMetricsF fm(small);
        double tw = fm.horizontalAdvance(hint);
        p.fillRect(QRectF(width() - tw - 28, height() - 30, tw + 18, 20), QColor(20, 18, 16, 170));
        p.setPen(QColor(255, 215, 0));
        p.drawText(QRectF(width() - tw - 20, height() - 31, tw + 10, 22), Qt::AlignLeft | Qt::AlignVCenter, hint);
    }
}
