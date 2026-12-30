#include "reportdata.h"
#include "xlsx.h"
#include "zberror.h"
#include <QRegularExpression>
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QDate>
#include <algorithm>
#include <cmath>

namespace
{
// 去掉所有空白（相当于 C# Regex.Replace(s, "\\s+", "")）
QString removeSpaces(const QString& s)
{
    QString out;
    out.reserve(s.size());
    for (const QChar& ch : s)
        if (!ch.isSpace()) out += ch;
    return out;
}
} // namespace

namespace ReportData
{
QString norm(const QString& s)
{
    QString t = s;
    t.remove(QChar(0xFE0F));
    t.remove(QChar(0xFE0E));
    t.remove(QChar(0x200B));
    QString out;
    out.reserve(t.size());
    for (const QChar& ch : t)
        if (!ch.isSpace()) out += ch;
    return out.toLower();
}

std::optional<double> toDouble(const QString& s)
{
    QString t = s.trimmed();
    t.remove(',');
    if (t.isEmpty()) return std::nullopt;
    bool ok = false;
    double d = t.toDouble(&ok);
    if (!ok) return std::nullopt;
    return d;
}

QString fmtNum(double d)
{
    if (std::fabs(d - std::round(d)) < 1e-9)
        return QString::number(qint64(std::llround(d)));
    QString s = QString::number(d, 'f', 4);
    if (s.contains('.'))
    {
        while (s.endsWith('0')) s.chop(1);
        if (s.endsWith('.')) s.chop(1);
    }
    return s;
}

QStringList parseRoundText(const QString& vin)
{
    QString v = vin;
    v.remove('\r');
    v = v.trimmed();
    QStringList parts = v.split('\n', Qt::SkipEmptyParts);
    for (QString& p : parts) p = p.trimmed();
    if (parts.size() >= 2) return QStringList{parts[0], parts[1]};
    if (parts.size() == 1)
    {
        static const QRegularExpression re(QStringLiteral("^(.*?)\\s*([+-]?\\d+(?:\\.\\d+)?)\\s*$"));
        QRegularExpressionMatch m = re.match(parts[0]);
        if (m.hasMatch() && !m.captured(1).trimmed().isEmpty())
            return QStringList{m.captured(1).trimmed(), m.captured(2)};
        return QStringList{parts[0], QString()};
    }
    return QStringList{QString(), QString()};
}

QVector<Player> parseDaily(const QString& xlsxPath)
{
    XlsxBook wb(xlsxPath);
    QString sheetName;
    if (wb.hasSheet(QStringLiteral("当日战报")))
        sheetName = QStringLiteral("当日战报");
    else
    {
        for (const QString& nm : wb.names())
        {
            if (nm.contains(QStringLiteral("战报"))) { sheetName = nm; break; }
        }
    }
    Worksheet ws = wb.getSheet(sheetName);
    if (ws.name.isEmpty())
        throw ZbError(QStringLiteral("找不到「当日战报」工作表"));

    int headerRow = -1;
    const int scanRows = qMin(ws.maxRow, 20);
    for (int r = 1; r <= scanRows; ++r)
    {
        QString sb;
        for (int c = 1; c <= ws.maxCol; ++c) sb += ws.get(r, c);
        QString txt = removeSpaces(sb);
        if (txt.contains(QStringLiteral("排名")) && txt.contains(QStringLiteral("总分")) &&
            txt.contains(QStringLiteral("选手")))
        {
            headerRow = r;
            break;
        }
    }
    if (headerRow < 0)
        throw ZbError(QStringLiteral("当日战报中找不到表头（排名/选手/总分）"));

    QHash<QString, int> hdr;
    for (int c = 1; c <= ws.maxCol; ++c)
    {
        QString v = removeSpaces(ws.get(headerRow, c));
        if (!v.isEmpty() && !hdr.contains(v)) hdr.insert(v, c);
    }
    int rankCol = hdr.value(QStringLiteral("排名"), 1);
    const QStringList roundNames = {QStringLiteral("第一局"), QStringLiteral("第二局"), QStringLiteral("第三局")};
    int roundCols[3];
    for (int k = 0; k < 3; ++k)
        roundCols[k] = hdr.value(roundNames[k], rankCol + 2 + k);
    int extraLabelCol = hdr.value(QStringLiteral("附加分"), roundCols[2] + 1);
    int extraDetailCol = extraLabelCol + 1;
    int totalCol = hdr.value(QStringLiteral("总分"), extraLabelCol + 3);

    int playerCol = -1, best = -1;
    for (int c = rankCol + 1; c < roundCols[0]; ++c)
    {
        int n = 0;
        for (int r = headerRow + 1; r <= ws.maxRow; ++r)
            if (!ws.get(r, c).trimmed().isEmpty()) ++n;
        if (n > best) { best = n; playerCol = c; }
    }
    if (playerCol < 0) playerCol = rankCol + 2;

    QVector<Player> players;
    int row = headerRow + 1;
    while (row <= ws.maxRow)
    {
        QString name = ws.get(row, playerCol).trimmed();
        if (!name.isEmpty())
        {
            Player p;
            p.name = name;
            for (int k = 0; k < 3; ++k)
            {
                QStringList rs = parseRoundText(ws.get(row, roundCols[k]));
                RoundInfo ri;
                ri.role = rs.value(0);
                ri.score = rs.value(1);
                p.rounds.append(ri);
            }
            for (int k = 0; k < 3; ++k)
            {
                QString lab = ws.get(row + k, extraLabelCol).trimmed();
                if (lab.isEmpty()) lab = QStringLiteral("第") + QString::number(k + 1) + QStringLiteral("局");
                QString det = ws.get(row + k, extraDetailCol).trimmed();
                p.extras.append(QStringList{lab, det});
            }
            std::optional<double> total = toDouble(ws.get(row, totalCol));
            if (!total.has_value())
            {
                double sum = 0;
                for (int k = 0; k < 3; ++k)
                {
                    auto sc = toDouble(p.rounds[k].score);
                    if (sc.has_value()) sum += sc.value();
                }
                for (int k = 0; k < 3; ++k)
                {
                    auto sub = toDouble(ws.get(row + k, totalCol + 2));
                    if (sub.has_value()) sum += sub.value();
                }
                total = sum;
            }
            p.total = total.value();
            players.append(p);
            row += 3;
        }
        else ++row;
    }

    std::stable_sort(players.begin(), players.end(),
                     [](const Player& a, const Player& b) { return a.total > b.total; });
    for (int i = 0; i < players.size(); ++i) players[i].rank = i + 1;
    return players;
}

QStringList parseDailyParticipantNames(const QString& xlsxPath)
{
    XlsxBook wb(xlsxPath);
    QString sheetName;
    if (wb.hasSheet(QStringLiteral("当日战报")))
        sheetName = QStringLiteral("当日战报");
    else
    {
        for (const QString& nm : wb.names())
        {
            if (nm.contains(QStringLiteral("战报"))) { sheetName = nm; break; }
        }
    }
    Worksheet ws = wb.getSheet(sheetName);
    if (ws.name.isEmpty())
        throw ZbError(QStringLiteral("找不到「当日战报」工作表"));

    int headerRow = -1;
    const int scanRows = qMin(ws.maxRow, 20);
    for (int r = 1; r <= scanRows; ++r)
    {
        QString sb;
        for (int c = 1; c <= ws.maxCol; ++c) sb += ws.get(r, c);
        QString txt = removeSpaces(sb);
        if (txt.contains(QStringLiteral("排名")) && txt.contains(QStringLiteral("总分")) &&
            txt.contains(QStringLiteral("选手")))
        {
            headerRow = r;
            break;
        }
    }
    if (headerRow < 0)
        throw ZbError(QStringLiteral("当日战报中找不到表头（排名/选手/总分）"));

    QHash<QString, int> hdr;
    for (int c = 1; c <= ws.maxCol; ++c)
    {
        QString v = removeSpaces(ws.get(headerRow, c));
        if (!v.isEmpty() && !hdr.contains(v)) hdr.insert(v, c);
    }
    int rankCol = hdr.value(QStringLiteral("排名"), 1);
    int firstRoundCol = hdr.value(QStringLiteral("第一局"), rankCol + 2);
    int playerCol = -1, best = -1;
    for (int c = rankCol + 1; c < firstRoundCol; ++c)
    {
        int n = 0;
        for (int r = headerRow + 1; r <= ws.maxRow; ++r)
            if (!ws.get(r, c).trimmed().isEmpty()) ++n;
        if (n > best) { best = n; playerCol = c; }
    }
    if (playerCol < 0) playerCol = rankCol + 2;

    QStringList names;
    int row = headerRow + 1;
    while (row <= ws.maxRow)
    {
        QString name = ws.get(row, playerCol).trimmed();
        if (!name.isEmpty())
        {
            // 去掉变体选择符/零宽字符，保留原始大小写
            name.remove(QChar(0xFE0F));
            name.remove(QChar(0xFE0E));
            name.remove(QChar(0x200B));
            names.append(name);
            row += 3;
        }
        else ++row;
    }
    return names;
}

QVector<FactionGroup> parseFaction(const QString& xlsxPath)
{
    XlsxBook wb(xlsxPath);
    QString sheetName;
    for (const QString& nm : wb.names())
    {
        if (nm.contains(QStringLiteral("门派积分")) && nm.contains(QStringLiteral("常规赛")))
        {
            sheetName = nm;
            break;
        }
    }
    if (sheetName.isEmpty())
    {
        for (const QString& nm : wb.names())
        {
            Worksheet t = wb.getSheet(nm);
            if (t.name.isEmpty()) continue;
            QString sb;
            for (int c = 1; c <= qMin(t.maxCol, 10); ++c) sb += t.get(1, c);
            if (sb.contains(QStringLiteral("组别")) && sb.contains(QStringLiteral("门派")))
            {
                sheetName = nm;
                break;
            }
        }
    }
    Worksheet ws = wb.getSheet(sheetName);
    if (ws.name.isEmpty())
        throw ZbError(QStringLiteral("找不到门派积分工作表"));

    const int headerRow = 1;
    int groupCol = 1;
    QVector<int> rankCols, facCols, ptsCols;
    for (int c = 1; c <= ws.maxCol; ++c)
    {
        QString v = ws.get(headerRow, c).trimmed();
        if (v == QStringLiteral("组别")) groupCol = c;
        if (v == QStringLiteral("名次")) rankCols.append(c);
        if (v == QStringLiteral("门派")) facCols.append(c);
        if (v == QStringLiteral("积分")) ptsCols.append(c);
    }
    if (rankCols.isEmpty() || facCols.isEmpty() || ptsCols.isEmpty())
        throw ZbError(QStringLiteral("门派积分表头不符合预期（组别/名次/门派/积分）"));

    QVector<FactionGroup> groups;
    int r = headerRow + 1;
    while (r <= ws.maxRow)
    {
        QString g = ws.get(r, groupCol).trimmed();
        if (!g.isEmpty())
        {
            FactionGroup grp;
            grp.label = g;
            int rr = r;
            while (rr <= ws.maxRow)
            {
                if (rr > r && !ws.get(rr, groupCol).trimmed().isEmpty()) break;
                bool any = false;
                for (int c = 1; c <= ws.maxCol; ++c)
                    if (!ws.get(rr, c).trimmed().isEmpty()) { any = true; break; }
                if (!any) break;
                QVector<FactionSide> sides(facCols.size());
                bool hasSide = false;
                for (int i = 0; i < facCols.size(); ++i)
                {
                    QString fac = ws.get(rr, facCols[i]).trimmed();
                    if (fac.isEmpty()) continue;
                    FactionSide s;
                    s.faction = fac;
                    if (i < rankCols.size()) s.rank = ws.get(rr, rankCols[i]).trimmed();
                    if (i < ptsCols.size())
                    {
                        QString pt = ws.get(rr, ptsCols[i]).trimmed();
                        auto pd = toDouble(pt);
                        s.hasPoints = pd.has_value();
                        s.points = pd.has_value() ? pd.value() : 0;
                    }
                    sides[i] = s;
                    hasSide = true;
                }
                if (hasSide) grp.rows.append(sides);
                ++rr;
            }
            if (!grp.rows.isEmpty()) groups.append(grp);
            r = rr;
        }
        else ++r;
    }
    return groups;
}

QHash<QString, RosterEntry> loadRoster(const QString& xlsxPath)
{
    QHash<QString, RosterEntry> map;
    XlsxBook wb(xlsxPath);
    QString sheetName = wb.hasSheet(QStringLiteral("选手名单")) ? QStringLiteral("选手名单") : QString();
    Worksheet ws = wb.getSheet(sheetName);
    if (ws.name.isEmpty()) return map;
    static const QSet<QString> headers = {
        QStringLiteral("选手"), QStringLiteral("选手名"), QStringLiteral("姓名"), QStringLiteral("名字")};
    for (int r = 1; r <= ws.maxRow; ++r)
    {
        QString id = ws.get(r, 1).trimmed();
        QString name = ws.get(r, 2).trimmed();
        QString fac = ws.get(r, 3).trimmed();
        if (name.isEmpty() || fac.isEmpty()) continue;
        if (headers.contains(name)) continue;
        RosterEntry e;
        e.id = id; e.name = name; e.faction = fac;
        QString key = norm(name);
        if (!map.contains(key)) map.insert(key, e);
    }
    return map;
}

QHash<QString, RosterEntry> loadRosterById(const QString& xlsxPath)
{
    QHash<QString, RosterEntry> map;
    XlsxBook wb(xlsxPath);
    QString sheetName = wb.hasSheet(QStringLiteral("选手名单")) ? QStringLiteral("选手名单") : QString();
    Worksheet ws = wb.getSheet(sheetName);
    if (ws.name.isEmpty()) return map;
    static const QSet<QString> headers = {
        QStringLiteral("选手"), QStringLiteral("选手名"), QStringLiteral("姓名"), QStringLiteral("名字")};
    for (int r = 1; r <= ws.maxRow; ++r)
    {
        QString id = ws.get(r, 1).trimmed();
        QString name = ws.get(r, 2).trimmed();
        QString fac = ws.get(r, 3).trimmed();
        if (id.isEmpty() || name.isEmpty() || fac.isEmpty()) continue;
        if (headers.contains(name)) continue;
        RosterEntry e;
        e.id = id; e.name = name; e.faction = fac;
        const QString key = norm(id);
        if (!key.isEmpty() && !map.contains(key)) map.insert(key, e);
    }
    return map;
}

QHash<QString, QString> buildLogoIndex(const QString& logoDir)
{
    QHash<QString, QString> idx;
    QDir d(logoDir);
    if (!d.exists()) return idx;
    QFileInfoList files = d.entryInfoList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& fi : files)
    {
        QString ext = fi.suffix().toLower();
        if (ext != "png" && ext != "jpg" && ext != "jpeg" && ext != "webp" && ext != "bmp") continue;
        QString key = norm(fi.completeBaseName());
        if (!idx.contains(key)) idx.insert(key, fi.absoluteFilePath());
    }
    return idx;
}

