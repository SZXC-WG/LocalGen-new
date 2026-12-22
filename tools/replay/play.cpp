// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "play.hpp"

#include <QString>
#include <QTextBoundaryFinder>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include "common/cliUtils.hpp"
#include "core/replay.hpp"
#include "terminal.hpp"

namespace localgen_cli {
namespace {

using std::ssize;
using std::string;
using std::string_view;
using std::to_string;
using Lines = std::vector<string>;

constexpr int kMinColumns = 68;
constexpr int kMinRows = 12;
constexpr int kMinSideWidth = 26;
constexpr int kMaxSideWidth = 36;
constexpr int kHelpWidth = 53;

constexpr auto kBase = "\x1b[0;38;5;253;48;5;233m";
constexpr auto kDim = "\x1b[0;38;5;246;48;5;233m";
constexpr auto kAccent = "\x1b[0;1;38;5;80;48;5;233m";
constexpr auto kGold = "\x1b[0;38;5;222;48;5;233m";
constexpr auto kBar = "\x1b[0;38;5;253;48;5;235m";
constexpr auto kBrand = "\x1b[0;1;38;5;80;48;5;235m";
constexpr auto kPaused = "\x1b[0;38;5;16;48;5;222m";
constexpr auto kPlaying = "\x1b[0;38;5;16;48;5;78m";
constexpr auto kEnd = "\x1b[0;38;5;16;48;5;80m";
constexpr auto kPlain = "\x1b[0;38;5;238;48;5;233m";
constexpr auto kMountain = "\x1b[0;38;5;242;48;5;235m";
constexpr auto kSwamp = "\x1b[0;38;5;80;48;5;233m";
constexpr auto kFog = "\x1b[0;38;5;239;48;5;16m";

bool tooSmall(TerminalSize size) {
    return size.columns < kMinColumns || size.rows < kMinRows;
}

// LocalGen v1 team order. Alternate shades separate adjacent troop counts.
const char* playerStyle(index_t id, bool alternate = false) {
    struct Team {
        string shade[2];
        Team(int ink, int dark, int light) {
            const string fg = "\x1b[0;38;5;" + to_string(ink) + ";48;5;";
            shade[0] = fg + to_string(dark) + 'm';
            shade[1] = fg + to_string(light) + 'm';
        }
    };
    static const Team teams[] = {
        {210, 52, 88},   {120, 22, 28},   {111, 17, 18},  {227, 58, 94},
        {87, 23, 30},    {213, 53, 90},   {215, 94, 130}, {154, 28, 64},
        {180, 58, 95},   {248, 237, 239}, {80, 24, 25},   {141, 54, 55},
        {255, 240, 242}, {210, 88, 124},  {48, 29, 22},   {186, 64, 58},
    };
    if (id < 0 || id >= ssize(teams)) return kDim;
    return teams[id].shade[alternate].c_str();
}

// Clip printable text by grapheme, keeping accents and joined emoji intact.
string field(string_view text, int width) {
    if (width <= 0) return {};
    // One extra byte catches a combining mark immediately after column `width`.
    const auto prefix = text.substr(0, std::size_t(width) + 1);
    if (std::ranges::all_of(
            prefix, [](unsigned char c) { return c >= ' ' && c <= '~'; })) {
        string result(prefix);
        result.resize(width, ' ');
        return result;
    }

    const QString decoded = QString::fromUtf8(text);
    QTextBoundaryFinder clusters(QTextBoundaryFinder::Grapheme, decoded);
    QString result;
    for (qsizetype start = 0, end; (end = clusters.toNextBoundary()) != -1;
         start = end) {
        const auto oldSize = result.size();
        int cells = 0;
        for (qsizetype i = start; i < end; ++i) {
            char32_t cp = decoded[i].unicode();
            if (QChar::isHighSurrogate(cp) && i + 1 < end &&
                QChar::isLowSurrogate(decoded[i + 1].unicode())) {
                cp = QChar::surrogateToUcs4(cp, decoded[++i].unicode());
            }
            const bool joiner = cp == 0x200c || cp == 0x200d;
            if (!joiner && !QChar::isMark(cp)) {
                if (QChar::category(cp) == QChar::Other_Format) continue;
                if (!QChar::isPrint(cp)) {
                    if (cells) continue;  // Collapse control runs like CR/LF.
                    cp = ' ';
                }
                cells = std::max(cells, detail::isWideCodePoint(cp) ? 2 : 1);
            }
            result.append(QChar::fromUcs4(cp));
        }
        if (!cells || cells > width) result.truncate(oldSize);
        if (cells > width) break;
        width -= cells;
        if (!width) break;
    }
    return result.toStdString() + string(width, ' ');
}

string number(army_t value, int width, char fill = ' ') {
    const string digits = to_string(value);
    const auto length = ssize(digits);
    if (length <= width) return string(width - length, fill) + digits;
    const int sign = value < 0;
    if (width - sign < 2) return string(width, '-');

    // Drop groups of three digits until the SI suffix fits.
    constexpr string_view units = " kMGTPE";
    const auto unit = 1 + (length - width) / 3;
    const auto keep = length - 3 * unit;
    if (keep > sign) {
        return string(width - keep - 1, fill) + digits.substr(0, keep) +
               units[unit];
    }

    // Bridge 9k -> k+ -> <M -> 1M or 99k -> .1M -> ... -> .9M -> 1M.
    const string prefix = digits.substr(0, sign);
    if (unit == 1) return prefix + digits[sign] + 'h';
    if (keep < sign) return prefix + units[unit - 1] + '+';
    if (width - sign == 2) return prefix + '<' + units[unit];
    return prefix + '.' + digits[sign] + units[unit];
}

// Automatic tiles are 2x1 or 4x2. Classic uses LocalGen v1's 5x1 layout.
string cell(const TileView& tile, int width, int line) {
    const auto& [visible, owner, type, n] = tile;
    if (type == TILE_MOUNTAIN) return string(width, '#');
    if (type == TILE_OBSTACLE) return string(width, '?');
    if (type == TILE_LOOKOUT || type == TILE_OBSERVATORY) {
        const char mark = type == TILE_LOOKOUT ? '+' : 'O';
        if (width == 5) return string("##") + mark + "##";
        return width == 2 ? string(2, mark) : ' ' + string(2, mark) + ' ';
    }

    const bool empty = !n && owner < 0 && type != TILE_CITY;
    const char mark = type == TILE_SWAMP    ? '='
                      : type == TILE_DESERT ? ':'
                                            : ' ';
    if (width == 5) {
        if (type == TILE_GENERAL) return '$' + number(n, 3) + '$';
        if (type == TILE_CITY) return '[' + number(n, 3) + ']';
        if (mark != ' ')
            return n ? mark + number(n, 3, mark) + mark : string(5, mark);
        if (empty) return "     ";
        return n >= -99 && n <= 999 ? ' ' + number(n, 3) + ' ' : number(n, 5);
    }
    if (width == 4) {
        if (line) {
            if (empty) return "    ";
            return n > -10 && n < 100 ? ' ' + number(n, 2) + ' ' : number(n, 4);
        }
        if (type == TILE_GENERAL) return " $$ ";
        if (type == TILE_CITY) return " [] ";
        if (mark != ' ') return string(4, mark);
        return empty && visible ? " .  " : "    ";
    }

    // In compact tiles the terrain symbol doubles as the one-digit padding.
    if (type == TILE_GENERAL) return "\x1b[7m" + number(n, 2, '$') + "\x1b[27m";
    if (type == TILE_CITY) return "\x1b[4m" + number(n, 2, 'C') + "\x1b[24m";
    if (empty && type == TILE_BLANK) return visible ? " ." : "  ";
    return empty && mark != ' ' ? string(2, mark) : number(n, 2, mark);
}

string turnLabel(turn_t halfTurn) {
    return to_string(halfTurn / 2) + (halfTurn % 2 ? ".5" : ".0");
}

const char* tileStyle(const TileView& tile, bool alternate) {
    if (!tile.visible) return kFog;
    if (tile.occupier >= 0) return playerStyle(tile.occupier, alternate);
    switch (tile.type) {
        case TILE_MOUNTAIN: return kMountain;
        case TILE_CITY:
        case TILE_DESERT:   return kGold;
        case TILE_SWAMP:    return kSwamp;
        case TILE_BLANK:    return tile.army ? kBase : kPlain;
        default:            return kBase;
    }
}

// Keep previous projected tiles and text rows so unchanged cells need neither
// formatting nor terminal I/O.
class Screen {
   public:
    void begin(TerminalSize size, int mode, int width) {
        output_.clear();
        if (size == size_ && mode == mode_ && width == width_) return;
        size_ = size;
        mode_ = mode;
        width_ = width;
        margin_ = (size.columns - 1 - width) / 2;
        output_ = "\x1b[2J";
        text_.assign(size.rows + 1, {});
        origin_ = {};
    }

