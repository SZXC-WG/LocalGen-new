// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file main.cpp
 *
 * LocalGen Bot Simulator CLI (`localgen-sim`).
 * Multi-threaded headless bot-vs-bot evaluation and replay recording.
 */

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iostream>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "common/cliUtils.hpp"
#include "core/bot.h"
#include "core/game.hpp"
#include "core/map.hpp"
#include "core/mapgen.hpp"
#include "core/modifiers.hpp"
#include "core/replay.hpp"
#include "core/replayIO.hpp"
#include "rating.hpp"

namespace {

using namespace localgen_cli;
using namespace localgen_sim;

// ---- CLI Parsing Helpers ----------------------------------------------------

constexpr bool isCliModifierSupported(const ModifierDescriptor& desc) noexcept {
    return desc.field != &Modifiers::defection;
}

QString modifierCliName(const char* displayName) {
    return QString::fromLatin1(displayName).toLower().replace(u' ', u'-');
}

QString normalizeModifierToken(const QString& token) {
    QString out = token.toLower();
    out.removeIf(
        [](QChar c) noexcept { return c.isSpace() || c == u'-' || c == u'_'; });
    return out;
}

bool splitCsvTokens(const QString& list, std::string_view itemLabel,
                    QStringList& out, std::string& errorMessage) {
    if (list.trimmed().isEmpty()) {
        errorMessage = std::string(itemLabel) + " list cannot be empty.";
        return false;
    }
    for (const QString& raw : list.split(u',')) {
        const QString part = raw.trimmed();
        if (part.isEmpty()) {
            errorMessage = "Empty " + std::string(itemLabel) + ".";
            return false;
        }
        out.push_back(part);
    }
    return true;
}

bool parseModifierList(const QString& list, Modifiers& modifiers,
                       std::string& errorMessage) {
    QStringList tokens;
    if (!splitCsvTokens(list, "modifier", tokens, errorMessage)) return false;

    for (const QString& token : tokens) {
        const QString normalized = normalizeModifierToken(token);
        bool matched = false;
        for (const ModifierDescriptor& desc : MODIFIER_DESCRIPTORS) {
            if (normalized !=
                normalizeModifierToken(QString::fromLatin1(desc.name))) {
                continue;
            }
            if (!isCliModifierSupported(desc)) {
                errorMessage = "Modifier '" +
                               modifierCliName(desc.name).toStdString() +
                               "' is not yet implemented in LocalGen v6.";
                return false;
            }
            modifiers.*(desc.field) = true;
            matched = true;
            break;
        }
        if (!matched) {
            errorMessage = "Unknown modifier: '" + token.toStdString() + "'";
            return false;
        }
    }
    return true;
}

std::vector<std::string> sortedBotNames() {
    std::vector<std::string> bots = BotFactory::instance().list();
    std::ranges::sort(bots);
    return bots;
}

// ---- Simulation Data Structures ---------------------------------------------

class TimedBot : public BasicBot {
   public:
    explicit TimedBot(BasicBot* inner) : inner_(inner) {}

    void init(index_t playerId, const GameConstantsPack& constants) override {
        inner_->setSendMessageCallback(sendMessageCb);
        inner_->init(playerId, constants);
    }

    void requestMove(const BoardView& boardView,
                     const std::vector<RankItem>& rank) override {
        const auto start = std::chrono::steady_clock::now();
        inner_->requestMove(boardView, rank);
        totalTime_ += std::chrono::duration<double, std::micro>(
            std::chrono::steady_clock::now() - start);
        ++callCount_;
        moveQueue = std::move(inner_->getMoveQueue());
    }

    void onGameEvent(const GameEvent& event) override {
        inner_->onGameEvent(event);
    }

    double totalMicroseconds() const noexcept { return totalTime_.count(); }
    long long callCount() const noexcept { return callCount_; }

