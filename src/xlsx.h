#pragma once
#include <QString>
#include <QStringList>
#include <QHash>
#include <QByteArray>
#include <QSharedPointer>

// 极简 xlsx 读取：ZIP 中央目录 + Qt 自带 zlib 解压 + QXmlStreamReader 解析 XML。
// 不需要安装 Excel，也不依赖任何第三方库。
class Worksheet
{
public:
    QString name;
    int maxRow = 0;
    int maxCol = 0;
    void set(int row, int col, const QString& val);
    QString get(int row, int col) const;
private:
    QHash<int, QHash<int, QString>> m_cells;
};

class XlsxBook
{
public:
    // 失败时抛出 ZbError（中文消息）
    explicit XlsxBook(const QString& path);
    QStringList names() const { return m_sheetNames; }
    bool hasSheet(const QString& name) const { return m_sheetPaths.contains(name); }
    Worksheet getSheet(const QString& name = QString()) const;
private:
    struct ZipEntry { quint16 method = 0; quint32 compSize = 0; quint32 uncompSize = 0; quint32 localOffset = 0; };
    QByteArray readEntry(const QString& name) const;
    void loadShared();
    void loadSheets();

    QString m_path;
    QHash<QString, ZipEntry> m_entries;
    QHash<QString, QString> m_sheetPaths;
    QStringList m_sheetNames;
    QStringList m_shared;
};
