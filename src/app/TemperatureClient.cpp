#include "TemperatureClient.h"
#include <QFileInfo>

TemperatureClient::TemperatureClient(QObject* parent) : QObject(parent)
{
    connect(&process_, &QProcess::readyReadStandardOutput, this, [this] {
        while (process_.canReadLine()) {
            const QString line = QString::fromUtf8(process_.readLine()).trimmed();
            std::optional<double> cpu, gpu;
            for (const QString& part : line.split(';', Qt::SkipEmptyParts)) {
                bool ok = false;
                const double v = part.section('=', 1).toDouble(&ok); // always '.' decimal
                if (!ok)
                    continue;
                if (part.startsWith("cpu="))
                    cpu = v;
                else if (part.startsWith("gpu="))
                    gpu = v;
            }
            emit updated(cpu, gpu);
        }
    });
    // Do not leave stale temperatures on screen if the helper stops.
    connect(&process_, &QProcess::finished, this, [this] { emit updated(std::nullopt, std::nullopt); });
}

TemperatureClient::~TemperatureClient()
{
    process_.disconnect(this);
    process_.closeWriteChannel(); // the helper exits when its input closes
    if (!process_.waitForFinished(1500)) {
        process_.kill();
        process_.waitForFinished(500);
    }
}

void TemperatureClient::start(const QString& program)
{
    if (QFileInfo::exists(program))
        process_.start(program, {});
}
