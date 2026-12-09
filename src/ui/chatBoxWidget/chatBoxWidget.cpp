// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "chatBoxWidget.h"

#include <QFont>
#include <QFontMetrics>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QRectF>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>

class ChatHistoryView : public QWidget {
   public:
    explicit ChatHistoryView(int capacity, QWidget* parent = nullptr)
        : QWidget(parent),
          capacity_(capacity),
          mentionFont_("Quicksand", 10, QFont::Bold),
          textFont_("Quicksand", 10, QFont::DemiBold),
          turnFont_("Quicksand", 9, QFont::DemiBold),
          lineHeight_(std::max(QFontMetrics(mentionFont_).height(),
                               QFontMetrics(textFont_).height()) +
                      3) {
        setFocusPolicy(Qt::NoFocus);
    }

    void appendMessage(const ChatMessageEntry& entry) {
        if (entry.segments.empty()) return;

        MessageRecord rec;
        rec.entry = entry;
        if (layoutWidth_ > 0) {
            layoutRecord(rec, layoutWidth_);
            totalHeight_ += rec.height;
        }
        messages_.push_back(std::move(rec));

        while (static_cast<int>(messages_.size()) > capacity_) {
            const int removedH = messages_.front().height;
            messages_.pop_front();
            if (layoutWidth_ > 0) {
                totalHeight_ = std::max(0, totalHeight_ - removedH);
                if (!pinnedToBottom_) {
                    scrollOffset_ = std::max(0, scrollOffset_ - removedH);
                }
            }
        }

        if (pinnedToBottom_) {
            scrollOffset_ = maxScroll();
        } else {
            scrollOffset_ = std::clamp(scrollOffset_, 0, maxScroll());
        }
        update();
    }

    void clearMessages() {
        if (messages_.empty()) return;
        messages_.clear();
        totalHeight_ = 0;
        scrollOffset_ = 0;
        pinnedToBottom_ = true;
        update();
    }

