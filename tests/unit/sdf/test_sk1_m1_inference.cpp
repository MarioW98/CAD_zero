// tests/unit/sdf/test_sk1_m1_inference.cpp
//
// SK1 m1 — THE GESTURE'S INFERENCE (ADR-0055): the pure function of
// sketch_inference.hpp, headless — no Qt, no canvas. The canvas
// consumes it; here it is judged on its own: the notable points and
// their fixed order, the snap in PIXELS (the boundary included, ties
// to the order, never to the input), the coincidences the vocabulary
// owns pre-admitted at the gesture, every declined proposal named,
// the H/V band at its edges (a VALUE — the axes family is queued),
// and the determinism of the recipe two identical gestures leave.
//
// RED-FIRST, demonstrated WITHIN the green file (the protocol of
// always, ADR-0034 D4 / ADR-0035 D5 — the sketch solver's own TU
// precedent): two NAIVE counterproofs, each captured and asserted —
//   (a) a snap by FLOAT EQUALITY loses the contact a hand makes (the
//       pointer 3 px off the endpoint): the start stays 0.05 off,
//       far outside the solver's band — the pixel band catches it;
//   (b) an inference that adds EVERY proposal over-constrains: the
//       rectangle with both corners on endpoints refuses as a WHOLE
//       at the second corner's coincidence (the macro's atomicity
//       rule) — the real inference declines that one by name and the
//       rectangle lands.
//
// THE TWO WORLDS, pinned: kSnapPointPx is the display world's (pixels,
// through the view's scale); kSolveEpsLin is the solver's. The snap
// decision never reads the solver's band — a pointer 1e-4 off an
// endpoint is OUTSIDE ε_solve^lin and INSIDE the radius: the snap is
// what makes the authored coincidence hold.
//
// Digests here are BUILD-against-BUILD (two gestures in one run): no
// byte is pinned that the S13 double migration could move (ADR-0035
// D5's rebuild-and-compare).
#include <doctest/doctest.h>

#include "CAD_0/sdf/sketch_inference.hpp"
#include "CAD_0/sdf/sketch_solver.hpp"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using namespace CAD_0::sdf;
using CAD_0::math::Vec2d;

namespace {

constexpr double kPx = 1.0 / 60.0;  // world units per pixel at 60 px/unit
constexpr SketchEnd kS = SketchEnd::Start;
constexpr SketchEnd kE = SketchEnd::End;

// Two open chains, far apart: the snap's material and the chain rule.
std::vector<SketchChain> two_segments() {
    return {SketchChain{{sketch_segment({0.0, 0.0}, {2.0, 0.0}, true)}},
            SketchChain{{sketch_segment({5.0, 5.0}, {7.0, 5.0}, true)}}};
}

SketchGesture segment_gesture(double ax, double ay, double bx, double by) {
    SketchGesture g;
    g.kind = SketchGesture::Kind::Segment;
    g.ax = ax;
    g.ay = ay;
    g.bx = bx;
    g.by = by;
    return g;
}

std::size_t count_kind(const std::vector<NotablePoint>& pts,
                       NotableKind k) {
    std::size_t n = 0;
    for (const NotablePoint& p : pts)
        if (p.kind == k) ++n;
    return n;
}

// --- the recipe digest (BUILD against BUILD: two gestures, one run) ------

std::uint64_t fnv1a64(const std::string& s) {
    std::uint64_t h = 0xcbf29ce484222325ull;
    for (const char c : s) {
        h ^= static_cast<std::uint64_t>(static_cast<unsigned char>(c));
        h *= 0x100000001b3ull;
    }
    return h;
}

void feed(std::string& out, double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.17g", v);
    out += buf;
    out += '|';
}

void feed_ref(std::string& out, const SketchEntityRef& r) {
    out += std::to_string(r.chain) + "," + std::to_string(r.entity) + "|";
}

void feed_point(std::string& out, const SketchPointRef& p) {
    feed_ref(out, p.entity);
    out += (p.end == SketchEnd::End ? "E" : "S");
}

std::uint64_t recipe_digest(const GestureInference& inf) {
    std::string s = "chain " + std::to_string(inf.chain_target) + "\n";
    for (const SketchEntity& e : inf.entities) {
        switch (e.kind) {
        case SketchEntity::Kind::Segment:
            s += "seg ";
            feed(s, e.segment.a.x);
            feed(s, e.segment.a.y);
            feed(s, e.segment.b.x);
            feed(s, e.segment.b.y);
            s += e.segment.interior_left ? "L" : "R";
            break;
        case SketchEntity::Kind::Circle:
            s += "cir ";
            feed(s, e.circle.center.x);
            feed(s, e.circle.center.y);
            feed(s, e.circle.radius);
            s += e.circle.hole ? "H" : "D";
            break;
        case SketchEntity::Kind::Arc:
            s += "arc ";
            feed(s, e.arc.center.x);
            feed(s, e.arc.center.y);
            feed(s, e.arc.radius);
            feed(s, e.arc.start_angle);
            feed(s, e.arc.sweep);
            s += e.arc.hole ? "H" : "D";
            break;
        }
        s += '\n';
    }
    for (const SketchConstraint& c : inf.constraints) {
        s += std::to_string(static_cast<int>(c.kind)) + " ";
        feed_point(s, c.a);
        s += " ";
        feed_point(s, c.b);
        s += " ";
        feed_ref(s, c.ea);
        feed_ref(s, c.eb);
        feed(s, c.value);
        s += std::to_string(c.case_bit) + " ";
        feed_ref(s, c.pin.entity);
        s += std::to_string(c.pin.field);
        s += '\n';
    }
    return fnv1a64(s);
}

// --- the NAIVE counterproofs' own machinery -------------------------------

// (a) The snap by float equality — no band: only a pointer EXACTLY on
// the point lands (the version that loses a hand's contact).
const NotablePoint* naive_exact_snap(const std::vector<NotablePoint>& pts,
                                     double x, double y) {
    for (const NotablePoint& p : pts)
        if (p.x == x && p.y == y) return &p;
    return nullptr;
}

} // namespace

