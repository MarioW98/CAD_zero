// core/brep/include/CAD_0/brep/bspline.hpp
//
// The spline vocabulary — S09, the imposed frame's step 1
// (ADR-0049). The first NON-analytic curve citizen of the exact
// world: BSpline2 for the 2D parametric domain (the future
// option-(ii) p-curves), BSpline3 for space (the future intersection
// curves and the STEP AP203 payloads).
//
// THE FORM (D1): RATIONAL B-splines, evaluated homogeneously — the
// control points live in projective form (w·P, w) and ONE division
// returns the affine point. Conics are exact at degree 2 (the
// quarter-arc: weights 1, √2/2, 1 — Farouki & Rajan 1988), which
// the non-rational form cannot buy at any degree. The fitting doors
// default to w = 1 (the linear-algebra case) and lift to rational
// only where conic exactness is demanded.
//
// THE EVAL (D2): de Boor's algorithm on the homogeneous rows; the
// derivative by the quotient rule over the homogeneous rows —
// P' = (A'·w − A·w')/w², with A' and w' from the SAME recursion run
// one degree lower on the hodograph controls
// Q_i = p·(W_{i+1} − W_i)/(u_{i+p+1} − u_{i+1}) (Piegl–Tiller
// eq. 3.7). The arithmetic follows ADR-0014: no fused multiply-add
// is relied upon (the build carries -ffp-contract=off), the
// evaluation order is fixed in the code, the same t twice gives
// bit-identical doubles.
//
// THE FITTING (D3): three doors with the error as a first-class
// Tolerance (ADR-0004): interpolate (chord-length parameters,
// averaged Schoenberg knots, one banded solve), fit_lsq (the
// residual RETURNED, never swallowed), fit_to_tolerance (refine
// until the MEASURED error ≤ T, or REFUSE BY NAME — a recorded
// answer, never a silent wrong spline).
//
// ONE IMPLEMENTATION, TWO CITIZENS (D1): a single BSplineT<Vec>
// template over the point type; BSpline2/BSpline3 are thin aliases.
// The point type must provide operator[] and kDim (math::Vec2d /
// math::Vec3d).
#pragma once

#include "CAD_0/math/tolerance.hpp"
#include "CAD_0/math/vec.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace CAD_0::brep {

// The measured error of a fit (D4): declared, measured on an
// INDEPENDENT grid, PRINTED by the TU — never a sensation.
struct FitError {
    double max{};
    double mean{};
    double rms{};
};

// The fitting result: the spline plus the measured error against
// the samples it represents. (Declared after BSplineT — see the
// redeclaration below; defined here as the doors' return type.)
template <typename Vec>
struct FitResult;

// FNV-1a 64-bit over raw bytes — the digest law's own primitive
// (ADR-0014; the B4.5 mold).
inline std::uint64_t fnv1a64_bytes(const void* data, std::size_t n,
                                   std::uint64_t h) noexcept {
    const auto* p = static_cast<const unsigned char*>(data);
    for (std::size_t i = 0; i < n; ++i) {
        h ^= p[i];
        h *= 1099511628211ULL; // FNV-1a 64-bit prime
    }
    return h;
}

// The banded linear solve the fitting doors share (D3): Gaussian
// elimination with partial pivoting by magnitude, ties broken by
// row index — deterministic under ADR-0014. Dense row-major storage
// (the fit sizes are small — tens to a few hundred rows; a dense
// solve carries no band-index arithmetic to drift).
inline std::vector<double> solve_banded(std::vector<double> a,
                                       std::vector<double> rhs,
                                       std::size_t n) {
    for (std::size_t k = 0; k < n; ++k) {
        // Pivot: largest magnitude at or below the diagonal in
        // column k; strict > keeps the lowest index on ties.
        std::size_t best = k;
        double best_mag = std::fabs(a[k * n + k]);
        for (std::size_t i = k + 1; i < n; ++i) {
            const double m = std::fabs(a[i * n + k]);
            if (m > best_mag) {
                best_mag = m;
                best = i;
            }
        }
        if (!(best_mag > 0.0)) {
            throw std::runtime_error(
                "bspline: the fitting system is singular (repeated "
                "parameters or a degenerate sample set)");
        }
        if (best != k) {
            for (std::size_t j = 0; j < n; ++j)
                std::swap(a[k * n + j], a[best * n + j]);
            std::swap(rhs[k], rhs[best]);
        }
        for (std::size_t i = k + 1; i < n; ++i) {
            const double m = a[i * n + k] / a[k * n + k];
            if (m == 0.0) continue;
            a[i * n + k] = 0.0;
            for (std::size_t j = k + 1; j < n; ++j)
                a[i * n + j] -= m * a[k * n + j];
            rhs[i] -= m * rhs[k];
        }
    }
    std::vector<double> x(n, 0.0);
    for (std::size_t ii = n; ii-- > 0;) {
        double s = rhs[ii];
        for (std::size_t j = ii + 1; j < n; ++j)
            s -= a[ii * n + j] * x[j];
        x[ii] = s / a[ii * n + ii];
    }
    return x;
}

// BSplineT<Vec>: the rational B-spline over any indexed point type
// (math::Vec2d / math::Vec3d — operator[] and kDim).
template <typename Vec>
class BSplineT {
public:
    static constexpr std::size_t kDim = Vec::kDim;
    static constexpr std::size_t kMaxDegree = 10; // the recursion's
    // stack buffer bound; the fitting doors never exceed degree 5.

    BSplineT() = default;

    // The full constructor: degree p, knots U (n + p + 1 values,
    // non-decreasing), control points P (n), weights w (n, all > 0).
    // Validated once — the vocabulary does not carry malformed state.
    BSplineT(std::size_t degree, std::vector<double> knots,
             std::vector<Vec> ctrl, std::vector<double> weights)
        : p_(degree), u_(std::move(knots)), c_(std::move(ctrl)),
          w_(std::move(weights)) {
        if (c_.size() != w_.size())
            throw std::invalid_argument(
                "bspline: control point and weight counts differ (" +
                std::to_string(c_.size()) + " vs " +
                std::to_string(w_.size()) + ")");
        if (u_.size() != c_.size() + p_ + 1)
            throw std::invalid_argument(
                "bspline: knot count " + std::to_string(u_.size()) +
                " != n + p + 1 = " +
                std::to_string(c_.size() + p_ + 1));
        if (p_ == 0 || c_.size() <= p_)
            throw std::invalid_argument(
                "bspline: degree " + std::to_string(p_) + " with " +
                std::to_string(c_.size()) +
                " control points — need p >= 1 and n > p");
        if (p_ > kMaxDegree)
            throw std::invalid_argument(
                "bspline: degree " + std::to_string(p_) +
                " exceeds the recursion bound kMaxDegree = 10");
        for (std::size_t i = 0; i + 1 < u_.size(); ++i)
            if (u_[i + 1] < u_[i])
                throw std::invalid_argument(
                    "bspline: knots must be non-decreasing (u[" +
                    std::to_string(i + 1) + "] < u[" + std::to_string(i) +
                    "])");
        for (std::size_t i = 0; i < w_.size(); ++i)
            if (!(w_[i] > 0.0))
                throw std::invalid_argument(
                    "bspline: weight " + std::to_string(i) +
                    " is not positive — the rational form requires w > 0");
    }

