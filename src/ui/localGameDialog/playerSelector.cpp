// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "playerSelector.h"

#include <QButtonGroup>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHash>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>

#include "../utils/gameDisplay.hpp"
#include "core/bot.h"
#include "localGameWidgets.hpp"

namespace {

constexpr int kGap = 5;
constexpr int kMinSeatColumns = 3;
constexpr int kMaxSeatColumns = 4;
constexpr int kBotColumns = 4;
constexpr int kBotRows = 3;
constexpr int kColorSide = 12;
constexpr int kSeatPad = 6;
constexpr int kNameMargin = kSeatPad + kColorSide + kSeatPad;

QVBoxLayout* createPaneLayout(QWidget* pane) {
    auto* layout = new QVBoxLayout(pane);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(10);
    return layout;
}

class SeatColor final : public QWidget {
   public:
    SeatColor(int index, QCheckBox* shuffle) {
        setFixedSize(kSeatPad + kColorSide, kColorSide);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        const auto updateColor = [this, index](bool shuffled) {
            color_ = shuffled ? QColor(128, 128, 128)
                              : game_display::playerColor(index);
            update();
        };
        connect(shuffle, &QCheckBox::toggled, this, updateColor);
        updateColor(shuffle->isChecked());
    }

   protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QColor(255, 255, 255, 100));
        painter.setBrush(color_);
        painter.drawRoundedRect(
            QRectF(rect()).adjusted(kSeatPad + 0.5, 0.5, -0.5, -0.5), 2, 2);
    }

   private:
    QColor color_;
};

}  // namespace

PlayerSelector::PlayerSelector(QWidget* lineupPane, QWidget* poolPane,
                               QObject* parent)
    : QObject(parent) {
    QStringList names;
    for (const auto& name : BotFactory::instance().list())
        names.append(QString::fromStdString(name));
    names.sort(Qt::CaseInsensitive);

    setupLineup(lineupPane, names);
    setupBotPool(poolPane, names);
    connect(total_, &QSpinBox::valueChanged, this, [this](int count) {
        refresh(botSeats_->checkedId());
        emit playerCountChanged(count);
    });
    refresh(firstBot());
}

void PlayerSelector::setupLineup(QWidget* pane, const QStringList& names) {
    auto* layout = createPaneLayout(pane);

    auto* settings = new QHBoxLayout();
    auto* title = new local_game_ui::Title();
    title->setText(tr("Players"));
    settings->addWidget(title);
    auto* total = new local_game_ui::SpinBox();
    total->setObjectName("spinBox_numPlayers");
    total->setAccessibleName(tr("Total players"));
    total->setStepLabels(tr("One fewer player"), tr("One more player"));
    total->setRange(2, kMaxPlayers);
    total->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    total_ = total;
    title->setBuddy(total);
    settings->addWidget(total);
    settings->addStretch();
    shuffle_ = new dark_ui::DarkCheckBox(tr("Shuffle seats at start"));
    shuffle_->setObjectName("checkBox_shufflePlayers");
    shuffle_->setToolTip(
        tr("Randomize player order and colors when the match starts."));
    settings->addWidget(shuffle_);
    layout->addLayout(settings);

    lineup_ = new QWidget(pane);
    lineup_->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Expanding);
    createSeats(names);
    layout->addWidget(lineup_, 1);
    // Three columns keep even a full lineup within six rows.
    pane->setMinimumWidth(kMinSeatColumns * (columnWidth_ + kGap) - kGap);
    lineup_->installEventFilter(this);
}

