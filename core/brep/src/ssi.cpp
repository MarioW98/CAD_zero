// core/brep/src/ssi.cpp
//
// The analytic SSI table's implementation — ADR-0033 D1.1/D5.1 (G2
// unit 1). One derivation per entry, in the order the ADR's table
// pins them; every disposition the tests pin is computed here and
// nowhere else. Pure functions throughout (ADR-0014): the same
// operands answer the same bytes.
//
// H1 (ADR-0034) — THE ARITHMETIC AND THE DISPATCH, as completed by
//   H2 unit 3 morso 3 (ADR-0035 D4):
//   * every derivation computes in DOUBLE (the exact path's domain)
//     and the p-curve payloads are STORED in double — the BREP
//     parametric domain's own vocabulary (pcurve.hpp, one opinion
//     per world). The double→float demotions that lived at the
//     authoring sites since ADR-0034 D1's boundary row are REMOVED,
//     not converted; the sketch world is entered only at the
//     extrude caps' frontier (float→double, exact, one direction);
//   * the dispatch is TYPED (D3): the operand records are a
//     std::variant of typed payloads built through the surface
//     VISITOR, and the entry selection is a std::visit overload set
//     — the landed pairs are overloads on the REC TYPES, the wall is
//     the generic fallback. No string compare, no dynamic_cast chain:
//     a typo'd family name does not compile.
//
// HYGIENE, verified at morso 3 (the order's pending item): this
// file carries ZERO dynamic_cast — the chain it carried before
// c39ad8b (ADR-0034's acceptance) died with the typed dispatch, all
// of it, and no residue came back (grep is the witness; the exact
// path as a whole — ssi, boolean, factories, extrude, subtract —
// is dynamic_cast-free). The only dynamic_cast chains left in the
// tree are core/io's SDF serializer (native.cpp — the serialization
// world, outside the exact path's jurisdiction and outside this
// morso's scope) and the tests' own type assertions.
#include "CAD_0/brep/ssi.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <variant>

namespace CAD_0::brep {
namespace {

// The periodic domain's constants come from the vocabulary itself
// (pcurve.hpp: kPi/kTwoPi, DOUBLE — the BREP parametric domain's own
// world since morso 3, ADR-0035 D4). No local copy: one declaration
// per constant, the same bytes the factories author.

// --- small helpers --------------------------------------------------------

double norm_two_pi(double a) {
    double r = std::fmod(a, kTwoPi);
    if (r < 0.0) r += kTwoPi;
    return r;
}

std::string num(double v) { return std::to_string(v); }

// The full-period latitude p-curve: ONE Line2 spanning the domain's
// period at v = const (the wall's full-window precedent; the closed
// periodic loop as the domain's horizontal line). DOUBLE END TO END
// (morso 3, ADR-0035 D4): the latitude the derivation computes IS
// the latitude stored — the quantizer that demoted it to the float
// payload died with the float payload itself.
PCurve latitude_pc(double v) {
    return pcurve_segment(math::Vec2d{0.0, v},
                          math::Vec2d{kTwoPi, v},
                          /*interior_left=*/true);
}

// The vertical line p-curve at u = const over the face's authored
// v-window (the boolean will trim within it — the answer spans what
// the face itself spans). Payload domain: double, the BREP domain's
// own world.
PCurve vline_pc(double u, double v0, double v1) {
    return pcurve_segment(math::Vec2d{u, v0},
                          math::Vec2d{u, v1},
                          /*interior_left=*/true);
}

// --- the operand records (typed payloads, ADR-0034 D3) ----------------------

struct PlaneRec {
    math::Vec3d origin{}, normal{}, u_axis{}, v_axis{};
};

struct SphereRec {
    math::Vec3d center{}, pole{}, azimuth{};
    double radius{0.0};
};

enum class CylKind : std::uint8_t { AxisY, AxisZ };

struct CylRec {
    CylKind kind{CylKind::AxisY};
    math::Vec3d axis_point{}, axis_dir{}, azimuth0{};
    double radius{0.0};
    double u_sign{1.0};  // AxisZ only: u = s·azimuth

    // The u of a unit world direction (⊥ the axis) — the inverse of
    // the surface's own parametrization, per placement.
    double u_of(const math::Vec3d& d) const {
        double u = 0.0;
        if (kind == CylKind::AxisZ) {
            const double phi = std::atan2(d.y, d.x);
            u = u_sign > 0.0 ? phi : -phi;
        } else {
            u = std::atan2(-d.z, d.x);
        }
        return norm_two_pi(u);
    }

    // The height coordinate of a world point (the domain's v).
    double v_of(const math::Vec3d& p) const {
        return (p - axis_point).dot(axis_dir);
    }
};

// The five-dash family's payload (K1 m10, ADR-0046 D4): the cone's
// own parameters — the base radius, the height, the placement
// origin — the registered row-8 mathematics' inputs, typed in the
// reader below (the payload-free refusal's own shape, widened by
// the writer that reaches it).
struct ConeRec {
    math::Vec3d origin{};
    double base_radius{0.0};
    double height{0.0};
};
// The families the table refuses without payload mathematics — the
// family NAME is all the record needs (the registered refusals).
struct TorusRec {};
struct NoSurfaceRec {};
struct UnknownFamilyRec {};

// The probe's family (K1 m3, ADR-0042 D5): the spheroid's own
// payload — the center, the semiaxes, the INTRINSIC frame (the pole
// IS the revolution axis; the azimuth the seam meridian's
// reference).
struct EllipsoidRec {
    math::Vec3d center{}, pole{}, azimuth{};
    double a{0.0}, c{0.0};
};

// The typed payload of one operand's surface.
using SurfaceRec = std::variant<std::monostate, PlaneRec, SphereRec,
                                CylRec, ConeRec, TorusRec, EllipsoidRec,
                                NoSurfaceRec, UnknownFamilyRec>;

// The operand record: the family (the enum — one naming authority)
// with its typed payload, plus the provenance fields the gates read.
struct SurfRecord {
    SurfaceFamily family{SurfaceFamily::Unknown};
    bool approximated{false};
    double declared_tol{0.0};
    const Face* face{nullptr};
    SurfaceRec rec{std::monostate{}};
};

// THE PAYLOAD READER — the surface visitor (no string compare, no
// dynamic_cast chain; the typed overloads are the whole extraction).
struct SsiSurfaceReader : SurfaceVisitor {
    SurfRecord r;

    void from(const SurfaceGeometry& s) {
        r.family = s.family();
        s.accept(*this);
    }

    void visit(const PlaneSurface& s) override {
        PlaneRec p;
        p.origin = s.origin();
        p.normal = s.normal_vec().normalized();
        p.u_axis = s.u_axis();
        p.v_axis = s.v_axis();
        r.rec = p;
    }

    void visit(const SphereSurface& s) override {
        SphereRec sp;
        sp.center = s.origin();
        sp.radius = s.radius();
        sp.pole = s.pole().normalized();
        sp.azimuth = s.azimuth().normalized();
        r.rec = sp;
    }

    void visit(const CylinderZSurface& s) override {
        CylRec c;
        c.kind = CylKind::AxisZ;
        c.axis_point = {s.axis_center().x, s.axis_center().y, s.z_base()};
        c.axis_dir = {0.0, 0.0, 1.0};
        c.radius = s.radius();
        c.u_sign = s.u_sign() > 0.0 ? 1.0 : -1.0;
        fill_azimuth0(c, s);
        r.rec = c;
    }

    void visit(const CylinderSurface& s) override {
        CylRec c;
        c.kind = CylKind::AxisY;
        c.axis_point = s.origin();
        c.axis_dir = {0.0, 1.0, 0.0};
        c.radius = s.radius();
        c.u_sign = 1.0;
        fill_azimuth0(c, s);
        r.rec = c;
    }

    void visit(const ConeSurface& c) override {
        ConeRec k;
        k.origin = c.origin();
        k.base_radius = c.base_radius();
        k.height = c.height();
        r.rec = k;
    }
    void visit(const TorusSurface&) override { r.rec = TorusRec{}; }

