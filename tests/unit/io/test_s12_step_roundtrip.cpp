// tests/unit/io/test_s12_step_roundtrip.cpp
//
// S12 — THE WRITER AND THE ROUNDTRIP (ADR-0052, the imposed frame's step
// 4): the kernel's bodies — authored through the public API, the p-curve
// carrying exact path — serialize to Part 21 AP203 and read back whole.
//
// THE LEVEL OF THE FIXTURES, declared: nine bodies are factories'
// (make_box, make_cylinder, make_sphere, make_cone, make_tetrahedron,
// make_prism of a circle — the Z cylinder —, fillet_edge on a vertical
// box edge — the Y flank —, fillet_ring_edge on a top edge — the ring's
// cylinder flanks —, fillet_rim_edge on a blind hole's rim — the Z
// torus), plus two synthetic single-face rings for the classes no
// factory authors alone (the axis-Y torus and the axis-X cylinder
// flank): together they cover the whole analytic vocabulary — planes
// (oblique normals included), the cylinder's Y/Z/X placements and the
// Y flank, the cone, the sphere, the tori on Y and Z — all nine
// concrete classes, counted in the TU. The kernel's edges carry p-curves, not 3D curves: the writer derives
// each edge's curve from its first coedge's p-curve through its face's
// surface — a line or a circle — and the TU measures that derivation
// against the kernel's own samples (the truth is the p-curve mapped
// through the ORIGINAL surface, 513 samples per edge).
//
// THE SPLINE VOCABULARY, at the level the public API carries it: the
// kernel's BSpline3 (rational and periodic, S09) is an edge's curve
// through the writer's `explicit_curves` door — a rational quadratic
// through a box edge, and a periodic cubic around a cylinder's rim —
// read back as B_SPLINE_CURVE_WITH_KNOTS (with RATIONAL_B_SPLINE_CURVE
// for the rational one). The roundtripped spline's declared epsilon is
// re-measured here against the original curve: the write/read of the
// doubles is exact (std::to_chars), so the band is the original
// curve's own approximation error plus 1e-9 mm.
//
// DETERMINISM (A2): two writes of one body give the same bytes — the
// comparison is a memcmp, never eyes; the hash rides the message.
//
// THE BANDS (A3): the surfaces' parameters within 1e-12 relative; the
// edges on a 513-point grid: conics within 1e-9 mm, splines within the
// declared epsilon plus 1e-9 mm.

#include <doctest/doctest.h>

#include "CAD_0/brep/analytic.hpp"
#include "CAD_0/brep/bspline.hpp"
#include "CAD_0/brep/extrude.hpp"
#include "CAD_0/brep/factory.hpp"
#include "CAD_0/brep/fillet.hpp"
#include "CAD_0/brep/query.hpp"
#include "CAD_0/brep/subtract.hpp"
#include "CAD_0/brep/naming.hpp"
#include "CAD_0/brep/pcurve.hpp"
#include "CAD_0/brep/topology.hpp"
#include "CAD_0/io/step.hpp"
#include "CAD_0/sdf/sketch_entities.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <map>
#include <numeric>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

namespace b = CAD_0::brep;
namespace io = CAD_0::io;
using io::step::CurveRecord;
using io::step::ReadResult;
using io::step::StepError;
using CAD_0::geometry::FeatureId;
using CAD_0::geometry::ShapeId;
using CAD_0::geometry::SubshapeRef;
using CAD_0::math::Vec3d;
using CAD_0::math::Vec2d;

constexpr double kTwoPi = 6.28318530717958647692;
constexpr double kParamBand = 1e-12;  // relative — the surfaces' parameters
constexpr double kConicBand = 1e-9;   // mm — the conic edges on the grid
constexpr double kSplineBand = 1e-9;  // mm — beyond the spline's declared epsilon
constexpr int kGrid = 513;

constexpr double kFilletTol = 1e-9;

