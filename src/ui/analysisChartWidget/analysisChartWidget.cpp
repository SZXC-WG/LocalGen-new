// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#include "analysisChartWidget.h"

#include <QAbstractButton>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QMouseEvent>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QPolygonF>
#include <QRectF>
#include <QResizeEvent>
#include <QVBoxLayout>
#include <QWidget>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

#include "../utils/darkWidgets.hpp"

namespace {

constexpr double kSmoothingAlpha = 0.65;

double niceTickStep(double range, int targetTicks) {
    if (range <= 0.0) return 1.0;
    const double rough = range / std::max(1, targetTicks);
    const double exp10 = std::pow(10.0, std::floor(std::log10(rough)));
    const double frac = rough / exp10;
    double nice = 1.0;
    if (frac <= 1.0)
        nice = 1.0;
    else if (frac <= 2.0)
        nice = 2.0;
    else if (frac <= 5.0)
        nice = 5.0;
    else
        nice = 10.0;
    return std::max(1.0, nice * exp10);
}

QString formatAxisValue(double value) {
    if (value >= 1e6) {
        const double m = value / 1e6;
        return std::abs(m - std::round(m)) < 1e-6
                   ? QString("%1M").arg(static_cast<long long>(std::llround(m)))
                   : QString("%1M").arg(m, 0, 'f', 1);
    }
    if (value >= 1e4) {
        const double k = value / 1e3;
        return std::abs(k - std::round(k)) < 1e-6
                   ? QString("%1k").arg(static_cast<long long>(std::llround(k)))
                   : QString("%1k").arg(k, 0, 'f', 1);
    }
    return QString::number(static_cast<long long>(std::llround(value)));
}

QString formatLogTick(int decade) {
    if (decade <= 0) return QStringLiteral("1");
    if (decade == 1) return QStringLiteral("10");
    if (decade == 2) return QStringLiteral("100");
    if (decade == 3) return QStringLiteral("1k");
    if (decade == 4) return QStringLiteral("10k");
    if (decade == 5) return QStringLiteral("100k");
    if (decade == 6) return QStringLiteral("1M");
    return QString("1e%1").arg(decade);
}

}  // namespace

class AnalysisChartCanvas : public QWidget {
   public:
    AnalysisChartCanvas(size_t playerCount,
                        const std::vector<QColor>& playerColors,
                        const std::vector<QString>& playerNames,
                        QWidget* parent = nullptr)
        : QWidget(parent),
          titleFont_("Quicksand", 10, QFont::Bold),
          axisTitleFont_("Quicksand", 9, QFont::DemiBold),
          tickFont_("Quicksand", 8, QFont::Medium) {
        setFocusPolicy(Qt::NoFocus);
        setMouseTracking(true);
        reset(playerCount, playerColors, playerNames);
    }

    void reset(size_t playerCount, const std::vector<QColor>& playerColors,
               const std::vector<QString>& playerNames) {
        series_.clear();
        series_.resize(playerCount);
        for (size_t i = 0; i < playerCount; ++i) {
            if (i < playerColors.size()) series_[i].color = playerColors[i];
            if (i < playerNames.size()) series_[i].name = playerNames[i];
        }
        sampleCount_ = 0;
        armyMax_ = 0;
        landMax_ = 0;
        currentStep_ = -1;
        hoverStep_ = -1;
        dragging_ = false;
        lastEmittedStep_ = -1;
        invalidateCache();
    }

    void setSeekCallback(std::function<void(int)> cb) {
        seekCallback_ = std::move(cb);
    }

    void setMode(bool showLand, bool useLog) {
        if (showLand_ == showLand && useLog_ == useLog) return;
        showLand_ = showLand;
        useLog_ = useLog;
        invalidateCache();
    }

    void updateAnalysis(const std::vector<RankItem>& rank) {
        for (const RankItem& item : rank) {
            const size_t player = static_cast<size_t>(item.player);
            if (player >= series_.size()) continue;
            appendSmoothedSample(series_[player],
                                 static_cast<double>(item.army),
                                 static_cast<double>(item.land));
            armyMax_ = std::max(armyMax_, item.army);
            landMax_ = std::max(landMax_, item.land);
        }
        ++sampleCount_;
        invalidateCache();
    }