// ===========================================================================
// THE NOTABLE POINTS — the landmarks, in the fixed order
// ===========================================================================

TEST_CASE("SK1-m1 the notable points: every entity's landmarks in the fixed "
          "order — chain, entity, kind") {
    const Vec2d c{5.0, 0.0};
    const Vec2d ac{0.0, 5.0};
    std::vector<SketchChain> chains = {
        SketchChain{{
            sketch_segment({0.0, 0.0}, {2.0, 0.0}, true),
            sketch_circle(c, 1.0, false),
            sketch_arc(ac, 1.0, false, 0.0, kTwoPi / 4.0),
        }},
    };
    const std::vector<NotablePoint> pts = notable_points(chains);
    // 3 (the segment) + 5 (the circle) + 5 (the arc: start, end,
    // centre, midpoint, the one quadrant inside the sweep).
    REQUIRE(pts.size() == 13);
    CHECK(count_kind(pts, NotableKind::Endpoint) == 4);
    CHECK(count_kind(pts, NotableKind::Center) == 2);
    CHECK(count_kind(pts, NotableKind::Midpoint) == 2);
    CHECK(count_kind(pts, NotableKind::Quadrant) == 5);

    // The segment: start, end, midpoint.
    CHECK(pts[0].kind == NotableKind::Endpoint);
    CHECK(pts[0].is_end == false);
    CHECK(pts[0].x == 0.0);
    CHECK(pts[0].y == 0.0);
    CHECK(pts[1].is_end == true);
    CHECK(pts[1].x == 2.0);
    CHECK(pts[2].kind == NotableKind::Midpoint);
    CHECK(pts[2].x == 1.0);
    // The circle: the centre, then the quadrants CCW from +x.
    CHECK(pts[3].kind == NotableKind::Center);
    CHECK(pts[3].x == 5.0);
    CHECK(pts[4].kind == NotableKind::Quadrant);
    CHECK(pts[4].quadrant == 0);
    CHECK(pts[4].x == 6.0);
    CHECK(pts[5].quadrant == 1);
    CHECK(pts[5].y == doctest::Approx(1.0));   // the float 2π promoted
    CHECK(pts[6].quadrant == 2);
    CHECK(pts[6].x == doctest::Approx(4.0));
    CHECK(pts[7].quadrant == 3);
    CHECK(pts[7].y == doctest::Approx(-1.0));
    // The arc [0, π/2): start (1,5), end (0,6), centre, midpoint,
    // and only the quadrant at angle 0.
    CHECK(pts[8].kind == NotableKind::Endpoint);
    CHECK(pts[8].is_end == false);
    CHECK(pts[8].x == doctest::Approx(1.0));
    CHECK(pts[9].is_end == true);
    CHECK(pts[9].y == doctest::Approx(6.0));
    CHECK(pts[10].kind == NotableKind::Center);
    CHECK(pts[11].kind == NotableKind::Midpoint);
    CHECK(pts[11].x == doctest::Approx(std::cos(kTwoPi / 8.0)));
    CHECK(pts[12].kind == NotableKind::Quadrant);
    CHECK(pts[12].quadrant == 0);

    // The words: the solver's own entity label (the chain elided on
    // a single-chain sketch, carried on a multi-chain one).
    CHECK(notable_label(chains, pts[1]) == "s0.end");
    CHECK(notable_label(chains, pts[3]) == "s1 centre");
    CHECK(notable_label(chains, pts[5]) == "s1 quadrant 1");
    CHECK(notable_label(chains, pts[11]) == "s2 midpoint");
    CHECK(notable_label(two_segments(), notable_points(two_segments())[3])
          == "c1 s0.start");
}

