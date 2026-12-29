/* This is GLIB_HEAD.hpp file of SZXC EGE graphics lib.                  */
/* Thanks to EGE: http://xege.org/                                       */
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

#ifndef SZXC_GLIB_HEAD_HPP_
#define SZXC_GLIB_HEAD_HPP_

#ifndef SZXC_DEPRECATED
#define SZXC_DEPRECATED [[deprecated]]
#endif  // SZXC_DEPRECATED
#ifndef SZXC_DEPRECATED_S
#define SZXC_DEPRECATED_S(str) [[deprecated(str)]]
#endif  // SZXC_DEPRECATED_S

#define _GLIB_NAMESPACE_HEAD inline namespace _glib {
#define _GLIB_NAMESPACE_TAIL }

#include <ege.h>
#include <ege/sys_edit.h>

#include <algorithm>
#include <cmath>
#include <deque>
#include <format>
#include <functional>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

/* quick function for window visibility */
inline __attribute__((always_inline)) bool windowIsVisible() {
    return (::GetWindowLong(ege::getHWnd(), GWL_STYLE) & WS_VISIBLE) != 0;
}

_GLIB_NAMESPACE_HEAD

/**
 * @brief Shared palette for the game's screens and widgets.
 *
 * The interface is deliberately flat: a deep blue-black canvas, soft slate
 * panels, and one teal accent that is also used for hints and focus states.
 */
namespace theme {
constexpr ege::color_t bg = 0xff0f1a24;
constexpr ege::color_t bgDeep = 0xff0a131b;
constexpr ege::color_t panel = 0xff162733;
constexpr ege::color_t panelHi = 0xff1d3341;
constexpr ege::color_t border = 0xff2b4657;
constexpr ege::color_t primary = 0xff2ec9b8;
constexpr ege::color_t primaryHi = 0xff74e7d9;
constexpr ege::color_t primaryLo = 0xff168e85;
constexpr ege::color_t text = 0xffedf6f7;
constexpr ege::color_t textMuted = 0xff8ba2b0;
constexpr ege::color_t shadow = 0xff050b11;
constexpr ege::color_t warning = 0xfff3bd61;
constexpr ege::color_t danger = 0xffff7e7e;
constexpr ege::color_t success = 0xff6fd9a9;
constexpr int radius = 12;
constexpr int shadowLayers = 3;
constexpr int shadowOffset = 3;

constexpr int channel(ege::color_t c, int shift) {
    return static_cast<int>((c >> shift) & 0xffu);
}
/**
 * @brief Blend two colours, keeping the opacity of the first one.
 *
 * @param t 0 keeps x, 256 returns y
 */
constexpr ege::color_t mix(ege::color_t x, ege::color_t y, int t) {
    t = t < 0 ? 0 : (t > 256 ? 256 : t);
    return (ege::color_t)(
        (0xffu << 24) |
        ((channel(x, 16) + (channel(y, 16) - channel(x, 16)) * t / 256) << 16) |
        ((channel(x, 8) + (channel(y, 8) - channel(x, 8)) * t / 256) << 8) |
        (channel(x, 0) + (channel(y, 0) - channel(x, 0)) * t / 256));
}
constexpr ege::color_t lighten(ege::color_t c, int t) {
    return mix(c, 0xffffffff, t);
}
constexpr ege::color_t darken(ege::color_t c, int t) {
    return mix(c, 0xff000000, t);
}
/// Perceived brightness in 0..255.
constexpr int luma(ege::color_t c) {
    return (channel(c, 16) * 54 + channel(c, 8) * 183 + channel(c, 0) * 19) >> 8;
}
/// A readable foreground colour for the given background.
constexpr ege::color_t onColor(ege::color_t background) {
    return luma(background) > 150 ? bg : text;
}
}  // namespace theme

