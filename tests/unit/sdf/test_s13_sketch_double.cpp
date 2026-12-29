// tests/unit/sdf/test_s13_sketch_double.cpp
//
// S13 — THE SKETCH STORAGE IN DOUBLE (the frame's step 5, item c).
//
// The recipe's parameters (SketchSegment/Circle/Arc: points, radii,
// angles) are stored as double; the solver's store is lossless. THE
// BINARY PIN (A9): a closed solve of the house — golden 1's triangle
// and golden 2's tangent — re-evaluated ON THE STORED RECIPE by an
// independent residual, ≤ 1e-12 relative. A float32 store cannot
// produce it: the same residual on the recipe quantized to float32
// (the store before S13) is measured here and sits above the pin.
//
//   A8  the storage class, pinned at compile time (double, all of it)
//       and the solver header's text (no float declaration);
//   A9  the residual ≤ 1e-12 relative on the stored recipe; the
//       float32 witness above the pin, both numbers printed;
//   the determinism leg: N solves, bit-identical doubles.
//
// The SDF world's float classes (Halfplane2D, Disc2D, SDFSample2D,
// the certificate) are the named exceptions, consumed through the
// declared demotion (to_field) — not this TU's subject.

#include <doctest/doctest.h>

#include "CAD_0/sdf/sketch_entities.hpp"
#include "CAD_0/sdf/sketch_solver.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

