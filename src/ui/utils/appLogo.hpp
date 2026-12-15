// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QPainter>
#include <QSvgRenderer>
#include <QWidget>

class AppLogo final : public QWidget {
   public:
    explicit AppLogo(QWidget* parent = nullptr) : QWidget(parent) {
        renderer_.setAspectRatioMode(Qt::KeepAspectRatio);
    }

   protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        renderer_.render(&painter, QRectF(rect()));
    }

   private:
    QSvgRenderer renderer_{QStringLiteral(":/images/icons/icon.svg")};
};
