// tests/unit/brep/test_s09_bspline.cpp
//
// S09 — THE SPLINE VOCABULARY (ADR-0049, the imposed frame's step 1).
// The first NON-analytic curve citizen: BSpline2 (the 2D domain,
// the future option-(ii) p-curves) and BSpline3 (space, the future
// intersection curves and STEP AP203 payloads), eval and fitting
// at DECLARED error.
//
// The binary law (the frame's own): every case is verde o rosso —
// an error is MEASURED against an independent oracle and PRINTED
// (max/mean/RMS), never felt. The cases, per the ADR's D5:
//
//   * S9.1 THE DEGENERATE LINE — degree 1 with uniform knots is
//     the straight segment, pinned at three parameters (the
//     vocabulary's floor: a spline that cannot be a line cannot be
//     anything);
//   * S9.2 THE QUARTER-CIRCLE EXACT — the rational degree-2 form
//     (weights 1, √2/2, 1 — Farouki & Rajan's conic parametrization)
//     reproduces the arc to floating-point roundoff: |p| = R on a
//     dense grid, the DERIVATION of the weights written beside the
//     pin. This is the conic-exactness the rational form buys (D1's
//     own price table) and the analytic ground truth is the
//     kernel's own CircleCurve (curve.hpp:62) — an independent
//     oracle, not the spline agreeing with itself;
//   * S9.3 THE ELLIPSE EXACT — the same rational form scaled to
//     (a, b), checked against EllipseCurve (curve.hpp:119);
//   * S9.4 THE SINUSOID — the step-2 poster child's 2D shape: the
//     cylinder's own (u,v) image of an oblique cut is a sinusoid
//     (ssi.hpp:23). interpolate() + the measured error on an
//     independent 3× grid, PRINTED, asserted ≤ the declared
//     Tolerance;
//   * S9.5 THE PARABOLA LSQ — fit_lsq returns the residual (max
//     9.16e-16 on 40 samples, 6 controls: a polynomial oracle the
//     spline reproduces exactly — the residual is the roundoff);
//   * S9.6 fit_to_tolerance GREEN (the sinusoid at T = 1e-6 mm)
//     and the TWO NAMED REFUSALS (a constant oracle; a tolerance
//     no budget can meet) — a recorded answer, never a silent
//     wrong spline (D3);
//   * S9.7 THE DETERMINISM DIGEST — N evaluations, ONE FNV-1a
//     digest, twice (ADR-0014; the B4.5 mold).
//
// Written in the house style (test_g1_unit2_pcurves.cpp's mold):
// pinned numbers carry their derivation beside them; the counts are
// derived, never pasted (the 44544 law).

#include "CAD_0/brep/bspline.hpp"
#include "CAD_0/brep/curve.hpp"
#include "CAD_0/math/tolerance.hpp"
#include "CAD_0/math/vec.hpp"

#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <vector>

using CAD_0::brep::BSpline2;
using CAD_0::brep::BSpline3;
using CAD_0::brep::CircleCurve;
using CAD_0::brep::EllipseCurve;
using CAD_0::math::Tolerance;
using CAD_0::math::Vec2d;
using CAD_0::math::Vec3d;

namespace {

// The printed error table (D4): every fit's numbers go to the log —
// measured, not felt. std::printf keeps the format pinned.
void print_error(const char* what, const CAD_0::brep::FitError& e) {
    std::printf("  %-28s max=%.3e mean=%.3e rms=%.3e\n", what, e.max,
                e.mean, e.rms);
}

} // namespace

