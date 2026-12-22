// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "terminal.hpp"

#include <iostream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <iterator>

// Older Windows SDKs may omit the VT flags.
#ifndef ENABLE_VIRTUAL_TERMINAL_PROCESSING
#define ENABLE_VIRTUAL_TERMINAL_PROCESSING 0x0004
#endif
#ifndef ENABLE_VIRTUAL_TERMINAL_INPUT
#define ENABLE_VIRTUAL_TERMINAL_INPUT 0x0200
#endif
#else
#include <poll.h>
#include <signal.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#include <cerrno>
#endif

namespace localgen_cli {

#ifdef _WIN32

struct Terminal::State {
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
    UINT codePage = GetConsoleOutputCP();
    DWORD inputMode{}, outputMode{};
    INPUT_RECORD records[64];
    DWORD next = 0, count = 0;

    // Ctrl+Break runs on a handler thread even with processed input off.
    inline static std::atomic_bool interrupted{};
    static BOOL WINAPI requestQuit(DWORD event) {
        if (event != CTRL_BREAK_EVENT && event != CTRL_C_EVENT) return FALSE;
        interrupted = true;
        return TRUE;
    }

    bool enter() {
        if (!codePage || !GetConsoleMode(input, &inputMode) ||
            !GetConsoleMode(output, &outputMode))
            return false;

        interrupted = false;
        if (!SetConsoleCtrlHandler(requestQuit, TRUE)) return false;
        // Read Ctrl+C directly and prevent Quick Edit from pausing playback.
        const DWORD raw =
            (inputMode | ENABLE_EXTENDED_FLAGS | ENABLE_WINDOW_INPUT) &
            ~(ENABLE_PROCESSED_INPUT | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT |
              ENABLE_QUICK_EDIT_MODE | ENABLE_VIRTUAL_TERMINAL_INPUT |
              ENABLE_MOUSE_INPUT);
        const DWORD ansi = outputMode | ENABLE_PROCESSED_OUTPUT |
                           ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        if (SetConsoleMode(input, raw) && SetConsoleMode(output, ansi) &&
            SetConsoleOutputCP(CP_UTF8))
            return true;
        leave();
        return false;
    }

    void leave() {
        SetConsoleOutputCP(codePage);
        SetConsoleMode(output, outputMode);
        SetConsoleMode(input, inputMode);
        SetConsoleCtrlHandler(requestQuit, FALSE);
    }
};

int Terminal::readKey(int timeoutMs) {
    auto& s = *state_;
    for (;;) {
        if (s.interrupted) return 'q';
        if (s.next == s.count) {
            const DWORD result = WaitForSingleObject(s.input, timeoutMs);
            if (s.interrupted) return 'q';
            if (result == WAIT_TIMEOUT) return 0;
            if (result != WAIT_OBJECT_0 ||
                !ReadConsoleInputW(s.input, s.records, std::size(s.records),
                                   &s.count) ||
                !s.count)
                return 'q';
            s.next = 0;
        }
        // Drain non-key events without waiting again.
        timeoutMs = 0;
        auto& record = s.records[s.next++];
        if (record.EventType != KEY_EVENT || !record.Event.KeyEvent.bKeyDown)
            continue;
        auto& key = record.Event.KeyEvent;
        if (key.wRepeatCount > 1) {
            --key.wRepeatCount;
            --s.next;
        }
        switch (key.wVirtualKeyCode) {
            case VK_LEFT:  return LEFT;
            case VK_RIGHT: return RIGHT;
            case VK_UP:    return UP;
            case VK_DOWN:  return DOWN;
            case VK_HOME:  return HOME;
            case VK_END:   return END;
            case VK_PRIOR: return PAGE_UP;
            case VK_NEXT:  return PAGE_DOWN;
        }
        const int ch = key.uChar.UnicodeChar;
        if (ch == 3 || ch == 4) return 'q';
        if (ch > 0 && ch < 128) return ch;
    }
}

#else

struct Terminal::State {
    inline static volatile sig_atomic_t interrupted = 0;
    termios original{};
    struct Signal {
        int number;
        struct sigaction previous{};
    } handlers[4]{{SIGINT}, {SIGTERM}, {SIGHUP}, {SIGWINCH}};
    unsigned char bytes[128];
    ssize_t next = 0, count = 0;