    void visit(const EllipsoidSurface& s) override {
        EllipsoidRec e;
        e.center = s.origin();
        e.pole = s.pole().normalized();
        e.azimuth = s.azimuth().normalized();
        e.a = s.equatorial_semiaxis();
        e.c = s.polar_semiaxis();
        r.rec = e;
    }

protected:
    void unhandled() override {
        // A subclass the vocabulary does not know: the honest wall.
        r.rec = UnknownFamilyRec{};
    }

private:
    // The u = 0 meridian direction, from the surface's own
    // parametrization (robust to any future placement): the unit
    // direction from the axis to evaluate(0, 0).
    void fill_azimuth0(CylRec& c, const SurfaceGeometry& s) {
        if (c.radius > 0.0) {
            c.azimuth0 = (s.evaluate(0.0, 0.0) - c.axis_point).normalized();
        }
    }
};

// The face with this id, or the loud caller-bug refusal (the
// query_face culture: diagnosis + remedy).
const Face& face_by_id(const BRepBody& body, FaceId id, const char* who) {
    for (const auto& f : body.solid.shell().faces())
        if (f.id() == id) return f;
    std::ostringstream os;
    os << "ssi_query: no face with id " << id << " in operand " << who
       << " (" << body.face_count() << " face(s) in the shell) — remedy: "
          "ids come from the body's own face numbering (the factories "
          "number by shell order); enumerate with CAD_0.brep.face_count()"
          " / face_query before consulting the table.";
    throw std::invalid_argument(os.str());
}

SurfRecord read_face(const BRepBody& body, FaceId id, const char* who) {
    const Face& f = face_by_id(body, id, who);
    SurfRecord r;
    r.face = &f;
    r.approximated = !f.provenance().is_exact();
    r.declared_tol = f.provenance().linear_tolerance;

    const SurfaceGeometry* s = f.surface();
    if (s == nullptr) {
        r.family = SurfaceFamily::None;
        r.rec = NoSurfaceRec{};
        return r;
    }
    // The typed payload comes from the VISITOR; the face pointer and
    // the Layer-2 fields stay on the SAME record (the merge the
    // entries' gates and windows read).
    SsiSurfaceReader reader;
    reader.from(*s);
    reader.r.face = r.face;
    reader.r.approximated = r.approximated;
    reader.r.declared_tol = r.declared_tol;
    return reader.r;
}

// The frame budget, DERIVED from the face's own record: a face whose
// loops carry typed cuts beyond the seam structure (distinct edge ids
// beyond the seam's single one) has its frame budgeted. The seam-only
// factory sphere reads 1; a boolean survivor (unit 2's world) and the
// test's authored record read more. The record is the thing under
// test — this walk honors it, it does not launder it.
std::size_t distinct_loop_edges(const Face& f) {
    std::set<EdgeId> ids;
    for (const auto& loop : f.loops())
        for (const auto& ce : loop.coedges()) ids.insert(ce.edge());
    return ids.size();
}

bool face_is_budgeted(const Face& f) { return distinct_loop_edges(f) > 1; }

// Does the sphere's stored pole already type the entry's canonical
// axis (parallel, either sign)? The cosine band reads the declared
// tolerance — the same value every classification in this file reads.
bool pole_serves(const SphereRec& s, const math::Vec3d& axis, double tol) {
    return std::abs(s.pole.dot(axis.normalized())) >= 1.0 - tol;
}

// The face's authored v-window (the line p-curves' span), from its
// own segment p-curves. False when not derivable — the caller refuses
// loudly (never a guessed span). PAYLOAD DOMAIN: the window is the
// face's own authored double bytes, read verbatim (morso 3: the
// window reads the same world the payloads store).
bool face_v_window(const Face& f, double& v0, double& v1) {
    bool any = false;
    for (const auto& loop : f.loops())
        for (const auto& ce : loop.coedges()) {
            const PCurve* p = ce.p_curve();
            if (p == nullptr || p->kind != PCurve::Kind::Segment) continue;
            for (const math::Vec2d pt : {p->segment.a, p->segment.b}) {
                if (!any) {
                    v0 = v1 = pt.y;
                    any = true;
                } else {
                    v0 = std::min(v0, pt.y);
                    v1 = std::max(v1, pt.y);
                }
            }
        }
    return any;
}

// The out-of-table record builder — the wall speaks with one voice.
SsiResult wall(SsiResult r, std::string message) {
    r.kind = SsiResult::Kind::OutOfTable;
    r.curves.clear();
    r.a.pcurves.clear();
    r.b.pcurves.clear();
    r.message = std::move(message);
    return r;
}

// --- the sphere operand's domain answer -----------------------------------
//
// The latitude of the plane {x : (x − c)·p̂ = k} on the sphere, in the
// frame whose (unit) pole is `pole`: v = arccos(k / R). The same
// closed form serves the stored pole (no re-frame: k measured on it)
// and the entry's canonical axis (the re-framed domain).
double latitude_v(double k, double R) {
    return std::acos(std::clamp(k / R, -1.0, 1.0));
}

// The budget refusal's words, shared by the entries (one voice).
SsiResult refuse_budget(SsiResult& out, const SurfRecord& sp_rec,
                        const char* entry) {
    return wall(
        out,
        std::string("ssi_query: ") + entry +
            " refused — the frame budget: the latitude is typed only in "
            "a frame whose pole is the operation's canonical axis, but "
            "this sphere face carries typed cuts beyond the seam (" +
            std::to_string(distinct_loop_edges(*sp_rec.face)) +
            " distinct edges): one frame = one axis family per face "
            "(ADR-0033 D1.1), and the stored family's cuts would go "
            "untyped under the requested axis — out-of-table, the "
            "accepted boundary (option (i)). Remedy: reorient the "
            "operands (cut ⊥ the budgeted axis), re-frame before the "
            "cuts land, accept the faceted path, or await the boolean "
            "unit's cut-aware re-frame (G2 unit 2).");
}

// THE WALL'S MESSAGE SELECTOR — the refusal is DERIVED from the typed
// family enums (H1, ADR-0034 D3): one fallback, the named owners
// selected by the enum, in the order the original ladder read them
// (cone first, torus, then the landed pairs' owners are the explicit
// overloads above, then the surfaceless, then the generic wall).
SsiResult refusal_for(const SurfRecord& ra, const SurfRecord& rb,
                      SsiResult& out) {
    const bool has_cone = ra.family == SurfaceFamily::Cone ||
                          rb.family == SurfaceFamily::Cone;
    const bool has_torus = ra.family == SurfaceFamily::Torus ||
                           rb.family == SurfaceFamily::Torus;
    const bool has_plane = ra.family == SurfaceFamily::Plane ||
                           rb.family == SurfaceFamily::Plane;
    const bool has_cyl = ra.family == SurfaceFamily::Cylinder ||
                         rb.family == SurfaceFamily::Cylinder;
    const bool has_ellipsoid =
        ra.family == SurfaceFamily::Ellipsoid ||
        rb.family == SurfaceFamily::Ellipsoid;
    const bool has_none = ra.family == SurfaceFamily::None ||
                          rb.family == SurfaceFamily::None;
    const std::string pair = family_name(ra.family) +
                             std::string("×") + family_name(rb.family);

    if (has_cone) {
        // K1 m10, ADR-0046 D4: the writer EXISTS — the plane×cone ⊥
        // entry answers above; what reaches THIS branch is every
        // other pair (the quartic classes, the oblique secants) —
        // refused with the pair named, the register's own words
        // kept honest: out of the table by scope, never secrecy.
        return wall(out,
            "ssi_query: " + pair + " — outside the landed table "
            "(the cone's reachable entry is plane×cone perpendicular "
            "to the axis, K1 m10 ADR-0046 D4; the oblique sections are "
            "the secant family, the sinusoid's sibling — refused; the "
            "cone×cone and cylinder×cone pairs are the quartic class "
            "on the conic pair, Bézout named — option (i), the wall, "
            "ADR-0033 D1.1 row 8's own register). Remedy: reorient the "
            "operands (cut perpendicular to the cone's axis), accept "
            "the faceted path, or await the boolean unit's "
            "cut-aware extension.");
    }
    if (has_ellipsoid && !has_plane && !has_cyl) {
        // The probe's remaining pairs (K1 m3, ADR-0042 D5): the
        // ellipsoid's own entries (plane ⊥, cylinder coaxial, the
        // pair itself) answered in the dispatch above; what reaches
        // the generic fallback is the quartic-and-beyond set —
        // sphere×ellipsoid (Bézout, the sphere×torus precedent's
        // form), torus×ellipsoid (out on degree). The cone pairs
        // never reach here (the cone clause above owns them).
        return wall(out,
            "ssi_query: " + pair + " — the intersection is the "
            "quadric-pair quartic or worse (Bézout for the "
            "sphere pair, degree for the torus pair), typed in "
            "neither domain — the wall (option (i); the ellipsoid's "
            "typed rows are the plane ⊥ axis and cylinder coaxial "
            "entries, ADR-0042 D5). Remedy: reorient the operands "
            "toward the typed rows, accept the faceted path (the "
            "bridge's own world), or await G3's splines.");
    }
    if (has_torus) {
        return wall(out,
            "ssi_query: " + pair + " — the toroidal entries (ADR-0033 "
            "D1.1 rows 9–10: plane×torus ⊥ axis, cylinder×torus coaxial) "
            "are registered for the fillet's unit (D3/D5.3), where the "
            "rolling-ball construction consumes them by construction "
            "(the tangency circles are built, then tabled) — declared "
            "by the register, not discovered by the user. Remedy: await "
            "the fillet unit; no authored body carries a torus face "
            "before it.");
    }
    if (has_plane && has_cyl) {
        return wall(out,
            "ssi_query: plane×cylinder (perpendicular or parallel) — "
            "landed in the EXACT SUBTRACT's own SSI entry (G1 unit 4, "
            "ADR-0032 D5: the ⊥ circle with its Line2 on the cylinder "
            "domain, the ∥ line pair with the tangent and empty "
            "cases) — the table's general dispatch for these exact "
            "classes arrives with the booleans (G2 unit 2). The "
            "OBLIQUE class is ANSWERED since S10 (ADR-0050, i → ii): "
            "a periodic BSpline3 at declared error, both domains' "
            "p-curves beside it — reach it with an oblique pair. "
            "Remedy: consult the subtract for the exact classes, "
            "or pass an oblique plane×cylinder pair for the "
            "approximated answer.");
    }
    if (has_plane) {
        return wall(out,
            "ssi_query: plane×plane — landed in the POLYGON booleans "
            "(Phase D, ADR-0024/0025: the convex-polyhedra class, the "
            "slab decomposition's own intersection); the SSI table does "
            "not duplicate a landed opinion. Remedy: consult the "
            "boolean operations (bool_union / bool_subtract / "
            "bool_intersect).");
    }
    if (has_none) {
        return wall(out,
            "ssi_query: " + pair + " — a face without a surface "
            "has no geometry to intersect. Remedy: report the body "
            "(its authoring path produced a surfaceless face).");
    }
    return wall(out,
        "ssi_query: " + pair + " is outside the analytic table's "
        "dispatch (the table knows plane, sphere and the two cylinder "
        "placements; the symmetric images are the same entries). "
        "Remedy: report the body — a new family would be a kernel "
        "extension, not a silent skip.");
}

// The lambda-visitor idiom: the overload set for std::visit below.
template <class... Ts>
struct overloaded : Ts... {
    using Ts::operator()...;
};
template <class... Ts>
overloaded(Ts...) -> overloaded<Ts...>;

// --- the four entries, one derivation each (ADR-0033 D1.1) ----------------

// ENTRY 4: plane × sphere (d < R): the circle √(R²−d²) at the foot of
// the perpendicular; Circle2 on the plane's own domain; the latitude
// Line2 on the sphere's domain re-framed to the plane's normal (or
// typed in the stored frame when the pole already serves).
SsiResult entry_plane_sphere(const PlaneRec& pl, const SphereRec& sp,
                             const SurfRecord& sp_rec, SsiResult& out,
                             double tol, SsiDomainAnswer& plane_dom,
                             SsiDomainAnswer& sph_dom) {
    const math::Vec3d n = pl.normal;
    const double R = sp.radius;
    const double d = (sp.center - pl.origin).dot(n);
    const double ad = std::abs(d);

    if (ad > R + tol) {
        out.kind = SsiResult::Kind::Empty;
        out.message = "separate (|d| = " + num(ad) +
                      " > R = " + num(R) + ": the plane misses the "
                      "sphere)";
        return out;
    }
    // THE BAND TEST IN COMPARISON FORM — THE ZOO'S THIRD CATCH (K1
    // m4, ADR-0041 D1.2 — the band-edge crack): the subtraction
    // |‖d‖−R| ≤ tol cracks on the edge authored as fl(R + 1·tol) —
    // the rounded difference reads 1.0000000001e-06 > tol (the
    // cancellation), and the member falls through the crack between
    // the separate test above and this one into the CIRCLE branch,
    // where R²−d² < 0 clamps to the radius-0 p-curve the authoring
    // contract REFUSES — the zoo's k = +1 member (R = 2, the plane
    // at R + tol) crashed exactly there: pcurve_circle radius 0.
    // The comparison form — the same shape the separate gate above
    // already reads — is cancellation-free: the authored edge double
    // satisfies it exactly. The registered disposition unchanged:
    // the tie within the band resolves to the POINT.
    if (ad <= R + tol && ad >= R - tol) {
        out.kind = SsiResult::Kind::Point;
        out.point = sp.center - n * (d >= 0.0 ? R : -R);
        out.message = "the tangent point (|d| = R: the plane touches "
                      "the sphere at the foot of the perpendicular)";
        return out;
    }

    out.kind = SsiResult::Kind::Circle;
    // The derivation: the foot of the perpendicular is the circle's
    // center; the radius the classical √(R²−d²); the frame is the
    // plane's own (u, v).
    const math::Vec3d foot = sp.center - n * d;
    const double rr = std::sqrt(std::max(0.0, R * R - d * d));
    SsiCurve c;
    c.kind = SsiCurve::Kind::Circle;
    c.center = foot;
    c.radius = rr;
    c.u_ref = pl.u_axis;
    c.v_ref = pl.v_axis;
    out.curves.push_back(c);

    // The plane-domain p-curve: the Circle2 at the foot's domain
    // coordinates (the same numbers the sketcher would read).
    // DOUBLE END TO END (morso 3): the projection in double, the
    // payload in the domain's own double — the demotion died.
    const math::Vec3d rel = foot - pl.origin;
    const math::Vec2d cu{rel.dot(pl.u_axis), rel.dot(pl.v_axis)};
    plane_dom.pcurves.push_back(
        pcurve_circle(cu, rr, /*hole=*/false));

    // The sphere-domain p-curve: the latitude. The stored frame
    // serves when its pole is parallel to the plane's normal; else
    // the entry DERIVES the re-frame (pole = the normal, azimuth =
    // the plane's u axis) — budget-gated.
    if (pole_serves(sp, n, tol)) {
        // The latitude's height: the SECTION's mean height on the
        // stored pole, −d·(n·p̂) — the m3 ellipsoid entry's own form
        // one family back (its h = −σd). THE ZOO'S SECOND CATCH (K1
        // m4, ADR-0041 D1.2 — the pole-band member): this line read
        // (pl.origin − sp.center)·p̂, which on the exactly parallel
        // planes is the same number, but within the pole band (a
        // tilt up to √(2·tol)) it picks up the origin's IN-PLANE
        // offset — unbounded with the placement: the exhibit (R = 2,
        // θ = 1e-3, the origin 1000 mm off the foot) authored the
        // latitude 0.5954 rad below the section, and the same plane
        // authored at the foot answered a different latitude — the
        // answer was not a pure function of the geometry. The
        // section's own height is placement-independent (identical
        // to the old read on both exactly parallel orientations,
        // ±p̂); the band's registered residual — the true p-curve
        // image oscillates ±ρ·sin θ around the mean — stands
        // declared, unchanged by this cure.
        const double k = -d * n.dot(sp.pole);
        sph_dom.pcurves.push_back(latitude_pc(latitude_v(k, R)));
    } else {
        if (sp_rec.face != nullptr && face_is_budgeted(*sp_rec.face)) {
            return refuse_budget(
                out, sp_rec, "plane×sphere");
        }
        sph_dom.reframe_needed = true;
        sph_dom.frame_pole = n;
        sph_dom.frame_azimuth = pl.u_axis;
        sph_dom.pcurves.push_back(latitude_pc(latitude_v(-d, R)));
    }
    return out;
}

// ENTRY 4b (S10, ADR-0050 — the decision i → ii): plane × cylinder,
// the OBLIQUE class answered at declared error. The exact classes
// keep their owners: ⊥ axis is the exact subtract's circle (the
// pair's route stays with the boolean that authored it, unit 2's
// general dispatch); ∥ axis is the line-pair class, the boolean's
// own; ONLY the oblique middle (0 < |d̂·n| < 1) moves from wall to
// answer.
//
// THE MATHEMATICS (the ADR's own reference, the CYLINDER'S frame —
// the derivation authority, never the plane's):
//     u₁, u₂ = the orthonormal base ⊥ the axis d̂
//     γ(θ) = o + R·(cos θ·u₁ + sin θ·u₂) + v(θ)·d̂,
//     v(θ) = −((o−p₀)·n + R·cos θ·(u₁·n) + R·sin θ·(u₂·n))/(d̂·n)
// γ(θ) lies EXACTLY on the cylinder (radius R by construction) and
// EXACTLY on the plane (the v solves (γ−p₀)·n = 0 by construction)
// — the section ellipse, in closed form per θ. The ANSWER is a
// periodic cubic BSpline3 fitted to γ (the S09 vocabulary, the S10
// periodic door): double the controls from 8 until the INDEPENDENT
// witness grid measures ε ≤ the PAIR's BAND, the cap a LOUD failure.
// The band (S13) is the max of the two faces' own tolerances — the
// default kSectionTol when a face is not at hand — never a constant
// of this file: a face declaring 1e-3 mm converges in fewer controls.
// The p-curves are periodic BSpline2s in BOTH domains, PARAMETER =
// THE DOMAIN COORDINATE (the S09 law): the cylinder's (u = the
// surface's own azimuth law, v = v(θ)) and the plane's own (u,v)
// frame.

// The default section band (ADR-0050's contract, 1e-7 mm): the value
// every subshape carries until a path declares its own (topology.hpp's
// kDefaultSubshapeTolerance) — a DEFAULT, never the fit's hardcoded band.
constexpr double kSectionTol = kDefaultSubshapeTolerance;

// The band of the pair: the max of the two faces' tolerances.
double pair_band(const Face* a, const Face* b) noexcept {
    return std::max(a ? a->tolerance() : kSectionTol,
                    b ? b->tolerance() : kSectionTol);
}

SsiResult entry_plane_cyl_oblique(const PlaneRec& pl, const CylRec& cy,
                                  const Face* plane_face, const Face* cyl_face,
                                  SsiResult& out,
                                  SsiDomainAnswer& plane_dom,
                                  SsiDomainAnswer& cyl_dom) {
    const double band = pair_band(plane_face, cyl_face);
    const math::Vec3d n = pl.normal;
    const math::Vec3d d_hat = cy.axis_dir.normalized();
    const double dn = d_hat.dot(n);
    const double adn = std::abs(dn);

    // The class gate: the oblique middle alone. ⊥ stays with the
    // subtract's exact entry; ∥ stays the boolean's line-pair class
    // (both by name, the honest boundaries). NOTE: this entry is
    // REACHED only from the oblique branch of the pair's dispatch —
    // the gate is the defense in depth, not the router.
    if (adn >= 1.0 - 1e-12) {
        return wall(out,
                    "ssi_query: plane×cylinder perpendicular - the "
                    "exact circle, the EXACT SUBTRACT's own landed "
                    "entry (G1 unit 4, ADR-0032 D5). Remedy: consult "
                    "the subtract.");
    }
    if (adn <= 1e-12) {
        return wall(out,
                    "ssi_query: plane×cylinder parallel - the line "
                    "pair (the tangent and empty cases beside it), "
                    "the EXACT SUBTRACT's own landed entry (G1 unit "
                    "4). Remedy: consult the subtract.");
    }

    // The cylinder's own orthonormal base: e₀ = the seam azimuth,
    // e₁ = d̂ × e₀ (right-handed around the axis — the CylRec's
    // own derived frame, the u_of/v_of discipline's sibling).
    const math::Vec3d e0 = cy.azimuth0.normalized();
    const math::Vec3d e1 = d_hat.cross(e0).normalized();

    const double R = cy.radius;
    const math::Vec3d o = cy.axis_point;
    const math::Vec3d p0 = pl.origin;
    const math::Vec3d w0 = o - p0;
    const double w0n = w0.dot(n);
    const double e0n = e0.dot(n);
    const double e1n = e1.dot(n);

    // γ(θ): the EXACT section point at the parameter θ ∈ [0, 2π).
    const auto gamma = [&](double theta) {
        const double c = std::cos(theta), s = std::sin(theta);
        const double v = -((w0n + R * c * e0n + R * s * e1n) / dn);
        return o + e0 * (R * c) + e1 * (R * s) + d_hat * v;
    };

    // The 3D curve: the periodic fit at the pair's declared error —
    // the band the two faces carry (the S10 contract's 1e-7 mm by
    // default, one order tighter than the bands' decision value
    // kDefaultLinear 1e-6 mm).
    const auto fit3 = BSpline3::fit_periodic_to_tolerance(
        gamma, 0.0, kTwoPi,
        math::Tolerance::linear(band), /*cap=*/512, /*deg=*/3);

    // The p-curves, same door, both domains — PARAMETER = THE DOMAIN
    // COORDINATE (S09's law, the lesson the sinusoid taught). THE
    // TWO DOORS (S10's own lesson, on the record): the cylinder's
    // domain has a SEAM (u is an azimuth, periodic 2π) — its p-curve
    // is a GRAPH v(u), and the closed-curve door interpolates
    // through the seam jump and never converges (the measured
    // 5.449, flat at every refinement — the number that taught the
    // graph door). The PLANE's domain has no seam: its p-curve is a
    // closed curve in the plane's own (u,v), the closed door's own
    // world. The cylinder's u follows the SURFACE'S OWN azimuth law
    // (CylRec::u_of's domain: u = ±θ per u_sign, normalized to
    // [0, 2π)); the plane's (u,v) is the point's own projection
    // (the PlaneSurface rule, evaluate's inverse).
    const double u_sign = cy.u_sign;
    const auto cyl_pc = [&](double theta) {
        const double c = std::cos(theta), s = std::sin(theta);
        const double v = -((w0n + R * c * e0n + R * s * e1n) / dn);
        return math::Vec2d{norm_two_pi(u_sign * theta), v};
    };
    const auto plane_pc = [&](double theta) {
        const math::Vec3d p = gamma(theta) - p0;
        return math::Vec2d{p.dot(pl.u_axis), p.dot(pl.v_axis)};
    };
    const auto fit2_cyl = BSpline2::fit_periodic_graph_to_tolerance(
        cyl_pc, 0.0, kTwoPi,
        math::Tolerance::linear(band), 512, 3);
    const auto fit2_plane = BSpline2::fit_periodic_to_tolerance(
        plane_pc, 0.0, kTwoPi,
        math::Tolerance::linear(band), 512, 3);

    // The answer: the SAME result type, the new kind. ε is the
    // MEASURED maximum (the witness grid's own number, declared in
    // the message — printed, never felt).
    const double eps = fit3.error.max;
    out.kind = SsiResult::Kind::Spline;
    out.provenance = ProvenanceInfo::approximated(eps);
    SsiCurve c;
    c.kind = SsiCurve::Kind::Spline;
    c.spline = fit3.spline;
    c.declared_error = eps;
    out.curves.push_back(std::move(c));
    cyl_dom.spline_pcurves.push_back(std::move(fit2_cyl.spline));
    plane_dom.spline_pcurves.push_back(std::move(fit2_plane.spline));
    std::ostringstream os;
    os << "the oblique section ellipse (|d.n| = " << num(adn)
       << "): the EXACT curve gamma(theta) answered as a periodic "
          "cubic BSpline3 at DECLARED error - epsilon = "
       << std::scientific << std::setprecision(3) << eps
       << " mm, MEASURED on the independent witness grid (3x the "
          "fit samples, half-step offset), controls "
       << fit3.spline.control_count() << " (the doubling ladder "
          "from 8; the pair's band " << num(band)
          << " mm, the max of the two faces' tolerances); "
          "the p-curves are periodic BSpline2s in BOTH "
          "domains at the same declared error (cylinder "
       << fit2_cyl.spline.control_count() << " controls, plane "
       << fit2_plane.spline.control_count() << "), the parameter "
          "the DOMAIN COORDINATE (the S09 law). Provenance "
          "approximated(epsilon) - never laundered as exact.";
    out.message = os.str();
    return out;
}

// ENTRY 8: plane × cone ⊥ axis (either order) — the registered row
// (ADR-0033 D1.1, K1 m10 ADR-0046 D4): the mathematics the table
// carried FOR THE RECORD, executable since the writer's birth, for
// the orientation family the writer makes REACHABLE. The cone's
// axis is +Y by construction (the class's own frame); the cut
// plane must be ⊥ to it — the band test in the comparison form
// entry 4 pins (cancellation-free). The dispositions, registered
// before the code:
//   * ⊥ at height y₀ ∈ [0, h): the CIRCLE at constant slant
//     ρ(y₀) = r(1−y₀/h) — Circle2 on the plane's domain, Line2
//     v = y₀ on the cone's (v IS the height: the parameter line,
//     the registration's own "t = const"; y₀ = 0 reads the base
//     rim circle, the row's own degenerate);
//   * ⊥ through the apex (the band at y₀ = h): the tangent POINT
//     (the section circle's own limit, the double ruling's);
//   * beyond [0−tol, h+tol]: Empty ("separate");
//   * EVERYTHING ELSE — the oblique plane (the secant family,
//     t(θ) = d/(n·û(θ)), the sinusoid's sibling), the vertical
//     through-axis plane (the ruling PAIR, typable and registered
//     but awaiting its orientation class's consumer), the tangent
//     plane along one ruling (the double ruling, the same wait):
//     THE WALL BY NAME, option (i), the pair named in the refusal.
SsiResult entry_plane_cone(const PlaneRec& pl, const ConeRec& co,
                           SsiResult& out, double tol,
                           SsiDomainAnswer& plane_dom,
                           SsiDomainAnswer& cone_dom) {
    const math::Vec3d axis{0.0, 1.0, 0.0};
    const double r = co.base_radius;
    const double h = co.height;
    // The ⊥ band test (the comparison form, entry 4's own
    // discipline — the oblique class refused BEFORE any circle
    // math, the pair named).
    const double perp = std::abs(pl.normal.dot(axis));
    if (perp < 1.0 - tol) {
        return wall(out,
                    "ssi_query: plane×cone oblique (or vertical) - "
                    "the section is the secant family t(theta) = "
                    "d/(n.u_hat(theta)), the sinusoid's sibling "
                    "(the oblique conics), or the through-axis "
                    "ruling pair and the tangent double ruling, "
                    "typable and REGISTERED (ADR-0033 D1.1 row 8) "
                    "but outside this entry's perpendicular family "
                    "and without a consumer today: option (i), the "
                    "wall. Remedy: reorient the operands (cut "
                    "perpendicular to the cone's axis), or accept "
                    "the faceted path.");
    }
    // The section's height: the cone's origin read against the
    // plane, on the axis (the ⊥ family's own coordinate — the
    // plane's y-level where the axis pierces it).
    const double y0 = (pl.origin - co.origin).dot(axis);
    // Empty, beyond the band (the comparison form).
    if (y0 < -tol || y0 > h + tol) {
        out.kind = SsiResult::Kind::Empty;
        out.message = "separate (the plane clears the cone: the "
                      "section height y0 = " + num(y0) +
                      " outside [0, " + num(h) + "])";
        return out;
    }
    // The apex band: the tangent point (the circle's own limit,
    // the tie resolved by the canonical key — never a shrunk
    // circle, the m4 lesson).
    if (h - y0 <= tol) {
        out.kind = SsiResult::Kind::Point;
        out.point = co.origin + math::Vec3d{0.0, h, 0.0};
        out.message = "the tangent point (the plane through the "
                      "apex: the section circle collapses, the "
                      "double ruling's own limit, the registered "
                      "row-8 tie)";
        return out;
    }
    // The circle at constant slant: ρ(y₀) = r(1−y₀/h), the foot on
    // the axis, the plane's own frame for the Circle2.
    const double rho = r * (1.0 - y0 / h);
    const math::Vec3d foot = co.origin + math::Vec3d{0.0, y0, 0.0};
    SsiCurve c;
    c.kind = SsiCurve::Kind::Circle;
    c.center = foot;
    c.radius = rho;
    c.u_ref = pl.u_axis;
    c.v_ref = pl.v_axis;
    out.curves.push_back(c);
    out.kind = SsiResult::Kind::Circle;
    out.message = "the circle at constant slant (rho = " + num(rho) +
                  " at y = " + num(y0) + ", the registered row-8 "
                  "disposition)";
    // The plane-domain p-curve: the Circle2 at the foot's domain
    // coordinates (the same numbers the sketcher would read).
    const math::Vec3d rel = foot - pl.origin;
    const math::Vec2d cu{rel.dot(pl.u_axis), rel.dot(pl.v_axis)};
    plane_dom.pcurves.push_back(pcurve_circle(cu, rho, /*hole=*/false));
    // The cone-domain p-curve: the Line2 v = y₀ — the parameter
    // line, the registration's own "t = const" (the stored frame
    // serves: the axis is INTRINSIC to the class, no re-frame).
    cone_dom.pcurves.push_back(
        pcurve_segment(math::Vec2d{0.0, y0},
                       math::Vec2d{kTwoPi, y0},
                       /*interior_left=*/true));
    return out;
}

// ENTRY 5: sphere × sphere (non-nested): the circle in the RADICAL
// PLANE (subtract the equations: 2(c₂−c₁)·x = ‖c₂‖²−‖c₁‖²+R₁²−R₂² —
// a plane ⊥ the center line, then entry 4's mathematics); each sphere
// re-framed to the center line, azimuth = the derived radical plane's
// own u axis (the PlaneSurface rule — one frame derivation for every
// plane in the house).
SsiResult entry_sphere_sphere(const SphereRec& s1, const SphereRec& s2,
                              const SurfRecord& ra, const SurfRecord& rb,
                              SsiResult& out, double tol) {
    const double R1 = s1.radius, R2 = s2.radius;
    const math::Vec3d w = s2.center - s1.center;
    const double D = w.length();

    if (D <= tol) {
        // THE RADII TIE IN COMPARISON FORM — the zoo's third catch
        // (the band-edge crack, this entry's own site): the
        // subtraction |R1−R2| ≤ tol cracks on the double-edge
        // member (R2 authored as fl(R1 + 1·tol), D = 1·tol — both
        // AT their edges): the rounded difference reads
        // 1.0000000001e-06 > tol and the co-radial dedup MISSED —
        // the pre-cure answer the "concentric, different radii"
        // empty, the class flip at the edge. The comparison form
        // reads the tie TRUE → Coincident, the canonical key's own
        // resolution at the double edge.
        if (R1 <= R2 + tol && R1 >= R2 - tol) {
            out.kind = SsiResult::Kind::Coincident;
            out.message =
                "the co-radial degenerate: equal spheres, same center "
                "— the SAME surface, the co-radial dedup rule's "
                "trigger (the coplanar rule's analog, G1's subtract); "
                "the consuming operation dedups (G2 unit 2), the "
                "table reports the degenerate.";
        } else {
            out.kind = SsiResult::Kind::Empty;
            out.message = "concentric, different radii (nested: one "
                          "sphere entirely inside the other)";
        }
        return out;
    }
    if (D > R1 + R2 + tol) {
        out.kind = SsiResult::Kind::Empty;
        out.message = "separate (D = " + num(D) + " > R1+R2 = " +
                      num(R1 + R2) + ")";
        return out;
    }
    // Both tangency bands in the comparison form — the zoo's third
    // catch (the crack, this entry's tangent sites): the k = +1
    // member at the external edge (D authored as fl(R1+R2+tol))
    // fell through the subtraction test into the RADICAL-PLANE
    // branch, where R1²−h² < 0 clamped to the radius-0 circle — a
    // wrong class with degenerate geometry. The comparison form is
    // cancellation-free at both edges.
    const bool ext_tan =
        D <= R1 + R2 + tol && D >= R1 + R2 - tol;
    const bool int_tan = R1 != R2 &&
        D <= std::abs(R1 - R2) + tol &&
        D >= std::abs(R1 - R2) - tol;
    if (ext_tan || int_tan) {
        out.kind = SsiResult::Kind::Point;
        // The touch point, on the center line, read from the
        // CANONICAL sphere — never the leading operand (THE ZOO'S
        // FIRST CATCH, completed by its FOURTH — the order purity):
        //   EXTERNAL — the BIGGER sphere's foot toward the smaller
        //   (between the spheres: distance R2 from c2 by D = R1+R2);
        //   INTERNAL — the SMALLER sphere's FAR foot (away from the
        //   bigger: s2 smaller (R1 > R2) → c1 + û·R1, the existing
        //   pin; s1 smaller (R2 > R1) → c1 − û·R1 = c2 − û·R2,
        //   distance R2 from c2 by D = R2−R1).
        // THE FIRST CATCH (K1 m4, ADR-0041 D1.2 — the operand-order
        // sweep): the pre-cure code answered c1 + û·R1
        // unconditionally, ON s1 but a full radius INSIDE s2
        // (|P−c2| = D−R1 = 2R1−R2 ≠ R2) — caught red by the
        // swapped-orientation member, cured with the same member
        // green (the counterproof's numbers: R1 = 0.5, R2 = 2,
        // D = 1.5 — the point (−0.5, 0, 0), not (0.5, 0, 0)).
        // THE FOURTH CATCH (the same sweep, one tie over): reading
        // ±R1 from c1 — the LEADING operand — made the answer
        // order-DEPENDENT at the band members (D = the tie ± k·tol):
        // the swapped query read its own leader's foot, a point
        // k·tol away — not a pure function of the geometry. The
        // canonical read (bigger for external, smaller for internal,
        // whichever leads) answers the SAME point at either order;
        // at the exact tie (k = 0) it coincides with every existing
        // pin — the goldens unmoved.
        const bool s1_is_big = R1 >= R2;
        const math::Vec3d c_big =
            s1_is_big ? s1.center : s2.center;
        const math::Vec3d c_small =
            s1_is_big ? s2.center : s1.center;
        const double r_big = s1_is_big ? R1 : R2;
        const double r_small = s1_is_big ? R2 : R1;
        const math::Vec3d u_bs = (c_small - c_big) * (1.0 / D);
        out.point = int_tan ? (c_small + u_bs * r_small)
                            : (c_big + u_bs * r_big);
        out.message = std::string(int_tan ? "internal" : "external") +
                      " tangency (D = " +
                      (int_tan ? "|R1-R2|" : "R1+R2") +
                      ": the spheres touch at one point on the "
                      "center line)";
        return out;
    }
    if (D < std::abs(R1 - R2) - tol) {
        out.kind = SsiResult::Kind::Empty;
        out.message = "nested (D = " + num(D) + " < |R1-R2| = " +
                      num(std::abs(R1 - R2)) +
                      ": one sphere entirely inside the other)";
        return out;
    }

    out.kind = SsiResult::Kind::Circle;
    // The derivation: the RADICAL PLANE — subtract the equations,
    // 2(c₂−c₁)·x = ‖c₂‖²−‖c₁‖²+R₁²−R₂², i.e. the plane ⊥ the
    // center line at h = (D²+R₁²−R₂²)/2D from c₁; the circle's
    // radius ρ = √(R₁²−h²).
    const math::Vec3d u = w * (1.0 / D);
    const double h = (D * D + R1 * R1 - R2 * R2) / (2.0 * D);
    const double rho = std::sqrt(std::max(0.0, R1 * R1 - h * h));
    const math::Vec3d cc = s1.center + u * h;

    // The derived radical plane's frame — the ONE plane-frame rule
    // in the house (the PlaneSurface constructor's own).
    const PlaneSurface radical(cc, u);

    SsiCurve c;
    c.kind = SsiCurve::Kind::Circle;
    c.center = cc;
    c.radius = rho;
    c.u_ref = radical.u_axis();
    c.v_ref = radical.v_axis();
    out.curves.push_back(c);

    // Each sphere's latitude, re-framed to the center line with
    // the radical plane's own azimuth (one derived frame, shared).
    const SphereRec* recs[2] = {&s1, &s2};
    const SurfRecord* srecs[2] = {&ra, &rb};
    SsiDomainAnswer* doms[2] = {&out.a, &out.b};
    for (int i = 0; i < 2; ++i) {
        const SphereRec& s = *recs[i];
        const SurfRecord& srec = *srecs[i];
        SsiDomainAnswer& dom = *doms[i];
        if (pole_serves(s, u, tol)) {
            const double k = (cc - s.center).dot(s.pole);
            dom.pcurves.push_back(latitude_pc(latitude_v(k, s.radius)));
        } else {
            if (srec.face != nullptr && face_is_budgeted(*srec.face)) {
                return refuse_budget(
                out, srec, "sphere×sphere");
            }
            dom.reframe_needed = true;
            dom.frame_pole = u;
            dom.frame_azimuth = radical.u_axis();
            const double k = (cc - s.center).dot(u);
            dom.pcurves.push_back(
                latitude_pc(latitude_v(k, s.radius)));
        }
    }
    return out;
}

// ENTRY 6: cylinder × sphere coaxial (r < R): the TWO circles at
// axial offsets ±√(R²−r²), the cylinder's own radius; Line2 v=const
// on the cylinder domain, latitudes on the sphere re-framed to the
// axis (or typed in the stored frame when the pole already serves —
// the no-reframe path).
SsiResult entry_cyl_sphere(const CylRec& cy, const SphereRec& sp,
                           const SurfRecord& sp_rec, SsiResult& out,
                           double tol, SsiDomainAnswer& cyl_dom,
                           SsiDomainAnswer& sph_dom) {
    const math::Vec3d a = cy.axis_dir;  // unit
    const double r = cy.radius;
    const double R = sp.radius;
    const math::Vec3d e0 = cy.azimuth0;
    const math::Vec3d e1 = a.cross(e0);  // the circle frame's v

    // The coaxiality gate: the sphere's center on the axis (the
    // linear band reads the declared tolerance).
    const math::Vec3d rel = sp.center - cy.axis_point;
    const math::Vec3d perp = rel - a * rel.dot(a);
    if (perp.length() > tol) {
        return wall(
            out,
            "ssi_query: cylinder×sphere non-coaxial (the center sits " +
                num(perp.length()) +
                " off the cylinder's axis): the intersection is the "
                "Viviani-class quartic (the sphere and the cylinder "
                "touching the diameter — the classical closed quartic "
                "with the figure-eight planar projection), and the "
                "p-curves are spherical sinusoids in BOTH domains — "
                "typed in neither, the both-domain criterion's own "
                "exhibit (ADR-0033 D2). Remedy: reorient the "
                "operands (coaxial), accept the faceted path (the "
                "bridge's own world), or await G3's splines.");
    }

    if (R < r - tol) {
        out.kind = SsiResult::Kind::Empty;
        out.message = "contained (R = " + num(R) + " < r = " + num(r) +
                      ": the sphere never reaches the cylindrical "
                      "wall)";
        return out;
    }
    // The radii tie in the comparison form — the zoo's third catch
    // (the crack, this entry's site): the k = −1 member (R authored
    // as fl(r − tol)) fell through the subtraction test into the
    // PAIR branch — two circles 1.4e-3 apart where the tie's key
    // says ONE tangent circle (the m3 counterproof's double-count
    // class, one family back, at the edge). The comparison form
    // reads the tie TRUE.
    if (R <= r + tol && R >= r - tol) {
        out.kind = SsiResult::Kind::Circle;
        SsiCurve c;
        c.kind = SsiCurve::Kind::Circle;
        c.center = sp.center;
        c.radius = r;
        c.u_ref = e0;
        c.v_ref = e1;
        out.curves.push_back(c);
        out.message = "the tangent circle (R = r: the sphere touches "
                      "the wall along its equator)";
        cyl_dom.pcurves.push_back(latitude_pc(cy.v_of(sp.center)));
        if (pole_serves(sp, a, tol)) {
            const double k = 0.0;  // the equatorial plane through c
            sph_dom.pcurves.push_back(
                latitude_pc(latitude_v(k, R)));
        } else {
            if (sp_rec.face != nullptr && face_is_budgeted(*sp_rec.face)) {
                return refuse_budget(
                out, sp_rec,
                                     "cylinder×sphere");
            }
            sph_dom.reframe_needed = true;
            sph_dom.frame_pole = a;
            sph_dom.frame_azimuth = e0;
            sph_dom.pcurves.push_back(latitude_pc(latitude_v(0.0, R)));
        }
        return out;
    }

    out.kind = SsiResult::Kind::CirclePair;
    // The derivation: the sphere meets the wall where the axial
    // offset w satisfies r² + w² = R² — the TWO circles at
    // c ± √(R²−r²)·â, radius r (the ADR's own z = ±√(R²−r²) in
    // the canonical frame). Order: +â first.
    const double wv = std::sqrt(std::max(0.0, R * R - r * r));
    const math::Vec3d cps[2] = {sp.center + a * wv,
                                sp.center - a * wv};
    for (int i = 0; i < 2; ++i) {
        SsiCurve c;
        c.kind = SsiCurve::Kind::Circle;
        c.center = cps[i];
        c.radius = r;
        c.u_ref = e0;
        c.v_ref = e1;
        out.curves.push_back(c);
        cyl_dom.pcurves.push_back(latitude_pc(cy.v_of(cps[i])));
    }
    if (pole_serves(sp, a, tol)) {
        for (int i = 0; i < 2; ++i) {
            const double k = (cps[i] - sp.center).dot(sp.pole);
            sph_dom.pcurves.push_back(
                latitude_pc(latitude_v(k, R)));
        }
    } else {
        if (sp_rec.face != nullptr && face_is_budgeted(*sp_rec.face)) {
            return refuse_budget(
                out, sp_rec,
                                 "cylinder×sphere");
        }
        sph_dom.reframe_needed = true;
        sph_dom.frame_pole = a;
        sph_dom.frame_azimuth = e0;
        for (int i = 0; i < 2; ++i) {
            const double k = (cps[i] - sp.center).dot(a);
            sph_dom.pcurves.push_back(
                latitude_pc(latitude_v(k, R)));
        }
    }
    return out;
}

// ENTRY 7: cylinder × cylinder, parallel, EQUAL radii, offset d < 2r:
// the two lines in the mid-plane, at ±√(r²−d²/4) along the
// right-handed vertical δ̂⊥×â (the ADR's y = ±√(r²−d²/4) in its
// canonical frame); Line2 u=const on each domain, spanning the face's
// OWN authored v-window (derived from its loops — the window the
// boolean will trim within).
SsiResult entry_cyl_cyl(const CylRec& c1, const CylRec& c2,
                        const SurfRecord& ra, const SurfRecord& rb,
                        SsiResult& out, double tol) {
    const math::Vec3d a1 = c1.axis_dir;

    // The parallelism gate (the cosine band reads the declared
    // tolerance — the kParallelDotMin discipline).
    if (std::abs(a1.dot(c2.axis_dir)) < 1.0 - tol) {
        return wall(
            out,
            "ssi_query: cylinder×cylinder non-parallel: the general "
            "pair intersects in an irreducible quartic space curve "
            "(Bézout on the quadric pair; Levin's pencil method the "
            "classical reduction). The named special case cuts both "
            "ways: the Steinmetz disposition (equal radii, "
            "perpendicular axes) degenerates to two ellipses in "
            "SPACE — but on each cylinder's domain the p-curve is "
            "z = r·sin θ, the sinusoid again, typed in NEITHER "
            "domain. The space-curve degeneration does not rescue "
            "the domain curve: the boundary is the domain (ADR-0033 "
            "D2's own proof of strictness). Remedy: reorient the "
            "operands (parallel axes), accept the faceted path, or "
            "await G3's splines.");
    }

    // The equal-radii gate in the comparison form — the zoo's third
    // catch (the crack, this gate's own site): the k = −1 member (r2
    // authored as fl(r1 − tol)) read |r1−r2| =
    // 1.0000000000287557e-06 > tol through the subtraction — the
    // member answered the UNEQUAL-RADII wall at the band's edge; the
    // comparison form reads the tie TRUE, the pair typed.
    if (c1.radius > c2.radius + tol ||
        c1.radius < c2.radius - tol) {
        return wall(
            out,
            "ssi_query: cylinder×cylinder parallel with unequal "
            "radii (r1 = " +
                num(c1.radius) + ", r2 = " + num(c2.radius) +
                "): outside the registered entry (equal radii, "
                "ADR-0033 D1.1 row 7). The acceptance's correction, "
                "on the record: the transverse case |r1-r2| < d < "
                "r1+r2 is two lines in the offset plane x = "
                "(d²+r1²−r2²)/(2d) (u = const on both domains — "
                "typed, admitted by the both-domain criterion; the "
                "drafted 'empty or tangency line' note missed the "
                "interior), awaiting the unit that consumes it; the "
                "tangency boundary (d = r1+r2, |r1-r2|) and the "
                "empty exterior stand as drafted. Remedy: equal "
                "radii, reorient, the faceted path, or await the "
                "entry's extension with its consuming unit.");
    }

    const double r = c1.radius;
    // The perpendicular offset between the axes (either axis
    // serves: parallel).
    const math::Vec3d delta = c2.axis_point - c1.axis_point;
    math::Vec3d dperp = delta - a1 * delta.dot(a1);
    const double d = dperp.length();

    if (d <= tol) {
        out.kind = SsiResult::Kind::Coincident;
        out.message =
            "the co-radial degenerate: coaxial cylinders of equal "
            "radii — the SAME surface, the co-radial dedup rule's "
            "trigger (the coplanar rule's analog, G1's subtract); "
            "the consuming operation dedups (G2 unit 2), the table "
            "reports the degenerate.";
        return out;
    }
    // The tangent band in the comparison form — the zoo's third
    // catch (the crack, this entry's site): the k = +1 member (d
    // authored as fl(2r + tol)) fell through the subtraction test
    // into the PAIR branch, where r² − d²/4 < 0 clamped half to
    // ZERO — two collapsed lines at the mid-plane instead of the
    // tangent double line. The comparison form reads the tie TRUE.
    if (d <= 2.0 * r + tol && d >= 2.0 * r - tol) {
        out.kind = SsiResult::Kind::TangentLine;
        out.message = "the tangent double line (d = 2r: the walls "
                      "touch along the common ruling)";
        const math::Vec3d dh = dperp * (1.0 / d);
        const math::Vec3d p = c1.axis_point + dh * r;
        SsiCurve c;
        c.kind = SsiCurve::Kind::Line;
        c.point = p;
        c.dir = a1;
        out.curves.push_back(c);
        // The p-curve span: the faces' authored v-windows (the
        // domain's own double bytes, read verbatim — morso 3).
        double w1a = 0, w1b = 0, w2a = 0, w2b = 0;
        if (!face_v_window(*ra.face, w1a, w1b) ||
            !face_v_window(*rb.face, w2a, w2b)) {
            return wall(out,
                        "ssi_query: the line pair's p-curves span the "
                        "faces' authored v-windows, and a cylinder "
                        "face's window is not derivable here (no "
                        "typed segment p-curves on the face) — a "
                        "guessed span would misstate the trim. "
                        "Remedy: report the body (its authoring "
                        "path skipped the window).");
        }
        out.a.pcurves.push_back(
            vline_pc(c1.u_of(dh), w1a, w1b));
        out.b.pcurves.push_back(
            vline_pc(c2.u_of(dh * -1.0), w2a, w2b));
        return out;
    }
    if (d > 2.0 * r + tol) {
        out.kind = SsiResult::Kind::Empty;
        out.message = "separate (d = " + num(d) + " > 2r = " +
                      num(2.0 * r) + ")";
        return out;
    }

    out.kind = SsiResult::Kind::LinePair;
    // The derivation: subtract the equations — the intersection
    // lies in the MID-PLANE between the axes, at ±√(r²−d²/4)
    // along the right-handed vertical δ̂⊥×â (the ADR's y = ±√(r²−
    // d²/4) in its canonical frame). Order: the + vertical first.
    const math::Vec3d dh = dperp * (1.0 / d);
    const math::Vec3d vert = dh.cross(a1);
    const double half = std::sqrt(std::max(0.0, r * r - d * d * 0.25));
    const math::Vec3d mid = c1.axis_point + dh * (d * 0.5);
    const math::Vec3d pts[2] = {mid + vert * half, mid - vert * half};
    for (int i = 0; i < 2; ++i) {
        SsiCurve c;
        c.kind = SsiCurve::Kind::Line;
        c.point = pts[i];
        c.dir = a1;
        out.curves.push_back(c);
    }
    double w1a = 0, w1b = 0, w2a = 0, w2b = 0;
    if (!face_v_window(*ra.face, w1a, w1b) ||
        !face_v_window(*rb.face, w2a, w2b)) {
        return wall(out,
                    "ssi_query: the line pair's p-curves span the "
                    "faces' authored v-windows, and a cylinder "
                    "face's window is not derivable here (no typed "
                    "segment p-curves on the face) — a guessed span "
                    "would misstate the trim. Remedy: report the "
                    "body (its authoring path skipped the window).");
    }
    for (int i = 0; i < 2; ++i) {
        out.a.pcurves.push_back(
            vline_pc(c1.u_of((pts[i] - c1.axis_point).normalized()),
                     w1a, w1b));
        out.b.pcurves.push_back(
            vline_pc(c2.u_of((pts[i] - c2.axis_point).normalized()),
                     w2a, w2b));
    }
    return out;
}

// --- THE PROBE'S ENTRIES (K1 m3, ADR-0042 D5) ------------------------------
//
// ENTRY PxE: plane × ellipsoid, the plane ⊥ the STORED axis — the
// sphere's row 4 one family over. The re-frame rule's BOUNDARY, read
// honestly: the spheroid's pole is INTRINSIC (the revolution axis),
// so the entry types ONLY in the stored frame (the pole must already
// serve — for the ellipsoid there is no re-frame, ever). The oblique
// or ∥ section is an ELLIPSE: a conic in the section plane's own
// domain, but the space-curve vocabulary pins circles and lines, and
// the p-curve image on the ellipsoid's (u,v) domain is typed in
// neither — option (i), the wall.
SsiResult entry_plane_ellipsoid(const PlaneRec& pl,
                                const EllipsoidRec& el, SsiResult& out,
                                double tol, SsiDomainAnswer& plane_dom,
                                SsiDomainAnswer& el_dom) {
    const math::Vec3d n = pl.normal;  // unit
    // The stored-pole gate (the cosine band reads the declared
    // tolerance — the same value every classification here reads).
    if (std::abs(n.dot(el.pole)) < 1.0 - tol) {
        return wall(
            out,
            "ssi_query: plane×ellipsoid oblique to the stored axis "
            "(the plane's normal sits " +
                num(std::acos(std::clamp(n.dot(el.pole), -1.0, 1.0))) +
                " rad off the revolution axis): the section is an "
                "ELLIPSE — a conic in the section plane's own domain, "
                "but the space-curve vocabulary pins circles and "
                "lines, and the p-curve image on the ellipsoid's "
                "(u,v) domain is typed in neither — the re-frame rule "
                "cannot serve (the pole is INTRINSIC, ADR-0042 D2), "
                "so the boundary is the wall (option (i)). Remedy: "
                "cut ⊥ the revolution axis, accept the faceted path "
                "(the bridge's own world), or await G3's splines.");
    }
    // The section's latitude: the plane {x : (x−O)·n = 0} with
    // n = ±pole; the center's signed distance d puts the section at
    // the local height h = −σd on the pole (the sphere's own
    // derivation one family over).
    const double d = (el.center - pl.origin).dot(n);
    const double sigma = n.dot(el.pole) >= 0.0 ? 1.0 : -1.0;
    const double h = -sigma * d;

    if (std::abs(h) > el.c + tol) {
        out.kind = SsiResult::Kind::Empty;
        out.message = "separate (|h| = " + num(std::abs(h)) +
                      " > c = " + num(el.c) +
                      ": the plane misses the ellipsoid)";
        return out;
    }
    // The tangent band in the comparison form — the zoo's third
    // catch (the crack, this entry's site): the typed edge members
    // (c = 0.75, h authored as fl(c ± 1·tol)) fell through the
    // subtraction test at BOTH signs — the +1 member into the
    // CIRCLE branch with the radius-0 latitude p-curve the
    // authoring contract refuses (the crash), the −1 member into a
    // real shrunk circle 1.6e-3 (the class flip at the edge). The
    // comparison form reads the tie TRUE at both signs.
    const double ah = std::abs(h);
    if (ah <= el.c + tol && ah >= el.c - tol) {
        out.kind = SsiResult::Kind::Point;
        out.point = el.center + el.pole * (h >= 0.0 ? el.c : -el.c);
        out.message = "the tangent point (|h| = c: the plane touches "
                      "the ellipsoid at the pole)";
        return out;
    }

    out.kind = SsiResult::Kind::Circle;
    // The derivation: the latitude h's circle — radius
    // a·sqrt(1 − h²/c²), centered at C + h·pole, the frame the
    // plane's own (u, v).
    const double rho =
        el.a * std::sqrt(std::max(0.0, 1.0 - h * h / (el.c * el.c)));
    const math::Vec3d cc = el.center + el.pole * h;
    SsiCurve c;
    c.kind = SsiCurve::Kind::Circle;
    c.center = cc;
    c.radius = rho;
    c.u_ref = pl.u_axis;
    c.v_ref = pl.v_axis;
    out.curves.push_back(c);

    // The plane-domain p-curve: the Circle2 at the foot's domain
    // coordinates (the same numbers the sketcher would read).
    const math::Vec3d rel = cc - pl.origin;
    const math::Vec2d cu{rel.dot(pl.u_axis), rel.dot(pl.v_axis)};
    plane_dom.pcurves.push_back(pcurve_circle(cu, rho, false));

    // The ellipsoid-domain p-curve: the latitude Line2 v = const, in
    // the STORED frame (the pole serves by the gate — the spheroid's
    // permanent condition, never a re-frame).
    el_dom.pcurves.push_back(latitude_pc(std::acos(h / el.c)));
    return out;
}

// ENTRY CxE: cylinder × ellipsoid, COAXIAL (the axes collinear) —
// the sphere's row 6 one family over: r < a the TWO circles at
// z = ±c·sqrt(1 − r²/a²); r = a the tangent circle (the equator);
// r > a empty.
SsiResult entry_cyl_ellipsoid(const CylRec& cy, const EllipsoidRec& el,
                              SsiResult& out, double tol,
                              SsiDomainAnswer& cyl_dom,
                              SsiDomainAnswer& el_dom) {
    const math::Vec3d a = cy.axis_dir;  // unit
    const double r = cy.radius;

    // The coaxiality gates: the axis ∥ the pole (the cosine band),
    // and the ellipsoid's center ON the axis (the linear band).
    if (std::abs(a.dot(el.pole)) < 1.0 - tol) {
        return wall(
            out,
            "ssi_query: cylinder×ellipsoid non-parallel (the axes sit " +
                num(std::acos(std::clamp(a.dot(el.pole), -1.0, 1.0))) +
                " rad apart): the intersection is the general "
                "quadric-pair quartic (Bézout), typed in neither "
                "domain — the wall (option (i)). Remedy: reorient the "
                "operands (coaxial), accept the faceted path, or "
                "await G3's splines.");
    }
    const math::Vec3d rel = el.center - cy.axis_point;
    const math::Vec3d perp = rel - a * rel.dot(a);
    if (perp.length() > tol) {
        return wall(
            out,
            "ssi_query: cylinder×ellipsoid parallel but offset (the "
            "ellipsoid's center sits " + num(perp.length()) +
                " off the cylinder's axis): the intersection is the "
                "general quadric-pair quartic (Bézout), typed in "
                "neither domain — the wall (option (i)). Remedy: "
                "align the axes, accept the faceted path, or await "
                "G3's splines.");
    }

    if (r > el.a + tol) {
        out.kind = SsiResult::Kind::Empty;
        out.message = "separate (r = " + num(r) + " > a = " + num(el.a) +
                      ": the wall never reaches the ellipsoid)";
        return out;
    }
    // The tangent circle (r = a): the equator, radius a, at the
    // center's height on the axis. The radii tie in the comparison
    // form — the zoo's third catch (the crack, this entry's site):
    // the k = −1 member (r authored as fl(a − tol), a = 1.0) fell
    // through the subtraction test into the PAIR branch with
    // w = c·√max(0, 1−r²/a²) = 0 — two coincident equator circles,
    // the double-count at the edge (the m3 counterproof's own
    // class). The comparison form reads the tie TRUE.
    if (r <= el.a + tol && r >= el.a - tol) {
        out.kind = SsiResult::Kind::Circle;
        const math::Vec3d cc = el.center;
        const math::Vec3d e0 = cy.azimuth0;
        const math::Vec3d e1 = a.cross(e0);
        SsiCurve c;
        c.kind = SsiCurve::Kind::Circle;
        c.center = cc;
        c.radius = el.a;
        c.u_ref = e0;
        c.v_ref = e1;
        out.curves.push_back(c);
        out.message = "the tangent circle (r = a: the wall touches "
                      "the ellipsoid along its equator)";
        cyl_dom.pcurves.push_back(latitude_pc(cy.v_of(el.center)));
        el_dom.pcurves.push_back(latitude_pc(kPi / 2.0));
        return out;
    }

    out.kind = SsiResult::Kind::CirclePair;
    // The derivation: the wall meets the ellipsoid where
    // r²/a² + z²/c² = 1 — the TWO circles at z = ±c·sqrt(1−r²/a²),
    // radius r (the sphere's row 6 one family over). Order: +pole
    // first.
    const double w =
        el.c * std::sqrt(std::max(0.0, 1.0 - r * r / (el.a * el.a)));
    const math::Vec3d e0 = cy.azimuth0;
    const math::Vec3d e1 = a.cross(e0);
    const math::Vec3d cps[2] = {el.center + el.pole * w,
                                el.center - el.pole * w};
    for (int i = 0; i < 2; ++i) {
        SsiCurve c;
        c.kind = SsiCurve::Kind::Circle;
        c.center = cps[i];
        c.radius = r;
        c.u_ref = e0;
        c.v_ref = e1;
        out.curves.push_back(c);
        cyl_dom.pcurves.push_back(latitude_pc(cy.v_of(cps[i])));
        el_dom.pcurves.push_back(
            latitude_pc(std::acos(std::clamp(
                (cps[i] - el.center).dot(el.pole) / el.c, -1.0, 1.0))));
    }
    return out;
}

// ENTRY ExE: ellipsoid × ellipsoid — the Coincident degenerate (the
// dedup rule's trigger) typed; the general pair the WALL (no radical
// plane for spheroids: subtracting the equations leaves a quadric,
// the intersection a quartic — Bézout). The equal-a coaxial pair's
// equator circle is REGISTERED FOR THE RECORD in the wall's own
// words (typable, awaiting its consumer — the cone's row-8 form).
SsiResult entry_ellipsoid_ellipsoid(const EllipsoidRec& e1,
                                    const EllipsoidRec& e2,
                                    SsiResult& out, double tol) {
    // The semiaxes tie in the comparison form — the zoo's third
    // catch (the crack, this entry's site): the edge member (e2's a
    // authored as fl(e1.a + 1·tol)) fell through the subtraction
    // test and the co-radial dedup MISSED — the WALL (the quartic,
    // the remedy text) where the canonical key says Coincident, the
    // class flip at the edge. The comparison form reads the tie
    // TRUE.
    const bool same_semi = e1.a <= e2.a + tol && e1.a >= e2.a - tol &&
                           e1.c <= e2.c + tol && e1.c >= e2.c - tol;
    const bool same_center =
        (e1.center - e2.center).length() <= tol;
    const bool same_axis =
        std::abs(e1.pole.dot(e2.pole)) >= 1.0 - tol;
    if (same_semi && same_center && same_axis) {
        out.kind = SsiResult::Kind::Coincident;
        out.message =
            "the co-radial degenerate: equal semiaxes, same center, "
            "same axis — the SAME mathematical surface (the azimuth "
            "is a frame choice, not geometry), the co-radial dedup "
            "rule's trigger (the coplanar rule's analog, G1's "
            "subtract); the consuming operation dedups, the table "
            "reports the degenerate.";
        return out;
    }
    return wall(
        out,
        "ssi_query: ellipsoid×ellipsoid — the general pair intersects "
        "in the quadric-pair quartic (Bézout; no radical plane for "
        "spheroids — subtracting the equations leaves a quadric, "
        "never a plane as two spheres' subtraction does), typed in "
        "neither domain — the wall (option (i)). REGISTERED FOR THE "
        "RECORD: the coaxial pair with EQUAL equatorial semiaxes "
        "meets at the equator circle z = 0 (subtract the equations: "
        "the z-squared terms cancel to a plane) — typable, awaiting "
        "its consumer (the cone's row-8 form), never called "
        "untypable. Remedy: accept the faceted path, or await the "
        "unit that consumes the registered case.");
}

} // namespace

// ---------------------------------------------------------------------------
// ssi_query — the typed dispatch and the four entries
// ---------------------------------------------------------------------------
SsiResult ssi_query(const BRepBody& body_a, FaceId face_a,
                    const BRepBody& body_b, FaceId face_b, double tol) {
    const SurfRecord ra = read_face(body_a, face_a, "A");
    const SurfRecord rb = read_face(body_b, face_b, "B");

    SsiResult out;
    out.family_a = family_name(ra.family);
    out.family_b = family_name(rb.family);

    // THE PAIR'S BAND (S13): the wall's decisions (tangency, coaxiality,
    // the offset classes, the frame parallelism) read the caller's tol
    // FLOORED at the max of the two faces' tolerances — a face declaring
    // 1e-3 mm cannot be decided at 1e-9. Under the default (1e-7 mm)
    // and the historical tol (1e-6 mm) the floor is the caller's own
    // value: every verdict the suite pins is unchanged.
    tol = std::max(tol, pair_band(ra.face, rb.face));

    // The provenance gate, first: the exact table consults EXACT
    // faces. An approximated operand is the bridge's faceted world —
    // refused with the remedy, never laundered into exact math.
    if (ra.approximated || rb.approximated) {
        const SurfRecord& bad = ra.approximated ? ra : rb;
        return wall(out,
                    "ssi_query: the exact table consults exact faces — "
                    "this operand's face is approximated (tolerance " +
                        num(bad.declared_tol) +
                        " mm, the bridge's faceted world; the family is " +
                        family_name(bad.family) + "), and answering closed-form "
                        "intersection data on a sampled surface would "
                        "present approximated geometry as exact — the "
                        "lie the Layer-2 provenance exists to prevent. "
                        "Remedy: query authored/factory faces (exact/0), "
                        "or take the faceted path (the bridge's own "
                        "world, ADR-0026) for that operand.");
    }

    // THE TYPED ENTRY DISPATCH (H1, ADR-0034 D3): the landed pairs
    // are overloads on the REC TYPES — the admission criterion made a
    // compile-time structure; the wall is the generic fallback. A
    // typo'd family name does not compile.
    return std::visit(overloaded{
        // ---- ENTRY 4: plane × sphere (either order) -------------------
        [&](const PlaneRec& pl, const SphereRec& sp) {
            return entry_plane_sphere(pl, sp, rb, out, tol,
                                      out.a, out.b);
        },
        [&](const SphereRec& sp, const PlaneRec& pl) {
            return entry_plane_sphere(pl, sp, ra, out, tol,
                                      out.b, out.a);
        },

        // ---- ENTRY 5: sphere × sphere ---------------------------------
        [&](const SphereRec& s1, const SphereRec& s2) {
            return entry_sphere_sphere(s1, s2, ra, rb, out, tol);
        },

        // ---- ENTRY 6: cylinder × sphere coaxial (either order) --------
        [&](const CylRec& cy, const SphereRec& sp) {
            return entry_cyl_sphere(cy, sp, rb, out, tol,
                                    out.a, out.b);
        },
        [&](const SphereRec& sp, const CylRec& cy) {
            return entry_cyl_sphere(cy, sp, ra, out, tol,
                                    out.b, out.a);
        },

        // ---- ENTRY 7: cylinder × cylinder, parallel, EQUAL radii ------
        [&](const CylRec& c1, const CylRec& c2) {
            return entry_cyl_cyl(c1, c2, ra, rb, out, tol);
        },

        // ---- THE PROBE'S ENTRIES (K1 m3, ADR-0042 D5): plane ×
        // ellipsoid ⊥ the stored axis (either order) ---------------
        [&](const PlaneRec& pl, const EllipsoidRec& el) {
            return entry_plane_ellipsoid(pl, el, out, tol,
                                         out.a, out.b);
        },
        [&](const EllipsoidRec& el, const PlaneRec& pl) {
            return entry_plane_ellipsoid(pl, el, out, tol,
                                         out.b, out.a);
        },

        // ---- cylinder × ellipsoid coaxial (either order) -------------
        [&](const CylRec& cy, const EllipsoidRec& el) {
            return entry_cyl_ellipsoid(cy, el, out, tol,
                                       out.a, out.b);
        },
        [&](const EllipsoidRec& el, const CylRec& cy) {
            return entry_cyl_ellipsoid(cy, el, out, tol,
                                       out.b, out.a);
        },

        // ---- ellipsoid × ellipsoid: the dedup degenerate typed, the
        // general pair the wall ---------------------------------------
        [&](const EllipsoidRec& e1, const EllipsoidRec& e2) {
            return entry_ellipsoid_ellipsoid(e1, e2, out, tol);
        },

        // ---- ENTRY 4b (S10, ADR-0050 — i → ii): plane × cylinder
        // (either order). The class gate: the OBLIQUE middle is
        // ANSWERED at declared error (the periodic door); the
        // exact classes keep their owners (the subtract's ⊥ circle
        // and ∥ line pair — the honest boundaries, by name).
        [&](const PlaneRec& pl, const CylRec& cy) {
            const double adn =
                std::abs(cy.axis_dir.normalized().dot(pl.normal));
            if (adn > 1e-12 && adn < 1.0 - 1e-12)
                return entry_plane_cyl_oblique(pl, cy, ra.face, rb.face,
                                               out, out.a, out.b);
            return refusal_for(ra, rb, out);
        },
        [&](const CylRec& cy, const PlaneRec& pl) {
            const double adn =
                std::abs(cy.axis_dir.normalized().dot(pl.normal));
            if (adn > 1e-12 && adn < 1.0 - 1e-12)
                return entry_plane_cyl_oblique(pl, cy, rb.face, ra.face,
                                               out, out.b, out.a);
            return refusal_for(ra, rb, out);
        },

        // ---- ENTRY 8 (K1 m10, ADR-0046 D4): plane × cone ⊥ axis
        // (either order) — the registered row's reachable family.
        [&](const PlaneRec& pl, const ConeRec& co) {
            return entry_plane_cone(pl, co, out, tol,
                                     out.a, out.b);
        },
        [&](const ConeRec& co, const PlaneRec& pl) {
            return entry_plane_cone(pl, co, out, tol,
                                     out.b, out.a);
        },

        // ---- THE WALL: the single generic fallback (the refusal
        // message is DERIVED from the typed family enums inside
        // refusal_for — one fallback, no ambiguity, a typo cannot
        // compile). -----------------------------------------------
        [&](const auto&, const auto&) {
            return refusal_for(ra, rb, out);
        },
    }, ra.rec, rb.rec);
}

// ---------------------------------------------------------------------------
// reframe_sphere_face — the re-frame rule's standalone act
// ---------------------------------------------------------------------------
ReframeRecord reframe_sphere_face(BRepBody& body, FaceId face,
                                  const math::Vec3d& pole,
                                  const math::Vec3d& azimuth, double tol) {
    (void)tol;
    // The face, or the loud caller bug (the query_face culture).
    Face* f = nullptr;
    std::size_t index = 0;
    for (std::size_t i = 0; i < body.solid.shell().faces().size(); ++i) {
        if (body.solid.shell().faces()[i].id() == face) {
            f = &body.solid.shell_mut().faces_mut()[i];
            index = i;
            break;
        }
    }
    if (f == nullptr) {
        std::ostringstream os;
        os << "reframe_sphere_face: no face with id " << face
           << " in this body (" << body.face_count()
           << " face(s) in the shell) — remedy: ids come from the body's "
              "own face numbering; enumerate with face_query before "
              "re-framing.";
        throw std::invalid_argument(os.str());
    }

    // The class gate: the sphere — the unit's revolution class. The
    // TYPED payload read (H1, ADR-0034 D3): the visitor, no
    // dynamic_cast chain.
    const SphereSurface* sphere = nullptr;
    {
        struct SphereReader : SurfaceVisitor {
            const SphereSurface* found{nullptr};
            void visit(const SphereSurface& s) override { found = &s; }
        } reader;
        f->surface()->accept(reader);
        sphere = reader.found;
    }
    if (sphere == nullptr) {
        const char* fam =
            f->surface() ? family_name(f->surface()->family())
                          : family_name(SurfaceFamily::None);
        throw std::invalid_argument(
            std::string("reframe_sphere_face: the face is a '") + fam +
            "' — the re-frame table covers the SPHERE (the unit's "
            "revolution class; the cylinder's frame is fixed by its own "
            "axis, a placement is translate_body's job; the cone and "
            "torus have no writer). Remedy: pass a sphere face.");
    }

    // THE FRAME BUDGET: the standalone act serves the SEAM-ONLY face.
    // A face with typed cuts refuses — the incompatible family is the
    // wall, and the compatible one is the boolean unit's own step
    // (unit 2 re-authors the cuts beside the frame); the refusal says
    // so, it does not guess.
    const std::size_t edges = distinct_loop_edges(*f);
    if (edges > 1) {
        throw std::invalid_argument(
            "reframe_sphere_face: the frame budget — the face carries "
            "typed cuts beyond the seam (" +
            std::to_string(edges) +
            " distinct edges), so its frame is budgeted to one axis "
            "family (ADR-0033 D1.1: one frame = one axis family per "
            "face). A standalone re-frame would leave the cuts untyped "
            "under the new axis — out-of-table, the accepted boundary "
            "(option (i)); the family-COMPATIBLE re-frame of a cut face "
            "is the boolean unit's own step (G2 unit 2 re-authors the "
            "cuts beside the frame). Remedy: re-frame before the cuts "
            "land (the seam-only face), or await unit 2's cut-aware "
            "re-frame.");
    }
    if (f->loops().empty() || f->loops()[0].coedges().empty()) {
        throw std::invalid_argument(
            "reframe_sphere_face: the face carries no seam structure to "
            "re-wire — the standalone re-frame serves the factories' "
            "seam-wired sphere (the authored shape, ADR-0023's slit "
            "rectangle); a seamless face is not in the authored class. "
            "Remedy: report the body (its authoring path skipped the "
            "seam wire).");
    }

    // The derived frame (the constructor validates the pair loudly).
    const SphereSurface next(sphere->radius(), sphere->origin(), pole,
                             azimuth);

    // The seam edge — the single edge the (seam-only) loops carry.
    const EdgeId seam = f->loops()[0].coedges()[0].edge();

    // The rebuilt face: the same mathematical object (C, R), the NEW
    // frame, the seam pair re-wired in the SAME slit-rectangle form,
    // the id / provenance / orientation preserved. The seam payloads
    // are the BREP domain's own double constants (the same bytes the
    // factories author — morso 3: the frontier reversed, the float
    // constants retired with it).
    Face nf(std::make_shared<SphereSurface>(next));
    {
        Loop loop;
        CoEdge seam_fwd{seam, false};  // north → south, the RIGHT edge
        seam_fwd.set_p_curve(pcurve_segment(
            math::Vec2d{kTwoPi, 0.0}, math::Vec2d{kTwoPi, kPi},
            /*interior_left=*/true));
        CoEdge seam_rev{seam, true};  // south → north, the LEFT edge
        seam_rev.set_p_curve(pcurve_segment(
            math::Vec2d{0.0, kPi}, math::Vec2d{0.0, 0.0},
            /*interior_left=*/true));
        loop.add_coedge(seam_fwd);
        loop.add_coedge(seam_rev);
        nf.add_loop(std::move(loop));
    }
    nf.set_id(f->id());
    nf.set_provenance(f->provenance());
    nf.set_forward(f->forward());

    // The poles move with the frame (the seam is derived state): the
    // seam edge's v0 → the new north, v1 → the new south.
    const Edge& se = body.edges[seam];
    const math::Vec3d north = sphere->origin() + next.pole() * sphere->radius();
    const math::Vec3d south = sphere->origin() - next.pole() * sphere->radius();
    for (auto& v : body.vertices) {
        if (v.id() == se.vertex(0)) v.set_position(north);
        else if (v.id() == se.vertex(1)) v.set_position(south);
    }

    body.solid.shell_mut().faces_mut()[index] = std::move(nf);
    link_radial_edges(body);

    return ReframeRecord{next.pole(), next.azimuth()};
}

} // namespace CAD_0::brep
