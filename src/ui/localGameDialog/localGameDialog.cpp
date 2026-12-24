// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "localGameDialog.h"

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QList>
#include <QRandomGenerator>
#include <QScreen>
#include <QScrollBar>
#include <QStringList>
#include <QStyle>
#include <algorithm>
#include <utility>
#include <vector>

#include "../mapWidget/mapWidget.h"
#include "../utils/comboBoxPopupCompatibility.hpp"
#include "../utils/darkWidgets.hpp"
#include "../utils/gameDisplay.hpp"
#include "core/map.hpp"
#include "core/mapgen.hpp"
#include "localGameWidgets.hpp"
#include "playerSelector.h"
#include "ui_localGameDialog.h"

namespace {

constexpr int MapPathRole = Qt::UserRole;
constexpr int MapWidthRole = Qt::UserRole + 1;
constexpr int MapHeightRole = Qt::UserRole + 2;
constexpr int MapAuthorRole = Qt::UserRole + 3;
constexpr int kMaxMatchPlayers = 16;

struct LocalMapChoice {
    QString filePath;
    QString fileName;
    QString displayName;
    QString author;
    int width, height;
};

int spawnableCapacity(const Board& board) {
    int capacity = 0;
    board.forEachTile([&](const Tile& tile) {
        if (tile.type == TILE_SPAWN ||
            (tile.type == TILE_PLAIN && tile.army == 0))
            ++capacity;
    });
    return std::min(capacity, kMaxMatchPlayers);
}

}  // namespace

LocalGameDialog::LocalGameDialog(QWidget* parent)
    : QDialog(parent), ui(new Ui::LocalGameDialog) {
    setFont(QFont("Quicksand", 10, QFont::Medium));
    ui->setupUi(this);

    QPalette pal = palette();
    pal.setColor(QPalette::Window, QColor(34, 34, 34));
    pal.setColor(QPalette::Mid, QColor(23, 23, 23));
    for (auto role : {QPalette::WindowText, QPalette::ButtonText}) {
        pal.setColor(role, dark_ui::theme::kTextPrimary);
        pal.setColor(QPalette::Disabled, role, dark_ui::theme::kTextDisabled);
    }
    setPalette(pal);
    for (auto* bar : {ui->header, ui->footer}) {
        bar->setBackgroundRole(QPalette::Mid);
        bar->setAutoFillBackground(true);
    }
    ui->spinBox_gameSpeed->setSizePolicy(QSizePolicy::Fixed,
                                         QSizePolicy::Fixed);
    ui->spinBox_gameSpeed->setStepType(
        QAbstractSpinBox::AdaptiveDecimalStepType);

    playerSelector_ = new PlayerSelector(ui->playerLineup, ui->botPool, this);
    connect(ui->modeSwitch, &QAbstractButton::toggled, playerSelector_,
            &PlayerSelector::setSpectating);
    connect(ui->btnStartGame, &QAbstractButton::clicked, this, [this] {
        if (ui->btnStartGame->isEnabled()) accept();
    });
    connect(ui->btnCancel, &QPushButton::clicked, this, &QDialog::reject);

    setupModifiers();
    setupMapControls();
    populateAvailableMaps();
    setupTabOrder();
    fitToScreen();
}

LocalGameDialog::~LocalGameDialog() { delete ui; }

void LocalGameDialog::setupModifiers() {
    for (auto* box : ui->groupBox_modifiers->findChildren<QCheckBox*>())
        box->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Expanding);

    auto* clear = ui->checkBox_crystalClear;
    for (auto* box : {ui->checkBox_watchtower, ui->checkBox_mistyVeil,
                      ui->checkBox_fadingSmog}) {
        connect(clear, &QCheckBox::toggled, box, [box](bool checked) {
            if (checked) box->setChecked(false);
        });
        connect(box, &QCheckBox::toggled, clear, [clear](bool checked) {
            if (checked) clear->setChecked(false);
        });
    }

    connect(ui->checkBox_silentWar, &QCheckBox::toggled, this,
            [this](bool checked) {
                ui->checkBox_showAnalysis->setEnabled(!checked);
                ui->checkBox_showAnalysis->setToolTip(
                    checked ? tr("Unavailable while Silent War is enabled.")
                            : QString());
            });
}