    // Each screen row has at most one text field, extending to the right edge.
    void text(int row, string value, int col = 1) {
        if (value == text_[row]) return;
        moveTo(row, col);
        output_ += value;
        output_ += "\x1b[0m\x1b[K";
        text_[row] = std::move(value);
    }

    void map(const ReplayEngine& engine, index_t pov, Coord origin, int rows,
             int cols) {
        const bool moved = origin_ != origin;
        if (!moved && turn_ == engine.currentHalfTurn() && pov_ == pov) return;
        origin_ = origin;
        turn_ = engine.currentHalfTurn();
        pov_ = pov;

        const int boardWidth = engine.currentBoard().getWidth();
        const int tileWidth = mode_;
        const int tileHeight = tileWidth == 4 ? 2 : 1;
        const char leftEdge = origin.y > 1 ? '<' : '|';
        const char rightEdge = origin.y + cols <= boardWidth ? '>' : '|';
        tiles_.resize(std::size_t(rows) * cols);
        dirty_.resize(cols);

        for (int r = 0; r < rows; ++r) {
            auto* rowCache = &tiles_[std::size_t(r) * cols];
            bool rowChanged = moved;
            for (int c = 0; c < cols; ++c) {
                const auto tile = engine.tileView(pov, origin + Coord{r, c});
                dirty_[c] = moved || rowCache[c] != tile;
                if (dirty_[c]) {
                    rowCache[c] = tile;
                    rowChanged = true;
                }
            }
            if (!rowChanged) continue;

            for (int sub = 0; sub < tileHeight; ++sub) {
                const int screenRow = r * tileHeight + sub + 3;
                const char* style = nullptr;
                if (moved) {
                    moveTo(screenRow, 1);
                    output_.append(kDim) += leftEdge;
                    style = kDim;
                }
                for (int c = 0; c < cols; ++c) {
                    if (!dirty_[c]) {
                        style = nullptr;
                        continue;
                    }
                    // One cursor position per contiguous run of changed cells.
                    if (!style) moveTo(screenRow, 2 + c * tileWidth);
                    const bool alt =
                        tileWidth != 5 && (origin.x + r + origin.y + c) % 2;
                    const char* next = tileStyle(rowCache[c], alt);
                    if (style != next) output_ += next;
                    style = next;
                    output_ += cell(rowCache[c], tileWidth, sub);
                }
                if (moved) output_.append(kDim) += rightEdge;
            }
        }
    }