    void loadHistory(const std::vector<std::vector<RankItem>>& history) {
        sampleCount_ = 0;
        armyMax_ = 0;
        landMax_ = 0;
        for (PlayerSeries& s : series_) {
            s.linearArmy.clear();
            s.linearLand.clear();
            s.log10Army.clear();
            s.log10Land.clear();
            s.linearArmy.reserve(history.size());
            s.linearLand.reserve(history.size());
            s.log10Army.reserve(history.size());
            s.log10Land.reserve(history.size());
        }
        for (const auto& rank : history) {
            for (const RankItem& item : rank) {
                const size_t player = static_cast<size_t>(item.player);
                if (player >= series_.size()) continue;
                appendSmoothedSample(series_[player],
                                     static_cast<double>(item.army),
                                     static_cast<double>(item.land));
                armyMax_ = std::max(armyMax_, item.army);
                landMax_ = std::max(landMax_, item.land);
            }
            ++sampleCount_;
        }
        invalidateCache();
    }

    void setCurrentStep(int step) {
        if (currentStep_ == step) return;
        currentStep_ = step;
        update();  // Blits cached static pixmap + 1 vertical cursor line
    }

    void setSeekEnabled(bool enabled) {
        if (seekEnabled_ == enabled) return;
        seekEnabled_ = enabled;
        hoverStep_ = -1;
        setCursor(enabled ? Qt::PointingHandCursor : Qt::ArrowCursor);
        update();
    }

   protected:
    void resizeEvent(QResizeEvent* event) override {
        QWidget::resizeEvent(event);
        invalidateCache();
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (seekEnabled_ && sampleCount_ > 1 &&
            event->button() == Qt::LeftButton &&
            plotRect_.contains(event->position())) {
            dragging_ = true;
            lastEmittedStep_ = -1;
            emitSeekForX(event->position().x());
            event->accept();
            return;
        }
        QWidget::mousePressEvent(event);
    }

    void mouseMoveEvent(QMouseEvent* event) override {
        if (dragging_) {
            emitSeekForX(event->position().x());
            event->accept();
            return;
        }
        if (seekEnabled_ && sampleCount_ > 1) {
            const int nextHover = plotRect_.contains(event->position())
                                      ? stepForX(event->position().x())
                                      : -1;
            if (nextHover != hoverStep_) {
                hoverStep_ = nextHover;
                update();
            }
        }
        QWidget::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        if (event->button() == Qt::LeftButton && dragging_) {
            dragging_ = false;
            lastEmittedStep_ = -1;
            event->accept();
            return;
        }
        QWidget::mouseReleaseEvent(event);
    }

    void leaveEvent(QEvent* event) override {
        if (hoverStep_ != -1) {
            hoverStep_ = -1;
            update();
        }
        QWidget::leaveEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        const qreal dpr = devicePixelRatioF();
        if (cacheDirty_ || staticCache_.isNull() ||
            cacheLogicalSize_ != size() || !qFuzzyCompare(cacheDpr_, dpr)) {
            rebuildStaticCache(dpr);
        }

        QPainter painter(this);
        painter.drawPixmap(0, 0, staticCache_);

        if (sampleCount_ <= 0 || plotRect_.width() <= 1.0) return;

        // Faint hover hairline when seeking is enabled
        if (seekEnabled_ && !dragging_ && hoverStep_ >= 0 &&
            hoverStep_ != currentStep_) {
            const qreal hx = xForStep(hoverStep_);
            painter.setPen(QPen(QColor(240, 244, 248, 72), 1.0));
            painter.drawLine(QPointF(hx, plotRect_.top()),
                             QPointF(hx, plotRect_.bottom()));
        }

        // Current replay step cursor line
        if (currentStep_ >= 0) {
            const int clamped =
                std::clamp(currentStep_, 0, std::max(0, sampleCount_ - 1));
            const qreal cx = xForStep(clamped);
            QPen cursorPen(QColor(240, 244, 248, 210), 1.5, Qt::DashLine);
            painter.setPen(cursorPen);
            painter.drawLine(QPointF(cx, plotRect_.top()),
                             QPointF(cx, plotRect_.bottom()));

            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(QPen(QColor(0, 128, 128), 1.4));
            painter.setBrush(Qt::white);
            painter.drawEllipse(QPointF(cx, plotRect_.top()), 3.2, 3.2);
        }
    }

   private:
    struct PlayerSeries {
        QColor color;
        QString name;
        std::vector<double> linearArmy;
        std::vector<double> linearLand;
        std::vector<double> log10Army;
        std::vector<double> log10Land;
    };