void LocalGameDialog::setupTabOrder() {
    QList<QWidget*> chain{ui->modeSwitch};
    chain.append(playerSelector_->focusOrder());
    chain.append({ui->comboBox_gameMap, ui->btnResetMap, ui->spinBox_mapWidth,
                  ui->spinBox_mapHeight, ui->slider_mountainDensity,
                  ui->spinBox_mountainDensity, ui->btnSwamp, ui->btnLookout,
                  ui->btnObservatory, ui->editMapSeed, ui->btnRollSeed});
    for (auto* box : ui->groupBox_modifiers->findChildren<QCheckBox*>())
        chain.append(box);
    chain.append({ui->spinBox_gameSpeed, ui->checkBox_showAnalysis,
                  ui->btnCancel, ui->btnStartGame});
    for (qsizetype i = 1; i < chain.size(); ++i)
        setTabOrder(chain[i - 1], chain[i]);
}

void LocalGameDialog::fitToScreen() {
    const QScreen* currentScreen = screen();
    if (!currentScreen) return;
    QSize available = currentScreen->availableGeometry().size();
    available.rheight() -= style()->pixelMetric(QStyle::PM_TitleBarHeight);
    if (available.height() < height()) {
        // Keep all map controls and the footer visible at high display scaling.
        ui->logo->setFixedSize(34, 34);
        ui->btnCancel->setMinimumHeight(32);
        ui->btnStartGame->setMinimumHeight(34);
        for (auto* bar : {ui->headerLayout, ui->footerLayout})
            bar->setContentsMargins(16, 4, 16, 4);
        ui->settingsLayout->setContentsMargins(16, 5, 16, 5);
        ui->settingsLayout->setVerticalSpacing(5);
        for (QLayout* box : {ui->playerLineup->layout(), ui->botPool->layout()})
            box->setSpacing(5);
        for (auto* box :
             {ui->gameMapLayout, ui->randomMapLayout, ui->fileMapLayout})
            box->setSpacing(6);
        ui->dimensionsLayout->setVerticalSpacing(3);
        for (auto* box : {ui->densityLayout, ui->tilesLayout, ui->seedLayout})
            box->setSpacing(3);
        ui->gridLayout_modifiers->setVerticalSpacing(4);
    }
    resize(size().boundedTo(available));
}

LocalGameConfig LocalGameDialog::config() const {
    const auto* mapCombo = ui->comboBox_gameMap;
    const QString mapFilePath = mapCombo->currentData(MapPathRole).toString();
    const bool isRandom = mapFilePath.isEmpty();
    const Modifiers modifiers{
        .watchtower = ui->checkBox_watchtower->isChecked(),
        .mistyVeil = ui->checkBox_mistyVeil->isChecked(),
        .crystalClear = ui->checkBox_crystalClear->isChecked(),
        .fadingSmog = ui->checkBox_fadingSmog->isChecked(),
        .leapfrog = ui->checkBox_leapfrog->isChecked(),
        .cityState = isRandom && ui->checkBox_cityState->isChecked(),
        .defenseless = ui->checkBox_defenseless->isChecked(),
        .defection = ui->checkBox_defection->isChecked(),
        .slippery = ui->checkBox_slippery->isChecked(),
        .silentWar = ui->checkBox_silentWar->isChecked(),
    };

    RandomMapOptions randomMap;
    if (isRandom) {
        randomMap.seed = ui->editMapSeed->seed();
        randomMap.mountainDensity =
            ui->spinBox_mountainDensity->value() / 100.0;
        randomMap.placeSwamp = ui->btnSwamp->isChecked();
        randomMap.placeLookout =
            ui->btnLookout->isEnabled() && ui->btnLookout->isChecked();
        randomMap.placeObservatory =
            ui->btnObservatory->isEnabled() && ui->btnObservatory->isChecked();
    }

    QStringList players = playerSelector_->players();
    if (playerSelector_->shuffleSeats())
        std::ranges::shuffle(players, *QRandomGenerator::global());

    return {
        .gameSpeed = ui->spinBox_gameSpeed->value(),
        .showAnalysis =
            ui->checkBox_showAnalysis->isChecked() && !modifiers.silentWar,
        .mapFilePath = mapFilePath,
        .mapTitle = mapCombo->currentText(),
        .mapAuthor = mapCombo->currentData(MapAuthorRole).toString(),
        .mapWidth = isRandom ? ui->spinBox_mapWidth->value()
                             : mapCombo->currentData(MapWidthRole).toInt(),
        .mapHeight = isRandom ? ui->spinBox_mapHeight->value()
                              : mapCombo->currentData(MapHeightRole).toInt(),
        .randomMap = randomMap,
        .players = std::move(players),
        .modifiers = modifiers,
    };
}