   private:
    std::unique_ptr<BasicBot> inner_;
    std::chrono::duration<double, std::micro> totalTime_{0};
    long long callCount_ = 0;
};

struct MatchOptions {
    int games = 8, width = 20, height = 20, maxSteps = 1000, threads = 0;
    bool shuffle = false, paired = false, silent = false,
         measureLatency = false, replayQueues = false;
    std::optional<std::uint64_t> seed;
    QString mapPath, saveReplayDir;
    Modifiers modifiers{};
    Board customBoard;
    QString customMapTitle = QStringLiteral("Standard"), customMapAuthor;
    std::vector<std::string> bots = {"XiaruizeBot", "GcBot"};
};

struct GameJob {
    std::uint64_t mapSeed = 0, spawnSeed = 0;
    int blockId = 0;
    std::vector<std::size_t> botIndices;
};

struct BotStats {
    int wins = 0, survivalCount = 0, totalKills = 0;
    long long totalRank = 0, totalArmy = 0, totalLand = 0,
              totalLatencyCalls = 0;
    double totalLatencyMicroseconds = 0.0;

    BotStats& operator+=(const BotStats& d) noexcept {
        wins += d.wins;
        survivalCount += d.survivalCount;
        totalRank += d.totalRank;
        totalArmy += d.totalArmy;
        totalLand += d.totalLand;
        totalKills += d.totalKills;
        totalLatencyMicroseconds += d.totalLatencyMicroseconds;
        totalLatencyCalls += d.totalLatencyCalls;
        return *this;
    }
};

struct GameResult {
    int steps = 0;
    int blockId = 0;
    bool stepLimitReached = false;
    std::vector<std::size_t> order;
    std::vector<BotStats> statsDelta;
};

// ---- Summary Table ----------------------------------------------------------

std::string formatPercent(double value) {
    return formatFixed(std::clamp(value, 0.0, 1.0) * 100.0) + '%';
}

std::string formatSignedElo(double value) {
    if (std::abs(value) < 0.05) return "0.0";
    return (value > 0.0 ? "+" : "") + formatFixed(value, 1);
}

std::string formatInterval(std::string lo, std::string hi,
                           std::size_t boundWidth) {
    if (lo.size() < boundWidth) lo.insert(0, boundWidth - lo.size(), ' ');
    if (hi.size() < boundWidth) hi.insert(0, boundWidth - hi.size(), ' ');
    return "[" + lo + ", " + hi + "]";
}

std::vector<std::optional<ConfidenceInterval>> computeWinRateCIs(
    const std::vector<GameResult>& results, const std::vector<BotStats>& stats,
    const MatchOptions& options) {
    const std::size_t k = options.bots.size();
    std::vector<std::optional<ConfidenceInterval>> cis(k);
    if (!options.paired) {
        for (std::size_t i = 0; i < k; ++i)
            cis[i] = calculateWilsonCI(stats[i].wins, options.games);
        return cis;
    }

    const std::size_t blocks = static_cast<std::size_t>(options.games) / k;
    std::vector<std::vector<double>> blockRates(
        k, std::vector<double>(blocks, 0.0));
    const double invK = 1.0 / static_cast<double>(k);
    for (const GameResult& r : results) {
        const std::size_t winner = r.order.front();
        blockRates[winner][static_cast<std::size_t>(r.blockId)] += invK;
    }
    for (std::size_t i = 0; i < k; ++i)
        cis[i] = calculatePairedWinRateCI(blockRates[i], static_cast<int>(k));
    return cis;
}

void printSummaryTable(
    const MatchOptions& options, const std::vector<BotStats>& stats,
    const std::vector<SkillRating>& ratings,
    const std::vector<std::optional<ConfidenceInterval>>& winCis) {
    std::vector<TableColumn> columns = {
        {"Bot"},
        {"Elo", TableAlign::Right},
        {"Elo 95% CI"},
        {"Wins", TableAlign::Right},
        {"Win Rate", TableAlign::Right},
        {"Win 95% CI"},
        {"Avg Rank", TableAlign::Right},
        {"Avg Kill", TableAlign::Right},
        {"Survived", TableAlign::Right},
        {"Avg Army", TableAlign::Right},
        {"Avg Land", TableAlign::Right},
    };
    if (options.measureLatency)
        columns.push_back({"Avg Latency", TableAlign::Right});

    const std::size_t botCount = options.bots.size();
    std::vector<std::size_t> order(botCount);
    std::iota(order.begin(), order.end(), 0);
    std::ranges::stable_sort(order, std::ranges::greater{}, [&](std::size_t i) {
        return std::tie(ratings[i].elo, stats[i].wins);
    });

    std::size_t eloBoundWidth = 0;
    std::vector<std::pair<std::string, std::string>> eloBounds(botCount);
    for (std::size_t i : order) {
        if (!ratings[i].ciHalf) continue;
        const double half = *ratings[i].ciHalf;
        std::string lo = formatSignedElo(ratings[i].elo - half);
        std::string hi = formatSignedElo(ratings[i].elo + half);
        eloBoundWidth = std::max({eloBoundWidth, lo.size(), hi.size()});
        eloBounds[i] = {std::move(lo), std::move(hi)};
    }

    const double games = static_cast<double>(options.games);
    std::vector<TableRow> tableRows;
    tableRows.reserve(botCount);

    for (std::size_t i : order) {
        const BotStats& st = stats[i];
        const std::string eloCiCell =
            ratings[i].ciHalf
                ? formatInterval(std::move(eloBounds[i].first),
                                 std::move(eloBounds[i].second), eloBoundWidth)
                : "n/a";
        const std::string winCiCell =
            winCis[i] ? formatInterval(formatPercent(winCis[i]->lowerBound),
                                       formatPercent(winCis[i]->upperBound), 7)
                      : "n/a";
        TableRow cells = {
            options.bots[i],
            formatSignedElo(ratings[i].elo),
            eloCiCell,
            std::to_string(st.wins),
            formatPercent(static_cast<double>(st.wins) / games),
            winCiCell,
            formatFixed(static_cast<double>(st.totalRank) / games),
            formatFixed(static_cast<double>(st.totalKills) / games),
            std::to_string(st.survivalCount),
            formatFixed(static_cast<double>(st.totalArmy) / games),
            formatFixed(static_cast<double>(st.totalLand) / games),
        };
        if (options.measureLatency) {
            const double avgLat =
                st.totalLatencyCalls > 0
                    ? st.totalLatencyMicroseconds / st.totalLatencyCalls
                    : 0.0;
            cells.push_back(formatFixed(avgLat) + " us");
        }
        tableRows.push_back(std::move(cells));
    }

    printAsciiTable(columns, tableRows);
}

// ---- Match Scheduling & Execution -------------------------------------------

bool loadCustomMap(MatchOptions& options, std::string& errorMessage) {
    const QString mapPath = cleanCliPath(options.mapPath);
    if (lowerExt(mapPath) != ".lgmp") {
        errorMessage = "Only v6 .lgmp maps are supported by --map: " +
                       options.mapPath.toStdString();
        return false;
    }

    QString qtErr;
    MapDocument doc = openMap_v6(mapPath, qtErr);
    if (!qtErr.isEmpty()) {
        errorMessage = "Failed to load map '" + options.mapPath.toStdString() +
                       "': " + qtErr.toStdString();
        return false;
    }
    options.customBoard = std::move(doc.board);
    options.customMapTitle = doc.metadata.title.trimmed();
    if (options.customMapTitle.isEmpty())
        options.customMapTitle = QFileInfo(mapPath).completeBaseName();
    options.customMapAuthor = doc.metadata.author.trimmed();
    return true;
}

/// Precompute deterministic seeds and seat assignments for every game.
/// In `--paired` mode, each block of `k` games shares one `(mapSeed,
/// spawnSeed)` and cyclically rotates seats across a shuffled base order.
std::vector<GameJob> buildMatchSchedule(const MatchOptions& options,
                                        std::uint64_t baseSeed) {
    const std::size_t k = options.bots.size();
    std::vector<GameJob> jobs;
    jobs.reserve(static_cast<std::size_t>(options.games));

    std::mt19937_64 seedGen{baseSeed};
    auto makeSeats = [&](std::uint64_t shuffleSeed, bool doShuffle) {
        std::vector<std::size_t> seats(k);
        std::iota(seats.begin(), seats.end(), 0);
        if (doShuffle) {
            std::mt19937_64 shuffleRng{shuffleSeed};
            std::ranges::shuffle(seats, shuffleRng);
        }
        return seats;
    };

    if (!options.paired) {
        for (int g = 0; g < options.games; ++g) {
            const std::uint64_t mapSeed = seedGen();
            const std::uint64_t shuffleSeed = seedGen();
            const std::uint64_t spawnSeed = seedGen();
            jobs.push_back({mapSeed, spawnSeed, g,
                            makeSeats(shuffleSeed, options.shuffle)});
        }
        return jobs;
    }

    const int blockCount = options.games / static_cast<int>(k);
    for (int block = 0; block < blockCount; ++block) {
        const std::uint64_t mapSeed = seedGen();
        const std::uint64_t shuffleSeed = seedGen();
        const std::uint64_t spawnSeed = seedGen();
        const std::vector<std::size_t> baseSeats = makeSeats(shuffleSeed, true);
        for (std::size_t r = 0; r < k; ++r) {
            std::vector<std::size_t> seats = baseSeats;
            std::ranges::rotate(seats,
                                seats.begin() + static_cast<std::ptrdiff_t>(r));
            jobs.push_back({mapSeed, spawnSeed, block, std::move(seats)});
        }
    }
    return jobs;
}

GameResult runSingleGame(const MatchOptions& options, int gameNumber,
                         const GameJob& job) {
    const std::size_t botCount = options.bots.size();
    GameResult result;
    result.blockId = job.blockId;
    result.statsDelta.resize(botCount);
    result.order.resize(botCount);

    Board board = options.mapPath.isEmpty()
                      ? generateMap(options.width, options.height,
                                    static_cast<int>(botCount), job.mapSeed,
                                    options.modifiers.cityState)
                      : options.customBoard;

    std::vector<Player*> players;
    std::vector<std::string> names;
    players.reserve(botCount);
    names.reserve(botCount);
    for (std::size_t idx : job.botIndices) {
        const std::string& botName = options.bots[idx];
        BasicBot* bot = BotFactory::instance().create(botName);
        if (options.measureLatency) bot = new TimedBot(bot);
        players.push_back(bot);
        names.push_back(botName);
    }

    BasicGame game(players, std::move(names), std::move(board),
                   options.modifiers);
    game.setSpawnSeed(job.spawnSeed);
    if (const int rc = game.init(); rc != 0) {
        throw std::runtime_error("Failed to initialize game " +
                                 std::to_string(gameNumber) + " (error code " +
                                 std::to_string(rc) + ")");
    }

    const bool recordReplay = !options.saveReplayDir.isEmpty();
    ReplayRecorder recorder;
    if (recordReplay) {
        ReplayMetadata meta{
            .appVersion = QStringLiteral(APP_VERSION_STRING),
            .recordedAt = QDateTime::currentDateTimeUtc(),
            .mapTitle = options.customMapTitle,
            .mapAuthor = options.customMapAuthor,
            .initialSpeed = 1,
        };
        recorder.begin(
            game, std::move(meta),
            std::vector<ReplayPlayerKind>(botCount, ReplayPlayerKind::Bot),
            true, options.replayQueues);
        game.setEventCallback(
            [&](const GameEvent& event) { recorder.recordEvent(event); });
    }

    while (game.getAlivePlayerCount() > 1 && result.steps < options.maxSteps) {
        if (recordReplay) recorder.recordBeforeStep(game);
        game.step();
        if (recordReplay) recorder.recordAfterStep(game);
        ++result.steps;
    }

    if (recordReplay) {
        recorder.updateFinalStateHash(game);
        const QString outPath =
            QDir(options.saveReplayDir)
                .filePath(formatIndexedFilename("game_", gameNumber,
                                                options.games, ".lgr"));
        QString saveErr;
        if (!saveReplay(outPath, recorder.data(), saveErr)) {
            throw std::runtime_error("Failed to save replay '" +
                                     outPath.toStdString() +
                                     "': " + saveErr.toStdString());
        }
    }

    const std::vector<RankItem> finalRank = game.ranklist();
    result.stepLimitReached = game.getAlivePlayerCount() > 1;
    for (std::size_t i = 0; i < botCount; ++i) {
        const RankItem& item = finalRank[i];
        const std::size_t botIndex = job.botIndices[item.player];
        BotStats& st = result.statsDelta[botIndex];
        result.order[i] = botIndex;
        if (i == 0) st.wins = 1;
        st.totalRank += static_cast<long long>(i) + 1;
        st.totalArmy += item.army;
        st.totalLand += item.land;
        st.totalKills += item.killCount;
        st.survivalCount += item.alive;
    }

    if (options.measureLatency) {
        for (std::size_t p = 0; p < players.size(); ++p) {
            const auto* timed = static_cast<TimedBot*>(players[p]);
            BotStats& st = result.statsDelta[job.botIndices[p]];
            st.totalLatencyMicroseconds += timed->totalMicroseconds();
            st.totalLatencyCalls += timed->callCount();
        }
    }

    return result;
}

bool runMatchBatch(const MatchOptions& options, std::uint64_t baseSeed,
                   int workerCount, std::vector<GameResult>& results) {
    const std::vector<GameJob> schedule = buildMatchSchedule(options, baseSeed);
    results.resize(schedule.size());

    std::atomic<int> nextGame{1};
    std::atomic<bool> stopRequested{false};
    std::mutex outputMutex, errorMutex;
    std::exception_ptr workerError;

    auto worker = [&] {
        while (!stopRequested.load()) {
            const int gameNumber = nextGame.fetch_add(1);
            if (gameNumber > options.games) return;
            try {
                GameResult r = runSingleGame(options, gameNumber,
                                             schedule[gameNumber - 1]);
                if (!options.silent) {
                    std::lock_guard lock(outputMutex);
                    std::cout << "Game " << gameNumber << ": "
                              << options.bots[r.order.front()]
                              << (r.stepLimitReached ? " leads at step limit"
                                                     : " wins")
                              << " after " << r.steps << " half-turns"
                              << std::endl;
                }
                results[gameNumber - 1] = std::move(r);
            } catch (...) {
                {
                    std::lock_guard lock(errorMutex);
                    if (!workerError) workerError = std::current_exception();
                }
                stopRequested.store(true);
                return;
            }
        }
    };

    std::vector<std::thread> workers;
    workers.reserve(workerCount);
    for (int i = 0; i < workerCount; ++i) workers.emplace_back(worker);
    for (std::thread& t : workers) t.join();

    if (!workerError) return true;
    try {
        std::rethrow_exception(workerError);
    } catch (const std::exception& ex) {
        std::cerr << "Simulation failed: " << ex.what() << std::endl;
    }
    return false;
}

// ---- CLI Parsing & Subcommands ----------------------------------------------

/// Returns 0 on `--help`, 1 on arg error, -1 to proceed.
int parseMatchOptions(const QStringList& args, MatchOptions& options) {
    bool customBots = false;

    CliParser p("Run multi-threaded bot-vs-bot matches.");
    p.addInt({"games"}, "N", "Number of matches to run (default: 8)",
             options.games, 1);
    p.addInt({"width"}, "N", "Random map width (default: 20)", options.width,
             1);
    p.addInt({"height"}, "N", "Random map height (default: 20)", options.height,
             1);
    p.addUint64({"seed"}, "N",
                "64-bit RNG seed (decimal or 0x hex) for maps, seats, and "
                "spawns",
                options.seed);
    p.addString({"map"}, "PATH", "Use a custom v6 .lgmp map", options.mapPath);
    p.addValues({"modifiers"}, "M1,M2,...",
                "Comma-separated game modifiers (repeatable)",
                [&](const QString& v, std::string& err) {
                    return parseModifierList(v, options.modifiers, err);
                });
    p.addInt({"threads"}, "N", "CPU worker threads (default: auto)",
             options.threads, 1);
    p.addInt({"steps"}, "N", "Max half-turn steps per match (default: 1000)",
             options.maxSteps, 1);
    p.addFlag({"silent"}, "Only print the final summary table", options.silent);
    p.addFlag({"shuffle"}, "Randomize seat order on each match",
              options.shuffle);
    p.addFlag({"paired"},
              "Reuse each map & spawn set across k seat-rotated games "
              "(requires --games divisible by k)",
              options.paired);
    p.addFlag({"latency"}, "Measure average requestMove() latency",
              options.measureLatency);
    p.addString({"save-replay"}, "DIR",
                "Save each match as a .lgr replay in DIR",
                options.saveReplayDir);
    p.addFlag({"replay-queues"}, "Include move queues in saved .lgr replays",
              options.replayQueues);
    p.addValues({"bots"}, "A,B,...",
                "Comma-separated 2 to 16 bot names (repeatable; default: "
                "XiaruizeBot,GcBot)",
                [&](const QString& v, std::string& err) {
                    if (!customBots) {
                        options.bots.clear();
                        customBots = true;
                    }
                    QStringList tokens;
                    if (!splitCsvTokens(v, "bot name", tokens, err))
                        return false;
                    for (const QString& token : tokens)
                        options.bots.push_back(token.toStdString());
                    return true;
                });
    if (const int rc = p.parse(args); rc >= 0) return rc;

    if (options.bots.size() < 2 || options.bots.size() > 16) {
        std::cerr << "Error: Between 2 and 16 bots are required.\n";
        return 1;
    }
    if (options.paired &&
        options.games % static_cast<int>(options.bots.size()) != 0) {
        std::cerr << "Error: --paired requires --games (" << options.games
                  << ") to be a multiple of bot count (" << options.bots.size()
                  << ").\n";
        return 1;
    }
    if (!isValidModifiers(options.modifiers)) {
        std::cerr
            << "Error: Invalid modifier combination: Crystal Clear cannot be "
               "combined with Watchtower, Misty Veil, or Fading Smog.\n";
        return 1;
    }
    if (options.mapPath.isEmpty()) {
        const long long maxPassable =
            maxPassableTilesForMapGen(options.width, options.height);
        if (static_cast<long long>(options.bots.size()) > maxPassable) {
            std::cerr << "Error: Random map " << options.width << 'x'
                      << options.height << " has at most " << maxPassable
                      << " passable tile(s) at default mountain density, which "
                         "cannot fit "
                      << options.bots.size() << " bots.\n";
            return 1;
        }
    }
    return -1;
}

/// Loads custom map, checks bot names, and creates replay output directory.
/// Returns 0 on success or CLI exit code (2/3/4) on failure.
int prepareMatchOptions(MatchOptions& options) {
    if (!options.mapPath.isEmpty()) {
        if (options.modifiers.cityState) {
            std::cerr << "Warning: 'city-state' modifier only applies to "
                         "random maps; ignoring it for custom map.\n";
            options.modifiers.cityState = false;
        }
        std::string mapError;
        if (!loadCustomMap(options, mapError)) {
            std::cerr << mapError << '\n';
            return 2;
        }
    }

    for (const std::string& botName : options.bots) {
        if (!BotFactory::instance().contains(botName)) {
            std::cerr << "Unknown bot: " << botName << "\nAvailable bots:";
            for (const std::string& name : sortedBotNames())
                std::cerr << " \"" << name << '"';
            std::cerr << '\n';
            return 3;
        }
    }

    if (!options.saveReplayDir.isEmpty()) {
        options.saveReplayDir = cleanCliPath(options.saveReplayDir);
        std::string dirErr;
        if (!ensureDirectory(options.saveReplayDir, dirErr)) {
            std::cerr << dirErr << '\n';
            return 4;
        }
    }
    return 0;
}

void printMatchBanner(const MatchOptions& options, std::uint64_t baseSeed,
                      int workerCount) {
    std::cout << "Running " << options.games << " games on ";
    if (options.mapPath.isEmpty())
        std::cout << options.width << 'x' << options.height << " random maps";
    else
        std::cout << "custom map " << options.mapPath.toStdString();
    std::cout << " (seed: " << baseSeed;
    if (options.paired) std::cout << ", paired";
    std::cout << ')';
    if (const QStringList modNames = activeModifierNames(options.modifiers);
        !modNames.isEmpty()) {
        std::cout << " [modifiers: " << modNames.join(", ").toStdString()
                  << ']';
    }
    std::cout << " with bots:";
    for (std::size_t i = 0; i < options.bots.size(); ++i)
        std::cout << (i ? ", " : " ") << options.bots[i];
    if (!options.saveReplayDir.isEmpty()) {
        std::cout << "\nSaving replays to: "
                  << options.saveReplayDir.toStdString();
    }
    std::cout << "\nUsing " << workerCount << " CPU worker thread(s).\n"
              << std::endl;
}

int runListCommand(const QStringList& args) {
    CliParser p(
        "List all registered built-in bots and supported game modifiers.");
    if (const int rc = p.parse(args); rc >= 0) return rc;

    const std::vector<std::string> bots = sortedBotNames();
    std::cout << "Registered Bots (" << bots.size() << "):\n";
    for (const std::string& name : bots) std::cout << "  " << name << '\n';

    const auto modCount =
        std::ranges::count_if(MODIFIER_DESCRIPTORS, isCliModifierSupported);
    std::cout << "\nSupported Modifiers (" << modCount << "):\n";
    for (const ModifierDescriptor& desc : MODIFIER_DESCRIPTORS) {
        if (!isCliModifierSupported(desc)) continue;
        std::cout << "  "
                  << modifierCliName(desc.name).leftJustified(16).toStdString()
                  << desc.name << '\n';
    }
    return 0;
}

int runMatchCommand(const QStringList& args) {
    MatchOptions options;
    if (const int rc = parseMatchOptions(args, options); rc >= 0) return rc;
    if (const int rc = prepareMatchOptions(options); rc != 0) return rc;

    const int workerCount =
        std::clamp(options.threads > 0
                       ? options.threads
                       : static_cast<int>(std::thread::hardware_concurrency()),
                   1, options.games);
    const std::uint64_t baseSeed = resolveSeed(options.seed);
    if (!options.silent) printMatchBanner(options, baseSeed, workerCount);

    std::vector<GameResult> results;
    if (!runMatchBatch(options, baseSeed, workerCount, results)) return 4;

    std::vector<BotStats> stats(options.bots.size());
    std::vector<RankedOutcomeView> outcomes;
    outcomes.reserve(results.size());
    for (const GameResult& result : results) {
        for (std::size_t i = 0; i < stats.size(); ++i)
            stats[i] += result.statsDelta[i];
        outcomes.push_back({result.order, result.blockId});
    }
    const std::vector<SkillRating> ratings = computePlackettLuceRatings(
        outcomes, options.bots.size(), options.paired);
    const std::vector<std::optional<ConfidenceInterval>> winCis =
        computeWinRateCIs(results, stats, options);

    if (!options.silent) std::cout << "\nSummary\n";
    printSummaryTable(options, stats, ratings, winCis);
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    static constexpr CliSubcommand kCommands[] = {
        {"list", "List registered bots and supported modifiers",
         runListCommand},
        {"match", "Run multi-threaded bot-vs-bot matches", runMatchCommand},
    };
    return runSubcommandCli(argc, argv, "localgen-sim", kCommands);
}
