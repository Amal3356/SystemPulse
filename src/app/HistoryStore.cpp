#include "HistoryStore.h"
#include <QSqlQuery>
#include <QUuid>
#include <QVariant>

namespace {
constexpr int kRawSeconds = 3600;
constexpr int kKeepSeconds = 7 * 24 * 3600;

QVariant value(const std::optional<double>& v) { return v ? QVariant(*v) : QVariant(); }

const char* column(Metric m)
{
    switch (m) {
    case Metric::Cpu: return "cpu";
    case Metric::Ram: return "ram";
    case Metric::Gpu: return "gpu";
    }
    return "cpu";
}
}

HistoryStore::HistoryStore(const QString& path)
    : connection_(QUuid::createUuid().toString())
{
    db_ = QSqlDatabase::addDatabase("QSQLITE", connection_);
    db_.setDatabaseName(path);
    if (!db_.open())
        return;
    QSqlQuery q(db_);
    q.exec("PRAGMA journal_mode=WAL");
    q.exec("PRAGMA synchronous=NORMAL");
    q.exec("CREATE TABLE IF NOT EXISTS raw(ts INTEGER PRIMARY KEY, cpu REAL, ram REAL, gpu REAL)");
    q.exec("CREATE TABLE IF NOT EXISTS minute(ts INTEGER PRIMARY KEY, cpu REAL, ram REAL, gpu REAL)");
}

HistoryStore::~HistoryStore()
{
    db_.close();
    db_ = QSqlDatabase();
    QSqlDatabase::removeDatabase(connection_);
}

void HistoryStore::add(qint64 ts, const sp::SystemSample& s)
{
    QSqlQuery q(db_);
    q.prepare("INSERT OR REPLACE INTO raw VALUES(?,?,?,?)");
    q.addBindValue(ts);
    q.addBindValue(value(s.cpuPercent));
    q.addBindValue(value(s.ramPercent));
    q.addBindValue(value(s.gpuPercent));
    q.exec();
}

void HistoryStore::compact(qint64 now)
{
    // Cut on a minute boundary so a minute is never averaged in two halves.
    const qint64 cutoff = (now - kRawSeconds) / 60 * 60;
    db_.transaction();
    QSqlQuery q(db_);
    q.prepare("INSERT OR REPLACE INTO minute "
              "SELECT ts/60*60, AVG(cpu), AVG(ram), AVG(gpu) FROM raw WHERE ts < ? GROUP BY ts/60");
    q.addBindValue(cutoff);
    bool ok = q.exec();
    q.prepare("DELETE FROM raw WHERE ts < ?");
    q.addBindValue(cutoff);
    ok = ok && q.exec();
    q.prepare("DELETE FROM minute WHERE ts < ?");
    q.addBindValue(now - kKeepSeconds);
    ok = ok && q.exec();
    if (ok)
        db_.commit();
    else
        db_.rollback();
}

QVector<QPointF> HistoryStore::query(Metric metric, qint64 now, int span) const
{
    // Bucket so that a graph never receives more than about 600 points.
    const int bucket = qMax(1, span / 600);
    const QString c = column(metric);
    QSqlQuery q(db_);
    q.prepare(QString("SELECT ts/%2*%2 AS b, AVG(%1) FROM "
                      "(SELECT ts, %1 FROM minute UNION ALL SELECT ts, %1 FROM raw) "
                      "WHERE ts >= ? AND %1 IS NOT NULL GROUP BY b ORDER BY b")
                  .arg(c).arg(bucket));
    q.addBindValue(now - span);
    QVector<QPointF> out;
    if (q.exec())
        while (q.next())
            out.append(QPointF(static_cast<double>(q.value(0).toLongLong() - now), q.value(1).toDouble()));
    return out;
}