void LocalGameDialog::setupMapControls() {
    ComboBoxPopupCompatibility::configureForManagedPopup(ui->comboBox_gameMap);
    filePreview_ = new MapWidget(ui->filePage, 1, 1, false, 8);
    filePreview_->setAttribute(Qt::WA_TransparentForMouseEvents);
    ui->fileMapLayout->addWidget(filePreview_, 1);
    dark_ui::setLabelColor(ui->mapDimensions, dark_ui::theme::kTextMuted);
    dark_ui::setLabelColor(ui->tileHint, dark_ui::theme::kTextMuted);
    dark_ui::setLabelColor(ui->seedWarning, local_game_ui::kWarningColor);
    ui->fileCapacity->hide();

    ui->btnSwamp->setTile("swamp");
    ui->btnLookout->setTile("lookout");
    ui->btnObservatory->setTile("observatory");
    ui->btnRollSeed->setIcon(local_game_ui::diceIcon());
    ui->spinBox_mountainDensity->setSizePolicy(QSizePolicy::Fixed,
                                               QSizePolicy::Fixed);
    const int maxDensityPct = qRound(MAX_MAPGEN_MOUNTAIN_DENSITY * 100);
    ui->slider_mountainDensity->setMaximum(maxDensityPct);
    ui->spinBox_mountainDensity->setMaximum(maxDensityPct);

    connect(ui->comboBox_gameMap, &QComboBox::currentIndexChanged, this,
            &LocalGameDialog::onMapSelectionChanged);
    connect(ui->slider_mountainDensity, &QSlider::valueChanged,
            ui->spinBox_mountainDensity, &QSpinBox::setValue);
    connect(ui->spinBox_mountainDensity, &QSpinBox::valueChanged,
            ui->slider_mountainDensity, &QSlider::setValue);
    connect(ui->btnRollSeed, &QPushButton::clicked, this, [this] {
        ui->editMapSeed->setText(
            QString::number(QRandomGenerator64::global()->generate()));
        ui->editMapSeed->setFocus();
        ui->editMapSeed->selectAll();
    });
    connect(ui->btnResetMap, &QPushButton::clicked, this,
            &LocalGameDialog::resetRandomMap);
    resetRandomMap();

    for (auto* spin : {ui->spinBox_mapWidth, ui->spinBox_mapHeight,
                       ui->spinBox_mountainDensity})
        connect(spin, &QSpinBox::valueChanged, this,
                &LocalGameDialog::updateMapControls);
    for (auto* tile : {ui->btnSwamp, ui->btnLookout, ui->btnObservatory})
        connect(tile, &QToolButton::toggled, this,
                &LocalGameDialog::updateMapControls);
    connect(ui->editMapSeed, &QLineEdit::textChanged, this,
            &LocalGameDialog::updateMapControls);
    connect(playerSelector_, &PlayerSelector::playerCountChanged, this,
            &LocalGameDialog::updateMapControls);
}