    static void appendSmoothedSample(PlayerSeries& s, double rawArmy,
                                     double rawLand) {
        auto pushLinear = [](std::vector<double>& hist, double raw) {
            if (hist.empty() || raw <= 0.0) {
                hist.push_back(raw);
            } else {
                const double prev = hist.back();
                hist.push_back(prev + kSmoothingAlpha * (raw - prev));
            }
        };
        auto pushLog10 = [](std::vector<double>& hist, double raw) {
            if (raw < 1.0) {
                hist.push_back(0.0);
                return;
            }
            const double rawLog = std::log10(raw);
            if (hist.empty()) {
                hist.push_back(rawLog);
            } else {
                const double prev = hist.back();
                hist.push_back(prev + kSmoothingAlpha * (rawLog - prev));
            }
        };

        pushLinear(s.linearArmy, rawArmy);
        pushLinear(s.linearLand, rawLand);
        pushLog10(s.log10Army, rawArmy);
        pushLog10(s.log10Land, rawLand);
    }

    static const std::vector<double>& seriesForMode(const PlayerSeries& s,
                                                    bool showLand,
                                                    bool useLog) noexcept {
        if (useLog) return showLand ? s.log10Land : s.log10Army;
        return showLand ? s.linearLand : s.linearArmy;
    }

    void invalidateCache() {
        cacheDirty_ = true;
        update();
    }

    qreal xForStep(int step) const noexcept {
        const double maxStep =
            static_cast<double>(std::max(1, sampleCount_ - 1));
        const double ratio =
            std::clamp(static_cast<double>(step) / maxStep, 0.0, 1.0);
        return plotRect_.left() + ratio * plotRect_.width();
    }

    int stepForX(qreal x) const noexcept {
        if (sampleCount_ <= 1 || plotRect_.width() <= 0.0) return 0;
        const double ratio =
            std::clamp((x - plotRect_.left()) / plotRect_.width(), 0.0, 1.0);
        return static_cast<int>(std::lround(ratio * (sampleCount_ - 1)));
    }

    void emitSeekForX(qreal x) {
        const int target = stepForX(x);
        if (target == lastEmittedStep_) return;
        lastEmittedStep_ = target;
        if (seekCallback_) seekCallback_(target);
    }

