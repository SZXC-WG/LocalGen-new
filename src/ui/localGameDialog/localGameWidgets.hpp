// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QSlider>
#include <QSpinBox>
#include <QSvgRenderer>
#include <QToolButton>
#include <algorithm>
#include <optional>

#include "../utils/darkWidgets.hpp"
#include "../utils/generalsButton.hpp"

namespace local_game_ui {

inline constexpr QColor kWarningColor(255, 171, 133);

inline QString trText(const char* text) {
    return QCoreApplication::translate("LocalGameDialog", text);
}

class Divider final : public dark_ui::SurfaceFrame {
   public:
    explicit Divider(QWidget* parent = nullptr)
        : SurfaceFrame(dark_ui::theme::kBorderSubtle, Qt::transparent, 0, false,
                       parent) {}
};

class Title final : public QLabel {
   public:
    explicit Title(QWidget* parent = nullptr) : QLabel(parent) {
        setFont(QFont("Quicksand", 13, QFont::Bold));
        setFixedHeight(std::max(32, fontMetrics().height()));
    }
};

class MapInfo final : public QLabel {
   public:
    explicit MapInfo(QWidget* parent = nullptr) : QLabel(parent) {
        setTextFormat(Qt::PlainText);
        setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        dark_ui::setLabelColor(this, dark_ui::theme::kTextMuted);
    }

    void setMessage(const QString& message, bool warning = false) {
        setWordWrap(warning);
        setSizePolicy(warning ? QSizePolicy::Preferred : QSizePolicy::Ignored,
                      QSizePolicy::Preferred);
        dark_ui::setLabelColor(
            this, warning ? kWarningColor : dark_ui::theme::kTextMuted);
        setText(message);
    }

   protected:
    bool event(QEvent* e) override {
        if (!wordWrap() && dark_ui::showElidedToolTip(this, e, text(), width()))
            return true;
        return QLabel::event(e);
    }

    void paintEvent(QPaintEvent* event) override {
        if (wordWrap()) return QLabel::paintEvent(event);
        QPainter p(this);
        p.setPen(palette().windowText().color());
        p.drawText(rect(), Qt::AlignLeft | Qt::AlignVCenter,
                   fontMetrics().elidedText(text(), Qt::ElideRight, width()));
    }
};

class ModeSwitch final : public dark_ui::SegmentedSwitch {
   public:
    explicit ModeSwitch(QWidget* parent = nullptr)
        : SegmentedSwitch(trText("Play"), trText("Spectate"), parent) {
        setAccessibleName(trText("Spectate a bot-only game"));
        setFont(QFont("Quicksand", 11, QFont::Bold));
        setFocusPolicy(Qt::StrongFocus);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    }

   protected:
    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Left || event->key() == Qt::Key_Right)
            setChecked(event->key() == Qt::Key_Right);
        else
            SegmentedSwitch::keyPressEvent(event);
    }
};

class Button final : public dark_ui::HudButton {
   public:
    explicit Button(QWidget* parent = nullptr) : HudButton({}, false, parent) {
        setFont(QFont("Quicksand", 10, QFont::Medium));
        setAutoDefault(false);
        setFocusPolicy(Qt::StrongFocus);
    }

   protected:
    void paintEvent(QPaintEvent* event) override {
        HudButton::paintEvent(event);
        if (!hasFocus() || !isEnabled()) return;
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        dark_ui::drawRoundedFrame(painter, rect(), Qt::NoBrush,
                                  isChecked() ? dark_ui::theme::kFocusBright
                                              : dark_ui::theme::kTealFocus,
                                  5.0, 1.5);
    }
};