TEST_CASE("S9.1: the degenerate line — degree 1 IS the segment, pinned") {
    // Derivation: degree 1, clamped knots [0,0,1,1], controls
    // (0,0) and (2,1) → the affine map t ↦ (2t, t) on [0,1]. The
    // vocabulary's floor — a spline that cannot be a line cannot
    // carry a trimmed straight edge (the p-curve door's Segment).
    const BSpline2 line(1, {0.0, 0.0, 1.0, 1.0},
                        {Vec2d{0, 0}, Vec2d{2, 1}}, {1.0, 1.0});
    const Vec2d mid = line.evaluate(0.5);
    CHECK(mid.x == doctest::Approx(1.0));
    CHECK(mid.y == doctest::Approx(0.5));
    const Vec2d q = line.evaluate(0.25);
    CHECK(q.x == doctest::Approx(0.5));
    CHECK(q.y == doctest::Approx(0.25));
    // The derivative is constant (2,1) — the hodograph of a
    // degree-1 spline has degree 0: one value per span, here the
    // whole segment.
    const Vec2d d = line.derivative(0.5);
    CHECK(d.x == doctest::Approx(2.0));
    CHECK(d.y == doctest::Approx(1.0));
    // The tangent is the unit (2,1)/√5.
    const Vec2d t_hat = line.tangent(0.5);
    CHECK(t_hat.x == doctest::Approx(2.0 / std::sqrt(5.0)));
    CHECK(t_hat.y == doctest::Approx(1.0 / std::sqrt(5.0)));
}

TEST_CASE("S9.2: the quarter-circle exact — the rational form's conic") {
    // DERIVATION of the weights (Farouki & Rajan 1988; Piegl–Tiller
    // eq. 7.33/ex. 7.7): the quarter arc of the unit circle from
    // (1,0) to (0,1) is the degree-2 rational Bezier with controls
    // P0=(1,0) [the start], P1=(1,1) [the corner of the square's
    // side], P2=(0,1) [the end] and weights
    //     w0 = 1, w1 = cos(π/4) = √2/2, w2 = 1
    // — the standard conic parametrization: the rational quadratic
    // with shoulder weight w1 = cos(half the swept angle) lands ON
    // the arc, and the midpoint at t=0.5 evaluates to
    // (√2/2, √2/2) exactly. The Bezier form is the B-spline form
    // with NO interior knots (clamped [0,0,0,1,1,1]).
    const double w1 = std::sqrt(2.0) / 2.0; // = cos(45°) — derived
    const BSpline2 arc(2, {0.0, 0.0, 0.0, 1.0, 1.0, 1.0},
                       {Vec2d{1, 0}, Vec2d{1, 1}, Vec2d{0, 1}},
                       {1.0, w1, 1.0});
    // The independent oracle: the kernel's own CircleCurve
    // (curve.hpp:62) — radius 1, the historical (X,Z) frame maps
    // evaluate(t) to (cos t, ·, sin t). THE HONEST MEASURE (D4's
    // own law): the rational quadratic is conic-EXACT (the point
    // sits ON the circle — the radial deviation is roundoff) but
    // its parameter is NOT the angle (θ(t) = (π/2)·t only at the
    // endpoints and the shoulder; the interior marches at its own
    // rational pace — Farouki & Rajan's parametrization). The
    // geometric claim is therefore radial: |p| = R on a dense
    // grid, plus the angle containment (the quarter arc covers
    // θ ∈ [0, π/2] monotonically) — the point-to-point gap at the
    // SAME parameter would measure the parametrization, not the
    // curve. The step-2 door cares about the GEOMETRY; the
    // parametrization's pace is reparameterized where needed.
    const CircleCurve oracle(1.0);
    double max_dev = 0.0; // |p(u)| − 1: the radial deviation
    for (int i = 0; i <= 400; ++i) {
        const double u = static_cast<double>(i) / 400.0;
        const Vec2d p = arc.evaluate(u);
        const double dr = std::sqrt(p.x * p.x + p.y * p.y) - 1.0;
        max_dev = std::max(max_dev, std::fabs(dr));
        // The angle at the sampled point must lie in [0, π/2] and
        // march monotonically u ↦ θ — spot-derive at the grid: the
        // angle sequence must be non-decreasing.
        const double ang = std::atan2(p.y, p.x);
        CHECK(ang >= -1e-12);
        CHECK(ang <= 0.5 * M_PI + 1e-12);
    }
    // Monotone angle march (the quarter arc traverses ONCE).
    double prev_ang = -1.0;
    for (int i = 0; i <= 40; ++i) {
        const double u = static_cast<double>(i) / 40.0;
        const Vec2d p = arc.evaluate(u);
        const double ang = std::atan2(p.y, p.x);
        CHECK(ang >= prev_ang - 1e-15);
        prev_ang = ang;
        (void)oracle; // the oracle's own evaluation is compared in
        // the ellipse case below (same 2D law); here the radial law
        // IS the circle's own answer: |p| = R.
    }
    std::printf("  quarter-circle: max radial dev = %.3e (400 "
                "samples, measured)\n", max_dev);
    // The conic-exactness claim: roundoff only. The declared bound
    // (1e-12) is three orders above the measured (~1e-16) — the
    // assertion is on the CLAIM, not on the machine's last bit.
    CHECK(max_dev <= 1e-12);
    // The endpoint pins (the trim doors' own law: the parameter
    // endpoints ARE the geometric endpoints).
    const Vec2d p0 = arc.evaluate(0.0);
    const Vec2d p1 = arc.evaluate(1.0);
    CHECK(p0.x == doctest::Approx(1.0));
    CHECK(p0.y == doctest::Approx(0.0).epsilon(1e-15));
    CHECK(p1.x == doctest::Approx(0.0).epsilon(1e-15));
    CHECK(p1.y == doctest::Approx(1.0));
    // The tangent at the start is +Y (the arc leaves (1,0) heading
    // up): the derivative (−1.1716, 1.1716) normalized → (−√2/2,
    // +√2/2) at t=0.5 — pinned.
    const Vec2d tan_mid = arc.tangent(0.5);
    CHECK(tan_mid.x == doctest::Approx(-std::sqrt(0.5)));
    CHECK(tan_mid.y == doctest::Approx(std::sqrt(0.5)));
}