    bool enter() {
        if (!isatty(STDOUT_FILENO) || tcgetattr(STDIN_FILENO, &original) != 0)
            return false;
        termios raw = original;
        raw.c_lflag &= ~(ICANON | ECHO | ECHONL | ISIG | IEXTEN);
        raw.c_iflag &= ~(IXON | ICRNL);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;

        interrupted = 0;
        struct sigaction action{};
        action.sa_handler = [](int signal) {
            if (signal != SIGWINCH) interrupted = 1;  // Resize only wakes poll.
        };
        action.sa_flags = SA_RESTART;  // Keep in-flight frame writes intact.
        sigemptyset(&action.sa_mask);
        for (auto& [number, previous] : handlers)
            sigaction(number, &action, &previous);
        if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) == 0) return true;
        leave();
        return false;
    }

    void leave() {
        tcsetattr(STDIN_FILENO, TCSANOW, &original);
        for (auto& [number, previous] : handlers)
            sigaction(number, &previous, nullptr);
    }

    // Keep quit requests distinct from a literal 'q' in an Alt+q sequence.
    int readByte(int timeoutMs) {
        if (interrupted) return -1;
        if (next >= count) {
            pollfd input{STDIN_FILENO, POLLIN, 0};
            const int ready = poll(&input, 1, timeoutMs);
            if (interrupted) return -1;
            if (ready == 0 || (ready < 0 && errno == EINTR)) return 0;
            if (!(input.revents & POLLIN)) return -1;
            next = 0;
            count = read(STDIN_FILENO, bytes, sizeof(bytes));
            if (count <= 0) return -1;
        }
        const int ch = bytes[next++];
        return ch == 3 || ch == 4 ? -1 : ch;
    }
};

int Terminal::readKey(int timeoutMs) {
    const int key = state_->readByte(timeoutMs);
    if (key < 0) return 'q';
    if (key != 27) return key;

    // Wait briefly for CSI/SS3 before treating Escape as a key.
    const int prefix = state_->readByte(25);
    if (prefix < 0) return 'q';
    if (prefix == 0) return 27;
    if (prefix != '[' && prefix != 'O') return 0;  // Ignore Alt+key.
    int code = state_->readByte(25);
    const int first = code;
    int params = 0;
    while (code >= ' ' && code < '@') {
        if (++params > 12) return 0;
        code = state_->readByte(25);
    }
    if (code < 0) return 'q';
    switch (code) {
        case 'A': return UP;
        case 'B': return DOWN;
        case 'C': return RIGHT;
        case 'D': return LEFT;
        case 'H': return HOME;
        case 'F': return END;
        case '~':
            if (params != 1) return 0;  // Ignore e.g. F1 (CSI 11~).
            if (first == '1' || first == '7') return HOME;
            if (first == '4' || first == '8') return END;
            if (first == '5') return PAGE_UP;
            if (first == '6') return PAGE_DOWN;
    }
    return 0;
}

#endif

TerminalSize Terminal::size() const {
    constexpr TerminalSize kFallback{80, 24};
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO info{};
    if (!GetConsoleScreenBufferInfo(state_->output, &info)) return kFallback;
    const auto& r = info.srWindow;
    const TerminalSize size{r.Right - r.Left + 1, r.Bottom - r.Top + 1};
#else
    winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != 0) return kFallback;
    const TerminalSize size{ws.ws_col, ws.ws_row};
#endif
    return size.columns > 0 && size.rows > 0 ? size : kFallback;
}

Terminal::Terminal() : state_(std::make_unique<State>()) {
    if (state_->enter())
        std::cout << "\x1b[?1049h\x1b[?25l" << std::flush;
    else
        state_.reset();
}

Terminal::~Terminal() {
    if (!isOpen()) return;
    // A failed frame write must not suppress the restoration sequence.
    std::cout.clear();
    std::cout << "\x1b[0m\x1b[?25h\x1b[?1049l" << std::flush;
    state_->leave();
}

}  // namespace localgen_cli