QStringList logoFactionNames(const QString& logoDir)
{
    QStringList names;
    QDir d(logoDir);
    if (!d.exists()) return names;
    QFileInfoList files = d.entryInfoList(QDir::Files | QDir::Hidden | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& fi : files)
    {
        QString ext = fi.suffix().toLower();
        if (ext != "png" && ext != "jpg" && ext != "jpeg" && ext != "webp" && ext != "bmp") continue;
        names.append(fi.completeBaseName());
    }
    names.sort(Qt::CaseInsensitive);
    return names;
}

QString dateKey(const QString& text)
{
    const QString s = text.trimmed();
    if (s.isEmpty()) return QString();
    bool ok = false;
    const double num = s.toDouble(&ok);
    if (ok && num > 20000.0 && num < 80000.0)
    {
        const QDate d = QDate(1899, 12, 30).addDays(int(std::llround(num)));
        if (d.isValid()) return QStringLiteral("%1-%2").arg(d.month()).arg(d.day());
    }
    static const QRegularExpression reCn(QStringLiteral("(\\d{1,2})\\s*月\\s*(\\d{1,2})"));
    QRegularExpressionMatch m = reCn.match(s);
    if (m.hasMatch()) return QStringLiteral("%1-%2").arg(m.captured(1).toInt()).arg(m.captured(2).toInt());
    static const QRegularExpression reFull(QStringLiteral("(\\d{4})\\s*[-/.年]\\s*(\\d{1,2})\\s*[-/.月]\\s*(\\d{1,2})"));
    m = reFull.match(s);
    if (m.hasMatch()) return QStringLiteral("%1-%2").arg(m.captured(2).toInt()).arg(m.captured(3).toInt());
    static const QRegularExpression reMd(QStringLiteral("(\\d{1,2})\\s*[-/.]\\s*(\\d{1,2})"));
    m = reMd.match(s);
    if (m.hasMatch()) return QStringLiteral("%1-%2").arg(m.captured(1).toInt()).arg(m.captured(2).toInt());
    return QString();
}

