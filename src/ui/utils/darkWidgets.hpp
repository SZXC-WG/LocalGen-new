// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QEnterEvent>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QHelpEvent>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QPolygonF>
#include <QPushButton>
#include <QRectF>
#include <QSize>
#include <QString>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QToolTip>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <utility>

/// Lightweight native QPainter/QPalette dark UI widgets with zero QSS overhead.
namespace dark_ui {

namespace theme {

inline constexpr QColor kPanelBg(18, 21, 26, 226);
inline constexpr QColor kModalBg(18, 21, 26, 240);
inline constexpr QColor kBarBg(20, 23, 28);
inline constexpr QColor kPopupBg(24, 28, 34);

inline constexpr QColor kControlFill(255, 255, 255, 16);
inline constexpr QColor kControlHover(255, 255, 255, 24);
inline constexpr QColor kControlDisabled(255, 255, 255, 6);

inline constexpr QColor kBorderSubtle(255, 255, 255, 38);
inline constexpr QColor kBorderControl(255, 255, 255, 48);
inline constexpr QColor kBorderDisabled(255, 255, 255, 18);

inline constexpr QColor kTeal(0, 128, 128);
inline constexpr QColor kTealHover(0, 152, 152);
inline constexpr QColor kTealPressed(0, 108, 108);
inline constexpr QColor kTealFocus(0, 168, 168);
inline constexpr QColor kTealBorder(0, 178, 178);
inline constexpr QColor kFocusBright(220, 250, 250);

inline constexpr QColor kTextPrimary(240, 244, 248);
inline constexpr QColor kTextMuted(240, 244, 248, 175);
inline constexpr QColor kTextDisabled(240, 244, 248, 96);

}  // namespace theme

inline void setLabelColor(QLabel* label, const QColor& color) {
    QPalette pal = label->palette();
    pal.setColor(QPalette::WindowText, color);
    label->setPalette(pal);
}

inline void drawRoundedFrame(QPainter& painter, const QRect& rect,
                             const QBrush& fill, const QColor& border,
                             qreal radius = 5.0, qreal borderWidth = 1.0) {
    const qreal inset = borderWidth * 0.5;
    painter.setPen(QPen(border, borderWidth));
    painter.setBrush(fill);
    painter.drawRoundedRect(QRectF(rect).adjusted(inset, inset, -inset, -inset),
                            radius, radius);
}

inline bool showElidedToolTip(QWidget* widget, QEvent* event,
                              const QString& text, int availableWidth) {
    if (event->type() != QEvent::ToolTip ||
        widget->fontMetrics().horizontalAdvance(text) <= availableWidth)
        return false;
    QToolTip::showText(static_cast<QHelpEvent*>(event)->globalPos(), text,
                       widget);
    return true;
}

/// Draw a crisp 3-point vector checkmark inside `box`.
inline void drawCheckmark(QPainter& painter, const QRectF& box,
                          const QColor& color, qreal penWidth = 1.8) {
    QPen checkPen(color, penWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter.setPen(checkPen);
    painter.setBrush(Qt::NoBrush);
    painter.drawPolyline(QPolygonF{
        {box.left() + box.width() * 0.22, box.top() + box.height() * 0.52},
        {box.left() + box.width() * 0.43, box.top() + box.height() * 0.73},
        {box.left() + box.width() * 0.78, box.top() + box.height() * 0.29}});
}

/// Single-widget turn counter badge with LocalGen's teal drop shadow.
class TurnBadge : public QWidget {
   public:
    explicit TurnBadge(QWidget* parent = nullptr) : QWidget(parent) {
        setFont(QFont("Quicksand", 12, QFont::Bold));
        setText(QStringLiteral("Turn 0"));
    }

    const QString& text() const noexcept { return text_; }

    void setText(const QString& text) {
        if (text_ == text) return;
        text_ = text;
        const QSize next = sizeHint();
        if (next != size()) resize(next);
        update();
    }

    QSize sizeHint() const override {
        const QFontMetrics fm(font());
        const int faceW = std::max(120, fm.horizontalAdvance(text_) + 32);
        const int faceH = fm.height() + 16;
        return QSize(faceW + kShadowOffset, faceH + kShadowOffset);
    }

    QSize minimumSizeHint() const override { return sizeHint(); }

   protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        const QRect face(0, 0, width() - kShadowOffset,
                         height() - kShadowOffset);
        painter.fillRect(face.translated(kShadowOffset, kShadowOffset),
                         theme::kTeal);
        painter.fillRect(face, Qt::white);
        painter.setFont(font());
        painter.setPen(Qt::black);
        painter.drawText(face, Qt::AlignCenter, text_);
    }

   private:
    static constexpr int kShadowOffset = 2;
    QString text_;
};

/// Native QPainter-rendered panel container (replaces QSS rounded/bordered
/// frames).
class SurfaceFrame : public QFrame {
   public:
    SurfaceFrame(QColor fill, QColor border = {}, qreal radius = 0.0,
                 bool topBorderOnly = false, QWidget* parent = nullptr)
        : QFrame(parent),
          fill_(fill),
          border_(border),
          radius_(radius),
          topBorderOnly_(topBorderOnly) {
        setFrameShape(QFrame::NoFrame);
        if (radius_ <= 0.0 && fill_.alpha() == 255) {
            setAttribute(Qt::WA_OpaquePaintEvent, true);
        }
    }

   protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        if (radius_ > 0.0) {
            painter.setRenderHint(QPainter::Antialiasing, true);
            const bool hasBorder = border_.alpha() > 0;
            const QRectF r = hasBorder
                                 ? QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5)
                                 : QRectF(rect());
            painter.setPen(hasBorder ? QPen(border_, 1.0) : Qt::NoPen);
            painter.setBrush(fill_);
            painter.drawRoundedRect(r, radius_, radius_);
            return;
        }
        painter.fillRect(rect(), fill_);
        if (border_.alpha() > 0) {
            if (topBorderOnly_) {
                painter.fillRect(0, 0, width(), 1, border_);
            } else {
                painter.setPen(QPen(border_, 1.0));
                painter.setBrush(Qt::NoBrush);
                painter.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5));
            }
        }
    }

   private:
    QColor fill_;
    QColor border_;
    qreal radius_ = 0.0;
    bool topBorderOnly_ = false;
};

/// Native QPainter-rendered dark/teal HUD button.
class HudButton : public QPushButton {
   public:
    explicit HudButton(const QString& text, bool primary = false,
                       QWidget* parent = nullptr)
        : QPushButton(text, parent), primary_(primary) {
        setFont(QFont("Quicksand", 9, QFont::Bold));
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::PointingHandCursor);
        setAttribute(Qt::WA_Hover, true);
    }

    QSize sizeHint() const override {
        const int padX = primary_ ? 12 : 10;
        const QFontMetrics fm(font());
        const bool hasText = !text().isEmpty();
        const bool hasIcon = !icon().isNull();
        const QSize iconSz = hasIcon ? iconSize() : QSize{};
        const int contentW = iconSz.width() + (hasIcon && hasText ? 6 : 0) +
                             (hasText ? fm.horizontalAdvance(text()) : 0);
        const int contentH =
            std::max(iconSz.height(), hasText ? fm.height() : 0);
        return QSize(contentW + padX * 2 + 2, contentH + 12)
            .grownBy(contentsMargins());
    }

    QSize minimumSizeHint() const override { return sizeHint(); }

   protected:
    void enterEvent(QEnterEvent* event) override {
        hovered_ = true;
        update();
        QPushButton::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override {
        hovered_ = false;
        update();
        QPushButton::leaveEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool enabled = isEnabled();
        const bool hover = enabled && hovered_;
        const bool down = enabled && isDown();
        const bool checked = enabled && isChecked();

        QColor bg;
        QColor border;
        QColor fg;
        if (!enabled) {
            bg = theme::kControlDisabled;
            border = theme::kBorderDisabled;
            fg = theme::kTextDisabled;
        } else if (primary_) {
            bg = down    ? theme::kTealPressed
                 : hover ? theme::kTealHover
                         : theme::kTeal;
            border = theme::kTealBorder;
            fg = Qt::white;
        } else {
            bg = (down || checked) ? theme::kTeal
                 : hover           ? QColor(0, 148, 148, 150)
                                   : theme::kControlFill;
            border = (checked || hover) ? theme::kTealBorder
                                        : QColor(255, 255, 255, 40);
            fg = theme::kTextPrimary;
        }

        drawRoundedFrame(painter, rect(), bg, border);

        const bool hasIcon = !icon().isNull();
        const bool hasText = !text().isEmpty();
        const QRect inner = contentsRect();
        const QSize sz = hasIcon ? iconSize() : QSize{};
        const int textW =
            hasText ? QFontMetrics(font()).horizontalAdvance(text()) : 0;
        const int gap = (hasIcon && hasText) ? 6 : 0;
        int x = inner.x() + (inner.width() - sz.width() - gap - textW) / 2;
        if (hasIcon) {
            icon().paint(
                &painter,
                QRect(x, inner.y() + (inner.height() - sz.height()) / 2,
                      sz.width(), sz.height()),
                Qt::AlignCenter, enabled ? QIcon::Normal : QIcon::Disabled);
            x += sz.width() + gap;
        }
        if (hasText) {
            painter.setPen(fg);
            painter.setFont(font());
            painter.drawText(
                hasIcon ? QRect(x, inner.y(), textW, inner.height()) : inner,
                hasIcon ? (Qt::AlignVCenter | Qt::AlignLeft) : Qt::AlignCenter,
                text());
        }
    }

   private:
    bool primary_ = false;
    bool hovered_ = false;
};