    void flush() {
        if (output_.empty()) return;
        // DEC Synchronized Output prevents mid-frame tearing on supporting
        // terminals and is safely ignored by others.
        std::cout << "\x1b[?2026h" << output_ << "\x1b[0m\x1b[?2026l"
                  << std::flush;
    }

   private:
    void moveTo(int row, int col) {
        output_ +=
            "\x1b[" + to_string(row) + ';' + to_string(col + margin_) + 'H';
    }

    TerminalSize size_{};
    int mode_ = -2, width_ = 0, margin_ = 0;
    Coord origin_{};
    turn_t turn_ = 0;
    index_t pov_ = -1;
    std::vector<TileView> tiles_;
    std::vector<uint8_t> dirty_;
    Lines text_;
    string output_;
};

string message(const ReplayEngine& engine) {
    const auto& events = engine.events();
    const auto end =
        std::ranges::upper_bound(events, engine.currentHalfTurn(), {},
                                 &ReplayTimelineEvent::visibleAtHalfTurn);
    if (end == events.begin()) return {};
    const auto& last = *std::prev(end);
    auto name = [&](index_t id) {
        return "#" + to_string(id) + " " + engine.data().players[id].name;
    };
    const auto describe = overloaded{
        [&](const GameMessageWin& m) { return name(m.winner) + " wins!"; },
        [&](const GameMessageCapture& m) {
            return name(m.capturer) + " captured " + name(m.captured);
        },
        [&](const GameMessageSurrender& m) {
            return name(m.player) + " surrendered";
        },
        [&](const GameMessageText& m) {
            return m.sender < 0 ? m.text : name(m.sender) + ": " + m.text;
        },
    };
    return "T" + turnLabel(last.visibleAtHalfTurn) + "  " +
           std::visit(describe, last.event.data);
}

Lines rankList(const ReplayEngine& engine, int width, index_t pov) {
    const auto& ranks = engine.currentRanklist();
    const auto alive = std::ranges::count_if(ranks, &RankItem::alive);
    const int nameWidth = width - 16;
    Lines lines{
        string(kAccent) + "R A N K L I S T" + kDim + number(alive, width - 21) +
            " alive",
        kDim + field(" ID PLAYER", nameWidth + 4) + "  ARMY  LAND",
    };
    for (const auto& item : ranks) {
        const auto id = item.player;
        const char mark = !item.alive ? 'x' : id == pov ? '>' : ' ';
        const auto& name = engine.data().players[id].name;
        lines.push_back(string(item.alive ? playerStyle(id) : kDim) + mark +
                        number(id, 2) + ' ' + field(name, nameWidth) +
                        (item.alive ? kBase : kDim) + number(item.army, 6) +
                        number(item.land, 6));
    }
    return lines;
}

string timeline(const ReplayEngine& engine, int width) {
    const turn_t total = engine.totalHalfTurns();
    auto progress = [total](turn_t turn, int scale) {
        return total ? static_cast<int>(std::int64_t(turn) * scale / total)
                     : scale;
    };
    const int percent = progress(engine.currentHalfTurn(), 100);
    // Tiny boards (1x1 or 2x2) can be narrower than the track chrome.
    if (width < 8) return kBase + number(percent, width - 1) + '%';
    const int length = width - 6;
    const int played = progress(engine.currentHalfTurn(), length - 1);
    string track(length, '-');
    std::fill_n(track.begin(), played, '=');
    for (const auto& marker : engine.markers())
        track[progress(marker.halfTurn, length - 1)] = '*';
    return kAccent + track.substr(0, played) + kGold + 'o' + kDim +
           track.substr(played + 1) + kBase + number(percent, 4) + "% ";
}

string controls(int width, bool playing, bool end, bool cropped, bool events) {
    constexpr char tail[] = "? Help  Q Quit ";
    width -= int(sizeof(tail) - 1);
    string bar;
    auto hint = [&](string_view key, string_view action) {
        const int length = int(key.size() + action.size()) + 3;
        if (width < length) return;
        bar.append(kBrand).append(" ").append(key).append(kBar).append(" ");
        bar.append(action).append(" ");
        width -= length;
    };
    hint("Space", end ? "Replay" : playing ? "Pause" : "Resume");
    hint("<>", "Step");
    hint("+/-", "Speed");
    hint("V", "View");
    if (cropped) {
        hint("WASD", "Pan");
        hint("C", "Center");
    }
    if (events) hint("P/N", "Event");
    hint("L", "Classic");
    hint("Home/End", "Jump");
    return bar + string(std::max(0, width), ' ') + kBrand + tail;
}

struct MapKey {
    const char *symbol, *label;
    const char* compact = symbol;

