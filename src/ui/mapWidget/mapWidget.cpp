// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mapWidget.h"

#include <QApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QNativeGestureEvent>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

MapWidget::MapWidget(QWidget* parent, int width, int height, bool focusEnabled,
                     int fitMargin)
    : QWidget(parent), fitMargin(fitMargin) {
    setMouseTracking(true);
    setAttribute(Qt::WA_AcceptTouchEvents, true);
    setFocusEnabled(focusEnabled);
    realloc(width, height);
}

bool MapWidget::event(QEvent* event) {
    if (event->type() == QEvent::NativeGesture &&
        handleNativeGesture(static_cast<QNativeGestureEvent*>(event))) {
        return true;
    }

    return QWidget::event(event);
}

void MapWidget::setMapWidth(int w) {
    if (w == _mapWidth) return;

    if (_mapWidth > 0 && _mapHeight > 0) {
        std::vector<DisplayTile> newTiles(_mapHeight * w);
        int copyW = std::min(w, _mapWidth);
        for (int r = 0; r < _mapHeight; ++r) {
            auto first = displayTiles.begin() + r * _mapWidth;
            std::move(first, first + copyW, newTiles.begin() + r * w);
        }
        displayTiles = std::move(newTiles);
    } else {
        displayTiles.resize(_mapHeight * w);
    }

    _mapWidth = w;
    update();
}

void MapWidget::setMapHeight(int h) {
    if (h == _mapHeight) return;
    _mapHeight = h;
    displayTiles.resize(h * _mapWidth);
    update();
}

void MapWidget::realloc(int w, int h) {
    _mapWidth = w, _mapHeight = h;
    displayTiles.resize(h * w);
    setMinimumSize(2 * fitMargin + w, 2 * fitMargin + h);
    update();
}

void MapWidget::fitCenter() {
    const qreal mapPixelWidth = mapWidth() * cellSize,
                mapPixelHeight = mapHeight() * cellSize;
    const qreal availableWidth = width() - 2 * fitMargin,
                availableHeight = height() - 2 * fitMargin;

    if (availableWidth <= 0 || availableHeight <= 0) return;

    scale = std::min(availableWidth / mapPixelWidth,
                     availableHeight / mapPixelHeight);

    minScale = std::min(defaultMinScale, scale * 0.8);
    maxScale = std::max(defaultMaxScale, scale * 1.2);

    offset.setX((width() - mapPixelWidth * scale) * 0.5);
    offset.setY((height() - mapPixelHeight * scale) * 0.5);

    update();
}

void MapWidget::zoomIn() {
    zoomAt(QPointF(width() * 0.5, height() * 0.5), zoomFactor);
}

void MapWidget::zoomOut() {
    zoomAt(QPointF(width() * 0.5, height() * 0.5), 1.0 / zoomFactor);
}

static void drawArrow(QPainter& painter, const QPointF& p1, int dx, int dy,
                      qreal length, qreal width,
                      const QColor& foreground = Qt::white) {
    // 1. Calculate geometry
    QPointF arrowEnd(p1.x() + dx * length, p1.y() + dy * length);

    constexpr qreal lnScale = std::numbers::sqrt2 / 6.0;
    const qreal C = length * lnScale;
    const qreal c_dx = C * dx;
    const qreal c_dy = C * dy;

    QPointF left(arrowEnd.x() - c_dx + c_dy, arrowEnd.y() - c_dy - c_dx);
    QPointF right(arrowEnd.x() - c_dx - c_dy, arrowEnd.y() - c_dy + c_dx);

    QPainterPath path;
    path.moveTo(p1);
    path.lineTo(arrowEnd);
    path.moveTo(left);
    path.lineTo(arrowEnd);
    path.lineTo(right);

    // 2. Draw Outline
    QPen outlinePen(QColor(0, 0, 0, 80));
    outlinePen.setWidthF(width * 2.0);
    outlinePen.setCapStyle(Qt::RoundCap);
    outlinePen.setJoinStyle(Qt::RoundJoin);

    painter.setPen(outlinePen);
    painter.drawPath(path);

    // 3. Draw Main Body (Foreground)
    QPen mainPen(foreground);
    mainPen.setWidthF(width);
    mainPen.setCapStyle(Qt::RoundCap);
    mainPen.setJoinStyle(Qt::RoundJoin);

    painter.setPen(mainPen);
    painter.drawPath(path);
}