namespace draw {
/**
 * @brief Build a rounded-rectangle outline as a flat list of point pairs.
 *
 * The polygon is drawn through EGE's anti-aliased ege_* API.  The plain
 * fillpoly() family bypasses ege_enable_aa() and produces hard, stepped
 * corners.
 */
inline void roundRectPath(int x, int y, int w, int h, int r,
                          std::vector<int>& pts) {
    pts.clear();
    if (w <= 0 || h <= 0) return;
    r = std::max(0, std::min(r, std::min(w, h) / 2));
    if (r == 0) {
        pts = {x, y, x + w, y, x + w, y + h, x, y + h, x, y};
        return;
    }
    const int steps = std::max(6, std::min(r * 2, 32));
    const int cx[4] = {x + r, x + w - r, x + w - r, x + r};
    const int cy[4] = {y + r, y + r, y + h - r, y + h - r};
    const int a0[4] = {180, 270, 0, 90};
    for (int k = 0; k < 4; ++k)
        for (int i = 0; i <= steps; ++i) {
            const double a =
                (a0[k] + 90.0 * i / steps) * (std::numbers::pi / 180.0);
            pts.push_back(
                static_cast<int>(std::lround(cx[k] + r * std::cos(a))));
            pts.push_back(
                static_cast<int>(std::lround(cy[k] + r * std::sin(a))));
        }
    pts.push_back(pts[0]);
    pts.push_back(pts[1]);
}

/// Fill a rounded rectangle, without touching the caller's pen state.
inline void fillRoundRect(int x, int y, int w, int h, int r,
                          ege::color_t color, ege::PIMAGE uiImages = nullptr) {
    if (w <= 0 || h <= 0) return;
    std::vector<int> pts;
    roundRectPath(x, y, w, h, r, pts);
    std::vector<ege::ege_point> epts;
    epts.reserve(pts.size() / 2);
    for (size_t i = 0; i + 1 < pts.size(); i += 2)
        epts.push_back(ege::ege_point{static_cast<float>(pts[i]),
                                      static_cast<float>(pts[i + 1])});
    ege::setfillcolor(color, uiImages);
    ege::ege_fillpoly(static_cast<int>(epts.size()), epts.data(), uiImages);
}

/// Stroke a rounded rectangle with the given colour and width.
inline void strokeRoundRect(int x, int y, int w, int h, int r,
                            ege::color_t color, int width = 1,
                            ege::PIMAGE uiImages = nullptr) {
    if (w <= 0 || h <= 0 || width <= 0) return;
    std::vector<int> pts;
    roundRectPath(x, y, w, h, r, pts);
    std::vector<ege::ege_point> epts;
    epts.reserve(pts.size() / 2);
    for (size_t i = 0; i + 1 < pts.size(); i += 2)
        epts.push_back(ege::ege_point{static_cast<float>(pts[i]),
                                      static_cast<float>(pts[i + 1])});
    ege::setcolor(color, uiImages);
    ege::setlinewidth(width, uiImages);
    ege::ege_drawpoly(static_cast<int>(epts.size()), epts.data(), uiImages);
}

/// Fill a circle; (cx, cy) is the centre and r its radius.
inline void fillCircle(int cx, int cy, int r, ege::color_t color,
                       ege::PIMAGE uiImages = nullptr) {
    if (r <= 0) return;
    ege::setfillcolor(color, uiImages);
    ege::ege_fillcircle(static_cast<float>(cx), static_cast<float>(cy),
                        static_cast<float>(r), uiImages);
}

/// Stroke a circle; (cx, cy) is the centre and r its radius.
inline void strokeCircle(int cx, int cy, int r, ege::color_t color,
                         int width = 1, ege::PIMAGE uiImages = nullptr) {
    if (r <= 0 || width <= 0) return;
    ege::setcolor(color, uiImages);
    ege::setlinewidth(width, uiImages);
    ege::ege_ellipse(static_cast<float>(cx - r), static_cast<float>(cy - r),
                     static_cast<float>(r * 2), static_cast<float>(r * 2), uiImages);
}

/// A small filled capsule used as a section marker.
inline void accentBar(int x, int y, int w, int h, ege::color_t color,
                      ege::PIMAGE uiImages = nullptr) {
    fillRoundRect(x, y, w, h, std::min(w, h) / 2, color, uiImages);
}

template <class... Args>
inline void formattedText(int x, int y, std::format_string<Args...> fmt,
                          Args&&... args) {
    const auto text = std::format(fmt, std::forward<Args>(args)...);
    ege::outtextxy(x, y, text.c_str());
}

template <class... Args>
inline void formattedText(int x, int y, std::wformat_string<Args...> fmt,
                          Args&&... args) {
    const auto text = std::format(fmt, std::forward<Args>(args)...);
    ege::outtextxy(x, y, text.c_str());
}

template <class... Args>
inline void formattedText(int x, int y, ege::PIMAGE target,
                          std::format_string<Args...> fmt, Args&&... args) {
    const auto text = std::format(fmt, std::forward<Args>(args)...);
    ege::outtextxy(x, y, text.c_str(), target);
}

template <class... Args>
inline void formattedText(int x, int y, ege::PIMAGE target,
                          std::wformat_string<Args...> fmt, Args&&... args) {
    const auto text = std::format(fmt, std::forward<Args>(args)...);
    ege::outtextxy(x, y, text.c_str(), target);
}
}  // namespace draw