    // --- The contract the analytic curves already give (curve.hpp) ---

    // evaluate(t): de Boor on the homogeneous rows (w·P, w) — ONE
    // division at the end. t is clamped to the domain [u_p, u_n]:
    // the callers pass parameters inside it (the fit doors
    // guarantee it), and the clamp makes an outside t harmless
    // instead of an exception the hot path pays for.
    Vec evaluate(double t) const noexcept {
        const std::size_t n = c_.size();
        if (t <= u_[p_]) t = u_[p_];
        if (t >= u_[n]) t = u_[n];
        const std::size_t k = span_(t);
        double s[(kDim + 1) * (kMaxDegree + 1)];
        for (std::size_t j = 0; j <= p_; ++j) {
            const std::size_t idx = k - p_ + j;
            for (std::size_t c = 0; c < kDim; ++c)
                s[j * (kDim + 1) + c] = w_[idx] * c_[idx][c];
            s[j * (kDim + 1) + kDim] = w_[idx];
        }
        for (std::size_t r = 1; r <= p_; ++r) {
            for (std::size_t j = p_; j >= r; --j) {
                const std::size_t idx = k - p_ + j;
                // The classical de Boor triangle (verified against the
                // Cox–de Boor basis at degree 2): β weights the SAME
                // local index, (1−β) the lower one; the right knot is
                // u_{idx+p−r+1} — the row's own span end at level r.
                const double u_i = u_[idx];
                const double denom = u_[idx + p_ - r + 1] - u_i;
                // denom == 0 only at repeated boundary knots where
                // the row has already collapsed to the endpoint (t
                // is clamped inside): the standard de Boor guard.
                const double beta =
                    (denom > 0.0) ? (t - u_i) / denom : 0.0;
                for (std::size_t c = 0; c <= kDim; ++c) {
                    const std::size_t row = j * (kDim + 1);
                    const std::size_t prev = (j - 1) * (kDim + 1);
                    s[row + c] = beta * s[row + c] +
                                 (1.0 - beta) * s[prev + c];
                }
            }
        }
        Vec out{};
        const double w = s[p_ * (kDim + 1) + kDim];
        for (std::size_t c = 0; c < kDim; ++c)
            out[c] = s[p_ * (kDim + 1) + c] / w;
        return out;
    }

    // derivative(t): the quotient rule over the homogeneous rows —
    // P' = (A'·w − A·w')/w² — with A', w' from the SAME recursion
    // run at degree p−1 on the hodograph controls (D2).
    Vec derivative(double t) const noexcept {
        const std::size_t n = c_.size();
        if (t <= u_[p_]) t = u_[p_];
        if (t >= u_[n]) t = u_[n];
        double a[kDim + 1];
        homogeneous_at_(t, a);
        double q[kDim + 1];
        hodograph_at_(t, q);
        const double w = a[kDim];
        Vec out{};
        for (std::size_t c = 0; c < kDim; ++c)
            out[c] = (q[c] * w - a[c] * q[kDim]) / (w * w);
        return out;
    }

    // tangent(t): the unit tangent (curve.hpp's contract). At a
    // stationary point the fallback is the one-sided difference —
    // never an invented direction.
    Vec tangent(double t) const noexcept {
        Vec dt = derivative(t);
        double n2 = 0.0;
        for (std::size_t c = 0; c < kDim; ++c) n2 += dt[c] * dt[c];
        double len = std::sqrt(n2);
        if (len == 0.0) {
            const double eps = 1e-9;
            const double t1 = std::min(t + eps, u_[c_.size()]);
            const double t0 = std::max(t - eps, u_[p_]);
            const Vec a = evaluate(t1);
            const Vec b = evaluate(t0);
            n2 = 0.0;
            for (std::size_t c = 0; c < kDim; ++c) {
                dt[c] = a[c] - b[c];
                n2 += dt[c] * dt[c];
            }
            len = std::sqrt(n2);
            if (len == 0.0) return Vec{}; // a constant spline
        }
        for (std::size_t c = 0; c < kDim; ++c) dt[c] /= len;
        return dt;
    }

    // --- The spline's own degrees of freedom (the vocabulary) ---

    std::size_t degree() const noexcept { return p_; }
    std::size_t control_count() const noexcept { return c_.size(); }
    const std::vector<double>& knots() const noexcept { return u_; }
    const std::vector<double>& weights() const noexcept { return w_; }
    const std::vector<Vec>& controls() const noexcept { return c_; }
    double domain_lo() const noexcept { return u_[p_]; }
    double domain_hi() const noexcept { return u_[c_.size()]; }

    // evaluate_digest(params): the FNV-1a digest of the evaluated
    // points' bit patterns, in parameter order — N evaluations, ONE
    // digest (the determinism law, ADR-0014; the B4.5 mold).
    std::uint64_t evaluate_digest(const std::vector<double>& params) const {
        std::uint64_t h = 14695981039346656037ULL;
        for (double t : params) {
            const Vec v = evaluate(t);
            double row[kDim];
            for (std::size_t c = 0; c < kDim; ++c) row[c] = v[c];
            h = fnv1a64_bytes(row, sizeof(double) * kDim, h);
        }
        return h;
    }

