// core/sdf/include/CAD_0/sdf/sketch_inference.hpp
//
// THE GESTURE'S INFERENCE (ADR-0055, SK1 m1): snapping and the
// auto-inference of constraints DURING the sketch gesture — a PURE
// function of typed entities and a typed gesture. The canvas feeds it
// the recipe and the pointer, and applies what it answers; the canvas
// never contains the inference (the Qt handlers stay conversion and
// application — the function is testable headless, and the same
// gesture always yields the same recipe, ADR-0014).
//
// THE TWO WORLDS, TWO CONSTANTS (ADR-0035 D2's rule at the gesture's
// own scale — never one value for both):
//
//   * THE DISPLAY WORLD — the snap's reach, in PIXELS (the notable
//     points) and in RADIANS (the H/V band): what the eye sees as
//     "on the point" / "straight" at the current zoom. The recipe
//     never stores them; they decide which VALUE the gesture writes.
//   * THE SOLVER'S WORLD — ε_solve^lin = kJointCoincidenceTol and
//     ε_solve^ang = kParallelAngleTol (sketch_solver.hpp): the bands
//     the solve holds its residuals to. The inference never consults
//     them for a snap decision; the admission it runs does, by
//     construction (it IS the model's own rank test).
//
// WHAT THE VOCABULARY OWNS (ADR-0040 D1 — nothing coined here):
//
//   * A point of the gesture that lands on an existing entity's
//     ENDPOINT authors the COINCIDENCE (the one constraint whose
//     operands are endpoints) — if the admission admits it.
//   * The centre, the midpoint and the quadrants snap the VALUE and
//     author NOTHING: the coincidence addresses endpoints only, and
//     the point-on / alignment families are queued (ADR-0040 D1). The
//     proposal is DECLINED and NAMED, never silently dropped.
//   * The H/V inference is a VALUE snap, never a constraint: the axes
//     family (horizontal / vertical as constraints) is queued, and
//     ADR-0040 D4 keeps its suggestions value-offers until it lands.
//
// THE ADMISSION AT THE GESTO: every coincidence the gesture would
// author is pre-admitted against the would-be recipe (the chains plus
// the entity the gesture creates) and the authored list. A candidate
// the rank test refuses (REDUNDANT at the current geometry) does NOT
// enter the recipe: it is declined with the admission's own message.
// Never over-constrained in silence, never a silent drop.
//
// THE ORDER IS FIXED (determinism): the notable points enumerate in
// recipe order (chain, entity, kind); the snap takes the nearest, a
// tie going to the earlier in that order; the proposals follow the
// gesture's own points (start, then end). Nothing depends on input
// order, iteration order or floating-point summation order.
#pragma once

#include "CAD_0/sdf/sketch_solver.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <exception>
#include <string>
#include <vector>