inline QIcon diceIcon() {
    QPixmap pixmap(80, 80);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.scale(4, 4);
    painter.setPen(
        QPen(Qt::white, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    painter.drawRoundedRect(QRectF(2, 2, 16, 16), 3, 3);
    painter.setBrush(Qt::white);
    painter.setPen(Qt::NoPen);
    for (int i : {6, 10, 14}) painter.drawEllipse(QPointF(i, i), 1.4, 1.4);
    painter.end();
    return QIcon(pixmap);
}

class SeedEdit final : public dark_ui::DarkLineEdit {
   public:
    explicit SeedEdit(QWidget* parent = nullptr) : DarkLineEdit({}, parent) {
        setClearButtonEnabled(true);
    }

    void setInvalid(bool invalid) {
        if (invalid_ == invalid) return;
        invalid_ = invalid;
        update();
    }

    std::optional<quint64> seed() const {
        const auto input = text().trimmed();
        if (input.startsWith('+') || input.startsWith('-')) return std::nullopt;
        bool ok = false;
        const auto value = input.toULongLong(
            &ok, input.startsWith("0x", Qt::CaseInsensitive) ? 16 : 10);
        return ok ? std::optional(value) : std::nullopt;
    }

   protected:
    QColor borderColor() const override {
        return invalid_ && isEnabled() ? kWarningColor
                                       : DarkLineEdit::borderColor();
    }

   private:
    bool invalid_ = false;
};

class DensitySlider final : public QSlider {
   public:
    explicit DensitySlider(QWidget* parent = nullptr)
        : QSlider(Qt::Horizontal, parent) {
        setCursor(Qt::PointingHandCursor);
        setMinimumHeight(24);
    }

   protected:
    void paintEvent(QPaintEvent*) override {
        using namespace dark_ui::theme;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool enabled = isEnabled();
        const bool active = enabled && (hasFocus() || isSliderDown());
        const int y = height() / 2;
        const int end = width() - kInset;
        const int x =
            kInset + QStyle::sliderPositionFromValue(
                         minimum(), maximum(), sliderPosition(), end - kInset);
        auto drawTrack = [&](int to, const QColor& color) {
            p.setPen(QPen(color, 5, Qt::SolidLine, Qt::RoundCap));
            p.drawLine(kInset, y, to, y);
        };
        drawTrack(end, enabled ? kBorderControl : kBorderDisabled);
        drawTrack(x, enabled ? kTealBorder : kBorderDisabled);
        if (active) {
            p.setPen(Qt::NoPen);
            p.setBrush(QColor(0, 178, 178, 80));
            p.drawEllipse(QPoint(x, y), 10, 10);
        }
        p.setPen(QPen(!enabled ? kBorderDisabled
                      : active ? kTealBorder
                               : kTeal,
                      2));
        p.setBrush(enabled ? QColor(Qt::white) : kTextDisabled);
        p.drawEllipse(QPoint(x, y), 7, 7);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() != Qt::LeftButton) {
            event->ignore();
            return;
        }
        setSliderDown(true);
        mouseMoveEvent(event);
    }
    void mouseMoveEvent(QMouseEvent* event) override {
        if (isSliderDown())
            setSliderPosition(QStyle::sliderValueFromPosition(
                minimum(), maximum(), event->pos().x() - kInset,
                width() - 2 * kInset));
    }
    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton) setSliderDown(false);
    }

   private:
    static constexpr int kInset = 11;
};

class TileButton final : public QToolButton {
   public:
    explicit TileButton(QWidget* parent = nullptr) : QToolButton(parent) {
        setCheckable(true);
        setFocusPolicy(Qt::StrongFocus);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

    void setTile(const QString& name) {
        QPixmap tile(96, 96);
        tile.fill(Qt::transparent);
        QPainter painter(&tile);
        QSvgRenderer svg(QStringLiteral(":/images/svg/%1.svg").arg(name));
        svg.setAspectRatioMode(Qt::KeepAspectRatio);
        svg.render(&painter, QRectF(tile.rect()));
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(tile.rect(), Qt::white);
        painter.end();
        setIcon(QIcon(tile));
    }

    QSize sizeHint() const override {
        return {fontMetrics().horizontalAdvance(text()) + 18,
                fontMetrics().height() + 46};
    }
    QSize minimumSizeHint() const override {
        return {sizeHint().width(), fontMetrics().height() + 33};
    }

   protected:
    void paintEvent(QPaintEvent*) override {
        using namespace dark_ui::theme;
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        const bool enabled = isEnabled();
        const bool hover = enabled && underMouse();
        const bool checked = enabled && isChecked();
        const bool focused = enabled && hasFocus();
        const QColor border = !enabled             ? kBorderDisabled
                              : focused && checked ? kFocusBright
                              : focused            ? kTealFocus
                              : hover || checked   ? kTealBorder
                                                   : kBorderSubtle;
        const QColor fill = !enabled   ? kControlDisabled
                            : isDown() ? kTealPressed
                            : checked  ? (hover ? kTealHover : kTeal)
                            : hover    ? kControlHover
                                       : kControlFill;
        dark_ui::drawRoundedFrame(p, rect(), fill, border, 5.0,
                                  focused ? 1.5 : 1.0);
        const int h = fontMetrics().height();
        const int side = std::min(26, height() - h - 12);
        const int y = (height() - side - h - 4) / 2;
        if (!enabled) p.setOpacity(0.38);
        icon().paint(&p, QRect((width() - side) / 2, y, side, side),
                     Qt::AlignCenter, QIcon::Normal);
        p.setOpacity(1.0);
        p.setPen(enabled ? kTextPrimary : kTextDisabled);
        p.drawText(QRect(0, y + side + 4, width(), h), Qt::AlignCenter, text());
        if (checked)
            dark_ui::drawCheckmark(p, QRectF(width() - 20, 4, 16, 16),
                                   Qt::white);
    }
};

class StartButton final : public GeneralsButton {
   public:
    using GeneralsButton::GeneralsButton;

   protected:
    void keyPressEvent(QKeyEvent* event) override {
        if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
            click();
            return;
        }
        GeneralsButton::keyPressEvent(event);
    }

