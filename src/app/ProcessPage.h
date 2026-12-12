#pragma once
#include <QWidget>
#include <memory>
#include "Services.h"

class QComboBox;
class QPushButton;
class QSortFilterProxyModel;
class QStandardItemModel;
class QTableView;

class ProcessPage : public QWidget {
    Q_OBJECT
public:
    explicit ProcessPage(QWidget* parent = nullptr);
    void refresh();

private:
    std::uint32_t selectedPid() const;
    QString selectedName() const;
    void updateButtons();
    void report(const sp::Result& result);

    std::unique_ptr<sp::IProcessService> service_;
    QStandardItemModel* model_;
    QSortFilterProxyModel* proxy_;
    QTableView* view_;
    QComboBox* priority_;
    QPushButton* apply_;
    QPushButton* end_;
};
