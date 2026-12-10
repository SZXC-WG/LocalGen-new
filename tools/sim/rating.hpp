// Copyright (C) 2026 SZXC Work Group
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

/**
 * @file rating.hpp
 *
 * Statistical rating and confidence-interval estimators for `localgen-sim`.
 * Pure STL header (no Qt or game-engine dependencies).
 */

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numeric>
#include <optional>
#include <span>
#include <vector>

namespace localgen_sim {

constexpr double kConfidenceZ95 = 1.959963984540054;
constexpr double kEloScale = 400.0 / 2.30258509299404568402;  // 400 / ln(10)
// Weakly-informative Gaussian prior (~434 Elo SD) preventing separation blowup.
constexpr double kPlPriorSd = 2.5;
constexpr int kPairedMinClustersForT = 8;

struct ConfidenceInterval {
    double lowerBound = 0.0, upperBound = 0.0;
};

struct SkillRating {
    double elo = 0.0;              // Zero-centered relative Elo
    std::optional<double> ciHalf;  // 95% CI half-width in Elo (if available)
};

struct RankedOutcomeView {
    std::span<const std::size_t> order;  // 0 = 1st place, ..., k-1 = last place
    int clusterId = 0;  // Independent variance unit (game or paired block)
};

namespace detail {

/// Two-sided 95% Student-t critical value (exact for df <= 6; Cornish-Fisher
/// expansion accurate to <2e-4 for df >= 7).
constexpr double studentTCrit95(int df) noexcept {
    constexpr double kSmallDf[] = {
        kConfidenceZ95,    12.706204736432095, 4.302652729911275,
        3.182446305284263, 2.776445105197799,  2.570581836614739,
        2.446911848791681,
    };
    if (df <= 0) return kConfidenceZ95;
    if (df <= 6) return kSmallDf[df];
    constexpr double z = kConfidenceZ95;
    constexpr double z3 = z * z * z;
    constexpr double z5 = z3 * z * z;
    constexpr double z7 = z5 * z * z;
    const double v = static_cast<double>(df);
    const double v2 = v * v;
    const double v3 = v2 * v;
    return z + (z3 + z) / (4.0 * v) +
           (5.0 * z5 + 16.0 * z3 + 3.0 * z) / (96.0 * v2) +
           (3.0 * z7 + 19.0 * z5 + 17.0 * z3 - 15.0 * z) / (384.0 * v3);
}

inline ConfidenceInterval wilsonInterval(double p, double effectiveN,
                                         double z = kConfidenceZ95) noexcept {
    if (!(effectiveN > 0.0)) return {};
    const double z2 = z * z;
    const double denom = 1.0 + z2 / effectiveN;
    const double center = (p + z2 / (2.0 * effectiveN)) / denom;
    const double margin =
        z * std::sqrt((p * (1.0 - p) + z2 / (4.0 * effectiveN)) / effectiveN) /
        denom;
    return {std::clamp(center - margin, 0.0, 1.0),
            std::clamp(center + margin, 0.0, 1.0)};
}

inline void centerZeroSum(std::vector<double>& v) noexcept {
    if (v.empty()) return;
    const double mean = std::accumulate(v.begin(), v.end(), 0.0) /
                        static_cast<double>(v.size());
    for (double& x : v) x -= mean;
}

/// Lower-triangular Cholesky factor `L` (`L * L^T = A`) for small SPD matrices.
struct Cholesky {
    std::size_t n = 0;
    std::vector<double> l;

    bool factorize(std::size_t dim, const std::vector<double>& a) {
        n = dim;
        l.assign(n * n, 0.0);
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j <= i; ++j) {
                double sum = a[i * n + j];
                for (std::size_t p = 0; p < j; ++p)
                    sum -= l[i * n + p] * l[j * n + p];
                if (i == j) {
                    if (!(sum > 1e-15)) return false;
                    l[i * n + j] = std::sqrt(sum);
                } else {
                    l[i * n + j] = sum / l[j * n + j];
                }
            }
        }
        return true;
    }

