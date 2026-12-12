#include <QCoreApplication>
#include <QTemporaryDir>
#include "Check.h"
#include "HistoryStore.h"

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    QTemporaryDir dir;
    HistoryStore store(dir.filePath("h.db"));
    CHECK(store.isOpen());

    const qint64 now = 1'000'000'020;
    sp::SystemSample s;
    s.cpuPercent = 10;
    store.add(now - 7200, s);
    s.cpuPercent = 30;
    store.add(now - 7199, s);
    s.cpuPercent = 50;
    store.add(now - 10, s);

    store.compact(now);
    const auto all = store.query(Metric::Cpu, now, 86400);
    CHECK(all.size() == 2);
    CHECK(all[0].y() == 20.0); // two old samples averaged into one minute
    CHECK(all[1].y() == 50.0);
    CHECK(store.query(Metric::Gpu, now, 86400).isEmpty()); // missing values are not zero
    std::puts("history tests passed");
}