// ===========================================================================
// THE SNAP — pixels, the boundary, the tie-break's fixed key
// ===========================================================================

TEST_CASE("SK1-m1 the snap: the nearest within the PIXEL radius, the "
          "boundary included, a tie to the fixed order — never the input") {
    // One endpoint at the origin; the view at 8 px per unit: the
    // radius is exactly 1.0 world unit, the boundary exact in double.
    const std::vector<SketchChain> one = {
        SketchChain{{sketch_segment({0.0, 0.0}, {2.0, 0.0}, true)}}};
    const std::vector<NotablePoint> pts = notable_points(one);
    const double wpp = 0.125;  // 8 px per unit

    // The cursor one unit LEFT of the start (the midpoint is two
    // units further): exactly 8 px — the boundary, included.
    const PointSnap on = snap_point(pts, -1.0, 0.0, wpp);
    REQUIRE(on.snapped);
    CHECK(on.distance_px == 8.0);
    CHECK_FALSE(on.target.is_end);
    CHECK(snap_point(pts, -1.0 + 1e-9, 0.0, wpp).snapped);
    CHECK_FALSE(snap_point(pts, -1.0 - 1e-9, 0.0, wpp).snapped);
    // The decision is the PIXELS', not the world's: the same pointer
    // is 16 px off at twice the resolution (out), 4 px at a quarter
    // of it (in), whatever its world distance.
    CHECK_FALSE(snap_point(pts, -1.0 - 1e-9, 0.0, 0.0625).snapped);
    CHECK(snap_point(pts, -1.0 - 1e-9, 0.0, 0.25).snapped);
    // A degenerate scale or radius: no snap, never a division by zero.
    CHECK_FALSE(snap_point(pts, 0.0, 0.0, 0.0).snapped);
    CHECK_FALSE(snap_point(pts, 0.0, 0.0, wpp, 0.0).snapped);

    // The nearest wins.
    const PointSnap near_end = snap_point(pts, 2.0 - 0.5, 0.0, wpp);
    REQUIRE(near_end.snapped);
    CHECK(near_end.target.is_end);

    // THE TIE: a joint carries two endpoints on one spot (s0.end and
    // s1.start); a cursor on the spot is equidistant — the EARLIER in
    // the enumeration wins (entity 0's end), whichever way the
    // pointer arrived.
    const std::vector<SketchChain> joint = {
        SketchChain{{sketch_segment({-0.1, 0.0}, {0.0, 0.0}, true),
                     sketch_segment({0.0, 0.0}, {0.1, 0.0}, true)}}};
    const std::vector<NotablePoint> jp = notable_points(joint);
    const PointSnap tie = snap_point(jp, 0.0, 0.0, kPx);
    REQUIRE(tie.snapped);
    CHECK(tie.target.entity.entity == 0);
    CHECK(tie.target.is_end);
    // ... and two DISTINCT points at equal distance, on two chains
    // (an end at -0.5 and a start at +0.5): the earlier (chain,
    // entity, kind) wins — chain 0's end.
    const std::vector<SketchChain> apart = {
        SketchChain{{sketch_segment({-1.0, 0.0}, {-0.5, 0.0}, true)}},
        SketchChain{{sketch_segment({0.5, 0.0}, {1.0, 0.0}, true)}}};
    const PointSnap tie2 = snap_point(notable_points(apart), 0.0, 0.0, 0.125);
    REQUIRE(tie2.snapped);
    CHECK(tie2.distance_px == doctest::Approx(4.0));
    CHECK(tie2.target.entity.chain == 0);
    CHECK(tie2.target.entity.entity == 0);
    CHECK(tie2.target.is_end);
}

// ===========================================================================
// THE SEGMENT — the coincidences the vocabulary owns
// ===========================================================================