void PlayerSelector::setupBotPool(QWidget* pane, const QStringList& names) {
    auto* pool = createPaneLayout(pane);
    auto* poolHeader = new QHBoxLayout();
    auto* poolTitle = new local_game_ui::Title();
    poolTitle->setText(tr("Choose bot"));
    poolHeader->addWidget(poolTitle);
    auto* hint = new QLabel(tr("Fills the highlighted seat."));
    dark_ui::setLabelColor(hint, dark_ui::theme::kTextMuted);
    poolHeader->addWidget(hint);
    poolHeader->addStretch();
    randomize_ = new local_game_ui::Button();
    randomize_->setText(tr("Randomize all"));
    randomize_->setIcon(local_game_ui::diceIcon());
    poolHeader->addWidget(randomize_);
    pool->addLayout(poolHeader);
    connect(randomize_, &QPushButton::clicked, this, [this] {
        fillBots(true);
        selectSeat(firstBot());
    });

    auto* area = new QScrollArea(pane);
    area->setFocusPolicy(Qt::NoFocus);
    auto* contents = new QWidget();
    auto* contentsBox = new QVBoxLayout(contents);
    contentsBox->setContentsMargins(0, 0, 0, 0);
    contentsBox->setSpacing(0);
    auto* grid = new QGridLayout();
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(kGap);
    const int minHeight = pane->fontMetrics().height() + 6;
    for (int i = 0; i < names.size(); ++i) {
        const QString name = names.at(i);
        auto* button = new local_game_ui::Button();
        button->setText(name);
        button->setAccessibleName(tr("Choose %1").arg(name));
        button->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        button->setMinimumSize(
            button->fontMetrics().horizontalAdvance(name) + 12, minHeight);
        button->setMaximumHeight(std::max(56, minHeight));
        connect(button, &QPushButton::clicked, this,
                [this, name] { chooseBot(name); });
        grid->addWidget(button, i / kBotColumns, i % kBotColumns);
        choices_.append(button);
    }
    for (int col = 0; col < kBotColumns; ++col) grid->setColumnStretch(col, 1);
    contentsBox->addLayout(grid, 1000);
    contentsBox->addStretch(1);

    // Reserve enough space for the built-in bots. Extra rows can scroll.
    area->setFrameShape(QFrame::NoFrame);
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    area->setWidget(contents);
    area->viewport()->setAutoFillBackground(false);
    contents->setAutoFillBackground(false);
    area->setMinimumHeight(kBotRows * (minHeight + kGap) - kGap);
    pane->setMinimumWidth(grid->minimumSize().width() +
                          area->verticalScrollBar()->sizeHint().width());
    pool->addWidget(area, 1);
}

void PlayerSelector::createSeats(const QStringList& names) {
    seatGrid_ = new QGridLayout(lineup_);
    seatGrid_->setContentsMargins(0, 0, 0, 0);
    seatGrid_->setSpacing(kGap);

    const QFont humanFont("Quicksand", 11, QFont::Bold);
    const QFontMetrics botMetrics = lineup_->fontMetrics();
    const QFontMetrics humanMetrics(humanFont);
    const int minHeight =
        std::max(botMetrics.height(), humanMetrics.height()) + 6;
    int nameWidth = humanMetrics.horizontalAdvance(tr("You"));
    for (const auto& name : names)
        nameWidth = std::max(nameWidth, botMetrics.horizontalAdvance(name));
    columnWidth_ = nameWidth + kNameMargin + kSeatPad;

    botSeats_ = new QButtonGroup(this);
    for (int i = 0; i < kMaxPlayers; ++i) {
        auto& seat = seats_[i];
        seat.cell = new QWidget(lineup_);
        seat.cell->setSizePolicy(QSizePolicy::Expanding,
                                 QSizePolicy::Expanding);
        seat.cell->setMinimumSize(columnWidth_, minHeight);
        auto* cell = new QGridLayout(seat.cell);
        cell->setContentsMargins(0, 0, 0, 0);
        if (i == 0) {
            human_ = new dark_ui::SurfaceFrame(QColor(255, 255, 255, 26),
                                               QColor(255, 255, 255, 76), 5);
            auto* humanRow = new QHBoxLayout(human_);
            humanRow->setContentsMargins(kNameMargin, 0, kSeatPad, 0);
            auto* you = new QLabel(tr("You"));
            you->setAlignment(Qt::AlignCenter);
            you->setFont(humanFont);
            humanRow->addWidget(you);
            human_->hide();
            cell->addWidget(human_, 0, 0);
        }
        seat.bot = new local_game_ui::Button();
        seat.bot->setCheckable(true);
        seat.bot->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        seat.bot->setContentsMargins(kNameMargin, 0, kSeatPad, 0);
        seat.bot->setAccessibleDescription(tr("Select player %1").arg(i + 1));
        botSeats_->addButton(seat.bot, i);
        cell->addWidget(seat.bot, 0, 0);
        cell->addWidget(new SeatColor(i, shuffle_), 0, 0,
                        Qt::AlignLeft | Qt::AlignVCenter);
    }
}