   protected:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        const int nextWidth = contentWidth();
        if (nextWidth != layoutWidth_) {
            relayoutAll(nextWidth);
        } else {
            scrollOffset_ = pinnedToBottom_
                                ? maxScroll()
                                : std::clamp(scrollOffset_, 0, maxScroll());
        }
    }

    void wheelEvent(QWheelEvent* event) override {
        const int limit = maxScroll();
        if (limit <= 0) {
            event->accept();
            return;
        }
        int deltaPx = event->pixelDelta().y();
        if (deltaPx == 0) {
            deltaPx = static_cast<int>(
                std::lround(event->angleDelta().y() * 36.0 / 120.0));
        }
        if (deltaPx != 0) {
            scrollOffset_ = std::clamp(scrollOffset_ - deltaPx, 0, limit);
            pinnedToBottom_ = (scrollOffset_ >= limit - 2);
            update();
        }
        event->accept();
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && maxScroll() > 0) {
            const QRectF track = scrollbarTrackRect();
            if (track.adjusted(-4, 0, 4, 0).contains(event->position())) {
                draggingBar_ = true;
                dragToY(event->position().y());
                event->accept();
                return;
            }
        }
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (draggingBar_) {
            dragToY(event->position().y());
            event->accept();
            return;
        }
        QWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && draggingBar_) {
            draggingBar_ = false;
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        const int nextWidth = contentWidth();
        if (nextWidth != layoutWidth_) relayoutAll(nextWidth);

        QPainter painter(this);
        painter.setRenderHint(QPainter::TextAntialiasing, true);

        const int viewH = height();
        const int viewTop = scrollOffset_;
        const int viewBottom = scrollOffset_ + viewH;

        int y = kPadTop;
        for (const MessageRecord& rec : messages_) {
            const int msgBottom = y + rec.height;
            if (msgBottom >= viewTop && y <= viewBottom) {
                const int drawBaseY = y - scrollOffset_;
                for (const PlacedToken& tok : rec.tokens) {
                    const int tx = kPadLeft + tok.x;
                    const int ty = drawBaseY + tok.y;
                    switch (tok.kind) {
                        case TokenKind::Mention: {
                            const int chipY =
                                ty + (lineHeight_ - kChipSize) / 2;
                            painter.fillRect(
                                QRect(tx, chipY, kChipSize, kChipSize),
                                tok.color);
                            painter.setFont(mentionFont_);
                            painter.setPen(QColor(240, 244, 248));
                            painter.drawText(
                                QRect(tx + kChipSize + kChipGap, ty,
                                      tok.width - kChipSize - kChipGap + 2,
                                      lineHeight_),
                                Qt::AlignVCenter | Qt::AlignLeft, tok.text);
                            break;
                        }
                        case TokenKind::Text:
                            painter.setFont(textFont_);
                            painter.setPen(QColor(240, 244, 248));
                            painter.drawText(
                                QRect(tx, ty, tok.width + 2, lineHeight_),
                                Qt::AlignVCenter | Qt::AlignLeft, tok.text);
                            break;
                        case TokenKind::Turn:
                            painter.setFont(turnFont_);
                            painter.setPen(QColor(184, 189, 196, 220));
                            painter.drawText(
                                QRect(tx, ty, tok.width + 2, lineHeight_),
                                Qt::AlignVCenter | Qt::AlignLeft, tok.text);
                            break;
                    }
                }
            }
            y = msgBottom;
            if (y > viewBottom) break;
        }

        // Slim overlay scrollbar when content overflows
        const int limit = maxScroll();
        if (limit > 0) {
            const QRectF track = scrollbarTrackRect();
            const qreal contentH =
                static_cast<qreal>(totalHeight_ + kPadTop + kPadBottom);
            const qreal thumbH = std::max<qreal>(
                20.0, track.height() * (height() / std::max(contentH, 1.0)));
            const qreal ratio =
                static_cast<qreal>(scrollOffset_) / static_cast<qreal>(limit);
            const qreal thumbY =
                track.top() + ratio * (track.height() - thumbH);

            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(Qt::NoPen);
            painter.setBrush(draggingBar_ ? QColor(240, 244, 248, 170)
                                          : QColor(240, 244, 248, 95));
            painter.drawRoundedRect(
                QRectF(track.left(), thumbY, track.width(), thumbH), 2.5, 2.5);
        }
    }

   private:
    enum class TokenKind : uint8_t { Mention, Text, Turn };

    struct PlacedToken {
        TokenKind kind = TokenKind::Text;
        QString text;
        QColor color;
        int x = 0;
        int y = 0;
        int width = 0;
    };

    struct MessageRecord {
        ChatMessageEntry entry;
        std::vector<PlacedToken> tokens;
        int height = 0;
    };

    int contentWidth() const noexcept {
        return std::max(40, width() - kPadLeft - kPadRight);
    }

    int maxScroll() const noexcept {
        return std::max(0, totalHeight_ + kPadTop + kPadBottom - height());
    }

    QRectF scrollbarTrackRect() const noexcept {
        return QRectF(width() - kScrollbarWidth - 3.0, 4.0, kScrollbarWidth,
                      std::max<qreal>(1.0, height() - 8.0));
    }

    void dragToY(qreal y) {
        const QRectF track = scrollbarTrackRect();
        const int limit = maxScroll();
        if (limit <= 0 || track.height() <= 0.0) return;
        const qreal ratio =
            std::clamp((y - track.top()) / track.height(), 0.0, 1.0);
        scrollOffset_ = static_cast<int>(std::lround(ratio * limit));
        pinnedToBottom_ = (scrollOffset_ >= limit - 2);
        update();
    }

    void relayoutAll(int maxWidth) {
        layoutWidth_ = maxWidth;
        totalHeight_ = 0;
        for (MessageRecord& rec : messages_) {
            layoutRecord(rec, maxWidth);
            totalHeight_ += rec.height;
        }
        scrollOffset_ = pinnedToBottom_
                            ? maxScroll()
                            : std::clamp(scrollOffset_, 0, maxScroll());
    }

    void layoutRecord(MessageRecord& rec, int maxWidth) const {
        rec.tokens.clear();
        const QFontMetrics mentionFm(mentionFont_);
        const QFontMetrics textFm(textFont_);
        const QFontMetrics turnFm(turnFont_);

        int curX = 0;
        int curLine = 0;

        auto placeToken = [&](TokenKind kind, const QString& text,
                              const QColor& color, int width) {
            if (curX > 0 && curX + kTokenGap + width > maxWidth) {
                ++curLine;
                curX = 0;
            } else if (curX > 0) {
                curX += kTokenGap;
            }
            rec.tokens.push_back(
                {kind, text, color, curX, curLine * lineHeight_, width});
            curX += width;
        };

        auto placeWrappedText = [&](const QString& text) {
            const QStringList words =
                text.simplified().split(' ', Qt::SkipEmptyParts);
            for (const QString& word : words) {
                const int w = textFm.horizontalAdvance(word);
                if (w <= maxWidth) {
                    placeToken(TokenKind::Text, word, {}, w);
                    continue;
                }
                // Character-level fallback for unspaced long words / CJK text
                int start = 0;
                while (start < word.size()) {
                    int end = start + 1;
                    int chunkW = textFm.horizontalAdvance(word.mid(start, 1));
                    while (end < word.size()) {
                        const int nextW = textFm.horizontalAdvance(
                            word.mid(start, end - start + 1));
                        if (nextW > maxWidth) break;
                        chunkW = nextW;
                        ++end;
                    }
                    placeToken(TokenKind::Text, word.mid(start, end - start),
                               {}, chunkW);
                    start = end;
                }
            }
        };

        for (const ChatMessageSegment& seg : rec.entry.segments) {
            if (seg.text.isEmpty()) continue;
            if (seg.isPlayerMention) {
                const int w = kChipSize + kChipGap +
                              mentionFm.horizontalAdvance(seg.text);
                placeToken(TokenKind::Mention, seg.text, seg.playerColor, w);
            } else {
                placeWrappedText(seg.text);
            }
        }

        if (!rec.entry.turnText.isEmpty()) {
            const int w = turnFm.horizontalAdvance(rec.entry.turnText);
            placeToken(TokenKind::Turn, rec.entry.turnText, {}, w);
        }

        rec.height =
            rec.tokens.empty() ? 0 : (curLine + 1) * lineHeight_ + kMessageGap;
    }

    static constexpr int kPadLeft = 10;
    static constexpr int kPadRight = 14;
    static constexpr int kPadTop = 6;
    static constexpr int kPadBottom = 6;
    static constexpr int kChipSize = 11;
    static constexpr int kChipGap = 6;
    static constexpr int kTokenGap = 6;
    static constexpr int kMessageGap = 4;
    static constexpr qreal kScrollbarWidth = 5.0;

    int capacity_;
    QFont mentionFont_;
    QFont textFont_;
    QFont turnFont_;
    int lineHeight_;

    std::deque<MessageRecord> messages_;
    int layoutWidth_ = 0;
    int totalHeight_ = 0;
    int scrollOffset_ = 0;
    bool pinnedToBottom_ = true;
    bool draggingBar_ = false;
};