    string text(bool small = false) const {
        return string(kGold) + (small ? compact : symbol) + kDim + "  " + label;
    }
};

constexpr MapKey kMapKey[] = {
    {"$$", "General", "\x1b[7m$5\x1b[27m"},
    {"[]", "City", "\x1b[4m40\x1b[24m"},
    {"##", "Mountain"},
    {"==", "Swamp"},
    {"::", "Desert"},
    {"++", "Lookout"},
    {"OO", "Observatory"},
    {"??", "Obstacle"},
};

struct ReplayPlayer {
    ReplayEngine& engine;
    double speed;
    bool playing;
    const int height = engine.currentBoard().getHeight();
    const int width = engine.currentBoard().getWidth();
    const Coord mapCenter{(height + 1) / 2, (width + 1) / 2};
    const string dimensions = to_string(width) + 'x' + to_string(height);
    const turn_t total = engine.totalHalfTurns();
    index_t pov = -1;
    Coord center = mapCenter;
    bool help = false, classic = false;
    int rows = 0, cols = 0;

    void selectView(index_t player) {
        pov = player;
        center = pov < 0 ? mapCenter : engine.findGeneral(pov);
    }

    // Pan from the visible edge, keeping the requested focus across resizes.
    void pan(int dx, int dy) {
        auto shift = [](int& focus, int delta, int visible, int extent) {
            if (!delta || visible <= 0 || visible >= extent) return;
            const int first = 1 + visible / 2;
            const int last = first + extent - visible;
            focus =
                std::clamp(std::clamp(focus, first, last) + delta, first, last);
        };
        shift(center.x, dx, rows, height);
        shift(center.y, dy, cols, width);
    }

