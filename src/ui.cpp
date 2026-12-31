#include "ui.h"
#include "textdraw.h"
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QFont>
#include <QLinearGradient>

namespace Ui
{
QString styleSheet()
{
    return QStringLiteral(R"QSS(
QWidget { color: #2B241A; }
QMainWindow, QDialog { background: #F3EEE5; }
QLabel { background: transparent; }
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
    background: #FFFEFB; border: 1px solid #DED2BC; border-radius: 8px;
    padding: 5px 8px; color: #2B241A; selection-background-color: #0F766E;
    selection-color: #FFFFFF;
}
QLineEdit:hover, QSpinBox:hover, QDoubleSpinBox:hover, QComboBox:hover { border-color: #C9B99D; }
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus { border: 1px solid #0F766E; background: #FFFFFF; }
QLineEdit:disabled, QSpinBox:disabled { background: #F4EFE6; color: #A79B86; border-color: #E5DBCA; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background: #FFFEFB; border: 1px solid #DED2BC; outline: 0; padding: 3px;
    selection-background-color: #0F766E; selection-color: #FFFFFF;
}
QPushButton {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #F3EADA, stop:1 #E7DBC4);
    color: #4A3F2E; border: 1px solid #D8C7AB; border-radius: 8px;
    padding: 6px 13px;
}
QPushButton:hover { background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #FAF4E8, stop:1 #EEE2CD); border-color: #C9B28E; }
QPushButton:pressed { background: #DCCDB4; }
QPushButton[primary="true"] {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #149B8F, stop:1 #0B665E);
    color: #FFFFFF; font-weight: bold; border: 1px solid #0A5B54; padding: 7px 17px;
}
QPushButton[primary="true"]:hover { background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #19AEA1, stop:1 #0F766E); }
QPushButton[primary="true"]:pressed { background: #0A544E; }
QPushButton:disabled { color: #A79B86; background: #EFE8DA; border-color: #E2D8C6; }
QCheckBox, QRadioButton { color: #2B241A; spacing: 7px; background: transparent; }
QTabWidget::pane { border: none; background: transparent; }
QTabBar::tab {
    background: transparent; color: #6B5D48; padding: 9px 13px; margin-right: 3px;
    border: 1px solid transparent; border-radius: 9px; min-width: 58px;
    font-weight: bold;
}
QTabBar::tab:selected {
    background: #FFFDF8; color: #0F625C; border: 1px solid #E4D7C0;
    border-bottom: 2px solid #0F766E;
}
QTabBar::tab:hover:!selected { background: rgba(255,253,248,130); color: #0F625C; }
QTabWidget#mainTabs QTabBar::tab {
    padding: 11px 12px; margin-right: 5px; min-width: 100px;
    border-radius: 10px; font-size: 10pt;
}
QTabWidget#mainTabs QTabBar::tab:selected {
    background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #159F92, stop:1 #0B6A62);
    color: #FFFFFF; border: 1px solid #0A5B54; border-bottom: 2px solid #093F3A;
}
QTabWidget#mainTabs QTabBar::tab:hover:!selected { background: rgba(15,118,110,22); color: #0F625C; }
QTabWidget#settingsTabs::pane { border-top: 1px solid #E4D7C0; background: transparent; }
QTabWidget#settingsTabs QTabBar::tab { padding: 8px 15px; min-width: 68px; }
QLabel#previewModeChip {
    background: #E7F5F2; color: #0F625C; border: 1px solid #B6DED8;
    border-radius: 12px; padding: 3px 11px; font-weight: bold;
}
QLabel#factionTitleReadout {
    background: #F7F1E6; color: #2B241A; border: 1px solid #E0D5BF;
    border-radius: 10px; padding: 12px 14px; font-size: 11pt; font-weight: bold;
}
QScrollArea { border: none; background: transparent; }
QScrollArea > QWidget > QWidget { background: transparent; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: #CDBDA0; border-radius: 5px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #B8A685; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 0; }
QScrollBar::handle:horizontal { background: #CDBDA0; border-radius: 5px; min-width: 30px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }
QToolTip { background: #FFFDF8; color: #2B241A; border: 1px solid #DED2BC; padding: 4px; }
QTreeWidget, QListWidget { background: #FFFFFF; border: 1px solid #E0D5BF; outline: 0; }
QHeaderView::section {
    background: #F3EDE1; color: #4A3F2E; border: none; border-right: 1px solid #E0D5BF;
    border-bottom: 1px solid #E0D5BF; padding: 5px 8px; font-weight: bold;
}
QTreeWidget::item, QListWidget::item { padding: 4px 2px; }
QTreeWidget::item:selected, QListWidget::item:selected { background: #0F766E; color: #FFFFFF; }
)QSS");
}

void styleColorButton(QPushButton* btn, const QColor& c)
{
    int lum = int(0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue());
    QString fg = lum > 150 ? QStringLiteral("#000000") : QStringLiteral("#FFFFFF");
    btn->setText(TextDraw::colorHex(c));
    btn->setStyleSheet(QStringLiteral(
        "QPushButton { background: %1; color: %2; border: 1px solid #B9A98C; border-radius: 6px; padding: 4px 8px; }"
        "QPushButton:hover { border: 1px solid #0F766E; }")
        .arg(c.name(), fg));
}
} // namespace Ui

CardWidget::CardWidget(const QString& title, QWidget* parent) : QWidget(parent), m_title(title)
{
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    body = new QVBoxLayout(this);
    body->setContentsMargins(14, 38, 14, 12);
    body->setSpacing(8);
}

void CardWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    QRectF r(0.5, 0.5, width() - 1.0, height() - 1.0);
    QPainterPath path;
    path.addRoundedRect(r, 11, 11);
    QLinearGradient g(0, 0, 0, height());
    g.setColorAt(0, QColor(255, 253, 249));
    g.setColorAt(1, QColor(252, 248, 240));
    p.fillPath(path, g);
    p.setPen(QPen(Ui::BORDER, 1.0));
    p.drawPath(path);
    QLinearGradient bar(0, 12, 0, 30);
    bar.setColorAt(0, QColor(20, 155, 143));
    bar.setColorAt(1, QColor(11, 102, 94));
    QPainterPath barPath;
    barPath.addRoundedRect(QRectF(14, 13, 4, 17), 2, 2);
    p.fillPath(barPath, bar);
    QFont f(QStringLiteral("Microsoft YaHei UI"));
    f.setPointSizeF(10);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Ui::ACCENT_DARK);
    p.drawText(QRectF(25, 9, width() - 38, 25), Qt::AlignLeft | Qt::AlignVCenter, m_title);
    p.setPen(QPen(QColor(43, 36, 26, 16), 1.0));
    p.drawLine(QPointF(16, 36), QPointF(width() - 16, 36));
}

SampleWidget::SampleWidget(QWidget* parent) : QWidget(parent)
{
    setMinimumHeight(70);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
}

void SampleWidget::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    QColor c = TextDraw::parseColor(style.color, QColor(Qt::black));
    double lum = 0.299 * c.red() + 0.587 * c.green() + 0.114 * c.blue();
    QColor bg = lum > 150 ? QColor(46, 39, 34) : QColor(243, 234, 218);
    p.fillRect(rect(), bg);
    try
    {
        TextDraw::draw(p, text, style, width() / 2.0, height() / 2.0, QStringLiteral("mm"), width() - 24.0, 1.0);
    }
    catch (...) {}
}
