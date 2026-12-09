// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QString>
#include <QWidget>
#include <vector>

class QEvent;
class QMouseEvent;
class QPaintEvent;

/// Interactive timeline scrubber with click-to-seek, drag scrubbing, hover turn
/// preview, and colored match-event markers (captures, surrenders, victory).
class ReplayTimelineSlider : public QWidget {
    Q_OBJECT

   public:
    struct Marker {
        int position = 0;
        QColor color;
        QString tooltip;
        int priority = 0;
    };

    explicit ReplayTimelineSlider(QWidget* parent = nullptr);

    void setMaximum(int maxValue);
    void setValue(int value);
    void setMarkers(std::vector<Marker> markers);

    int maximum() const noexcept { return maximum_; }
    int value() const noexcept { return value_; }

   signals:
    void scrubStarted();
    void seekRequested(int value);
    void scrubFinished();

   protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

   private:
    QRectF grooveRect() const noexcept;
    int positionToValue(qreal x) const noexcept;
    qreal valueToPosition(int value) const noexcept;
    QString buildTooltipAt(qreal x) const;

    int maximum_ = 0;
    int value_ = 0;
    std::vector<Marker> markers_;

    bool dragging_ = false;
    bool hovering_ = false;
    qreal hoverX_ = -1.0;

    static constexpr qreal kHorizontalPadding = 12.0;
    static constexpr qreal kGrooveHeight = 6.0;
    static constexpr qreal kThumbRadius = 7.0;
    static constexpr qreal kThumbHoverRadius = 8.5;
};
