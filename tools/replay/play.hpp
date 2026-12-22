// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

class ReplayEngine;

namespace localgen_cli {

int playReplay(ReplayEngine& engine, double speed, bool paused, int pov);

}  // namespace localgen_cli