/// Native 2-option segmented toggle pill (unchecked = left, checked = right).
class SegmentedSwitch : public QAbstractButton {
   public:
    SegmentedSwitch(QString leftText, QString rightText,
                    QWidget* parent = nullptr)
        : QAbstractButton(parent),
          leftText_(std::move(leftText)),
          rightText_(std::move(rightText)) {
        setCheckable(true);
        setFocusPolicy(Qt::NoFocus);
        setCursor(Qt::PointingHandCursor);
        setMouseTracking(true);
        setFont(QFont("Quicksand", 9, QFont::Bold));
    }

    QSize sizeHint() const override {
        const QFontMetrics fm(font());
        const int halfW = std::max(fm.horizontalAdvance(leftText_),
                                   fm.horizontalAdvance(rightText_)) +
                          18;
        return QSize(halfW * 2 + 6, std::max(24, fm.height() + 8));
    }

    QSize minimumSizeHint() const override { return sizeHint(); }

   protected:
    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && isEnabled()) {
            const bool wantRight = event->position().x() >= width() * 0.5;
            if (wantRight != isChecked()) {
                setChecked(wantRight);
            }
            event->accept();
            return;
        }
        QAbstractButton::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        const int side = event->position().x() >= width() * 0.5 ? 1 : 0;
        if (side != hoveredSide_) {
            hoveredSide_ = side;
            update();
        }
        QAbstractButton::mouseMoveEvent(event);
    }

    void leaveEvent(QEvent* event) override {
        if (hoveredSide_ != -1) {
            hoveredSide_ = -1;
            update();
        }
        QAbstractButton::leaveEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool focused = isEnabled() && hasFocus();
        drawRoundedFrame(painter, rect(), theme::kControlFill,
                         focused ? theme::kTealFocus : theme::kBorderSubtle,
                         5.0, focused ? 1.5 : 1.0);

        const qreal inset = 2.5;
        const qreal halfW = (width() - inset * 2.0) * 0.5;
        const QRectF leftRect(inset, inset, halfW, height() - inset * 2.0);
        const QRectF rightRect(inset + halfW, inset, halfW,
                               height() - inset * 2.0);

        const bool rightActive = isChecked();
        const QRectF& activeRect = rightActive ? rightRect : leftRect;
        const QRectF& inactiveRect = rightActive ? leftRect : rightRect;
        const int inactiveSide = rightActive ? 0 : 1;

        if (isEnabled() && hoveredSide_ == inactiveSide) {
            painter.setPen(Qt::NoPen);
            painter.setBrush(theme::kControlHover);
            painter.drawRoundedRect(inactiveRect, 3.5, 3.5);
        }

        painter.setPen(QPen(theme::kTealBorder, 1.0));
        painter.setBrush(theme::kTeal);
        painter.drawRoundedRect(activeRect, 3.5, 3.5);

        painter.setFont(font());
        painter.setPen(rightActive ? theme::kTextMuted : QColor(Qt::white));
        painter.drawText(leftRect, Qt::AlignCenter, leftText_);
        painter.setPen(rightActive ? QColor(Qt::white) : theme::kTextMuted);
        painter.drawText(rightRect, Qt::AlignCenter, rightText_);
    }

   private:
    QString leftText_;
    QString rightText_;
    int hoveredSide_ = -1;
};