TEST_CASE("SK1-m1 the segment: the start and the end on ENDPOINTS author "
          "their coincidences, admitted; the chain is the start's") {
    const GestureInference inf = infer_gesture(
        two_segments(), {}, segment_gesture(0.05, 0.0, 7.0 - 4.0 * kPx, 5.0),
        kPx);
    REQUIRE(inf.refusal.empty());
    REQUIRE(inf.entities.size() == 1);
    const SketchSegment& s = inf.entities[0].segment;
    // The snapped values: exactly the targets', though the pointer
    // was 3 px and 4 px off.
    CHECK(s.a.x == 0.0);
    CHECK(s.a.y == 0.0);
    CHECK(s.b.x == 7.0);
    CHECK(s.b.y == 5.0);
    CHECK(s.interior_left);
    // The chain: the start's endpoint's chain.
    CHECK(inf.chain_target == 0);
    // The two coincidences, in the fixed order (start, then end),
    // each pre-admitted.
    REQUIRE(inf.constraints.size() == 2);
    CHECK(inf.constraints[0].kind == SketchConstraint::Kind::Coincidence);
    CHECK(inf.constraints[0].a.entity.chain == 0);
    CHECK(inf.constraints[0].a.entity.entity == 1);  // the new entity
    CHECK(inf.constraints[0].a.end == kS);
    CHECK(inf.constraints[0].b.entity.chain == 0);
    CHECK(inf.constraints[0].b.entity.entity == 0);
    CHECK(inf.constraints[0].b.end == kS);
    CHECK(inf.constraints[1].a.end == kE);
    CHECK(inf.constraints[1].b.entity.chain == 1);
    CHECK(inf.constraints[1].b.entity.entity == 0);
    CHECK(inf.constraints[1].b.end == kE);
    CHECK(inf.declined.empty());
    // The words.
    REQUIRE(inf.notes.size() == 4);
    CHECK(inf.notes[0] == "start → c0 s0.start");
    CHECK(inf.notes[1] == "end → c1 s0.end");
    CHECK(inf.notes[2] == "the start's coincidence authored");
    CHECK(inf.notes[3] == "the end's coincidence authored");
}

TEST_CASE("SK1-m1 the segment: the centre, the midpoint and the quadrant "
          "snap the VALUE — the implied coincidence DECLINED by the "
          "vocabulary, named") {
    std::vector<SketchChain> chains = {
        SketchChain{{sketch_circle({5.0, 0.0}, 1.0, false)}},
        SketchChain{{sketch_segment({-3.0, 0.0}, {-1.0, 0.0}, true)}}};
    // The end on the circle's centre.
    GestureInference inf = infer_gesture(
        chains, {}, segment_gesture(-3.0, 3.0, 5.05, -0.03), kPx);
    REQUIRE(inf.refusal.empty());
    CHECK(inf.entities[0].segment.b.x == 5.0);
    CHECK(inf.entities[0].segment.b.y == 0.0);
    CHECK(inf.constraints.empty());
    REQUIRE(inf.declined.size() == 1);
    CHECK(inf.declined[0].what == "the coincidence (the end = c0 s0 centre)");
    CHECK(inf.declined[0].reason.find("endpoints only") != std::string::npos);
    CHECK(inf.declined[0].reason.find("ADR-0040 D1") != std::string::npos);
    // The quadrant (5, 1) — the top of the circle.
    inf = infer_gesture(chains, {}, segment_gesture(-3.0, 3.0, 5.0, 1.1), kPx);
    CHECK(inf.entities[0].segment.b.x == doctest::Approx(5.0));
    CHECK(inf.entities[0].segment.b.y == doctest::Approx(1.0));
    CHECK(inf.declined[0].what == "the coincidence (the end = c0 s0 quadrant 1)");
    // The segment's midpoint (-2, 0).
    inf = infer_gesture(chains, {}, segment_gesture(-3.0, 3.0, -2.0, 0.08), kPx);
    CHECK(inf.entities[0].segment.b.x == -2.0);
    CHECK(inf.entities[0].segment.b.y == 0.0);
    CHECK(inf.declined[0].what == "the coincidence (the end = c1 s0 midpoint)");
    // The SAME gesture on an ENDPOINT of that chain authors instead.
    inf = infer_gesture(chains, {}, segment_gesture(-3.0, 3.0, -1.07, 0.0), kPx);
    CHECK(inf.entities[0].segment.b.x == -1.0);
    REQUIRE(inf.constraints.size() == 1);
    CHECK(inf.constraints[0].b.entity.chain == 1);
    CHECK(inf.chain_target == 1);  // the end's chain (the start is free)
}

