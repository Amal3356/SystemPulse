#include "ProcessPage.h"
#include <QComboBox>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QTableView>
#include <QVBoxLayout>
#include "Rules.h"

namespace {
enum Column { Name, Pid, Cpu, Memory, PriorityColumn, Count };
constexpr int SortRole = Qt::UserRole + 1;

QString priorityName(sp::Priority p)
{
    switch (p) {
    case sp::Priority::Idle: return "Idle";
    case sp::Priority::BelowNormal: return "Below normal";
    case sp::Priority::Normal: return "Normal";
    case sp::Priority::AboveNormal: return "Above normal";
    case sp::Priority::High: return "High";
    case sp::Priority::Unknown: return "-";
    }
    return "-";
}
}

ProcessPage::ProcessPage(QWidget* parent) : QWidget(parent), service_(sp::makeProcessService())
{
    model_ = new QStandardItemModel(0, Count, this);
    model_->setHorizontalHeaderLabels({"Name", "PID", "CPU %", "Memory (MB)", "Priority"});
    proxy_ = new QSortFilterProxyModel(this);
    proxy_->setSourceModel(model_);
    proxy_->setSortRole(SortRole);
    proxy_->setFilterKeyColumn(Name);
    proxy_->setFilterCaseSensitivity(Qt::CaseInsensitive);

    auto* filter = new QLineEdit;
    filter->setPlaceholderText("Filter by name");
    view_ = new QTableView;
    view_->setModel(proxy_);
    view_->setSelectionBehavior(QAbstractItemView::SelectRows);
    view_->setSelectionMode(QAbstractItemView::SingleSelection);
    view_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view_->setSortingEnabled(true);
    view_->sortByColumn(Memory, Qt::DescendingOrder);
    view_->verticalHeader()->hide();
    view_->horizontalHeader()->setSectionResizeMode(Name, QHeaderView::Stretch);

    priority_ = new QComboBox;
    for (auto p : {sp::Priority::Idle, sp::Priority::BelowNormal, sp::Priority::Normal,
                   sp::Priority::AboveNormal, sp::Priority::High})
        priority_->addItem(priorityName(p), static_cast<int>(p));
    priority_->setCurrentIndex(2);
    apply_ = new QPushButton("Set priority");
    end_ = new QPushButton("End process");

    auto* actions = new QHBoxLayout;
    actions->addWidget(priority_);
    actions->addWidget(apply_);
    actions->addStretch();
    actions->addWidget(end_);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(14);
    layout->addWidget(filter);
    layout->addWidget(view_);
    layout->addLayout(actions);

    connect(filter, &QLineEdit::textChanged, proxy_, &QSortFilterProxyModel::setFilterFixedString);
    connect(view_->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] { updateButtons(); });
    connect(apply_, &QPushButton::clicked, this, [this] {
        report(service_->setPriority(selectedPid(), static_cast<sp::Priority>(priority_->currentData().toInt())));
    });
    connect(end_, &QPushButton::clicked, this, [this] {
        const std::uint32_t pid = selectedPid(); // capture before the dialog; the table keeps refreshing
        const QString name = selectedName();
        if (QMessageBox::question(this, "End process",
                                  QString("End %1 (PID %2)? Unsaved work will be lost.").arg(name).arg(pid)) ==
            QMessageBox::Yes)
            report(service_->terminate(pid));
    });
    updateButtons();
}

// Rows are updated in place so the selection and scroll position survive a refresh.
void ProcessPage::refresh()
{
    QHash<quint32, sp::ProcessInfo> current;
    for (const auto& p : service_->list())
        current.insert(p.pid, p);

    auto fill = [this](int row, const sp::ProcessInfo& p) {
        auto set = [this, row](int column, const QString& text, const QVariant& sort) {
            QStandardItem* item = model_->item(row, column);
            item->setText(text);
            item->setData(sort, SortRole);
        };
        set(Name, QString::fromStdString(p.name), QString::fromStdString(p.name).toLower());
        set(Pid, QString::number(p.pid), p.pid);
        set(Cpu, p.cpuPercent ? QString::number(*p.cpuPercent, 'f', 1) : QString("-"),
            p.cpuPercent.value_or(-1.0));
        set(Memory, QString::number(p.memoryBytes / (1024.0 * 1024), 'f', 1),
            static_cast<qulonglong>(p.memoryBytes));
        set(PriorityColumn, priorityName(p.priority), static_cast<int>(p.priority));
    };

    proxy_->setDynamicSortFilter(false);
    for (int row = model_->rowCount() - 1; row >= 0; --row) {
        const quint32 pid = model_->item(row, Pid)->data(SortRole).toUInt();
        const auto it = current.find(pid);
        if (it == current.end()) {
            model_->removeRow(row);
        } else {
            fill(row, it.value());
            current.erase(it);
        }
    }
    for (const auto& p : std::as_const(current)) {
        QList<QStandardItem*> items;
        for (int i = 0; i < Count; ++i)
            items.append(new QStandardItem);
        model_->appendRow(items);
        fill(model_->rowCount() - 1, p);
    }
    proxy_->setDynamicSortFilter(true);
    proxy_->sort(view_->horizontalHeader()->sortIndicatorSection(),
                 view_->horizontalHeader()->sortIndicatorOrder());
    updateButtons();
}

std::uint32_t ProcessPage::selectedPid() const
{
    const auto rows = view_->selectionModel()->selectedRows(Pid);
    return rows.isEmpty() ? 0 : rows.first().data().toUInt();
}

QString ProcessPage::selectedName() const
{
    const auto rows = view_->selectionModel()->selectedRows(Name);
    return rows.isEmpty() ? QString() : rows.first().data().toString();
}

void ProcessPage::updateButtons()
{
    const bool allowed = !view_->selectionModel()->selectedRows().isEmpty() &&
                         !sp::isProtectedProcess(selectedPid(), selectedName().toStdString());
    apply_->setEnabled(allowed);
    end_->setEnabled(allowed);
}

void ProcessPage::report(const sp::Result& result)
{
    if (!result.ok)
        QMessageBox::warning(this, "SystemPulse", QString::fromStdString(result.error));
    refresh();
}