    bool atEnd() const { return engine.currentHalfTurn() == total; }

    void seek(turn_t target) {
        engine.seekTo(target);
        if (atEnd()) playing = false;
        if (pov >= 0 && !engine.isAlive(pov)) selectView(-1);
    }

    void jumpToEvent(bool next) {
        const auto& marks = engine.markers();
        auto [first, last] =
            std::ranges::equal_range(marks, engine.currentHalfTurn(), {},
                                     &ReplayTimelineMarker::halfTurn);
        if (next ? last == marks.end() : first == marks.begin()) return;
        seek((next ? last : std::prev(first))->halfTurn);
        playing = false;
    }

    int seekDelta(int key) const {
        using enum Terminal::Key;
        if (key == LEFT || key == '<' || key == ',') return -1;
        if (key == RIGHT || key == '>' || key == '.') return 1;
        if (key == PAGE_UP) return -10;
        if (key == PAGE_DOWN) return 10;
        if (key == HOME) return -int(total);
        if (key == END) return int(total);
        return 0;
    }

    void handleKey(int key) {
        using enum Terminal::Key;
        switch (key) {
            case ' ':
                if (atEnd()) seek(0);
                playing = !playing && !atEnd();
                return;
            case UP:
            case '+':
            case '=':
            case ']':  speed = std::min(64.0, speed * 2); return;
            case DOWN:
            case '-':
            case '[':  speed = std::max(0.5, speed / 2); return;
            case 'v':
            case '\t': {
                const auto count = engine.data().playerCount();
                auto next = pov + 1;
                while (next < count && !engine.isAlive(next)) ++next;
                selectView(next == count ? -1 : next);
                return;
            }
            case 'f': selectView(-1); return;
            case 'n':
            case 'p': jumpToEvent(key == 'n'); return;
            case 'g': selectView(pov); return;
            case 'c': center = mapCenter; return;
            case 'w': pan(-1, 0); return;
            case 'a': pan(0, -1); return;
            case 's': pan(1, 0); return;
            case 'd': pan(0, 1); return;
            case 'l': classic = !classic; return;
        }
    }

    bool handleInput(int key, Terminal& terminal, bool locked) {
        int pendingSeek = -1;
        auto flushSeek = [&] {
            if (pendingSeek < 0) return;
            seek(pendingSeek);
            pendingSeek = -1;
        };

        int count = 0;
        do {
            if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
            if (key == 'q' || key == 27) return false;
            if (locked) continue;
            if (key == '?' || key == 'h') {
                flushSeek();
                help = !help;
                continue;
            }
            if (help) continue;

            if (const int delta = seekDelta(key)) {
                playing = false;
                const int base = pendingSeek < 0 ? int(engine.currentHalfTurn())
                                                 : pendingSeek;
                pendingSeek = std::clamp(base + delta, 0, int(total));
            } else {
                flushSeek();
                handleKey(key);
            }
        } while (++count < 128 && (key = terminal.readKey(0)));
        flushSeek();
        return true;
    }

