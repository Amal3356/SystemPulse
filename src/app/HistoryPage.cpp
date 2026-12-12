#include "HistoryPage.h"
#include <QComboBox>
#include <QDateTime>
#include <QVBoxLayout>
#include "HistoryStore.h"
#include "LineGraph.h"

HistoryPage::HistoryPage(const HistoryStore& store, QWidget* parent) : QWidget(parent), store_(store)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(14);
    range_ = new QComboBox;
    range_->addItem("Last 10 minutes", 600);
    range_->addItem("Last hour", 3600);
    range_->addItem("Last 24 hours", 86400);
    range_->addItem("Last 7 days", 604800);
    layout->addWidget(range_, 0, Qt::AlignLeft);
    cpu_ = new LineGraph("CPU", QColor("#00f5d4"));
    ram_ = new LineGraph("Memory", QColor("#bd78ff"));
    gpu_ = new LineGraph("GPU", QColor("#42bfff"));
    for (auto* g : {cpu_, ram_, gpu_})
        layout->addWidget(g, 1);
    connect(range_, &QComboBox::currentIndexChanged, this, [this] { refresh(); });
}

void HistoryPage::refresh()
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    const int span = range_->currentData().toInt();
    // Older data is one point per minute, so allow gaps of at least two minutes.
    const int gap = qMax(span / 600 * 3, span > 3600 ? 180 : 5);
    const QPair<LineGraph*, Metric> graphs[] = {{cpu_, Metric::Cpu}, {ram_, Metric::Ram}, {gpu_, Metric::Gpu}};
    for (const auto& [graph, metric] : graphs) {
        const auto points = store_.query(metric, now, span);
        double sum = 0;
        for (const QPointF& p : points)
            sum += p.y();
        graph->setData(points, span, gap);
        graph->setCaption(points.isEmpty() ? QString("No data")
                                           : QString("average %1 %").arg(sum / points.size(), 0, 'f', 0));
    }
}