/// Dark item delegate used by DarkComboBox's dropdown list.
class DarkComboItemDelegate : public QStyledItemDelegate {
   public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        painter->save();
        const bool selected = (option.state & QStyle::State_Selected) != 0;
        const bool hovered = (option.state & QStyle::State_MouseOver) != 0;
        const QColor bg = selected  ? theme::kTeal
                          : hovered ? theme::kControlHover
                                    : theme::kPopupBg;
        painter->fillRect(option.rect, bg);
        painter->setFont(option.font);
        painter->setPen(selected ? QColor(Qt::white) : theme::kTextPrimary);
        painter->drawText(option.rect.adjusted(10, 0, -10, 0),
                          Qt::AlignVCenter | Qt::AlignLeft,
                          index.data(Qt::DisplayRole).toString());
        painter->restore();
    }

    QSize sizeHint(const QStyleOptionViewItem& option,
                   const QModelIndex& index) const override {
        QSize sz = QStyledItemDelegate::sizeHint(option, index);
        const int textW = option.fontMetrics.horizontalAdvance(
                              index.data(Qt::DisplayRole).toString()) +
                          24;
        sz.setWidth(std::max(sz.width(), textW));
        sz.setHeight(std::max(sz.height(), option.fontMetrics.height() + 10));
        return sz;
    }
};

/// Native QPainter-rendered dark combo box with vector chevron and dark popup.
class DarkComboBox : public QComboBox {
   public:
    explicit DarkComboBox(QWidget* parent = nullptr) : QComboBox(parent) {
        setAttribute(Qt::WA_Hover, true);
        setCursor(Qt::PointingHandCursor);
        setItemDelegate(new DarkComboItemDelegate(this));
        configurePopupAppearance();
    }

    QSize sizeHint() const override {
        QSize sz = QComboBox::sizeHint();
        sz.setHeight(std::max(sz.height(), fontMetrics().height() + 10));
        return sz;
    }

    void showPopup() override {
        popupVisible_ = true;
        configurePopupAppearance();
        update();
        QComboBox::showPopup();
        if (QWidget* popup = view() ? view()->window() : nullptr;
            popup != nullptr && popup != window()) {
            QPalette pal = popup->palette();
            pal.setColor(QPalette::Window, theme::kPopupBg);
            pal.setColor(QPalette::Base, theme::kPopupBg);
            pal.setColor(QPalette::Dark, theme::kBorderControl);
            pal.setColor(QPalette::Mid, theme::kBorderControl);
            pal.setColor(QPalette::WindowText, theme::kBorderControl);
            popup->setPalette(pal);
            popup->setAutoFillBackground(true);
        }
    }

    void hidePopup() override {
        popupVisible_ = false;
        QComboBox::hidePopup();
        update();
    }

   protected:
    bool event(QEvent* e) override {
        if (toolTip().isEmpty() &&
            showElidedToolTip(this, e, currentText(), width() - 31))
            return true;
        return QComboBox::event(e);
    }

    void enterEvent(QEnterEvent* event) override {
        hovered_ = true;
        update();
        QComboBox::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override {
        hovered_ = false;
        update();
        QComboBox::leaveEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool focused = isEnabled() && hasFocus();
        const bool active =
            isEnabled() && (hovered_ || popupVisible_ || focused);
        drawRoundedFrame(painter, rect(), QColor(255, 255, 255, 18),
                         active ? theme::kTealFocus : QColor(255, 255, 255, 42),
                         5.0, focused ? 1.5 : 1.0);

        painter.setFont(font());
        painter.setPen(isEnabled() ? theme::kTextPrimary
                                   : theme::kTextDisabled);
        const QRect textRect = rect().adjusted(9, 0, -22, 0);
        painter.drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft,
                         fontMetrics().elidedText(currentText(), Qt::ElideRight,
                                                  textRect.width()));

        const qreal cx = width() - 12.0;
        const qreal cy = height() * 0.5;
        QPen arrowPen(QColor(240, 244, 248, active ? 245 : 200), 1.6,
                      Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(arrowPen);
        painter.setBrush(Qt::NoBrush);
        painter.drawPolyline(QPolygonF{
            {cx - 3.6, cy - 1.8}, {cx, cy + 2.2}, {cx + 3.6, cy - 1.8}});
    }

   private:
    void configurePopupAppearance() {
        if (QAbstractItemView* v = view()) {
            v->setFrameShape(QFrame::Box);
            v->setAutoFillBackground(true);
            QPalette vp = v->palette();
            vp.setColor(QPalette::Base, theme::kPopupBg);
            vp.setColor(QPalette::Window, theme::kPopupBg);
            vp.setColor(QPalette::Text, theme::kTextPrimary);
            vp.setColor(QPalette::WindowText, theme::kBorderControl);
            vp.setColor(QPalette::Highlight, theme::kTeal);
            vp.setColor(QPalette::HighlightedText, Qt::white);
            v->setPalette(vp);
            if (QWidget* viewport = v->viewport()) {
                viewport->setAutoFillBackground(true);
                viewport->setPalette(vp);
            }
        }
    }

    bool hovered_ = false;
    bool popupVisible_ = false;
};

/// Native frameless dark line edit with rounded teal-focus frame.
class DarkLineEdit : public QLineEdit {
   public:
    explicit DarkLineEdit(const QString& text, QWidget* parent = nullptr)
        : QLineEdit(text, parent) {
        setFrame(false);
        setAutoFillBackground(false);
        setTextMargins(8, 5, 8, 5);
        QPalette pal = palette();
        pal.setColor(QPalette::Base, Qt::transparent);
        pal.setColor(QPalette::Text, theme::kTextPrimary);
        pal.setColor(QPalette::PlaceholderText, QColor(240, 244, 248, 120));
        pal.setColor(QPalette::Highlight, theme::kTeal);
        pal.setColor(QPalette::HighlightedText, Qt::white);
        setPalette(pal);
    }

