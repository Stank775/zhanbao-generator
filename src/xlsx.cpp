#include "xlsx.h"
#include "zberror.h"
#include <QFile>
#include <zlib.h>
#include <QXmlStreamReader>
#include <QXmlStreamAttribute>
#include <cstring>

namespace
{
quint16 rd16(const char* p)
{
    return quint16(quint8(p[0])) | (quint16(quint8(p[1])) << 8);
}

quint32 rd32(const char* p)
{
    return quint32(quint8(p[0])) | (quint32(quint8(p[1])) << 8) |
           (quint32(quint8(p[2])) << 16) | (quint32(quint8(p[3])) << 24);
}

QByteArray inflateRaw(const QByteArray& src, quint32 expected)
{
    if (src.isEmpty()) return QByteArray();
    z_stream zs;
    std::memset(&zs, 0, sizeof(zs));
    if (inflateInit2(&zs, -MAX_WBITS) != Z_OK)
        throw ZbError(QStringLiteral("Excel 解压初始化失败"));
    QByteArray out;
    qsizetype initial = expected > 0 ? qsizetype(expected) : qsizetype(4096);
    out.resize(initial);
    zs.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(src.constData()));
    zs.avail_in = uInt(src.size());
    zs.next_out = reinterpret_cast<Bytef*>(out.data());
    zs.avail_out = uInt(out.size());
    int ret = Z_OK;
    for (;;)
    {
        ret = inflate(&zs, Z_NO_FLUSH);
        if (ret == Z_STREAM_END) break;
        if (ret != Z_OK)
        {
            inflateEnd(&zs);
            throw ZbError(QStringLiteral("Excel 数据解压失败"));
        }
        if (zs.avail_out == 0)
        {
            qsizetype old = out.size();
            out.resize(old * 2 + 4096);
            zs.next_out = reinterpret_cast<Bytef*>(out.data() + old);
            zs.avail_out = uInt(out.size() - old);
        }
    }
    qsizetype total = qsizetype(zs.total_out);
    inflateEnd(&zs);
    out.resize(total);
    return out;
}

bool attrLocalIs(const QXmlStreamAttribute& a, const char* local, const char* qualified)
{
    return a.name() == QLatin1String(local) || a.qualifiedName() == QLatin1String(qualified);
}
} // namespace

void Worksheet::set(int row, int col, const QString& val)
{
    m_cells[row][col] = val;
    if (row > maxRow) maxRow = row;
    if (col > maxCol) maxCol = col;
}

QString Worksheet::get(int row, int col) const
{
    auto it = m_cells.constFind(row);
    if (it == m_cells.constEnd()) return QString();
    auto jt = it.value().constFind(col);
    if (jt == it.value().constEnd()) return QString();
    return jt.value();
}

XlsxBook::XlsxBook(const QString& path) : m_path(path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        throw ZbError(QStringLiteral("无法打开 Excel 文件：") + path);
    qint64 fileSize = f.size();
    if (fileSize < 22)
        throw ZbError(QStringLiteral("不是有效的 xlsx 文件：") + path);

    // 找到中央目录结束记录（EOCD），从文件末尾向前扫描
    qint64 scanStart = qMax<qint64>(0, fileSize - 22 - 65535);
    f.seek(scanStart);
    QByteArray tail = f.read(fileSize - scanStart);
    qint64 eocd = -1;
    for (qint64 i = tail.size() - 22; i >= 0; --i)
    {
        if (rd32(tail.constData() + i) == 0x06054b50u) { eocd = i; break; }
    }
    if (eocd < 0)
        throw ZbError(QStringLiteral("无法读取 Excel 文件（缺少 ZIP 目录）：") + path);

    quint16 entryCount = rd16(tail.constData() + eocd + 10);
    quint32 cdSize = rd32(tail.constData() + eocd + 12);
    quint32 cdOffset = rd32(tail.constData() + eocd + 16);
    if (entryCount == 0xFFFF || cdOffset == 0xFFFFFFFFu)
        throw ZbError(QStringLiteral("暂不支持 ZIP64 格式的 Excel 文件：") + path);

    f.seek(cdOffset);
    QByteArray cd = f.read(cdSize);
    if (cd.size() != qsizetype(cdSize))
        throw ZbError(QStringLiteral("Excel 文件已损坏（ZIP 目录不完整）"));

    qint64 idx = 0;
    while (idx + 46 <= cd.size())
    {
        const char* p = cd.constData() + idx;
        if (rd32(p) != 0x02014b50u) break;
        ZipEntry e;
        e.method = rd16(p + 10);
        e.compSize = rd32(p + 20);
        e.uncompSize = rd32(p + 24);
        quint16 nameLen = rd16(p + 28);
        quint16 extraLen = rd16(p + 30);
        quint16 commentLen = rd16(p + 32);
        e.localOffset = rd32(p + 42);
        if (idx + 46 + nameLen > cd.size()) break;
        QString name = QString::fromUtf8(cd.constData() + idx + 46, nameLen);
        m_entries.insert(name, e);
        idx += 46 + nameLen + extraLen + commentLen;
    }
    f.close();

    loadShared();
    loadSheets();
}

