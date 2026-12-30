#pragma once
#include <QString>
#include <QStringList>
#include <QColor>
#include <QFont>
#include "config.h"

class QPainter;

// 按 StyleCfg 绘制文字：字体、字号、加粗、斜体、下划线、颜色、描边，超宽自动缩小。
namespace TextDraw
{
    QStringList fontNames();
    QColor parseColor(const QString& hex, const QColor& def = QColor(Qt::black));
    QString colorHex(const QColor& c);
    QFont makeFont(const QString& family, bool bold, bool italic, int pixelSize);
    // anchor: "mm"=居中, "lm"=左中对齐, "rm"=右中对齐；maxWidthPx>0 时超宽自动缩小字号。
    void draw(QPainter& p, const QString& text, const StyleCfg& st, double targetX, double targetY,
              const QString& anchor, double maxWidthPx, double scalePx);
}