    QSize sizeHint() const override {
        QSize sz = QLineEdit::sizeHint();
        sz.setHeight(std::max(sz.height(), fontMetrics().height() + 14));
        return sz;
    }

   protected:
    virtual QColor borderColor() const {
        if (!isEnabled()) return theme::kBorderDisabled;
        return hasFocus() ? theme::kTealFocus : theme::kBorderControl;
    }

    void paintEvent(QPaintEvent* event) override {
        {
            QPainter painter(this);
            painter.setRenderHint(QPainter::Antialiasing, true);
            const QColor border = borderColor();
            const bool emphasized =
                isEnabled() && (hasFocus() || border != theme::kBorderControl);
            drawRoundedFrame(
                painter, rect(),
                isEnabled() ? theme::kControlFill : theme::kControlDisabled,
                border, 5.0, emphasized ? 1.5 : 1.0);
        }
        QLineEdit::paintEvent(event);
    }
};

/// Native dark-theme checkbox with crisp vector checkmark.
class DarkCheckBox : public QCheckBox {
   public:
    explicit DarkCheckBox(QWidget* parent = nullptr)
        : DarkCheckBox({}, parent) {}

    explicit DarkCheckBox(const QString& text, QWidget* parent = nullptr)
        : QCheckBox(text, parent) {
        setAttribute(Qt::WA_Hover, true);
        setCursor(Qt::PointingHandCursor);
    }

    QSize sizeHint() const override {
        const QFontMetrics fm(font());
        return QSize(kBoxSize + kSpacing + fm.horizontalAdvance(text()) + 4,
                     std::max(kBoxSize, fm.height()) + 4);
    }

    QSize minimumSizeHint() const override { return sizeHint(); }

   protected:
    bool hitButton(const QPoint& pos) const override {
        return rect().contains(pos);
    }

    void enterEvent(QEnterEvent* event) override {
        hovered_ = true;
        update();
        QCheckBox::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override {
        hovered_ = false;
        update();
        QCheckBox::leaveEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing, true);

        const bool enabled = isEnabled();
        const bool checked = isChecked();
        const bool hover = enabled && hovered_;
        const bool focused = enabled && hasFocus();

        const qreal boxY = std::floor((height() - kBoxSize) * 0.5) + 0.5;
        const QRectF boxRect(0.5, boxY, kBoxSize, kBoxSize);

        QColor fill;
        QColor border;
        if (!enabled) {
            fill = theme::kControlDisabled;
            border = QColor(255, 255, 255, 36);
        } else if (checked) {
            fill = hover ? theme::kTealHover : theme::kTeal;
            border = focused ? theme::kFocusBright : theme::kTealBorder;
        } else {
            fill =
                (hover || focused) ? theme::kControlHover : theme::kControlFill;
            border = (hover || focused) ? theme::kTealFocus
                                        : QColor(255, 255, 255, 80);
        }

        painter.setPen(QPen(border, focused ? 1.5 : 1.0));
        painter.setBrush(fill);
        painter.drawRoundedRect(boxRect, 3.0, 3.0);

        if (checked) {
            drawCheckmark(painter, boxRect,
                          enabled ? QColor(Qt::white) : theme::kTextDisabled,
                          1.8);
        }

        painter.setFont(font());
        painter.setPen(enabled ? theme::kTextPrimary : theme::kTextDisabled);
        painter.drawText(QRect(kBoxSize + kSpacing, 0,
                               width() - kBoxSize - kSpacing, height()),
                         Qt::AlignVCenter | Qt::AlignLeft, text());
    }

   private:
    static constexpr int kBoxSize = 15;
    static constexpr int kSpacing = 8;
    bool hovered_ = false;
};

}  // namespace dark_ui