static constexpr const char* kTileSvgPaths[11] = {
    ":/images/svg/crown.svg",    nullptr,
    ":/images/svg/mountain.svg", ":/images/svg/city.svg",
    ":/images/svg/swamp.svg",    ":/images/svg/desert.svg",
    ":/images/svg/lookout.svg",  ":/images/svg/observatory.svg",
    ":/images/svg/obstacle.svg", ":/images/svg/light.svg",
    ":/images/svg/light.svg",
};

QPixmap& MapWidget::getPixmapCache(int cacheId, int physicalSize) {
    QPixmap& px = pixmapCache[cacheId];
    if (px.width() == physicalSize) return px;

    px = QPixmap(physicalSize, physicalSize);
    px.setDevicePixelRatio(1.0);
    px.fill(Qt::transparent);

    if (const char* path = kTileSvgPaths[cacheId]) {
        QPainter p(&px);
        p.setRenderHint(QPainter::Antialiasing);
        QSvgRenderer renderer(QString::fromLatin1(path));
        renderer.render(&p, QRectF(0, 0, physicalSize, physicalSize));
    }
    return px;
}

QPixmap& MapWidget::getTextPixmap(const QString& text, qreal physicalScale,
                                  int physicalSize) {
    QPixmap& px = textPixmapCache[text];
    if (!px.isNull()) return px;

    px = QPixmap(physicalSize, physicalSize);
    px.setDevicePixelRatio(1.0);
    px.fill(Qt::transparent);

    const qreal dpr = devicePixelRatioF();
    const qreal scale = physicalScale / dpr;

    // Font height on screen = cell height * ratio, bounded by min/max
    qreal targetFontHeight = std::clamp(cellSize * scale * fontHeightRatio,
                                        minFontPixelSize, maxFontPixelSize);
    int fontPixelSize =
        std::max(1, static_cast<int>(std::lround(targetFontHeight * dpr)));

    QFont font(QStringLiteral("Quicksand"));
    font.setPixelSize(fontPixelSize);

    // Truncate text if too wide, keeping at least 1 character
    QFontMetrics fm(font);
    QString displayText;
    if (text.size() <= 1) {
        displayText = text;
    } else {
        displayText = fm.elidedText(text, Qt::ElideRight, physicalSize);
        if (!displayText.startsWith(text[0])) {
            displayText = text[0] + displayText;
        }
    }

    QPainter p(&px);
    p.setRenderHints(QPainter::Antialiasing | QPainter::TextAntialiasing);
    p.setPen(Qt::white);
    p.setFont(font);

    p.drawText(px.rect(), Qt::AlignCenter, displayText);
    return px;
}