// FNV-1a 64, for the determinism message (the memcmp is the verdict).
std::uint64_t fnv1a(const std::string& s) {
    std::uint64_t h = 1469598103934665603ULL;
    for (const unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return h;
}

std::string hex64(std::uint64_t v) {
    std::ostringstream os;
    os << std::hex << std::setw(16) << std::setfill('0') << v;
    return os.str();
}

// ---------------------------------------------------------------------------
// The fixtures
// ---------------------------------------------------------------------------

struct Fixture {
    std::string name;
    std::unique_ptr<b::BRepBody> body;
    std::map<b::EdgeId, CurveRecord> explicit_curves;  // the spline door
    double spline_epsilon{0.0};                        // the original spline's declared error (mm)
    std::function<std::vector<Vec3d>(const b::BRepBody&, b::EdgeId)> truth;  // the original edge's points
};

std::vector<CAD_0::sdf::SketchChain> circle_chains() {
    namespace s = CAD_0::sdf;
    return {s::SketchChain{{s::sketch_circle({0.5f, 0.25f}, 1.25f, false)}}};
}

// The fillet guide of the G2/G5 suites, verbatim in substance.
struct FilletGuide {
    std::unique_ptr<b::BRepBody> box;
    ShapeId vertical2{FeatureId{1}, SubshapeRef{}.push(10), {}};
    ShapeId top1{FeatureId{1}, SubshapeRef{}.push(5), {}};
    b::FilletNaming ctx{FeatureId{2}, &b::naming::kBoxNaming};

    FilletGuide() { box = b::make_box({1.0, 1.0, 1.0}, FeatureId{1}); }
};

// The original edge's points: its first coedge's p-curve through its
// face's surface, in the coedge's traversal order.
std::vector<Vec3d> pcurve_points(const b::BRepBody& body, b::EdgeId eid) {
    for (const b::Face& f : body.solid.shell().faces()) {
        for (const b::Loop& loop : f.loops()) {
            for (const b::CoEdge& ce : loop.coedges()) {
                if (ce.edge() != eid || ce.p_curve() == nullptr || f.surface() == nullptr) continue;
                const b::PCurve& pc = *ce.p_curve();
                std::vector<Vec3d> pts;
                for (int i = 0; i < kGrid; ++i) {
                    const double t = static_cast<double>(i) / static_cast<double>(kGrid - 1);
                    Vec2d uv{};
                    if (pc.kind == b::PCurve::Kind::Segment) uv = pc.segment.a + (pc.segment.b - pc.segment.a) * t;
                    else if (pc.kind == b::PCurve::Kind::Arc) {
                        const double ang = pc.arc.start_angle + pc.arc.sweep * t;
                        uv = pc.arc.center + Vec2d{std::cos(ang), std::sin(ang)} * pc.arc.radius;
                    } else uv = pc.circle.center + Vec2d{std::cos(kTwoPi * t), std::sin(kTwoPi * t)} * pc.circle.radius;
                    pts.push_back(f.surface()->evaluate(uv.x, uv.y));
                }
                return pts;
            }
        }
    }
    return {};
}

// The distance of a point from a reader curve, restricted to its range.
double distance_in_range(const CurveRecord& c, const Vec3d& p) {
    if (c.kind == CurveRecord::Kind::Line) {
        double s = (p - c.location).dot(c.direction);
        s = std::max(c.t0, std::min(c.t1, s));
        return (c.evaluate(s) - p).length();
    }
    if (c.kind == CurveRecord::Kind::Circle) {
        const Vec3d d = p - c.location;
        const double h = d.dot(c.axis);
        const Vec3d radial = d - c.axis * h;
        const double rho = radial.length();
        const Vec3d y = c.axis.cross(c.x_dir);
        const double ang = std::atan2(radial.dot(y), radial.dot(c.x_dir));
        double a = ang;
        while (a < c.t0) a += kTwoPi;
        if (a <= c.t1) return std::sqrt((rho - c.radius) * (rho - c.radius) + h * h);
        return std::min((c.evaluate(c.t0) - p).length(), (c.evaluate(c.t1) - p).length());
    }
    constexpr int kScan = 2048;
    double best_t = c.t0, best = 1e300;
    const double step = (c.t1 - c.t0) / kScan;
    for (int i = 0; i <= kScan; ++i) {
        const double t = c.t0 + step * i;
        const double d = (c.evaluate(t) - p).length_sq();
        if (d < best) {
            best = d;
            best_t = t;
        }
    }
    double lo = std::max(c.t0, best_t - step), hi = std::min(c.t1, best_t + step);
    constexpr double gr = 0.6180339887498949;
    double x1 = hi - gr * (hi - lo), x2 = lo + gr * (hi - lo);
    double f1 = (c.evaluate(x1) - p).length_sq(), f2 = (c.evaluate(x2) - p).length_sq();
    for (int it = 0; it < 80; ++it) {
        if (f1 < f2) {
            hi = x2; x2 = x1; f2 = f1; x1 = hi - gr * (hi - lo); f1 = (c.evaluate(x1) - p).length_sq();
        } else {
            lo = x1; x1 = x2; f1 = f2; x2 = lo + gr * (hi - lo); f2 = (c.evaluate(x2) - p).length_sq();
        }
    }
    return std::sqrt(std::min(f1, f2));
}

bool close(double a, double b, double rel = kParamBand) {
    return std::abs(a - b) <= rel * std::max(1.0, std::max(std::abs(a), std::abs(b)));
}
bool close_vec(const Vec3d& a, const Vec3d& b, double rel = kParamBand) {
    return close(a.x, b.x, rel) && close(a.y, b.y, rel) && close(a.z, b.z, rel);
}
bool same_dir(const Vec3d& a, const Vec3d& b) { return std::abs(a.dot(b)) >= 1.0 - kParamBand; }

// The surfaces compared through the visitor: the concrete class and its parameters.
struct SurfaceCompare : b::SurfaceVisitor {
    const b::SurfaceGeometry* other{nullptr};
    std::string gap;

    // The two axis-Y cylinder classes carry the same geometry (the family
    // class and the ring flank's): the reader places every axis-Y cylinder as
    // CylinderSurface, so the comparison is by the axis line and the radius.
    static bool same_axis_line_y(const b::CylinderSurface& a, const b::CylinderYSurface& b) {
        return close(a.radius(), b.radius(), kParamBand) && close(a.origin().x, b.axis_x(), kParamBand) &&
               close(a.origin().z, b.axis_z(), kParamBand);
    }

    void visit(const b::PlaneSurface& s) override {
        auto* o = dynamic_cast<const b::PlaneSurface*>(other);
        if (o == nullptr) gap = std::string("the class differs: ") + other->type_name();
        else if (!close_vec(s.origin(), o->origin()) || !same_dir(s.normal_vec(), o->normal_vec())) gap = "the plane's parameters differ";
    }
    void visit(const b::CylinderSurface& s) override {
        if (auto* flank = dynamic_cast<const b::CylinderYSurface*>(other); flank != nullptr) {
            if (!same_axis_line_y(s, *flank)) gap = "the axis-Y cylinder's axis line or radius differs";
            return;
        }
        auto* o = dynamic_cast<const b::CylinderSurface*>(other);
        if (o == nullptr) gap = "the class differs: " + std::string(other->type_name());
        // The Y cylinder's height is the class's trimming bound; the reader
        // re-derives it from the face's extent, so it is not compared.
        else if (!close(s.radius(), o->radius(), kParamBand) || !close_vec(s.origin(), o->origin()))
            gap = "the Y cylinder's parameters differ";
    }
    void visit(const b::CylinderZSurface& s) override {
        auto* o = dynamic_cast<const b::CylinderZSurface*>(other);
        if (o == nullptr) gap = std::string("the class differs: ") + other->type_name();
        // The base coordinate along the axis is the reader's convention (the
        // face's lowest section): the axis line and the radius are compared.
        else if (!close(s.radius(), o->radius(), kParamBand) || !close(s.axis_center().x, o->axis_center().x) ||
                 !close(s.axis_center().y, o->axis_center().y))
            gap = "the Z cylinder's parameters differ";
    }
    void visit(const b::CylinderXSurface& s) override {
        auto* o = dynamic_cast<const b::CylinderXSurface*>(other);
        if (o == nullptr) gap = std::string("the class differs: ") + other->type_name();
        else if (!close(s.radius(), o->radius(), kParamBand) || !close(s.axis_y(), o->axis_y()) || !close(s.axis_z(), o->axis_z()))
            gap = "the X cylinder's parameters differ";
    }
    void visit(const b::CylinderYSurface& s) override {
        if (auto* family = dynamic_cast<const b::CylinderSurface*>(other); family != nullptr) {
            if (!same_axis_line_y(*family, s)) gap = "the axis-Y cylinder's axis line or radius differs";
            return;
        }
        auto* o = dynamic_cast<const b::CylinderYSurface*>(other);
        if (o == nullptr) gap = "the class differs: " + std::string(other->type_name());
        else if (!close(s.radius(), o->radius(), kParamBand) || !close(s.axis_x(), o->axis_x()) || !close(s.axis_z(), o->axis_z()))
            gap = "the Y-flank cylinder's parameters differ";
    }
    void visit(const b::SphereSurface& s) override {
        auto* o = dynamic_cast<const b::SphereSurface*>(other);
        if (o == nullptr) gap = std::string("the class differs: ") + other->type_name();
        else if (!close(s.radius(), o->radius(), kParamBand) || !close_vec(s.origin(), o->origin()) ||
                 !same_dir(s.pole(), o->pole()) || !same_dir(s.azimuth(), o->azimuth()))
            gap = "the sphere's parameters differ";
    }
    void visit(const b::ConeSurface& s) override {
        auto* o = dynamic_cast<const b::ConeSurface*>(other);
        if (o == nullptr) gap = std::string("the class differs: ") + other->type_name();
        else if (!close(s.base_radius(), o->base_radius(), kParamBand) || !close(s.height(), o->height(), kParamBand) ||
                 !close_vec(s.origin(), o->origin()))
            gap = "the cone's parameters differ";
    }
    void visit(const b::TorusSurface& s) override {
        auto* o = dynamic_cast<const b::TorusSurface*>(other);
        if (o == nullptr) gap = std::string("the class differs: ") + other->type_name();
        else if (!close(s.major_radius(), o->major_radius(), kParamBand) || !close(s.minor_radius(), o->minor_radius(), kParamBand) ||
                 !close_vec(s.origin(), o->origin()))
            gap = "the Y torus's parameters differ";
    }
    void visit(const b::TorusZSurface& s) override {
        auto* o = dynamic_cast<const b::TorusZSurface*>(other);
        if (o == nullptr) gap = std::string("the class differs: ") + other->type_name();
        else if (!close(s.major_radius(), o->major_radius(), kParamBand) || !close(s.minor_radius(), o->minor_radius(), kParamBand) ||
                 !close(s.axis_center().x, o->axis_center().x) || !close(s.axis_center().y, o->axis_center().y) ||
                 !close(s.z_center(), o->z_center(), 1e-9))
            gap = "the Z torus's parameters differ";
    }

protected:
    void unhandled() override { gap = "a class outside the vocabulary"; }
};

// The whole roundtrip of one fixture: write twice (the bytes equal), read,
// compare topology, surfaces, edges.
void check_roundtrip(const Fixture& fx) {
    const std::string first = io::step::write_body(*fx.body, fx.explicit_curves);
    const std::string second = io::step::write_body(*fx.body, fx.explicit_curves);
    CHECK(first.size() == second.size());
    CHECK(std::memcmp(first.data(), second.data(), first.size()) == 0);
    MESSAGE("S12 determinism: " << fx.name << " — " << first.size() << " bytes, FNV-1a64 " << hex64(fnv1a(first)));

    // A1: the reader digests the writer's file; the PDM + representations chain is complete.
    // The canonical spacing: "#n = NAME(" — OCCT's own, pinned here.
    for (const char* needle : {"FILE_SCHEMA(('CONFIG_CONTROL_DESIGN'))", "= PRODUCT(", "= PRODUCT_DEFINITION_FORMATION(",
                               "= PRODUCT_DEFINITION(", "= PRODUCT_DEFINITION_SHAPE(", "= SHAPE_REPRESENTATION(",
                               "= SHAPE_DEFINITION_REPRESENTATION(", "= MANIFOLD_SOLID_BREP(", "= CLOSED_SHELL(",
                               "SI_UNIT(.MILLI.,.METRE.)", "GEOMETRIC_REPRESENTATION_CONTEXT(3)", "= ADVANCED_FACE(",
                               "= EDGE_CURVE(", "= ORIENTED_EDGE(", "= VERTEX_POINT(", "= AXIS2_PLACEMENT_3D("}) {
        if (!std::strstr(first.c_str(), needle)) FAIL_CHECK(fx.name, ": the file lacks '", std::string(needle), "'");
    }
    // Line endings: LF only, the declared choice.
    CHECK(first.find("\r") == std::string::npos);

    ReadResult r;
    try {
        r = io::step::read_body(first);
    } catch (const StepError& e) {
        FAIL_CHECK(fx.name, ": the reader refused the writer's file: ", e.what());
        return;
    }
    CHECK(r.schema == "CONFIG_CONTROL_DESIGN");
    CHECK_MESSAGE(r.complete(), fx.name, ": the reader recorded refusals on the writer's file, first: ",
                  r.refusals.empty() ? std::string("-") : r.refusals.front());
    REQUIRE(r.body != nullptr);

    const b::BRepBody& src = *fx.body;
    const b::BRepBody& dst = *r.body;
    // ---- the topology
    CHECK(dst.face_count() == src.face_count());
    CHECK(dst.vertices.size() == src.vertices.size());
    CHECK(dst.edges.size() == src.edges.size());
    const auto& sf = src.solid.shell().faces();
    const auto& df = dst.solid.shell().faces();
    REQUIRE(sf.size() == df.size());
    std::set<b::EdgeId> referenced;
    for (std::size_t fi = 0; fi < sf.size(); ++fi) {
        CHECK(df[fi].forward() == sf[fi].forward());
        REQUIRE(sf[fi].surface() != nullptr);
        REQUIRE(df[fi].surface() != nullptr);
        SurfaceCompare cmp;
        cmp.other = df[fi].surface();
        sf[fi].surface()->accept(cmp);
        CHECK_MESSAGE(cmp.gap.empty(), fx.name, ": face ", fi, ": ", cmp.gap);
        REQUIRE(sf[fi].loops().size() == df[fi].loops().size());
        for (std::size_t li = 0; li < sf[fi].loops().size(); ++li) {
            const b::Loop& sl = sf[fi].loops()[li];
            const b::Loop& dl = df[fi].loops()[li];
            CHECK(dl.is_outer() == sl.is_outer());
            REQUIRE(sl.coedges().size() == dl.coedges().size());
            for (std::size_t ci = 0; ci < sl.coedges().size(); ++ci) {
                const b::CoEdge& sc = sl.coedges()[ci];
                const b::CoEdge& dc = dl.coedges()[ci];
                // The same traversal: the start and end vertices coincide.
                const Vec3d s0 = src.vertices[sc.start_vertex(src.edges)].position();
                const Vec3d s1 = src.vertices[sc.end_vertex(src.edges)].position();
                const Vec3d d0 = dst.vertices[dc.start_vertex(dst.edges)].position();
                const Vec3d d1 = dst.vertices[dc.end_vertex(dst.edges)].position();
                CHECK(close_vec(s0, d0, kConicBand));
                CHECK(close_vec(s1, d1, kConicBand));
                referenced.insert(sc.edge());
            }
        }
    }
    // ---- the edges on the grid: the original's p-curve samples against the read curve
    for (const b::EdgeId eid : referenced) {
        // The reader's edge: among those whose vertex positions match (the two
        // halves of a rim share theirs), the one nearest to the original's samples.
        const b::Edge& se = src.edges[eid];
        const Vec3d a = src.vertices[se.vertex(0)].position(), bb = src.vertices[se.vertex(1)].position();
        int ri = -1;
        double best_worst = 1e300;
        for (std::size_t k = 0; k < r.edges.size(); ++k) {
            const auto& re = r.edges[k];
            if (re.curve.kind == CurveRecord::Kind::None) continue;
            const Vec3d p0 = r.points[static_cast<std::size_t>(re.v0)], p1 = r.points[static_cast<std::size_t>(re.v1)];
            if ((close_vec(a, p0, kConicBand) && close_vec(bb, p1, kConicBand)) ||
                (close_vec(a, p1, kConicBand) && close_vec(bb, p0, kConicBand))) {
                const std::vector<Vec3d> truth = fx.truth(src, eid);
                double worst = 0.0;
                for (const Vec3d& p : truth) worst = std::max(worst, distance_in_range(re.curve, p));
                if (worst < best_worst) {
                    best_worst = worst;
                    ri = static_cast<int>(k);
                }
            }
        }
        REQUIRE_MESSAGE(ri >= 0, fx.name, ": edge ", eid, " found no reader edge between its vertices");
        const auto& re = r.edges[static_cast<std::size_t>(ri)];
        const std::vector<Vec3d> truth = fx.truth(src, eid);
        const bool spline = re.curve.kind == CurveRecord::Kind::BSpline;
        const double band = spline ? fx.spline_epsilon + kSplineBand : kConicBand;
        double worst = 0.0;
        for (const Vec3d& p : truth) worst = std::max(worst, distance_in_range(re.curve, p));
        {
            std::ostringstream desc;
            desc << "read curve " << re.curve.entity << " range [" << re.curve.t0 << ", " << re.curve.t1 << "]";
            if (re.curve.kind == CurveRecord::Kind::Circle)
                desc << " centre (" << re.curve.location.x << ", " << re.curve.location.y << ", " << re.curve.location.z << ") axis ("
                     << re.curve.axis.x << ", " << re.curve.axis.y << ", " << re.curve.axis.z << ") x_dir (" << re.curve.x_dir.x << ", "
                     << re.curve.x_dir.y << ", " << re.curve.x_dir.z << ") r " << re.curve.radius;
            desc << "; original samples " << truth.size() << " first (" << truth.front().x << ", " << truth.front().y << ", " << truth.front().z
                 << ") mid (" << truth[truth.size() / 2].x << ", " << truth[truth.size() / 2].y << ", " << truth[truth.size() / 2].z << ") last ("
                 << truth.back().x << ", " << truth.back().y << ", " << truth.back().z << "); v0_at_t0 " << re.v0_at_t0 << " same_sense "
                 << re.same_sense;
            CHECK_MESSAGE(worst <= band, fx.name, ": edge ", eid, ": the read curve leaves the original's samples by ", worst, " mm (band ",
                          band, "): ", desc.str());
        }
        // The declared kind: a spline edge reads as a B-spline, a conic as a conic.
        if (fx.explicit_curves.count(eid) != 0) CHECK(spline);
        else CHECK(!spline);
    }
    // ---- the spline door, when the fixture uses it: the re-declared epsilon
    for (const auto& [eid, curve] : fx.explicit_curves) {
        // the reader's edge carrying that spline: the B-spline edge between the edge's vertices
        const b::Edge& se = src.edges[eid];
        const Vec3d a = src.vertices[se.vertex(0)].position(), bb = src.vertices[se.vertex(1)].position();
        std::size_t found = r.edges.size();
        for (std::size_t k = 0; k < r.edges.size(); ++k) {
            const auto& re = r.edges[k];
            if (re.curve.kind != CurveRecord::Kind::BSpline) continue;
            const Vec3d p0 = r.points[static_cast<std::size_t>(re.v0)], p1 = r.points[static_cast<std::size_t>(re.v1)];
            if ((close_vec(a, p0, kConicBand) && close_vec(bb, p1, kConicBand)) || (close_vec(a, p1, kConicBand) && close_vec(bb, p0, kConicBand)))
                found = k;
        }
        REQUIRE(found < r.edges.size());
        const io::step::ReadEdge& re = r.edges[found];
        REQUIRE(re.curve.kind == CurveRecord::Kind::BSpline);
        CHECK(re.curve.degree == curve.degree);
        CHECK(re.curve.knots.size() == curve.knots.size());
        CHECK(re.curve.poles.size() == curve.poles.size());
        for (std::size_t i = 0; i < curve.poles.size(); ++i) CHECK(close_vec(curve.poles[i], re.curve.poles[i], kParamBand));
        for (std::size_t i = 0; i < curve.knots.size(); ++i) CHECK(close(curve.knots[i], re.curve.knots[i], kParamBand));
        for (std::size_t i = 0; i < curve.weights.size(); ++i) CHECK(close(curve.weights[i], re.curve.weights[i], kParamBand));
        // the original spline against the read one, parameter for parameter
        double worst = 0.0;
        for (int i = 0; i < kGrid; ++i) {
            const double t = curve.t0 + (curve.t1 - curve.t0) * static_cast<double>(i) / static_cast<double>(kGrid - 1);
            worst = std::max(worst, (curve.evaluate(t) - re.curve.evaluate(t)).length());
        }
        CHECK_MESSAGE(worst <= kSplineBand, fx.name, ": the read spline leaves the original by ", worst, " mm");
        const bool uniform = std::all_of(re.curve.weights.begin(), re.curve.weights.end(), [](double w) { return w == 1.0; });
        MESSAGE("S12 spline: " << fx.name << " edge " << eid << " — degree " << re.curve.degree << ", " << re.curve.poles.size()
                               << " poles, knots " << re.curve.knots.size() << ", " << (uniform ? "uniform" : "rational")
                               << "; original-vs-read " << worst << " mm");
    }
}

// The spline fixtures ------------------------------------------------------

// A rational quadratic Bezier through a box edge: poles A, M, B with the
// middle weight 0.5 (a true rational curve), from A to B.
CurveRecord rational_through(const Vec3d& a, const Vec3d& m, const Vec3d& b) {
    CurveRecord c;
    c.kind = CurveRecord::Kind::BSpline;
    c.degree = 2;
    c.knots = {0.0, 0.0, 0.0, 1.0, 1.0, 1.0};
    c.poles = {a, m, b};
    c.weights = {1.0, 0.5, 1.0};
    c.t0 = 0.0;
    c.t1 = 1.0;
    return c;
}

// A periodic cubic around a circle of radius R centred at the origin in
// the XZ plane (the Y-axis cylinder's rim): the kernel's own periodic
// interpolant through 8 samples.
CurveRecord periodic_rim(double radius) {
    std::vector<Vec3d> samples;
    for (int i = 0; i < 8; ++i) {
        const double a = kTwoPi * static_cast<double>(i) / 8.0;
        samples.push_back({radius * std::cos(a), 0.0, -radius * std::sin(a)});
    }
    const b::BSpline3 spline = b::BSpline3::interpolate_periodic(samples, 3);
    CurveRecord c;
    c.kind = CurveRecord::Kind::BSpline;
    c.degree = 3;
    c.knots = spline.knots();
    c.poles = spline.controls();
    c.weights = spline.weights();
    c.t0 = spline.domain_lo();
    c.t1 = spline.domain_hi();
    return c;
}

} // namespace