TEST_CASE("SK1-m1 the H/V band at its edges: within it the free coordinate "
          "takes the anchor's — a VALUE, named, never a constraint") {
    const std::vector<SketchChain> empty;
    const double band = kSnapHvAngleRad;
    CHECK(band == doctest::Approx(0.034906585039886591));  // 2°
    const double dy = 4.0 * std::tan(band);

    // Exactly ON the band: horizontal, y1 := y0.
    GestureInference inf = infer_gesture(
        empty, {}, segment_gesture(0.0, 0.0, 4.0, dy), kPx);
    REQUIRE(inf.refusal.empty());
    CHECK(inf.entities[0].segment.b.y == 0.0);
    CHECK(inf.entities[0].segment.b.x == 4.0);
    CHECK(inf.constraints.empty());
    REQUIRE(inf.notes.size() == 1);
    CHECK(inf.notes[0].find("horizontal: y1 := y0 = 0") == 0);
    CHECK(inf.notes[0].find("a VALUE, not a constraint") != std::string::npos);
    CHECK(inf.notes[0].find("axes family is queued") != std::string::npos);

    // Just OUTSIDE the band: the pointer's raw value stands.
    inf = infer_gesture(empty, {}, segment_gesture(0.0, 0.0, 4.0, dy * (1.0 + 1e-6)), kPx);
    CHECK(inf.entities[0].segment.b.y == dy * (1.0 + 1e-6));
    CHECK(inf.notes.empty());

    // The vertical edge, both sides.
    inf = infer_gesture(empty, {}, segment_gesture(0.0, 0.0, dy, -4.0), kPx);
    CHECK(inf.entities[0].segment.b.x == 0.0);
    CHECK(inf.notes[0].find("vertical: x1 := x0 = 0") == 0);
    inf = infer_gesture(empty, {}, segment_gesture(0.0, 0.0, dy * (1.0 + 1e-6), -4.0), kPx);
    CHECK(inf.notes.empty());

    // A point snap is the stronger statement: the end on a notable
    // point takes it, the band does not also act.
    inf = infer_gesture(two_segments(), {},
                        segment_gesture(0.0, 0.0, 7.0, 5.0 - 0.5 * dy), kPx);
    CHECK(inf.entities[0].segment.b.y == 5.0);  // the point, not the band
    REQUIRE(inf.notes.size() == 4);  // two snaps and two coincidences
    for (const std::string& n : inf.notes)
        CHECK(n.find("horizontal") == std::string::npos);

    // An exactly axis-parallel end is already the value: no note.
    inf = infer_gesture(empty, {}, segment_gesture(0.0, 0.0, 4.0, 0.0), kPx);
    CHECK(inf.notes.empty());
}

TEST_CASE("SK1-m1 the collapse: both ends within the radius of ONE point — "
          "the end's snap declined and named, the raw end stands") {
    const std::vector<SketchChain> one = {
        SketchChain{{sketch_segment({0.0, 0.0}, {2.0, 0.0}, true)}}};
    const GestureInference inf = infer_gesture(
        one, {}, segment_gesture(-0.05, 0.0, 0.08, 0.03), kPx);
    REQUIRE(inf.refusal.empty());
    CHECK(inf.entities[0].segment.a.x == 0.0);    // the start snapped
    CHECK(inf.entities[0].segment.b.x == 0.08);   // the raw end stands
    CHECK(inf.entities[0].segment.b.y == 0.03);
    REQUIRE(inf.constraints.size() == 1);         // the start's only
    REQUIRE(inf.declined.size() == 1);
    CHECK(inf.declined[0].what == "the end on s0.start");
    CHECK(inf.declined[0].reason.find("would collapse") != std::string::npos);
}

TEST_CASE("SK1-m1 the suppressed snaps: the pointer's raw values, no "
          "constraint — the exact-joint chaining alone") {
    // Raw values, nothing inferred (the start is not exactly on a
    // joint: a new chain).
    GestureInference inf = infer_gesture(
        two_segments(), {}, segment_gesture(0.05, 0.0, 7.0 - 4.0 * kPx, 5.0),
        kPx, SnapBands{}, /*snaps_enabled=*/false);
    CHECK(inf.entities[0].segment.a.x == 0.05);
    CHECK(inf.entities[0].segment.b.x == 7.0 - 4.0 * kPx);
    CHECK(inf.constraints.empty());
    CHECK(inf.declined.empty());
    CHECK(inf.notes.empty());
    CHECK(inf.chain_target == 2);
    // Pressed EXACTLY on an endpoint: the values coincide verbatim —
    // the progressive-drawing chaining, no snap involved.
    inf = infer_gesture(two_segments(), {},
                        segment_gesture(0.0, 0.0, 0.0, 3.0), kPx,
                        SnapBands{}, false);
    CHECK(inf.chain_target == 0);
    CHECK(inf.constraints.empty());
    // The H/V band is a snap too: suppressed with the rest.
    inf = infer_gesture(two_segments(), {},
                        segment_gesture(0.0, 3.0, 4.0, 3.0 + 0.5 * kPx), kPx,
                        SnapBands{}, false);
    CHECK(inf.entities[0].segment.b.y == 3.0 + 0.5 * kPx);
    CHECK(inf.notes.empty());
}

// ===========================================================================
// THE CIRCLE AND THE ARC
// ===========================================================================

