/* This is GLIB_rectbut.hpp file of SZXC-WG EGE graphics lib.            */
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

#ifndef LG_GLIB_RECTBUT_HPP_
#define LG_GLIB_RECTBUT_HPP_

#include "GLIB_HEAD.hpp"

_GLIB_NAMESPACE_HEAD

namespace button {

Rect::Rect() {
    buttonImage = ege::newimage();
    backgroundImage = nullptr;
    backgroundImageWidth = backgroundImageHeight = 0;
    buttonWidth = buttonHeight = 1;
    backgroundColor = theme::panel;
    textColor = theme::text;
    fontName = L"Quicksand";
    fontHeight = 20;
    fontWidth = 0;
    frameWidth = 1;
    enableAutoFrameColor = true;
    frameColor = theme::border;
    walign = ege::LEFT_TEXT, halign = ege::TOP_TEXT;
    locationX = locationY = 0;
    cornerRadius = -1;
    enableTextShadow = false;
    textShadowWeight = 1;
    enableShadow = 1;
    enableButtonShadow = 1;
    status = 0;
}
Rect::~Rect() {
    if (buttonImage) ege::delimage(buttonImage);
    if (backgroundImage) ege::delimage(backgroundImage);
}
Rect::Rect(int _width, int _height) : Rect() {
    buttonHeight = _height, buttonWidth = _width;
}
Rect::Rect(Rect&& but) : Rect() { *this = but; }
Rect::Rect(const Rect& but) : Rect() { *this = but; }

inline Rect& Rect::operator=(const Rect& but) {
    if (this == &but) return *this;

    if (buttonImage) ege::delimage(buttonImage);
    buttonImage = ege::newimage();
    if (backgroundImage) ege::delimage(backgroundImage);
    backgroundImage = nullptr;
    if (but.backgroundImage != nullptr) {
        backgroundImage = ege::newimage();
        ege::getimage(backgroundImage, but.backgroundImage, 0, 0,
                      ege::getwidth(but.backgroundImage),
                      ege::getheight(but.backgroundImage));
    }
    backgroundImageWidth = but.backgroundImageWidth;
    backgroundImageHeight = but.backgroundImageHeight;
    buttonWidth = but.buttonWidth, buttonHeight = but.buttonHeight;
    backgroundColor = but.backgroundColor, textColor = but.textColor;
    text = but.text;
    fontName = but.fontName;
    fontHeight = but.fontHeight, fontWidth = but.fontWidth;
    frameWidth = but.frameWidth;
    enableAutoFrameColor = but.enableAutoFrameColor;
    frameColor = but.frameColor;
    walign = but.walign, halign = but.halign;
    locationX = but.locationX, locationY = but.locationY;
    cornerRadius = but.cornerRadius;
    enableTextShadow = but.enableTextShadow;
    textShadowWeight = but.textShadowWeight;
    enableShadow = but.enableShadow;
    enableButtonShadow = but.enableButtonShadow;
    status = but.status;
    clickEvent = but.clickEvent;
    return *this;
}

inline Rect& Rect::draw() {
    const bool shadow = enableShadow && enableButtonShadow;
    const int margin = shadow ? theme::shadowOffset : 0;
    ege::delimage(buttonImage);
    buttonImage =
        ege::newimage(buttonWidth + margin + (shadow ? 1 : 0),
                      buttonHeight + margin + (shadow ? 1 : 0));
    ege::ege_enable_aa(buttonImage);
    ege::setbkcolor(theme::bg, buttonImage);
    ege::setbkcolor_f(theme::bg, buttonImage);
    ege::cleardevice(buttonImage);
    ege::setbkmode(TRANSPARENT, buttonImage);

    const int r = cornerRadius >= 0
                      ? std::max(0, std::min(cornerRadius,
                                             std::min(buttonWidth, buttonHeight) / 2))
                      : std::min(buttonHeight / 3, theme::radius);

    if (shadow) {
        for (int k = theme::shadowLayers; k >= 1; --k) {
            const ege::color_t shade =
                theme::mix(theme::bg, theme::shadow, 180 - (k - 1) * 45);
            draw::fillRoundRect(k, k, buttonWidth, buttonHeight, r, shade,
                                buttonImage);
        }
    }

    ege::color_t fill = backgroundColor;
    if (status == 1)
        fill = theme::luma(backgroundColor) > 170
                   ? theme::darken(backgroundColor, 20)
                   : theme::lighten(backgroundColor, 24);
    else if (status == 2)
        fill = theme::luma(backgroundColor) > 170
                   ? theme::darken(backgroundColor, 42)
                   : theme::darken(backgroundColor, 18);

    draw::fillRoundRect(0, 0, buttonWidth, buttonHeight, r, fill, buttonImage);
    if (backgroundImage != nullptr) {
        if (ege::getwidth(backgroundImage) != backgroundImageWidth ||
            ege::getheight(backgroundImage) != backgroundImageHeight)
            images::zoom(backgroundImage, backgroundImageWidth,
                         backgroundImageHeight);
        ege::putimage_withalpha(
            buttonImage, backgroundImage,
            (buttonWidth - backgroundImageWidth) / 2,
            (buttonHeight - backgroundImageHeight) / 2);
    }

    ege::setfont(-fontHeight, fontWidth, fontName.c_str(), buttonImage);
    ege::settextjustify(walign, halign, buttonImage);
    int ox, oy;
    if (walign == ege::LEFT_TEXT)
        ox = 0;
    else if (walign == ege::CENTER_TEXT)
        ox = buttonWidth / 2;
    else
        ox = buttonWidth - 1;
    if (halign == ege::TOP_TEXT)
        oy = 0;
    else if (halign == ege::CENTER_TEXT)
        oy = (buttonHeight - fontHeight * (static_cast<int>(text.size()) - 1)) / 2;
    else
        oy = buttonHeight - fontHeight * (static_cast<int>(text.size()) - 1) - 1;
    for (const auto& s : text) {
        if (enableTextShadow) {
            ege::setcolor(theme::darken(fill, 130), buttonImage);
            ege::outtextxy(ox + textShadowWeight, oy + textShadowWeight,
                           s.c_str(), buttonImage);
        }
        ege::setcolor(textColor, buttonImage);
        ege::outtextxy(ox, oy, s.c_str(), buttonImage);
        oy += fontHeight;
    }

    if (frameWidth > 0) {
        ege::color_t border = enableAutoFrameColor ? theme::border : frameColor;
        if (status == 1)
            border = theme::primaryHi;
        else if (status == 2)
            border = theme::primary;
        // The stroke is centred on the path.  Stroking along the bitmap edge
        // clips the top/left half of the line while the bottom/right half
        // remains visible, so inset the path by its half-width first.
        const int inset = std::max(1, (frameWidth + 1) / 2);
        draw::strokeRoundRect(inset, inset, buttonWidth - inset * 2,
                              buttonHeight - inset * 2,
                              std::max(0, r - inset), border, frameWidth,
                              buttonImage);
    }
    return *this;
}
inline Rect& Rect::display(ege::PIMAGE uiImages) {
    draw();
    ege::putimage(uiImages, locationX, locationY, buttonImage);
    return *this;
}
inline Rect& Rect::size(int _width, int _height) {
    buttonHeight = _height;
    buttonWidth = _width;
    return *this;
}
inline Rect& Rect::bgcolor(ege::color_t _color) {
    backgroundColor = _color;
    return *this;
}
inline Rect& Rect::textcolor(ege::color_t _color) {
    textColor = _color;
    return *this;
}
inline Rect& Rect::addtext(std::wstring _text) {
    text.push_back(_text);
    return *this;
}
inline Rect& Rect::poptext() {
    if (!text.empty()) text.pop_back();
    return *this;
}
inline Rect& Rect::cleartext() {
    text.clear();
    return *this;
}
inline Rect& Rect::fontname(std::wstring _fontName) {
    fontName = _fontName;
    return *this;
}
inline Rect& Rect::fontsize(int _fontHeight, int _fontWidth) {
    fontHeight = _fontHeight;
    fontWidth = _fontWidth;
    return *this;
}
inline Rect& Rect::move(int _X, int _Y) {
    locationY = _Y, locationX = _X;
    return *this;
}
inline Rect& Rect::textalign(int _walign, int _halign) {
    if (_walign != -1) walign = _walign;
    if (_halign != -1) halign = _halign;
    return *this;
}
inline Rect& Rect::event(std::function<void()> event) {
    clickEvent = event;
    return *this;
}
inline Rect& Rect::frame(int _width) {
    frameWidth = _width;
    return *this;
}
inline Rect& Rect::framecolor(bool _enableAuto, ege::color_t _color) {
    enableAutoFrameColor = _enableAuto, frameColor = _color;
    return *this;
}
inline Rect& Rect::bgimage(ege::PIMAGE _img) {
    if (backgroundImage == nullptr) backgroundImage = ege::newimage();
    images::copy(backgroundImage, _img);
    backgroundImageWidth = ege::getwidth(backgroundImage);
    backgroundImageHeight = ege::getheight(backgroundImage);
    return *this;
}
inline Rect& Rect::bgsize(int _width, int _height) {
    backgroundImageWidth = _width, backgroundImageHeight = _height;
    return *this;
}
inline Rect& Rect::delbgimage() {
    if (backgroundImage) ege::delimage(backgroundImage);
    backgroundImage = nullptr;
    return *this;
}
inline Rect& Rect::radius(int _radius) {
    cornerRadius = _radius;
    return *this;
}
inline Rect& Rect::detect() {
    POINT mousePos;
    GetCursorPos(&mousePos);
    ScreenToClient(ege::getHWnd(), &mousePos);
    if (mousePos.x < locationX ||
        mousePos.x > std::min(locationX + buttonWidth - 1, ege::getwidth()) ||
        mousePos.y < locationY ||
        mousePos.y > std::min(locationY + buttonHeight - 1, ege::getheight()))
        return status = 0, *this;
    while (ege::mousemsg()) {
        ege::mouse_msg msg = ege::getmouse();
        if (!(msg.x < locationX ||
              msg.x > std::min(locationX + buttonWidth - 1, ege::getwidth()) ||
              msg.y < locationY ||
              msg.y >
                  std::min(locationY + buttonHeight - 1, ege::getheight())) &&
            msg.is_left() && msg.is_down())
            return status = 2, *this;
    }
    return status = 1, *this;
}
inline bool Rect::detect(ege::mouse_msg _mouse) {
    _mouse.x -= locationX;
    _mouse.y -= locationY;
    if (_mouse.x < 0 || _mouse.x > buttonWidth - 1 || _mouse.y < 0 ||
        _mouse.y > buttonHeight - 1)
        return status = 0, false;
    if (_mouse.is_left() && _mouse.is_down())
        status = 2;
    else
        status = 1;
    return true;
}

}  // namespace button

_GLIB_NAMESPACE_TAIL

#endif  // LG_GLIB_RECTBUT_HPP_