    // --- The fitting doors (D3) ---
    //
    // interpolate(points, degree): global interpolation —
    // chord-length parameters on [0, 1], averaged Schoenberg knots,
    // ONE banded solve for the control points, w = 1 (the
    // non-rational door; the rational lift is conic exactness, a
    // different degree-2 game the TU pins directly).
    static BSplineT<Vec> interpolate(std::vector<Vec> points,
                                     std::size_t degree = 3) {
        const std::size_t m = points.size();
        if (m < 2)
            throw std::invalid_argument(
                "bspline::interpolate: " + std::to_string(m) +
                " points — need at least 2 distinct samples");
        std::vector<double> ub(m, 0.0);
        double total = 0.0;
        for (std::size_t i = 1; i < m; ++i) {
            double d2 = 0.0;
            for (std::size_t c = 0; c < kDim; ++c) {
                const double d = points[i][c] - points[i - 1][c];
                d2 += d * d;
            }
            total += std::sqrt(d2);
            ub[i] = total;
        }
        if (!(total > 0.0))
            throw std::invalid_argument(
                "bspline::interpolate: the sample set is a single "
                "point (zero chord length) — no curve to fit");
        for (double& v : ub) v /= total;
        ub.front() = 0.0;
        ub.back() = 1.0;
        return interpolate_at(std::move(points), std::move(ub), degree);
    }

    // interpolate_at(points, params, degree): interpolation at the
    // CALLER's parameters (the door fit_to_tolerance reuses; the
    // parameters must be strictly increasing, m > degree).
    static BSplineT<Vec> interpolate_at(std::vector<Vec> points,
                                        std::vector<double> ub,
                                        std::size_t degree) {
        const std::size_t m = points.size();
        if (ub.size() != m)
            throw std::invalid_argument(
                "bspline::interpolate_at: " + std::to_string(m) +
                " points vs " + std::to_string(ub.size()) +
                " parameters");
        for (std::size_t i = 1; i < m; ++i)
            if (!(ub[i] > ub[i - 1]))
                throw std::invalid_argument(
                    "bspline::interpolate_at: parameters must be "
                    "strictly increasing (ub[" + std::to_string(i) +
                    "] <= ub[" + std::to_string(i - 1) + "])");
        if (m <= degree || degree == 0 || degree > kMaxDegree)
            throw std::invalid_argument(
                "bspline::interpolate_at: " + std::to_string(m) +
                " samples with degree " + std::to_string(degree) +
                " — need degree >= 1 and m > degree");
        const std::size_t n = m; // control points = samples
        // Averaged Schoenberg knots (Piegl–Tiller eq. 9.8): clamped,
        // p+1 repeats at each end, interior knots averaged over the
        // parameters' windows.
        std::vector<double> u(n + degree + 1, 0.0);
        for (std::size_t i = 0; i <= degree; ++i) u[i] = ub.front();
        for (std::size_t j = 1; j <= n - degree - 1; ++j) {
            double acc = 0.0;
            for (std::size_t i = j; i <= j + degree - 1; ++i)
                acc += ub[i];
            u[degree + j] = acc / static_cast<double>(degree);
        }
        for (std::size_t i = n; i < n + degree + 1; ++i)
            u[i] = ub.back();
        // The collocation matrix N_i(ub_j) and the per-coordinate
        // solves (banded by the local support).
        std::vector<double> A(n * n, 0.0);
        double N[kMaxDegree + 1];
        for (std::size_t j = 0; j < m; ++j) {
            const std::size_t k = span_of_(u, degree, n, ub[j]);
            basis_at_(u, degree, k, ub[j], N);
            for (std::size_t i = 0; i <= degree; ++i)
                A[j * n + (k - degree + i)] = N[i];
        }
        std::vector<Vec> ctrl(n);
        for (std::size_t c = 0; c < kDim; ++c) {
            std::vector<double> rhs(m);
            for (std::size_t j = 0; j < m; ++j) rhs[j] = points[j][c];
            const std::vector<double> x = solve_banded(A, rhs, n);
            for (std::size_t i = 0; i < n; ++i) ctrl[i][c] = x[i];
        }
        return BSplineT(degree, std::move(u), std::move(ctrl),
                        std::vector<double>(n, 1.0));
    }

    // fit_lsq(points, params, degree, n_ctrl): least squares at the
    // CALLER's parameters with n_ctrl control points (m >= n_ctrl).
    // Returns the spline AND the measured FitError against the SAME
    // samples (max/mean/rms) — the residual is returned, never
    // swallowed (D3). Weights are 1 (the linear door).
    static FitResult<Vec> fit_lsq(const std::vector<Vec>& points,
                                  const std::vector<double>& params,
                                  std::size_t degree,
                                  std::size_t n_ctrl) {
        const std::size_t m = points.size();
        if (params.size() != m || m <= n_ctrl || n_ctrl <= degree ||
            degree == 0 || degree > kMaxDegree)
            throw std::invalid_argument(
                "bspline::fit_lsq: " + std::to_string(m) +
                " samples / " + std::to_string(params.size()) +
                " params, degree " + std::to_string(degree) + ", " +
                std::to_string(n_ctrl) +
                " controls — need matching counts, m > n > p >= 1");
        for (std::size_t i = 1; i < m; ++i)
            if (!(params[i] > params[i - 1]))
                throw std::invalid_argument(
                    "bspline::fit_lsq: parameters must be strictly "
                    "increasing");
        // Knots: the clamped vector over [t0, t1], interior by the
        // parameter-averaging rule (Piegl–Tiller eq. 9.68-9.69).
        const double t0 = params.front(), t1 = params.back();
        std::vector<double> u(n_ctrl + degree + 1, 0.0);
        for (std::size_t i = 0; i <= degree; ++i) u[i] = t0;
        for (std::size_t j = 1; j <= n_ctrl - degree - 1; ++j) {
            const double d = static_cast<double>(m) /
                             static_cast<double>(n_ctrl);
            const std::size_t a = std::min(
                static_cast<std::size_t>(static_cast<double>(j) * d),
                m - 1);
            const std::size_t b = std::min(
                static_cast<std::size_t>(static_cast<double>(j + degree) * d),
                m - 1);
            double acc = 0.0;
            std::size_t cnt = 0;
            for (std::size_t i = a; i < b; ++i) {
                acc += params[i];
                ++cnt;
            }
            u[degree + j] =
                cnt > 0 ? acc / static_cast<double>(cnt) : params[a];
        }
        for (std::size_t i = n_ctrl; i < n_ctrl + degree + 1; ++i)
            u[i] = t1;
        // Normal equations (NᵀN) x = Nᵀ·points, per coordinate.
        std::vector<double> NtN(n_ctrl * n_ctrl, 0.0);
        std::vector<Vec> NtP(n_ctrl);
        double N[kMaxDegree + 1];
        for (std::size_t j = 0; j < m; ++j) {
            const std::size_t k = span_of_(u, degree, n_ctrl, params[j]);
            basis_at_(u, degree, k, params[j], N);
            for (std::size_t a = 0; a <= degree; ++a) {
                const std::size_t ia = k - degree + a;
                if (N[a] == 0.0) continue;
                for (std::size_t b2 = 0; b2 <= degree; ++b2) {
                    const std::size_t ib = k - degree + b2;
                    NtN[ia * n_ctrl + ib] += N[a] * N[b2];
                }
                for (std::size_t c = 0; c < kDim; ++c)
                    NtP[ia][c] += N[a] * points[j][c];
            }
        }
        std::vector<Vec> ctrl(n_ctrl);
        for (std::size_t c = 0; c < kDim; ++c) {
            std::vector<double> rhs(n_ctrl);
            for (std::size_t i = 0; i < n_ctrl; ++i)
                rhs[i] = NtP[i][c];
            const std::vector<double> x = solve_banded(NtN, rhs, n_ctrl);
            for (std::size_t i = 0; i < n_ctrl; ++i)
                ctrl[i][c] = x[i];
        }
        BSplineT spline(degree, std::move(u), std::move(ctrl),
                        std::vector<double>(n_ctrl, 1.0));
        // The residual against the samples it represents (D4).
        FitError err{};
        for (std::size_t j = 0; j < m; ++j) {
            const Vec v = spline.evaluate(params[j]);
            double d2 = 0.0;
            for (std::size_t c = 0; c < kDim; ++c) {
                const double d = v[c] - points[j][c];
                d2 += d * d;
            }
            const double dd = std::sqrt(d2);
            err.max = std::max(err.max, dd);
            err.mean += dd;
            err.rms += d2;
        }
        err.mean /= static_cast<double>(m);
        err.rms = std::sqrt(err.rms / static_cast<double>(m));
        return {std::move(spline), err};
    }