namespace {

namespace sdf = CAD_0::sdf;
using sdf::SketchChain;
using sdf::SketchConstraint;
using sdf::SketchEntity;
using sdf::SketchSolveModel;
using sdf::SketchSolveResult;
using sdf::SketchSolveStatus;
using CAD_0::math::Vec2d;

constexpr double kPin = 1e-12; // relative — the S13 residual pin (A9)
constexpr sdf::SketchEnd kS = sdf::SketchEnd::Start;
constexpr sdf::SketchEnd kE = sdf::SketchEnd::End;

// --- the storage class (A8): double, all of it ------------------------------
static_assert(std::is_same_v<decltype(sdf::SketchSegment::a), Vec2d> &&
                  std::is_same_v<decltype(sdf::SketchSegment::b), Vec2d>,
              "S13 A8: the segment's endpoints are stored as double");
static_assert(std::is_same_v<decltype(sdf::SketchCircle::center), Vec2d> &&
                  std::is_same_v<decltype(sdf::SketchCircle::radius), double>,
              "S13 A8: the circle's payload is stored as double");
static_assert(std::is_same_v<decltype(sdf::SketchArc::center), Vec2d> &&
                  std::is_same_v<decltype(sdf::SketchArc::radius), double> &&
                  std::is_same_v<decltype(sdf::SketchArc::start_angle), double> &&
                  std::is_same_v<decltype(sdf::SketchArc::sweep), double>,
              "S13 A8: the arc's payload is stored as double");

// --- the two constructions of the house (the solver TU's goldens 1 and 2) ----

std::vector<SketchChain> drawn_triangle() {
    return {SketchChain{{
        sdf::sketch_segment({0.10, 0.05}, {4.15, -0.05}, true),
        sdf::sketch_segment({4.10, 0.02}, {0.05, 3.10}, true),
        sdf::sketch_segment({0.08, 3.15}, {0.12, -0.02}, true),
    }}};
}

std::vector<SketchConstraint> triangle_constraints() {
    return {
        sdf::constraint_coincidence({{0, 0}, kE}, {{0, 1}, kS}),
        sdf::constraint_coincidence({{0, 1}, kE}, {{0, 2}, kS}),
        sdf::constraint_coincidence({{0, 2}, kE}, {{0, 0}, kS}),
        sdf::constraint_length({0, 0}, 4.0),
        sdf::constraint_length({0, 1}, 5.0),
        sdf::constraint_length({0, 2}, 3.0),
        sdf::constraint_pin({{0, 0}, 0}, 0.0),
        sdf::constraint_pin({{0, 0}, 1}, 0.0),
        sdf::constraint_pin({{0, 0}, 3}, 0.0),
    };
}

std::vector<SketchChain> drawn_tangent() {
    return {SketchChain{{
        sdf::sketch_segment({2.20, 0.10}, {1.90, 5.10}, true),
        sdf::sketch_circle({-0.05, 2.45}, 2.10, true),
    }}};
}

SketchSolveResult solve(const std::vector<SketchChain>& drawn,
                        const std::vector<SketchConstraint>& cs) {
    SketchSolveModel m(drawn);
    for (const SketchConstraint& c : cs) REQUIRE(m.add_constraint(c).admitted);
    SketchSolveResult r = m.solve();
    REQUIRE(r.status == SketchSolveStatus::Solved);
    return r;
}

// --- the independent residual, ON THE STORED RECIPE -------------------------
//
// Each constraint re-evaluated from the recipe's own stored numbers,
// never through the solver's assembly: the absolute residual over the
// constraint's own scale (its value, or the sketch's size for the
// coincidences and the tangency). The maximum over the set is THE
// residual of the solve.

Vec2d endpoint(const SketchChain& c, sdf::SketchEntityRef ref, sdf::SketchEnd end) {
    const SketchEntity& e = c.entities.at(ref.entity);
    if (e.kind == SketchEntity::Kind::Segment)
        return end == kS ? e.segment.a : e.segment.b;
    return end == kS ? sdf::arc_start_point(e.arc) : sdf::arc_end_point(e.arc);
}

double param(const SketchChain& c, sdf::SketchParamRef p) {
    const SketchEntity& e = c.entities.at(p.entity.entity);
    const std::uint8_t field = p.field;
    switch (e.kind) {
    case SketchEntity::Kind::Segment:
        return field == 0 ? e.segment.a.x : field == 1 ? e.segment.a.y
             : field == 2 ? e.segment.b.x : e.segment.b.y;
    case SketchEntity::Kind::Circle:
        return field == 0 ? e.circle.center.x : field == 1 ? e.circle.center.y
                                                               : e.circle.radius;
    case SketchEntity::Kind::Arc:
        return field == 0 ? e.arc.center.x : field == 1 ? e.arc.center.y
             : field == 2 ? e.arc.radius : field == 3 ? e.arc.start_angle
                                                         : e.arc.sweep;
    }
    return 0.0;
}

double residual(const std::vector<SketchChain>& chains, const SketchConstraint& c) {
    const SketchChain& chain = chains.at(c.a.entity.chain);
    double scale = 1.0;
    double f = 0.0;
    switch (c.kind) {
    case SketchConstraint::Kind::Coincidence: {
        const Vec2d p = endpoint(chains.at(c.a.entity.chain), c.a.entity, c.a.end);
        const Vec2d q = endpoint(chains.at(c.b.entity.chain), c.b.entity, c.b.end);
        f = (p - q).length();
        scale = std::max(scale, c.value);
        break;
    }
    case SketchConstraint::Kind::Length: {
        const sdf::SketchSegment& s = chain.entities.at(c.ea.entity).segment;
        f = std::abs((s.b - s.a).length() - c.value);
        scale = std::max(1.0, std::abs(c.value));
        break;
    }
    case SketchConstraint::Kind::Radius: {
        const SketchEntity& e = chain.entities.at(c.ea.entity);
        const double r = e.kind == SketchEntity::Kind::Circle ? e.circle.radius : e.arc.radius;
        f = std::abs(r - c.value);
        scale = std::max(1.0, std::abs(c.value));
        break;
    }
    case SketchConstraint::Kind::Distance: {
        const Vec2d p = endpoint(chains.at(c.a.entity.chain), c.a.entity, c.a.end);
        const Vec2d q = endpoint(chains.at(c.b.entity.chain), c.b.entity, c.b.end);
        f = std::abs((p - q).length() - c.value);
        scale = std::max(1.0, std::abs(c.value));
        break;
    }
    case SketchConstraint::Kind::Pin:
        f = std::abs(param(chains.at(c.pin.entity.chain), c.pin) - c.value);
        scale = std::max(1.0, std::abs(c.value));
        break;
    case SketchConstraint::Kind::Parallel:
    case SketchConstraint::Kind::Perpendicular: {
        const sdf::SketchSegment& p = chain.entities.at(c.ea.entity).segment;
        const sdf::SketchSegment& q = chains.at(c.eb.chain).entities.at(c.eb.entity).segment;
        const Vec2d dp = (p.b - p.a).normalized();
        const Vec2d dq = (q.b - q.a).normalized();
        // Angular rows: the unit cross (parallel) or the unit dot
        // (perpendicular) — dimensionless, the scale is 1.
        f = c.kind == SketchConstraint::Kind::Parallel
                ? std::abs(dp.x * dq.y - dp.y * dq.x)
                : std::abs(dp.x * dq.x + dp.y * dq.y);
        break;
    }
    case SketchConstraint::Kind::Tangent: {
        const sdf::SketchSegment& s = chain.entities.at(c.ea.entity).segment;
        const SketchEntity& e = chains.at(c.eb.chain).entities.at(c.eb.entity);
        const double r = e.kind == SketchEntity::Kind::Circle ? e.circle.radius : e.arc.radius;
        const Vec2d d = s.b - s.a;
        const double len = d.length();
        const Vec2d nh{-d.y / len, d.x / len};
        const Vec2d u = (e.kind == SketchEntity::Kind::Circle ? e.circle.center : e.arc.center) - s.a;
        const double sd = u.x * nh.x + u.y * nh.y;
        f = std::abs(sd - static_cast<double>(c.case_bit) * r);
        scale = std::max(1.0, r);
        break;
    }
    }
    return f / scale;
}

double max_residual(const std::vector<SketchChain>& chains, const std::vector<SketchConstraint>& cs) {
    double worst = 0.0;
    for (const SketchConstraint& c : cs) worst = std::max(worst, residual(chains, c));
    return worst;
}

// The recipe as the store BEFORE S13 kept it: every field quantized to
// float32 — the witness the pin has to refuse.
std::vector<SketchChain> through_float32(const std::vector<SketchChain>& chains) {
    const auto f = [](double v) { return static_cast<double>(static_cast<float>(v)); };
    const auto f2 = [&](const Vec2d& p) { return Vec2d{f(p.x), f(p.y)}; };
    std::vector<SketchChain> out = chains;
    for (SketchChain& c : out)
        for (SketchEntity& e : c.entities) {
            switch (e.kind) {
            case SketchEntity::Kind::Segment:
                e.segment.a = f2(e.segment.a);
                e.segment.b = f2(e.segment.b);
                break;
            case SketchEntity::Kind::Circle:
                e.circle.center = f2(e.circle.center);
                e.circle.radius = f(e.circle.radius);
                break;
            case SketchEntity::Kind::Arc:
                e.arc.center = f2(e.arc.center);
                e.arc.radius = f(e.arc.radius);
                e.arc.start_angle = f(e.arc.start_angle);
                e.arc.sweep = f(e.arc.sweep);
                break;
            }
        }
    return out;
}

bool same_bits(const std::vector<SketchChain>& a, const std::vector<SketchChain>& b) {
    const auto d = [](double x, double y) { return std::memcmp(&x, &y, 8) == 0; };
    if (a.size() != b.size()) return false;
    for (std::size_t c = 0; c < a.size(); ++c) {
        if (a[c].entities.size() != b[c].entities.size()) return false;
        for (std::size_t i = 0; i < a[c].entities.size(); ++i) {
            const SketchEntity& x = a[c].entities[i];
            const SketchEntity& y = b[c].entities[i];
            if (x.kind != y.kind) return false;
            switch (x.kind) {
            case SketchEntity::Kind::Segment:
                if (!(d(x.segment.a.x, y.segment.a.x) && d(x.segment.a.y, y.segment.a.y) &&
                      d(x.segment.b.x, y.segment.b.x) && d(x.segment.b.y, y.segment.b.y)))
                    return false;
                break;
            case SketchEntity::Kind::Circle:
                if (!(d(x.circle.center.x, y.circle.center.x) && d(x.circle.center.y, y.circle.center.y) &&
                      d(x.circle.radius, y.circle.radius)))
                    return false;
                break;
            case SketchEntity::Kind::Arc:
                if (!(d(x.arc.center.x, y.arc.center.x) && d(x.arc.center.y, y.arc.center.y) &&
                      d(x.arc.radius, y.arc.radius) && d(x.arc.start_angle, y.arc.start_angle) &&
                      d(x.arc.sweep, y.arc.sweep)))
                    return false;
                break;
            }
        }
    }
    return true;
}

std::string read_file(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

} // namespace

TEST_CASE("S13 A8: the sketch storage is double - the classes pinned, the solver header without a float") {
    // The solver's own header: no float declaration outside its comments —
    // the whole solve, the store and the classification read the recipe's
    // double. (The SDF fields' float classes live in sketch_entities.hpp
    // and sketch_profile.hpp: the named exceptions, consumed through
    // to_field — not this pin's subject.)
    const std::string text =
        read_file(std::filesystem::path(CAD_0_SOURCE_DIR) / "core" / "sdf" / "include" / "CAD_0" /
                  "sdf" / "sketch_solver.hpp");
    std::istringstream lines(text);
    std::string line;
    std::size_t n = 0;
    while (std::getline(lines, line)) {
        ++n;
        const std::string code = line.substr(0, line.find("//"));
        if (code.find("float") != std::string::npos && code.find("to_field") == std::string::npos)
            FAIL("sketch_solver.hpp line ", n, " declares a float: ", line);
    }
}

TEST_CASE("S13 A9: golden 1's triangle - the residual on the STORED recipe is <= 1e-12 relative") {
    const auto cs = triangle_constraints();
    const SketchSolveResult r = solve(drawn_triangle(), cs);

    // THE RESIDUAL ON THE STORED RECIPE (the solver's exit_params and the
    // stored chains are the same numbers now — the store is lossless).
    const double stored = max_residual(r.chains, cs);
    const double f32 = max_residual(through_float32(r.chains), cs); // as the float32 store kept it
    std::printf("  S13 triangle: residual on the stored double recipe = %.3e; on the float32-quantized recipe = %.3e (relative)\n",
                stored, f32);
    CHECK(stored <= kPin);
    // The identity triangle lands on float-exact coordinates (0, 4, 3):
    // the float32 store could hold THIS one (its residual equals the
    // double's). The witness that separates the two stores is golden 2,
    // whose solved values no float32 can carry.
    CHECK(f32 <= kPin);

    // The store IS the solver's exit: the stored chains and exit_params
    // agree to the last bit on every parameter.
    REQUIRE(r.exit_params.size() == 12);
    const SketchEntity& s0 = r.chains[0].entities[0];
    CHECK(s0.segment.a.x == r.exit_params[0]);
    CHECK(s0.segment.a.y == r.exit_params[1]);
    CHECK(s0.segment.b.x == r.exit_params[2]);
    CHECK(s0.segment.b.y == r.exit_params[3]);

    // The determinism leg, on the doubles: ten solves, bit-identical.
    for (int i = 0; i < 10; ++i) {
        const SketchSolveResult again = solve(drawn_triangle(), cs);
        CHECK(same_bits(r.chains, again.chains));
    }
}

TEST_CASE("S13 A9: golden 2's tangent - the residual on the STORED recipe is <= 1e-12 relative") {
    const auto drawn = drawn_tangent();
    const int bit = sdf::derive_tangent_case_bit(drawn, {0, 0}, {0, 1});
    const std::vector<SketchConstraint> cs = {
        sdf::constraint_tangent({0, 0}, {0, 1}, bit),
        sdf::constraint_radius({0, 1}, 2.0),
    };
    const SketchSolveResult r = solve(drawn, cs);
    const double stored = max_residual(r.chains, cs);
    const double f32 = max_residual(through_float32(r.chains), cs);
    std::printf("  S13 tangent: residual on the stored double recipe = %.3e; on the float32-quantized recipe = %.3e (relative)\n",
                stored, f32);
    CHECK(stored <= kPin);
    CHECK(f32 > kPin);
    // The radius, exactly the constraint's value at the double's own
    // resolution (the store no longer rounds it to float32).
    CHECK(std::abs(r.chains[0].entities[1].circle.radius - 2.0) <= 4e-16);
}