/**
 * @brief Text input with the native 3D frame removed.
 *
 * EGE's sys_edit always creates a WS_BORDER | WS_EX_CLIENTEDGE window.  That
 * square white frame clashes with the rounded dark controls around it.  This
 * subclass drops the native frame, adds sensible text padding, and lets each
 * screen draw the same rounded outline as the other controls.
 */
class ThemedEdit : public ege::sys_edit {
   private:
    int themeRadius = 8;
    ege::color_t themeEdge = theme::border;

   public:
    void useThemeBorder(int radius) {
        themeRadius = std::max(0, radius);
        if (!m_hwnd) return;
        LONG_PTR style = ::GetWindowLongPtrW(m_hwnd, GWL_STYLE);
        style &= ~WS_BORDER;
        ::SetWindowLongPtrW(m_hwnd, GWL_STYLE, style);
        LONG_PTR exStyle = ::GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE);
        exStyle &= ~WS_EX_CLIENTEDGE;
        ::SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, exStyle);
        ::SetWindowPos(m_hwnd, nullptr, 0, 0, 0, 0,
                       SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                           SWP_FRAMECHANGED);
        ::SendMessageW(m_hwnd, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN,
                       MAKELPARAM(8, 8));
        ::SetWindowRgn(
            m_hwnd,
            ::CreateRoundRectRgn(0, 0, getw() + 1, geth() + 1,
                                 themeRadius * 2, themeRadius * 2),
            TRUE);
    }

    /// Repaint the outline outside the edit rectangle (call after cleardevice).
    void drawThemeBorder(ege::color_t edge = theme::border) {
        if (!m_hwnd || !isvisible()) return;
        if (::GetFocus() == m_hwnd) edge = theme::primary;
        themeEdge = edge;
        draw::strokeRoundRect(getx() - 1, gety() - 1, getw() + 2, geth() + 2,
                              themeRadius + 1, themeEdge, 2);
    }
};  // class ThemedEdit

/**
 * @brief Namespace for operations on images.
 */
namespace images {

/**
 * @brief Copy one image to another.
 * @param dstimg destination image
 * @param srcimg source image
 */
void copy(ege::PIMAGE& dstimg, ege::PIMAGE& srcimg);
/**
 * @brief Zoom a image.
 * @param uiImages target image
 * @param zoomWidth target width
 * @param zoomHeight target height
 */
void zoom(ege::PIMAGE& uiImages, int zoomWidth, int zoomHeight);

/**
 * @brief Set the Window Transparent object
 * @param enable whether enabled
 * @param alpha value
 */
void setWindowTransparent(bool enable, int alpha = 0xFF);

}  // namespace images

