// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file main.cpp
 *
 * LocalGen Map Utility CLI (`localgen-map`).
 * Inspect, validate, convert, and procedurally generate LocalGen maps.
 */

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QString>
#include <QStringList>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <map>
#include <optional>
#include <queue>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "common/cliUtils.hpp"
#include "core/board.hpp"
#include "core/map.hpp"
#include "core/mapgen.hpp"
#include "core/tile.hpp"

namespace {

using namespace localgen_cli;

constexpr std::array<std::string_view, 3> kMapExtensions = {".lgmp", ".lg",
                                                            ".json"};
constexpr int kMaxStandardBoardDim = 100;

// ---- Board Analysis ---------------------------------------------------------

struct BoardAnalysis {
    int width = 0, height = 0, totalTiles = 0;
    int spawns = 0, unlabeledSpawns = 0;
    std::map<unsigned, int> spawnTeams;
    int blankTiles = 0, neutralArmyTiles = 0, mountains = 0, cities = 0;
    int swamps = 0, deserts = 0, lookouts = 0, observatories = 0;
    int litTiles = 0, errorTiles = 0, outOfRangeTiles = 0;
    int passableComponents = 0;
    bool spawnsConnected = true;

    int maxPlayers() const noexcept {
        return std::min(16, spawns + blankTiles);
    }
};

void analyzeConnectivity(const Board& board,
                         const std::vector<Coord>& spawnCoords,
                         BoardAnalysis& s) {
    const int w = s.width;
    std::vector<int> component(static_cast<std::size_t>(s.height) * w, -1);
    auto idxOf = [w](Coord p) noexcept -> std::size_t {
        return static_cast<std::size_t>(p.x - 1) * w + (p.y - 1);
    };
    static constexpr Coord kDirs[4] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};

    std::queue<Coord> q;
    board.forEachTile([&](Coord start, const Tile& tile) {
        if (isImpassableTile(tile.type)) return;
        const std::size_t startIdx = idxOf(start);
        if (component[startIdx] != -1) return;

        component[startIdx] = s.passableComponents;
        q.push(start);
        while (!q.empty()) {
            const Coord u = q.front();
            q.pop();
            for (Coord d : kDirs) {
                const Coord n = u + d;
                if (!board.isValidPos(n) ||
                    isImpassableTile(board.tileAt(n).type))
                    continue;
                const std::size_t nIdx = idxOf(n);
                if (component[nIdx] != -1) continue;
                component[nIdx] = s.passableComponents;
                q.push(n);
            }
        }
        ++s.passableComponents;
    });

    if (spawnCoords.size() >= 2) {
        const int firstComp = component[idxOf(spawnCoords[0])];
        s.spawnsConnected =
            firstComp >= 0 &&
            std::ranges::all_of(spawnCoords, [&](Coord p) noexcept {
                return component[idxOf(p)] == firstComp;
            });
    }
}

BoardAnalysis analyzeBoard(const Board& board) {
    BoardAnalysis s;
    s.width = board.getWidth();
    s.height = board.getHeight();
    s.totalTiles = s.width * s.height;
    if (s.width <= 0 || s.height <= 0) return s;

    std::vector<Coord> spawnCoords;
    board.forEachTile([&](Coord pos, const Tile& tile) {
        if (tile.lit) ++s.litTiles;
        if (tile.occupier != -1) ++s.errorTiles;

        if (tile.type < 0 || tile.type >= TILE_TYPE_COUNT ||
            (tile.type == TILE_SPAWN
                 ? tile.spawnTeam > static_cast<unsigned>(MAP_V6_MAX_VALUE)
                 : tile.army < MAP_V6_MIN_VALUE ||
                       tile.army > MAP_V6_MAX_VALUE)) {
            ++s.outOfRangeTiles;
        }

        switch (tile.type) {
            case TILE_SPAWN:
                ++s.spawns;
                spawnCoords.push_back(pos);
                if (tile.spawnTeam == 0)
                    ++s.unlabeledSpawns;
                else
                    ++s.spawnTeams[tile.spawnTeam];
                break;
            case TILE_BLANK:
                ++(tile.army == 0 ? s.blankTiles : s.neutralArmyTiles);
                break;
            case TILE_MOUNTAIN:    ++s.mountains; break;
            case TILE_CITY:        ++s.cities; break;
            case TILE_SWAMP:       ++s.swamps; break;
            case TILE_DESERT:      ++s.deserts; break;
            case TILE_LOOKOUT:     ++s.lookouts; break;
            case TILE_OBSERVATORY: ++s.observatories; break;
            default:               break;
        }
    });

    analyzeConnectivity(board, spawnCoords, s);
    return s;
}