    // fit_to_tolerance(oracle, t0, t1, tol, max_ctrl, degree): the
    // adaptive door (D3). Samples the oracle uniformly, interpolates,
    // MEASURES the error on 3× the grid offset by half a step (a
    // grid the fit never saw — D4's independent witness), DOUBLES
    // the samples until the measured max error <= tol, or REFUSES
    // BY NAME when the budget max_ctrl is exhausted. The refusal is
    // a recorded answer, never a silent wrong spline.
    static FitResult<Vec> fit_to_tolerance(
        const std::function<Vec(double)>& oracle, double t0, double t1,
        const math::Tolerance& tol, std::size_t max_ctrl = 128,
        std::size_t degree = 3) {
        if (!(t1 > t0))
            throw std::invalid_argument(
                "bspline::fit_to_tolerance: empty parameter interval "
                "[" + std::to_string(t0) + ", " + std::to_string(t1) +
                "]");
        if (!tol.is_linear())
            throw std::invalid_argument(
                "bspline::fit_to_tolerance: the tolerance must be "
                "LINEAR (a geometric error in the point's own units) "
                "— an angular tolerance has no meaning here");
        const double T = tol.value; // the linear tolerance in mm (or the
        // point's own units — the oracle's space is the error's space)
        // num: the house's own numeric formatting (six significant
        // digits, scientific for the small — ssi.cpp:60's spirit, but
        // to_string loses the small tolerances the TU pins).
        auto num = [](double v) {
            std::ostringstream os;
            os << std::scientific << std::setprecision(3) << v;
            return os.str();
        };
        std::size_t m = std::max<std::size_t>(8, degree + 2);
        for (int pass = 1;; ++pass) {
            if (m > max_ctrl) {
                throw std::runtime_error(
                    "bspline::fit_to_tolerance: the declared tolerance "
                    "T = " + num(T) +
                    " was not met after " + std::to_string(pass - 1) +
                    " refinement passes (budget " +
                    std::to_string(max_ctrl) +
                    " control points exhausted) — the oracle is not "
                    "spline-representable at this budget");
            }
            std::vector<Vec> pts;
            std::vector<double> ub;
            pts.reserve(m);
            ub.reserve(m);
            for (std::size_t i = 0; i < m; ++i) {
                const double t = t0 + (t1 - t0) *
                    static_cast<double>(i) /
                    static_cast<double>(m - 1);
                ub.push_back(t);
                pts.push_back(oracle(t));
            }
            // A degenerate (constant) oracle is refused by name.
            double chord2 = 0.0;
            for (std::size_t i = 1; i < m; ++i) {
                double d2 = 0.0;
                for (std::size_t c = 0; c < kDim; ++c) {
                    const double d = pts[i][c] - pts[i - 1][c];
                    d2 += d * d;
                }
                chord2 = std::max(chord2, d2);
            }
            if (!(chord2 > 0.0))
                throw std::runtime_error(
                    "bspline::fit_to_tolerance: the oracle is constant "
                    "on [" + std::to_string(t0) + ", " +
                    std::to_string(t1) + "] — no curve to fit");
            BSplineT spline =
                interpolate_at(std::move(pts), std::move(ub), degree);
            // The independent witness: 3× the grid, half-step offset.
            const std::size_t q = 3 * m;
            FitError err{};
            for (std::size_t i = 0; i < q; ++i) {
                const double t = t0 + (t1 - t0) *
                    (static_cast<double>(i) + 0.5) /
                    static_cast<double>(q);
                const Vec v = spline.evaluate(t);
                const Vec o = oracle(t);
                double d2 = 0.0;
                for (std::size_t c = 0; c < kDim; ++c) {
                    const double d = v[c] - o[c];
                    d2 += d * d;
                }
                const double d = std::sqrt(d2);
                err.max = std::max(err.max, d);
                err.mean += d;
                err.rms += d2;
            }
            err.mean /= static_cast<double>(q);
            err.rms = std::sqrt(err.rms / static_cast<double>(q));
            if (err.max <= T)
                return {std::move(spline), err};
            m *= 2;
        }
    }