namespace text {

/**
 * @category glib.text
 * @brief Easy struct for a piece of text.
 */
struct Single {
    ege::color_t color;
    std::wstring text, font;
    int fontHeight, fontWidth;
    Single() {};
    Single(ege::color_t _color, std::wstring _text)
        : color(_color), text(_text) {};
    Single(ege::color_t _color, std::wstring _text, std::wstring _font, int _fH,
           int _fW = 0)
        : color(_color),
          text(_text),
          font(_font),
          fontHeight(_fH),
          fontWidth(_fW) {};

    int width(ege::PIMAGE _pimg = nullptr) {
        setfont(fontHeight, fontWidth, font.c_str(), _pimg);
        return textwidth(text.c_str(), _pimg);
    }
    int height(ege::PIMAGE _pimg = nullptr) {
        setfont(fontHeight, fontWidth, font.c_str(), _pimg);
        return textheight(text.c_str(), _pimg);
    }

    void print(int _X, int _Y, ege::PIMAGE _pimg = nullptr) {
        ege::setcolor(color, _pimg);
        ege::setfont(fontHeight, fontWidth, font.c_str(), _pimg);
        ege::setbkmode(TRANSPARENT, _pimg);
        ege::outtextxy(_X, _Y, text.c_str(), _pimg);
    }
};

/**
 * @category glib.text
 * @brief Easy struct for a text attached to a variable integer.
 */
struct VarInt {
    int* var = nullptr;
    std::function<int()> getter;
    ege::color_t color;
    std::wstring sbText;
    std::wstring font;
    int fontHeight, fontWidth;
    VarInt() {};
    VarInt(int* _var) : var(_var) {};
    VarInt(int* _var, ege::color_t _color) : var(_var), color(_color) {};
    VarInt(int* _var, ege::color_t _color, std::wstring _sbText)
        : var(_var), color(_color), sbText(_sbText) {};
    VarInt(int* _var, ege::color_t _color, std::wstring _sbText,
           std::wstring _font, int _fH, int _fW = 0)
        : var(_var),
          color(_color),
          sbText(_sbText),
          font(_font),
          fontHeight(_fH),
          fontWidth(_fW) {};
    VarInt(std::function<int()> _getter, ege::color_t _color,
           std::wstring _sbText, std::wstring _font, int _fH, int _fW = 0)
        : getter(std::move(_getter)),
          color(_color),
          sbText(std::move(_sbText)),
          font(std::move(_font)),
          fontHeight(_fH),
          fontWidth(_fW) {};

    int value() const { return var ? *var : getter(); }

    int width(ege::PIMAGE _pimg = nullptr) {
        setfont(fontHeight, fontWidth, font.c_str(), _pimg);
        const std::wstring text = std::format(L"{}", value());
        return textwidth(text.c_str(), _pimg);
    }
    int height(ege::PIMAGE _pimg = nullptr) {
        setfont(fontHeight, fontWidth, font.c_str(), _pimg);
        const std::wstring text = std::format(L"{}", value());
        return textheight(text.c_str(), _pimg);
    }

    void print(int _X, int _Y, ege::PIMAGE _pimg = nullptr) {
        setcolor(color, _pimg);
        setfont(fontHeight, fontWidth, font.c_str(), _pimg);
        ege::setbkmode(TRANSPARENT, _pimg);
        const std::wstring text = std::format(L"{}{}", sbText, value());
        outtextxy(_X, _Y, text.c_str(), _pimg);
    }
};

/**
 * @category glib.text
 * @brief Struct for texts on a single line.
 */
struct Line {
    std::deque<Single> text;
    Line() {};
    Line(std::deque<Single> _text) : text(_text) {};