// ---- Info, Validation & Metadata Helpers ------------------------------------

QString formatTeamLabel(unsigned team) {
    return (team >= 1 && team <= 26)
               ? QString(QChar(static_cast<char16_t>('A' + team - 1)))
               : QStringLiteral("#%1").arg(team);
}

void printSingleMapInfo(const QString& path, const QString& format,
                        const MapDocument& doc, const BoardAnalysis& s) {
    std::cout << "File:         " << path.toStdString() << '\n'
              << "Format:       " << format.toStdString() << '\n';
    if (format != u"lg") {
        std::cout << "Title:        " << textOrFallback(doc.metadata.title)
                  << '\n'
                  << "Author:       " << textOrFallback(doc.metadata.author)
                  << '\n'
                  << "Created:      "
                  << (doc.metadata.creationDateTime.isValid()
                          ? doc.metadata.creationDateTime.toString(Qt::ISODate)
                                .toStdString()
                          : "(none)")
                  << '\n';
        if (const QString desc = doc.metadata.description.trimmed();
            !desc.isEmpty()) {
            std::cout << "Description:  " << desc.toStdString() << '\n';
        }
    }
    std::cout << "Dimensions:   " << s.width << " x " << s.height << " ("
              << s.totalTiles << " tiles)\n"
              << "Max Players:  " << s.maxPlayers() << '\n'
              << "Spawns:       " << s.spawns;
    if (s.spawns > 0) {
        QStringList parts;
        if (s.unlabeledSpawns > 0)
            parts.push_back(
                QStringLiteral("unlabeled=%1").arg(s.unlabeledSpawns));
        for (const auto& [team, count] : s.spawnTeams)
            parts.push_back(
                QStringLiteral("%1=%2").arg(formatTeamLabel(team)).arg(count));
        std::cout << " (" << parts.join(", ").toStdString() << ')';
    }
    std::cout << "\nConnectivity: " << s.passableComponents
              << " passable component(s)";
    if (s.spawns >= 2) {
        std::cout << (s.spawnsConnected ? ", spawns connected"
                                        : ", SPAWNS DISCONNECTED");
    }
    std::cout << "\nTiles:        plain=" << s.blankTiles
              << ", neutral=" << s.neutralArmyTiles
              << ", mountain=" << s.mountains << ", city=" << s.cities
              << ", swamp=" << s.swamps << ", desert=" << s.deserts
              << ", lookout=" << s.lookouts
              << ", observatory=" << s.observatories << ", lit=" << s.litTiles
              << '\n';
    if (s.errorTiles > 0) std::cout << "Error Tiles:  " << s.errorTiles << '\n';
}

TableRow makeMapSummaryRow(const QString& file, const QString& format,
                           const MapDocument& doc, const BoardAnalysis& s) {
    return {
        file.toStdString(),
        format.toStdString(),
        std::to_string(s.width) + "x" + std::to_string(s.height),
        textOrFallback(doc.metadata.title, "-"),
        textOrFallback(doc.metadata.author, "-"),
        std::to_string(s.spawns),
        std::to_string(s.cities),
        std::to_string(s.mountains),
    };
}

void validateMap(const MapDocument& doc, const QString& format, int players,
                 std::vector<std::string>& errors,
                 std::vector<std::string>& warnings) {
    const BoardAnalysis s = analyzeBoard(doc.board);
    if (s.errorTiles > 0)
        errors.push_back(std::to_string(s.errorTiles) +
                         " unrecognized tile(s) with invalid occupier");
    if (s.outOfRangeTiles > 0)
        errors.push_back(std::to_string(s.outOfRangeTiles) +
                         " tile(s) exceed v6 .lgmp packing range");
    if (s.spawns + s.blankTiles < players)
        errors.push_back("not enough spawn or blank tiles for " +
                         std::to_string(players) + " players (available: " +
                         std::to_string(s.spawns + s.blankTiles) + ")");
    if (s.spawns >= 2 && !s.spawnsConnected)
        errors.push_back("explicit spawn points are not mutually reachable");

    if (format == u"lgmp" && doc.metadata.title.trimmed().isEmpty())
        warnings.push_back("missing map title metadata");
    if (format == u"lgmp" && doc.metadata.author.trimmed().isEmpty())
        warnings.push_back("missing map author metadata");
    if (s.width > kMaxStandardBoardDim || s.height > kMaxStandardBoardDim)
        warnings.push_back("dimensions " + std::to_string(s.width) + "x" +
                           std::to_string(s.height) +
                           " exceed standard 100x100 limit");
    if (s.spawns < players)
        warnings.push_back("only " + std::to_string(s.spawns) +
                           " explicit spawn(s) for " + std::to_string(players) +
                           " players (will fall back to blank tiles)");
    if (s.passableComponents > 1)
        warnings.push_back("map has " + std::to_string(s.passableComponents) +
                           " disconnected passable regions");
}