    // --- The PERIODIC doors (S10, ADR-0050: the closed-curve law
    // the section ellipse demands) ------------------------------------
    //
    // A CLOSED curve cannot ride the clamped doors: the interpolation
    // would tear the seam (the two ends pinned to different control
    // points, a corner where the section is smooth). The periodic
    // form (Piegl–Tiller ch. 12, the closed uniform knot vector):
    // degree p, n control points, the knots UNIFORM with period n,
    // and the last p control points WRAPPED — P_{i+n} = P_i, the
    // classic periodic B-spline identity. The parameter domain is
    // ONE full period [0, n) and evaluate(t) is C^{p-1} across the
    // wrap by construction.
    //
    // interpolate_periodic(samples, degree): the samples are ONE FULL
    // PERIOD of a closed curve, parameters UNIFORM on [0, n) (the
    // caller's marching law — the SSI entry's own θ grid), the
    // sample count EQUALS the control count (the square periodic
    // collocation, the standard door: n samples, n unknowns, the
    // basis circulant). The LAST sample must NOT repeat the first
    // (the period is the interval, not the endpoint) — a repeated
    // endpoint is refused by name (the seam would double).
    static BSplineT<Vec> interpolate_periodic(std::vector<Vec> samples,
                                              std::size_t degree = 3) {
        const std::size_t n = samples.size();
        if (degree == 0 || degree > kMaxDegree || n <= degree + 1)
            throw std::invalid_argument(
                "bspline::interpolate_periodic: " +
                std::to_string(n) + " samples with degree " +
                std::to_string(degree) +
                " — need degree >= 1 and n > degree + 1");
        // The uniform periodic knots: the SPLINE the constructor
        // validates carries n + p WRAPPED control points, so the
        // knot vector is n + p + p + 1 = n + 2p + 1 values, uniform
        // spacing 1 — the domain is [p, n + p) and ONE full period
        // of the parameter covers the whole curve (the wrap controls
        // materialize the periodic identity P_{i+n} = P_i so the
        // clamped de Boor machinery evaluates across the seam).
        const std::size_t n_ctrl = n + degree;
        std::vector<double> u(n_ctrl + degree + 1, 0.0);
        for (std::size_t i = 0; i < u.size(); ++i) u[i] = static_cast<double>(i);
        // The circulant collocation, DERIVED (the probe is the
        // authority): for the uniform periodic spline with knots
        // u_i = i and the domain [p, n+p), the sample j placed at
        // the INTEGER node t = j + p reads the basis N_i(j+p) ≠ 0
        // exactly for i ∈ {j, j+1, …, j+p} — the cardinal values
        // (1/6, 2/3, 1/6) at degree 3's interior node, in general
        // the degree-p cardinal weights from cardinal_weights_,
        // pairing with the GLOBAL control indices j..j+p (mod n
        // after the wrap). The row sums to 1 (partition of unity —
        // pinned by the TU); the matrix is circulant.
        std::vector<double> A(n * n, 0.0);
        double w[kMaxDegree + 2];
        cardinal_weights_(degree, w);
        for (std::size_t j = 0; j < n; ++j) {
            for (std::size_t k = 0; k <= degree; ++k) {
                // Basis N_{j+k}(j+p) pairs with control (j+k) mod n.
                const std::size_t col = (j + k) % n;
                A[j * n + col] = w[k];
            }
        }
        std::vector<Vec> ctrl(n);
        for (std::size_t c = 0; c < kDim; ++c) {
            std::vector<double> rhs(n);
            for (std::size_t j = 0; j < n; ++j) rhs[j] = samples[j][c];
            const std::vector<double> x = solve_banded(A, rhs, n);
            for (std::size_t i = 0; i < n; ++i) ctrl[i][c] = x[i];
        }
        // The wrap: duplicate the first p controls at the end — the
        // periodic identity P_{i+n} = P_i, materialized so the
        // clamped de Boor machinery evaluates the wrap correctly
        // (the domain is [p, n + p) over the n + p control points).
        ctrl.insert(ctrl.end(), ctrl.begin(),
                    ctrl.begin() + static_cast<long>(degree));
        std::vector<double> weights(ctrl.size(), 1.0);
        return BSplineT(degree, std::move(u), std::move(ctrl),
                        std::move(weights));
    }

    // fit_periodic_to_tolerance(oracle, period, tol, cap, degree):
    // the periodic adaptive door — the closed-curve twin of
    // fit_to_tolerance (D3's law, S10's own request): start at 8
    // control points (the prompt's floor), double until the
    // INDEPENDENT witness grid (3× the samples, half-step offset)
    // measures ε ≤ tol, REFUSE BY NAME at the cap (a LOUD failure:
    // «the cap was reached», never a silent almost). Returns the
    // spline AND the measured FitError.
    static FitResult<Vec> fit_periodic_to_tolerance(
        const std::function<Vec(double)>& oracle, double t0, double t1,
        const math::Tolerance& tol, std::size_t cap = 512,
        std::size_t degree = 3) {
        if (!(t1 > t0))
            throw std::invalid_argument(
                "bspline::fit_periodic_to_tolerance: empty parameter "
                "interval [" + std::to_string(t0) + ", " +
                std::to_string(t1) + "]");
        if (!tol.is_linear())
            throw std::invalid_argument(
                "bspline::fit_periodic_to_tolerance: the tolerance "
                "must be LINEAR (a geometric error in the point's own "
                "units) — an angular tolerance has no meaning here");
        const double T = tol.value;
        // THE GUARD IS THE CONTROL-POINT COUNT — `n > cap` at the
        // loop's head below is the explicit, finite stop: a LOUD
        // named refusal (the A7-pinned verdict), never a silent
        // almost, never an unbounded ladder. The first draft also
        // carried a `pass` counter that nothing read — dead under
        // the CI's clang-19 (-Wunused-but-set-variable: set, never
        // read; GCC's model counts ++x as a use, which is why the
        // local build stayed green) — the corrective REMOVES the
        // dead variable (the sanctioned alternative: the equivalent
        // guard was already in the body) instead of adding a second,
        // arithmetically incoherent one (a fixed 16-pass budget
        // reads 8·2¹⁵ = 262144 points at the DEFAULT cap 512, and
        // dead code at the TU's cap 64 — the cap IS the budget).
        std::size_t n = 8; // the prompt's floor: start at 8
        for (;;) {
            if (n > cap) {
                std::ostringstream os;
                os << "bspline::fit_periodic_to_tolerance: the declared "
                      "tolerance T = " << std::scientific
                   << std::setprecision(3) << T
                   << " was NOT met — the control-point cap " << cap
                   << " was reached (the curve is not periodic-spline "
                      "representable at this budget) — a LOUD failure "
                      "by name, never a silent almost";
                throw std::runtime_error(os.str());
            }
            // ONE period sampled at n uniform parameters — the last
            // sample is NOT the first (the interval, not the
            // endpoint; interpolate_periodic's own law).
            std::vector<Vec> samples;
            samples.reserve(n);
            for (std::size_t j = 0; j < n; ++j)
                samples.push_back(
                    oracle(t0 + (t1 - t0) * static_cast<double>(j) /
                                    static_cast<double>(n)));
            BSplineT spline =
                interpolate_periodic(std::move(samples), degree);
            // The domain [p, n + p) covers EXACTLY one period: the
            // witness fraction maps by the domain's own span (the
            // S09 parameter law — the parameter is DERIVED from the
            // spline's domain, never assumed).
            const double lo = spline.domain_lo();
            const double hi = spline.domain_hi();
            // The INDEPENDENT witness: 3× the grid, half-step offset
            // — parameters the fit never saw (D4).
            const std::size_t q = 3 * n;
            FitError err{};
            for (std::size_t i = 0; i < q; ++i) {
                const double t = t0 + (t1 - t0) *
                    (static_cast<double>(i) + 0.5) /
                    static_cast<double>(q);
                const double frac = (t - t0) / (t1 - t0);
                const Vec v = spline.evaluate(lo + frac * (hi - lo));
                const Vec o = oracle(t);
                double d2 = 0.0;
                for (std::size_t c = 0; c < kDim; ++c) {
                    const double d = v[c] - o[c];
                    d2 += d * d;
                }
                const double d = std::sqrt(d2);
                err.max = std::max(err.max, d);
                err.mean += d;
                err.rms += d2;
            }
            err.mean /= static_cast<double>(q);
            err.rms = std::sqrt(err.rms / static_cast<double>(q));
            if (err.max <= T)
                return {std::move(spline), err};
            n *= 2;
        }
    }

