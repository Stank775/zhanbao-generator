#include "textdraw.h"
#include <QPainter>
#include <QPainterPath>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QSet>
#include <algorithm>

namespace TextDraw
{
QStringList fontNames()
{
    QStringList names = QFontDatabase::families();
    const QStringList pri = {QStringLiteral("Microsoft YaHei"), QStringLiteral("Microsoft YaHei UI"),
                             QStringLiteral("SimHei"), QStringLiteral("SimSun"), QStringLiteral("KaiTi"),
                             QStringLiteral("FangSong"), QStringLiteral("DengXian"),
                             QStringLiteral("Microsoft JhengHei"), QStringLiteral("NSimSun"),
                             QStringLiteral("Yu Gothic"), QStringLiteral("Arial"),
                             QStringLiteral("Times New Roman")};
    auto prio = [&pri](const QString& s) { int i = pri.indexOf(s); return i < 0 ? 999 : i; };
    std::stable_sort(names.begin(), names.end(), [&](const QString& a, const QString& b) {
        int ia = prio(a), ib = prio(b);
        if (ia != ib) return ia < ib;
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    if (names.isEmpty()) names.append(QStringLiteral("Microsoft YaHei"));
    return names;
}

QColor parseColor(const QString& hexIn, const QColor& def)
{
    QString hex = hexIn.trimmed();
    if (hex.startsWith('#')) hex.remove(0, 1);
    bool ok = false;
    auto h2 = [&](int pos) { return hex.mid(pos, 2).toInt(&ok, 16); };
    if (hex.size() == 6)
    {
        int r = h2(0), g = h2(2), b = h2(4);
        if (ok) return QColor(r, g, b);
    }
    else if (hex.size() == 8)
    {
        int a = h2(0), r = h2(2), g = h2(4), b = h2(6);
        if (ok) return QColor(r, g, b, a);
    }
    return def;
}

QString colorHex(const QColor& c)
{
    return QStringLiteral("#%1%2%3")
        .arg(c.red(), 2, 16, QLatin1Char('0'))
        .arg(c.green(), 2, 16, QLatin1Char('0'))
        .arg(c.blue(), 2, 16, QLatin1Char('0'))
        .toUpper();
}

QFont makeFont(const QString& family, bool bold, bool italic, int pixelSize)
{
    QFont f(family.isEmpty() ? QStringLiteral("Microsoft YaHei") : family);
    f.setPixelSize(qMax(1, pixelSize));
    f.setBold(bold);
    f.setItalic(italic);
    f.setUnderline(false);
    f.setHintingPreference(QFont::PreferNoHinting);
    f.setKerning(true);
    return f;
}

void draw(QPainter& p, const QString& textIn, const StyleCfg& st, double targetX, double targetY,
          const QString& anchor, double maxWidthPx, double scalePx)
{
    const QString text = textIn.trimmed();
    if (text.isEmpty()) return;

    int em = qMax(6, int(std::lround(st.size * scalePx)));
    QPainterPath path;
    QRectF b;
    for (;;)
    {
        QFont f = makeFont(st.font, st.bold, st.italic, em);
        path = QPainterPath();
        path.addText(QPointF(0.0, 0.0), f, text);
        b = path.boundingRect();
        if (maxWidthPx <= 0.0 || b.width() <= maxWidthPx || em <= 6) break;
        em -= 1;
    }
    if (path.isEmpty()) return; // 全空白或字体无字形

    double dx, dy;
    if (anchor == QLatin1String("lm"))
    {
        dx = targetX - b.left();
        dy = targetY - (b.top() + b.height() / 2.0);
    }
    else if (anchor == QLatin1String("rm"))
    {
        dx = targetX - b.right();
        dy = targetY - (b.top() + b.height() / 2.0);
    }
    else
    {
        dx = targetX - (b.left() + b.width() / 2.0);
        dy = targetY - (b.top() + b.height() / 2.0);
    }
    path.translate(dx, dy);

    const QColor fill = parseColor(st.color, QColor(Qt::black));
    const QColor sc = parseColor(st.stroke_color, QColor(Qt::black));
    const double sw = st.stroke_width * scalePx;

    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    if (sw > 0.05)
    {
        QPen sp(sc, sw, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        p.strokePath(path, sp);
    }
    p.fillPath(path, QBrush(fill));
    if (st.underline)
    {
        double uy = b.bottom() + dy + em * 0.10;
        QPen up(fill, qMax(1.0, em * 0.07), Qt::SolidLine, Qt::FlatCap);
        p.setPen(up);
        p.drawLine(QPointF(b.left() + dx, uy), QPointF(b.right() + dx, uy));
    }
    p.restore();
}
} // namespace TextDraw
