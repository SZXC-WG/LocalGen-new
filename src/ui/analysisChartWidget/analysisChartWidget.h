// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QFrame>
#include <QString>
#include <cstddef>
#include <vector>

#include "core/game.hpp"

class AnalysisChartCanvas;

namespace dark_ui {
class SegmentedSwitch;
}

class AnalysisChartWidget : public QFrame {
    Q_OBJECT

   public:
    explicit AnalysisChartWidget(QWidget* parent, size_t playerCount = 0,
                                 const std::vector<QColor>& playerColors = {},
                                 const std::vector<QString>& playerNames = {});

    void reset(size_t playerCount, const std::vector<QColor>& playerColors,
               const std::vector<QString>& playerNames);
    void updateAnalysis(const std::vector<RankItem>& rank);
    void loadHistory(const std::vector<std::vector<RankItem>>& history);
    void setCurrentStep(int step);
    void setSeekEnabled(bool enabled);

   signals:
    void stepSeekRequested(int step);

   protected:
    void paintEvent(QPaintEvent* event) override;

   private:
    AnalysisChartCanvas* canvas = nullptr;
    dark_ui::SegmentedSwitch* metricSwitch = nullptr;
    dark_ui::SegmentedSwitch* scaleSwitch = nullptr;
};