TEST_CASE("S12 roundtrip: the factory bodies write, read back whole, and write twice identically") {
    FilletGuide g;
    std::vector<Fixture> fixtures;
    {
        Fixture f{"box", b::make_box({1.0, 1.0, 1.0}), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    {
        Fixture f{"cylinder", b::make_cylinder(1.25, 3.0), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    {
        Fixture f{"sphere", b::make_sphere(1.0), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    {
        Fixture f{"cone", b::make_cone(1.0, 2.0), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    {
        Fixture f{"tetrahedron", b::make_tetrahedron(), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    {
        Fixture f{"prism", b::make_prism(circle_chains(), 3.0f, +1), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    {
        auto body = b::fillet_edge(*g.box, g.vertical2, 0.5, g.ctx, kFilletTol);
        REQUIRE(body != nullptr);
        Fixture f{"fillet_edge", std::move(body), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    {
        auto body = b::fillet_ring_edge(*g.box, g.top1, 0.25, g.ctx, kFilletTol);
        REQUIRE(body != nullptr);
        Fixture f{"fillet_ring_edge", std::move(body), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    // The rim fillet of a blind hole: the Z-axis torus flank (the G2 u3 m6bis guide).
    {
        namespace s = CAD_0::sdf;
        auto box = b::make_box({1.0, 1.0, 1.0}, FeatureId{1});
        std::vector<s::SketchChain> chains;
        chains.push_back(s::SketchChain{{s::sketch_circle({0.0f, 0.0f}, 0.5f, false)}});
        auto tool = b::make_prism(chains, 2.0f, +1, FeatureId{3});
        const b::SubtractNaming sub_ctx{FeatureId{4}, &b::naming::kBoxNaming, &b::naming::kExtNaming};
        auto blind = b::exact_subtract(*box, *tool, Vec3d{0.0, 0.0, -0.5}, b::kSubtractTolerance, sub_ctx);
        REQUIRE(blind != nullptr);
        ShapeId rim{};
        for (std::size_t i = 0; i < blind->edge_count(); ++i)
            if (b::query_edge(*blind, i).name == "sub#4:isect[box#1:top \xc3\x97 ext#3:lat(0)]@hi") rim = blind->edges[i].shape_id();
        REQUIRE(rim != ShapeId{});
        const b::FilletNaming ctx{FeatureId{5}, &b::naming::kBoxNaming, FeatureId{3}, &b::naming::kExtNaming};
        auto body = b::fillet_rim_edge(*blind, rim, 0.25, ctx);
        REQUIRE(body != nullptr);
        Fixture f{"fillet_rim_edge", std::move(body), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    // Two synthetic single-face bodies for the classes no factory authors alone:
    // the axis-Y torus (a ring's outer equator) and the axis-X cylinder flank.
    {
        constexpr double kR = 2.0, kr = 0.5;
        auto body = std::make_unique<b::BRepBody>();
        body->vertices.push_back(b::Vertex{Vec3d{kR + kr, 0.0, 0.0}});
        body->vertices[0].set_id(0);
        body->edges.push_back(b::Edge{0, 0});
        body->edges[0].set_id(0);
        b::Face face(std::make_shared<b::TorusSurface>(kR, kr));
        face.set_id(0);
        b::Loop loop;
        b::CoEdge ce(0, false);
        ce.set_p_curve(b::pcurve_segment({0.0, 0.0}, {kTwoPi, 0.0}, true));
        loop.add_coedge(ce);
        face.add_loop(std::move(loop));
        body->solid.shell_mut().add_face(std::move(face));
        b::link_radial_edges(*body);
        Fixture f{"torus_ring", std::move(body), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    {
        constexpr double kR = 0.75;
        auto body = std::make_unique<b::BRepBody>();
        body->vertices.push_back(b::Vertex{Vec3d{0.0, 0.0, kR}});
        body->vertices[0].set_id(0);
        body->edges.push_back(b::Edge{0, 0});
        body->edges[0].set_id(0);
        b::Face face(std::make_shared<b::CylinderXSurface>(kR, 0.0, 0.0, 0.0));
        face.set_id(0);
        b::Loop loop;
        b::CoEdge ce(0, false);
        ce.set_p_curve(b::pcurve_segment({0.0, 0.0}, {kTwoPi, 0.0}, true));
        loop.add_coedge(ce);
        face.add_loop(std::move(loop));
        body->solid.shell_mut().add_face(std::move(face));
        b::link_radial_edges(*body);
        Fixture f{"cylinder_x_ring", std::move(body), {}, 0.0, pcurve_points};
        fixtures.push_back(std::move(f));
    }
    for (const Fixture& f : fixtures) {
        INFO("fixture: " << f.name);
        check_roundtrip(f);
    }
    // The surfaces the fixtures cover, by concrete class — the whole analytic vocabulary.
    struct ClassName : b::SurfaceVisitor {
        std::set<std::string> seen;
        void note(const char* c) { seen.insert(c); }
        void visit(const b::PlaneSurface&) override { note("PlaneSurface"); }
        void visit(const b::CylinderSurface&) override { note("CylinderSurface"); }
        void visit(const b::CylinderZSurface&) override { note("CylinderZSurface"); }
        void visit(const b::CylinderXSurface&) override { note("CylinderXSurface"); }
        void visit(const b::CylinderYSurface&) override { note("CylinderYSurface"); }
        void visit(const b::SphereSurface&) override { note("SphereSurface"); }
        void visit(const b::ConeSurface&) override { note("ConeSurface"); }
        void visit(const b::TorusSurface&) override { note("TorusSurface"); }
        void visit(const b::TorusZSurface&) override { note("TorusZSurface"); }
    protected:
        void unhandled() override { note("other"); }
    };
    ClassName classes;
    for (const Fixture& f : fixtures)
        for (const b::Face& face : f.body->solid.shell().faces()) face.surface()->accept(classes);
    MESSAGE("S12 fixtures: surface classes seen — ",
            std::accumulate(classes.seen.begin(), classes.seen.end(), std::string(),
                            [](const std::string& a, const std::string& b) { return a + (a.empty() ? "" : ", ") + b; }));
    // The vocabulary's coverage, declared: every analytic class the writer carries.
    CHECK(classes.seen.size() == 9);
}

TEST_CASE("S12 roundtrip: the spline door - a rational quadratic and a periodic cubic as the edges' curves") {
    // A box edge from A to B: the rational quadratic bows through M.
    auto box = b::make_box({1.0, 1.0, 1.0});
    REQUIRE(box->edge_count() >= 1);
    b::EdgeId eid = 0;
    Vec3d a, bb;
    for (const b::Edge& e : box->edges) {
        if (e.vertex(0) != e.vertex(1)) {
            eid = e.id();
            a = box->vertices[e.vertex(0)].position();
            bb = box->vertices[e.vertex(1)].position();
            break;
        }
    }
    const Vec3d m = (a + bb) * 0.5 + Vec3d{0.0, 0.0, 0.25};
    CurveRecord rational = rational_through(a, m, bb);
    // the declared epsilon: the curve's own deviation from the chord (it is
    // not an approximation of anything — the re-measured band is the
    // double roundtrip alone)
    double bow = 0.0;
    for (int i = 0; i < kGrid; ++i) bow = std::max(bow, (rational.evaluate(0.5) - (a + bb) * 0.5).length());
    CHECK(bow > 0.05);
    std::vector<Vec3d> spline_truth;
    for (int i = 0; i < kGrid; ++i)
        spline_truth.push_back(rational.evaluate(static_cast<double>(i) / static_cast<double>(kGrid - 1)));
    // The original's truth for that edge is the spline itself, not the box's p-curve.
    Fixture f{"rational_edge", std::move(box), {{eid, rational}}, 0.0, pcurve_points};
    f.truth = [eid, spline_truth](const b::BRepBody& body, b::EdgeId e) { return e == eid ? spline_truth : pcurve_points(body, e); };
    check_roundtrip(f);
}

TEST_CASE("S12 roundtrip: a periodic cubic around the rim reads back as the same spline") {
    // One cylindrical face, one closed edge (the rim), one vertex: the
    // body the extrude's wall pattern author's in the small.
    constexpr double kR = 1.5;
    auto body = std::make_unique<b::BRepBody>();
    body->vertices.push_back(b::Vertex{Vec3d{kR, 0.0, 0.0}});
    body->vertices[0].set_id(0);
    body->edges.push_back(b::Edge{0, 0});
    body->edges[0].set_id(0);
    auto surf = std::make_shared<b::CylinderSurface>(kR, 2.0);
    b::Face face(surf);
    face.set_id(0);
    b::Loop loop;
    b::CoEdge ce(0, false);
    ce.set_p_curve(b::pcurve_segment({0.0, 0.0}, {kTwoPi, 0.0}, true));
    loop.add_coedge(ce);
    face.add_loop(std::move(loop));
    body->solid.shell_mut().add_face(std::move(face));
    b::link_radial_edges(*body);

    const CurveRecord rim = periodic_rim(kR);
    // The declared epsilon: the periodic interpolant's own error against the
    // true circle — measured here, re-measured after the roundtrip below.
    double eps = 0.0;
    for (int i = 0; i <= 4096; ++i) {
        const double t = rim.t0 + (rim.t1 - rim.t0) * static_cast<double>(i) / 4096.0;
        eps = std::max(eps, std::abs((rim.evaluate(t) - Vec3d{0, 0, 0}).length() - kR));
    }
    MESSAGE("S12 spline: the periodic rim's declared epsilon against the circle — " << eps << " mm");
    CHECK(eps < 2e-3);
    // The periodic identity: the first `degree` poles repeat at the end.
    REQUIRE(rim.poles.size() > rim.degree);
    CHECK(close_vec(rim.poles.front(), rim.poles[rim.poles.size() - rim.degree], 1e-12));

    std::vector<Vec3d> truth;
    for (int i = 0; i < kGrid; ++i) truth.push_back(rim.evaluate(rim.t0 + (rim.t1 - rim.t0) * i / (kGrid - 1)));
    Fixture f{"periodic_rim", std::move(body), {{0, rim}}, eps, pcurve_points};
    f.truth = [&](const b::BRepBody&, b::EdgeId) { return truth; };
    check_roundtrip(f);
}

TEST_CASE("S12 writer: the refusals are by name") {
    // An ellipsoid face is outside the vocabulary: refused by name, never approximated.
    auto ellipsoid = b::make_ellipsoid(1.0, 0.5);
    REQUIRE(ellipsoid != nullptr);
    try {
        const std::string text = io::step::write_body(*ellipsoid);
        FAIL_CHECK("the writer serialized an ellipsoid (", text.size(), " bytes)");
    } catch (const StepError& e) {
        CHECK(std::strstr(e.what(), "analytic classes") != nullptr);
    }
    // An explicit curve without geometry.
    auto box = b::make_box({1.0, 1.0, 1.0});
    b::EdgeId eid = 0;
    for (const b::Edge& e : box->edges)
        if (e.vertex(0) != e.vertex(1)) {
            eid = e.id();
            break;
        }
    try {
        const std::string text = io::step::write_body(*box, {{eid, CurveRecord{}}});
        FAIL_CHECK("the writer serialized an edge without a curve (", text.size(), " bytes)");
    } catch (const StepError& e) {
        CHECK(std::strstr(e.what(), "no geometry") != nullptr);
    }
    // A malformed explicit B-spline (knot count off by one).
    CurveRecord bad = rational_through({0, 0, 0}, {0, 1, 0}, {1, 0, 0});
    bad.knots.pop_back();
    try {
        const std::string text = io::step::write_body(*box, {{eid, bad}});
        FAIL_CHECK("the writer serialized a malformed spline (", text.size(), " bytes)");
    } catch (const StepError& e) {
        CHECK(std::strstr(e.what(), "malformed") != nullptr);
    }
    // The empty body.
    b::BRepBody empty;
    try {
        const std::string text = io::step::write_body(empty);
        FAIL_CHECK("the writer serialized an empty body (", text.size(), " bytes)");
    } catch (const StepError& e) {
        CHECK(std::strstr(e.what(), "no face") != nullptr);
    }
}

TEST_CASE("S12 writer: the optional dump of one file for the offline oracle (CAD_0_S12_DUMP_DIR)") {
    // Not a gate: when the variable is set, the box's file lands there so a
    // developer can open it with the offline oracle (the cover's evidence line).
    const char* dir = std::getenv("CAD_0_S12_DUMP_DIR");
    if (dir == nullptr) return;
    auto box = b::make_box({1.0, 1.0, 1.0});
    const std::string text = io::step::write_body(*box);
    std::ofstream out(std::filesystem::path(dir) / "s12_box.step", std::ios::binary);
    REQUIRE(out.good());
    out << text;
    CHECK(out.good());
    auto cyl = b::make_cylinder(1.25, 3.0);
    std::ofstream out2(std::filesystem::path(dir) / "s12_cylinder.step", std::ios::binary);
    REQUIRE(out2.good());
    out2 << io::step::write_body(*cyl);
    CHECK(out2.good());
    // the rational B-spline edge: the complex entity in the oracle's own shape
    auto spline_box = b::make_box({1.0, 1.0, 1.0});
    b::EdgeId eid = 0;
    Vec3d a, bb;
    for (const b::Edge& e : spline_box->edges)
        if (e.vertex(0) != e.vertex(1)) {
            eid = e.id();
            a = spline_box->vertices[e.vertex(0)].position();
            bb = spline_box->vertices[e.vertex(1)].position();
            break;
        }
    std::ofstream out3(std::filesystem::path(dir) / "s12_rational_edge.step", std::ios::binary);
    REQUIRE(out3.good());
    out3 << io::step::write_body(*spline_box, {{eid, rational_through(a, (a + bb) * 0.5 + Vec3d{0.0, 0.0, 0.25}, bb)}});
    CHECK(out3.good());
}