namespace CAD_0::sdf {

// ---------------------------------------------------------------------------
// The display world's bands — pixels and radians. DECLARED here, the
// one home; the canvas reads them through the bindings.
// ---------------------------------------------------------------------------

/// The notable-point snap radius, in pixels (D5.4's coincidence reach,
/// re-homed as THE snap radius: within it a point of the gesture
/// lands on the notable point).
inline constexpr double kSnapPointPx = 8.0;

/// The H/V band, in radians: a segment whose direction is within this
/// angle of an axis direction snaps its free coordinate onto the axis
/// (a VALUE). Two degrees — at the canvas's default 60 px per unit a
/// one-unit segment tolerates about 2 px of drift, a four-unit one
/// about 8 px; the band is angular, so the tolerated drift scales
/// with the segment a hand draws.
inline constexpr double kSnapHvAngleRad = 0.034906585039886591; // 2° = π/90

struct SnapBands {
    double point_radius_px{kSnapPointPx};
    double hv_angle_rad{kSnapHvAngleRad};
};

// ---------------------------------------------------------------------------
// THE NOTABLE POINTS — the existing entities' landmarks, in recipe
// order. The kind the vocabulary can address is the Endpoint; the
// rest snap values.
// ---------------------------------------------------------------------------

enum class NotableKind : std::uint8_t {
    Endpoint,   ///< a segment's or an arc's start/end — addressable by the coincidence
    Center,     ///< a circle's or an arc's centre
    Midpoint,   ///< a segment's or an arc's parameter midpoint
    Quadrant,   ///< a circle's (or an arc's, within its sweep) quarter point
};

struct NotablePoint {
    NotableKind kind{NotableKind::Endpoint};
    SketchEntityRef entity{};
    bool is_end{false};       ///< Endpoint: false = start, true = end
    std::uint8_t quadrant{0}; ///< Quadrant: 0..3, CCW from +x
    double x{};
    double y{};
};

/// The point's render — the words the status line and the declined
/// proposals quote (the entity label is the solver's own).
inline std::string notable_label(const std::vector<SketchChain>& chains,
                                 const NotablePoint& p) {
    const std::string ent = sketch_entity_label(chains, p.entity);
    switch (p.kind) {
    case NotableKind::Endpoint:
        return ent + (p.is_end ? ".end" : ".start");
    case NotableKind::Center:
        return ent + " centre";
    case NotableKind::Midpoint:
        return ent + " midpoint";
    case NotableKind::Quadrant:
        return ent + " quadrant " + std::to_string(p.quadrant);
    }
    return ent;
}

/// Every notable point of the recipe, in the fixed order: chain,
/// entity, then the entity's own kinds (endpoints, centre, midpoint,
/// quadrants CCW). Never input order — the enumeration IS the key.
inline std::vector<NotablePoint> notable_points(
    const std::vector<SketchChain>& chains) {
    std::vector<NotablePoint> out;
    const auto push = [&](std::size_t c, std::size_t e, NotableKind k,
                          bool is_end, std::uint8_t q, double x, double y) {
        NotablePoint p;
        p.kind = k;
        p.entity = SketchEntityRef{c, e};
        p.is_end = is_end;
        p.quadrant = q;
        p.x = x;
        p.y = y;
        out.push_back(p);
    };
    const double two_pi = static_cast<double>(kTwoPi);
    const auto push_quadrants = [&](std::size_t c, std::size_t e,
                                    double cx, double cy, double r,
                                    bool within, double a0,
                                    double sweep) {
        for (std::uint8_t k = 0; k < 4; ++k) {
            const double ang =
                static_cast<double>(k) * (two_pi / 4.0);
            if (within) {
                const double rel = ang - a0;
                const double in =
                    rel - std::floor(rel / two_pi) * two_pi;
                if (!(in < sweep)) continue;
            }
            push(c, e, NotableKind::Quadrant, false, k,
                 cx + r * std::cos(ang), cy + r * std::sin(ang));
        }
    };
    for (std::size_t c = 0; c < chains.size(); ++c) {
        const auto& ents = chains[c].entities;
        for (std::size_t e = 0; e < ents.size(); ++e) {
            const SketchEntity& ent = ents[e];
            switch (ent.kind) {
            case SketchEntity::Kind::Segment: {
                const auto& s = ent.segment;
                push(c, e, NotableKind::Endpoint, false, 0, s.a.x, s.a.y);
                push(c, e, NotableKind::Endpoint, true, 0, s.b.x, s.b.y);
                push(c, e, NotableKind::Midpoint, false, 0,
                     0.5 * (s.a.x + s.b.x), 0.5 * (s.a.y + s.b.y));
                break;
            }
            case SketchEntity::Kind::Circle: {
                const auto& ci = ent.circle;
                push(c, e, NotableKind::Center, false, 0, ci.center.x,
                     ci.center.y);
                push_quadrants(c, e, ci.center.x, ci.center.y, ci.radius,
                               false, 0.0, 0.0);
                break;
            }
            case SketchEntity::Kind::Arc: {
                const auto& a = ent.arc;
                const math::Vec2d sp = arc_start_point(a);
                const math::Vec2d ep = arc_end_point(a);
                push(c, e, NotableKind::Endpoint, false, 0, sp.x, sp.y);
                push(c, e, NotableKind::Endpoint, true, 0, ep.x, ep.y);
                push(c, e, NotableKind::Center, false, 0, a.center.x,
                     a.center.y);
                const double mid = a.start_angle + 0.5 * a.sweep;
                push(c, e, NotableKind::Midpoint, false, 0,
                     a.center.x + a.radius * std::cos(mid),
                     a.center.y + a.radius * std::sin(mid));
                push_quadrants(c, e, a.center.x, a.center.y, a.radius, true,
                               a.start_angle, a.sweep);
                break;
            }
            }
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// THE SNAP — the nearest notable point within the radius, in pixels.
// ---------------------------------------------------------------------------

struct PointSnap {
    bool snapped{false};
    NotablePoint target{};
    double distance_px{0.0};
};

/// The nearest notable point to (x, y) within radius_px, the boundary
/// included; a tie at equal distance goes to the earlier point in the
/// enumeration's fixed order (never input order). No snap when the
/// scale is not positive (a degenerate view) or nothing is in reach.
inline PointSnap snap_point(const std::vector<NotablePoint>& points,
                            double x, double y, double world_per_px,
                            double radius_px = kSnapPointPx) {
    PointSnap best;
    if (!(world_per_px > 0.0) || !(radius_px > 0.0)) return best;
    for (const NotablePoint& p : points) {
        const double d = std::hypot(x - p.x, y - p.y) / world_per_px;
        if (d <= radius_px && (!best.snapped || d < best.distance_px)) {
            best.snapped = true;
            best.target = p;
            best.distance_px = d;
        }
    }
    return best;
}

// ---------------------------------------------------------------------------
// THE GESTURE — typed, the four creation tools' points in world units.
// ---------------------------------------------------------------------------

struct SketchGesture {
    enum class Kind : std::uint8_t { Segment, Circle, Arc, Rectangle };
    Kind kind{Kind::Segment};
    double ax{}, ay{};  ///< the press point (the segment's start, the centre, the rectangle's corner)
    double bx{}, by{};  ///< the release point (the segment's end, the rim, the opposite corner)
    double cx{}, cy{};  ///< the arc's third click (its end point) — Arc only
};

/// A coincidence the gesture WOULD author, and its verdict. When the
/// vocabulary owns no row for the snapped point there is no operand
/// pair to carry: `constraint` stays default and `what` names the
/// proposal.
struct GestureProposal {
    std::string what{};      ///< the proposal, in words
    SketchConstraint constraint{};
    bool admitted{false};
    std::string reason{};    ///< declined: the admission's own message, or the vocabulary's absence
};

struct GestureInference {
    /// What the gesture authors, in recipe order (one entity, or the
    /// rectangle's four segments) — the snapped values, ready to write.
    std::vector<SketchEntity> entities{};
    /// The chain the entities join (an existing one when a point of
    /// the gesture landed on its endpoint or exactly on a joint; else
    /// a new chain — an empty trailing one reused).
    std::size_t chain_target{0};
    /// The ADMITTED constraints, in the fixed proposal order (the
    /// rectangle's own thirteen first, then the inferred ones).
    std::vector<SketchConstraint> constraints{};
    /// Every inferred proposal NOT authored, each with its reason.
    std::vector<GestureProposal> declined{};
    /// The visible words: the value snaps (what moved where), the H/V.
    std::vector<std::string> notes{};
    /// Non-empty: the gesture refuses as a whole (the rectangle's
    /// atomicity guard, a snap that would collapse an entity).
    std::string refusal{};
};

namespace sketch_inference_detail {

/// The words the declinations carry — ONE home, quoted verbatim.
inline const char* kNoRowEndpointsOnly =
    "no constraint: the vocabulary's coincidence addresses endpoints "
    "only (the point-on and alignment families are queued, ADR-0040 D1)";
inline const char* kAxesQueued =
    "a VALUE, not a constraint: the axes family is queued (ADR-0040 D1)";

inline bool same_point(const NotablePoint& a, const NotablePoint& b) {
    return a.kind == b.kind && a.entity.chain == b.entity.chain &&
           a.entity.entity == b.entity.entity && a.is_end == b.is_end &&
           a.quadrant == b.quadrant;
}

/// The chain an entity joins when its point sits EXACTLY on an
/// existing endpoint (within the kernel's joint tolerance — the
/// progressive-drawing chaining, not a snap: the values coincide
/// verbatim).
inline std::size_t anchor_chain(const std::vector<NotablePoint>& points,
                                double x, double y,
                                std::size_t fallback) {
    std::size_t best = fallback;
    double best_d = static_cast<double>(kJointCoincidenceTol);
    bool found = false;
    for (const NotablePoint& p : points) {
        if (p.kind != NotableKind::Endpoint) continue;
        const double d = std::hypot(x - p.x, y - p.y);
        if (d <= static_cast<double>(kJointCoincidenceTol) &&
            (!found || d < best_d)) {
            found = true;
            best_d = d;
            best = p.entity.chain;
        }
    }
    return best;
}

/// A new chain's index: an empty trailing chain is reused (the
/// canvas's own rule).
inline std::size_t new_chain(const std::vector<SketchChain>& chains) {
    if (!chains.empty() && chains.back().entities.empty())
        return chains.size() - 1;
    return chains.size();
}

/// The would-be recipe: the chains plus the entities at the target.
inline std::vector<SketchChain> would_be(
    const std::vector<SketchChain>& chains, std::size_t chain_target,
    const std::vector<SketchEntity>& entities) {
    std::vector<SketchChain> wb = chains;
    if (chain_target >= wb.size()) wb.resize(chain_target + 1);
    for (const SketchEntity& e : entities)
        wb[chain_target].entities.push_back(e);
    return wb;
}

/// The authored list re-admitted in order (the session's own policy:
/// a refused re-admission stays out of the working model, reported
/// elsewhere; an operand out of range is a transient mid-command
/// state and is skipped).
inline void admit_authored(SketchSolveModel& model,
                           const std::vector<SketchConstraint>& authored) {
    for (const SketchConstraint& c : authored) {
        try {
            model.add_constraint(c);
        } catch (const std::exception&) {
        }
    }
}

/// One inferred candidate against the model: admitted → kept in the
/// model and in the recipe; refused → declined with the record's
/// message VERBATIM.
inline void propose(const std::string& what, SketchSolveModel& model,
                    const SketchConstraint& cand,
                    std::vector<SketchConstraint>& landed,
                    std::vector<GestureProposal>& declined) {
    GestureProposal p;
    p.what = what;
    p.constraint = cand;
    try {
        const SketchAdmission rec = model.add_constraint(cand);
        if (rec.admitted) {
            p.admitted = true;
            landed.push_back(cand);
            return;
        }
        p.reason = "declined at the admission — " + rec.message;
    } catch (const std::exception& ex) {
        p.reason = std::string("declined — ") + ex.what();
    }
    declined.push_back(p);
}

/// A snap the vocabulary cannot turn into a constraint: declined and
/// named, with no operand pair to carry.
inline void decline_no_row(const std::string& what,
                           std::vector<GestureProposal>& declined) {
    GestureProposal p;
    p.what = what;
    p.admitted = false;
    p.reason = kNoRowEndpointsOnly;
    declined.push_back(p);
}

inline std::string num(double v) {
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%.6g", v);
    return std::string(buf);
}

/// The H/V VALUE snap for an end that landed on no point: within the
/// band, the free coordinate takes the anchor's. Records the note;
/// returns nothing — the caller reads the moved coordinates.
inline void snap_hv(double ax, double ay, double& bx, double& by,
                    double hv_angle_rad, std::vector<std::string>& notes) {
    if (!(hv_angle_rad > 0.0) || !(hv_angle_rad < 0.7853981633974483096))
        return;  // a band of [0, π/4) — beyond it both axes would claim
    const double dx = bx - ax;
    const double dy = by - ay;
    const double tan_band = std::tan(hv_angle_rad);
    if (dx != 0.0 && dy != 0.0 && std::abs(dy) <= std::abs(dx) * tan_band) {
        by = ay;
        notes.push_back(std::string("horizontal: y1 := y0 = ") + num(ay) +
                        " (" + kAxesQueued + ")");
    } else if (dy != 0.0 && dx != 0.0 &&
               std::abs(dx) <= std::abs(dy) * tan_band) {
        bx = ax;
        notes.push_back(std::string("vertical: x1 := x0 = ") + num(ax) +
                        " (" + kAxesQueued + ")");
    }
}

} // namespace sketch_inference_detail

/// infer_gesture — THE FUNCTION. `chains` is the recipe as it stands,
/// `authored` its constraint list; the gesture's points are the raw
/// pointer positions in world units; `world_per_px` the view's scale
/// (the display world's door); `snaps_enabled` false (the user holds
/// the suppress modifier) writes the pointer's raw values and infers
/// nothing but the exact-joint chaining. Pure: no state, no Qt, the
/// same inputs the same answer.
inline GestureInference infer_gesture(
    const std::vector<SketchChain>& chains,
    const std::vector<SketchConstraint>& authored, const SketchGesture& g,
    double world_per_px, const SnapBands& bands = {},
    bool snaps_enabled = true) {
    using sketch_inference_detail::admit_authored;
    using sketch_inference_detail::anchor_chain;
    using sketch_inference_detail::decline_no_row;
    using sketch_inference_detail::new_chain;
    using sketch_inference_detail::num;
    using sketch_inference_detail::propose;
    using sketch_inference_detail::same_point;
    using sketch_inference_detail::snap_hv;
    using sketch_inference_detail::would_be;

    GestureInference out;
    const std::vector<NotablePoint> points = notable_points(chains);
    const auto snap = [&](double x, double y) {
        if (!snaps_enabled) return PointSnap{};
        return snap_point(points, x, y, world_per_px,
                          bands.point_radius_px);
    };
    const auto label = [&](const NotablePoint& t) {
        return notable_label(chains, t);
    };
    const auto er = [&](std::size_t chain, std::size_t entity) {
        return SketchEntityRef{chain, entity};
    };
    const auto coincidence = [&](const std::string& what, std::size_t chain,
                                 std::size_t idx, bool is_end,
                                 const NotablePoint& t,
                                 const std::vector<SketchChain>& wb) {
        // The model is rebuilt per proposal against the would-be
        // recipe plus what already landed — the admission always sees
        // the recipe the gesture would leave.
        SketchSolveModel model(wb);
        admit_authored(model, authored);
        for (const SketchConstraint& c : out.constraints) {
            try {
                model.add_constraint(c);
            } catch (const std::exception&) {
            }
        }
        propose(what, model,
                constraint_coincidence(
                    SketchPointRef(er(chain, idx), is_end),
                    SketchPointRef(t.entity, t.is_end)),
                out.constraints, out.declined);
    };
    const double two_pi = static_cast<double>(kTwoPi);

    switch (g.kind) {
    case SketchGesture::Kind::Segment: {
        const PointSnap sa = snap(g.ax, g.ay);
        const PointSnap sb = snap(g.bx, g.by);
        const double ax = sa.snapped ? sa.target.x : g.ax;
        const double ay = sa.snapped ? sa.target.y : g.ay;
        double bx = sb.snapped ? sb.target.x : g.bx;
        double by = sb.snapped ? sb.target.y : g.by;
        bool end_snapped = sb.snapped;
        if (sa.snapped && sb.snapped && same_point(sa.target, sb.target)) {
            // Both ends on ONE point: the snap would collapse the
            // segment — declined and named, the raw end stands.
            GestureProposal p;
            p.what = "the end on " + label(sb.target);
            p.reason = "declined — the start is on the same point (the "
                       "segment would collapse); the pointer's raw end "
                       "stands";
            out.declined.push_back(p);
            bx = g.bx;
            by = g.by;
            end_snapped = false;
        }
        if (sa.snapped)
            out.notes.push_back("start → " + label(sa.target));
        if (end_snapped)
            out.notes.push_back("end → " + label(sb.target));
        if (snaps_enabled && !end_snapped)
            snap_hv(ax, ay, bx, by, bands.hv_angle_rad, out.notes);
        if (ax == bx && ay == by) {
            out.refusal = "segment refused: the two ends are one point "
                          "after the snap";
            return out;
        }
        out.entities.push_back(
            sketch_segment(math::Vec2d{ax, ay}, math::Vec2d{bx, by}, true));
        // The chain: the start's endpoint, else the end's, else the
        // exact joint, else a new one.
        std::size_t chain = anchor_chain(points, ax, ay, new_chain(chains));
        if (end_snapped && sb.target.kind == NotableKind::Endpoint)
            chain = sb.target.entity.chain;
        if (sa.snapped && sa.target.kind == NotableKind::Endpoint)
            chain = sa.target.entity.chain;
        out.chain_target = chain;
        std::vector<SketchChain> wb =
            would_be(chains, chain, out.entities);
        const std::size_t idx = wb[chain].entities.size() - 1;
        if (sa.snapped && sa.target.kind == NotableKind::Endpoint) {
            coincidence("the coincidence (" + sketch_point_label(wb,
                          SketchPointRef(er(chain, idx), false)) + " = " +
                          label(sa.target) + ")",
                        chain, idx, false, sa.target, wb);
            out.notes.push_back("the start's coincidence authored");
        } else if (sa.snapped) {
            decline_no_row("the coincidence (the start = " + label(sa.target) + ")",
                           out.declined);
        }
        if (end_snapped && sb.target.kind == NotableKind::Endpoint) {
            coincidence("the coincidence (" + sketch_point_label(wb,
                          SketchPointRef(er(chain, idx), true)) + " = " +
                          label(sb.target) + ")",
                        chain, idx, true, sb.target, wb);
            out.notes.push_back("the end's coincidence authored");
        } else if (end_snapped) {
            decline_no_row("the coincidence (the end = " + label(sb.target) + ")",
                           out.declined);
        }
        break;
    }
    case SketchGesture::Kind::Circle: {
        const PointSnap sc = snap(g.ax, g.ay);
        const PointSnap sr = snap(g.bx, g.by);
        const double cx = sc.snapped ? sc.target.x : g.ax;
        const double cy = sc.snapped ? sc.target.y : g.ay;
        double rx = sr.snapped ? sr.target.x : g.bx;
        double ry = sr.snapped ? sr.target.y : g.by;
        bool rim_snapped = sr.snapped;
        if (sc.snapped && sr.snapped && same_point(sc.target, sr.target)) {
            GestureProposal p;
            p.what = "the rim on " + label(sr.target);
            p.reason = "declined — the centre is on the same point (the "
                       "radius would vanish); the pointer's raw rim stands";
            out.declined.push_back(p);
            rx = g.bx;
            ry = g.by;
            rim_snapped = false;
        }
        const double r = std::hypot(rx - cx, ry - cy);
        if (!(r > 0.0)) {
            out.refusal = "circle refused: r = 0 after the snap";
            return out;
        }
        // A circle has no endpoint: every snap is a VALUE, and the
        // coincidence the landing implies is declined by the
        // vocabulary — named, never silent.
        if (sc.snapped) {
            out.notes.push_back("centre → " + label(sc.target));
            decline_no_row("the coincidence (the centre = " +
                           label(sc.target) + ")", out.declined);
        }
        if (rim_snapped) {
            out.notes.push_back("rim → " + label(sr.target) +
                                " (r = " + num(r) + ")");
            decline_no_row("the coincidence (the rim = " +
                           label(sr.target) + ")", out.declined);
        }
        out.entities.push_back(sketch_circle(math::Vec2d{cx, cy}, r, false));
        // A circle has no endpoint: the exact-joint chaining applies
        // to nothing; the circle opens (or reuses) a chain of its own.
        out.chain_target = new_chain(chains);
        break;
    }
    case SketchGesture::Kind::Arc: {
        const PointSnap sc = snap(g.ax, g.ay);
        const PointSnap ss = snap(g.bx, g.by);
        const PointSnap se = snap(g.cx, g.cy);
        const double cx = sc.snapped ? sc.target.x : g.ax;
        const double cy = sc.snapped ? sc.target.y : g.ay;
        double sx = ss.snapped ? ss.target.x : g.bx;
        double sy = ss.snapped ? ss.target.y : g.by;
        bool start_snapped = ss.snapped;
        if (sc.snapped && ss.snapped && same_point(sc.target, ss.target)) {
            GestureProposal p;
            p.what = "the start on " + label(ss.target);
            p.reason = "declined — the centre is on the same point (the "
                       "radius would vanish); the pointer's raw start stands";
            out.declined.push_back(p);
            sx = g.bx;
            sy = g.by;
            start_snapped = false;
        }
        const double r = std::hypot(sx - cx, sy - cy);
        const double a0 = std::atan2(sy - cy, sx - cx);
        double ex = se.snapped ? se.target.x : g.cx;
        double ey = se.snapped ? se.target.y : g.cy;
        bool end_snapped = se.snapped;
        if (sc.snapped && se.snapped && same_point(sc.target, se.target)) {
            GestureProposal p;
            p.what = "the end on " + label(se.target);
            p.reason = "declined — the centre is on the same point (the "
                       "end angle would be undefined); the pointer's raw "
                       "end stands";
            out.declined.push_back(p);
            ex = g.cx;
            ey = g.cy;
            end_snapped = false;
        }
        // The radius: an end that snaps writes r and a1 together —
        // unless the start is held on a point (its radius stands, and
        // the end turns to its angle alone).
        const bool start_held = start_snapped;
        const double r_end =
            end_snapped && !start_held ? std::hypot(ex - cx, ey - cy) : r;
        const double a1 = std::atan2(ey - cy, ex - cx);
        const double sweep_raw = a1 - a0;
        const double sweep = sweep_raw - std::floor(sweep_raw / two_pi) * two_pi;
        if (!(r_end > 0.0) || !(sweep > 0.0)) {
            out.refusal = "arc refused: the sweep is degenerate after the snap";
            return out;
        }
        if (sc.snapped) {
            out.notes.push_back("centre → " + label(sc.target));
            decline_no_row("the coincidence (the centre = " +
                           label(sc.target) + ")", out.declined);
        }
        if (start_snapped)
            out.notes.push_back("start → " + label(ss.target) +
                                " (r = " + num(r) + ")");
        if (end_snapped)
            out.notes.push_back("end → " + label(se.target));
        out.entities.push_back(
            sketch_arc(math::Vec2d{cx, cy}, r_end, false, a0, sweep));
        // The chain: the end's endpoint, else the start point's exact
        // joint, else a new one.
        std::size_t chain = new_chain(chains);
        {
            const math::Vec2d sp = arc_start_point(out.entities.front().arc);
            chain = anchor_chain(points, sp.x, sp.y, chain);
        }
        // The end joins its target's chain only when it really lands
        // there: its coincidence is authored, the point IS the target.
        const bool end_lands = end_snapped &&
            se.target.kind == NotableKind::Endpoint &&
            !(start_held && std::abs(std::hypot(ex - cx, ey - cy) - r_end) >
                             kSolveEpsLin);
        if (end_lands) chain = se.target.entity.chain;
        out.chain_target = chain;
        std::vector<SketchChain> wb =
            would_be(chains, chain, out.entities);
        const std::size_t idx = wb[chain].entities.size() - 1;
        // The start is an addressable endpoint too: held on a point,
        // its coincidence is proposed first (the fixed order).
        if (start_snapped && ss.target.kind == NotableKind::Endpoint) {
            coincidence("the coincidence (" + sketch_point_label(wb,
                          SketchPointRef(er(chain, idx), false)) + " = " +
                          label(ss.target) + ")",
                        chain, idx, false, ss.target, wb);
            out.notes.push_back("the start's coincidence authored");
        } else if (start_snapped) {
            decline_no_row("the coincidence (the arc's start = " +
                           label(ss.target) + ")", out.declined);
        }
        if (end_snapped && se.target.kind == NotableKind::Endpoint) {
            if (start_held &&
                std::abs(std::hypot(ex - cx, ey - cy) - r_end) >
                    kSolveEpsLin) {
                // The solver's own band decides whether the coincidence
                // could hold at all: the end is held on the start's
                // radius, the point is off it — declined, named.
                GestureProposal p;
                p.what = "the coincidence (the arc's end = " + label(se.target) + ")";
                p.reason = "declined — the start is held on " +
                           label(ss.target) + " at r = " + num(r_end) +
                           "; the end's point is " +
                           num(std::abs(std::hypot(ex - cx, ey - cy) - r_end)) +
                           " off that radius (the coincidence could not "
                           "hold; the end takes the point's angle alone)";
                out.declined.push_back(p);
            } else {
                coincidence("the coincidence (" + sketch_point_label(wb,
                              SketchPointRef(er(chain, idx), true)) + " = " +
                              label(se.target) + ")",
                            chain, idx, true, se.target, wb);
                out.notes.push_back("the end's coincidence authored");
            }
        } else if (end_snapped) {
            decline_no_row("the coincidence (the arc's end = " +
                           label(se.target) + ")", out.declined);
        }
        break;
    }
    case SketchGesture::Kind::Rectangle: {
        // The macro (ADR-0040 D1's composition): four segments and
        // thirteen constraints in ONE act; the two corners snap.
        const PointSnap sa = snap(g.ax, g.ay);
        const PointSnap sc = snap(g.bx, g.by);
        const double ax = sa.snapped ? sa.target.x : g.ax;
        const double ay = sa.snapped ? sa.target.y : g.ay;
        const double cx = sc.snapped ? sc.target.x : g.bx;
        const double cy = sc.snapped ? sc.target.y : g.by;
        const double w = cx - ax;
        const double h = cy - ay;
        if (w == 0.0 || h == 0.0) {
            out.refusal = "rectangle refused: the width " + num(w) +
                          " or the height " + num(h) +
                          " is zero after the snap (a degenerate side)";
            return out;
        }
        // The CCW normalization: the four corners ordered so the
        // interior sits on the LEFT of every directed edge (the
        // traversal follows the drag, whichever way it went).
        const math::Vec2d A{ax, ay};
        const math::Vec2d C{cx, cy};
        const math::Vec2d B = w * h < 0.0 ? math::Vec2d{ax, cy}
                                           : math::Vec2d{cx, ay};
        const math::Vec2d D = w * h < 0.0 ? math::Vec2d{cx, ay}
                                           : math::Vec2d{ax, cy};
        out.entities.push_back(sketch_segment(A, B, true));
        out.entities.push_back(sketch_segment(B, C, true));
        out.entities.push_back(sketch_segment(C, D, true));
        out.entities.push_back(sketch_segment(D, A, true));
        // The macro's own chain: a NEW one (the rectangle is its own
        // closed contour).
        const std::size_t n = new_chain(chains);
        out.chain_target = n;
        const auto pr = [&](std::size_t e, bool is_end) {
            return SketchPointRef(er(n, e), is_end);
        };
        const std::vector<SketchChain> wb = would_be(chains, n, out.entities);
        // THE PRE-ADMISSION (the atomicity guard): all thirteen admit
        // at the gesture's own geometry, or the whole act refuses.
        SketchSolveModel model(wb);
        admit_authored(model, authored);
        const std::vector<SketchConstraint> macro = {
            constraint_coincidence(pr(0, true), pr(1, false)),
            constraint_coincidence(pr(1, true), pr(2, false)),
            constraint_coincidence(pr(2, true), pr(3, false)),
            constraint_coincidence(pr(3, true), pr(0, false)),
            constraint_parallel(er(n, 0), er(n, 2)),
            constraint_parallel(er(n, 1), er(n, 3)),
            constraint_perpendicular(er(n, 0), er(n, 1)),
            constraint_length(er(n, 0), std::hypot(B.x - A.x, B.y - A.y)),
            constraint_length(er(n, 1), std::hypot(C.x - B.x, C.y - B.y)),
        };
        for (const SketchConstraint& c : macro) {
            const SketchAdmission rec = model.add_constraint(c);
            if (!rec.admitted) {
                out.refusal = "rectangle refused: " + rec.message;
                return out;
            }
            out.constraints.push_back(c);
        }
        if (sa.snapped) {
            out.notes.push_back("corner → " + label(sa.target));
            if (sa.target.kind == NotableKind::Endpoint)
                propose("the coincidence (" + sketch_point_label(wb,
                              pr(0, false)) + " = " + label(sa.target) + ")",
                        model,
                        constraint_coincidence(
                            pr(0, false),
                            SketchPointRef(sa.target.entity, sa.target.is_end)),
                        out.constraints, out.declined);
            else
                decline_no_row("the coincidence (the corner = " +
                               label(sa.target) + ")", out.declined);
        }
        if (sc.snapped) {
            out.notes.push_back("opposite corner → " + label(sc.target));
            if (sc.target.kind == NotableKind::Endpoint)
                propose("the coincidence (" + sketch_point_label(wb,
                              pr(2, false)) + " = " + label(sc.target) + ")",
                        model,
                        constraint_coincidence(
                            pr(2, false),
                            SketchPointRef(sc.target.entity, sc.target.is_end)),
                        out.constraints, out.declined);
            else
                decline_no_row("the coincidence (the opposite corner = " +
                               label(sc.target) + ")", out.declined);
        }
        break;
    }
    }
    return out;
}

} // namespace CAD_0::sdf