struct ConvertOptions {
    QString outputPath;
    std::optional<QString> title, author, description, created;
};

bool applyLgmpMetadata(const ConvertOptions& opts, const QString& inFile,
                       MapDocument& doc) {
    const QFileInfo inInfo(inFile);
    if (opts.title)
        doc.metadata.title = *opts.title;
    else if (doc.metadata.title.trimmed().isEmpty())
        doc.metadata.title = inInfo.completeBaseName();
    if (opts.author) doc.metadata.author = *opts.author;
    if (opts.description) doc.metadata.description = *opts.description;

    if (opts.created) {
        const QDateTime parsed =
            QDateTime::fromString(*opts.created, Qt::ISODate);
        if (!parsed.isValid()) {
            std::cerr << "Error: Invalid ISO-8601 datetime for --created: "
                      << opts.created->toStdString() << '\n';
            return false;
        }
        doc.metadata.creationDateTime = parsed;
    } else if (!doc.metadata.creationDateTime.isValid()) {
        const QDateTime mtime = inInfo.lastModified();
        doc.metadata.creationDateTime =
            mtime.isValid() ? mtime : QDateTime::currentDateTime();
    }
    return true;
}

struct GenOptions {
    QString outputPath;
    QString author = QStringLiteral("localgen-map");
    QString description;
    int width = 20, height = 20, spawns = 2, count = 1;
    double mountainDensity = 0.23;
    bool cityState = false, placeSwamp = false, placeLookout = false,
         placeObservatory = false;
    std::optional<std::uint64_t> seed;
    std::optional<QString> title;
};

/// Returns 0 on `--help`, 1 on arg error, -1 to proceed.
int parseGenOptions(const QStringList& args, GenOptions& opts) {
    CliParser p("Generate procedural random maps (.lgmp).");
    p.addString({"o", "output"}, "PATH",
                "Output .lgmp file (or dir when --count > 1)", opts.outputPath);
    p.addInt({"width"}, "N", "Map width (default: 20)", opts.width, 2, 65535);
    p.addInt({"height"}, "N", "Map height (default: 20)", opts.height, 2,
             65535);
    p.addInt({"spawns"}, "N", "Number of spawns (default: 2)", opts.spawns, 0);
    p.addUint64({"seed"}, "N", "64-bit seed (decimal or 0x hex)", opts.seed);
    p.addDouble({"mountain-density"}, "F",
                "Mountain ratio in [0.0, 0.5] (default: 0.23)",
                opts.mountainDensity, 0.0, MAX_MAPGEN_MOUNTAIN_DENSITY);
    p.addFlag({"city-state"}, "Place an adjacent -1 city beside each spawn",
              opts.cityState);
    p.addFlag({"swamp"}, "Generate swamp tiles", opts.placeSwamp);
    p.addFlag({"lookout"}, "Generate lookout tiles", opts.placeLookout);
    p.addFlag({"observatory"}, "Generate observatory tiles",
              opts.placeObservatory);
    p.addString({"title"}, "STR", "Map title metadata", opts.title);
    p.addString({"author"}, "STR",
                "Map author metadata (default: localgen-map)", opts.author);
    p.addString({"desc"}, "STR", "Map description metadata", opts.description);
    p.addInt({"count"}, "N", "Number of maps to generate (default: 1)",
             opts.count, 1);
    if (const int rc = p.parse(args); rc >= 0) return rc;

    if (opts.outputPath.isEmpty())
        return p.usageError(args[0], "-o / --output is required.");

    if (!isValidBoardSize(opts.width, opts.height))
        return p.usageError(args[0], "Map dimensions are too large.");

    const long long maxPassable = maxPassableTilesForMapGen(
        opts.width, opts.height, opts.mountainDensity);
    if (static_cast<long long>(opts.spawns) > maxPassable) {
        std::cerr << "Error: Requested --spawns (" << opts.spawns
                  << ") exceeds available passable tiles (" << maxPassable
                  << ") for a " << opts.width << 'x' << opts.height
                  << " map with mountain density "
                  << formatFixed(opts.mountainDensity)
                  << ". Reduce --spawns, lower --mountain-density, or enlarge "
                     "the map.\n";
        return 1;
    }

    opts.outputPath = cleanCliPath(opts.outputPath);
    if (opts.count == 1 && lowerExt(opts.outputPath) != ".lgmp") {
        std::cerr << "Error: Output file must have a .lgmp extension when "
                     "--count is 1.\n";
        return 1;
    }
    return -1;
}