    std::vector<double> solve(std::span<const double> rhs) const {
        std::vector<double> y(n), x(n);
        for (std::size_t i = 0; i < n; ++i) {
            double sum = rhs[i];
            for (std::size_t p = 0; p < i; ++p) sum -= l[i * n + p] * y[p];
            y[i] = sum / l[i * n + i];
        }
        for (std::size_t i = n; i-- > 0;) {
            double sum = y[i];
            for (std::size_t p = i + 1; p < n; ++p) sum -= l[p * n + i] * x[p];
            x[i] = sum / l[i * n + i];
        }
        return x;
    }

    std::vector<double> inverse() const {
        std::vector<double> inv(n * n, 0.0), unit(n, 0.0);
        for (std::size_t col = 0; col < n; ++col) {
            unit[col] = 1.0;
            const std::vector<double> x = solve(unit);
            unit[col] = 0.0;
            for (std::size_t row = 0; row < n; ++row)
                inv[row * n + col] = x[row];
        }
        return inv;
    }
};

/// Diagonal of `P * M * P` (`P = I - (1/k) 1 1^T`) for symmetric k x k `m`.
inline std::vector<double> projectedDiag(std::size_t k,
                                         const std::vector<double>& m) {
    const double invK = 1.0 / static_cast<double>(k);
    std::vector<double> rowMean(k, 0.0);
    double grandMean = 0.0;
    for (std::size_t i = 0; i < k; ++i) {
        for (std::size_t j = 0; j < k; ++j) rowMean[i] += m[i * k + j];
        rowMean[i] *= invK;
        grandMean += rowMean[i];
    }
    grandMean *= invK;

    std::vector<double> diag(k, 0.0);
    for (std::size_t i = 0; i < k; ++i) {
        const double v = m[i * k + i] - 2.0 * rowMean[i] + grandMean;
        diag[i] = v > 1e-15 ? v : 0.0;
    }
    return diag;
}

struct PlScratch {
    std::vector<double> exps, suffix, prefA, prefB;
    explicit PlScratch(std::size_t k)
        : exps(k), suffix(k), prefA(k), prefB(k) {}
};

/// Accumulate weighted Forward (`reverse == false`) or Reverse (`reverse ==
/// true`) Plackett-Luce log-likelihood, gradient, and negative Hessian in
/// O(k^2) time using prefix sums over choice-set denominators.
inline void addPlDirection(std::span<const std::size_t> ord,
                           const std::vector<double>& theta, bool reverse,
                           double weight, double* llOut,
                           std::vector<double>* gradOut,
                           std::vector<double>* hessOut, PlScratch& ws) {
    const std::size_t k = theta.size();
    auto idxAt = [&](std::size_t pos) noexcept {
        return reverse ? ord[k - 1 - pos] : ord[pos];
    };
    const double sign = reverse ? -1.0 : 1.0;

    double maxT = sign * theta[idxAt(0)];
    for (std::size_t i = 1; i < k; ++i)
        maxT = std::max(maxT, sign * theta[idxAt(i)]);
    for (std::size_t i = 0; i < k; ++i)
        ws.exps[i] = std::exp(sign * theta[idxAt(i)] - maxT);

    double suf = 0.0;
    for (std::size_t i = k; i-- > 0;) ws.suffix[i] = (suf += ws.exps[i]);

    if (llOut) {
        for (std::size_t r = 0; r + 1 < k; ++r) {
            const double logit = sign * theta[idxAt(r)] - maxT;
            *llOut += weight * (logit - std::log(ws.suffix[r]));
        }
    }
    if (!gradOut && !hessOut) return;

    double sumA = 0.0, sumB = 0.0;
    for (std::size_t i = 0; i < k; ++i) {
        if (i + 1 < k) {
            const double invS = 1.0 / ws.suffix[i];
            sumA += invS;
            sumB += invS * invS;
        }
        ws.prefA[i] = sumA;
        ws.prefB[i] = sumB;
    }

    for (std::size_t i = 0; i < k; ++i) {
        const std::size_t pi = idxAt(i);
        const double ei = ws.exps[i];
        if (gradOut) {
            const double g = (i + 1 < k ? 1.0 : 0.0) - ei * ws.prefA[i];
            (*gradOut)[pi] += weight * sign * g;
        }
        if (hessOut) {
            (*hessOut)[pi * k + pi] +=
                weight * (ei * ws.prefA[i] - ei * ei * ws.prefB[i]);
            for (std::size_t j = i + 1; j < k; ++j) {
                const std::size_t pj = idxAt(j);
                const double off = -weight * ei * ws.exps[j] * ws.prefB[i];
                (*hessOut)[pi * k + pj] += off;
                (*hessOut)[pj * k + pi] += off;
            }
        }
    }
}