    // --- The PERIODIC GRAPH door (S10's own lesson, ADR-0050) ----
    //
    // A p-curve over a domain WITH A SEAM (the cylinder's u is an
    // AZIMUTH, periodic 2π) is a GRAPH v(u), not a closed curve in
    // the plane (u,v): its x is the IDENTITY u ↦ u, which at the
    // seam jumps 2π→0 — a closed-curve fit interpolates THROUGH the
    // jump and never converges (the measured 5.449, flat at every
    // refinement — the number that taught this door). The graph
    // door FIXES the x by construction: controls x_j = u0 + P·(j−1)/n
    // (P = u1−u0, the offset derived from the cardinal weights'
    // first moment: sum k·w_k = 1), CONTINUED past n (never wrapped)
    // so the spline's x is exactly the identity on the domain —
    // u walks [u0, u1] monotone, and the CONSUMER reads it mod the
    // period. The y alone is periodic: the circulant solve runs on
    // the v samples, the wrap duplicated. The witness then measures
    // |S_y(s) − v(u(S_x(s)))| — the graph's own error, no seam in
    // it ever.
    static FitResult<Vec> fit_periodic_graph_to_tolerance(
        const std::function<Vec(double)>& oracle, double u0, double u1,
        const math::Tolerance& tol, std::size_t cap = 512,
        std::size_t degree = 3) {
        if (!(u1 > u0))
            throw std::invalid_argument(
                "bspline::fit_periodic_graph_to_tolerance: empty "
                "domain [" + std::to_string(u0) + ", " +
                std::to_string(u1) + "]");
        if (!tol.is_linear())
            throw std::invalid_argument(
                "bspline::fit_periodic_graph_to_tolerance: the "
                "tolerance must be LINEAR — an angular tolerance has "
                "no meaning here");
        if (kDim != 2)
            throw std::invalid_argument(
                "bspline::fit_periodic_graph_to_tolerance: the graph "
                "door is the 2D p-curve's own (BSpline2) — the "
                "space curves use the closed-curve door");
        const double T = tol.value;
        const double P = u1 - u0;
        // THE GUARD IS THE CONTROL-POINT COUNT (the closed door's
        // own law, one comment up): `n > cap` at the loop's head is
        // the explicit, finite stop, LOUD by name; the corrective
        // removed the dead `pass` counter nothing read (the CI's
        // clang-19 verdict; GCC counts ++x as a use — the local
        // blind spot the red CI taught).
        std::size_t n = 8;
        for (;;) {
            if (n > cap) {
                std::ostringstream os;
                os << "bspline::fit_periodic_graph_to_tolerance: the "
                      "declared tolerance T = " << std::scientific
                   << std::setprecision(3) << T
                   << " was NOT met — the control-point cap " << cap
                   << " was reached (the graph is not spline-"
                      "representable at this budget) — a LOUD failure "
                      "by name, never a silent almost";
                throw std::runtime_error(os.str());
            }
            // The v samples at n uniform domain parameters; the y
            // circulant solve (the closed door's own matrix).
            std::vector<Vec> samples;
            samples.reserve(n);
            for (std::size_t j = 0; j < n; ++j) {
                Vec s = oracle(u0 + P * static_cast<double>(j) /
                                        static_cast<double>(n));
                // The oracle answers the FULL point; the x the door
                // fixes itself. Keep only the payload (y = index 1)
                // and DISCARD the oracle's x — a wrong x from the
                // oracle would smuggle a second parametrization in.
                s[0] = 0.0;
                samples.push_back(s);
            }
            // The circulant collocation on the y coordinate alone.
            std::vector<double> A(n * n, 0.0);
            double w[kMaxDegree + 2];
            cardinal_weights_(degree, w);
            for (std::size_t j = 0; j < n; ++j)
                for (std::size_t k = 0; k <= degree; ++k)
                    A[j * n + (j + k) % n] = w[k];
            std::vector<double> rhs(n);
            for (std::size_t j = 0; j < n; ++j) rhs[j] = samples[j][1];
            const std::vector<double> y =
                solve_banded(A, rhs, n);
            // The controls: x = the identity, CONTINUED past n —
            // never wrapped; y = the solve, wrapped (the last
            // degree controls duplicate the first ones). The x
            // OFFSET is DERIVED from the cardinal weights' first
            // moment: at the node t = j+p the de Boor reads x =
            // Σ w_k·x_{j+k} = a + d·(1 + Σk·w_k + j) and the
            // identity demands x(j) = u0 + P·j/n, so a = u0 − d·(1
            // + Σk·w_k) (Σk·w_k = 1 for every degree's symmetric
            // triangle: degree 3 → (0·⅙ + 1·⅔ + 2·⅙) = 1) — the
            // first draft guessed u0 − d and measured a +d/2-ish
            // seam shift on the witness; the derivation is the
            // authority (the probe's own numbers).
            const double d = P / static_cast<double>(n);
            double first_moment = 0.0;
            for (std::size_t k = 0; k <= degree; ++k)
                first_moment += static_cast<double>(k) * w[k];
            const double a = u0 - d * (1.0 + first_moment);
            std::vector<Vec> ctrl(n + degree);
            for (std::size_t j = 0; j < n + degree; ++j) {
                ctrl[j][0] = a + static_cast<double>(j + 1) * d;
                ctrl[j][1] = y[j % n];
            }
            std::vector<double> u_knots(n + 2 * degree + 1, 0.0);
            for (std::size_t i = 0; i < u_knots.size(); ++i)
                u_knots[i] = static_cast<double>(i);
            BSplineT spline(degree, std::move(u_knots), std::move(ctrl),
                            std::vector<double>(n + degree, 1.0));
            // The witness: 3× the grid, half-step offset, on the
            // GRAPH error — x is exact by construction, so the
            // measure is the v-gap at the witness's own u.
            const std::size_t q = 3 * n;
            FitError err{};
            for (std::size_t i = 0; i < q; ++i) {
                const double upar = u0 + P *
                    (static_cast<double>(i) + 0.5) /
                    static_cast<double>(q);
                const double frac = (upar - u0) / P;
                const Vec sv = spline.evaluate(
                    spline.domain_lo() +
                    frac * (spline.domain_hi() - spline.domain_lo()));
                const Vec ov = oracle(upar);
                const double du = sv[0] - upar; // exact by construction
                const double dv = sv[1] - ov[1];
                const double dd = std::sqrt(du * du + dv * dv);
                err.max = std::max(err.max, dd);
                err.mean += dd;
                err.rms += dd * dd;
            }
            err.mean /= static_cast<double>(q);
            err.rms = std::sqrt(err.rms / static_cast<double>(q));
            if (err.max <= T)
                return {std::move(spline), err};
            n *= 2;
        }
    }

private:
    // cardinal_weights_(p, w): the degree-p uniform B-spline basis
    // values N_i(p) at the interior integer node t = p (the knots
    // are the integers u_i = i): the p+1 non-zero values, w[k] =
    // N_{k,p}(p) pairing with the GLOBAL control index (sample_j +
    // k) mod n — the phase DERIVED by the probe (the Python
    // Cox–de Boor over a wide unit window: at degree 3 the values
    // (1/6, 2/3, 1/6), three non-zero, NOT four — the first draft
    // guessed a binomial quartet and its collocation read 1.875
    // off; the triangle is the authority, never a pasted table).
    // Sum = 1 (partition of unity, TU-pinned).
    static void cardinal_weights_(std::size_t p, double* w) noexcept {
        double N0[kMaxDegree + 2];
        double N1[kMaxDegree + 2];
        for (std::size_t j = 0; j < kMaxDegree + 2; ++j) N0[j] = 0.0;
        // Degree 0 at t = p: the active span is [p, p+1) → N_p^0 =
        // 1. The STACK's local index at degree d counts from the
        // global p-d (the stack covers p-d..p), so the seed lives
        // at LOCAL 0 — the first draft wrote N0[p] and every later
        // row read zeros (the singular collocation, caught by the
        // probe).
        N0[0] = 1.0;
        for (std::size_t d = 1; d <= p; ++d) {
            for (std::size_t j = 0; j < kMaxDegree + 2; ++j) N1[j] = 0.0;
            // Local index j at degree d ↔ global function p - d + j
            // (the stack covers p-d .. p at the node t = p).
            for (std::size_t j = 0; j <= d; ++j) {
                const long i = static_cast<long>(p) -
                               static_cast<long>(d) +
                               static_cast<long>(j);
                // left: (t - u_i)/(u_{i+d} - u_i), u_m = m
                const double ti = static_cast<double>(p);
                const double ui = static_cast<double>(i);
                const double uid = static_cast<double>(i + static_cast<long>(d));
                const double dl = uid - ui;
                const double n_left = (j >= 1) ? N0[j - 1] : 0.0;
                const double term_l =
                    (dl > 0.0 && j >= 1) ? (ti - ui) / dl * n_left : 0.0;
                // right: (u_{i+1+d} - t)/(u_{i+1+d} - u_{i+1})
                const double ui1 = static_cast<double>(i + 1);
                const double ui1d = static_cast<double>(i + 1 + static_cast<long>(d));
                const double dr = ui1d - ui1;
                const double n_right = N0[j];
                const double term_r =
                    (dr > 0.0) ? (ui1d - ti) / dr * n_right : 0.0;
                N1[j] = term_l + term_r;
            }
            for (std::size_t j = 0; j < kMaxDegree + 2; ++j)
                N0[j] = N1[j];
        }
        for (std::size_t j = 0; j <= p; ++j) w[j] = N0[j];
    }