    void push_front(Single _stext) { text.push_front(_stext); }
    void push_front(ege::color_t _color, std::wstring _stext) {
        text.emplace_front(_color, _stext);
    }
    void push_back(Single _stext) { text.push_back(_stext); }
    void push_back(ege::color_t _color, std::wstring _stext) {
        text.emplace_back(_color, _stext);
    }
    void pop_front() { text.pop_front(); }
    void pop_back() { text.pop_back(); }

    int width(ege::PIMAGE _pimg = nullptr) {
        int ret = 0;
        for (auto& t : text) ret += t.width(_pimg);
        return ret;
    }
    int height(ege::PIMAGE _pimg = nullptr) {
        int ret = 0;
        for (auto& t : text) ret = std::max(ret, t.height(_pimg));
        return ret;
    }

    void print(int _X, int _Y, ege::PIMAGE _pimg = nullptr) {
        int x = _X, y = _Y;
        for (auto& t : text) {
            t.print(x, y, _pimg);
            x += t.width();
        }
    }
};

}  // namespace text

namespace button {

class Rect {
   private:
    ege::PIMAGE buttonImage;      // image info
    ege::PIMAGE backgroundImage;  // background image
    int backgroundImageWidth, backgroundImageHeight;
    int buttonWidth, buttonHeight;   // width & height
    ege::color_t backgroundColor;    // background color
    ege::color_t textColor;          // text color
    std::vector<std::wstring> text;  // text
    std::wstring fontName;           // font face name
    int fontHeight, fontWidth;       // font height & width
    int frameWidth;
    bool enableAutoFrameColor;
    ege::color_t frameColor;
    int walign, halign;        // align method
    int locationX, locationY;  // location on screen
    int cornerRadius;          // < 0: derive a radius from the height
   public:
    bool enableTextShadow;
    int textShadowWeight;
    bool enableShadow;
    bool enableButtonShadow;
    int status;  // button status: free(0) / cursor-on(1) / clicked(2)
    std::function<void()> clickEvent;  // event when clicked
    explicit Rect();
    ~Rect();
    Rect(int _width, int _height);
    Rect(Rect&& but);
    Rect(const Rect& but);
    inline Rect& draw();
    inline Rect& display(ege::PIMAGE uiImages = nullptr);
    inline Rect& size(int _width, int _height);
    inline Rect& bgcolor(ege::color_t _color);
    inline Rect& textcolor(ege::color_t _color);
    inline Rect& addtext(std::wstring _text);
    inline Rect& poptext();
    inline Rect& cleartext();
    inline Rect& fontname(std::wstring _fontName);
    inline Rect& fontsize(int _fontHeight, int _fontWidth);
    inline Rect& move(int _X, int _Y);
    inline Rect& textalign(int _walign = -1, int _halign = -1);
    inline Rect& event(std::function<void()> event);
    inline Rect& frame(int _width);
    inline Rect& framecolor(bool _enableAuto = 1,
                            ege::color_t _color = 0xffffffff);
    inline Rect& bgimage(ege::PIMAGE _img);
    inline Rect& bgsize(int _width, int _height);
    inline Rect& delbgimage();
    inline Rect& radius(int _radius);
    inline Rect& operator=(const Rect& but);
    SZXC_DEPRECATED inline Rect& detect();
    inline bool detect(ege::mouse_msg _mouse);
};

class Circ {
   private:
    ege::PIMAGE buttonImage;  // image info
    ege::PIMAGE backgroundImage;
    int backgroundImageWidth, backgroundImageHeight;
    int buttonRadius;                // radius
    ege::color_t backgroundColor;    // background color
    ege::color_t textColor;          // text color
    std::vector<std::wstring> text;  // text
    std::wstring fontName;           // font face name
    int fontHeight, fontWidth;       // font height & width
    int frameWidth;
    bool enableAutoFrameColor;
    ege::color_t frameColor;
    int walign, halign;        // align method
    int locationX, locationY;  // location on screen
   public:
    bool enableTextShadow;
    int textShadowWeight;
    bool enableShadow;
    bool enableButtonShadow;
    int status;  // button status: free(0) / cursor-on(1) / clicked(2)
    std::function<void()> clickEvent;  // event when clicked
    explicit Circ();
    ~Circ();
    Circ(int _radius);
    Circ(Circ&& but);
    Circ(const Circ& but);
    inline Circ& draw();
    inline Circ& display(ege::PIMAGE uiImages = nullptr);
    inline Circ& radius(int _radius);
    inline Circ& bgcolor(ege::color_t _color);
    inline Circ& textcolor(ege::color_t _color);
    inline Circ& addtext(std::wstring _text);
    inline Circ& poptext();
    inline Circ& cleartext();
    inline Circ& fontname(std::wstring _fontName);
    inline Circ& fontsize(int _fontHeight, int _fontWidth);
    inline Circ& move(int _X, int _Y);
    inline Circ& textalign(int _walign = -1, int _halign = -1);
    inline Circ& event(std::function<void()> event);
    inline Circ& frame(int _width);
    inline Circ& framecolor(bool _enableAuto = 1,
                            ege::color_t _color = 0xffffffff);
    inline Circ& bgimage(ege::PIMAGE _img);
    inline Circ& bgsize(int _width, int _height);
    inline Circ& delbgimage();
    inline Circ& operator=(const Circ& but);
    SZXC_DEPRECATED inline Circ& detect();
    inline bool detect(ege::mouse_msg _mouse);
};
}  // namespace button

