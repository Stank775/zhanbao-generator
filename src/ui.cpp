#include "ui.h"
#include "textdraw.h"
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QFont>

namespace Ui
{
QString styleSheet()
{
    return QStringLiteral(R"QSS(
QWidget { color: #2B241A; }
QMainWindow, QDialog { background: #F4EEE1; }
QLabel { background: transparent; }
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox {
    background: #FFFFFF; border: 1px solid #E0D5BF; border-radius: 6px;
    padding: 4px 7px; color: #2B241A; selection-background-color: #0F766E;
    selection-color: #FFFFFF;
}
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus, QComboBox:focus { border: 1px solid #0F766E; }
QLineEdit:disabled, QSpinBox:disabled { background: #F3EFE6; color: #A79B86; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background: #FFFFFF; border: 1px solid #E0D5BF; outline: 0;
    selection-background-color: #0F766E; selection-color: #FFFFFF;
}
QPushButton {
    background: #E9DEC8; color: #4A3F2E; border: none; border-radius: 6px;
    padding: 5px 12px;
}
QPushButton:hover { background: #DFD2B8; }
QPushButton:pressed { background: #D2C3A5; }
QPushButton[primary="true"] { background: #0F766E; color: #FFFFFF; font-weight: bold; }
QPushButton[primary="true"]:hover { background: #115E59; }
QPushButton[primary="true"]:pressed { background: #0B4F49; }
QPushButton:disabled { color: #A79B86; background: #EFE8DA; }
QCheckBox, QRadioButton { color: #2B241A; spacing: 6px; background: transparent; }
QTabWidget::pane { border: none; background: transparent; }
QTabBar::tab {
    background: #E7DCC6; color: #5C5140; padding: 8px 16px; margin-right: 2px;
    border-top-left-radius: 8px; border-top-right-radius: 8px; min-width: 80px;
    font-weight: bold;
}
QTabBar::tab:selected { background: #FFFDF8; color: #115E59; border-bottom: 3px solid #0F766E; }
QTabBar::tab:hover:!selected { background: #EDE4D2; }
QScrollArea { border: none; background: transparent; }
QScrollArea > QWidget > QWidget { background: transparent; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: #D5C7AC; border-radius: 5px; min-height: 30px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: transparent; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 0; }
QScrollBar::handle:horizontal { background: #D5C7AC; border-radius: 5px; min-width: 30px; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: transparent; }
QToolTip { background: #FFFDF8; color: #2B241A; border: 1px solid #E0D5BF; }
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
    path.addRoundedRect(r, 8, 8);
    p.fillPath(path, Ui::CARD);
    p.setPen(QPen(Ui::BORDER, 1.0));
    p.drawPath(path);
    p.fillRect(QRectF(12, 13, 4, 16), Ui::ACCENT);
    QFont f(QStringLiteral("Microsoft YaHei UI"));
    f.setPointSizeF(9.5);
    f.setBold(true);
    p.setFont(f);
    p.setPen(Ui::ACCENT_DARK);
    p.drawText(QRectF(22, 9, width() - 34, 24), Qt::AlignLeft | Qt::AlignVCenter, m_title);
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