QByteArray XlsxBook::readEntry(const QString& name) const
{
    auto it = m_entries.constFind(name);
    if (it == m_entries.constEnd()) return QByteArray();
    const ZipEntry& e = it.value();
    QFile f(m_path);
    if (!f.open(QIODevice::ReadOnly))
        throw ZbError(QStringLiteral("无法打开 Excel 文件：") + m_path);
    if (!f.seek(e.localOffset))
        throw ZbError(QStringLiteral("Excel 文件已损坏（条目偏移错误）"));
    QByteArray lh = f.read(30);
    if (lh.size() < 30 || rd32(lh.constData()) != 0x04034b50u)
        throw ZbError(QStringLiteral("Excel 文件已损坏（本地文件头错误）"));
    quint16 nameLen = rd16(lh.constData() + 26);
    quint16 extraLen = rd16(lh.constData() + 28);
    if (!f.seek(e.localOffset + 30 + nameLen + extraLen))
        throw ZbError(QStringLiteral("Excel 文件已损坏（数据偏移错误）"));
    QByteArray comp = f.read(e.compSize);
    if (comp.size() != qsizetype(e.compSize))
        throw ZbError(QStringLiteral("Excel 文件已损坏（数据不完整）"));
    if (e.method == 0) return comp;
    if (e.method == 8) return inflateRaw(comp, e.uncompSize);
    throw ZbError(QStringLiteral("不支持的 ZIP 压缩方式"));
}

void XlsxBook::loadShared()
{
    m_shared.clear();
    QByteArray data = readEntry(QStringLiteral("xl/sharedStrings.xml"));
    if (data.isEmpty()) return;
    QXmlStreamReader xr(data);
    while (!xr.atEnd())
    {
        QXmlStreamReader::TokenType tok = xr.readNext();
        if (tok == QXmlStreamReader::StartElement && xr.name() == QLatin1String("si"))
        {
            QString sb;
            while (!xr.atEnd())
            {
                QXmlStreamReader::TokenType t2 = xr.readNext();
                if (t2 == QXmlStreamReader::EndElement && xr.name() == QLatin1String("si")) break;
                if (t2 == QXmlStreamReader::StartElement && xr.name() == QLatin1String("t"))
                    sb += xr.readElementText();
            }
            m_shared.append(sb);
        }
    }
    if (xr.hasError())
        throw ZbError(QStringLiteral("Excel 共享字符串解析失败：") + xr.errorString());
}

