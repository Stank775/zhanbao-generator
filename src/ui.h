#pragma once
#include <QColor>
#include <QString>
#include <QWidget>
#include <QVBoxLayout>
#include "config.h"

class QPushButton;

namespace Ui
{
inline const QColor BG(244, 238, 225);
inline const QColor CARD(255, 253, 248);
inline const QColor BORDER(224, 213, 191);
inline const QColor TEXT(43, 36, 26);
inline const QColor MUTED(138, 127, 108);
inline const QColor ACCENT(15, 118, 110);
inline const QColor ACCENT_DARK(17, 94, 89);
inline const QColor SOFT(233, 222, 200);
inline const QColor PREVIEW_BG(47, 40, 35);
inline const QColor ROW_ALT(231, 220, 198);

QString styleSheet();
void styleColorButton(QPushButton* btn, const QColor& c);
}

// 带标题与边框的卡片面板（圆角卡片 + 左侧强调条 + 标题）
class CardWidget : public QWidget
{
public:
    explicit CardWidget(const QString& title, QWidget* parent = nullptr);
    QVBoxLayout* body = nullptr;
protected:
    void paintEvent(QPaintEvent* e) override;
private:
    QString m_title;
};

// 样式示例面板
class SampleWidget : public QWidget
{
public:
    explicit SampleWidget(QWidget* parent = nullptr);
    StyleCfg style;
    QString text = QStringLiteral("示例文字");
protected:
    void paintEvent(QPaintEvent* e) override;
};
