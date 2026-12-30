#pragma once
#include <QWidget>
#include <QImage>
#include <QMap>
#include <QPointF>
#include "config.h"

// 预览画布：Ctrl+滚轮缩放、拖动平移、鼠标框选区域、区域叠加显示。
class PreviewWidget : public QWidget
{
    Q_OBJECT
public:
    explicit PreviewWidget(QWidget* parent = nullptr);

    void setImage(const QImage& img, double zoom, double panx, double pany);
    void clearImage();
    void fitToWindow();
    void zoomBy(double factor, const QPointF& around);

    bool hasImage() const { return !m_image.isNull(); }
    double zoom() const { return m_zoom; }
    double panX() const { return m_panX; }
    double panY() const { return m_panY; }

    void setRegionMode(bool on);
    bool regionMode() const { return m_regionMode; }
    void setShowRegions(bool on);
    void setRegions(const QMap<QString, RegionCfg>& regions);
    void setSelectedRegion(const QString& key);

signals:
    void viewChanged();
    void regionRectSelected(const QRectF& rect);

protected:
    void paintEvent(QPaintEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;
    void mousePressEvent(QMouseEvent* e) override;
    void mouseMoveEvent(QMouseEvent* e) override;
    void mouseReleaseEvent(QMouseEvent* e) override;
    void wheelEvent(QWheelEvent* e) override;

private:
    double offX() const;
    double offY() const;

    QImage m_image;
    double m_zoom = 0, m_panX = 0, m_panY = 0;
    bool m_userAdjusted = false;
    bool m_regionMode = false;
    bool m_showRegions = true;
    bool m_panning = false;
    bool m_rubber = false;
    QPointF m_startPt, m_curPt, m_lastPan;
    QMap<QString, RegionCfg> m_regions;
    QString m_selectedRegion;
};