    string statusLine(int columns) const {
        const bool end = atEnd();
        const string_view state = end       ? " END "
                                  : playing ? " PLAY "
                                            : " PAUSED ";
        const auto badge = end ? kEnd : playing ? kPlaying : kPaused;
        string warning;
        if (engine.hasStateHashMismatch()) warning += " [DESYNC]";
        if (engine.hasRulesVersionMismatch()) warning += " [RULES]";

        const int space = columns - 10 - int(state.size() + warning.size());
        const string rate =
            ' ' + QString::number(speed, 'g', 4).toStdString() + 'x';
        const string view = pov < 0 ? "  Full map" : "  POV #" + to_string(pov);
        string status = rate + "  Turn " + turnLabel(engine.currentHalfTurn()) +
                        '/' + turnLabel(total) + view;
        const int extra = space - int(status.size() + dimensions.size());
        if (extra >= 6) {
            const auto& data = engine.data();
            const string name = pov >= 0 ? data.players[pov].name
                                         : data.metadata.mapTitle.toStdString();
            status += "   " + field(name, extra - 5) + ' ' + dimensions + ' ';
        } else {
            status = field(status, space);
        }
        return string(kBrand) + " LocalGen " + badge + string(state) + kGold +
               warning + kBar + status;
    }

    void renderHelp(Screen& screen, TerminalSize size) const {
        static constexpr std::pair<const char*, const char*> kHelpRows[] = {
            {" Space", "Play / pause / replay"},
            {" Left / Right", "Step half-turn (, / .)"},
            {" PgUp / PgDn", "Jump 10 half-turns"},
            {" Home / End", "First / last frame"},
            {" P / N", "Prev / next event (*)"},
            {" Up / Down", "Speed x2 / x0.5 (+/-)"},
            {" V or Tab", "Cycle POV   F Full map"},
            {" WASD", "Pan map"},
            {" C / G", "Center map / general"},
            {" L", "Toggle classic tiles"},
        };
        screen.begin(size, 0, kHelpWidth);
        screen.text(1, kBrand + field(" LocalGen  /  Replay controls", 37) +
                           field("MAP KEY", 16));
        for (int i = 0; i < ssize(kHelpRows); ++i) {
            string line = kGold + field(kHelpRows[i].first, 14) + kBase +
                          field(kHelpRows[i].second, 23);
            if (i < ssize(kMapKey)) line += kMapKey[i].text();
            screen.text(i + 2, std::move(line));
        }
        screen.text(int(ssize(kHelpRows)) + 2,
                    kBrand + field(" ? or H  Back", 36) + "Q or Esc  Quit   ");
    }

