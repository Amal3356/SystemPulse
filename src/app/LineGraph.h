#pragma once
#include <QColor>
#include <QPointF>
#include <QTimer>
#include <QVector>
#include <QWidget>

// Percentage-over-time graph. x is seconds relative to now (<= 0), y is 0..100.
class LineGraph : public QWidget {
    Q_OBJECT
public:
    LineGraph(const QString& title, const QColor& color, QWidget* parent = nullptr);
    void setData(const QVector<QPointF>& points, int spanSeconds, int maxGapSeconds);
    void setCaption(const QString& caption);

protected:
    void paintEvent(QPaintEvent*) override;

private:
    QString title_;
    QString caption_;
    QColor color_;
    QVector<QPointF> points_;
    int span_ = 60;
    int maxGap_ = 5;
    QTimer animationTimer_;
    qreal animationPhase_ = 0.0;
};