TEST_CASE("SK1-m1 the circle: the centre on a centre, the rim on a quadrant "
          "— the values exact, both landings DECLINED by the vocabulary") {
    const std::vector<SketchChain> one = {
        SketchChain{{sketch_circle({5.0, 0.0}, 1.0, false)}}};
    SketchGesture g;
    g.kind = SketchGesture::Kind::Circle;
    g.ax = 5.04;
    g.ay = -0.03;     // 3 px off the centre
    g.bx = 5.0;
    g.by = 1.06;      // near the quadrant (5, 1)
    const GestureInference inf = infer_gesture(one, {}, g, kPx);
    REQUIRE(inf.refusal.empty());
    REQUIRE(inf.entities.size() == 1);
    CHECK(inf.entities[0].kind == SketchEntity::Kind::Circle);
    CHECK(inf.entities[0].circle.center.x == 5.0);
    CHECK(inf.entities[0].circle.center.y == 0.0);
    CHECK(inf.entities[0].circle.radius == 1.0);   // hypot(0, 1) exactly
    CHECK(inf.entities[0].circle.hole == false);
    CHECK(inf.chain_target == 1);
    CHECK(inf.constraints.empty());
    REQUIRE(inf.declined.size() == 2);
    CHECK(inf.declined[0].what == "the coincidence (the centre = s0 centre)");
    CHECK(inf.declined[1].what == "the coincidence (the rim = s0 quadrant 1)");
    CHECK(inf.notes[1] == "rim → s0 quadrant 1 (r = 1)");
}

TEST_CASE("SK1-m1 the arc: the end on an ENDPOINT authors the end's "
          "coincidence; the start held on a point and the end off its "
          "radius — declined, the radius named") {
    // An endpoint at (1, 4): one unit from the centre (1, 3), at π/2.
    std::vector<SketchChain> chains = {
        SketchChain{{sketch_segment({1.0, 4.0}, {3.0, 4.0}, true)}}};
    SketchGesture g;
    g.kind = SketchGesture::Kind::Arc;
    g.ax = 1.0;
    g.ay = 3.0;        // the centre
    g.bx = 2.03;
    g.by = 3.0;        // the start at angle 0, r = 1 (no point near)
    g.cx = 1.02;
    g.cy = 4.03;       // the end click, near (1, 4)
    GestureInference inf = infer_gesture(chains, {}, g, kPx);
    REQUIRE(inf.refusal.empty());
    REQUIRE(inf.entities.size() == 1);
    const SketchArc& a = inf.entities[0].arc;
    CHECK(a.radius == doctest::Approx(1.0));
    CHECK(a.start_angle == doctest::Approx(0.0));
    CHECK(a.sweep == doctest::Approx(kTwoPi / 4.0));
    CHECK(inf.chain_target == 0);  // the end's endpoint's chain
    REQUIRE(inf.constraints.size() == 1);
    CHECK(inf.constraints[0].a.end == kE);
    CHECK(inf.constraints[0].b.entity.chain == 0);
    CHECK(inf.constraints[0].b.end == kS);
    CHECK(inf.declined.empty());

    // THE START HELD: an endpoint at (2, 3) (angle 0, r = 1) and the
    // end's target at (1, 4.2) — 1.2 from the centre, off the radius
    // the start fixed. The end takes the point's angle alone; its
    // coincidence is declined, the shortfall named.
    chains = {
        SketchChain{{sketch_segment({2.0, 3.0}, {4.0, 3.0}, true)}},
        SketchChain{{sketch_segment({1.0, 4.2}, {3.0, 4.2}, true)}}};
    g.bx = 2.05;
    g.by = 2.97;       // near the start target (2, 3)
    g.cx = 1.0;
    g.cy = 4.22;       // near (1, 4.2)
    inf = infer_gesture(chains, {}, g, kPx);
    REQUIRE(inf.refusal.empty());
    CHECK(inf.entities[0].arc.radius == doctest::Approx(1.0));  // held
    CHECK(inf.entities[0].arc.sweep == doctest::Approx(kTwoPi / 4.0));
    REQUIRE(inf.constraints.size() == 1);     // the start's
    CHECK(inf.constraints[0].a.end == kS);
    CHECK(inf.constraints[0].b.entity.chain == 0);
    REQUIRE(inf.declined.size() == 1);
    CHECK(inf.declined[0].what ==
          "the coincidence (the arc's end = c1 s0.start)");
    CHECK(inf.declined[0].reason.find("held on c0 s0.start") !=
          std::string::npos);
    CHECK(inf.declined[0].reason.find("0.2 off that radius") !=
          std::string::npos);
    CHECK(inf.chain_target == 0);
}

// ===========================================================================
// THE RECTANGLE — the macro plus the inference; RED (b)
// ===========================================================================