void MapWidget::paintEvent(QPaintEvent*) {
    // Constants
    const int h = _mapHeight, w = _mapWidth;
    const qreal dpr = devicePixelRatioF();
    constexpr QColor bgColor(57, 57, 57);

    // Compute geometry
    constexpr qreal padding = cellSize * paddingFactor;
    const qreal cellPixelSize = cellSize * scale;
    const qreal physicalScale = scale * dpr;
    const qreal invScale = 1.0 / physicalScale;
    const int physicalCellSize =
        std::max(1, static_cast<int>(std::lround(cellPixelSize * dpr)));

    const int bigPhysicalSize =
        std::max(1, static_cast<int>(
                        std::lround((cellSize - padding * 2) * physicalScale)));
    const int smallPhysicalSize = std::max(
        1, static_cast<int>(std::lround(0.2 * cellSize * physicalScale)));
    const QRect bigRect(0, 0, bigPhysicalSize, bigPhysicalSize),
        smallRect(0, 0, smallPhysicalSize, smallPhysicalSize),
        textRect(0, 0, physicalCellSize, physicalCellSize);

    // Visible grid range
    const int startCol =
        std::max(0, static_cast<int>(-offset.x() / cellPixelSize));
    const int startRow =
        std::max(0, static_cast<int>(-offset.y() / cellPixelSize));
    const int endCol = std::min(
        w - 1, static_cast<int>((-offset.x() + width()) / cellPixelSize) + 1);
    const int endRow = std::min(
        h - 1, static_cast<int>((-offset.y() + height()) / cellPixelSize) + 1);

    // Chunks for batched rendering
    bgRects.clear();
    borderRects.clear();
    for (auto& chunk : tileChunks) chunk.clear();
    textChunks.clear();

    // Populate chunks
    static const QString halfArmyText = QStringLiteral("50%");
    for (int r = startRow; r <= endRow; ++r) {
        for (int c = startCol; c <= endCol; ++c) {
            const DisplayTile& tile = tileAt(r, c);
            QRectF cell(c * cellSize, r * cellSize, cellSize, cellSize);
            QPointF center((c + 0.5) * cellSize, (r + 0.5) * cellSize);

            if (tile.color != bgColor) bgRects[tile.color.rgba()].append(cell);
            if (tile.displayBorders) borderRects.append(cell);

            if (tile.type != TILE_BLANK) {
                tileChunks[tile.type].append(QPainter::PixmapFragment::create(
                    center, bigRect, invScale, invScale));
            }

            const QString& displayText =
                (takingHalfArmy && r == focusRow && c == focusCol)
                    ? halfArmyText
                    : tile.text;

            if (tile.lightIcon) {
                if (tile.type == TILE_BLANK && displayText.isEmpty()) {
                    tileChunks[9].append(QPainter::PixmapFragment::create(
                        center, bigRect, invScale, invScale));
                } else {
                    QPointF smallCenter(
                        c * cellSize + 0.5 * padding + 0.1 * cellSize,
                        r * cellSize + 0.5 * padding + 0.1 * cellSize);
                    tileChunks[10].append(QPainter::PixmapFragment::create(
                        smallCenter, smallRect, invScale, invScale));
                }
            }

            if (!displayText.isEmpty()) {
                textChunks[displayText].append(QPainter::PixmapFragment::create(
                    center, textRect, invScale, invScale));
            }
        }
    }

    // Initialize painter
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.translate(offset);
    painter.scale(scale, scale);

    // Background & Borders
    painter.setRenderHint(QPainter::Antialiasing, false);

    painter.setPen(Qt::NoPen);
    painter.fillRect(QRectF(startCol * cellSize, startRow * cellSize,
                            (endCol - startCol + 1) * cellSize,
                            (endRow - startRow + 1) * cellSize),
                     bgColor);
    for (const auto& [color, rects] : bgRects.asKeyValueRange()) {
        painter.setBrush(QColor::fromRgba(color));
        painter.drawRects(rects);
    }

    QPen borderPen(Qt::black, 1.0);
    borderPen.setCosmetic(true);
    painter.setPen(borderPen);
    painter.setBrush(Qt::NoBrush);
    painter.drawRects(borderRects);

    // Tiles & Lights
    for (int i = 0; i < 11; ++i) {
        if (!tileChunks[i].isEmpty()) {
            QPixmap& px = getPixmapCache(
                i, (i == 10 ? smallPhysicalSize : bigPhysicalSize));
            painter.drawPixmapFragments(tileChunks[i].constData(),
                                        tileChunks[i].size(), px);
        }
    }

    // Texts
    if (!qFuzzyCompare(physicalScale, lastPhysicalScale)) {
        textPixmapCache.clear();
        lastPhysicalScale = physicalScale;
    }

    for (const auto& [text, fragments] : textChunks.asKeyValueRange()) {
        QPixmap& px = getTextPixmap(text, physicalScale, physicalCellSize);
        painter.drawPixmapFragments(fragments.constData(), fragments.size(),
                                    px);
    }

    // Focus
    painter.setRenderHint(QPainter::Antialiasing, true);
    if (focusRow != -1) {
        // adjacent dark overlays
        static const QPair<int, int> dir[4] = {
            {-1, 0}, {1, 0}, {0, -1}, {0, 1}};
        QVector<QRectF> overlays;
        for (const auto& [dx, dy] : dir) {
            int nr = focusRow + dx, nc = focusCol + dy;
            if (0 <= nr && nr < h && 0 <= nc && nc < w) {
                overlays.emplaceBack(nc * cellSize, nr * cellSize, cellSize,
                                     cellSize);
            }
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(34, 34, 34, 153));
        painter.drawRects(overlays);

        // focus outline
        QPen focusPen(Qt::white, 1.5);
        focusPen.setCosmetic(true);
        painter.setPen(focusPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawRect(QRectF(focusCol * cellSize, focusRow * cellSize,
                                cellSize, cellSize));
    }

    // Move queue
    auto drawMoveList = [&](const auto& moves, const QColor& color) {
        for (const auto& move : moves) {
            if (move.type != MoveType::MOVE_ARMY) continue;
            const int r1 = move.from.x - 1, c1 = move.from.y - 1;
            const int r2 = move.to.x - 1, c2 = move.to.y - 1;
            if ((startRow <= r1 && r1 <= endRow && startCol <= c1 &&
                 c1 <= endCol) ||
                (startRow <= r2 && r2 <= endRow && startCol <= c2 &&
                 c2 <= endCol)) {
                const QPointF p1((c1 + 0.5) * cellSize, (r1 + 0.5) * cellSize);
                drawArrow(painter, p1, c2 - c1, r2 - r1, cellSize * 0.3,
                          1.5 / scale, color);
            }
        }
    };

    if (moveQueue != nullptr && !moveQueue->empty()) {
        drawMoveList(*moveQueue, Qt::white);
    }
    for (const MoveOverlay& overlay : moveOverlays) {
        if (!overlay.moves.empty()) {
            drawMoveList(overlay.moves, overlay.color);
        }
    }

    // Text cache - prevent memory bloat
    qsizetype maxCacheSize =
        std::max(2 * textChunks.size(), static_cast<qsizetype>(w * h) / 5);
    if (textPixmapCache.size() > maxCacheSize) {
        textPixmapCache.clear();
    }
}

void MapWidget::zoomAt(const QPointF& widgetPos, qreal zoomMultiplier) {
    if (zoomMultiplier <= 0.0) return;

    const qreal previousScale = scale;
    const qreal nextScale =
        std::clamp(previousScale * zoomMultiplier, minScale, maxScale);
    if (qFuzzyCompare(previousScale, nextScale)) return;

    const QPointF anchor = (widgetPos - offset) / previousScale;
    scale = nextScale;
    offset = widgetPos - anchor * scale;
    update();
}

bool MapWidget::handleNativeGesture(QNativeGestureEvent* event) {
    if (event->gestureType() != Qt::ZoomNativeGesture) return false;
    zoomAt(event->position(), std::exp(event->value()));
    event->accept();
    return true;
}

void MapWidget::wheelEvent(QWheelEvent* event) {
    if (!event->pixelDelta().isNull() || event->phase() != Qt::NoScrollPhase) {
        const QPointF panDelta = event->pixelDelta();
        offset +=
            panDelta.isNull() ? QPointF(event->angleDelta()) / 8.0 : panDelta;
        update();
        event->accept();
        return;
    }

    const int delta = event->angleDelta().y();
    if (delta == 0) {
        event->ignore();
        return;
    }

    const qreal zoomMultiplier = delta > 0 ? zoomFactor : 1.0 / zoomFactor;
    zoomAt(event->position(), zoomMultiplier);
    event->accept();
}

void MapWidget::mousePressEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        leftMouseDown = true;
        leftMousePressPos = lastMousePos = event->pos();
    } else if (event->button() == Qt::RightButton) {
        rightMouseDown = true;
        QPoint gridPos = mapToGrid(event->pos());
        if (isValidGridPos(gridPos)) {
            emit cellClicked(gridPos.y(), gridPos.x());
            lastRightClickGrid = gridPos;
        }
    }
}

