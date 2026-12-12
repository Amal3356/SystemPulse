#include "StartupPage.h"
#include <QHeaderView>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
QString sourceName(sp::StartupSource s)
{
    switch (s) {
    case sp::StartupSource::UserRun: return "Registry (this user)";
    case sp::StartupSource::MachineRun: return "Registry (all users)";
    case sp::StartupSource::MachineRun32: return "Registry (all users, 32-bit)";
    case sp::StartupSource::UserFolder:
#ifdef Q_OS_LINUX
        return "Autostart (this user)";
#else
        return "Startup folder (this user)";
#endif
    case sp::StartupSource::CommonFolder:
#ifdef Q_OS_LINUX
        return "Autostart (system)";
#else
        return "Startup folder (all users)";
#endif
    }
    return {};
}
}

StartupPage::StartupPage(QWidget* parent) : QWidget(parent), service_(sp::makeStartupService())
{
    table_ = new QTableWidget(0, 4);
    table_->setHorizontalHeaderLabels({"Name", "Status", "Location", "Command"});
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->verticalHeader()->hide();
    table_->horizontalHeader()->setStretchLastSection(true);
    toggle_ = new QPushButton("Disable");

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 18);
    layout->setSpacing(14);
    layout->addWidget(table_);
    layout->addWidget(toggle_, 0, Qt::AlignRight);
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] { updateButton(); });
    connect(toggle_, &QPushButton::clicked, this, [this] { toggle(); });
    refresh();
}

void StartupPage::refresh()
{
    items_ = service_->list();
    table_->clearSelection();
    table_->setRowCount(static_cast<int>(items_.size()));
    for (int row = 0; row < table_->rowCount(); ++row) {
        const auto& i = items_[row];
        const QString name = QString::fromStdString(i.displayName.empty() ? i.name : i.displayName);
        const QStringList cells{name, i.enabled ? "Enabled" : "Disabled",
                                sourceName(i.source), QString::fromStdString(i.command)};
        for (int c = 0; c < cells.size(); ++c)
            table_->setItem(row, c, new QTableWidgetItem(cells[c]));
    }
    table_->resizeColumnsToContents();
    updateButton();
}

void StartupPage::updateButton()
{
    const auto rows = table_->selectionModel()->selectedRows();
    toggle_->setEnabled(!rows.isEmpty());
    toggle_->setText(!rows.isEmpty() && !items_[rows.first().row()].enabled ? "Enable" : "Disable");
}

void StartupPage::toggle()
{
    const auto rows = table_->selectionModel()->selectedRows();
    if (rows.isEmpty())
        return;
    const sp::StartupItem item = items_[rows.first().row()];
    const sp::Result result = service_->setEnabled(item, !item.enabled);
    if (!result.ok)
        QMessageBox::warning(this, "SystemPulse", QString::fromStdString(result.error));
    refresh();
}
