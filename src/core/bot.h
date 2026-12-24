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
#include <memory>
#include <ranges>
#include <string>
#include <unordered_map>
#include <vector>

#include "player.hpp"

class BasicBot : public Player {};

/// Factory / Registry
class BotFactory {
   public:
    using Creator = std::unique_ptr<BasicBot> (*)();

    static constexpr int kDefaultMaxPlayers = 16;

    static BotFactory& instance() {
        static BotFactory f;
        return f;
    }

    template <std::derived_from<BasicBot> T>
        requires std::default_initializable<T>
    void registerBot(const std::string& name, int maxPlayers) {
        entries[name] = {&makeBot<T>, maxPlayers};
    }

    bool contains(const std::string& name) const {
        return entries.contains(name);
    }

    int maxPlayers(const std::string& name) const {
        return entries.at(name).maxPlayers;
    }

    std::vector<std::string> list() const {
        auto keys = std::views::keys(entries);
        return {keys.begin(), keys.end()};
    }

    std::unique_ptr<BasicBot> create(const std::string& name) const {
        return entries.at(name).create();
    }

   private:
    template <class T>
    static std::unique_ptr<BasicBot> makeBot() {
        return std::make_unique<T>();
    }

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
        BotFactory::instance().registerBot<T>(name, maxPlayers);
    }
};