namespace checkbox {

class Rect {
   private:
    ege::PIMAGE boxImage;
    int boxWidth, boxHeight;
    int locationX, locationY;
    ege::color_t backgroundColor;
    ege::color_t frameColor;
    int frameWidth;
    ege::color_t fillColor;

   public:
    bool pressed;
    bool enabled;
    int status; /* button status: free(0) / cursor-on(1) / clicked(2) */
    bool* varPtr;
    std::function<void()> clickEvent;
    explicit Rect();
    ~Rect();
    inline Rect& draw();
    inline Rect& display(ege::PIMAGE uiImages = nullptr);
    inline int gwidth();
    inline int gheight();
    inline std::pair<int, int> gsize();
    inline Rect& size(int _width, int _height);
    inline Rect& bgcolor(ege::color_t _color);
    inline Rect& move(int _X, int _Y);
    inline Rect& event(decltype(clickEvent) _event);
    inline Rect& frame(int _width);
    inline Rect& framecolor(ege::color_t _color);
    inline Rect& fillcolor(ege::color_t _color);
    SZXC_DEPRECATED inline Rect& detect();
    inline bool detect(ege::mouse_msg _mouse);
    inline Rect& variable(bool* _varPtr);
    inline Rect& changeState();
};

struct RectWithText {
    int locX, locY;
    ege::color_t bgColor;
    ege::PIMAGE textImage;
    checkbox::Rect checkBox;
    text::Line boxText;
    int blankWidth;

    explicit RectWithText();
    ~RectWithText();

    inline RectWithText& move(int _X, int _Y);

    SZXC_DEPRECATED inline RectWithText& detect();
    inline bool detect(ege::mouse_msg _mouse);
    inline RectWithText& draw();
    inline RectWithText& display(int _X, int _Y, ege::PIMAGE uiImages = nullptr);
};

}  // namespace checkbox

namespace page {

class Page;
class ScrBar;

// Enum to specify type of a page item.
enum class ItemType {
    SUBIMAGE,
    SUBPAGE,
    TEXT_VARINT,
    TEXT_LINE,
    TEXT_COND,
    BUTTON_RECT,
    BUTTON_CIRC,
    CHKBOX_RECT,
    CHKBOX_RECT_WITH_TEXT,
};

struct Item {
    ItemType iType;
    int locX, locY;
    union {
        ege::PIMAGE subImage;
        Page* subPage;
        text::VarInt* vIText;
        text::Line* lText;
        // text::conditionText* cdtnText; // todo))
        button::Rect* rButton;
        button::Circ* cButton;
        checkbox::Rect* rChkBox;
        checkbox::RectWithText* cBText;
    } info;