void MapWidget::mouseMoveEvent(QMouseEvent* event) {
    if (leftMouseDown) {
        if (!leftMouseDragging) {
            static const int dragThreshold = QApplication::startDragDistance();
            if ((event->pos() - leftMousePressPos).manhattanLength() >=
                dragThreshold) {
                leftMouseDragging = true;
                setCursor(Qt::ClosedHandCursor);
                lastMousePos = event->pos();
            }
            return;
        }
        QPoint delta = event->pos() - lastMousePos;
        offset += delta;
        lastMousePos = event->pos();
        update();
    } else if (rightMouseDown) {
        QPoint gridPos = mapToGrid(event->pos());
        if (isValidGridPos(gridPos) && gridPos != lastRightClickGrid) {
            emit cellClicked(gridPos.y(), gridPos.x());
            lastRightClickGrid = gridPos;
        }
    }
}

void MapWidget::mouseReleaseEvent(QMouseEvent* event) {
    if (event->button() == Qt::LeftButton) {
        leftMouseDown = false;
        if (leftMouseDragging) {
            leftMouseDragging = false;
            setCursor(Qt::ArrowCursor);
        } else if (focusPolicy() == Qt::NoFocus) {
            // When focus is disabled, emit signal for left click
            QPoint gridPos = mapToGrid(event->pos());
            if (isValidGridPos(gridPos)) {
                emit cellClicked(gridPos.y(), gridPos.x());
            }
        } else {
            QPoint gridPos = mapToGrid(event->pos());
            if (isValidGridPos(gridPos)) {
                // important: transpose coordinates here
                focusRow = gridPos.y();
                focusCol = gridPos.x();
            } else {
                focusRow = focusCol = -1;
            }
            takingHalfArmy = false;
            update();
        }
    } else if (event->button() == Qt::RightButton) {
        rightMouseDown = false;
        lastRightClickGrid = QPoint(-1, -1);
    }
}