    std::size_t p_{1};
    std::vector<double> u_{0.0, 1.0};
    std::vector<Vec> c_{};
    std::vector<double> w_{1.0, 1.0};

    // span_(t): the knot span k with u_k <= t < u_{k+1}, clamped to
    // [p, n-1]. Binary search on the non-decreasing knots.
    std::size_t span_(double t) const noexcept {
        const std::size_t n = c_.size();
        std::size_t lo = p_, hi = n;
        while (lo < hi) {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (u_[mid] <= t) lo = mid + 1;
            else hi = mid;
        }
        std::size_t k = lo - 1;
        if (k < p_) k = p_;
        if (k > n - 1) k = n - 1;
        return k;
    }

    // The static span/basis pair the fitting doors share (they
    // build splines whose knots are their own, not a member's).
    static std::size_t span_of_(const std::vector<double>& u,
                                std::size_t p, std::size_t n_ctrl,
                                double t) noexcept {
        std::size_t lo = p, hi = n_ctrl;
        while (lo < hi) {
            const std::size_t mid = lo + (hi - lo) / 2;
            if (u[mid] <= t) lo = mid + 1;
            else hi = mid;
        }
        std::size_t k = lo - 1;
        if (k < p) k = p;
        if (k > n_ctrl - 1) k = n_ctrl - 1;
        return k;
    }

