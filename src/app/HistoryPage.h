#pragma once
#include <QWidget>

class HistoryStore;
class LineGraph;
class QComboBox;

class HistoryPage : public QWidget {
    Q_OBJECT
public:
    explicit HistoryPage(const HistoryStore& store, QWidget* parent = nullptr);
    void refresh();

private:
    const HistoryStore& store_;
    QComboBox* range_;
    LineGraph* cpu_;
    LineGraph* ram_;
    LineGraph* gpu_;
};