void XlsxBook::loadSheets()
{
    QByteArray wb = readEntry(QStringLiteral("xl/workbook.xml"));
    QByteArray rels = readEntry(QStringLiteral("xl/_rels/workbook.xml.rels"));
    QHash<QString, QString> relMap;
    if (!rels.isEmpty())
    {
        QXmlStreamReader xr(rels);
        while (!xr.atEnd())
        {
            QXmlStreamReader::TokenType tok = xr.readNext();
            if (tok == QXmlStreamReader::StartElement && xr.name() == QLatin1String("Relationship"))
            {
                QString id, target;
                for (const QXmlStreamAttribute& a : xr.attributes())
                {
                    if (attrLocalIs(a, "Id", "Id")) id = a.value().toString();
                    if (attrLocalIs(a, "Target", "Target")) target = a.value().toString();
                }
                if (!id.isEmpty() && !target.isEmpty()) relMap.insert(id, target);
            }
        }
    }
    if (wb.isEmpty()) throw ZbError(QStringLiteral("Excel 文件缺少 workbook.xml"));

    QXmlStreamReader xr(wb);
    while (!xr.atEnd())
    {
        QXmlStreamReader::TokenType tok = xr.readNext();
        if (tok == QXmlStreamReader::StartElement && xr.name() == QLatin1String("sheet"))
        {
            QString name, rid;
            for (const QXmlStreamAttribute& a : xr.attributes())
            {
                if (attrLocalIs(a, "name", "name")) name = a.value().toString();
                if (a.name() == QLatin1String("id") || a.qualifiedName() == QLatin1String("r:id") ||
                    a.qualifiedName().endsWith(QLatin1String(":id")))
                    rid = a.value().toString();
            }
            if (name.isEmpty()) continue;
            m_sheetNames.append(name);
            if (rid.isEmpty() || !relMap.contains(rid)) continue;
            QString target = relMap.value(rid);
            target.replace('\\', '/');
            if (target.startsWith('/'))
            {
                while (target.startsWith('/')) target.remove(0, 1);
            }
            else
            {
                target = QStringLiteral("xl/") + target;
                while (target.contains(QStringLiteral("/../")))
                    target.replace(QStringLiteral("/../"), QStringLiteral("/"));
            }
            m_sheetPaths.insert(name, target);
        }
    }
    if (xr.hasError())
        throw ZbError(QStringLiteral("Excel 工作簿解析失败：") + xr.errorString());
}

Worksheet XlsxBook::getSheet(const QString& nameIn) const
{
    QString name = nameIn;
    if (name.isEmpty() || !m_sheetPaths.contains(name))
    {
        if (m_sheetNames.isEmpty()) return Worksheet();
        name = m_sheetNames.first();
    }
    const QString path = m_sheetPaths.value(name);
    Worksheet ws;
    ws.name = name;
    QByteArray data = readEntry(path);
    if (data.isEmpty()) return ws;

    QXmlStreamReader xr(data);
    bool inCell = false, inV = false, inT = false;
    QString ref, type, val;
    while (!xr.atEnd())
    {
        QXmlStreamReader::TokenType tok = xr.readNext();
        if (tok == QXmlStreamReader::StartElement)
        {
            const auto el = xr.name();
            if (el == QLatin1String("c"))
            {
                inCell = true;
                ref = xr.attributes().value(QLatin1String("r")).toString();
                type = xr.attributes().value(QLatin1String("t")).toString();
                val.clear();
                inV = inT = false;
            }
            else if (inCell && el == QLatin1String("v")) inV = true;
            else if (inCell && el == QLatin1String("t")) inT = true;
        }
        else if (tok == QXmlStreamReader::Characters)
        {
            if (inCell)
            {
                if (type == QLatin1String("inlineStr")) { if (inT) val += xr.text(); }
                else if (inV) val += xr.text();
            }
        }
        else if (tok == QXmlStreamReader::EndElement)
        {
            const auto el = xr.name();
            if (el == QLatin1String("c") && inCell)
            {
                inCell = false;
                inV = inT = false;
                int col = 0, row = 0, i = 0;
                while (i < ref.size() && ref.at(i).isLetter())
                {
                    col = col * 26 + (ref.at(i).toUpper().unicode() - 'A' + 1);
                    ++i;
                }
                row = ref.mid(i).toInt();
                if (col > 0 && row > 0)
                {
                    QString v = val;
                    if (type == QLatin1String("s"))
                    {
                        int si = v.toInt();
                        if (si >= 0 && si < m_shared.size()) v = m_shared.at(si);
                    }
                    ws.set(row, col, v);
                }
            }
            else if (el == QLatin1String("v")) inV = false;
            else if (el == QLatin1String("t")) inT = false;
        }
    }
    if (xr.hasError())
        throw ZbError(QStringLiteral("Excel 工作表解析失败：") + xr.errorString());
    return ws;
}