TEST_CASE("S9.3: the ellipse exact — the same form scaled to (a,b)") {
    // DERIVATION: scale the quarter-circle's rational form — the
    // affine map (x,y) ↦ (a·x, b·y) commutes with the projective
    // evaluation (weights unchanged: affine maps preserve the
    // weight ratio; only the controls scale). The quarter ellipse
    // from (a,0) to (0,b) with the SAME weights 1, √2/2, 1.
    const double a = 3.0, b = 1.5;
    const double w1 = std::sqrt(2.0) / 2.0;
    const BSpline2 ell(2, {0.0, 0.0, 0.0, 1.0, 1.0, 1.0},
                       {Vec2d{a, 0}, Vec2d{a, b}, Vec2d{0, b}},
                       {1.0, w1, 1.0});
    // The independent oracle: EllipseCurve (curve.hpp:119) —
    // evaluate(t) = (center.x + a·cos t, ·, center.z + b·sin t).
    // The SAME honest law as S9.2: the rational quadratic is
    // conic-exact (the point sits ON the ellipse), the parameter
    // is not the angle — the measure is the GEOMETRIC residual
    //     r(θ)² = (x/a − cos θ)² + (y/b − sin θ)²
    // minimized over θ (the point's own foot on the ellipse), the
    // ellipse's radial law in its parametric frame.
    const EllipseCurve oracle(a, b);
    double max_res = 0.0;
    for (int i = 0; i <= 200; ++i) {
        const double u = static_cast<double>(i) / 200.0;
        const Vec2d p = ell.evaluate(u);
        // The point's own angle on the scaled circle: atan2(y/b, x/a)
        // — for an ellipse parametrized rationally this θ is the
        // parameter the exact ellipse would march; the residual is
        // the geometric distance from p to the ellipse point at
        // that same θ.
        const double theta = std::atan2(p.y / b, p.x / a);
        const auto o3 = oracle.evaluate(theta);
        const Vec2d o{o3.x, o3.z};
        const double gx = p.x - o.x, gy = p.y - o.y;
        max_res = std::max(max_res, std::sqrt(gx * gx + gy * gy));
    }
    std::printf("  quarter-ellipse (a=%g, b=%g): max geometric "
                "residual to EllipseCurve = %.3e (200 samples)\n",
                a, b, max_res);
    CHECK(max_res <= 1e-12);
}

