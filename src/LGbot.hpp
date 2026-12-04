/* This is LGbot.hpp file of LocalGen.                                  */
/* Copyright (c) 2023 LocalGen-dev; All rights reserved.                 */
/* Developers: http://github.com/LocalGen-dev                            */
/* Project: http://github.com/LocalGen-dev/LocalGen-new                  */
/*                                                                       */
/* This project is licensed under the MIT license. That means you can    */
/* download, use and share a copy of the product of this project. You    */
/* may modify the source code and make contribution to it too. But, you  */
/* must print the copyright information at the front of your product.    */
/*                                                                       */
/* The full MIT license this project uses can be found here:             */
/* http://github.com/LocalGen-dev/LocalGen-new/blob/main/LICENSE.md      */

#ifndef LGBOT_HPP_
#define LGBOT_HPP_

// Bots
// #include "botlib/ktqBot.hpp"
#include "botlib/gcBot.hpp"
#include "botlib/smartRandomBot.hpp"
#include "botlib/szlyBot.hpp"
#include "botlib/xiaruizeBot.hpp"
#include "botlib/xrzBot.hpp"
#include "botlib/zlyBot.hpp"
#include "botlib/zlyBot_v2.1.hpp"
#include "botlib/zlyBot_v2.hpp"
// #include "botlib/zlyBot_v3.hpp"

string botName[] = {
    "",        "smartRandomBot", "xrzBot", "xiaruizeBot", "zlyBot",
    "szlyBot", "zlyBot v2",      "gcBot",  "zlyBot v2.1", "gjrBot",
};

/**
 * @brief Maps a robotId range to a bot.
 *
 * The ranges must stay aligned with botName[], which ranklist() indexes as
 * botName[robotId / 100 + 1].
 */
namespace LGbot {

struct Entry {
    int lo, hi;           ///< inclusive robotId range
    void (*init)(int);    ///< per-bot state initialiser, nullptr if stateless
    moveS (*calc)(int, coordS);  ///< calcNextMove(id, focus)
};

inline constexpr Entry table[] = {
    {0, 99, nullptr, smartRandomBot::calcNextMove},
    {100, 199, nullptr, xrzBot::calcNextMove},
    {200, 299, nullptr, xiaruizeBot::calcNextMove},
    {300, 399, zlyBot::initBot, zlyBot::calcNextMove},
    {400, 499, szlyBot::initBot, szlyBot::calcNextMove},
    {500, 599, zlyBot_v2::initBot, zlyBot_v2::calcNextMove},
    {600, 699, gcBot::initBot, gcBot::calcNextMove},
    {700, 799, zlyBot_v2_1::initBot, zlyBot_v2_1::calcNextMove},
};

/**
 * @brief Look up the bot owning @p robotId.
 * @return nullptr when no bot claims that id.
 */
inline const Entry* find(int robotId) {
    for (const Entry& e : table)
        if (e.lo <= robotId && robotId <= e.hi) return &e;
    return nullptr;
}

/**
 * @brief Initialise the per-bot state of player @p id, if its bot has any.
 */
inline void initBot(int id, int robotId) {
    if (const Entry* e = find(robotId))
        if (e->init) e->init(id);
}

}  // namespace LGbot

#endif  // LGBOT_HPP_
