// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <memory>

namespace localgen_cli {

struct TerminalSize {
    int columns, rows;
    bool operator==(const TerminalSize&) const = default;
};

/// A full-screen ANSI session. Leaves redirected streams untouched.
class Terminal {
   public:
    enum Key { LEFT = 256, RIGHT, UP, DOWN, HOME, END, PAGE_UP, PAGE_DOWN };

    Terminal();
    ~Terminal();

    bool isOpen() const noexcept { return state_ != nullptr; }
    TerminalSize size() const;
    /// Returns ASCII or a Key, zero if idle/resized, 'q' on EOF or interrupt.
    int readKey(int timeoutMs);

   private:
    struct State;
    std::unique_ptr<State> state_;
};

}  // namespace localgen_cli
