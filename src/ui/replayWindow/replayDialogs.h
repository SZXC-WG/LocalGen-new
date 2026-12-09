// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

#include "core/replay.hpp"

class QWidget;

namespace replay_dialogs {

/// Prompt the user to select a `.lgr` replay file to open.
QString promptOpenReplayFile(QWidget* parent);

/// Prompt the user to save `replay` as a `.lgr` file with independent toggles
/// for chat messages and player move queues.
QString promptSaveReplay(QWidget* parent, const ReplayData& replay,
                         ReplaySaveOptions defaultOptions = {true, false});

/// Show a modal summary dialog with map info, modifiers, and player list.
void showReplayInfoDialog(QWidget* parent, const ReplayData& data,
                          bool rulesVersionMismatch = false,
                          bool stateHashMismatch = false);

}  // namespace replay_dialogs
