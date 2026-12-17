/* This is LGoverlay.hpp file of LocalGen.                                */
/* Copyright (c) 2024 SZXC Work Group; All rights reserved.              */
/* Developers: http://github.com/SZXC-WG                                 */
/* Project: http://github.com/SZXC-WG/LocalGen-new                       */
/*                                                                       */
/* This project is licensed under the MIT license. That means you can    */
/* download, use and share a copy of the product of this project. You    */
/* may modify the source code and make contribution to it too. But, you  */
/* must print the copyright information at the front of your product.    */
/*                                                                       */
/* The full MIT license this project uses can be found here:             */
/* http://github.com/SZXC-WG/LocalGen-new/blob/main/LICENSE.md           */

#ifndef LGOVERLAY_HPP_
#define LGOVERLAY_HPP_

#include "LGdef.hpp"
#include "LGset.hpp"

/**
 * @brief In-window notifications and blocking dialogs.
 *
 * Nothing here creates a native Windows dialog.  Toasts are painted on top
 * of the current frame and expire automatically, so the game loop continues.
 * alert()/confirm() deliberately stop the current loop until the player
 * answers; they are reserved for exit and game-over prompts.
 */
namespace LGnotice {

namespace detail {
struct ToastItem {
    wstring title;
    wstring body;
    int tone;
    std::chrono::steady_clock::time_point expires;
};

inline vector<ToastItem>& toasts() {
    static vector<ToastItem> items;
    return items;
}

/// 0: info, 1: success, 2: warning, 3: danger
inline ege::color_t toneColor(int tone) {
    switch (tone) {
        case 1: return theme::success;
        case 2: return theme::warning;
        case 3: return theme::danger;
        default: return theme::primary;
    }
}

inline vector<wstring> splitLines(const wstring& text) {
    vector<wstring> lines;
    size_t start = 0;
    while (true) {
        const size_t end = text.find(L'\n', start);
        if (end == wstring::npos) {
            lines.push_back(text.substr(start));
            break;
        }
        lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    if (lines.empty()) lines.push_back(L"");
    return lines;
}

inline void drawLines(const vector<wstring>& lines, int x, int y, int lineH,
                      ege::color_t color, int fontHeight,
                      bool centered = false) {
    settextjustify(centered ? CENTER_TEXT : LEFT_TEXT, TOP_TEXT);
    setcolor(color);
    setfont(-fontHeight, 0, LGset::mainFontName.c_str());
    for (size_t i = 0; i < lines.size(); ++i)
        xyprintf(x, y + static_cast<int>(i) * lineH, L"%ls",
                 lines[i].c_str());
}
}  // namespace detail

inline void toast(const wstring& title, const wstring& message, int tone,
                  int durationMs) {
    auto& items = detail::toasts();
    const auto deadline =
        std::chrono::steady_clock::now() + std::chrono::milliseconds(durationMs);
    if (!items.empty() && items.back().title == title &&
        items.back().body == message) {
        items.back().expires = deadline;
        return;
    }
    items.push_back({title, message, tone, deadline});
    if (items.size() > 4) items.erase(items.begin());
}

/// Paint active toasts above the current frame.  Call after all other drawing.
inline void paint() {
    auto& items = detail::toasts();
    const auto now = std::chrono::steady_clock::now();
    items.erase(std::remove_if(items.begin(), items.end(),
                               [&](const detail::ToastItem& item) {
                                   return item.expires <= now;
                               }),
                items.end());
    if (items.empty()) return;

    const double zx = LGGraphics::windowData.zoomX;
    const double zy = LGGraphics::windowData.zoomY;
    const int W = getwidth();
    const int tw = min(W - 24, int(600 * zx));
    const int x = (W - tw) / 2;
    const int gap = int(6 * zy);
    int y = int(12 * zy);

    setbkmode(TRANSPARENT);
    for (const auto& item : items) {
        const auto lines = detail::splitLines(item.body);
        const int lineH = int(22 * zy);
        const int h = int((40 + 22 * lines.size()) * zy);
        const ege::color_t tone = detail::toneColor(item.tone);

        draw::fillRoundRect(x + int(2 * zx), y + int(3 * zy), tw, h,
                            int(12 * min(zx, zy)), theme::shadow);
        draw::fillRoundRect(x, y, tw, h, int(12 * min(zx, zy)), theme::panelHi);
        draw::strokeRoundRect(x, y, tw, h, int(12 * min(zx, zy)), tone, 1);
        draw::accentBar(x + int(14 * zx), y + int(12 * zy), int(4 * zx),
                        h - int(24 * zy), tone);

        int ty = y + int(7 * zy);
        if (!item.title.empty()) {
            settextjustify(CENTER_TEXT, TOP_TEXT);
            setcolor(tone);
            setfont(-int(15 * zy), 0, LGset::mainFontName.c_str());
            xyprintf(x + tw / 2, ty, L"%ls", item.title.c_str());
            ty += int(18 * zy);
        }
        detail::drawLines(lines, x + tw / 2, ty, lineH, theme::text,
                          int(17 * zy), true);
        y += h + gap;
    }
}

/**
 * @brief Blocking in-window dialog.
 *
 * @param ask  true for a Yes/No confirmation, false for an acknowledgement.
 * @return true for OK/Yes, false for No/Escape.
 */
inline bool showBlocking(const wstring& title, const wstring& body, bool ask) {
    const int W = getwidth(), H = getheight();
    const double zx = LGGraphics::windowData.zoomX;
    const double zy = LGGraphics::windowData.zoomY;
    const double z = min(zx, zy);

    PIMAGE background = newimage(W, H);
    getimage(background, 0, 0, W, H);
    PIMAGE scrim = newimage(W, H);
    ege::setfillcolor(theme::bgDeep, scrim);
    ege::bar(0, 0, W, H, scrim);

    const int dw = int(420 * zx), dh = int(246 * zy);
    const int dx = (W - dw) / 2, dy = (H - dh) / 2;
    const int buttonY = dy + int(164 * zy);
    const int buttonW = int(150 * zx), buttonH = int(42 * zy);

    button::Rect okButton;
    okButton.size(buttonW, buttonH)
        .move(dx + (dw - buttonW) / 2, buttonY)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::mainFontName.c_str())
        .fontsize(int(20 * zy), 0)
        .radius(int(10 * z))
        .frame(1)
        .bgcolor(theme::primary)
        .textcolor(theme::bg)
        .addtext(L"OK");
    okButton.enableTextShadow = false;
    okButton.enableButtonShadow = false;