void LocalGameDialog::resetRandomMap() {
    const LocalGameConfig defaults;
    ui->spinBox_mapWidth->setValue(defaults.mapWidth);
    ui->spinBox_mapHeight->setValue(defaults.mapHeight);
    ui->spinBox_mountainDensity->setValue(
        qRound(defaults.randomMap.mountainDensity * 100));
    ui->btnSwamp->setChecked(defaults.randomMap.placeSwamp);
    ui->btnLookout->setChecked(defaults.randomMap.placeLookout);
    ui->btnObservatory->setChecked(defaults.randomMap.placeObservatory);
    ui->editMapSeed->clear();
}

void LocalGameDialog::updateMapControls() {
    if (ui->mapDetails->currentWidget() != ui->randomPage) {
        updateFileMapStatus();
        return;
    }

    const int width = ui->spinBox_mapWidth->value();
    const int height = ui->spinBox_mapHeight->value();
    const int densityPct = ui->spinBox_mountainDensity->value();
    const auto capacity =
        maxPassableTilesForMapGen(width, height, densityPct / 100.0);
    const bool mountains = capacity < width * height;
    ui->btnLookout->setEnabled(mountains);
    ui->btnObservatory->setEnabled(mountains);
    ui->tileHint->setText(mountains ? QString()
                                    : tr("Vision tiles need mountains"));

    const int players = playerSelector_->playerCount();
    const bool enoughSpace = players <= capacity;
    dark_ui::setLabelColor(ui->densityInfo, enoughSpace
                                                ? dark_ui::theme::kTextMuted
                                                : local_game_ui::kWarningColor);
    if (enoughSpace) {
        const int average = qRound(static_cast<double>(capacity) / players);
        ui->densityInfo->setText(
            average == 1 ? tr("≈ 1 tile per player")
                         : tr("≈ %1 tiles per player").arg(average));
    } else {
        ui->densityInfo->setText(
            tr("Space for %1 of %2 players").arg(capacity).arg(players));
    }

    const bool validSeed = ui->editMapSeed->text().trimmed().isEmpty() ||
                           ui->editMapSeed->seed().has_value();
    ui->editMapSeed->setInvalid(!validSeed);
    ui->seedWarning->setText(validSeed ? QString()
                                       : tr("Use 0–18446744073709551615"));
    ui->btnStartGame->setEnabled(enoughSpace && validSeed);

    const LocalGameConfig defaults;
    ui->btnResetMap->setVisible(
        width != defaults.mapWidth || height != defaults.mapHeight ||
        densityPct != qRound(defaults.randomMap.mountainDensity * 100) ||
        ui->btnSwamp->isChecked() || ui->btnLookout->isChecked() ||
        ui->btnObservatory->isChecked() || !ui->editMapSeed->text().isEmpty());
}

void LocalGameDialog::updateFileMapStatus() {
    const bool valid = fileMapCapacity_.has_value();
    const int capacity = fileMapCapacity_.value_or(0);
    const int players = playerSelector_->playerCount();
    const bool enough = valid && players <= capacity;
    ui->btnStartGame->setEnabled(enough);
    const bool showStatus = valid && (!enough || capacity < kMaxMatchPlayers);
    ui->fileCapacity->setVisible(showStatus);
    if (!showStatus) return;

    dark_ui::setLabelColor(
        ui->fileCapacity,
        enough ? dark_ui::theme::kTextMuted : local_game_ui::kWarningColor);
    ui->fileCapacity->setText(
        enough ? tr("Up to %1 players").arg(capacity)
               : tr("Space for %1 of %2 players").arg(capacity).arg(players));
}

