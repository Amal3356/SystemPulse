#pragma once
#include <QObject>
#include <QProcess>
#include <optional>

// Reads "cpu=55.0;gpu=61.0" lines from the optional sensor-bridge helper.
class TemperatureClient : public QObject {
    Q_OBJECT
public:
    explicit TemperatureClient(QObject* parent = nullptr);
    ~TemperatureClient() override;
    void start(const QString& program);

signals:
    void updated(std::optional<double> cpu, std::optional<double> gpu);

private:
    QProcess process_;
};
