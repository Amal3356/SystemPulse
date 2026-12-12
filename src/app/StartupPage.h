#pragma once
#include <QWidget>
#include <memory>
#include <vector>
#include "Services.h"

class QTableWidget;
class QPushButton;

class StartupPage : public QWidget {
    Q_OBJECT
public:
    explicit StartupPage(QWidget* parent = nullptr);
    void refresh();

private:
    void toggle();
    void updateButton();

    std::unique_ptr<sp::IStartupService> service_;
    std::vector<sp::StartupItem> items_;
    QTableWidget* table_;
    QPushButton* toggle_;
};
