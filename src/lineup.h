#pragma once
#include <QImage>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizeF>
#include <QString>
#include <QVector>
#include <QHash>
#include "config.h"

// 出战表中单个选手照片的显示数据（位置/缩放/裁切为最终值）
struct LineupPhoto
{
    QString name;          // 显示名（来自当日积分表）
    QString key;           // 归一化名字，用于保存/匹配
    QString photoPath;     // 匹配到的照片文件（可能为空）
    QImage image;          // 原始照片（ARGB32，直通 alpha）
    double x = 0, y = 0;   // 显示区域左上角（1080×2191 底图像素）
    double scale = 1.0;    // 显示缩放（源图像素 → 画布像素）
    double cropX = 0, cropY = 0, cropW = 1, cropH = 1; // 源图裁切（归一化 0..1）
    bool overridden = false;
};

// 出战表渲染数据（预览背景时 photos 中只使用 name；生成时同时绘制照片）
struct LineupRenderData
{
    QString line1, line2;
    QVector<LineupPhoto> photos;
    QVector<QImage> logos; // 与 photos 等长，空 QImage 表示无 logo
};

class QPainter;

namespace Lineup
{
    constexpr int kSlots = 12; // 出战表底图自带的 12 个编号槽位

    QPointF labelCenter(int slot);                       // 编号(slot=0..11)的姓名木牌中心
    QRectF defaultPhotoRect(int slot, const QSize& src); // 默认位置：槽位居中、底边贴近木牌上方
    QSize sourceSize(const LineupPhoto& p);              // 没有图片时用 240×261 兜底
    QRectF photoRect(const LineupPhoto& p);              // 当前显示矩形（画布坐标）
    QRectF sourceRect(const LineupPhoto& p);             // 当前裁切源矩形（源图像素）
    QPointF logoTopLeft(int slot);
    QSizeF logoSize(const QSize& logoPx);                // logo 默认缩放到约 126 宽，最高 140
    QPointF metaCenter(int line);                        // line=1/2：木牌两行文字中心
    void drawPhoto(QPainter& painter, const LineupPhoto& photo);
    QHash<QString, QString> buildPhotoIndex(const QString& dir, const QString& suffix);
}
