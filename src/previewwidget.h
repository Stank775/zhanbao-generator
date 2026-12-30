#pragma once
#include <QWidget>
#include <QImage>
#include <QMap>
#include <QPointF>
#include <QVector>
#include "config.h"
#include "lineup.h"

// 预览画布：Ctrl+滚轮缩放、拖动平移、鼠标框选区域、区域叠加显示；
// 出战表模式下还支持选中/拖动/滚轮缩放/裁切单个选手照片。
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

    // ---- 出战表照片编辑 ----
    void setLineupMode(bool on);
    bool lineupMode() const { return m_lineupMode; }
    void setLineupCropMode(bool on);
    bool lineupCropMode() const { return m_cropMode; }
    void setLineupPhotos(const QVector<LineupPhoto>& photos);
    void setLineupLogos(const QVector<QImage>& logos);
    void setLineupNumbers(const QImage& overlay);
    void setSelectedPhoto(int index);
    int selectedPhoto() const { return m_selectedPhoto; }
    void setSelectedLogo(int index);
    int selectedLogo() const { return m_selectedLogo; }

signals:
    void viewChanged();
    void regionRectSelected(const QRectF& rect);
    void lineupPhotoSelected(int index);
    void lineupPhotoChanged(int index, double x, double y, double scale,
                            double cropX, double cropY, double cropW, double cropH);
    void lineupLogoSelected(int index);
    void lineupLogoChanged(int index, double x, double y, double scale);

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
    QPointF toImage(const QPointF& widgetPos) const;
    QPointF toWidget(const QPointF& imagePos) const;
    int photoAt(const QPointF& widgetPos) const;
    int logoAt(const QPointF& widgetPos) const;
    void updateCursor();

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

    // 出战表
    bool m_lineupMode = false;
    bool m_cropMode = false;
    QVector<LineupPhoto> m_photos;
    QVector<QImage> m_logos;   // 与 m_photos 等长的可见内容 logo（裁剪透明边后）
    QImage m_numbers;          // 数字标号透明覆盖层（画在照片/logo 之上）
    int m_selectedPhoto = -1;
    int m_selectedLogo = -1;
    int m_dragPhoto = -1;
    int m_dragLogo = -1;
    bool m_cropDrag = false;
    bool m_snappedX = false;   // 拖动时水平吸附槽位中线
    bool m_snappedY = false;   // 拖动时垂直吸附姓名木牌上边缘
    QPointF m_dragStartImg;
    QPointF m_photoStart;
    QPointF m_logoDragStartImg;
    QRectF m_logoStartRect;
    QPointF m_cropStartImg, m_cropCurImg;
};
