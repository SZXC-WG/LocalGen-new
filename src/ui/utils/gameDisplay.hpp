// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QFrame>
#include <QHBoxLayout>
#include <QPushButton>
#include <QSize>
#include <QString>
#include <algorithm>
#include <variant>
#include <vector>

#include "../chatBoxWidget/chatBoxWidget.h"
#include "../leaderboardWidget/leaderboardWidget.h"
#include "../mapWidget/mapWidget.h"
#include "core/game.hpp"
#include "core/message.hpp"
#include "core/tile.hpp"
#include "core/utils.hpp"
#include "darkWidgets.hpp"

namespace game_display {

inline QColor playerColor(index_t playerId) {
    static const QColor palette[16] = {
        "#FF0000", "#2792FF", "#008000", "#008080", "#FF7010", "#F032E6",
        "#800080", "#9B0101", "#B3AC32", "#9A5E24", "#1031FF", "#594CA5",
        "#85A91C", "#F87375", "#B47FCA", "#B49971"};
    if (playerId < 0) return QColor(128, 128, 128);
    return palette[playerId % 16];
}

inline DisplayTile toDisplayTile(const TileView& tile) {
    DisplayTile display;
    display.type = tile.type;
    if (!tile.visible) {
        const int shade = tile.type == TILE_SWAMP ? 128 : 57;
        display.color.setRgb(shade, shade, shade);
        display.displayBorders = false;
        return display;
    }
    if (tile.occupier >= 0) {
        display.color = playerColor(tile.occupier);
    } else {
        switch (tile.type) {
            case TILE_MOUNTAIN:
            case TILE_LOOKOUT:
            case TILE_OBSERVATORY:
            case TILE_OBSTACLE:    display.color.setRgb(187, 187, 187); break;
            case TILE_SWAMP:
            case TILE_CITY:        display.color.setRgb(128, 128, 128); break;
            default:               display.color.setRgb(220, 220, 220); break;
        }
    }
    if (tile.army != 0 || tile.type == TILE_CITY) {
        display.text = QString::number(tile.army);
        if (tile.occupier == -1 && tile.type == TILE_NEUTRAL) {
            display.color.setRgb(128, 128, 128);
        }
    }
    return display;
}

inline void applyBoardView(MapWidget& mapWidget, const BoardView& boardView) {
    const int height = mapWidget.mapHeight();
    const int width = mapWidget.mapWidth();
    for (int r = 0; r < height; ++r) {
        for (int c = 0; c < width; ++c) {
            mapWidget.tileAt(r, c) =
                toDisplayTile(boardView.tileAt(r + 1, c + 1));
        }
    }
    mapWidget.update();
}

template <typename NameFn>
inline std::vector<LeaderboardRow> toLeaderboardRows(
    const std::vector<RankItem>& rank, NameFn&& playerDisplayName) {
    std::vector<LeaderboardRow> rows;
    rows.reserve(rank.size());
    for (const RankItem& item : rank) {
        rows.push_back({playerDisplayName(item.player), item.army,
                        playerColor(item.player), item.land, item.killCount > 0,
                        item.alive, item.player});
    }
    return rows;
}

inline QString formatTurnLabel(turn_t turn, uint8_t halfTurnPhase) {
    return QString(halfTurnPhase == 0 ? "Turn %1" : "Turn %1.").arg(turn);
}

inline QString formatCompactTurn(turn_t halfTurn) {
    const turn_t turn = halfTurn >> 1;
    return (halfTurn & 1u) != 0 ? QString("%1.").arg(turn)
                                : QString::number(turn);
}

template <typename NameFn>
inline ChatMessageEntry formatGameEventMessage(const GameEvent& event,
                                               NameFn&& playerDisplayName) {
    ChatMessageEntry entry;
    entry.turnText = QString::number(event.turn);
    if (event.halfTurnPhase != 0) entry.turnText.append('.');

    auto appendText = [&entry](const QString& text) {
        if (!text.isEmpty()) {
            entry.segments.push_back(ChatMessageSegment{text, false, {}});
        }
    };
    auto appendPlayer = [&entry, &playerDisplayName](
                            index_t playerId,
                            const QString& suffix = QString()) {
        entry.segments.push_back(ChatMessageSegment{
            playerDisplayName(playerId) + suffix, true, playerColor(playerId)});
    };

    std::visit(overloaded{[&](const GameMessageWin& msg) {
                              appendPlayer(msg.winner);
                              appendText("wins!");
                          },
                          [&](const GameMessageCapture& msg) {
                              appendPlayer(msg.capturer);
                              appendText("captured");
                              appendPlayer(msg.captured, ".");
                          },
                          [&](const GameMessageSurrender& msg) {
                              appendPlayer(msg.player);
                              appendText("surrendered.");
                          },
                          [&](const GameMessageText& msg) {
                              if (msg.sender != -1)
                                  appendPlayer(msg.sender, ":");
                              appendText(QString::fromStdString(msg.text));
                          }},
               event.data);
    return entry;
}

inline QFrame* createFloatingToolbar(QWidget* parent, QHBoxLayout*& outLayout) {
    auto* bar = new dark_ui::SurfaceFrame(dark_ui::theme::kPanelBg,
                                          dark_ui::theme::kBorderSubtle, 6.0,
                                          false, parent);
    outLayout = new QHBoxLayout(bar);
    outLayout->setContentsMargins(8, 4, 8, 4);
    outLayout->setSpacing(6);
    return bar;
}

inline QPushButton* createHudButton(const QString& text, QWidget* parent,
                                    const QString& tooltip = QString(),
                                    bool checkable = false,
                                    bool primary = false) {
    auto* btn = new dark_ui::HudButton(text, primary, parent);
    btn->setCheckable(checkable);
    if (!tooltip.isEmpty()) btn->setToolTip(tooltip);
    return btn;
}

struct HudLayoutWidgets {
    QSize viewportSize;
    QWidget* turnBadge = nullptr;
    QWidget* topBar = nullptr;
    QWidget* leaderboard = nullptr;
    QWidget* chatBox = nullptr;
    QWidget* analysisChart = nullptr;
    bool showChat = true;
    bool showChart = true;
};

/// Position all floating HUD panels cleanly without overlapping each other.
inline void positionFloatingHud(const HudLayoutWidgets& hud) {
    const int vw = hud.viewportSize.width();
    const int vh = hud.viewportSize.height();

    if (hud.analysisChart != nullptr) {
        if (hud.showChart) {
            const int chartW = std::clamp(vw / 3, 320, 560);
            const int chartH = std::clamp(vh / 2, 280, 520);
            hud.analysisChart->setGeometry(std::max(0, vw - chartW),
                                           std::max(0, vh - chartH), chartW,
                                           chartH);
            hud.analysisChart->show();
            hud.analysisChart->raise();
        } else {
            hud.analysisChart->hide();
        }
    }

    if (hud.leaderboard != nullptr) {
        hud.leaderboard->move(std::max(0, vw - hud.leaderboard->width()), 0);
        hud.leaderboard->raise();
    }

    if (hud.chatBox != nullptr) {
        if (hud.showChat) {
            int rightBoundary = vw;
            if (hud.analysisChart != nullptr && hud.showChart) {
                rightBoundary = std::min(rightBoundary, hud.analysisChart->x());
            }
            if (hud.leaderboard != nullptr) {
                rightBoundary = std::min(rightBoundary, hud.leaderboard->x());
            }

            const int panelW = std::min(std::clamp(vw / 4, 260, 380),
                                        std::max(0, rightBoundary));
            const int panelH = std::min(std::clamp(vh / 3, 190, 340), vh);
            if (panelW > 0 && panelH > 0) {
                hud.chatBox->setGeometry(0, std::max(0, vh - panelH), panelW,
                                         panelH);
                hud.chatBox->show();
                hud.chatBox->raise();
            } else {
                hud.chatBox->hide();
            }
        } else {
            hud.chatBox->hide();
        }
    }

    if (hud.turnBadge != nullptr) {
        hud.turnBadge->adjustSize();
        hud.turnBadge->move(6, 6);
        hud.turnBadge->raise();
    }

    if (hud.topBar != nullptr && !hud.topBar->isHidden() &&
        hud.turnBadge != nullptr) {
        hud.topBar->adjustSize();
        const int lbLeft =
            hud.leaderboard != nullptr ? hud.leaderboard->x() : vw;
        const int besideX = hud.turnBadge->geometry().right() + 10;
        if (besideX + hud.topBar->width() + 8 <= lbLeft) {
            hud.topBar->move(besideX, 6);
        } else {
            hud.topBar->move(6, hud.turnBadge->geometry().bottom() + 8);
        }
        hud.topBar->raise();
    }
}

}  // namespace game_display
