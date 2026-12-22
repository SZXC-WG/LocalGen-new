// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file cliUtils.hpp
 *
 * Shared utilities for LocalGen headless CLI tools.
 */

#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLocale>
#include <QRandomGenerator>
#include <QString>
#include <QStringList>
#include <QStringView>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/modifiers.hpp"

namespace localgen_cli {

// ---- Formatting, Path & Seed Helpers ----------------------------------------

inline std::string formatFixed(double value, int precision = 2) {
    return QString::number(value, 'f', precision).toStdString();
}

inline std::string textOrFallback(const QString& text,
                                  const char* fallback = "(none)") {
    const QString trimmed = text.trimmed();
    return trimmed.isEmpty() ? fallback : trimmed.toStdString();
}

inline QString formatIndexedFilename(const char* prefix, int index, int total,
                                     const char* ext) {
    const int width = static_cast<int>(QString::number(total).size());
    return QStringLiteral("%1%2%3")
        .arg(QLatin1StringView(prefix))
        .arg(index, width, 10, QChar(u'0'))
        .arg(QLatin1StringView(ext));
}

inline std::uint64_t resolveSeed(std::optional<std::uint64_t> seed) {
    return seed ? *seed : QRandomGenerator::system()->generate64();
}

inline QString cleanCliPath(const QString& raw) {
    return QDir::cleanPath(QDir::fromNativeSeparators(raw));
}

inline std::string lowerExt(const QString& path) {
    const QString suf = QFileInfo(path).suffix();
    return suf.isEmpty() ? std::string{} : '.' + suf.toLower().toStdString();
}

inline bool ensureDirectory(const QString& dir, std::string& errorMessage) {
    if (dir.isEmpty() || dir == u".") return true;
    if (!QDir().mkpath(dir)) {
        errorMessage =
            "Failed to create directory '" + dir.toStdString() + "'.";
        return false;
    }
    return true;
}

inline QStringList activeModifierNames(const Modifiers& modifiers) {
    QStringList names;
    for (const ModifierDescriptor& desc : MODIFIER_DESCRIPTORS) {
        if (modifiers.*(desc.field))
            names.push_back(QString::fromLatin1(desc.name));
    }
    return names;
}

// ---- ASCII Table Printer ----------------------------------------------------

enum class TableAlign { Left, Right };

struct TableColumn {
    std::string header;
    TableAlign align = TableAlign::Left;
};

using TableRow = std::vector<std::string>;

namespace detail {

inline bool isWideCodePoint(char32_t cp) noexcept {
    return (cp >= 0x1100 && cp <= 0x115F) || (cp >= 0x2E80 && cp <= 0x303E) ||
           (cp >= 0x3040 && cp <= 0xA4CF) || (cp >= 0xAC00 && cp <= 0xD7A3) ||
           (cp >= 0xF900 && cp <= 0xFAFF) || (cp >= 0xFE10 && cp <= 0xFE6F) ||
           (cp >= 0xFF00 && cp <= 0xFF60) || (cp >= 0xFFE0 && cp <= 0xFFE6) ||
           (cp >= 0x1F300 && cp <= 0x1FAFF) || (cp >= 0x20000 && cp <= 0x3FFFD);
}

inline std::size_t displayWidth(std::string_view text) {
    std::size_t width = 0;
    for (char32_t cp : QString::fromUtf8(text).toUcs4())
        width += isWideCodePoint(cp) ? 2 : 1;
    return width;
}

}  // namespace detail

inline void printAsciiTable(const std::vector<TableColumn>& columns,
                            const std::vector<TableRow>& rows) {
    std::vector<std::size_t> widths(columns.size());
    for (std::size_t i = 0; i < columns.size(); ++i)
        widths[i] = detail::displayWidth(columns[i].header);
    for (const TableRow& row : rows) {
        for (std::size_t i = 0; i < row.size() && i < widths.size(); ++i)
            widths[i] = std::max(widths[i], detail::displayWidth(row[i]));
    }

    auto printDivider = [&] {
        std::cout << '+';
        for (std::size_t w : widths)
            std::cout << std::string(w + 2, '-') << '+';
        std::cout << '\n';
    };
    auto printCell = [&](std::string_view text, std::size_t col,
                         bool forceLeft) {
        const std::size_t cw = detail::displayWidth(text);
        const std::string pad(widths[col] > cw ? widths[col] - cw : 0, ' ');
        const bool left = forceLeft || columns[col].align == TableAlign::Left;
        std::cout << ' ';
        if (left)
            std::cout << text << pad;
        else
            std::cout << pad << text;
        std::cout << " |";
    };

    printDivider();
    std::cout << '|';
    for (std::size_t i = 0; i < columns.size(); ++i)
        printCell(columns[i].header, i, true);
    std::cout << '\n';
    printDivider();
    for (const TableRow& row : rows) {
        std::cout << '|';
        for (std::size_t i = 0; i < row.size() && i < columns.size(); ++i)
            printCell(row[i], i, false);
        std::cout << '\n';
    }
    printDivider();
}

// ---- Declarative CLI Parser & Subcommand Runner -----------------------------

/// Thin typed wrapper around `QCommandLineParser` for declarative CLI options.
class CliParser {
   public:
    explicit CliParser(const QString& description)
        : helpOpt_({"h", "help"}, QStringLiteral("Show this help message")) {
        parser_.setApplicationDescription(description);
        parser_.addOption(helpOpt_);
    }