    button::Rect noButton, yesButton;
    noButton.size(buttonW, buttonH)
        .move(dx + dw / 2 - buttonW - int(6 * zx), buttonY)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::mainFontName.c_str())
        .fontsize(int(20 * zy), 0)
        .radius(int(10 * z))
        .frame(1)
        .bgcolor(theme::panel)
        .textcolor(theme::text)
        .addtext(L"No");
    yesButton.size(buttonW, buttonH)
        .move(dx + dw / 2 + int(6 * zx), buttonY)
        .textalign(CENTER_TEXT, CENTER_TEXT)
        .fontname(LGset::mainFontName.c_str())
        .fontsize(int(20 * zy), 0)
        .radius(int(10 * z))
        .frame(1)
        .bgcolor(theme::primary)
        .textcolor(theme::bg)
        .addtext(L"Yes");
    noButton.enableTextShadow = noButton.enableButtonShadow = false;
    yesButton.enableTextShadow = yesButton.enableButtonShadow = false;

    bool done = false, result = false;
    flushmouse();
    flushkey();
    while (is_run() && !done) {
        while (mousemsg()) {
            mouse_msg msg = getmouse();
            if (ask) {
                noButton.detect(msg);
                yesButton.detect(msg);
                if (noButton.status == 2) {
                    result = false;
                    done = true;
                    break;
                }
                if (yesButton.status == 2) {
                    result = true;
                    done = true;
                    break;
                }
            } else {
                okButton.detect(msg);
                if (okButton.status == 2) {
                    result = true;
                    done = true;
                    break;
                }
            }
        }
        if (done) break;

        while (kbmsg()) {
            key_msg ch = getkey();
            if (ch.msg == key_msg_up) continue;
            if (ch.key == 27) {
                result = !ask;
                done = true;
                break;
            }
            if (ch.key == 13 || ch.key == 32) {
                result = true;
                done = true;
                break;
            }
            if (ask && (ch.key == int('y') || ch.key == int('Y'))) {
                result = true;
                done = true;
                break;
            }
            if (ask && (ch.key == int('n') || ch.key == int('N'))) {
                result = false;
                done = true;
                break;
            }
        }
        if (done) break;

        putimage(0, 0, background);
        ege::putimage_alphablend(nullptr, scrim, 0, 0, 128);

        draw::fillRoundRect(dx + int(2 * zx), dy + int(3 * zy), dw, dh,
                            int(16 * z), theme::shadow);
        draw::fillRoundRect(dx, dy, dw, dh, int(16 * z), theme::panelHi);
        draw::strokeRoundRect(dx, dy, dw, dh, int(16 * z), theme::border, 1);
        draw::accentBar(dx + dw / 2 - int(20 * zx), dy + int(13 * zy),
                        int(40 * zx), int(3 * zy), theme::primary);

        settextjustify(CENTER_TEXT, TOP_TEXT);
        setcolor(theme::primary);
        setfont(-int(25 * zy), 0, LGset::mainFontName.c_str());
        xyprintf(dx + dw / 2, dy + int(20 * zy), L"%ls", title.c_str());
        detail::drawLines(detail::splitLines(body), dx + dw / 2,
                          dy + int(62 * zy), int(22 * zy), theme::text,
                          int(17 * zy), true);

        if (ask) {
            noButton.display();
            yesButton.display();
        } else {
            okButton.display();
        }

        settextjustify(CENTER_TEXT, TOP_TEXT);
        setcolor(theme::textMuted);
        setfont(-int(13 * zy), 0, LGset::mainFontName.c_str());
        xyprintf(dx + dw / 2, dy + dh - int(30 * zy),
                 ask ? L"Enter / Esc  ·  Y / N" : L"Enter / Esc to close");
        settextjustify(LEFT_TEXT, TOP_TEXT);

        delay_fps(60);
    }

    delimage(background);
    delimage(scrim);
    flushmouse();
    flushkey();
    return result;
}

inline void alert(const wstring& title, const wstring& message) {
    showBlocking(title, message, false);
}

inline bool confirm(const wstring& title, const wstring& message) {
    return showBlocking(title, message, true);
}

}  // namespace LGnotice

#endif  // LGOVERLAY_HPP_