    void paintEvent(QPaintEvent* event) override {
        if (isEnabled()) {
            GeneralsButton::paintEvent(event);
            if (!hasFocus()) return;
            QPainter p(this);
            p.setPen(QPen(dark_ui::theme::kTealFocus, 2.0));
            p.drawRect(QRectF(1.0, 1.0, width() - 5.0, height() - 5.0));
            return;
        }
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        dark_ui::drawRoundedFrame(p, rect(), dark_ui::theme::kControlDisabled,
                                  dark_ui::theme::kBorderDisabled);
        p.setPen(dark_ui::theme::kTextDisabled);
        p.drawText(rect(), Qt::AlignCenter, text());
    }
};

class StepButton final : public QPushButton {
   public:
    static constexpr int kWidth = 30;

    explicit StepButton(bool increase, QWidget* parent)
        : QPushButton(parent), increase_(increase) {
        setAutoDefault(false);
        setAutoRepeat(true);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover);
        setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
    }

    QSize sizeHint() const override { return {kWidth, 22}; }
    QSize minimumSizeHint() const override { return sizeHint(); }

   protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        if (isEnabled() && (underMouse() || isDown())) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(isDown() ? dark_ui::theme::kTealPressed
                                      : dark_ui::theme::kTeal);
            painter.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 4, 4);
        }
        painter.translate(width() / 2.0, height() / 2.0);
        painter.setPen(QPen(isEnabled() ? dark_ui::theme::kTextPrimary
                                        : dark_ui::theme::kTextDisabled,
                            1.6, Qt::SolidLine, Qt::RoundCap));
        painter.drawLine(-4, 0, 4, 0);
        if (increase_) painter.drawLine(0, -4, 0, 4);
    }

   private:
    const bool increase_;
};

// Keep QSpinBox's native editor, range validation and keyboard handling.
class SpinBox final : public QSpinBox {
   public:
    explicit SpinBox(QWidget* parent = nullptr) : QSpinBox(parent) {
        setFrame(false);
        setButtonSymbols(NoButtons);
        setAlignment(Qt::AlignCenter);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        lineEdit()->setAutoFillBackground(false);
        lineEdit()->setTextMargins(StepButton::kWidth, 0, StepButton::kWidth,
                                   0);
        QPalette pal = palette();
        pal.setColor(QPalette::Base, Qt::transparent);
        pal.setColor(QPalette::Text, dark_ui::theme::kTextPrimary);
        pal.setColor(QPalette::Disabled, QPalette::Text,
                     dark_ui::theme::kTextDisabled);
        pal.setColor(QPalette::Highlight, dark_ui::theme::kTeal);
        pal.setColor(QPalette::HighlightedText, Qt::white);
        setPalette(pal);

        auto* row = new QHBoxLayout(this);
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(0);
        minus_ = new StepButton(false, this);
        plus_ = new StepButton(true, this);
        setStepLabels(trText("Decrease"), trText("Increase"));
        row->addWidget(minus_);
        row->addStretch();
        row->addWidget(plus_);
        connect(minus_, &QPushButton::clicked, this, &QSpinBox::stepDown);
        connect(plus_, &QPushButton::clicked, this, &QSpinBox::stepUp);
        connect(this, &QSpinBox::valueChanged, this, &SpinBox::updateButtons);
        updateButtons();
    }

    void setMinimum(int min) {
        QSpinBox::setMinimum(min);
        updateButtons();
    }
    void setMaximum(int max) {
        QSpinBox::setMaximum(max);
        updateButtons();
    }
    void setRange(int min, int max) {
        QSpinBox::setRange(min, max);
        updateButtons();
    }

    void setStepLabels(const QString& decrease, const QString& increase) {
        minus_->setAccessibleName(decrease);
        plus_->setAccessibleName(increase);
    }

    QSize sizeHint() const override {
        const auto metrics = fontMetrics();
        const int textWidth =
            metrics.horizontalAdvance(QString::number(maximum()) + suffix());
        return {2 * StepButton::kWidth + std::max(48, textWidth + 12),
                std::max(32, metrics.height() + 12)};
    }

    QSize minimumSizeHint() const override { return sizeHint(); }

   protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const bool focused = isEnabled() && hasFocus();
        dark_ui::drawRoundedFrame(painter, rect(),
                                  isEnabled()
                                      ? dark_ui::theme::kControlFill
                                      : dark_ui::theme::kControlDisabled,
                                  focused ? dark_ui::theme::kTealFocus
                                          : dark_ui::theme::kBorderControl,
                                  5.0, focused ? 1.5 : 1.0);
        painter.setPen(dark_ui::theme::kBorderSubtle);
        for (int x : {StepButton::kWidth, width() - StepButton::kWidth})
            painter.drawLine(x, 6, x, height() - 6);
    }

   private:
    void updateButtons() {
        minus_->setEnabled(value() > minimum());
        plus_->setEnabled(value() < maximum());
    }

    StepButton* minus_;
    StepButton* plus_;
};

}  // namespace local_game_ui