    void rebuildStaticCache(qreal dpr) {
        cacheDirty_ = false;
        cacheLogicalSize_ = size();
        cacheDpr_ = dpr;

        const int w = std::max(1, width());
        const int h = std::max(1, height());
        const int physW = std::max(1, static_cast<int>(std::ceil(w * dpr)));
        const int physH = std::max(1, static_cast<int>(std::ceil(h * dpr)));

        staticCache_ = QPixmap(physW, physH);
        staticCache_.setDevicePixelRatio(dpr);
        staticCache_.fill(Qt::transparent);

        QPainter painter(&staticCache_);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setRenderHint(QPainter::TextAntialiasing, true);

        const QColor fg(240, 244, 248);
        const QColor fgMuted(240, 244, 248, 190);
        const QColor majorGrid(240, 244, 248, 44);
        const QColor minorGrid(240, 244, 248, 18);
        const QColor axisPenColor(240, 244, 248, 140);

        // Compute Y scale ticks
        const double rawMax =
            static_cast<double>(showLand_ ? landMax_ : armyMax_);
        double yMin = 0.0;
        double yMax = 1.0;
        std::vector<std::pair<double, QString>> yTicks;
        std::vector<double> yMinorGridVals;

        if (useLog_) {
            yMin = 0.0;
            const int maxDecade = std::max(
                1, static_cast<int>(
                       std::ceil(std::log10(std::max(10.0, rawMax * 1.08)))));
            yMax = static_cast<double>(maxDecade);
            for (int d = 0; d <= maxDecade; ++d) {
                yTicks.emplace_back(static_cast<double>(d), formatLogTick(d));
                if (d < maxDecade && maxDecade <= 4) {
                    for (int m = 2; m <= 9; ++m) {
                        yMinorGridVals.push_back(d + std::log10(m));
                    }
                }
            }
        } else {
            const double padded =
                rawMax <= 1.0 ? 1.0 : rawMax + std::max(1.0, rawMax * 0.08);
            const double step = niceTickStep(padded, 5);
            yMax = std::max(1.0, std::ceil(padded / step) * step);
            for (double v = 0.0; v <= yMax + step * 0.001; v += step) {
                yTicks.emplace_back(v, formatAxisValue(v));
            }
        }

        // Dynamic left margin based on widest Y tick label
        const QFontMetrics tickFm(tickFont_);
        int maxYLabelW = 24;
        for (const auto& [val, lbl] : yTicks) {
            maxYLabelW = std::max(maxYLabelW, tickFm.horizontalAdvance(lbl));
        }

        const int topMargin = 24;
        const int leftMargin = maxYLabelW + 10;
        const int rightMargin = 12;
        const int bottomMargin = tickFm.height() + 20;
        plotRect_ = QRectF(leftMargin, topMargin,
                           std::max(1, w - leftMargin - rightMargin),
                           std::max(1, h - topMargin - bottomMargin));

        // Title
        painter.setFont(titleFont_);
        painter.setPen(fg);
        painter.drawText(
            QRectF(0, 0, w, topMargin - 2), Qt::AlignCenter,
            QString("%1 Trend (%2)")
                .arg(showLand_ ? "Land" : "Army", useLog_ ? "Log" : "Linear"));

        auto yToPx = [&](double val) -> qreal {
            const double ratio = std::clamp(
                (val - yMin) / std::max(1e-9, yMax - yMin), 0.0, 1.0);
            return plotRect_.bottom() - ratio * plotRect_.height();
        };

        // Minor horizontal grid lines (log scale)
        if (!yMinorGridVals.empty()) {
            painter.setPen(QPen(minorGrid, 1.0));
            for (double v : yMinorGridVals) {
                const qreal py = yToPx(v);
                painter.drawLine(QPointF(plotRect_.left(), py),
                                 QPointF(plotRect_.right(), py));
            }
        }

        // Major horizontal grid lines & Y tick labels
        painter.setFont(tickFont_);
        for (const auto& [val, lbl] : yTicks) {
            const qreal py = yToPx(val);
            painter.setPen(QPen(majorGrid, 1.0));
            painter.drawLine(QPointF(plotRect_.left(), py),
                             QPointF(plotRect_.right(), py));
            painter.setPen(fgMuted);
            painter.drawText(QRectF(0, py - tickFm.height() * 0.5,
                                    leftMargin - 6, tickFm.height()),
                             Qt::AlignRight | Qt::AlignVCenter, lbl);
        }

        // X grid lines & tick labels
        const int maxStep = std::max(1, sampleCount_ - 1);
        const double xStep = niceTickStep(static_cast<double>(maxStep), 5);
        for (double sx = 0.0; sx <= maxStep + 1e-6; sx += xStep) {
            const qreal px =
                plotRect_.left() + (sx / maxStep) * plotRect_.width();
            painter.setPen(QPen(majorGrid, 1.0));
            painter.drawLine(QPointF(px, plotRect_.top()),
                             QPointF(px, plotRect_.bottom()));
            painter.setPen(fgMuted);
            const QString lbl = formatAxisValue(sx);
            const qreal lblW =
                std::max<qreal>(24.0, tickFm.horizontalAdvance(lbl) + 6.0);
            painter.drawText(QRectF(px - lblW * 0.5, plotRect_.bottom() + 3,
                                    lblW, tickFm.height()),
                             Qt::AlignCenter, lbl);
        }

        // Axis border lines (L-shape)
        painter.setPen(QPen(axisPenColor, 1.2));
        painter.drawLine(plotRect_.topLeft(), plotRect_.bottomLeft());
        painter.drawLine(plotRect_.bottomLeft(), plotRect_.bottomRight());

        // Bottom X-axis title
        painter.setFont(axisTitleFont_);
        painter.setPen(fgMuted);
        painter.drawText(
            QRectF(plotRect_.left(), h - 16, plotRect_.width(), 15),
            Qt::AlignCenter, QStringLiteral("Step"));

        // Player trend curves (clipped to plotRect)
        if (sampleCount_ <= 0) return;

        painter.save();
        painter.setClipRect(plotRect_.adjusted(-1.0, -2.0, 1.0, 2.0));

        const int maxBuckets =
            std::max(1, static_cast<int>(std::ceil(plotRect_.width())));
        QPolygonF poly;
        poly.reserve(std::min(sampleCount_, maxBuckets * 2 + 2));

        for (const PlayerSeries& s : series_) {
            const std::vector<double>& vals =
                seriesForMode(s, showLand_, useLog_);
            const int n = static_cast<int>(vals.size());
            if (n <= 0) continue;

            if (n == 1) {
                painter.setPen(Qt::NoPen);
                painter.setBrush(s.color);
                painter.drawEllipse(QPointF(plotRect_.left(), yToPx(vals[0])),
                                    2.5, 2.5);
                continue;
            }

            poly.clear();
            const double invMaxStep = 1.0 / static_cast<double>(maxStep);
            if (n <= maxBuckets * 2) {
                for (int i = 0; i < n; ++i) {
                    const qreal px =
                        plotRect_.left() + (i * invMaxStep) * plotRect_.width();
                    poly.append(QPointF(px, yToPx(vals[i])));
                }
            } else {
                // Lossless min-max bucket decimation per horizontal pixel
                for (int b = 0; b < maxBuckets; ++b) {
                    const int i0 = static_cast<int>(
                        (static_cast<int64_t>(b) * n) / maxBuckets);
                    const int i1 = static_cast<int>(
                        (static_cast<int64_t>(b + 1) * n) / maxBuckets);
                    if (i0 >= i1) continue;
                    int minIdx = i0;
                    int maxIdx = i0;
                    for (int i = i0 + 1; i < i1; ++i) {
                        if (vals[i] < vals[minIdx]) minIdx = i;
                        if (vals[i] > vals[maxIdx]) maxIdx = i;
                    }
                    const int firstIdx = std::min(minIdx, maxIdx);
                    const int secondIdx = std::max(minIdx, maxIdx);
                    poly.append(
                        QPointF(plotRect_.left() +
                                    (firstIdx * invMaxStep) * plotRect_.width(),
                                yToPx(vals[firstIdx])));
                    if (secondIdx != firstIdx) {
                        poly.append(QPointF(
                            plotRect_.left() +
                                (secondIdx * invMaxStep) * plotRect_.width(),
                            yToPx(vals[secondIdx])));
                    }
                }
            }

            QPen pen(s.color, 2.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
            painter.setPen(pen);
            painter.setBrush(Qt::NoBrush);
            painter.drawPolyline(poly);
        }

        painter.restore();
    }

    QFont titleFont_;
    QFont axisTitleFont_;
    QFont tickFont_;

    std::vector<PlayerSeries> series_;
    std::function<void(int)> seekCallback_;
    QPixmap staticCache_;
    QSize cacheLogicalSize_;
    qreal cacheDpr_ = 1.0;
    QRectF plotRect_;
    bool cacheDirty_ = true;

    bool showLand_ = false;
    bool useLog_ = false;
    bool seekEnabled_ = false;
    bool dragging_ = false;
    int sampleCount_ = 0;
    int currentStep_ = -1;
    int hoverStep_ = -1;
    int lastEmittedStep_ = -1;
    army_t armyMax_ = 0;
    int landMax_ = 0;
};

AnalysisChartWidget::AnalysisChartWidget(
    QWidget* parent, size_t playerCount,
    const std::vector<QColor>& playerColors,
    const std::vector<QString>& playerNames)
    : QFrame(parent) {
    setFocusPolicy(Qt::NoFocus);
    setFrameShape(QFrame::NoFrame);

    auto* mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(10, 8, 10, 8);
    mainLayout->setSpacing(6);

    auto* controlsLayout = new QHBoxLayout();
    controlsLayout->setContentsMargins(0, 0, 0, 0);

    metricSwitch = new dark_ui::SegmentedSwitch("Army", "Land", this);
    metricSwitch->setAccessibleName("Chart metric: Army or Land");
    controlsLayout->addWidget(metricSwitch);

    controlsLayout->addStretch(1);

    scaleSwitch = new dark_ui::SegmentedSwitch("Linear", "Log", this);
    scaleSwitch->setAccessibleName("Chart scale: Linear or Log");
    controlsLayout->addWidget(scaleSwitch);

    mainLayout->addLayout(controlsLayout);

    canvas =
        new AnalysisChartCanvas(playerCount, playerColors, playerNames, this);
    canvas->setSeekCallback([this](int step) { emit stepSeekRequested(step); });
    mainLayout->addWidget(canvas, 1);

    auto syncMode = [this] {
        canvas->setMode(metricSwitch->isChecked(), scaleSwitch->isChecked());
    };
    connect(metricSwitch, &QAbstractButton::toggled, this, syncMode);
    connect(scaleSwitch, &QAbstractButton::toggled, this, syncMode);
}

void AnalysisChartWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.fillRect(rect(), QColor(18, 21, 26, 232));
    painter.setPen(QPen(QColor(255, 255, 255, 36), 1.0));
    painter.setBrush(Qt::NoBrush);
    painter.drawRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5));
}

void AnalysisChartWidget::reset(size_t playerCount,
                                const std::vector<QColor>& playerColors,
                                const std::vector<QString>& playerNames) {
    canvas->reset(playerCount, playerColors, playerNames);
}

void AnalysisChartWidget::updateAnalysis(const std::vector<RankItem>& rank) {
    canvas->updateAnalysis(rank);
}

void AnalysisChartWidget::loadHistory(
    const std::vector<std::vector<RankItem>>& history) {
    canvas->loadHistory(history);
}

void AnalysisChartWidget::setCurrentStep(int step) {
    canvas->setCurrentStep(step);
}

void AnalysisChartWidget::setSeekEnabled(bool enabled) {
    canvas->setSeekEnabled(enabled);
}
