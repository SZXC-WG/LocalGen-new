// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "leaderboardWidget.h"

#include <QFont>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QSvgRenderer>
#include <QToolTip>
#include <algorithm>
#include <cmath>

#include "../utils/darkWidgets.hpp"

namespace {

/// Draw a crisp vector checkbox.
void drawPovCheckbox(QPainter& painter, const QRectF& box, bool checked,
                     bool hovered) {
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (!checked) {
        painter.setPen(QPen(
            hovered ? dark_ui::theme::kTealHover : QColor(96, 104, 114), 1.5));
        painter.setBrush(hovered ? QColor(232, 246, 246) : Qt::white);
        painter.drawRoundedRect(box, 2.5, 2.5);
    } else {
        painter.setPen(QPen(QColor(0, 104, 104), 1.2));
        painter.setBrush(hovered ? dark_ui::theme::kTealHover
                                 : dark_ui::theme::kTeal);
        painter.drawRoundedRect(box, 2.5, 2.5);
        dark_ui::drawCheckmark(painter, box, Qt::white, 1.9);
    }

    painter.restore();
}

}  // namespace

LeaderboardWidget::LeaderboardWidget(QWidget* parent) : QWidget(parent) {
    setFont(QFont("Quicksand", 10, QFont::Medium));
    setCursor(Qt::PointingHandCursor);
    setAttribute(Qt::WA_OpaquePaintEvent, true);
    layout = makeLayout();
}

void LeaderboardWidget::setRows(std::vector<LeaderboardRow> rows) {
    this->rows = std::move(rows);
    if (povSelectionEnabled && povMask_ != 0) {
        uint16_t aliveMask = 0;
        for (const auto& row : this->rows) {
            if (row.isAlive && row.playerId >= 0 && row.playerId < 16) {
                aliveMask |= static_cast<uint16_t>(1u << row.playerId);
            }
        }
        povMask_ &= aliveMask;
    }
    if (hoveredPovRow_ >= static_cast<int>(this->rows.size()) ||
        (hoveredPovRow_ >= 0 && !this->rows[hoveredPovRow_].isAlive)) {
        hoveredPovRow_ = -1;
    }
    updateCachedPlayerWidth();
    refreshSize();
    update();
}

void LeaderboardWidget::setScoreVisibility(bool showArmy, bool showLand) {
    if (this->showArmy == showArmy && this->showLand == showLand) {
        return;
    }
    this->showArmy = showArmy;
    this->showLand = showLand;
    refreshSize();
    update();
}

void LeaderboardWidget::setPovSelectionEnabled(bool enabled) {
    if (povSelectionEnabled == enabled) return;
    povSelectionEnabled = enabled;
    setMouseTracking(enabled);
    hoveredPovRow_ = -1;
    refreshSize();
    update();
}

void LeaderboardWidget::setPovMask(uint16_t mask) {
    if (povMask_ == mask) return;
    povMask_ = mask;
    update();
}

int LeaderboardWidget::povRowAt(const QPoint& pos) const noexcept {
    if (!povSelectionEnabled || pos.x() < 0 || pos.x() >= layout.pov ||
        pos.y() < layout.header || layout.row <= 0) {
        return -1;
    }
    const int rowIdx = (pos.y() - layout.header) / layout.row;
    return (rowIdx >= 0 && rowIdx < static_cast<int>(rows.size())) ? rowIdx
                                                                   : -1;
}

bool LeaderboardWidget::event(QEvent* event) {
    if (event->type() == QEvent::ToolTip && povSelectionEnabled) {
        auto* helpEvent = static_cast<QHelpEvent*>(event);
        const int rowIdx = povRowAt(helpEvent->pos());
        if (rowIdx >= 0 && rows[rowIdx].isAlive) {
            QToolTip::showText(
                helpEvent->globalPos(),
                QString("Toggle %1's perspective").arg(rows[rowIdx].playerName),
                this);
            return true;
        }
        QToolTip::hideText();
        event->ignore();
        return true;
    }
    return QWidget::event(event);
}

