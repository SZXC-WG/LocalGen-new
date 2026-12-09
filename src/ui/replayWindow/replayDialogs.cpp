// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "replayDialogs.h"

#include <QAbstractButton>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPalette>
#include <QStringList>
#include <QVBoxLayout>

#include "../utils/darkModalDialog.hpp"
#include "../utils/darkWidgets.hpp"
#include "../utils/gameDisplay.hpp"
#include "core/replayIO.hpp"

namespace replay_dialogs {
namespace {

QString formatModifierList(const Modifiers& mod) {
    QStringList enabled;
    for (const auto& desc : MODIFIER_DESCRIPTORS) {
        if (mod.*(desc.field)) enabled << QString::fromLatin1(desc.name);
    }
    return enabled.isEmpty() ? QStringLiteral("None") : enabled.join(", ");
}

QString playerKindLabel(ReplayPlayerKind kind) {
    switch (kind) {
        case ReplayPlayerKind::Human: return QStringLiteral("Human");
        case ReplayPlayerKind::Bot:   return QStringLiteral("Bot");
        default:                      return QString();
    }
}

QString playerName(const ReplayData& data, index_t id) {
    return id >= 0 && id < data.playerCount()
               ? QString::fromStdString(data.players[id].name)
               : QString("Player %1").arg(id);
}

}  // namespace

QString promptOpenReplayFile(QWidget* parent) {
    const QString replaysDir = defaultReplayDirectory();
    const QString startDir = QDir(replaysDir).exists()
                                 ? replaysDir
                                 : QCoreApplication::applicationDirPath();
    return QFileDialog::getOpenFileName(
        parent, QStringLiteral("Load Replay"), startDir,
        QStringLiteral("LocalGen Replay (*.lgr);;All Files (*)"));
}

QString promptSaveReplay(QWidget* parent, const ReplayData& replay,
                         ReplaySaveOptions defaultOptions) {
    const QString replaysDir = defaultReplayDirectory();
    QDir().mkpath(replaysDir);
    const QString defaultFile =
        QDir(replaysDir)
            .filePath(makeDefaultReplayFileName(replay.metadata.recordedAt));

    DarkModalDialog dialog(parent, "Save Replay (.lgr)", 480);
    QFrame* panel = dialog.panel();
    QVBoxLayout* layout = dialog.bodyLayout();

    auto* pathRow = new QHBoxLayout();
    pathRow->setSpacing(8);
    auto* pathEdit =
        new dark_ui::DarkLineEdit(QDir::toNativeSeparators(defaultFile), panel);
    pathEdit->setFont(QFont("Quicksand", 9, QFont::Medium));
    pathRow->addWidget(pathEdit, 1);

    QString browsedFilePath;
    auto* browseBtn = game_display::createHudButton("Browse...", panel);
    QObject::connect(browseBtn, &QPushButton::clicked, &dialog, [&] {
        QString startPath = pathEdit->text().trimmed();
        if (startPath.isEmpty()) startPath = defaultFile;
        QString picked = QFileDialog::getSaveFileName(
            &dialog, QStringLiteral("Select Replay File"), startPath,
            QStringLiteral("LocalGen Replay (*.lgr)"));
        if (picked.isEmpty()) return;
        if (!picked.endsWith(QStringLiteral(".lgr"), Qt::CaseInsensitive)) {
            picked += QStringLiteral(".lgr");
        }
        browsedFilePath = picked;
        pathEdit->setText(QDir::toNativeSeparators(picked));
    });
    pathRow->addWidget(browseBtn);
    layout->addLayout(pathRow);

    auto* optHeading = dialog.makeLabel(
        "Optional data (base moves are always saved):",
        QFont("Quicksand", 10, QFont::Bold), QColor(240, 244, 248, 190));
    layout->addWidget(optHeading);

    const bool canSaveChat = replay.hasChat();
    const bool canSaveQueues = replay.hasMoveQueues();
    const QString chatSuffix =
        !canSaveChat ? " (not recorded in this replay)"
        : replay.chatMessages.size() == 1
            ? " (1 message)"
            : QString(" (%1 messages)").arg(replay.chatMessages.size());

    auto makeOption = [&](const QString& label, bool enabled, bool checked) {
        auto* box = new dark_ui::DarkCheckBox(label, panel);
        box->setFont(QFont("Quicksand", 10, QFont::DemiBold));
        box->setEnabled(enabled);
        box->setChecked(enabled && checked);
        layout->addWidget(box);
        return box;
    };

    auto* chkChat = makeOption("Chat messages" + chatSuffix, canSaveChat,
                               defaultOptions.includeChat);
    auto* chkQueues =
        makeOption(QString("Player move queues") +
                       (canSaveQueues ? " (per-turn queued arrows)"
                                      : " (not recorded in this replay)"),
                   canSaveQueues, defaultOptions.includeMoveQueues);

    auto* buttons = new QHBoxLayout();
    buttons->setContentsMargins(0, 6, 0, 0);
    buttons->setSpacing(12);
    buttons->addStretch(1);

    auto* cancelBtn = dialog.makeActionButton("Cancel", 116, 38);
    auto* saveBtn = dialog.makeActionButton("Save", 116, 38);
    QObject::connect(cancelBtn, &QAbstractButton::clicked, &dialog,
                     &QDialog::reject);
    QObject::connect(saveBtn, &QAbstractButton::clicked, &dialog,
                     &QDialog::accept);
    buttons->addWidget(cancelBtn);
    buttons->addWidget(saveBtn);
    layout->addLayout(buttons);

    dialog.centerOnParent(parent);
    if (dialog.exec() != QDialog::Accepted) return {};

    QString filename = QDir::fromNativeSeparators(pathEdit->text().trimmed());
    if (filename.isEmpty()) return {};
    if (!filename.endsWith(QStringLiteral(".lgr"), Qt::CaseInsensitive)) {
        filename += QStringLiteral(".lgr");
    }

    const QFileInfo fi(filename);
    if (fi.exists() && QFileInfo(browsedFilePath).absoluteFilePath() !=
                           fi.absoluteFilePath()) {
        if (QMessageBox::question(
                parent, QStringLiteral("Overwrite Replay"),
                QString("File \"%1\" already exists. Overwrite it?")
                    .arg(fi.fileName()),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No) != QMessageBox::Yes) {
            return {};
        }
    }

    QDir().mkpath(fi.absolutePath());
    QString errMsg;
    if (!saveReplay(filename, replay, errMsg,
                    {chkChat->isChecked(), chkQueues->isChecked()})) {
        QMessageBox::critical(parent, QStringLiteral("Save Replay"), errMsg);
        return {};
    }
    return filename;
}

void showReplayInfoDialog(QWidget* parent, const ReplayData& data,
                          bool rulesVersionMismatch, bool stateHashMismatch) {
    const ReplayMetadata& meta = data.metadata;
    DarkModalDialog dialog(parent, "Replay Details", 440);
    QFrame* panel = dialog.panel();
    QVBoxLayout* layout = dialog.bodyLayout();

    auto* form = new QFormLayout();
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    form->setHorizontalSpacing(14);
    form->setVerticalSpacing(6);

    const QFont keyFont("Quicksand", 10, QFont::Bold);
    const QFont valFont("Quicksand", 10, QFont::Medium);
    const QColor keyColor(240, 244, 248, 175);
    auto addRow = [&](const QString& key, const QString& value) {
        auto* k = dialog.makeLabel(key, keyFont, keyColor);
        auto* v = dialog.makeLabel(value, valFont);
        v->setWordWrap(true);
        form->addRow(k, v);
    };

    QStringList included{"Moves"};
    if (data.hasChat()) included << "Chat";
    if (data.hasMoveQueues()) included << "Move Queues";
    addRow("Format", "LocalGen Replay (.lgr)");
    addRow("Included", included.join(", "));

    QString mapDesc = meta.mapTitle.trimmed().isEmpty()
                          ? QStringLiteral("Standard")
                          : meta.mapTitle.trimmed();
    mapDesc += QString(" (%1 x %2)")
                   .arg(data.initialBoard.getWidth())
                   .arg(data.initialBoard.getHeight());
    if (!meta.mapAuthor.trimmed().isEmpty()) {
        mapDesc += QString(" by %1").arg(meta.mapAuthor.trimmed());
    }
    addRow("Map", mapDesc);
    if (meta.recordedAt.isValid()) {
        addRow("Recorded",
               meta.recordedAt.toLocalTime().toString("yyyy-MM-dd HH:mm:ss"));
    }
    addRow("Length",
           QString("Turn %1 (%2 half-turns)")
               .arg(game_display::formatCompactTurn(data.totalHalfTurns()))
               .arg(data.totalHalfTurns()));
    addRow("Speed", QString("%1x").arg(meta.initialSpeed));
    addRow("Winner", meta.winner >= 0 && meta.winner < data.playerCount()
                         ? playerName(data, meta.winner)
                         : QStringLiteral("Unfinished / None"));
    addRow("Modifiers", formatModifierList(data.modifiers));
    if (!meta.appVersion.isEmpty()) addRow("Version", meta.appVersion);
    if (rulesVersionMismatch || stateHashMismatch) {
        QStringList warnings;
        if (rulesVersionMismatch) {
            warnings << QString("Recorded with rules v%1 (current: v%2).")
                            .arg(meta.rulesVersion)
                            .arg(REPLAY_RULES_VERSION);
        }
        if (stateHashMismatch) {
            warnings << QStringLiteral(
                "Final state checksum mismatch — playback may desync.");
        }
        auto* k = dialog.makeLabel("Warning", keyFont, QColor(255, 196, 86));
        auto* v = dialog.makeLabel(warnings.join(' '), valFont,
                                   QColor(255, 214, 128));
        v->setWordWrap(true);
        form->addRow(k, v);
    }
    layout->addLayout(form);

    layout->addWidget(dialog.makeLabel(
        QString("Players (%1)").arg(data.playerCount()), keyFont, keyColor));

    auto* playersGrid = new QGridLayout();
    playersGrid->setHorizontalSpacing(12);
    playersGrid->setVerticalSpacing(4);
    for (index_t i = 0; i < data.playerCount(); ++i) {
        auto* cell = new QHBoxLayout();
        cell->setSpacing(6);
        auto* chip = new QFrame(panel);
        chip->setFixedSize(11, 11);
        chip->setAutoFillBackground(true);
        QPalette chipPal = chip->palette();
        chipPal.setColor(QPalette::Window, game_display::playerColor(i));
        chip->setPalette(chipPal);
        cell->addWidget(chip);

        QString text = playerName(data, i);
        if (const QString kind = playerKindLabel(data.players[i].kind);
            !kind.isEmpty()) {
            text += QString(" (%1)").arg(kind);
        }
        cell->addWidget(dialog.makeLabel(text, valFont), 1);
        playersGrid->addLayout(cell, i / 2, i % 2);
    }
    layout->addLayout(playersGrid);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch(1);
    auto* closeBtn = dialog.makeActionButton("Close");
    QObject::connect(closeBtn, &QAbstractButton::clicked, &dialog,
                     &QDialog::accept);
    btnRow->addWidget(closeBtn);
    layout->addLayout(btnRow);

    dialog.centerOnParent(parent);
    dialog.exec();
}

}  // namespace replay_dialogs