void PlayerSelector::layoutSeats() {
    const int count = playerCount();
    const int width = lineup_->width();
    const int capacity = std::clamp((width + kGap) / (columnWidth_ + kGap),
                                    kMinSeatColumns, kMaxSeatColumns);
    const int rows = (count + capacity - 1) / capacity;
    const int columns = (count + rows - 1) / rows;
    if (columns_ != columns || seatGrid_->count() != count) {
        // Each seat spans two tracks so a short row can be centered without
        // changing the size or order of any of the seats.
        while (seatGrid_->count()) delete seatGrid_->takeAt(0);
        for (int j = 0; j < 2 * std::max(columns_, columns); ++j)
            seatGrid_->setColumnStretch(j, j < 2 * columns ? 1 : 0);
        columns_ = columns;
        int index = 0;
        for (int r = 0; r < rows; ++r) {
            const int size = count / rows + (r < count % rows);
            for (int c = 0; c < size; ++c) {
                seatGrid_->addWidget(seats_[index++].cell, r,
                                     columns - size + 2 * c, 1, 2);
            }
        }

        // Give spare space to the bot pool when the lineup needs fewer rows.
        auto* pane = lineup_->parentWidget();
        auto policy = pane->sizePolicy();
        policy.setVerticalStretch(2 + rows);
        pane->setSizePolicy(policy);
    }

    const int widthPerSeat = (width + kGap) / columns - kGap;
    const int limit = std::clamp(widthPerSeat / 4, 44, 62);
    for (int i = 0; i < count; ++i) seats_[i].cell->setMaximumHeight(limit);
    lineup_->setMaximumHeight(rows * limit + (rows - 1) * kGap);
    auto* pane = lineup_->parentWidget();
    pane->setMaximumHeight(pane->layout()->maximumSize().height());
}

bool PlayerSelector::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::Resize && watched == lineup_) layoutSeats();
    return QObject::eventFilter(watched, event);
}

int PlayerSelector::playerCount() const { return total_->value(); }

void PlayerSelector::setSpectating(bool spectating) {
    spectating_ = spectating;
    refresh(firstBot());
}

QList<QWidget*> PlayerSelector::focusOrder() const {
    QList<QWidget*> order{total_, shuffle_};
    for (const auto& seat : seats_) order.append(seat.bot);
    order.append(randomize_);
    for (auto* choice : choices_) order.append(choice);
    return order;
}

int PlayerSelector::firstBot() const { return spectating_ ? 0 : 1; }

bool PlayerSelector::shuffleSeats() const { return shuffle_->isChecked(); }

QStringList PlayerSelector::players() const {
    QStringList result;
    if (!spectating_) result.append("Human");
    for (int i = firstBot(); i < playerCount(); ++i)
        result.append(seats_[i].bot->text());
    return result;
}

void PlayerSelector::selectSeat(int index) {
    seats_[index].bot->setChecked(true);
}

void PlayerSelector::chooseBot(const QString& name) {
    const int index = botSeats_->checkedId();
    seats_.at(index).bot->setText(name);
    selectSeat(std::min(index + 1, playerCount() - 1));
}

void PlayerSelector::fillBots(bool replaceAll) {
    QStringList eligible;
    for (auto* choice : choices_)
        if (choice->isEnabled()) eligible.append(choice->text());
    if (eligible.isEmpty()) qFatal("No bot supports the selected player count");

    // Keep valid picks and balance counts across eligible bots before
    // repeating.
    QHash<QString, int> counts;
    if (!replaceAll) {
        for (int i = firstBot(); i < playerCount(); ++i)
            if (const QString cur = seats_[i].bot->text();
                eligible.contains(cur))
                ++counts[cur];
    }

    auto& rng = *QRandomGenerator::global();
    QStringList available;
    for (int i = firstBot(); i < playerCount(); ++i) {
        auto* bot = seats_[i].bot;
        if (!replaceAll && eligible.contains(bot->text())) continue;
        if (available.isEmpty()) {
            int minCount = counts.value(eligible.first());
            for (const auto& name : eligible)
                minCount = std::min(minCount, counts.value(name));
            for (const auto& name : eligible)
                if (counts.value(name) == minCount) available.append(name);
            std::ranges::shuffle(available, rng);
        }
        if (available.size() > 1 && available.last() == bot->text())
            available.swapItemsAt(0, available.size() - 1);
        const QString pick = available.takeLast();
        ++counts[pick];
        bot->setText(pick);
    }
}

void PlayerSelector::refresh(int selected) {
    const int total = playerCount();
    const int start = firstBot();
    human_->setVisible(!spectating_);
    seats_[0].bot->setVisible(spectating_);
    for (int i = 0; i < kMaxPlayers; ++i) seats_[i].cell->setVisible(i < total);

    const auto& factory = BotFactory::instance();
    for (auto* button : choices_) {
        const QString name = button->text();
        const int maxPlayers = factory.maxPlayers(name.toStdString());
        const bool enabled = total <= maxPlayers;
        button->setEnabled(enabled);
        button->setToolTip(enabled ? QString()
                           : maxPlayers == 2
                               ? tr("%1 is for 2-player games only.").arg(name)
                               : tr("%1 supports up to %2 players.")
                                     .arg(name)
                                     .arg(maxPlayers));
    }
    fillBots(false);
    layoutSeats();
    selectSeat(std::clamp(selected, start, total - 1));
}
