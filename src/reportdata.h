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

namespace ReportData
{
    QString norm(const QString& s);
    std::optional<double> toDouble(const QString& s);
    QString fmtNum(double d);
    QStringList parseRoundText(const QString& v);
    QVector<Player> parseDaily(const QString& xlsxPath);
    // 出战表用：按「当日战报」工作表里的选手行顺序返回参战选手名（不按总分重排，最多 12 个位置）
    QStringList parseDailyParticipantNames(const QString& xlsxPath);
    QVector<FactionGroup> parseFaction(const QString& xlsxPath);
    QHash<QString, RosterEntry> loadRoster(const QString& xlsxPath);
    QHash<QString, QString> buildLogoIndex(const QString& logoDir);
    QStringList logoFactionNames(const QString& logoDir);
}