TEST_CASE("SK1-m1 the rectangle: both corners on PINNED endpoints — thirteen "
          "land, the first corner's coincidence lands, the second is DECLINED "
          "at the admission (RED (b): the naive adds it and the act refuses)") {
    std::vector<SketchChain> chains = {
        SketchChain{{sketch_segment({0.0, 0.0}, {2.0, 0.0}, true)}},
        SketchChain{{sketch_segment({6.0, 4.0}, {8.0, 4.0}, true)}}};
    // The two target endpoints PINNED (the sketch's own pins, D4's raw
    // dimensions): fixed points — the case the redundant proposal
    // lives in. A free target absorbs the coincidence through ITS DoF;
    // a pinned one cannot.
    const std::vector<SketchConstraint> authored = {
        constraint_pin(SketchParamRef{SketchEntityRef{0, 0}, 0}, 0.0),
        constraint_pin(SketchParamRef{SketchEntityRef{0, 0}, 1}, 0.0),
        constraint_pin(SketchParamRef{SketchEntityRef{1, 0}, 0}, 6.0),
        constraint_pin(SketchParamRef{SketchEntityRef{1, 0}, 1}, 4.0),
    };
    SketchGesture g;
    g.kind = SketchGesture::Kind::Rectangle;
    g.ax = 0.04;
    g.ay = -0.03;      // near (0, 0)
    g.bx = 6.05;
    g.by = 4.04;       // near (6, 4)
    const GestureInference inf = infer_gesture(chains, authored, g, kPx);
    REQUIRE(inf.refusal.empty());
    REQUIRE(inf.entities.size() == 4);
    // The corners snapped: A = (0,0), C = (6,4); CCW from the drag.
    CHECK(inf.entities[0].segment.a.x == 0.0);
    CHECK(inf.entities[0].segment.a.y == 0.0);
    CHECK(inf.entities[2].segment.a.x == 6.0);
    CHECK(inf.entities[2].segment.a.y == 4.0);
    CHECK(inf.chain_target == 2);  // the macro's own new chain
    // The macro's nine objects (thirteen consumed) + the first
    // corner's coincidence; the second corner's is declined: with
    // the first corner held, the rectangle's one remaining freedom is
    // its rotation — ONE equation, the coincidence carries TWO.
    REQUIRE(inf.constraints.size() == 10);
    CHECK(inf.constraints[9].kind == SketchConstraint::Kind::Coincidence);
    CHECK(inf.constraints[9].b.entity.chain == 0);
    REQUIRE(inf.declined.size() == 1);
    CHECK(inf.declined[0].what ==
          "the coincidence (c2 s2.start = c1 s0.start)");
    CHECK(inf.declined[0].reason.find("declined at the admission") == 0);
    CHECK(inf.declined[0].reason.find("sketch_over_constrained") !=
          std::string::npos);
    CHECK(inf.declined[0].reason.find("REDUNDANT") != std::string::npos);
    CHECK(inf.declined[0].reason.find("rank 19 -> 20") != std::string::npos);

    // The recipe the inference leaves: the bill, honestly counted.
    {
        std::vector<SketchChain> wb = chains;
        wb.resize(3);
        for (const SketchEntity& e : inf.entities)
            wb[2].entities.push_back(e);
        SketchSolveModel model(wb);
        for (const SketchConstraint& c : authored)
            REQUIRE(model.add_constraint(c).admitted);
        for (const SketchConstraint& c : inf.constraints) {
            REQUIRE(model.add_constraint(c).admitted);
        }
        CHECK(model.bill().dof == 24);
        CHECK(model.bill().consumed == 19);
        CHECK(model.bill().free() == 5);
    }

    // ---- RED (b), THE NAIVE: every proposal added, nothing declined ----
    // Under the macro's atomicity rule (a refused candidate refuses
    // the WHOLE act) the gesture is refused at the second corner's
    // coincidence: the twentieth equation raises the rank by one.
    {
        std::vector<SketchChain> wb = chains;
        wb.resize(3);
        for (const SketchEntity& e : inf.entities)
            wb[2].entities.push_back(e);
        SketchSolveModel naive(wb);
        bool refused = false;
        for (const SketchConstraint& c : authored) {
            if (!naive.add_constraint(c).admitted) refused = true;
        }
        for (const SketchConstraint& c : inf.constraints) {
            if (!naive.add_constraint(c).admitted) refused = true;
        }
        REQUIRE_FALSE(refused);  // the real inference's list lands whole
        CHECK(naive.bill().consumed == 19);
        const SketchConstraint one_too_many = constraint_coincidence(
            SketchPointRef(SketchEntityRef{2, 2}, false),
            SketchPointRef(SketchEntityRef{1, 0}, kS));
        const SketchAdmission rec = naive.add_constraint(one_too_many);
        CHECK_FALSE(rec.admitted);
        CHECK(rec.rank_before == 19);
        CHECK(rec.rank_after == 20);
        CHECK(rec.message.find("sketch_over_constrained") != std::string::npos);
        CHECK(rec.message.find("REDUNDANT") != std::string::npos);
    }
}