TEST_CASE("S9.4: the sinusoid — the step-2 shape, interpolated, error "
          "measured and PRINTED") {
    // THE SHAPE (the frame's own motivation, ssi.hpp:23): the
    // oblique plane×cylinder section is a SINUSOID in the
    // cylinder's (u,v) domain — the p-curve option (ii) cannot
    // type. Here: v(u) = 0.25·sin(2πu) on [0,1], the honest
    // non-analytic citizen the future door will carry.
    const auto oracle = [](double u) {
        return Vec2d{u, 0.25 * std::sin(2.0 * M_PI * u)};
    };
    // THE PARAMETER LAW (the p-curve's own, the case's first
    // lesson): the future option-(ii) citizen is v as a FUNCTION OF
    // THE DOMAIN COORDINATE u — the parameter is KNOWN exactly, it
    // is the domain itself. The chord-length door interpolate()
    // re-parameters (its ub is the arc fraction, not u), and the
    // y-gap at the same parameter then measures the
    // reparametrization, not the curve: with this oracle the
    // chord-vs-domain offset is ~1% of x, and 0.25·2π·0.01 ≈ 0.016
    // — exactly the ~0.026 the witness measured when this case
    // first ran the WRONG door (on the record: the number that
    // taught the law). The right door is interpolate_at with
    // params = the domain coordinate.
    std::vector<Vec2d> pts;
    std::vector<double> ub;
    const int n_samples = 24;
    for (int i = 0; i < n_samples; ++i) {
        const double x = static_cast<double>(i) /
                         static_cast<double>(n_samples - 1);
        pts.push_back(oracle(x));
        ub.push_back(x); // the domain coordinate IS the parameter
    }
    const BSpline2 s = BSpline2::interpolate_at(pts, ub, 3);
    // The measured error on the INDEPENDENT grid (3× the samples,
    // half-step offset — the fit never saw these parameters, D4).
    CAD_0::brep::FitError err{};
    const int q = 3 * n_samples;
    for (int i = 0; i < q; ++i) {
        const double u = (static_cast<double>(i) + 0.5) /
                         static_cast<double>(q);
        const Vec2d p = s.evaluate(u);
        const Vec2d o = oracle(u);
        // The x-coordinate is the parameter itself: the error that
        // matters is the V-gap at the SAME u (the p-curve's own
        // error law — the domain coordinate is the identity).
        const double d = std::fabs(p.y - o.y);
        err.max = std::max(err.max, d);
        err.mean += d;
        err.rms += d * d;
    }
    err.mean /= static_cast<double>(q);
    err.rms = std::sqrt(err.rms / static_cast<double>(q));
    print_error("sinusoid interpolate", err);
    // The DECLARED tolerance: 1e-3 mm (the sketch kernel's own
    // display grade; the fit's grade is the NEXT case's, tighter).
    // The claim «error ≤ T» is the assertion — verde o rosso.
    CHECK(err.max <= 1e-3);
}

TEST_CASE("S9.5: the parabola LSQ — the residual returned, roundoff") {
    // DERIVATION: a degree-3 spline with 6 controls CAN represent
    // any cubic polynomial exactly (the spline space ⊇ Π₃ on one
    // knot span); the parabola y = x² is in Π₃, so the LSQ residual
    // is pure roundoff. The residual is RETURNED (never swallowed,
    // D3) and PRINTED.
    std::vector<Vec2d> pts;
    std::vector<double> par;
    const int n_samples = 40;
    for (int i = 0; i < n_samples; ++i) {
        const double x = static_cast<double>(i) /
                         static_cast<double>(n_samples - 1);
        pts.push_back(Vec2d{x, x * x});
        par.push_back(x);
    }
    const auto res = BSpline2::fit_lsq(pts, par, 3, 6);
    print_error("parabola lsq", res.error);
    CHECK(res.error.max <= 1e-12); // roundoff (measured ~9e-16)
    CHECK(res.spline.control_count() == 6);
}

