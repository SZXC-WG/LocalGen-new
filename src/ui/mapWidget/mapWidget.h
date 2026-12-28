// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QEvent>
#include <QHash>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QPixmap>
#include <QPoint>
#include <QRectF>
#include <QString>
#include <QVector>
#include <QWidget>
#include <deque>
#include <span>
#include <vector>

#include "core/move.hpp"
#include "core/tile.hpp"

struct DisplayTile {
    tile_type_e type = TILE_BLANK;
    QColor color{220, 220, 220};  // Default color for TILE_BLANK
    QString text;
    bool lightIcon = false;
    bool displayBorders = true;
};

struct MoveOverlay {
    QColor color = Qt::white;
    std::span<const Move> moves;
};

class MapWidget : public QWidget {
    Q_OBJECT

   public:
    explicit MapWidget(QWidget* parent, int w, int h, bool focusEnabled = true,
                       int fitMargin = 25);

    void setFocusEnabled(bool enabled);
    DisplayTile& tileAt(int r, int c) noexcept {
        return displayTiles[r * _mapWidth + c];
    }
    const DisplayTile& tileAt(int r, int c) const noexcept {
        return displayTiles[r * _mapWidth + c];
    }

    int mapWidth() const noexcept { return _mapWidth; }
    int mapHeight() const noexcept { return _mapHeight; }

    void setMapWidth(int w);
    void setMapHeight(int h);
    void realloc(int w, int h);

    void fitCenter();
    void zoomIn();
    void zoomOut();

    void bindMoveQueue(std::deque<Move>* queue);
    void setMoveOverlays(std::vector<MoveOverlay> overlays);
    void clearMoveOverlays();
    void setFocusCell(int r, int c);
    void centerOnCell(int r, int c);

   signals:
    void cellClicked(int r, int c);

   protected:
    bool event(QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

   private:
    // Helper functions
    QPoint mapToGrid(const QPoint& pos) const noexcept;
    void zoomAt(const QPointF& widgetPos, qreal zoomMultiplier);
    bool handleNativeGesture(QNativeGestureEvent* event);

    constexpr bool isValidGridPos(int x, int y) const noexcept {
        return x >= 0 && x < mapWidth() && y >= 0 && y < mapHeight();
    }
    constexpr bool isValidGridPos(const QPoint& pos) const noexcept {
        return isValidGridPos(pos.x(), pos.y());
    }

    QPixmap& getPixmapCache(int cacheId, int physicalSize);
    QPixmap& getTextPixmap(const QString& text, qreal physicalScale,
                           int physicalSize);

    // Constants
    static constexpr qreal cellSize = 32.0, zoomFactor = 1.1,
                           paddingFactor = 0.109375;
    static constexpr qreal defaultMinScale = 0.3679, defaultMaxScale = 7.389;
    static constexpr qreal minFontPixelSize = 8.0, maxFontPixelSize = 18.0,
                           fontHeightRatio = 0.375;
    const int fitMargin;

    // Allowed scale range - adjusted dynamically based on map size
    qreal minScale = defaultMinScale, maxScale = defaultMaxScale;

    // State variables
    int focusRow = -1, focusCol = -1;
    bool takingHalfArmy = false;

    qreal scale = 1.0;
    QPointF offset{0, 0};
    bool leftMouseDown = false, leftMouseDragging = false;
    bool rightMouseDown = false;
    QPoint leftMousePressPos, lastMousePos;
    QPoint lastRightClickGrid{-1, -1};

    int _mapWidth = 0, _mapHeight = 0;
    std::vector<DisplayTile> displayTiles;
    std::deque<Move>* moveQueue = nullptr;
    std::vector<MoveOverlay> moveOverlays;

    // Cached rendering data
    QPixmap pixmapCache[11];  // 0-8: TILE_SPAWN to TILE_OBSTACLE;
                              // 9-10: light (full/small)
    QHash<QString, QPixmap> textPixmapCache;
    qreal lastPhysicalScale = -1.0;

    // Chunks for batched rendering
    // defined here to reduce heap allocations during paintEvent
    QHash<uint, QVector<QRectF>> bgRects;
    QVector<QRectF> borderRects;
    QVector<QPainter::PixmapFragment> tileChunks[11];
    QHash<QString, QVector<QPainter::PixmapFragment>> textChunks;
};