    void addFlag(const QStringList& names, const QString& desc, bool& target) {
        QCommandLineOption opt(names, desc);
        parser_.addOption(opt);
        handlers_.push_back([this, opt, &target](std::string&) {
            if (parser_.isSet(opt)) target = true;
            return true;
        });
    }

    template <typename Fn>
    void addValues(const QStringList& names, const QString& valName,
                   const QString& desc, Fn&& onValue) {
        QCommandLineOption opt(names, desc, valName);
        parser_.addOption(opt);
        handlers_.push_back([this, opt, fn = std::forward<Fn>(onValue)](
                                std::string& err) mutable {
            for (const QString& raw : parser_.values(opt))
                if (!fn(raw, err)) return false;
            return true;
        });
    }

    template <typename StrTarget>
    void addString(const QStringList& names, const QString& valName,
                   const QString& desc, StrTarget& target) {
        addValues(names, valName, desc,
                  [&target](const QString& raw, std::string&) {
                      target = raw;
                      return true;
                  });
    }

    void addInt(const QStringList& names, const QString& valName,
                const QString& desc, int& target,
                int minVal = std::numeric_limits<int>::min(),
                int maxVal = std::numeric_limits<int>::max()) {
        const std::string label = "--" + names.last().toStdString();
        addValues(
            names, valName, desc,
            [&target, minVal, maxVal, label](const QString& raw,
                                             std::string& err) {
                if (parseInt(raw, target, minVal, maxVal)) return true;
                err = maxVal < std::numeric_limits<int>::max()
                          ? label + " must be an integer in [" +
                                std::to_string(minVal) + ", " +
                                std::to_string(maxVal) + "]."
                      : minVal == 1
                          ? "Expected a positive integer for " + label + "."
                      : minVal == 0
                          ? "Expected a non-negative integer for " + label + "."
                          : "Expected an integer for " + label + ".";
                return false;
            });
    }

    void addUint64(const QStringList& names, const QString& valName,
                   const QString& desc, std::optional<std::uint64_t>& target) {
        const std::string label = "--" + names.last().toStdString();
        addValues(names, valName, desc,
                  [&target, label](const QString& raw, std::string& err) {
                      std::uint64_t v = 0;
                      if (!parseUint64(raw, v)) {
                          err = "Expected an unsigned 64-bit integer for " +
                                label + ".";
                          return false;
                      }
                      target = v;
                      return true;
                  });
    }

    void addDouble(const QStringList& names, const QString& valName,
                   const QString& desc, double& target, double minVal,
                   double maxVal) {
        const std::string label = "--" + names.last().toStdString();
        addValues(names, valName, desc,
                  [&target, minVal, maxVal, label](const QString& raw,
                                                   std::string& err) {
                      if (parseDouble(raw, target, minVal, maxVal)) return true;
                      err = label + " must be a number in [" +
                            formatFixed(minVal, 1) + ", " +
                            formatFixed(maxVal, 1) + "].";
                      return false;
                  });
    }

    void addPositional(const QString& name, const QString& desc,
                       const QString& syntax = {}) {
        parser_.addPositionalArgument(name, desc, syntax);
    }

    int usageError(const QString& cmdName, std::string_view message) const {
        std::cerr << "Error: " << message << '\n'
                  << helpText(cmdName).toStdString();
        return 1;
    }

