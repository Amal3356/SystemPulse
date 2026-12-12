#pragma once
#include <QWidget>
#include <optional>
#include "Types.h"

class LineGraph;
class QLabel;

// Live view of the last 60 seconds.
class DashboardPage : public QWidget {
    Q_OBJECT
public:
    explicit DashboardPage(QWidget* parent = nullptr);
    void addSample(qint64 ts, const sp::SystemSample& s);
    void setTemperatures(std::optional<double> cpu, std::optional<double> gpu);

private:
    struct Series {
        LineGraph* graph = nullptr;
        QVector<QPair<qint64, double>> data;
        void add(qint64 ts, std::optional<double> v);
    };
    Series cpu_, ram_, gpu_;
    QLabel* temperatures_;
};