QVector<LineupRow> parseLineupXlsx(const QString& xlsxPath, const QString& dateText, bool* foundDate)
{
    if (foundDate) *foundDate = false;
    XlsxBook wb(xlsxPath);
    QString sheetName;
    for (const QString& nm : wb.names())
        if (nm.contains(QStringLiteral("出战"))) { sheetName = nm; break; }
    if (sheetName.isEmpty() && !wb.names().isEmpty()) sheetName = wb.names().first();
    Worksheet ws = wb.getSheet(sheetName);
    if (ws.name.isEmpty()) throw ZbError(QStringLiteral("出战表.xlsx 中找不到可读取的工作表"));
    int headerRow = -1, colDate = -1, colId = -1, colName = -1, colOrder = -1, colFaction = -1;
    const int scanRows = qMin(ws.maxRow, 30);
    for (int r = 1; r <= scanRows; ++r)
    {
        int d = -1, i = -1, n = -1, o = -1, f = -1;
        for (int c = 1; c <= ws.maxCol; ++c)
        {
            const QString v = removeSpaces(ws.get(r, c));
            if (v.isEmpty()) continue;
            if (d < 0 && v.contains(QStringLiteral("日期"))) d = c;
            if (i < 0 && (v.contains(QStringLiteral("ID"), Qt::CaseInsensitive) || v.contains(QStringLiteral("选手编号")))) i = c;
            if (n < 0 && !v.contains(QStringLiteral("ID"), Qt::CaseInsensitive) &&
                (v.contains(QStringLiteral("选手")) || v.contains(QStringLiteral("姓名")) || v.contains(QStringLiteral("名字")))) n = c;
            if (o < 0 && (v.contains(QStringLiteral("序号")) || v.contains(QStringLiteral("顺位")) || v.contains(QStringLiteral("上场顺序")) ||
                          (v.contains(QStringLiteral("编号")) && !v.contains(QStringLiteral("选手")) && !v.contains(QStringLiteral("ID"), Qt::CaseInsensitive)))) o = c;
            if (f < 0 && (v.contains(QStringLiteral("门派")) || v.contains(QStringLiteral("战队")))) f = c;
        }
        if (d > 0 && (i > 0 || n > 0))
        {
            headerRow = r; colDate = d; colId = i; colName = n; colOrder = o; colFaction = f;
            break;
        }
    }
    if (headerRow < 0)
        throw ZbError(QStringLiteral("出战表.xlsx 的表头需要包含「日期」和「选手ID」（或「选手」；可选：序号、门派）"));
    QString target = dateKey(dateText);
    QString currentDate;
    QVector<LineupRow> rows;
    QVector<LineupRow> allRows;
    QSet<QString> dates;
    for (int r = headerRow + 1; r <= ws.maxRow; ++r)
    {
        const QString dcell = ws.get(r, colDate).trimmed();
        if (!dcell.isEmpty()) { currentDate = dateKey(dcell); if (target.isEmpty() && !currentDate.isEmpty()) target = currentDate; }
        QString id = colId > 0 ? ws.get(r, colId).trimmed() : QString();
        QString name = colName > 0 ? ws.get(r, colName).trimmed() : QString();
        if ((id.isEmpty() && name.isEmpty()) || currentDate.isEmpty()) continue;
        id.remove(QChar(0xFE0F)); id.remove(QChar(0xFE0E)); id.remove(QChar(0x200B));
        name.remove(QChar(0xFE0F)); name.remove(QChar(0xFE0E)); name.remove(QChar(0x200B));
        LineupRow row;
        row.id = id;
        row.name = name;
        row.order = colOrder > 0 ? ws.get(r, colOrder).trimmed().toInt() : 0;
        row.faction = colFaction > 0 ? ws.get(r, colFaction).trimmed() : QString();
        allRows.append(row);
        dates.insert(currentDate);
        if (currentDate == target)
        {
            rows.append(row);
            if (foundDate) *foundDate = true;
        }
    }
    // 导入表只有一天名单时，即使日期与「内容」页不同也以导入表为准；
    // 多日期表仍优先匹配当前日期，匹配不到才由调用方回退到当日积分表。
    if (rows.isEmpty() && dates.size() == 1) rows = allRows;
    bool allOrder = !rows.isEmpty();
    for (const LineupRow& r : rows) if (r.order <= 0) { allOrder = false; break; }
    if (allOrder)
        std::stable_sort(rows.begin(), rows.end(), [](const LineupRow& a, const LineupRow& b) { return a.order < b.order; });
    return rows;
}
} // namespace ReportData