void LocalGameDialog::populateAvailableMaps() {
    auto* mapCombo = ui->comboBox_gameMap;
    const auto randomLabel = QStringLiteral("Random");
    mapCombo->addItem(randomLabel, QString());
    QHash<QString, int> displayNameCounts{{randomLabel, 1}};

    std::vector<LocalMapChoice> choices;
    const QDir mapsDir(
        QDir(QCoreApplication::applicationDirPath()).filePath("maps"));
    const auto mapFiles = mapsDir.entryInfoList(QStringList{"*.lgmp"},
                                                QDir::Files | QDir::NoSymLinks,
                                                QDir::Name | QDir::IgnoreCase);
    choices.reserve(mapFiles.size());

    for (const QFileInfo& fileInfo : mapFiles) {
        QString errMsg;
        const auto doc = openMap_v6(fileInfo.absoluteFilePath(), errMsg);
        if (!errMsg.isEmpty() || doc.board.getWidth() <= 0 ||
            doc.board.getHeight() <= 0)
            continue;

        QString displayName = doc.metadata.title.trimmed();
        if (displayName.isEmpty()) displayName = fileInfo.fileName();
        ++displayNameCounts[displayName];
        choices.push_back({fileInfo.absoluteFilePath(), fileInfo.fileName(),
                           std::move(displayName),
                           doc.metadata.author.trimmed(), doc.board.getWidth(),
                           doc.board.getHeight()});
    }

    for (const LocalMapChoice& choice : choices) {
        const QString label =
            displayNameCounts.value(choice.displayName) > 1
                ? QString("%1 (%2)").arg(choice.displayName, choice.fileName)
                : choice.displayName;
        const int index = mapCombo->count();
        mapCombo->addItem(label, choice.filePath);
        mapCombo->setItemData(index, choice.width, MapWidthRole);
        mapCombo->setItemData(index, choice.height, MapHeightRole);
        mapCombo->setItemData(index, choice.author, MapAuthorRole);
    }

    auto* popupView = mapCombo->view();
    popupView->setMinimumWidth(
        popupView->sizeHintForColumn(0) +
        popupView->verticalScrollBar()->sizeHint().width());
}

void LocalGameDialog::onMapSelectionChanged(int index) {
    if (index < 0) return;

    const auto* combo = ui->comboBox_gameMap;
    const bool random =
        combo->itemData(index, MapPathRole).toString().isEmpty();
    ui->mapDetails->setCurrentWidget(random ? ui->randomPage : ui->filePage);
    ui->randomPage->setEnabled(random);
    ui->mapDimensions->setVisible(!random);
    ui->checkBox_cityState->setEnabled(random);
    if (random) {
        updateMapControls();
    } else {
        ui->btnResetMap->hide();
        showFileMap(index);
    }
}

void LocalGameDialog::showFileMap(int index) {
    const auto* combo = ui->comboBox_gameMap;
    const auto path = combo->itemData(index, MapPathRole).toString();
    const auto author = combo->itemData(index, MapAuthorRole).toString();

    QString error;
    const auto doc = openMap_v6(path, error);
    const auto& board = doc.board;
    if (error.isEmpty() && (board.getWidth() <= 0 || board.getHeight() <= 0))
        error = tr("The selected map is empty or invalid.");

    const bool valid = error.isEmpty();
    fileMapCapacity_ =
        valid ? std::optional(spawnableCapacity(board)) : std::nullopt;
    const int mapW =
        valid ? board.getWidth() : combo->itemData(index, MapWidthRole).toInt();
    const int mapH = valid ? board.getHeight()
                           : combo->itemData(index, MapHeightRole).toInt();
    ui->mapDimensions->setText(tr("%1 × %2").arg(mapW).arg(mapH));
    filePreview_->setVisible(valid);
    const QString byline =
        author.isEmpty() ? QFileInfo(path).fileName() : tr("By %1").arg(author);
    ui->mapInfo->setMessage(valid ? byline : error, !valid);
    updateFileMapStatus();
    if (!valid) return;

    filePreview_->realloc(board.getWidth(), board.getHeight());
    filePreview_->setMinimumSize(0, 0);
    board.forEachTile([&](Coord pos, const Tile& tile) {
        auto& display = filePreview_->tileAt(pos.x - 1, pos.y - 1);
        if (tile.type == TILE_SPAWN) {
            display = {TILE_SPAWN, dark_ui::theme::kTeal, {}};
        } else {
            display = game_display::toDisplayTile(TileView(tile, true));
            display.text.clear();
        }
        display.lightIcon = tile.lit;
    });
    filePreview_->fitCenter();
}