QPoint MapWidget::mapToGrid(const QPoint& pos) const noexcept {
    const QPointF scaledPos = (pos - offset) / scale;
    return {static_cast<int>(scaledPos.x() / cellSize),
            static_cast<int>(scaledPos.y() / cellSize)};
}

void MapWidget::setFocusEnabled(bool enabled) {
    if (enabled) {
        setFocusPolicy(Qt::StrongFocus);
    } else {
        setFocusPolicy(Qt::NoFocus);
        focusRow = focusCol = -1;
        takingHalfArmy = false;
        update();
    }
}

void MapWidget::keyPressEvent(QKeyEvent* event) {
    int key = event->key();
    switch (key) {
        case Qt::Key_C: fitCenter(); return;
        case Qt::Key_Space:
            focusRow = focusCol = -1;
            takingHalfArmy = false;
            update();
            return;
        case Qt::Key_0: zoomIn(); return;
        case Qt::Key_9: zoomOut(); return;
    }

    if (moveQueue) {
        switch (key) {
            case Qt::Key_Q:
                moveQueue->clear();
                update();
                return;
            case Qt::Key_E:
                if (!moveQueue->empty()) {
                    Coord fromTile = moveQueue->back().from;
                    moveQueue->pop_back();
                    focusRow = fromTile.x - 1;
                    focusCol = fromTile.y - 1;
                    takingHalfArmy = false;
                    update();
                }
                return;
            case Qt::Key_Z:
                if (focusRow != -1) {
                    if (takingHalfArmy ||
                        !isImpassableTile(tileAt(focusRow, focusCol).type)) {
                        takingHalfArmy = !takingHalfArmy;
                        update();
                    }
                }
                return;
        }
    }

    if (focusRow != -1 && focusCol != -1) {
        int oldRow = focusRow, oldCol = focusCol;
        switch (key) {
            case Qt::Key_Left:
            case Qt::Key_A:
            case Qt::Key_J:
                if (focusCol == 0) return;
                focusCol--;
                break;
            case Qt::Key_Right:
            case Qt::Key_D:
            case Qt::Key_L:
                if (focusCol == mapWidth() - 1) return;
                focusCol++;
                break;
            case Qt::Key_Up:
            case Qt::Key_W:
            case Qt::Key_I:
                if (focusRow == 0) return;
                focusRow--;
                break;
            case Qt::Key_Down:
            case Qt::Key_S:
            case Qt::Key_K:
                if (focusRow == mapHeight() - 1) return;
                focusRow++;
                break;
            default: QWidget::keyPressEvent(event); return;
        }
        bool noMoveMask = event->modifiers() & Qt::ShiftModifier;
        if (!noMoveMask && (key < Qt::Key_I || key > Qt::Key_L)) {
            if (isImpassableTile(tileAt(focusRow, focusCol).type)) {
                focusRow = oldRow;
                focusCol = oldCol;
                return;
            }
            if (moveQueue) {
                moveQueue->emplace_back(
                    MoveType::MOVE_ARMY, Coord(oldRow + 1, oldCol + 1),
                    Coord(focusRow + 1, focusCol + 1), takingHalfArmy);
            }
        }
        takingHalfArmy = false;
        update();
    } else {
        QWidget::keyPressEvent(event);
    }
}

void MapWidget::bindMoveQueue(std::deque<Move>* queue) {
    moveQueue = queue;
    if (moveQueue == nullptr) takingHalfArmy = false;
    update();
}

void MapWidget::setMoveOverlays(std::vector<MoveOverlay> overlays) {
    moveOverlays = std::move(overlays);
    update();
}

void MapWidget::clearMoveOverlays() {
    if (moveOverlays.empty()) return;
    moveOverlays.clear();
    update();
}

void MapWidget::setFocusCell(int r, int c) {
    if (focusRow != r || focusCol != c) takingHalfArmy = false;
    focusRow = r, focusCol = c;
    update();
}

void MapWidget::centerOnCell(int r, int c) {
    if (focusRow != r || focusCol != c) takingHalfArmy = false;
    focusRow = r, focusCol = c;
    qreal cellPixelSize = cellSize * scale;
    QPointF cellCenter((c + 0.5) * cellPixelSize, (r + 0.5) * cellPixelSize);
    QPointF widgetCenter(width() * 0.5, height() * 0.5);
    offset = widgetCenter - cellCenter;
    update();
}

void MapWidget::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    fitCenter();
}