void LeaderboardWidget::paintEvent(QPaintEvent*) {
    ensureSkullPixmap();

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setRenderHint(QPainter::TextAntialiasing, true);

    const int playerColumnX = layout.pov;
    const int armyColumnX = playerColumnX + layout.player;
    const int landColumnX = armyColumnX + layout.army;

    // 1. Background
    painter.fillRect(rect(), Qt::white);

    // 2. Header
    QFont curFont = font();
    curFont.setBold(true);
    painter.setFont(curFont);
    painter.setPen(Qt::black);

    if (povSelectionEnabled && !collapsed) {
        painter.drawText(QRect(0, 0, layout.pov, layout.header),
                         Qt::AlignCenter, QStringLiteral("POV"));
    }
    if (!collapsed) {
        painter.drawText(QRect(playerColumnX, 0, layout.player, layout.header),
                         Qt::AlignCenter, QStringLiteral("Player"));
    }
    if (showArmy) {
        painter.drawText(QRect(armyColumnX, 0, layout.army, layout.header),
                         Qt::AlignCenter, QStringLiteral("Army"));
    }
    if (showLand) {
        painter.drawText(QRect(landColumnX, 0, layout.land, layout.header),
                         Qt::AlignCenter, QStringLiteral("Land"));
    }

    // 3. Body (text & icons)
    curFont.setBold(false);
    painter.setFont(curFont);

    const int rowCbSize =
        collapsed ? collapsedPovCheckboxSize : povCheckboxSize;
    int y = layout.header;
    for (int rowIdx = 0; rowIdx < static_cast<int>(rows.size()); ++rowIdx) {
        const auto& row = rows[rowIdx];
        if (povSelectionEnabled) {
            const bool checked =
                row.isAlive && row.playerId >= 0 && row.playerId < 16 &&
                (povMask_ & static_cast<uint16_t>(1u << row.playerId)) != 0;
            const QRectF box((layout.pov - rowCbSize) * 0.5,
                             y + (layout.row - rowCbSize) * 0.5, rowCbSize,
                             rowCbSize);
            drawPovCheckbox(painter, box, checked,
                            row.isAlive && rowIdx == hoveredPovRow_);
        }

        painter.fillRect(QRect(playerColumnX, y, layout.player, layout.row),
                         row.playerColor);
        painter.setPen(Qt::white);

        if (row.hasKill && !skullPixmap_.isNull()) {
            const int iconX =
                playerColumnX + (collapsed ? (layout.player - killIconSize) / 2
                                           : killIconLeftPadding);
            painter.drawPixmap(iconX, y + (layout.row - killIconSize) / 2,
                               skullPixmap_);
        }

        if (!collapsed) {
            const int textLeft =
                playerColumnX +
                (row.hasKill ? killIconLeftPadding + killIconSize : 0);
            painter.drawText(
                QRect(textLeft, y, playerColumnX + layout.player - textLeft,
                      layout.row),
                Qt::AlignCenter, row.playerName);
        }

        painter.setPen(Qt::black);
        if (showArmy) {
            painter.drawText(QRect(armyColumnX, y, layout.army, layout.row),
                             Qt::AlignCenter, QString::number(row.army));
        }
        if (showLand) {
            painter.drawText(QRect(landColumnX, y, layout.land, layout.row),
                             Qt::AlignCenter, QString::number(row.land));
        }
        y += layout.row;
    }

    // 4. Outer border (solid 2px strips to avoid QPen BevelJoin corner gaps)
    //    + precomputed interior grid lines
    const int w = width();
    const int h = height();
    painter.fillRect(0, 0, w, 2, Qt::black);
    painter.fillRect(0, h - 2, w, 2, Qt::black);
    painter.fillRect(0, 0, 2, h, Qt::black);
    painter.fillRect(w - 2, 0, 2, h, Qt::black);

    if (!gridLines_.isEmpty()) {
        painter.setPen(QPen(Qt::black, 2));
        painter.drawLines(gridLines_);
    }

    // 5. Dead player overlays (cover full row including POV column)
    deadPlayerRects_.clear();
    y = layout.header;
    for (const auto& row : rows) {
        if (!row.isAlive) {
            deadPlayerRects_.append(QRect(0, y, width(), layout.row));
        }
        y += layout.row;
    }
    if (!deadPlayerRects_.isEmpty()) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 153));
        painter.drawRects(deadPlayerRects_);
    }
}

void LeaderboardWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        const int rowIdx = povRowAt(event->pos());
        if (rowIdx >= 0) {
            if (rows[rowIdx].isAlive) {
                const index_t pid = rows[rowIdx].playerId;
                if (pid >= 0 && pid < 16) {
                    povMask_ ^= static_cast<uint16_t>(1u << pid);
                    update();
                    emit povMaskChanged(povMask_);
                }
            }
            event->accept();
            return;
        }

        collapsed = !collapsed;
        hoveredPovRow_ = -1;
        refreshSize();
        update();
        event->accept();
        return;
    }

    QWidget::mousePressEvent(event);
}

void LeaderboardWidget::mouseMoveEvent(QMouseEvent* event) {
    if (povSelectionEnabled) {
        const int rowIdx = povRowAt(event->pos());
        const bool onDeadPov = rowIdx >= 0 && !rows[rowIdx].isAlive;
        setCursor(onDeadPov ? Qt::ArrowCursor : Qt::PointingHandCursor);

        const int nextHover =
            (rowIdx >= 0 && rows[rowIdx].isAlive) ? rowIdx : -1;
        if (nextHover != hoveredPovRow_) {
            hoveredPovRow_ = nextHover;
            update();
        }
    }
    QWidget::mouseMoveEvent(event);
}

void LeaderboardWidget::leaveEvent(QEvent* event) {
    if (hoveredPovRow_ != -1) {
        hoveredPovRow_ = -1;
        update();
    }
    setCursor(Qt::PointingHandCursor);
    QWidget::leaveEvent(event);
}

