#include "MainWindow.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include "DashboardPage.h"
#include "HistoryPage.h"
#include "HistoryStore.h"
#include "ProcessPage.h"
#include "StartupPage.h"
#include "TemperatureClient.h"

MainWindow::MainWindow()
{
    setWindowTitle("SystemPulse");
    setStyleSheet(R"(
        QWidget {
            background-color: #090d18;
            color: #dce7ff;
            font-family: "Segoe UI";
            font-size: 10pt;
        }
        QMainWindow::separator { background: #202b42; width: 1px; height: 1px; }
        QTabWidget::pane {
            border: 1px solid #202b42;
            border-radius: 12px;
            background: #0d1322;
            top: -1px;
        }
        QTabBar { background: #090d18; }
        QTabBar::tab {
            background: transparent;
            color: #8290ad;
            border: 1px solid transparent;
            border-bottom: 2px solid transparent;
            padding: 12px 20px;
            margin: 4px 5px 0 0;
            min-width: 90px;
        }
        QTabBar::tab:hover {
            color: #e8f5ff;
            background: #111b2d;
            border-radius: 8px 8px 0 0;
        }
        QTabBar::tab:selected {
            color: #63f4e2;
            background: #101b2c;
            border-color: #202b42;
            border-bottom: 2px solid #00e5c4;
            border-radius: 8px 8px 0 0;
        }
        QPushButton, QComboBox {
            background: #111b2c;
            color: #dce7ff;
            border: 1px solid #293852;
            border-radius: 8px;
            padding: 9px 14px;
            selection-background-color: #00cdb2;
        }
        QPushButton:hover, QComboBox:hover {
            background: #16263a;
            border-color: #00d9bf;
            color: #75ffeb;
        }
        QPushButton:pressed { background: #0c302f; border-color: #00f5d4; }
        QPushButton:disabled { color: #59647a; background: #101522; border-color: #20283a; }
        QLineEdit {
            background: #0a111f;
            color: #e8f5ff;
            border: 1px solid #293852;
            border-radius: 8px;
            padding: 10px 12px;
            selection-background-color: #006f68;
        }
        QLineEdit:focus, QComboBox:focus { border-color: #00d9bf; }
        QTableView, QTableWidget {
            background: #0a111f;
            alternate-background-color: #0e1728;
            color: #dce7ff;
            border: 1px solid #202b42;
            border-radius: 10px;
            gridline-color: #1b263b;
            selection-background-color: #123b46;
            selection-color: #8ffff0;
        }
        QHeaderView::section {
            background: #111b2c;
            color: #8b9bb9;
            border: none;
            border-bottom: 1px solid #26334b;
            padding: 10px;
            font-weight: 600;
        }
        QTableView::item, QTableWidget::item { padding: 6px; }
        QScrollBar:vertical { background: #0a111f; width: 10px; margin: 4px 2px; }
        QScrollBar::handle:vertical { background: #2a3952; border-radius: 4px; min-height: 28px; }
        QScrollBar::handle:vertical:hover { background: #00a997; }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
        QStatusBar { background: #090d18; color: #7f8da9; border-top: 1px solid #202b42; }
    )");

    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(dir);
    history_ = std::make_unique<HistoryStore>(dir + "/history.db");
    if (!history_->isOpen())
        statusBar()->showMessage("History is unavailable: the database could not be opened.");

    tabs_ = new QTabWidget;
    dashboard_ = new DashboardPage;
    processes_ = new ProcessPage;
    startup_ = new StartupPage;
    historyPage_ = new HistoryPage(*history_);
    tabs_->addTab(dashboard_, "Dashboard");
    tabs_->addTab(processes_, "Processes");
    tabs_->addTab(startup_, "Startup apps");
    tabs_->addTab(historyPage_, "History");
    setCentralWidget(tabs_);
#if defined(Q_OS_LINUX)
    statusBar()->showMessage("Linux: system metrics and process controls are enabled.");
#elif !defined(Q_OS_WIN)
    statusBar()->showMessage("Demo build: all values are simulated.");
#endif

    temperatures_ = new TemperatureClient(this);
    connect(temperatures_, &TemperatureClient::updated, dashboard_, &DashboardPage::setTemperatures);
#ifdef Q_OS_WIN
    temperatures_->start(QCoreApplication::applicationDirPath() + "/sensor-bridge.exe");
#endif

    auto* worker = new QObject;
    auto* timer = new QTimer(worker);
    timer->setInterval(1000);
    worker->moveToThread(&samplerThread_);
    std::shared_ptr<sp::IMetricsSource> source = sp::makeMetricsSource();
    connect(timer, &QTimer::timeout, worker, [this, source] {
        const sp::SystemSample s = source->sample();
        QMetaObject::invokeMethod(this, [this, s] { onSample(s); }, Qt::QueuedConnection);
    });
    connect(&samplerThread_, &QThread::started, timer, qOverload<>(&QTimer::start));
    connect(&samplerThread_, &QThread::finished, worker, &QObject::deleteLater);
    samplerThread_.start();

    pageTimer_.setInterval(2000);
    connect(&pageTimer_, &QTimer::timeout, this, [this] {
        if (tabs_->currentWidget() != startup_) // refreshing would drop the user's selection
            refreshVisiblePage();
    });
    connect(tabs_, &QTabWidget::currentChanged, this, [this] { refreshVisiblePage(); });
    pageTimer_.start();
}

MainWindow::~MainWindow()
{
    samplerThread_.quit();
    samplerThread_.wait();
}

void MainWindow::onSample(const sp::SystemSample& sample)
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    dashboard_->addSample(now, sample);
    if (history_->isOpen()) {
        history_->add(now, sample);
        if (samples_++ % 60 == 0)
            history_->compact(now);
    }
}

void MainWindow::refreshVisiblePage()
{
    QWidget* page = tabs_->currentWidget();
    if (page == processes_)
        processes_->refresh();
    else if (page == startup_)
        startup_->refresh();
    else if (page == historyPage_)
        historyPage_->refresh();
}
