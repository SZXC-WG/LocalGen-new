// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QLine>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QVector>
#include <QWidget>
#include <array>
#include <cstdint>
#include <vector>

#include "core/utils.hpp"

class QEvent;
class QMouseEvent;

struct LeaderboardRow {
    QString playerName;
    army_t army = 0;
    QColor playerColor;
    int land = 0;
    bool hasKill = false;
    bool isAlive = true;
    index_t playerId = -1;
};

class LeaderboardWidget : public QWidget {
    Q_OBJECT

   public:
    explicit LeaderboardWidget(QWidget* parent = nullptr);
    void setRows(std::vector<LeaderboardRow> rows);
    void setScoreVisibility(bool showArmy, bool showLand);
    void setPovSelectionEnabled(bool enabled);
    void setPovMask(uint16_t mask);
    uint16_t povMask() const noexcept { return povMask_; }

   signals:
    void preferredSizeChanged();
    void povMaskChanged(uint16_t mask);

   protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

   private:
    struct Layout {
        int pov = 0, player = 0, army = 0, land = 0, header = 0, row = 0;
        constexpr int width() const noexcept {
            return pov + player + army + land;
        }
        constexpr int height(int rowCount) const noexcept {
            return header + rowCount * row;
        }
        constexpr bool operator==(const Layout&) const noexcept = default;
    };

    int povRowAt(const QPoint& pos) const noexcept;
    void updateCachedPlayerWidth();
    void refreshSize();
    void rebuildGridLines();
    void ensureSkullPixmap();
    Layout makeLayout() const;

    std::vector<LeaderboardRow> rows;
    Layout layout;
    QVector<QLine> gridLines_;
    QVector<QRect> deadPlayerRects_;
    QPixmap skullPixmap_;
    qreal skullPixmapDpr_ = -1.0;

    std::array<QString, 16> cachedNamesById_{};
    std::size_t cachedNameCount_ = 0;
    int cachedExpandedPlayerWidth_ = 140;
    int cachedGridRowCount_ = -1;
    Layout cachedGridLayout_{};

    int hoveredPovRow_ = -1;
    bool collapsed = false;
    bool showArmy = true;
    bool showLand = true;
    bool povSelectionEnabled = false;
    uint16_t povMask_ = 0;

    static constexpr int headerHeight = 30, collapsedHeaderHeight = 24;
    static constexpr int rowHeight = 28, collapsedRowHeight = 22;
    static constexpr int scoreColumnWidth = 72, horizontalPadding = 12;
    static constexpr int collapsedHorizontalPadding = 6,
                         collapsedVerticalPadding = 3,
                         collapsedColorStripWidth = 14;
    static constexpr int povCheckboxSize = 14, collapsedPovCheckboxSize = 12,
                         povCollapsedWidth = 26;
    static constexpr int killIconSize = 12, killIconLeftPadding = 6;
};