    void render(Screen& screen, TerminalSize size) {
        // Leave the last column free to avoid scrolling the terminal.
        const int usable = size.columns - 1;
        if (tooSmall(size)) {
            screen.begin(size, -1, usable);
            const string msg = "Terminal too small (" +
                               to_string(size.columns) + 'x' +
                               to_string(size.rows) + ").";
            const string hint = "Resize to at least " + to_string(kMinColumns) +
                                'x' + to_string(kMinRows) + " (Q quits).";
            screen.text(1, kGold + field(msg, usable));
            if (size.rows >= 2) screen.text(2, kBase + field(hint, usable));
            return;
        }
        if (help) {
            renderHelp(screen, size);
            return;
        }

        // Reserve 2 map borders, 1 gutter, and the ranklist sidebar.
        const int available = usable - kMinSideWidth - 3;
        const int availableRows = size.rows - 4;
        const bool detailed =
            !classic && 4 * width <= available && 2 * height <= availableRows;
        const int tileWidth = classic ? 5 : detailed ? 4 : 2;
        const int tileHeight = detailed ? 2 : 1;
        rows = std::min(height, availableRows / tileHeight);
        cols = std::min(width, available / tileWidth);
        const int mapRows = rows * tileHeight;
        const int mapSize = cols * tileWidth + 2;
        const int columns =
            std::min(usable, std::max(79, mapSize + kMaxSideWidth + 1));
        const int side = std::min(kMaxSideWidth, columns - mapSize - 1);
        const int top = std::clamp(center.x - rows / 2, 1, height - rows + 1);
        const int left = std::clamp(center.y - cols / 2, 1, width - cols + 1);
        const bool cropped = rows < height || cols < width;

        screen.begin(size, tileWidth, columns);
        screen.text(1, statusLine(columns));

        Lines panel = rankList(engine, side, pov);
        if (ssize(panel) > availableRows + 1) {
            const auto hidden = ssize(panel) - availableRows;
            panel.resize(availableRows);
            panel.push_back(kDim + to_string(hidden) + " more players");
        } else if (mapRows >= ssize(panel) + ssize(kMapKey) + 1) {
            panel.emplace_back();
            panel.push_back(string(kAccent) + "MAP KEY");
            for (const auto& entry : kMapKey)
                panel.push_back(entry.text(tileWidth == 2));
        }
        screen.text(2, timeline(engine, mapSize) + ' ' + panel.front());
        screen.map(engine, pov, {top, left}, rows, cols);
        for (int i = 1; i < ssize(panel); ++i)
            screen.text(i + 2, std::move(panel[i]), mapSize + 2);

        const int count = std::max(mapRows + 1, int(panel.size()));
        string notice = message(engine);
        const char* label = notice.empty() ? " MATCH " : " EVENT ";
        if (notice.empty()) {
            notice = "Half-turn " + to_string(engine.currentHalfTurn()) + '/' +
                     to_string(total) + "   " + dimensions + "   " +
                     to_string(engine.data().playerCount()) + " players";
        }
        if (cropped) {
            notice = "WASD pan  R" + to_string(top) + " C" + to_string(left) +
                     "   " + notice;
        }
        screen.text(count + 2,
                    string(kGold) + label + kBase + field(notice, columns - 7));
        screen.text(count + 3, controls(columns, playing, atEnd(), cropped,
                                        !engine.markers().empty()));
    }
};

}  // namespace

int playReplay(ReplayEngine& engine, double speed, bool paused, int pov) {
    Terminal terminal;
    if (!terminal.isOpen()) {
        std::cerr
            << "Error: play requires an interactive terminal with ANSI support "
               "on both stdin and stdout.\n";
        return 2;
    }

    ReplayPlayer player{engine, speed, !paused};
    if (player.atEnd()) player.playing = false;
    player.selectView(pov);

    using namespace std::chrono;
    auto interval = [&] {
        return round<microseconds>(duration<double>(0.5 / player.speed));
    };
    auto lastAutoDraw = steady_clock::now();
    auto nextTick = lastAutoDraw;
    // Cap automatic redraws at ~60 Hz; input and resize still redraw at once.
    auto deadline = [&] { return std::max(nextTick, lastAutoDraw + 16ms); };

    TerminalSize size{};
    Screen screen;
    bool dirty = true;
    bool wasRunning = false;
    double lastSpeed = player.speed;

    while (true) {
        const auto now = steady_clock::now();
        const TerminalSize current = terminal.size();
        if (size != current) {
            size = current;
            dirty = true;
        }

        bool running = player.playing && !player.help && !tooSmall(size);
        if (running && (!wasRunning || lastSpeed != player.speed)) {
            nextTick = now + interval();
            lastSpeed = player.speed;
        }
        if (running && now >= deadline()) {
            // Resume one step at a time after a long stall or suspend.
            if (now - nextTick > 250ms) nextTick = now;
            const auto period = interval();
            const auto currentTurn = engine.currentHalfTurn();
            const auto steps = std::min<std::int64_t>(
                1 + (now - nextTick) / period, player.total - currentTurn);
            player.seek(currentTurn + turn_t(steps));
            nextTick += steps * period;
            running = player.playing;
            lastAutoDraw = steady_clock::now();
            dirty = true;
        }
        wasRunning = running;

        if (dirty) {
            player.render(screen, size);
            screen.flush();
            dirty = false;
        }

        const auto wait =
            running ? ceil<milliseconds>(deadline() - steady_clock::now())
                    : 100ms;
        const int key =
            terminal.readKey(int(std::clamp(wait, 0ms, 100ms).count()));
        if (!key) continue;
        if (!player.handleInput(key, terminal, tooSmall(size))) return 0;
        dirty = true;
    }
}

}  // namespace localgen_cli
