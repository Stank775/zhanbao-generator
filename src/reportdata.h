#pragma once
#include <QString>
#include <QStringList>
#include <QVector>
#include <QHash>
#include <optional>

struct RoundInfo
{
    QString role, score;
};

struct Player
{
    QString name;
    double total = 0;
    int rank = 0;
    QVector<RoundInfo> rounds;
    QVector<QStringList> extras; // 每局 [标签, 明细]
};

struct FactionSide
{
    QString rank, faction;
    double points = 0;
    bool hasPoints = false;
};

struct FactionGroup
{
    QString label;
    QVector<QVector<FactionSide>> rows;
};

struct RosterEntry
{
    QString id, name, faction;
};

struct LineupRow
{
    int order = 0;
    QString id;      // 选手ID（照片文件名去掉后缀，如 ID-彩.png 的 ID）
    QString name;
    QString faction;
};

namespace ReportData
{
    QString norm(const QString& s);
    std::optional<double> toDouble(const QString& s);
    QString fmtNum(double d);
    QStringList parseRoundText(const QString& v);
    QVector<Player> parseDaily(const QString& xlsxPath);
    // 出战表用：按「当日战报」工作表里的选手行顺序返回参战选手名（不按总分重排，最多 12 个位置）
    QStringList parseDailyParticipantNames(const QString& xlsxPath);
    // 出战表.xlsx：按出战日期读取选手行（表头含 日期/选手，可选 序号/门派）；相同日期可只填在第一行。
    // 若整张表只有一天名单且日期与内容页不同，也返回该日名单（foundDate 为 false）；多日期未匹配才返回空。
    QVector<LineupRow> parseLineupXlsx(const QString& xlsxPath, const QString& dateText, bool* foundDate = nullptr);
    QString dateKey(const QString& text); // 归一化为 "月-日"，支持 2026-12-31 / 12月31日 / 12.31 / Excel 日期序列号
    QVector<FactionGroup> parseFaction(const QString& xlsxPath);
    QHash<QString, RosterEntry> loadRoster(const QString& xlsxPath);
    QHash<QString, RosterEntry> loadRosterById(const QString& xlsxPath);
    QHash<QString, QString> buildLogoIndex(const QString& logoDir);
    QStringList logoFactionNames(const QString& logoDir);
}