ChatBoxWidget::ChatBoxWidget(QWidget* parent) : QFrame(parent) {
    setFocusPolicy(Qt::NoFocus);
    setFrameShape(QFrame::NoFrame);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);

    historyView = new ChatHistoryView(maxHistoryEntries, this);
    layout->addWidget(historyView, 1);

    inputLine = new QLineEdit(this);
    inputLine->setFixedHeight(42);
    inputLine->setFrame(false);
    inputLine->setFont(QFont("Quicksand", 9, QFont::Medium));
    inputLine->setTextMargins(12, 8, 12, 8);

    QPalette inputPalette = inputLine->palette();
    inputPalette.setColor(QPalette::Base, Qt::white);
    inputPalette.setColor(QPalette::Text, QColor(0, 128, 128));
    const QColor disabledColor(117, 117, 117);
    inputPalette.setColor(QPalette::PlaceholderText, disabledColor);
    inputPalette.setColor(QPalette::Disabled, QPalette::Base, Qt::white);
    inputPalette.setColor(QPalette::Disabled, QPalette::Text, disabledColor);
    inputPalette.setColor(QPalette::Disabled, QPalette::PlaceholderText,
                          disabledColor);
    inputLine->setPalette(inputPalette);

    inputLine->setPlaceholderText("Press [Enter] to chat.");
    connect(inputLine, &QLineEdit::returnPressed, this,
            &ChatBoxWidget::emitPendingMessage);
    layout->addWidget(inputLine);
}

void ChatBoxWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(0, 0, 0, 140));
    painter.setPen(QPen(QColor(255, 255, 255, 36), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5));
}

void ChatBoxWidget::appendMessage(const ChatMessageEntry& message) {
    historyView->appendMessage(message);
}

void ChatBoxWidget::clearMessages() { historyView->clearMessages(); }

void ChatBoxWidget::focusInput() {
    if (!inputLine->isEnabled()) return;
    inputLine->setFocus(Qt::ShortcutFocusReason);
}

void ChatBoxWidget::setInputEnabled(bool enabled) {
    inputLine->setVisible(enabled);
    inputLine->setEnabled(enabled);
    if (!enabled) inputLine->clear();
}

void ChatBoxWidget::emitPendingMessage() {
    const QString message = inputLine->text();
    if (!message.isEmpty()) {
        inputLine->clear();
        emit messageSubmitted(message);
    }
}
