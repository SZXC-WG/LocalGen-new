/* This is GLIB_image.hpp file of SZXC-WG graphics lib.                  */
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

#ifndef LG_GLIB_IMAGE_HPP_
#define LG_GLIB_IMAGE_HPP_

#include "GLIB_HEAD.hpp"

_GLIB_NAMESPACE_HEAD

namespace images {

void copy(ege::PIMAGE& dstimg, ege::PIMAGE& srcimg) {
    if (dstimg == nullptr || srcimg == nullptr) return;
    getimage(dstimg, srcimg, 0, 0, getwidth(srcimg), getheight(srcimg));
}
void zoom(ege::PIMAGE& uiImages, int zoomWidth, int zoomHeight) {
    if ((uiImages == nullptr) ||
        (zoomWidth == getwidth(uiImages) && zoomHeight == getheight(uiImages)))
        return;

    ege::PIMAGE zoomImage = ege::newimage(zoomWidth, zoomHeight);
    putimage(zoomImage, 0, 0, zoomWidth, zoomHeight, uiImages, 0, 0, getwidth(uiImages),
             getheight(uiImages));
    delimage(uiImages);

    uiImages = zoomImage;
}

void setWindowTransparent(bool enable, int alpha) {
    HWND egeHwnd = ege::getHWnd();
    LONG nRet = ::GetWindowLong(egeHwnd, GWL_EXSTYLE);
    nRet |= WS_EX_LAYERED;
    ::SetWindowLong(egeHwnd, GWL_EXSTYLE, nRet);
    if (!enable) alpha = 0xFF;
    SetLayeredWindowAttributes(egeHwnd, 0, alpha, LWA_ALPHA);
}

}  // namespace images

_GLIB_NAMESPACE_TAIL

#endif  // LG_GLIB_IMAGE_HPP_