    inline Item() = default;
    inline Item(decltype(iType) _iType) : iType(_iType) {};
    inline Item(decltype(iType) _iType, int _locX, int _locY)
        : iType(_iType), locX(_locX), locY(_locY) {};

    inline void move(int _X, int _Y);
    inline void downLoc();

    template <typename _Ftn_t>
    inline void work(_Ftn_t _ftn);
    template <typename _Ftn_t, typename _Rtn_t>
    inline _Rtn_t workRet(_Ftn_t _ftn);
    // inline ~Item() { work([](auto _itm)->void{delete(&_itm);}); }
};

// todo))
struct ScrBar {
    double fromRatio;
    double toRatio;
    int barWidth;
    int barLength;
    // Todo)): drag function.
    inline void draw();
    inline void display();
};

class Page {
   public:
    // specify class types
    using item_t = Item;
    using ctn_t = std::vector<item_t>;
    using scroll_t = ScrBar;

   private:
    ege::PIMAGE pageImage;
    Page* parentPage;
    int sizeX, sizeY;
    ege::color_t bgColor;
    int locX, locY;
    struct {
        int lX, lY;
    } dispSize;
    ctn_t content;
    scroll_t scrBarV, scrBarH;
    bool enableVBar, enableHBar;

   public:
    Page() : pageImage(ege::newimage()), parentPage(nullptr) {};
    Page(Page* _parent) : pageImage(ege::newimage()), parentPage(_parent) {};
    Page(Page* _parent, int _sizeX, int _sizeY, int _locX, int _locY)
        : sizeX(_sizeX),
          sizeY(_sizeY),
          locX(_locX),
          locY(_locY),
          dispSize(decltype(dispSize){_sizeX, _sizeY}) {
        pageImage = ege::newimage(_sizeX, _sizeY);
        parentPage = _parent;
    };
    ~Page() { ege::delimage(pageImage); }

    inline Page& size(int _sizeX, int _sizeY);
    inline Page& width(int _sizeX);
    inline Page& height(int _sizeY);
    inline Page& move(int _locX, int _locY);
    inline Page& setBgColor(ege::color_t _color);
    inline Page& dSize(int _sizeX, int _sizeY);
    inline Page& dWidth(int _sizeX);
    inline Page& dHeight(int _sizeY);

    // overall mouse & keyboard detect (for interactive items, e.g.buttons)
    // this mode of message collecting is deprecated, and will be removed.
    SZXC_DEPRECATED inline Page& detect();
    // overall mouse & keyboard detect (for interactive items, e.g.buttons)
    // right implementation.
    inline bool detect(ege::mouse_msg _mouse);
    // draw page backstage
    inline Page& draw();
    // draw page frontstage (including backstage)
    inline Page& display(ege::PIMAGE uiImages);

    // get the content itself
    inline ctn_t& gContent();
    // get the content items count
    inline ctn_t::size_type cSize() const;
    // add a new page item
    inline Page& addItem(const Page::item_t& _item);
    // pop the last page item
    inline Page& popItem();
    // delete a specific page item
    inline Page& delItem(int _pos);
    // get the page item (itself) at the front
    inline item_t& frontItem();
    // get the page item (itself) at the back
    inline item_t& backItem();
    // get a specific page item (itself)
    inline item_t& getItem(int _pos);
    // get a specific page item (its iterator)
    inline ctn_t::iterator getItemIt(int _pos);

    inline __attribute__((always_inline)) void run();  // todo)) how to run?
};

}  // namespace page

_GLIB_NAMESPACE_TAIL  // inline namespace glib

#endif  // SZXC_GLIB_HEAD_HPP_
