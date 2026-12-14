// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDialog>
#include <QStringList>
#include <optional>

#include "core/modifiers.hpp"

QT_BEGIN_NAMESPACE
namespace Ui {
class LocalGameDialog;
}
QT_END_NAMESPACE

class PlayerSelector;
class MapWidget;

struct RandomMapOptions {
    std::optional<quint64> seed;
    double mountainDensity = 0.25;
    bool placeSwamp = false;
    bool placeLookout = false;
    bool placeObservatory = false;
};

struct LocalGameConfig {
    int gameSpeed = 1;
    bool enableSounds = false, showAnalysis = false;
    QString mapFilePath;
    QString mapTitle;
    QString mapAuthor;
    int mapWidth = 20, mapHeight = 20;
    RandomMapOptions randomMap;
    QStringList players;
    Modifiers modifiers{};
};

class LocalGameDialog : public QDialog {
    Q_OBJECT

   public:
    explicit LocalGameDialog(QWidget* parent = nullptr);
    ~LocalGameDialog() override;

    LocalGameConfig config() const;

   private:
    void fitToScreen();
    void setupModifiers();
    void setupMapControls();
    void setupTabOrder();
    void resetRandomMap();
    void populateAvailableMaps();
    void onMapSelectionChanged(int index);
    void updateMapControls();
    void updateFileMapStatus();
    void showFileMap(int index);

    Ui::LocalGameDialog* ui;
    PlayerSelector* playerSelector_;
    MapWidget* filePreview_;
    std::optional<int> fileMapCapacity_;
};
