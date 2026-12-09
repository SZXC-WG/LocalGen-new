// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QColor>
#include <QDialog>
#include <QFont>
#include <QFrame>
#include <QLabel>
#include <QPalette>
#include <QPoint>
#include <QString>
#include <QVBoxLayout>

#include "darkWidgets.hpp"
#include "generalsButton.hpp"

/// Reusable frameless dark modal dialog with LocalGen's translucent panel,
/// teal accent bar, title header, and GeneralsButton footer helpers.
class DarkModalDialog : public QDialog {
   public:
    DarkModalDialog(QWidget* parent, const QString& title, int fixedWidth)
        : QDialog(parent) {
        setWindowTitle(title);
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setAttribute(Qt::WA_TranslucentBackground);

        auto* outerLayout = new QVBoxLayout(this);
        outerLayout->setContentsMargins(0, 0, 0, 0);

        panel_ = new dark_ui::SurfaceFrame(dark_ui::theme::kModalBg,
                                           dark_ui::theme::kBorderControl, 8.0,
                                           false, this);
        panel_->setObjectName("darkModalPanel");
        panel_->setFixedWidth(fixedWidth);
        QPalette panelPal = panel_->palette();
        panelPal.setColor(QPalette::WindowText, dark_ui::theme::kTextPrimary);
        panel_->setPalette(panelPal);

        bodyLayout_ = new QVBoxLayout(panel_);
        bodyLayout_->setContentsMargins(20, 16, 20, 18);
        bodyLayout_->setSpacing(12);

        auto* accentBar = new dark_ui::SurfaceFrame(dark_ui::theme::kTeal, {},
                                                    2.0, false, panel_);
        accentBar->setFixedHeight(4);
        bodyLayout_->addWidget(accentBar);

        bodyLayout_->addWidget(
            makeLabel(title, QFont("Quicksand", 14, QFont::Bold)));

        outerLayout->addWidget(panel_);
    }

    QFrame* panel() const noexcept { return panel_; }
    QVBoxLayout* bodyLayout() const noexcept { return bodyLayout_; }

    QLabel* makeLabel(const QString& text, const QFont& font,
                      const QColor& color = QColor(240, 244, 248)) {
        auto* label = new QLabel(text, panel_);
        label->setFont(font);
        dark_ui::setLabelColor(label, color);
        return label;
    }

    GeneralsButton* makeActionButton(const QString& text, int width = 120,
                                     int height = 38) {
        auto* btn = new GeneralsButton(panel_);
        btn->setText(text);
        btn->setFont(QFont("Quicksand", 10, QFont::Bold));
        btn->setFixedSize(width, height);
        return btn;
    }

    void centerOnParent(QWidget* parent) {
        adjustSize();
        if (parent == nullptr) return;
        move(parent->mapToGlobal(parent->rect().center()) -
             QPoint(width() / 2, height() / 2));
    }

   private:
    QFrame* panel_ = nullptr;
    QVBoxLayout* bodyLayout_ = nullptr;
};