void LeaderboardWidget::updateCachedPlayerWidth() {
    bool dirty = (rows.size() != cachedNameCount_);
    for (const auto& row : rows) {
        if (row.playerId < 0 || row.playerId >= 16) {
            dirty = true;
            break;
        }
        if (cachedNamesById_[row.playerId] != row.playerName) {
            dirty = true;
        }
    }
    if (!dirty) return;

    cachedNameCount_ = rows.size();
    cachedNamesById_.fill(QString());

    const QFontMetrics metrics(font());
    int playerWidth = metrics.horizontalAdvance(QStringLiteral("Player"));
    for (const auto& row : rows) {
        if (row.playerId >= 0 && row.playerId < 16) {
            cachedNamesById_[row.playerId] = row.playerName;
        }
        playerWidth =
            std::max(playerWidth, metrics.horizontalAdvance(row.playerName));
    }
    cachedExpandedPlayerWidth_ =
        std::clamp(playerWidth + horizontalPadding * 2, 140, 260);
}

void LeaderboardWidget::refreshSize() {
    layout = makeLayout();
    const int rowCount = static_cast<int>(rows.size());
    const QSize preferredSize(layout.width(), layout.height(rowCount));
    if (preferredSize != size()) {
        setFixedSize(preferredSize);
        emit preferredSizeChanged();
    }
    if (layout != cachedGridLayout_ || rowCount != cachedGridRowCount_) {
        rebuildGridLines();
    }
}

void LeaderboardWidget::rebuildGridLines() {
    const int rowCount = static_cast<int>(rows.size());
    cachedGridLayout_ = layout;
    cachedGridRowCount_ = rowCount;

    const int w = layout.width();
    const int h = layout.height(rowCount);
    const int playerColumnX = layout.pov;
    const int armyColumnX = playerColumnX + layout.player;
    const int landColumnX = armyColumnX + layout.army;

    gridLines_.clear();
    gridLines_.reserve(rowCount + 4);
    gridLines_.append(QLine(0, layout.header, w, layout.header));
    for (int r = 1; r < rowCount; ++r) {
        const int lineY = layout.header + r * layout.row;
        gridLines_.append(QLine(0, lineY, w, lineY));
    }
    if (povSelectionEnabled) {
        gridLines_.append(QLine(playerColumnX, 0, playerColumnX, h));
    }
    if (showArmy) {
        gridLines_.append(QLine(armyColumnX, 0, armyColumnX, h));
    }
    if (showLand) {
        gridLines_.append(QLine(landColumnX, 0, landColumnX, h));
    }
}

void LeaderboardWidget::ensureSkullPixmap() {
    const qreal dpr = devicePixelRatioF();
    if (!skullPixmap_.isNull() && qFuzzyCompare(skullPixmapDpr_, dpr)) return;

    skullPixmapDpr_ = dpr;
    const int phys =
        std::max(1, static_cast<int>(std::ceil(killIconSize * dpr)));
    skullPixmap_ = QPixmap(phys, phys);
    skullPixmap_.setDevicePixelRatio(dpr);
    skullPixmap_.fill(Qt::transparent);

    QSvgRenderer renderer(QStringLiteral(":/images/svg/skull.svg"));
    QPainter p(&skullPixmap_);
    renderer.render(&p, QRectF(0, 0, killIconSize, killIconSize));
}

LeaderboardWidget::Layout LeaderboardWidget::makeLayout() const {
    const QFontMetrics metrics(font());
    QFont headerFont = font();
    headerFont.setBold(true);
    const QFontMetrics headerMetrics(headerFont);

    if (!collapsed) {
        const int povWidth = povSelectionEnabled
                                 ? std::max(42, headerMetrics.horizontalAdvance(
                                                    QStringLiteral("POV")) +
                                                    horizontalPadding)
                                 : 0;
        return {povWidth,
                cachedExpandedPlayerWidth_,
                showArmy ? scoreColumnWidth : 0,
                showLand ? scoreColumnWidth : 0,
                headerHeight,
                rowHeight};
    }

    bool hasKill = false;
    int armyWidth = headerMetrics.horizontalAdvance(QStringLiteral("Army"));
    int landWidth = headerMetrics.horizontalAdvance(QStringLiteral("Land"));
    for (const auto& row : rows) {
        hasKill |= row.hasKill;
        if (showArmy) {
            armyWidth =
                std::max(armyWidth,
                         metrics.horizontalAdvance(QString::number(row.army)));
        }
        if (showLand) {
            landWidth =
                std::max(landWidth,
                         metrics.horizontalAdvance(QString::number(row.land)));
        }
    }

    return {
        povSelectionEnabled ? povCollapsedWidth : 0,
        std::max(collapsedColorStripWidth,
                 hasKill ? killIconSize + collapsedHorizontalPadding * 2 : 0),
        showArmy ? armyWidth + collapsedHorizontalPadding * 2 : 0,
        showLand ? landWidth + collapsedHorizontalPadding * 2 : 0,
        std::max(collapsedHeaderHeight,
                 headerMetrics.height() + collapsedVerticalPadding * 2),
        std::max({collapsedRowHeight,
                  metrics.height() + collapsedVerticalPadding * 2,
                  killIconSize + collapsedVerticalPadding * 2})};
}
