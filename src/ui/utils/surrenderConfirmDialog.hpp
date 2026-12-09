// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QAbstractButton>
#include <QFont>
#include <QHBoxLayout>
#include <QLabel>

#include "darkModalDialog.hpp"

class SurrenderConfirmDialog : public DarkModalDialog {
   public:
    explicit SurrenderConfirmDialog(QWidget* parent = nullptr)
        : DarkModalDialog(parent, "Surrender?", 410) {
        setObjectName("surrenderConfirmDialog");

        auto* bodyLabel = makeLabel(
            "Are you sure you want to surrender? You will lose control of your "
            "armies and become a spectator.",
            QFont("Quicksand", 10, QFont::DemiBold),
            QColor(240, 244, 248, 204));
        bodyLabel->setObjectName("surrenderConfirmBody");
        bodyLabel->setWordWrap(true);
        bodyLayout()->addWidget(bodyLabel);

        auto* buttons = new QHBoxLayout();
        buttons->setContentsMargins(0, 4, 0, 0);
        buttons->setSpacing(12);
        buttons->addStretch(1);

        auto* surrenderButton = makeActionButton("Surrender", 138, 40);
        auto* keepPlayingButton = makeActionButton("Keep Playing", 138, 40);
        connect(surrenderButton, &QAbstractButton::clicked, this,
                &QDialog::accept);
        connect(keepPlayingButton, &QAbstractButton::clicked, this,
                &QDialog::reject);

        buttons->addWidget(surrenderButton);
        buttons->addWidget(keepPlayingButton);
        bodyLayout()->addLayout(buttons);

        centerOnParent(parent);
        keepPlayingButton->setFocus(Qt::OtherFocusReason);
    }
};