    /// Returns 0 on `--help`, 1 on parse/validation error, -1 on success.
    int parse(const QStringList& args, QStringList* outPositional = nullptr) {
        const bool ok = parser_.parse(args);
        if (parser_.isSet(helpOpt_)) {
            std::cout << helpText(args[0]).toStdString();
            return 0;
        }
        if (!ok) return usageError(args[0], parser_.errorText().toStdString());

        const QStringList pos = parser_.positionalArguments();
        if (!outPositional && !pos.isEmpty()) {
            return usageError(
                args[0], "Unexpected argument: " + pos.first().toStdString());
        }
        if (outPositional) *outPositional = pos;

        std::string err;
        for (const auto& handler : handlers_) {
            if (!handler(err)) {
                std::cerr << "Error: " << err << '\n';
                return 1;
            }
        }
        return -1;
    }

   private:
    static bool parseInt(const QString& text, int& value, int minVal,
                         int maxVal) {
        if (text.isEmpty() || text != text.trimmed() || text.startsWith(u'+'))
            return false;
        bool ok = false;
        const int parsed = text.toInt(&ok, 10);
        if (!ok || parsed < minVal || parsed > maxVal) return false;
        value = parsed;
        return true;
    }

    static bool parseUint64(const QString& text, std::uint64_t& value) {
        const bool hex = text.startsWith(u"0x", Qt::CaseInsensitive);
        const QStringView digits =
            hex ? QStringView(text).mid(2) : QStringView(text);
        if (digits.isEmpty() || digits != digits.trimmed() ||
            digits.startsWith(u'+') || digits.startsWith(u'-')) {
            return false;
        }
        bool ok = false;
        const qulonglong parsed = digits.toULongLong(&ok, hex ? 16 : 10);
        if (!ok) return false;
        value = static_cast<std::uint64_t>(parsed);
        return true;
    }

    static bool parseDouble(const QString& text, double& value, double minVal,
                            double maxVal) {
        if (text.isEmpty() || text != text.trimmed()) return false;
        bool ok = false;
        const double parsed = QLocale::c().toDouble(text, &ok);
        if (!ok || !std::isfinite(parsed) || parsed < minVal || parsed > maxVal)
            return false;
        value = parsed;
        return true;
    }

    QString helpText(const QString& cmdName) const {
        QString text = parser_.helpText();
        const QString prefix = QStringLiteral("Usage: ") +
                               QCoreApplication::arguments().constFirst();
        if (text.startsWith(prefix)) {
            text.replace(0, prefix.size(), QStringLiteral("Usage: ") + cmdName);
        }
        return text;
    }

