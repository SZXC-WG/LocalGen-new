// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>
#include <QObject>
#include <QStringList>
#include <array>

class QButtonGroup;
class QCheckBox;
class QGridLayout;
class QPushButton;
class QSpinBox;
class QWidget;

class PlayerSelector final : public QObject {
    Q_OBJECT

   public:
    PlayerSelector(QWidget* lineup, QWidget* pool, QObject* parent);
    int playerCount() const;
    QStringList players() const;
    bool shuffleSeats() const;
    void setSpectating(bool spectating);
    QList<QWidget*> focusOrder() const;

   signals:
    void playerCountChanged(int count);

   private:
    static constexpr int kMaxPlayers = 16;
    struct Seat {
        QWidget* cell;
        QPushButton* bot;
    };

    void setupLineup(QWidget* pane, const QStringList& names);
    void setupBotPool(QWidget* pane, const QStringList& names);
    void createSeats(const QStringList& names);
    void layoutSeats();
    bool eventFilter(QObject* watched, QEvent* event) override;

    int firstBot() const;
    void selectSeat(int index);
    void chooseBot(const QString& name);
    void fillBots(bool replaceAll);
    void refresh(int selected);

    QSpinBox* total_;
    QCheckBox* shuffle_;
    QWidget* lineup_;
    QGridLayout* seatGrid_;
    QWidget* human_;
    QButtonGroup* botSeats_;
    std::array<Seat, kMaxPlayers> seats_;
    QPushButton* randomize_;
    QList<QPushButton*> choices_;
    int columnWidth_ = 0;
    int columns_ = 0;
    bool spectating_ = false;
};
