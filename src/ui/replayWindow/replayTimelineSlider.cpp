// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "replayTimelineSlider.h"

#include <QMouseEvent>
#include <QPainter>
#include <QStringList>
#include <QToolTip>
#include <algorithm>
#include <cmath>

#include "../utils/gameDisplay.hpp"

ReplayTimelineSlider::ReplayTimelineSlider(QWidget* parent) : QWidget(parent) {
    setFixedHeight(34);
    setMinimumWidth(160);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setFocusPolicy(Qt::NoFocus);
}

void ReplayTimelineSlider::setMaximum(int maxValue) {
    maximum_ = std::max(0, maxValue);
    value_ = std::clamp(value_, 0, maximum_);
    update();
}

void ReplayTimelineSlider::setValue(int value) {
    const int clamped = std::clamp(value, 0, maximum_);
    if (clamped == value_) return;
    value_ = clamped;
    update();
}

void ReplayTimelineSlider::setMarkers(std::vector<Marker> markers) {
    std::ranges::stable_sort(markers, {}, &Marker::priority);
    markers_ = std::move(markers);
    update();
}

QRectF ReplayTimelineSlider::grooveRect() const noexcept {
    const qreal w = std::max<qreal>(1.0, width() - 2.0 * kHorizontalPadding);
    const qreal y = (height() - kGrooveHeight) * 0.5 + 2.0;
    return QRectF(kHorizontalPadding, y, w, kGrooveHeight);
}

int ReplayTimelineSlider::positionToValue(qreal x) const noexcept {
    if (maximum_ <= 0) return 0;
    const QRectF groove = grooveRect();
    const qreal ratio =
        std::clamp((x - groove.left()) / groove.width(), 0.0, 1.0);
    return static_cast<int>(std::lround(ratio * maximum_));
}

qreal ReplayTimelineSlider::valueToPosition(int value) const noexcept {
    const QRectF groove = grooveRect();
    if (maximum_ <= 0) return groove.left();
    const qreal ratio = std::clamp(
        static_cast<qreal>(value) / static_cast<qreal>(maximum_), 0.0, 1.0);
    return groove.left() + ratio * groove.width();
}

QString ReplayTimelineSlider::buildTooltipAt(qreal x) const {
    const int hoveredHalfTurn = positionToValue(x);
    QStringList lines;
    lines << QString("Turn %1").arg(
        game_display::formatCompactTurn(static_cast<turn_t>(hoveredHalfTurn)));

    if (maximum_ > 0) {
        for (const Marker& marker : markers_) {
            const qreal mx = valueToPosition(marker.position);
            if (std::abs(mx - x) <= 6.0 && !marker.tooltip.isEmpty()) {
                lines << marker.tooltip;
            }
        }
    }
    return lines.join('\n');
}

void ReplayTimelineSlider::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QRectF groove = grooveRect();
    const qreal centerY = groove.center().y();

    // Base track
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(255, 255, 255, 42));
    painter.drawRoundedRect(groove, kGrooveHeight * 0.5, kGrooveHeight * 0.5);

    // Filled progress bar
    const qreal thumbX = valueToPosition(value_);
    const qreal filledWidth = std::max<qreal>(0.0, thumbX - groove.left());
    if (filledWidth > 0.0) {
        const QColor fillColor = (hovering_ || dragging_) ? QColor(0, 168, 168)
                                                          : QColor(0, 138, 138);
        painter.setBrush(fillColor);
        painter.drawRoundedRect(
            QRectF(groove.left(), groove.top(), filledWidth, groove.height()),
            kGrooveHeight * 0.5, kGrooveHeight * 0.5);
    }

    // Event markers above the track
    if (maximum_ > 0) {
        for (const Marker& marker : markers_) {
            const qreal mx = valueToPosition(marker.position);
            const qreal markerW = marker.priority >= 2 ? 4.0 : 3.0;
            const qreal markerH = marker.priority >= 2 ? 9.0 : 7.0;
            QRectF tickRect(mx - markerW * 0.5, groove.top() - markerH - 2.0,
                            markerW, markerH);
            painter.setPen(QPen(QColor(12, 14, 18, 210), 0.8));
            painter.setBrush(marker.color);
            painter.drawRoundedRect(tickRect, 1.5, 1.5);
        }
    }

    // Subtle hover preview line
    if (hovering_ && !dragging_ && hoverX_ >= groove.left() &&
        hoverX_ <= groove.right()) {
        painter.setPen(QPen(QColor(240, 244, 248, 96), 1.0));
        painter.drawLine(QPointF(hoverX_, groove.top() - 4.0),
                         QPointF(hoverX_, groove.bottom() + 4.0));
    }

    // Thumb handle
    const qreal radius =
        (hovering_ || dragging_) ? kThumbHoverRadius : kThumbRadius;
    painter.setPen(QPen(QColor(0, 128, 128), 2.2));
    painter.setBrush(Qt::white);
    painter.drawEllipse(QPointF(thumbX, centerY), radius, radius);
}

void ReplayTimelineSlider::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        dragging_ = true;
        hoverX_ = event->position().x();
        emit scrubStarted();
        const int target = positionToValue(hoverX_);
        setValue(target);
        emit seekRequested(target);
        update();
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void ReplayTimelineSlider::mouseMoveEvent(QMouseEvent* event) {
    hovering_ = true;
    hoverX_ = event->position().x();
    QToolTip::showText(event->globalPosition().toPoint(),
                       buildTooltipAt(hoverX_), this);
    if (dragging_) {
        const int target = positionToValue(hoverX_);
        if (target != value_) {
            setValue(target);
            emit seekRequested(target);
        }
    }
    update();
    event->accept();
}

void ReplayTimelineSlider::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        emit scrubFinished();
        update();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void ReplayTimelineSlider::leaveEvent(QEvent* event) {
    hovering_ = false;
    hoverX_ = -1.0;
    QToolTip::hideText();
    update();
    QWidget::leaveEvent(event);
}