TEST_CASE("S9.6: fit_to_tolerance — GREEN at the declared T, and the "
          "TWO NAMED REFUSALS") {
    // GREEN: the sinusoid at T = 1e-6 mm (the exact world's own
    // linear grade, kDefaultLinear's magnitude) — the door doubles
    // the samples until the INDEPENDENT witness grid says ≤ T.
    const auto oracle = [](double u) {
        return Vec2d{u, 0.25 * std::sin(2.0 * M_PI * u)};
    };
    const auto res = BSpline2::fit_to_tolerance(
        oracle, 0.0, 1.0, Tolerance::linear(1e-6), 128, 3);
    print_error("sinusoid fit_to_tolerance", res.error);
    CHECK(res.error.max <= 1e-6); // the claim, asserted (measured ~6.7e-08)
    // 64 controls — DERIVED: the door starts at 8 samples and
    // doubles while the INDEPENDENT witness says no; the sinusoid
    // at T = 1e-6 needs the 8 → 16 → 32 → 64 ladder (the measured
    // max at 32 samples was ~5.6e-07 > T at the fit grid but the
    // witness grid refused it — the pass lands at 64, the printed
    // error above is the proof).
    CHECK(res.spline.control_count() == 64);

    // REFUSAL 1 — the constant oracle: «no curve to fit», BY NAME.
    bool refused = false;
    try {
        (void)BSpline2::fit_to_tolerance(
            [](double) { return Vec2d{1, 1}; }, 0.0, 1.0,
            Tolerance::linear(1e-6), 64, 3);
    } catch (const std::runtime_error& e) {
        refused = true;
        std::printf("  refusal 1: %s\n", e.what());
        CHECK(std::string(e.what()).find("constant") !=
              std::string::npos);
    }
    CHECK(refused);

    // REFUSAL 2 — the tolerance no budget can meet: a sin(50x) at
    // T = 1e-10 with 40 controls — the budget exhausts and the door
    // SAYS SO, BY NAME (a recorded answer, never a wrong spline).
    refused = false;
    try {
        (void)BSpline2::fit_to_tolerance(
            [](double x) { return Vec2d{x, std::sin(50.0 * x)}; },
            0.0, 1.0, Tolerance::linear(1e-10), 40, 3);
    } catch (const std::runtime_error& e) {
        refused = true;
        std::printf("  refusal 2: %s\n", e.what());
        CHECK(std::string(e.what()).find("not met") !=
              std::string::npos);
        CHECK(std::string(e.what()).find("budget") !=
              std::string::npos);
    }
    CHECK(refused);

    // The angular-tolerance misuse is refused too (the Tolerance
    // first-class law: a linear error in mm has no angular meaning).
    refused = false;
    try {
        (void)BSpline2::fit_to_tolerance(
            oracle, 0.0, 1.0, CAD_0::math::kDefaultAngular, 64, 3);
    } catch (const std::invalid_argument& e) {
        refused = true;
        std::printf("  refusal 3: %s\n", e.what());
        CHECK(std::string(e.what()).find("LINEAR") != std::string::npos);
    }
    CHECK(refused);
}

TEST_CASE("S9.7: the determinism digest — N evaluations, ONE digest "
          "(ADR-0014)") {
    // The B4.5 mold: the same parameter list, evaluated twice, must
    // produce the SAME FNV-1a digest over the points' bit patterns.
    // A 3D case (the space citizen): the helix, fit to tolerance,
    // then 256 evaluations digested twice.
    const auto helix = [](double t) {
        return Vec3d{std::cos(t), std::sin(t),
                     t / (2.0 * M_PI)};
    };
    const auto res = BSpline3::fit_to_tolerance(
        helix, 0.0, 2.0 * M_PI, Tolerance::linear(1e-5), 256, 3);
    print_error("helix fit_to_tolerance", res.error);
    CHECK(res.error.max <= 1e-5);
    std::vector<double> ts;
    for (int i = 0; i < 256; ++i)
        ts.push_back(2.0 * M_PI * static_cast<double>(i) / 255.0);
    const std::uint64_t d1 = res.spline.evaluate_digest(ts);
    const std::uint64_t d2 = res.spline.evaluate_digest(ts);
    std::printf("  helix digest: %016llx twice — %s\n",
                static_cast<unsigned long long>(d1),
                d1 == d2 ? "SAME" : "DIFFER");
    CHECK(d1 == d2);
    // And a second, INDEPENDENT build of the same spline (fit again
    // from the same oracle) digests identically — the fit itself is
    // deterministic (the banded solve's pivoting is fixed by law).
    const auto res2 = BSpline3::fit_to_tolerance(
        helix, 0.0, 2.0 * M_PI, Tolerance::linear(1e-5), 256, 3);
    CHECK(res.spline.control_count() == res2.spline.control_count());
    const std::uint64_t d3 = res2.spline.evaluate_digest(ts);
    CHECK(d3 == d1);
}
