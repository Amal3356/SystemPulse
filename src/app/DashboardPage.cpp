#include "DashboardPage.h"
#include <QLabel>
#include <QVBoxLayout>
#include "LineGraph.h"

namespace {
QString temp(std::optional<double> v)
{
    return v ? QString::number(*v, 'f', 0) + QString::fromUtf8(" °C") : QStringLiteral("N/A");
}
}

void DashboardPage::Series::add(qint64 ts, std::optional<double> v)
{
    if (v)
        data.append({ts, *v});
    while (!data.isEmpty() && data.first().first < ts - 60)
        data.removeFirst();
    QVector<QPointF> points;
    for (const auto& [t, value] : data)
        points.append(QPointF(static_cast<double>(t - ts), value));
    graph->setData(points, 60, 3);
    if (!v)
        graph->setCaption("N/A");
}

DashboardPage::DashboardPage(QWidget* parent) : QWidget(parent)
{
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(14);
    cpu_.graph = new LineGraph("CPU", QColor("#00f5d4"));
    ram_.graph = new LineGraph("Memory", QColor("#bd78ff"));
    gpu_.graph = new LineGraph("GPU", QColor("#42bfff"));
    for (auto* g : {cpu_.graph, ram_.graph, gpu_.graph})
        layout->addWidget(g, 1);
    temperatures_ = new QLabel;
    temperatures_->setObjectName("temperatureReadout");
    temperatures_->setStyleSheet(
        "QLabel#temperatureReadout { color: #9cacc8; background: #101b2c; "
        "border: 1px solid #202b42; border-left: 3px solid #00d9bf; "
        "border-radius: 8px; padding: 12px 16px; }");
    layout->setStretch(0, 1);
    layout->setStretch(1, 1);
    layout->setStretch(2, 1);
    layout->addWidget(temperatures_);
    setTemperatures({}, {});
}

void DashboardPage::addSample(qint64 ts, const sp::SystemSample& s)
{
    cpu_.add(ts, s.cpuPercent);
    ram_.add(ts, s.ramPercent);
    gpu_.add(ts, s.gpuPercent);
    if (s.cpuPercent)
        cpu_.graph->setCaption(QString::number(*s.cpuPercent, 'f', 0) + " %");
    if (s.gpuPercent)
        gpu_.graph->setCaption(QString::number(*s.gpuPercent, 'f', 0) + " %");
    if (s.ramPercent) {
        const double gib = 1024.0 * 1024 * 1024;
        ram_.graph->setCaption(QString("%1 %  (%2 / %3 GB)")
                                   .arg(*s.ramPercent, 0, 'f', 0)
                                   .arg(s.ramUsedBytes / gib, 0, 'f', 1)
                                   .arg(s.ramTotalBytes / gib, 0, 'f', 1));
    }
}

void DashboardPage::setTemperatures(std::optional<double> cpu, std::optional<double> gpu)
{
    temperatures_->setText(QString("Temperature   CPU: %1    GPU: %2").arg(temp(cpu), temp(gpu)));
}