inline void addSymmetricPl(std::span<const std::size_t> ord,
                           const std::vector<double>& theta, double* llOut,
                           std::vector<double>* gradOut,
                           std::vector<double>* hessOut, PlScratch& ws) {
    addPlDirection(ord, theta, false, 0.5, llOut, gradOut, hessOut, ws);
    addPlDirection(ord, theta, true, 0.5, llOut, gradOut, hessOut, ws);
}

inline double evalMapObjective(std::span<const RankedOutcomeView> games,
                               const std::vector<double>& theta,
                               std::vector<double>* gradOut,
                               std::vector<double>* hessOut, PlScratch& ws) {
    constexpr double invPriorVar = 1.0 / (kPlPriorSd * kPlPriorSd);
    const std::size_t k = theta.size();
    double ll = 0.0;
    if (gradOut) gradOut->assign(k, 0.0);
    if (hessOut) hessOut->assign(k * k, 0.0);

    for (const RankedOutcomeView& g : games)
        addSymmetricPl(g.order, theta, &ll, gradOut, hessOut, ws);
    for (std::size_t i = 0; i < k; ++i) {
        ll -= 0.5 * invPriorVar * theta[i] * theta[i];
        if (gradOut) (*gradOut)[i] -= invPriorVar * theta[i];
        if (hessOut) (*hessOut)[i * k + i] += invPriorVar;
    }
    return ll;
}

/// Compute diagonal of cluster-level Huber-White sandwich variance
/// `diag(P H^{-1} J H^{-1} P)` directly from centered cluster influence
/// vectors `u_b = P H^{-1} (g_b - g_bar)`.
inline std::vector<double> clusterSandwichVariance(
    std::span<const RankedOutcomeView> games, const std::vector<double>& theta,
    const Cholesky& chol, const std::vector<double>& fallbackVar, PlScratch& ws,
    int& outClusterCount) {
    const std::size_t k = theta.size();
    int maxCluster = 0;
    for (const RankedOutcomeView& g : games)
        maxCluster = std::max(maxCluster, g.clusterId);

    const std::size_t bucketCount = static_cast<std::size_t>(maxCluster) + 1;
    std::vector<std::vector<double>> grads(bucketCount,
                                           std::vector<double>(k, 0.0));
    std::vector<int> counts(bucketCount, 0);
    for (const RankedOutcomeView& g : games) {
        const std::size_t c = static_cast<std::size_t>(g.clusterId);
        ++counts[c];
        addSymmetricPl(g.order, theta, nullptr, &grads[c], nullptr, ws);
    }

    // Compact to active clusters once so downstream loops stay branchless.
    std::size_t active = 0;
    for (std::size_t c = 0; c < bucketCount; ++c) {
        if (counts[c] == 0) continue;
        if (active != c) grads[active] = std::move(grads[c]);
        ++active;
    }
    grads.resize(active);
    outClusterCount = static_cast<int>(active);
    if (active <= 1) return fallbackVar;

    std::vector<double> gMean(k, 0.0);
    for (const auto& g : grads) {
        for (std::size_t i = 0; i < k; ++i) gMean[i] += g[i];
    }
    const double invB = 1.0 / static_cast<double>(active);
    for (double& v : gMean) v *= invB;

    const double scale =
        static_cast<double>(active) / static_cast<double>(active - 1);
    std::vector<double> diff(k), varSand(k, 0.0);
    for (const auto& g : grads) {
        for (std::size_t i = 0; i < k; ++i) diff[i] = g[i] - gMean[i];
        std::vector<double> influence = chol.solve(diff);
        centerZeroSum(influence);
        for (std::size_t i = 0; i < k; ++i)
            varSand[i] += scale * influence[i] * influence[i];
    }
    return varSand;
}

}  // namespace detail

inline ConfidenceInterval calculateWilsonCI(int wins, int totalGames) noexcept {
    if (totalGames <= 0) return {};
    const double n = static_cast<double>(totalGames);
    return detail::wilsonInterval(static_cast<double>(wins) / n, n);
}

