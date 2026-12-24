// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file main.cpp
 *
 * LocalGen Replay Utility CLI (`localgen-replay`).
 * Inspect, verify, and play `.lgr` replays.
 */

#include <QByteArray>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <algorithm>
#include <array>
#include <cstddef>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "common/cliUtils.hpp"
#include "core/replay.hpp"
#include "core/replayIO.hpp"
#include "play.hpp"

namespace {

using namespace localgen_cli;

constexpr std::array<std::string_view, 1> kReplayExtensions = {".lgr"};

// ---- Formatting Helpers -----------------------------------------------------

const char* playerKindLabel(ReplayPlayerKind kind) noexcept {
    switch (kind) {
        case ReplayPlayerKind::Human:   return "Human";
        case ReplayPlayerKind::Bot:     return "Bot";
        case ReplayPlayerKind::Unknown: return "Unknown";
    }
    qFatal("Invalid replay player kind");
}

std::string formatHex(const ReplayStateHash& bytes) {
    return QByteArray::fromRawData(reinterpret_cast<const char*>(bytes.data()),
                                   static_cast<qsizetype>(bytes.size()))
        .toHex()
        .toStdString();
}

std::string formatWinner(const ReplayHeaderInfo& header) {
    const index_t w = header.metadata.winner;
    if (w == -1) return "None";
    return "#" + std::to_string(w) + " " + header.players[w].name;
}

std::string formatSections(const ReplayHeaderInfo& header) {
    QStringList parts;
    if (header.hasChat) parts.push_back(QStringLiteral("chat"));
    if (header.hasMoveQueues) parts.push_back(QStringLiteral("queu"));
    return parts.isEmpty() ? "-" : parts.join(u',').toStdString();
}

void printSingleReplayInfo(const QString& file, const ReplayHeaderInfo& h) {
    const QFileInfo fi(file);

    std::cout << "File:             " << file.toStdString() << '\n';
    if (fi.exists())
        std::cout << "File Size:        " << fi.size() << " bytes\n";
    std::cout
        << "Format Version:   v" << h.formatVersion << '\n'
        << "Rules Version:    v" << h.rulesVersion << '\n'
        << "App Version:      " << textOrFallback(h.metadata.appVersion) << '\n'
        << "Recorded At:      "
        << (h.metadata.recordedAt.isValid()
                ? h.metadata.recordedAt.toString(Qt::ISODate).toStdString()
                : "(none)")
        << '\n';

    const std::string author = h.metadata.mapAuthor.trimmed().toStdString();
    std::cout << "Map:              " << textOrFallback(h.metadata.mapTitle);
    if (!author.empty()) std::cout << " (by " << author << ')';
    std::cout << '\n';

    const QStringList modNames = activeModifierNames(h.modifiers);
    std::cout << "Dimensions:       " << h.width << " x " << h.height << '\n'
              << "Initial Speed:    " << h.metadata.initialSpeed << "x\n"
              << "Modifiers:        "
              << (modNames.isEmpty() ? "none"
                                     : modNames.join(", ").toStdString())
              << '\n'
              << "Length:           " << h.totalHalfTurns
              << " half-turns (turn " << (h.totalHalfTurns / 2)
              << (h.totalHalfTurns % 2 == 0 ? ".0" : ".5") << ")\n"
              << "Winner:           " << formatWinner(h) << '\n'
              << "Optional Chunks:  chat=" << (h.hasChat ? "yes" : "no")
              << ", moveQueues=" << (h.hasMoveQueues ? "yes" : "no") << '\n'
              << "Final State Hash: "
              << (h.metadata.hasFinalStateHash()
                      ? formatHex(h.metadata.finalStateHash)
                      : "(none)")
              << '\n'
              << "Players (" << h.players.size() << "):\n";
    for (std::size_t i = 0; i < h.players.size(); ++i) {
        std::cout << "  #" << i << "  " << h.players[i].name << " ["
                  << playerKindLabel(h.players[i].kind) << "]\n";
    }
}

TableRow makeReplaySummaryRow(const QString& file, const ReplayHeaderInfo& h) {
    const std::string recorded =
        h.metadata.recordedAt.isValid()
            ? h.metadata.recordedAt.toString("yyyy-MM-dd HH:mm:ss")
                  .toStdString()
            : "-";
    return {
        file.toStdString(),
        recorded,
        textOrFallback(h.metadata.mapTitle, "-"),
        std::to_string(h.width) + "x" + std::to_string(h.height),
        std::to_string(h.players.size()),
        formatWinner(h),
        std::to_string(h.totalHalfTurns),
        formatSections(h),
    };
}

bool loadEngine(const QString& file, ReplayEngine& engine, QString& errMsg) {
    ReplayData replay = loadReplay(file, errMsg);
    return errMsg.isEmpty() && engine.load(std::move(replay), errMsg);
}

// ---- Subcommands ------------------------------------------------------------

int runInfoCommand(const QStringList& args) {
    QStringList files;
    if (const int rc = parseBatchInputs(
            args, kReplayExtensions,
            "Read .lgr replay headers without decompressing payloads.",
            "replay", files);
        rc >= 0) {
        return rc;
    }

    const bool single = files.size() == 1;
    std::vector<TableRow> rows;
    if (!single) rows.reserve(static_cast<std::size_t>(files.size()));
    int failures = 0;

    for (const QString& file : files) {
        ReplayHeaderInfo header;
        QString err;
        if (!readReplayHeader(file, header, err)) {
            std::cerr << "Error reading '" << file.toStdString()
                      << "': " << err.toStdString() << '\n';
            ++failures;
            continue;
        }
        if (single) {
            printSingleReplayInfo(file, header);
            return 0;
        }
        rows.push_back(makeReplaySummaryRow(file, header));
    }

    if (!rows.empty()) {
        printAsciiTable({{"File"},
                         {"Recorded"},
                         {"Map"},
                         {"Size", TableAlign::Right},
                         {"Players", TableAlign::Right},
                         {"Winner"},
                         {"HalfTurns", TableAlign::Right},
                         {"Sections"}},
                        rows);
    }
    return failures > 0 ? 2 : 0;
}

int runVerifyCommand(const QStringList& args) {
    QStringList files;
    bool strict = false;
    if (const int rc = parseBatchInputs(
            args, kReplayExtensions,
            "Re-simulate .lgr replays and check final state hashes.", "replay",
            files, &strict);
        rc >= 0) {
        return rc;
    }

    BatchCheckReporter reporter;
    for (const QString& file : files) {
        QElapsedTimer timer;
        timer.start();
        QString errMsg;
        ReplayEngine engine;
        if (!loadEngine(file, engine, errMsg)) {
            reporter.report(file, {errMsg.toStdString()});
            continue;
        }

        const double elapsedMs =
            static_cast<double>(timer.nsecsElapsed()) / 1e6;
        std::vector<std::string> errors, warnings;
        if (engine.hasStateHashMismatch()) {
            errors.push_back(
                "final state SHA-256 hash mismatch (simulation desync)");
        }
        if (engine.hasRulesVersionMismatch()) {
            warnings.push_back(
                "rules version mismatch: replay v" +
                std::to_string(engine.data().metadata.rulesVersion) +
                " vs engine v" + std::to_string(REPLAY_RULES_VERSION));
        }
        if (!engine.data().metadata.hasFinalStateHash()) {
            warnings.push_back("replay does not contain a final state hash");
        }
        const std::string timing =
            " (" + std::to_string(engine.totalHalfTurns()) + " half-turns, " +
            formatFixed(elapsedMs) + " ms)";
        reporter.report(file, errors, warnings, timing);
    }

    return reporter.finish("Verified", "replay", files.size(), strict);
}

int runPlayCommand(const QStringList& args) {
    CliParser parser(
        "Play one .lgr replay in an interactive terminal. Space pauses or "
        "resumes, arrows step or change speed, ? shows controls, Q quits.");
    bool paused = false;
    double speed = 0;
    int start = 0;
    int pov = -1;
    parser.addFlag({"paused"}, "Start paused", paused);
    parser.addDouble({"speed"}, "X",
                     "Playback speed (0.5-64, default: recorded)", speed, 0.5,
                     64.0);
    parser.addInt({"start"}, "N", "Start at half-turn N (default: 0)", start,
                  0);
    parser.addInt({"pov"}, "ID",
                  "View as player ID (zero-based, default: full map)", pov, 0);
    parser.addPositional("file", "Input .lgr replay", "<file>");

    QStringList paths;
    if (const int rc = parser.parse(args, &paths); rc >= 0) return rc;
    if (paths.size() != 1) {
        return parser.usageError(args[0],
                                 "Exactly one replay file is required.");
    }

    QString errMsg;
    ReplayEngine engine;
    if (!loadEngine(cleanCliPath(paths[0]), engine, errMsg)) {
        std::cerr << "Error loading '" << paths[0].toStdString()
                  << "': " << errMsg.toStdString() << '\n';
        return 2;
    }
    if (static_cast<turn_t>(start) > engine.totalHalfTurns()) {
        return parser.usageError(args[0], "--start exceeds the replay length.");
    }
    engine.seekTo(start);
    if (pov >= engine.data().playerCount() ||
        (pov >= 0 && !engine.isAlive(pov))) {
        return parser.usageError(
            args[0],
            "--pov must select a living player at the starting half-turn.");
    }
    if (speed == 0)
        speed = std::min<double>(engine.data().metadata.initialSpeed, 64.0);
    return playReplay(engine, speed, paused, pov);
}

}  // namespace

int main(int argc, char** argv) {
    static constexpr CliSubcommand kCommands[] = {
        {"info", "Read .lgr replay headers without decompressing payloads",
         runInfoCommand},
        {"verify", "Re-simulate .lgr replays and check final state hashes",
         runVerifyCommand},
        {"play", "Play a .lgr replay in an interactive terminal",
         runPlayCommand},
    };
    return runSubcommandCli(argc, argv, "localgen-replay", kCommands);
}