    QCommandLineParser parser_;
    QCommandLineOption helpOpt_;
    std::vector<std::function<bool(std::string&)>> handlers_;
};

struct CliSubcommand {
    std::string_view name;
    std::string_view description;
    int (*run)(const QStringList&);
};

inline int runSubcommandCli(int argc, char** argv, std::string_view toolName,
                            std::span<const CliSubcommand> commands) {
    std::ios::sync_with_stdio(false);
    std::cin.tie(nullptr);

    QCoreApplication app(argc, argv);
    const QStringList qargs = QCoreApplication::arguments();

    auto printUsage = [&](std::ostream& out) {
        out << "Usage: " << toolName << " <command> [options]\n\nCommands:\n";
        for (const CliSubcommand& sub : commands) {
            const std::size_t pad =
                sub.name.size() < 12 ? 12 - sub.name.size() : 1;
            out << "  " << sub.name << std::string(pad, ' ') << sub.description
                << '\n';
        }
        out << "\nGlobal options:\n"
            << "  -h, --help      Show this help message\n"
            << "  -V, --version   Show version information\n\n"
            << "Run '" << toolName
            << " <command> --help' for command options.\n";
    };

    if (qargs.size() < 2) {
        printUsage(std::cerr);
        return 1;
    }
    const QString& cmd = qargs[1];
    if (cmd == u"--help" || cmd == u"-h") {
        printUsage(std::cout);
        return 0;
    }
    if (cmd == u"--version" || cmd == u"-V") {
        std::cout << toolName << ' ' << APP_VERSION_STRING << '\n';
        return 0;
    }
    for (const CliSubcommand& sub : commands) {
        if (cmd != QLatin1StringView(sub.name)) continue;
        QStringList subArgs{QString::fromUtf8(toolName) + u' ' + cmd};
        subArgs.append(qargs.mid(2));
        return sub.run(subArgs);
    }

    std::cerr << "Unknown command: " << cmd.toStdString() << '\n';
    printUsage(std::cerr);
    return 1;
}

// ---- Batch Input & Validation Helpers ---------------------------------------

namespace detail {

inline bool collectInputFiles(const QStringList& inputs,
                              std::span<const std::string_view> allowedExts,
                              bool recursive, QStringList& outFiles,
                              std::string& errorMessage) {
    auto hasAllowedExt = [&](const QString& p) {
        return allowedExts.empty() ||
               std::ranges::find(allowedExts, lowerExt(p)) != allowedExts.end();
    };

    for (const QString& rawInput : inputs) {
        const QString path = cleanCliPath(rawInput);
        const QFileInfo fi(path);
        if (!fi.exists()) {
            errorMessage = "Path does not exist: " + rawInput.toStdString();
            return false;
        }
        if (fi.isFile()) {
            outFiles.push_back(path);
            continue;
        }
        if (!fi.isDir()) {
            errorMessage =
                "Path is not a file or directory: " + rawInput.toStdString();
            return false;
        }
        if (!fi.isReadable()) {
            errorMessage =
                "Failed to read directory: " + rawInput.toStdString();
            return false;
        }

        QStringList dirFiles;
        const auto flags = recursive ? QDirIterator::Subdirectories
                                     : QDirIterator::NoIteratorFlags;
        QDirIterator it(path, QDir::Files | QDir::NoSymLinks, flags);
        while (it.hasNext()) {
            const QString filePath = QDir::cleanPath(it.next());
            if (hasAllowedExt(filePath)) dirFiles.push_back(filePath);
        }
        std::ranges::sort(dirFiles);
        outFiles.append(dirFiles);
    }

    if (outFiles.isEmpty()) {
        errorMessage = "No matching input files found.";
        return false;
    }
    return true;
}

}  // namespace detail

/// Returns 0 on `--help`, 1 on arg error, 2 on I/O error, -1 to proceed.
inline int parseBatchInputs(
    const QStringList& args, std::span<const std::string_view> exts,
    const QString& description, std::string_view itemNoun,
    QStringList& outFiles, bool* outStrict = nullptr,
    const std::function<void(CliParser&)>& setupExtra = {}) {
    bool recursive = false;
    CliParser parser(description);
    if (setupExtra) setupExtra(parser);
    if (outStrict) {
        parser.addFlag({"strict"}, QStringLiteral("Treat warnings as failures"),
                       *outStrict);
    }
    parser.addFlag({"r", "recursive"},
                   QStringLiteral("Scan directories recursively"), recursive);
    parser.addPositional(QStringLiteral("path"),
                         QStringLiteral("Input %1 file(s) or directory(ies)")
                             .arg(QString::fromUtf8(itemNoun)),
                         QStringLiteral("<path...>"));

    QStringList inputs;
    if (const int rc = parser.parse(args, &inputs); rc >= 0) return rc;
    if (inputs.isEmpty()) {
        return parser.usageError(args[0],
                                 "At least one " + std::string(itemNoun) +
                                     " file or directory is required.");
    }
    std::string collectErr;
    if (!detail::collectInputFiles(inputs, exts, recursive, outFiles,
                                   collectErr)) {
        std::cerr << "Error: " << collectErr << '\n';
        return 2;
    }
    return -1;
}

struct BatchCheckReporter {
    int passed = 0, warned = 0, failed = 0;

    void report(const QString& file, const std::vector<std::string>& errors,
                const std::vector<std::string>& warnings = {},
                std::string_view suffix = {}) {
        const char* tag = !errors.empty()     ? (++failed, "[FAIL] ")
                          : !warnings.empty() ? (++warned, "[WARN] ")
                                              : (++passed, "[PASS] ");
        std::cout << tag << file.toStdString() << suffix << '\n';
        for (const std::string& e : errors)
            std::cout << "  error: " << e << '\n';
        for (const std::string& w : warnings)
            std::cout << "  warn:  " << w << '\n';
    }

    int finish(std::string_view verb, std::string_view noun, qsizetype total,
               bool strict) const {
        std::cout << '\n'
                  << verb << ' ' << total << ' ' << noun << "(s): " << passed
                  << " passed, " << warned << " with warnings, " << failed
                  << " failed.\n";
        return (failed > 0 || (strict && warned > 0)) ? 2 : 0;
    }
};

}  // namespace localgen_cli
