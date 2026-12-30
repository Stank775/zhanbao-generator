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
    int slot = -1;         // 槽位 0..11
    double x = 0, y = 0;   // 显示区域左上角（1080×2191 底图像素）
    double scale = 1.0;    // 显示缩放（源图像素 → 画布像素）
    double cropX = 0, cropY = 0, cropW = 1, cropH = 1; // 源图裁切（归一化 0..1）
    bool overridden = false;
    double faceW = 0;      // 源图人脸宽度（faces.json；0 表示未检测到/无索引）
    double autoScale = 1.0; // 按人脸宽度计算的默认缩放
    QString faction;       // 门派名（用于出战表 logo 缩放覆盖与显示）
    QRectF faceSrc;        // 源图人脸矩形（检测值；无人脸数据时为估算值）
    bool faceDetected = false;
    bool stretchToBar = false; // 人物底部高于木牌时，仅拉伸人脸以下区域补齐底部空白
    int stretchSplitRow = -1;  // 源图分割行（人脸下方）
    int stretchBottomRow = -1; // 源图最后一个不透明行
    QRectF logoRect;       // 画布坐标下的 logo 可见内容矩形（已统一大小/避让人脸；空表示不画）
    bool logoAdjusted = false; // 是否因避让人脸而移动/缩小
    int opaqueTop = -1;    // 源图不透明内容首行（alpha>16）
    int opaqueBottom = -1; // 源图不透明内容末行
};

// 人脸索引项（照片目录下 faces.json 中每个选手的 w/h/x/y，均为源图像素）
struct LineupFace
{
    double x = 0, y = 0, w = 0, h = 0;
    bool isValid() const { return w > 0 && h > 0; }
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
    // 自动面部大小：统一到目标人脸宽度，缩放限制在 [kFaceMinScale, kFaceMaxScale]
    constexpr double kFaceTargetWidth = 72.0;
    constexpr double kFaceMinScale = 0.78;
    constexpr double kFaceMaxScale = 2.00;
    constexpr double kFaceCenterAboveBar = 140.0; // 脸部中心距姓名木牌上边缘的目标高度
    // 出战表门派 logo：统一可见内容面积（sqrt(w*h)）并避让人脸
    constexpr double kLogoTargetSize = 105.0;
    constexpr double kLogoFaceGap = 8.0;

    QPointF labelCenter(int slot);                       // 编号(slot=0..11)的姓名木牌中心
    double labelBarTop(int slot);                        // 该槽位姓名木牌上边缘 y（吸附目标）
    double cellTop(int slot);                            // 该槽位可用区域上边界（标题牌底/上一行木牌底）
    QRectF clipRect(int slot);                           // 该槽位照片裁剪区域（不压住标题牌/木牌/相邻列）
    QRectF defaultPhotoRect(int slot, const QSize& src, double scale = 1.0,
                            int opaqueTop = -1, int opaqueBottom = -1);
    QSize sourceSize(const LineupPhoto& p);              // 没有图片时用 240×261 兜底
    QRectF photoRect(const LineupPhoto& p);              // 当前显示矩形（画布坐标）
    QRectF sourceRect(const LineupPhoto& p);             // 当前裁切源矩形（源图像素）
    void opaqueBounds(const QImage& img, int& top, int& bottom); // 源图不透明内容上下边界
    double contentBottomY(const LineupPhoto& p);         // 当前显示内容可见底边（画布坐标，吸附用）
    double faceAutoScale(double faceW);                  // 按人脸宽度计算默认缩放
    double alignedFaceY(const LineupPhoto& p, int slot); // 统一脸部高度时的照片 y
    void applyAutoFaceHeight(LineupPhoto& p, int slot);  // 统一脸部高度，并确保人物底部贴住木牌（必要时微调缩放）
    void applyAutoCenter(LineupPhoto& p, int slot);      // 人物可见内容水平居中到 ID 名条中心
    QImage numberOverlay(const QImage& base);            // 从底图提取 1–12 数字标号，透明图层（画在照片之上）
    QHash<QString, LineupFace> loadFaces(const QString& photoDir); // 读取照片目录下 faces.json
    QPointF logoTopLeft(int slot);
    QSizeF logoSize(const QSize& logoPx);                // logo 默认缩放到约 126 宽，最高 140
    double logoRight(int slot);                          // logo 首选可见内容右边缘 x
    double logoTop(int slot);                            // logo 首选可见内容顶边 y
    QRectF opaqueRect(const QImage& img);                // 不透明内容包围盒（alpha>16）
    QRectF defaultFaceSrc(const QSize& src, int opaqueTop, int opaqueBottom); // 无人脸数据时的估算人脸框（源图像素）
    QRectF faceRect(const LineupPhoto& p);               // 当前照片可见人脸在画布中的矩形
    // 计算 logo 可见内容绘制矩形：autoUniform=true 时统一可见面积并避让人脸；manualScale 为全局/单门派缩放倍数
    QRectF layoutLogo(int slot, const QSize& logoSize, bool autoUniform, double manualScale,
                      const QRectF& face, bool& adjusted);
    QPointF metaCenter(int line);                        // line=1/2：木牌两行文字中心
    void drawPhoto(QPainter& painter, const LineupPhoto& photo);
    QHash<QString, QString> buildPhotoIndex(const QString& dir, const QString& suffix);
}
