#pragma once
#include <QMainWindow>
#include <QThread>
#include <QTimer>
#include <memory>
#include "Services.h"

class DashboardPage;
class HistoryPage;
class HistoryStore;
class ProcessPage;
class StartupPage;
class TemperatureClient;
class QTabWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow();
    ~MainWindow() override;

private:
    void onSample(const sp::SystemSample& sample);
    void refreshVisiblePage();

    // Metrics are sampled off the UI thread; PDH calls can occasionally stall.
    QThread samplerThread_;
    std::unique_ptr<HistoryStore> history_;
    QTabWidget* tabs_;
    DashboardPage* dashboard_;
    ProcessPage* processes_;
    StartupPage* startup_;
    HistoryPage* historyPage_;
    TemperatureClient* temperatures_;
    QTimer pageTimer_;
    int samples_ = 0;
};
