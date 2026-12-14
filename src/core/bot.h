// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file bot.h
 *
 * LocalGen Module: core
 *
 * Basic bot infrastructure: abstract class + static factory/registry.
 */

#include <concepts>
#include <functional>
#include <ranges>
#include <string>
#include <unordered_map>
#include <vector>

#include "player.hpp"

class BasicBot : public Player {};

/// Factory / Registry
class BotFactory {
   public:
    using Creator = std::function<BasicBot*()>;

    static constexpr int kDefaultMaxPlayers = 16;

    static BotFactory& instance() {
        static BotFactory f;
        return f;
    }

    void registerBot(const std::string& name, Creator c,
                     int maxPlayers = kDefaultMaxPlayers) {
        entries[name] = {std::move(c), maxPlayers};
    }

    bool contains(const std::string& name) const {
        return entries.contains(name);
    }

    int maxPlayers(const std::string& name) const {
        auto it = entries.find(name);
        return it == entries.end() ? 0 : it->second.maxPlayers;
    }

    std::vector<std::string> list() const {
        auto keys = std::views::keys(entries);
        return {keys.begin(), keys.end()};
    }

    [[nodiscard]] BasicBot* create(const std::string& name) const {
        auto it = entries.find(name);
        return it == entries.end() ? nullptr : it->second.create();
    }

   private:
    struct Entry {
        Creator create;
        int maxPlayers = kDefaultMaxPlayers;
    };

    std::unordered_map<std::string, Entry> entries;
};

template <std::derived_from<BasicBot> T>
struct BotRegistrar {
    explicit BotRegistrar(const std::string& name,
                          int maxPlayers = BotFactory::kDefaultMaxPlayers) {
        BotFactory::instance().registerBot(
            name, [] { return new T(); }, maxPlayers);
    }
};