// ===========================================================================
// RED (a) — THE FLOAT-EQUALITY SNAP LOSES THE CONTACT
// ===========================================================================

TEST_CASE("SK1-m1 RED (a): the snap by float equality loses the contact a "
          "hand makes — the pixel band catches it") {
    const std::vector<SketchChain> one = {
        SketchChain{{sketch_segment({0.0, 0.0}, {2.0, 0.0}, true)}}};
    const std::vector<NotablePoint> pts = notable_points(one);
    // The press 3 px off the endpoint (0, 0).
    const double px = 0.05;
    // THE NAIVE: no band — nothing is "on" the point unless it is the
    // point, bit for bit.
    CHECK(naive_exact_snap(pts, px, 0.0) == nullptr);
    CHECK(naive_exact_snap(pts, 0.0, 0.0) != nullptr);
    // Its segment: the start stays 0.05 off — a coincidence authored
    // there would be violated 5000x beyond the solver's own band, and
    // the entity joins no chain (the contact is lost).
    CHECK(px > kSolveEpsLin);
    CHECK(px / kSolveEpsLin == doctest::Approx(5000.0));
    const PointSnap real = snap_point(pts, px, 0.0, kPx);
    REQUIRE(real.snapped);                        // 3 px < 8 px
    CHECK(real.distance_px == doctest::Approx(3.0));
    const GestureInference inf = infer_gesture(
        one, {}, segment_gesture(px, 0.0, 3.0, 2.0), kPx);
    CHECK(inf.entities[0].segment.a.x == 0.0);    // on the point
    CHECK(inf.chain_target == 0);                 // joined
    REQUIRE(inf.constraints.size() == 1);
}

// ===========================================================================
// THE TWO WORLDS — the pixel radius decides; the solver's band is never read
// ===========================================================================

TEST_CASE("SK1-m1 the two worlds: a pointer OUTSIDE ε_solve^lin and INSIDE "
          "the radius snaps — the snap makes the coincidence hold") {
    const std::vector<SketchChain> one = {
        SketchChain{{sketch_segment({0.0, 0.0}, {2.0, 0.0}, true)}}};
    const double off = 1e-4;  // 0.006 px at 60 px/unit
    CHECK(off > kSolveEpsLin);                       // outside the solver's band
    CHECK(off < kSnapPointPx * kPx);                 // inside the display's
    CHECK(kSnapPointPx == 8.0);                      // pixels
    CHECK(kSolveEpsLin == static_cast<double>(kJointCoincidenceTol));
    // Snapped: exactly on the point, the coincidence admitted and
    // SATISFIED before any solve (the residual is zero by construction).
    GestureInference inf = infer_gesture(
        one, {}, segment_gesture(off, 0.0, 3.0, 2.0), kPx);
    CHECK(inf.entities[0].segment.a.x == 0.0);
    REQUIRE(inf.constraints.size() == 1);
    // Suppressed: the raw start is 1e-4 off — the same coincidence,
    // authored on THAT geometry, would start violated beyond the band
    // (the solve would have to move the point to honour it).
    inf = infer_gesture(one, {}, segment_gesture(off, 0.0, 3.0, 2.0), kPx,
                        SnapBands{}, false);
    CHECK(inf.entities[0].segment.a.x == off);
    CHECK(inf.constraints.empty());
}

// ===========================================================================
// DETERMINISM — the recipe is a pure function of the gesture
// ===========================================================================

TEST_CASE("SK1-m1 determinism: the same gesture twice, one digest; the "
          "sub-pixel noise inside the radius leaves the recipe identical") {
    const auto chains = two_segments();
    const GestureInference a = infer_gesture(
        chains, {}, segment_gesture(0.05, 0.0, 7.0 - 4.0 * kPx, 5.0), kPx);
    const GestureInference b = infer_gesture(
        chains, {}, segment_gesture(0.05, 0.0, 7.0 - 4.0 * kPx, 5.0), kPx);
    CHECK(recipe_digest(a) == recipe_digest(b));
    CHECK(recipe_digest(a) != 0);
    // Another hand, another sub-pixel landing inside the radius: the
    // same recipe — the snaps absorb the noise, the proposals and
    // their order do not depend on it.
    const GestureInference c = infer_gesture(
        chains, {}, segment_gesture(-0.06, 0.02, 7.03, 5.04), kPx);
    CHECK(recipe_digest(c) == recipe_digest(a));
    // A different gesture is a different recipe: the suppressed snaps
    // write the raw values.
    const GestureInference d = infer_gesture(
        chains, {}, segment_gesture(0.05, 0.0, 7.0 - 4.0 * kPx, 5.0), kPx,
        SnapBands{}, false);
    CHECK(recipe_digest(d) != recipe_digest(a));
}
