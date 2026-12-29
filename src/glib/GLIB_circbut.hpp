/* This is GLIB_circbut.hpp file of SZXC-WG EGE graphics lib.            */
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

#ifndef LG_GLIB_CIRCBUT_HPP_
#define LG_GLIB_CIRCBUT_HPP_

#include "GLIB_HEAD.hpp"

_GLIB_NAMESPACE_HEAD

namespace button {

Circ::Circ() {
    buttonImage = ege::newimage();
    backgroundImage = nullptr;
    backgroundImageWidth = backgroundImageHeight = 0;
    buttonRadius = 1;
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
    enableTextShadow = false;
    textShadowWeight = 1;
    enableShadow = true;
    enableButtonShadow = true;
    status = 0;
}
Circ::~Circ() {
    if (buttonImage) ege::delimage(buttonImage);
    if (backgroundImage) ege::delimage(backgroundImage);
}
Circ::Circ(int _radius) : Circ() { buttonRadius = _radius; }
Circ::Circ(Circ&& but) : Circ() { *this = but; }
Circ::Circ(const Circ& but) : Circ() { *this = but; }

inline Circ& Circ::operator=(const Circ& but) {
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
    buttonRadius = but.buttonRadius;
    backgroundColor = but.backgroundColor, textColor = but.textColor;
    text = but.text;
    fontName = but.fontName;
    fontHeight = but.fontHeight, fontWidth = but.fontWidth;
    frameWidth = but.frameWidth;
    enableAutoFrameColor = but.enableAutoFrameColor;
    frameColor = but.frameColor;
    walign = but.walign, halign = but.halign;
    locationX = but.locationX, locationY = but.locationY;
    enableTextShadow = but.enableTextShadow;
    textShadowWeight = but.textShadowWeight;
    enableShadow = but.enableShadow;
    enableButtonShadow = but.enableButtonShadow;
    status = but.status;
    clickEvent = but.clickEvent;
    return *this;
}

inline Circ& Circ::draw() {
    const bool shadow = enableShadow && enableButtonShadow;
    const int margin = shadow ? theme::shadowOffset : 0;
    const int side = buttonRadius * 2 + margin + (shadow ? 1 : 0);
    ege::delimage(buttonImage);
    buttonImage = ege::newimage(side, side);
    ege::ege_enable_aa(buttonImage);
    ege::setbkcolor(theme::bg, buttonImage);
    ege::setbkcolor_f(theme::bg, buttonImage);
    ege::cleardevice(buttonImage);
    ege::setbkmode(TRANSPARENT, buttonImage);

    if (shadow) {
        for (int k = theme::shadowLayers; k >= 1; --k) {
            const ege::color_t shade =
                theme::mix(theme::bg, theme::shadow, 180 - (k - 1) * 45);
            draw::fillCircle(buttonRadius + k, buttonRadius + k, buttonRadius,
                             shade, buttonImage);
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

    if (frameWidth > 0) {
        ege::color_t border = enableAutoFrameColor ? theme::border : frameColor;
        if (status == 1)
            border = theme::primaryHi;
        else if (status == 2)
            border = theme::primary;
        draw::fillCircle(buttonRadius, buttonRadius, buttonRadius, border,
                         buttonImage);
        draw::fillCircle(buttonRadius, buttonRadius,
                         std::max(0, buttonRadius - frameWidth), fill,
                         buttonImage);
    } else {
        draw::fillCircle(buttonRadius, buttonRadius, buttonRadius, fill,
                         buttonImage);
    }

    if (backgroundImage != nullptr) {
        if (ege::getwidth(backgroundImage) != backgroundImageWidth ||
            ege::getheight(backgroundImage) != backgroundImageHeight)
            images::zoom(backgroundImage, backgroundImageWidth,
                         backgroundImageHeight);
        ege::putimage_withalpha(buttonImage, backgroundImage,
                                buttonRadius - backgroundImageWidth / 2,
                                buttonRadius - backgroundImageHeight / 2);
    }

    ege::setfont(-fontHeight, fontWidth, fontName.c_str(), buttonImage);
    ege::settextjustify(walign, halign, buttonImage);
    int ox, oy;
    if (walign == ege::LEFT_TEXT)
        ox = 0;
    else if (walign == ege::CENTER_TEXT)
        ox = buttonRadius;
    else
        ox = buttonRadius * 2 - 1;
    if (halign == ege::TOP_TEXT)
        oy = 0;
    else if (halign == ege::CENTER_TEXT)
        oy = (buttonRadius * 2 -
              fontHeight * (static_cast<int>(text.size()) - 1)) / 2;
    else
        oy = buttonRadius * 2 -
             fontHeight * (static_cast<int>(text.size()) - 1) - 1;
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
    return *this;
}
inline Circ& Circ::display(ege::PIMAGE uiImages) {
    draw();
    ege::putimage(uiImages, locationX - buttonRadius, locationY - buttonRadius,
                  buttonImage);
    return *this;
}
inline Circ& Circ::radius(int _radius) {
    buttonRadius = _radius;
    return *this;
}
inline Circ& Circ::bgcolor(ege::color_t _color) {
    backgroundColor = _color;
    return *this;
}
inline Circ& Circ::textcolor(ege::color_t _color) {
    textColor = _color;
    return *this;
}
inline Circ& Circ::addtext(std::wstring _text) {
    text.push_back(_text);
    return *this;
}
inline Circ& Circ::poptext() {
    if (!text.empty()) text.pop_back();
    return *this;
}
inline Circ& Circ::cleartext() {
    text.clear();
    return *this;
}
inline Circ& Circ::fontname(std::wstring _fontName) {
    fontName = _fontName;
    return *this;
}
inline Circ& Circ::fontsize(int _fontHeight, int _fontWidth) {
    fontHeight = _fontHeight;
    fontWidth = _fontWidth;
    return *this;
}
inline Circ& Circ::move(int _X, int _Y) {
    locationY = _Y, locationX = _X;
    return *this;
}
inline Circ& Circ::textalign(int _walign, int _halign) {
    if (_walign != -1) walign = _walign;
    if (_halign != -1) halign = _halign;
    return *this;
}
inline Circ& Circ::event(std::function<void()> event) {
    clickEvent = event;
    return *this;
}
inline Circ& Circ::frame(int _width) {
    frameWidth = _width;
    return *this;
}
inline Circ& Circ::framecolor(bool _enableAuto, ege::color_t _color) {
    enableAutoFrameColor = _enableAuto, frameColor = _color;
    return *this;
}
inline Circ& Circ::bgimage(ege::PIMAGE _img) {
    if (backgroundImage == nullptr) backgroundImage = ege::newimage();
    images::copy(backgroundImage, _img);
    backgroundImageWidth = ege::getwidth(backgroundImage);
    backgroundImageHeight = ege::getheight(backgroundImage);
    return *this;
}
inline Circ& Circ::bgsize(int _width, int _height) {
    backgroundImageWidth = _width, backgroundImageHeight = _height;
    return *this;
}
inline Circ& Circ::delbgimage() {
    if (backgroundImage) ege::delimage(backgroundImage);
    backgroundImage = nullptr;
    return *this;
}
inline Circ& Circ::detect() {
    POINT mousePos;
    GetCursorPos(&mousePos);
    ScreenToClient(ege::getHWnd(), &mousePos);
    double dist = std::hypot(mousePos.x - locationX, mousePos.y - locationY);
    if (dist > buttonRadius) return status = 0, *this;
    while (ege::mousemsg()) {
        ege::mouse_msg msg = ege::getmouse();
        if (std::hypot(msg.x - locationX, msg.y - locationY) <= buttonRadius &&
            msg.is_left() && msg.is_down())
            return status = 2, *this;
    }
    return status = 1, *this;
}
inline bool Circ::detect(ege::mouse_msg _mouse) {
    _mouse.x -= locationX;
    _mouse.y -= locationY;
    if (std::hypot(_mouse.x, _mouse.y) > buttonRadius) return status = 0, false;
    if (_mouse.is_left() && _mouse.is_down())
        status = 2;
    else
        status = 1;
    return true;
}

}  // namespace button

_GLIB_NAMESPACE_TAIL

#endif  // LG_GLIB_CIRCBUT_HPP_