// ---- Subcommands ------------------------------------------------------------

int runInfoCommand(const QStringList& args) {
    QStringList files;
    if (const int rc = parseBatchInputs(
            args, kMapExtensions, "Inspect map metadata and tile statistics.",
            "map", files);
        rc >= 0) {
        return rc;
    }

    const bool single = files.size() == 1;
    std::vector<TableRow> rows;
    if (!single) rows.reserve(static_cast<std::size_t>(files.size()));
    int failures = 0;

    for (const QString& file : files) {
        QString format, err;
        const MapDocument doc = openMap(file, err, &format);
        if (!err.isEmpty()) {
            std::cerr << "Error loading '" << file.toStdString()
                      << "': " << err.toStdString() << '\n';
            ++failures;
            continue;
        }
        const BoardAnalysis s = analyzeBoard(doc.board);
        if (single) {
            printSingleMapInfo(file, format, doc, s);
            return 0;
        }
        rows.push_back(makeMapSummaryRow(file, format, doc, s));
    }

    if (!rows.empty()) {
        printAsciiTable({{"File"},
                         {"Fmt"},
                         {"Size", TableAlign::Right},
                         {"Title"},
                         {"Author"},
                         {"Spawns", TableAlign::Right},
                         {"Cities", TableAlign::Right},
                         {"Mountains", TableAlign::Right}},
                        rows);
    }
    return failures > 0 ? 2 : 0;
}

int runValidateCommand(const QStringList& args) {
    QStringList files;
    bool strict = false;
    int players = 2;
    if (const int rc = parseBatchInputs(
            args, kMapExtensions,
            "Validate map integrity, spawns, and connectivity.", "map", files,
            &strict,
            [&](CliParser& p) {
                p.addInt({"players"}, "N",
                         "Minimum player count to check (default: 2)", players,
                         1, 16);
            });
        rc >= 0) {
        return rc;
    }

    BatchCheckReporter reporter;
    for (const QString& file : files) {
        QString format, loadErr;
        const MapDocument doc = openMap(file, loadErr, &format);
        if (!loadErr.isEmpty()) {
            reporter.report(file, {loadErr.toStdString()});
            continue;
        }
        std::vector<std::string> errors, warnings;
        validateMap(doc, format, players, errors, warnings);
        reporter.report(file, errors, warnings);
    }
    return reporter.finish("Checked", "map", files.size(), strict);
}

int runConvertCommand(const QStringList& args) {
    ConvertOptions opts;
    CliParser p(
        "Convert between .lgmp (v6), .lg (v5), and .json (official) to "
        ".lgmp/.lg.");
    p.addString({"o", "output"}, "PATH", "Output map file path (required)",
                opts.outputPath);
    p.addString({"title"}, "STR", "Override .lgmp map title", opts.title);
    p.addString({"author"}, "STR", "Override .lgmp map author", opts.author);
    p.addString({"desc"}, "STR", "Override .lgmp map description",
                opts.description);
    p.addString({"created"}, "ISO8601", "Override .lgmp creation timestamp",
                opts.created);
    p.addPositional("input", "Input map file (.lgmp, .lg, .json)", "<input>");

    QStringList pos;
    if (const int rc = p.parse(args, &pos); rc >= 0) return rc;
    if (pos.size() != 1 || opts.outputPath.isEmpty()) {
        return p.usageError(
            args[0], "Exactly one <input> and -o <output> are required.");
    }

    const QString inFile = cleanCliPath(pos[0]);
    const QString outFile = cleanCliPath(opts.outputPath);
    const std::string outExt = lowerExt(outFile);
    const bool toLgmp = outExt == ".lgmp";
    if (!toLgmp && outExt != ".lg") {
        std::cerr << "Error: Unsupported output format '" << outExt
                  << "'. Only .lgmp and .lg outputs are supported.\n";
        return 1;
    }

    QString inFormat, loadErr;
    MapDocument doc = openMap(inFile, loadErr, &inFormat);
    if (!loadErr.isEmpty()) {
        std::cerr << "Error loading '" << pos[0].toStdString()
                  << "': " << loadErr.toStdString() << '\n';
        return 2;
    }

    const BoardAnalysis s = analyzeBoard(doc.board);
    if (s.errorTiles > 0) {
        std::cerr << "Error: Input map contains " << s.errorTiles
                  << " unrecognized tile(s); fix them before converting.\n";
        return 2;
    }

    if (toLgmp) {
        if (s.width > 65535 || s.height > 65535) {
            std::cerr << "Error: Map dimensions exceed v6 .lgmp maximum.\n";
            return 2;
        }
        if (s.outOfRangeTiles > 0) {
            std::cerr << "Error: Input map contains " << s.outOfRangeTiles
                      << " tile(s) exceeding v6 .lgmp packing range.\n";
            return 2;
        }
        if (!applyLgmpMetadata(opts, inFile, doc)) return 1;
    }

    std::string dirErr;
    if (!ensureDirectory(QFileInfo(outFile).path(), dirErr)) {
        std::cerr << "Error: " << dirErr << '\n';
        return 2;
    }

    QString saveErr;
    if (toLgmp)
        saveMap_v6(outFile, doc, saveErr);
    else
        saveMap_v5(outFile, doc.board, saveErr);
    if (!saveErr.isEmpty()) {
        std::cerr << "Error saving '" << opts.outputPath.toStdString()
                  << "': " << saveErr.toStdString() << '\n';
        return 2;
    }

    std::cout << "Converted " << inFile.toStdString() << " ("
              << inFormat.toStdString() << ") -> " << outFile.toStdString()
              << " (" << outExt.substr(1) << ", " << s.width << 'x' << s.height
              << ")\n";
    return 0;
}

