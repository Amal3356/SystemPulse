#include "LineGraph.h"
#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QtMath>

LineGraph::LineGraph(const QString& title, const QColor& color, QWidget* parent)
    : QWidget(parent), title_(title), caption_("N/A"), color_(color)
{
    setMinimumHeight(140);
    animationTimer_.setInterval(40);
    connect(&animationTimer_, &QTimer::timeout, this, [this] {
        animationPhase_ += 0.055;
        if (animationPhase_ >= 6.28318530718)
            animationPhase_ -= 6.28318530718;
        update();
    });
    animationTimer_.start();
}

void LineGraph::setData(const QVector<QPointF>& points, int spanSeconds, int maxGapSeconds)
{
    points_ = points;
    span_ = spanSeconds;
    maxGap_ = maxGapSeconds;
    update();
}

void LineGraph::setCaption(const QString& caption)
{
    caption_ = caption;
    update();
}

void LineGraph::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const QRectF card = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
    const qreal glow = 0.5 + 0.5 * qSin(animationPhase_);
    const QColor accent = color_;
    p.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(),
                         static_cast<int>(22 + glow * 32)), 1.0));
    p.setBrush(QColor("#0d1524"));
    p.drawRoundedRect(card, 12, 12);

    p.setPen(QColor("#dce7ff"));
    p.drawText(QRect(18, 10, width() - 36, 24), Qt::AlignLeft | Qt::AlignVCenter, title_);
    p.setPen(QColor(accent.red(), accent.green(), accent.blue(), 220));
    p.drawText(QRect(18, 10, width() - 36, 24), Qt::AlignRight | Qt::AlignVCenter, caption_);

    const QRectF plot(18.5, 40.5, width() - 37.0, height() - 57.0);
    p.setPen(QPen(QColor("#1c2940"), 1));
    p.setBrush(QColor("#0a111e"));
    p.drawRoundedRect(plot, 7, 7);
    for (int i = 1; i < 4; ++i) {
        const qreal y = plot.top() + plot.height() * i / 4.0;
        p.setPen(QPen(QColor("#1b2940"), 1, Qt::DashLine));
        p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    }

    // A gap in the data (app closed, sensor missing) breaks the line.
    QVector<QPainterPath> segments;
    QPainterPath path;
    double previous = 0;
    bool started = false;
    QPointF latest;
    for (const QPointF& s : points_) {
        if (s.x() < -span_)
            continue;
        const QPointF at(plot.right() + s.x() / span_ * plot.width(),
                         plot.bottom() - qBound(0.0, s.y(), 100.0) / 100.0 * plot.height());
        if (!started || s.x() - previous > maxGap_) {
            if (started)
                segments.append(path);
            path = QPainterPath();
            path.moveTo(at);
        } else {
            path.lineTo(at);
        }
        previous = s.x();
        latest = at;
        started = true;
    }
    if (started)
        segments.append(path);

    p.setClipRect(plot);
    for (QPainterPath segment : segments) {
        if (segment.elementCount() < 2)
            continue;
        QPainterPath area = segment;
        area.lineTo(segment.currentPosition().x(), plot.bottom());
        area.lineTo(segment.elementAt(0).x, plot.bottom());
        area.closeSubpath();
        QLinearGradient fill(0, plot.top(), 0, plot.bottom());
        fill.setColorAt(0, QColor(accent.red(), accent.green(), accent.blue(), 48));
        fill.setColorAt(1, QColor(accent.red(), accent.green(), accent.blue(), 0));
        p.setPen(Qt::NoPen);
        p.setBrush(fill);
        p.drawPath(area);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(),
                             static_cast<int>(70 + glow * 55)), 7, Qt::SolidLine, Qt::RoundCap,
                      Qt::RoundJoin));
        p.drawPath(segment);
        p.setPen(QPen(accent, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.drawPath(segment);
    }
    if (started) {
        p.setBrush(QColor(accent.red(), accent.green(), accent.blue(), 45));
        p.setPen(Qt::NoPen);
        p.drawEllipse(latest, 8 + glow * 3, 8 + glow * 3);
        p.setBrush(accent);
        p.drawEllipse(latest, 3.5, 3.5);
    }
}