    // basis_at_(u, p, k, t, out): the p+1 non-zero basis functions
    // N_{k-p}, …, N_k at t — the two-row triangular recursion
    // (Piegl–Tiller A2.2's basis variant). out[j] pairs with the
    // control point k-p+j. All rows sum to 1 on the domain's
    // interior — the partition of unity the TU pins.
    static void basis_at_(const std::vector<double>& u, std::size_t p,
                          std::size_t k, double t, double* out) noexcept {
        double N0[kMaxDegree + 2];
        double N1[kMaxDegree + 2];
        for (std::size_t j = 0; j < kMaxDegree + 2; ++j) N0[j] = 0.0;
        N0[0] = 1.0; // degree 0: the span's own indicator, index k
        for (std::size_t d = 1; d <= p; ++d) {
            for (std::size_t j = 0; j < kMaxDegree + 2; ++j) N1[j] = 0.0;
            // Local index j at degree d ↔ global function k-d+j.
            for (std::size_t j = 0; j <= d; ++j) {
                const std::size_t i = k - d + j;
                // Left term: (t - u_i)/(u_{i+d} - u_i) · N_i^{d-1}.
                // At degree d-1 the stack covers functions
                // k-(d-1) … k; global i = k-d+j sits at local j-1
                // (i - (k-d+1) = j-1).
                const double ui = u[i];
                const double uid = u[i + d];
                const double dl = uid - ui;
                const double n_left = (j >= 1) ? N0[j - 1] : 0.0;
                const double term_l =
                    (dl > 0.0 && j >= 1) ? (t - ui) / dl * n_left : 0.0;
                // Right term: (u_{i+d+1} - t)/(u_{i+d+1} - u_{i+1}) ·
                // N_{i+1}^{d-1} — local index j.
                const double ui1 = u[i + 1];
                const double ui1d = u[i + 1 + d];
                const double dr = ui1d - ui1;
                const double n_right = N0[j];
                const double term_r =
                    (dr > 0.0) ? (ui1d - t) / dr * n_right : 0.0;
                N1[j] = term_l + term_r;
            }
            for (std::size_t j = 0; j < kMaxDegree + 2; ++j)
                N0[j] = N1[j];
        }
        for (std::size_t j = 0; j <= p; ++j) out[j] = N0[j];
    }

    // homogeneous_at_: the projective row (A(t), w(t)) by de Boor.
    void homogeneous_at_(double t, double* a) const noexcept {
        const std::size_t k = span_(t);
        double s[(kDim + 1) * (kMaxDegree + 1)];
        for (std::size_t j = 0; j <= p_; ++j) {
            const std::size_t idx = k - p_ + j;
            for (std::size_t c = 0; c < kDim; ++c)
                s[j * (kDim + 1) + c] = w_[idx] * c_[idx][c];
            s[j * (kDim + 1) + kDim] = w_[idx];
        }
        for (std::size_t r = 1; r <= p_; ++r) {
            for (std::size_t j = p_; j >= r; --j) {
                const std::size_t idx = k - p_ + j;
                const double u_i = u_[idx];
                const double denom = u_[idx + p_ - r + 1] - u_i;
                const double beta =
                    (denom > 0.0) ? (t - u_i) / denom : 0.0;
                for (std::size_t c = 0; c <= kDim; ++c) {
                    const std::size_t row = j * (kDim + 1);
                    const std::size_t prev = (j - 1) * (kDim + 1);
                    s[row + c] = beta * s[row + c] +
                                 (1.0 - beta) * s[prev + c];
                }
            }
        }
        for (std::size_t c = 0; c <= kDim; ++c)
            a[c] = s[p_ * (kDim + 1) + c];
    }

    // hodograph_at_: de Boor one degree down on the derivative
    // controls Q_i = p·(W_{i+1} − W_i)/(u_{i+p+1} − u_{i+1}) (the
    // homogeneous rows' differences) — gives A'(t) and w'(t). The
    // hodograph's knots are the base vector with the FIRST and LAST
    // dropped (degree p-1, n-1 controls); its domain equals the
    // base's.
    void hodograph_at_(double t, double* q_out) const noexcept {
        const std::size_t n = c_.size();
        if (p_ == 0 || n < 2) {
            for (std::size_t c = 0; c <= kDim; ++c) q_out[c] = 0.0;
            return;
        }
        std::vector<double> hu(u_.begin() + 1, u_.end() - 1);
        const std::size_t hp = p_ - 1;
        const std::size_t hn = n - 1;
        std::vector<double> q(hn * (kDim + 1));
        for (std::size_t i = 0; i < hn; ++i) {
            const double denom = u_[i + p_ + 1] - u_[i + 1];
            const double f =
                (denom > 0.0) ? static_cast<double>(p_) / denom : 0.0;
            for (std::size_t c = 0; c < kDim; ++c)
                q[i * (kDim + 1) + c] =
                    f * (w_[i + 1] * c_[i + 1][c] - w_[i] * c_[i][c]);
            q[i * (kDim + 1) + kDim] = f * (w_[i + 1] - w_[i]);
        }
        const std::size_t k = span_of_(hu, hp, hn, t);
        double s[(kDim + 1) * (kMaxDegree + 1)];
        for (std::size_t j = 0; j <= hp; ++j) {
            const std::size_t idx = k - hp + j;
            for (std::size_t c = 0; c <= kDim; ++c)
                s[j * (kDim + 1) + c] = q[idx * (kDim + 1) + c];
        }
        for (std::size_t r = 1; r <= hp; ++r) {
            for (std::size_t j = hp; j >= r; --j) {
                const std::size_t idx = k - hp + j;
                const double u_i = hu[idx];
                const double denom = hu[idx + hp - r + 1] - u_i;
                const double beta =
                    (denom > 0.0) ? (t - u_i) / denom : 0.0;
                for (std::size_t c = 0; c <= kDim; ++c) {
                    const std::size_t row = j * (kDim + 1);
                    const std::size_t prev = (j - 1) * (kDim + 1);
                    s[row + c] = beta * s[row + c] +
                                 (1.0 - beta) * s[prev + c];
                }
            }
        }
        for (std::size_t c = 0; c <= kDim; ++c)
            q_out[c] = s[hp * (kDim + 1) + c];
    }
};

using BSpline2 = BSplineT<math::Vec2d>;
using BSpline3 = BSplineT<math::Vec3d>;

} // namespace CAD_0::brep

namespace CAD_0::brep {

// The fitting result, defined once the spline type is complete.
template <typename Vec>
struct FitResult {
    BSplineT<Vec> spline{};
    FitError error{};
};

} // namespace CAD_0::brep