int runGenCommand(const QStringList& args) {
    GenOptions opts;
    if (const int rc = parseGenOptions(args, opts); rc >= 0) return rc;

    std::string dirErr;
    const QString targetDir =
        opts.count == 1 ? QFileInfo(opts.outputPath).path() : opts.outputPath;
    if (!ensureDirectory(targetDir, dirErr)) {
        std::cerr << "Error: " << dirErr << '\n';
        return 2;
    }

    const std::uint64_t baseSeed = resolveSeed(opts.seed);
    const QDateTime now = QDateTime::currentDateTime();
    const QString baseTitle =
        opts.title
            ? *opts.title
            : QString("Generated %1x%2").arg(opts.width).arg(opts.height);
    std::mt19937_64 seedGen{baseSeed};

    for (int i = 1; i <= opts.count; ++i) {
        const std::uint64_t mapSeed = opts.count == 1 ? baseSeed : seedGen();
        const QString filePath = opts.count == 1
                                     ? opts.outputPath
                                     : QDir(opts.outputPath)
                                           .filePath(formatIndexedFilename(
                                               "map_", i, opts.count, ".lgmp"));
        const QString title =
            opts.count == 1
                ? (opts.title ? baseTitle
                              : QString("%1 (%2)").arg(baseTitle).arg(
                                    static_cast<qulonglong>(baseSeed)))
                : QString("%1 #%2").arg(baseTitle).arg(i);
        const MapDocument doc{
            {title, opts.author, now, opts.description},
            generateMap(opts.width, opts.height, opts.spawns, mapSeed,
                        opts.cityState, opts.placeSwamp, opts.placeLookout,
                        opts.placeObservatory, opts.mountainDensity),
        };

        QString saveErr;
        saveMap_v6(filePath, doc, saveErr);
        if (!saveErr.isEmpty()) {
            std::cerr << "Error saving '" << filePath.toStdString()
                      << "': " << saveErr.toStdString() << '\n';
            return 2;
        }
    }

    std::cout << "Generated "
              << (opts.count == 1 ? std::string{}
                                  : std::to_string(opts.count) + " map(s) in ")
              << opts.outputPath.toStdString() << " (" << opts.width << 'x'
              << opts.height << ", spawns=" << opts.spawns
              << (opts.count == 1 ? ", seed=" : ", base seed=") << baseSeed
              << ")\n";
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    static constexpr CliSubcommand kCommands[] = {
        {"info", "Inspect map metadata and tile statistics", runInfoCommand},
        {"validate", "Validate map integrity, spawns, and connectivity",
         runValidateCommand},
        {"convert", "Convert between .lgmp, .lg, and .json (to .lgmp/.lg)",
         runConvertCommand},
        {"gen", "Generate procedural random maps (.lgmp)", runGenCommand},
    };
    return runSubcommandCli(argc, argv, "localgen-map", kCommands);
}
