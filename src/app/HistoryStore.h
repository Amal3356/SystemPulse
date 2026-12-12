#pragma once
#include <QPointF>
#include <QSqlDatabase>
#include <QString>
#include <QVector>
#include "Types.h"

enum class Metric { Cpu, Ram, Gpu };

// Raw samples are kept for one hour, one-minute averages for seven days.
class HistoryStore {
public:
    explicit HistoryStore(const QString& path);
    ~HistoryStore();
    bool isOpen() const { return db_.isOpen(); }
    void add(qint64 epochSeconds, const sp::SystemSample& sample);
    void compact(qint64 now);
    // x = seconds relative to now
    QVector<QPointF> query(Metric metric, qint64 now, int spanSeconds) const;

private:
    QString connection_;
    QSqlDatabase db_;
};
