/* This is the MAIN program of LocalGen.                                 */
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

#ifndef LGMAIN_CPP_
#define LGMAIN_CPP_

#if __cplusplus < 202002L
#	error This program should be compiled under the C++20\
standard or higher. If you use the C++ standard under\
it, please use a standard greater. In G++, you can\
compile with option -std=c++20 or -std=gnu++20 to\
use the C++20 standard.
#endif  // < C++20

/*************** header files ***************/

// SZXC-WG Graphics Lib (based on EGE)

#include "glib/GLIB_HEAD.hpp"
#include "glib/GLIB_circbut.hpp"
#include "glib/GLIB_image.hpp"
#include "glib/GLIB_page.hpp"
#include "glib/GLIB_rectbut.hpp"
#include "glib/GLIB_rectcbox.hpp"

// LG core header files

#include "LGbot.hpp"
#include "LGdef.hpp"
#include "LGencoding.hpp"
#include "LGgame.hpp"
#include "LGgraphics.hpp"
#include "LGoverlay.hpp"
#include "LGmaps.hpp"
#include "LGreplay.hpp"
#include "LGset.hpp"
#include "LGview.hpp"
#include "LGweb.hpp"
#include "LGzipmap.hpp"

/*************** the main function ***************/
int main(int argc, char** argv) {
    // FreeConsole();
    initMaps();
    LGset::load(LGset::app::config, LGset::game::config);
    LGset::save(LGset::app::config, LGset::game::config);
    // init_console();
    // show_console();
    MainPage();  // start main page
    exitExe();   // exit program
}

#endif  // LGMAIN_CPP_