/// Compute a 95% win-rate CI from per-block win fractions in `--paired` mode
/// using Korn-Graubard effective-sample-size Wilson intervals. Returns
/// `std::nullopt` when fewer than 2 independent map blocks are available.
inline std::optional<ConfidenceInterval> calculatePairedWinRateCI(
    std::span<const double> blockWinRates, int gamesPerBlock) noexcept {
    const std::size_t b = blockWinRates.size();
    if (b < 2 || gamesPerBlock <= 0) return std::nullopt;

    const double p =
        std::accumulate(blockWinRates.begin(), blockWinRates.end(), 0.0) /
        static_cast<double>(b);

    double sumSq = 0.0;
    for (double x : blockWinRates) {
        const double d = x - p;
        sumSq += d * d;
    }
    const double s2 = sumSq / static_cast<double>(b - 1);
    if (s2 <= 1e-12) {
        // Zero between-block variance (all blocks swept or split equally):
        // fall back conservatively to B independent block trials.
        return detail::wilsonInterval(p, static_cast<double>(b));
    }

    const double totalGames = static_cast<double>(b) * gamesPerBlock;
    const double nEff =
        std::min(static_cast<double>(b) * p * (1.0 - p) / s2, totalGames);
    return detail::wilsonInterval(
        p, nEff, detail::studentTCrit95(static_cast<int>(b) - 1));
}

/// Fit zero-centered Batch Symmetric Plackett-Luce MAP ratings
/// (0.5 * Forward PL + 0.5 * Reverse PL with weak Gaussian prior) and compute
/// calibrated 95% CIs projected onto the zero-sum relative-skill subspace.
inline std::vector<SkillRating> computePlackettLuceRatings(
    std::span<const RankedOutcomeView> games, std::size_t k, bool paired) {
    std::vector<SkillRating> ratings(k);
    if (games.empty() || k < 2) return ratings;

    detail::PlScratch ws(k);
    detail::Cholesky chol;
    std::vector<double> theta(k, 0.0), grad(k), hess(k * k), trial(k);

    for (int iter = 0; iter < 30; ++iter) {
        const double curObj =
            detail::evalMapObjective(games, theta, &grad, &hess, ws);
        if (!chol.factorize(k, hess)) break;

        const std::vector<double> step = chol.solve(grad);
        double maxStep = 0.0;
        for (double s : step) maxStep = std::max(maxStep, std::abs(s));

        double alpha = 1.0;
        for (int ls = 0; ls < 12; ++ls) {
            for (std::size_t i = 0; i < k; ++i)
                trial[i] = theta[i] + alpha * step[i];
            detail::centerZeroSum(trial);
            if (detail::evalMapObjective(games, trial, nullptr, nullptr, ws) >=
                curObj - 1e-12) {
                break;
            }
            alpha *= 0.5;
        }
        theta = trial;
        if (alpha * maxStep < 1e-10) break;
    }

    for (double& v : theta) {
        if (std::abs(v) < 1e-12) v = 0.0;
    }

    detail::evalMapObjective(games, theta, nullptr, &hess, ws);
    if (!chol.factorize(k, hess)) return ratings;

    const std::vector<double> varModel =
        detail::projectedDiag(k, chol.inverse());
    int clusterCount = 0;
    const std::vector<double> varSand = detail::clusterSandwichVariance(
        games, theta, chol, varModel, ws, clusterCount);

    for (std::size_t i = 0; i < k; ++i) {
        if (paired && clusterCount < 2) {
            ratings[i] = {theta[i] * kEloScale, std::nullopt};
            continue;
        }
        const double seModel = std::sqrt(varModel[i]);
        const double seSand = std::sqrt(varSand[i]);
        const bool usePairedClusterT =
            paired && clusterCount >= kPairedMinClustersForT && seSand >= 1e-9;
        const double halfWidth =
            usePairedClusterT
                ? detail::studentTCrit95(clusterCount - 1) * seSand
                : kConfidenceZ95 * std::max(seModel, seSand);
        ratings[i] = {theta[i] * kEloScale, halfWidth * kEloScale};
    }
    return ratings;
}

}  // namespace localgen_sim
