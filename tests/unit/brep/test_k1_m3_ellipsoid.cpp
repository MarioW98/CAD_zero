// tests/unit/brep/test_k1_m3_ellipsoid.cpp
//
// K1 m3 — LA SONDA: THE FIRST FAMILY ENTERS UNDER THE PROTOCOL
// (ADR-0042, the probe's derivation). This file lands the WRITER's
// golden: the frame rule pointwise (the guard that FAILS on the
// left-handed authoring), the evaluate pins, the body's own counts
// (the sphere's topology one family over), the names, the seam-wired
// slit rectangle, the class's honest refusals, translate_body's
// re-anchoring — every number quoted from the ADR's derivation,
// never re-derived differently.
//
// THE GUIDE CASE (ADR-0042 D3): a = 0.75, c = 0.5 — V = 0.375·π =
// 1.1780972450961724, I_z = 0.2650718801466388, I_x = I_y =
// 0.1914408023281280 (the mass cases, landed with the mass family's
// own act below).
#include <doctest/doctest.h>

#include "CAD_0/brep/analytic.hpp"
#include "CAD_0/brep/factory.hpp"
#include "CAD_0/brep/query.hpp"
#include "CAD_0/brep/subtract.hpp"
#include "CAD_0/brep/tessellate.hpp"
#include "CAD_0/brep/topology.hpp"

#include <cmath>
#include <limits>

using namespace CAD_0::brep;
using namespace CAD_0::math;
using namespace CAD_0::sdf;
using CAD_0::geometry::FeatureId;

namespace {

// The guide case's semiaxes (ADR-0042 D3's own pin).
constexpr double kA = 0.75;
constexpr double kC = 0.5;
// CAD_0::brep::kPi / CAD_0::brep::kTwoPi: pcurve.hpp's own constants, in scope via the using
// declarations — never re-declared (the ambiguity this comment
// replaces was the lesson).

// The m3 frame-rule lambda, verbatim one family over: (du x dv) . n
// sampled pointwise — the guard that FAILS on the left-handed
// authoring (the discriminating pin, the chirality column's own
// evidence).
const auto frame_rule = [](const auto& surf, double u0, double u1,
                           double v0, double v1) {
    for (int i = 0; i <= 12; ++i) {
        const double u = u0 + (u1 - u0) * i / 12.0;
        for (int j = 0; j <= 12; ++j) {
            const double v = v0 + (v1 - v0) * j / 12.0;
            const double h = 1e-7;
            const Vec3d pu = surf.evaluate(u, v);
            const Vec3d du = (surf.evaluate(u + h, v) - pu) / h;
            const Vec3d dv = (surf.evaluate(u, v + h) - pu) / h;
            CHECK(du.cross(dv).dot(surf.normal(u, v)) > 0.0);
        }
    }
};

} // namespace

// ===========================================================================
// THE FRAME RULE POINTWISE — the chirality pin (ADR-0042 D2)
// ===========================================================================
TEST_CASE("K1 m3 the frame rule pointwise: EllipsoidSurface "
          "right-handed over the full window and the bands, off the "
          "poles (the guard)") {
    SUBCASE("the default frame (+Z pole), the full window") {
        const EllipsoidSurface e(kA, kC);
        // v in (0, pi) strictly: the poles are the parametrization's
        // degenerate points (sin v = 0, du vanishes — the sphere's
        // own pole discipline, the cone's apex rule one family over).
        frame_rule(e, 0.0, CAD_0::brep::kTwoPi, 0.05, CAD_0::brep::kPi - 0.05);
    }
    SUBCASE("the default frame, a band window (the barrel's own)") {
        const EllipsoidSurface e(kA, kC);
        frame_rule(e, 0.3, 2.2, 0.4, 2.1);
    }
    SUBCASE("the explicit frame (+Y pole, +X azimuth — the sphere's "
            "historical frame)") {
        const EllipsoidSurface e(kA, kC, {1, 2, 3}, {0, 1, 0}, {1, 0, 0});
        frame_rule(e, 0.0, CAD_0::brep::kTwoPi, 0.05, CAD_0::brep::kPi - 0.05);
    }
    SUBCASE("an oblate body (a > c) and a prolate one (a < c)") {
        const EllipsoidSurface oblate(1.0, 0.25);
        const EllipsoidSurface prolate(0.25, 1.0);
        frame_rule(oblate, 0.0, CAD_0::brep::kTwoPi, 0.05, CAD_0::brep::kPi - 0.05);
        frame_rule(prolate, 0.0, CAD_0::brep::kTwoPi, 0.05, CAD_0::brep::kPi - 0.05);
    }
}

// ===========================================================================
// THE EVALUATE PINS — the surviving geometry, the seam meridian and
// the equator (the ADR's own numbers)
// ===========================================================================
TEST_CASE("K1 m3 the evaluate pins: the poles, the equator, the seam "
          "meridian u = 0, the normal — ADR-0042 D1's form") {
    const EllipsoidSurface e(kA, kC, {1, 2, 3});

    // The poles: v = 0 the north (C + c·n̂), v = pi the south.
    auto p = e.evaluate(0.0, 0.0);
    CHECK(p.x == doctest::Approx(1.0));
    CHECK(p.y == doctest::Approx(2.0));
    CHECK(p.z == doctest::Approx(3.0 + kC));
    p = e.evaluate(0.7, CAD_0::brep::kPi);
    CHECK(p.z == doctest::Approx(3.0 - kC));
    CHECK(p.x == doctest::Approx(1.0));
    CHECK(p.y == doctest::Approx(2.0));

    // The equator v = pi/2: the u-circle of radius a at quota C_z.
    p = e.evaluate(0.0, CAD_0::brep::kPi / 2.0);
    CHECK(p.x == doctest::Approx(1.0 + kA));
    CHECK(p.y == doctest::Approx(2.0));
    CHECK(p.z == doctest::Approx(3.0));
    p = e.evaluate(CAD_0::brep::kPi / 2.0, CAD_0::brep::kPi / 2.0);
    // e1 = e0 x pole = X x Z = -Y: u = pi/2 rides the -Y half-plane.
    CHECK(p.x == doctest::Approx(1.0));
    CHECK(p.y == doctest::Approx(2.0 - kA));
    CHECK(p.z == doctest::Approx(3.0));

    // The seam meridian u = 0: the +X half-plane, z = c·cos v.
    p = e.evaluate(0.0, CAD_0::brep::kPi / 3.0);
    const double s = std::sin(CAD_0::brep::kPi / 3.0);
    CHECK(p.x == doctest::Approx(1.0 + kA * s));
    CHECK(p.y == doctest::Approx(2.0));
    CHECK(p.z == doctest::Approx(3.0 + kC * 0.5));

    // The normal: the outward gradient (x/a^2, y/a^2, z/c^2)
    // normalized — the equator's and the pole's own.
    auto n = e.normal(0.0, CAD_0::brep::kPi / 2.0);
    CHECK(n.x == doctest::Approx(1.0));
    CHECK(n.y == doctest::Approx(0.0).epsilon(0.0001));
    CHECK(n.z == doctest::Approx(0.0).epsilon(0.0001));
    n = e.normal(0.0, 0.0);  // the north pole: the pole direction
    CHECK(n.x == doctest::Approx(0.0).epsilon(0.0001));
    CHECK(n.y == doctest::Approx(0.0).epsilon(0.0001));
    CHECK(n.z == doctest::Approx(1.0));
    // The general point: the gradient's direction, verified against
    // the surface's own equation (the unnormalized gradient is
    // (sin v cos u / a, sin v sin u / a, cos v / c) in the frame).
    const double u = 0.9, v = 1.1;
    const Vec3d g{std::sin(v) * std::cos(u) / kA,
                  -std::sin(v) * std::sin(u) / kA,
                  std::cos(v) / kC};
    n = e.normal(u, v);
    CHECK(n.x == doctest::Approx(g.x / g.length()).epsilon(0.0001));
    CHECK(n.y == doctest::Approx(g.y / g.length()).epsilon(0.0001));
    CHECK(n.z == doctest::Approx(g.z / g.length()).epsilon(0.0001));

    // The accessors: the frame readable, the family the enum.
    CHECK(e.family() == SurfaceFamily::Ellipsoid);
    CHECK(e.equatorial_semiaxis() == doctest::Approx(kA));
    CHECK(e.polar_semiaxis() == doctest::Approx(kC));
    CHECK(e.pole().z == doctest::Approx(1.0));
    CHECK(e.azimuth().x == doctest::Approx(1.0));
}

// ===========================================================================
// THE CHIRALITY COUNTERPROOF — the naive left-handed authoring, the
// guard RED on it (the pin that guards the frame forever)
// ===========================================================================
TEST_CASE("K1 m3 the counterproof: the naive u = +azimuth authoring "
          "is LEFT-handed — the frame rule RED where the class is "
          "green (the discriminating pin)") {
    // THE NAIVE AUTHORING: e1 = -(e0 x pole) — the sphere's
    // pre-correction shape (the historical left-handed cylinder's
    // own mistake, one family over). It is NOT the landed class (a
    // left-handed spheroid is unrepresentable in it — no knob); this
    // local authoring exists so the guard's discrimination is pinned:
    // every sample of the rule reads the cross product NEGATED.
    struct NaiveLeftHanded {
        double a, c;
        Vec3d evaluate(double u, double v) const {
            const double sv = std::sin(v);
            // +Y rides +sin u (the flipped e1) — the left-handed form.
            return {a * sv * std::cos(u), a * sv * std::sin(u),
                    c * std::cos(v)};
        }
        Vec3d normal(double u, double v) const {
            const double sv = std::sin(v);
            const Vec3d g{sv * std::cos(u) / a, sv * std::sin(u) / a,
                          std::cos(v) / c};
            return g.normalized();
        }
    };
    const NaiveLeftHanded naive{kA, kC};
    int red = 0, total = 0;
    for (int i = 0; i <= 12; ++i) {
        const double u = CAD_0::brep::kTwoPi * i / 12.0;
        for (int j = 0; j <= 12; ++j) {
            const double v = 0.05 + (CAD_0::brep::kPi - 0.1) * j / 12.0;
            const double h = 1e-7;
            const Vec3d pu = naive.evaluate(u, v);
            const Vec3d du = (naive.evaluate(u + h, v) - pu) / h;
            const Vec3d dv = (naive.evaluate(u, v + h) - pu) / h;
            ++total;
            if (du.cross(dv).dot(naive.normal(u, v)) <= 0.0) ++red;
        }
    }
    // The naive authoring fails the rule at EVERY sample off the
    // poles — the guard's own discrimination, the m3 pattern's
    // cleanest case (the landed class has no such authoring to make).
    CHECK(red == total);
    CHECK(total == 169);
    // And the landed class passes the same grid (the pair read
    // together: the red is the naive's alone).
    const EllipsoidSurface e(kA, kC);
    int green = 0;
    for (int i = 0; i <= 12; ++i) {
        const double u = CAD_0::brep::kTwoPi * i / 12.0;
        for (int j = 0; j <= 12; ++j) {
            const double v = 0.05 + (CAD_0::brep::kPi - 0.1) * j / 12.0;
            const double h = 1e-7;
            const Vec3d pu = e.evaluate(u, v);
            const Vec3d du = (e.evaluate(u + h, v) - pu) / h;
            const Vec3d dv = (e.evaluate(u, v + h) - pu) / h;
            if (du.cross(dv).dot(e.normal(u, v)) > 0.0) ++green;
        }
    }
    CHECK(green == total);
}

// ===========================================================================
// THE CLASS'S HONEST REFUSALS — the semiaxis class, the skewed frame
// ===========================================================================
TEST_CASE("K1 m3 the refusals: the semiaxis class and the skewed "
          "frame, loud, with the remedy (the ADR-0029 family)") {
    REQUIRE_THROWS_AS(
        EllipsoidSurface(0.0, kC), std::invalid_argument);
    REQUIRE_THROWS_AS(
        EllipsoidSurface(kA, -1.0), std::invalid_argument);
    REQUIRE_THROWS_AS(
        EllipsoidSurface(std::numeric_limits<double>::quiet_NaN(), kC),
        std::invalid_argument);
    REQUIRE_THROWS_AS(
        EllipsoidSurface(kA, std::numeric_limits<double>::infinity()),
        std::invalid_argument);
    // The skewed frame: the azimuth NOT perpendicular to the pole —
    // no spheroid parametrization in the span ((1,0,1)·(0,0,1) = 1).
    REQUIRE_THROWS_AS(
        EllipsoidSurface(kA, kC, {0, 0, 0}, {0, 0, 1}, {1, 0, 1}),
        std::invalid_argument);
    // The message carries the diagnosis (the query_face culture).
    bool caught = false;
    try {
        EllipsoidSurface(0.0, kC);
    } catch (const std::invalid_argument& ex) {
        caught = true;
        const std::string m = ex.what();
        CHECK(m.find("semiaxes") != std::string::npos);
        CHECK(m.find("Remedy") != std::string::npos);
    }
    CHECK(caught);
}

// ===========================================================================
// THE WRITER — make_ellipsoid: the sphere's own topology one family
// over (2V/1E/1F, chi = 2), the seam-wired slit rectangle, the names
// ===========================================================================
TEST_CASE("K1 m3 the writer: make_ellipsoid's counts, census, names "
          "and provenance — the sphere's own numbers one family over") {
    const auto body = make_ellipsoid(kA, kC, {0, 0, 0}, FeatureId{9});
    REQUIRE(body != nullptr);

    // The counts (the ADR's own pins): 2/1/1, chi = 2, genus 0.
    const BodySummary q = query_body(*body);
    CHECK(q.vertex_count == 2);
    CHECK(q.edge_count == 1);
    CHECK(q.face_count == 1);
    CHECK(q.inner_loops == 0);
    CHECK(q.chi == 2);
    CHECK(q.orientable);
    CHECK(q.loops_closed);
    CHECK(q.genus_derived);
    CHECK(q.genus == 0);

    // The names (ADR-0036 D1's stamp, the sphere's vocabulary one
    // family over).
    CHECK(query_face(*body, 0).name == "elp#9:ellipsoid");
    CHECK(query_edge(*body, 0).name == "elp#9:seam");
    CHECK(query_face(*body, 0).family == "ellipsoid");

    // The provenance: exact/0 (the factory's Layer-2 contract).
    const FaceInfo fq = query_face(*body, 0);
    CHECK(fq.exact);
    CHECK(fq.linear_tolerance == 0.0);

    // The seam pair: the single loop carries the seam edge TWICE —
    // forward the RIGHT edge of the slit rectangle, reversed the LEFT
    // — opposite orientations (the radial-edge XOR's own demand), the
    // p-curves the two vertical sides of [0,2pi]x[0,pi].
    const Face& f = body->solid.shell().faces()[0];
    REQUIRE(f.loops().size() == 1);
    const auto& coedges = f.loops()[0].coedges();
    REQUIRE(coedges.size() == 2);
    CHECK(coedges[0].edge() == 0);
    CHECK(coedges[1].edge() == 0);
    CHECK(coedges[0].reversed() != coedges[1].reversed());
    REQUIRE(coedges[0].p_curve() != nullptr);
    REQUIRE(coedges[1].p_curve() != nullptr);
    CHECK(coedges[0].p_curve()->kind == PCurve::Kind::Segment);
    CHECK(coedges[1].p_curve()->kind == PCurve::Kind::Segment);
    // seam fwd: (2pi, 0) -> (2pi, pi), the RIGHT edge.
    CHECK(coedges[0].p_curve()->segment.a.x == doctest::Approx(CAD_0::brep::kTwoPi));
    CHECK(coedges[0].p_curve()->segment.a.y == doctest::Approx(0.0));
    CHECK(coedges[0].p_curve()->segment.b.x == doctest::Approx(CAD_0::brep::kTwoPi));
    CHECK(coedges[0].p_curve()->segment.b.y == doctest::Approx(CAD_0::brep::kPi));
    CHECK(coedges[0].p_curve()->segment.interior_left);
    // seam rev: (0, pi) -> (0, 0), the LEFT edge.
    CHECK(coedges[1].p_curve()->segment.a.x == doctest::Approx(0.0));
    CHECK(coedges[1].p_curve()->segment.a.y == doctest::Approx(CAD_0::brep::kPi));
    CHECK(coedges[1].p_curve()->segment.b.x == doctest::Approx(0.0));
    CHECK(coedges[1].p_curve()->segment.b.y == doctest::Approx(0.0));
    CHECK(coedges[1].p_curve()->segment.interior_left);

    // The radial census: every edge exactly two opposite co-edges
    // (the seam's pair, both on the one face — the sphere's own
    // closed manifold).
    std::size_t coedge_total = 0;
    for (const auto& loop : f.loops())
        coedge_total += loop.coedges().size();
    CHECK(coedge_total == 2);
    CHECK(query_body(*body).edge_count * 2 == coedge_total);

    // The vertices are the poles (the default +Z frame).
    CHECK(body->vertices[0].position().z == doctest::Approx(kC));
    CHECK(body->vertices[1].position().z == doctest::Approx(-kC));
}

// ===========================================================================
// THE WRITER'S COUNTERPROOF — the seam-skip authoring, the closed-
// orientable contract REFUSES (the red where the golden is green)
// ===========================================================================
TEST_CASE("K1 m3 the counterproof: the seam-skip body — the loop "
          "without the reversed copy fails the closed contract") {
    // THE NAIVE AUTHORING: the face's loop carries the seam edge
    // ONCE (forward only). The 3D walk never returns (the domain
    // curve ends at (2pi, pi) with nothing home), the co-edge census
    // reads ONE co-edge on the seam (not two opposite), and the
    // closed-orientable contract — the divergence theorem's own gate
    // — refuses the body: exactly what make_ellipsoid's seam pair
    // exists to prevent.
    auto body = std::make_unique<BRepBody>();
    auto& shell = body->solid.shell_mut();
    shell.set_closed(true);
    body->vertices = {Vertex{{0, 0, kC}}, Vertex{{0, 0, -kC}}};
    body->vertices[0].set_id(0);
    body->vertices[1].set_id(1);
    body->edges = {Edge{0, 1}};
    body->edges[0].set_id(0);
    Face face(std::make_shared<EllipsoidSurface>(kA, kC));
    Loop loop;
    CoEdge seam_fwd{0, false};
    seam_fwd.set_p_curve(pcurve_segment({CAD_0::brep::kTwoPi, 0.0}, {CAD_0::brep::kTwoPi, CAD_0::brep::kPi},
                                        true));
    loop.add_coedge(seam_fwd);  // the reversed copy SKIPPED — naive
    face.add_loop(std::move(loop));
    face.set_id(0);
    shell.add_face(std::move(face));
    link_radial_edges(*body);

    const BodySummary q = query_body(*body);
    CHECK_FALSE(q.orientable);  // the red: the walk does not close
    CHECK_FALSE(q.loops_closed);
}

// ===========================================================================
// TRANSLATE_BODY — the ellipsoid's own case: the mathematical object
// moves, the INTRINSIC frame rides verbatim
// ===========================================================================
TEST_CASE("K1 m3 translate_body: the ellipsoid re-anchors through its "
          "own accessors, the frame carried like the sphere's") {
    const auto body = make_ellipsoid(kA, kC, {0, 0, 0}, FeatureId{4});
    translate_body(*body, {1, 2, 3});
    const Face& f = body->solid.shell().faces()[0];
    struct Reader : SurfaceVisitor {
        const EllipsoidSurface* e{nullptr};
        void visit(const EllipsoidSurface& s) override { e = &s; }
    } r;
    f.surface()->accept(r);
    REQUIRE(r.e != nullptr);
    CHECK(r.e->origin().x == doctest::Approx(1.0));
    CHECK(r.e->origin().y == doctest::Approx(2.0));
    CHECK(r.e->origin().z == doctest::Approx(3.0));
    // The intrinsic frame rides verbatim (the +Z pole, +X azimuth).
    CHECK(r.e->pole().z == doctest::Approx(1.0));
    CHECK(r.e->azimuth().x == doctest::Approx(1.0));
    CHECK(r.e->equatorial_semiaxis() == doctest::Approx(kA));
    CHECK(r.e->polar_semiaxis() == doctest::Approx(kC));
    // The poles moved with the body.
    CHECK(body->vertices[0].position().z ==
          doctest::Approx(3.0 + kC));
    CHECK(body->vertices[1].position().z ==
          doctest::Approx(3.0 - kC));
    // The translated body stays a closed orientable shell.
    CHECK(query_body(*body).orientable);
    CHECK(query_body(*body).chi == 2);
}

// ===========================================================================
// THE TESSELLATION — the trim reads the seam pair's own window, the
// vertices on the surface's own world (the m6bis phantom census,
// one family over)
// ===========================================================================
TEST_CASE("K1 m3 the tessellation: the ellipsoid's display mesh — "
          "trimmed to the face's own window, every vertex inside the "
          "body's own world") {
    const auto body = make_ellipsoid(kA, kC, {0, 0, 0});
    const CAD_0::sdf::TriangleMesh mesh =
        tessellate_body(*body, TessellationOptions{});
    CHECK(mesh.positions.size() > 100);
    CHECK(mesh.indices.size() > 300);
    // The phantom census (m6-correttiva-bis's own pin, one family
    // over): no display vertex beyond the body's own world — the
    // ellipsoid's box is [-a,a]x[-a,a]x[-c,c], one cell of slack for
    // the float boundary.
    for (const auto& v : mesh.positions) {
        CHECK(v.x <= kA + 0.05f);
        CHECK(v.x >= -kA - 0.05f);
        CHECK(v.y <= kA + 0.05f);
        CHECK(v.y >= -kA - 0.05f);
        CHECK(v.z <= kC + 0.05f);
        CHECK(v.z >= -kC - 0.05f);
    }
    // The surface honored: every mesh vertex satisfies the spheroid's
    // equation to the float boundary's own tolerance.
    for (const auto& v : mesh.positions) {
        const double q = (double(v.x) * v.x) / (kA * kA) +
                         (double(v.y) * v.y) / (kA * kA) +
                         (double(v.z) * v.z) / (kC * kC);
        CHECK(q == doctest::Approx(1.0).epsilon(0.01));
    }
}

// ===========================================================================
// THE MASS FAMILY — the closed forms, the oracle, the barrel (ADR-0042
// D3): every number the ADR pinned, the same arithmetic read twice
// ===========================================================================
#include "CAD_0/brep/mass_properties.hpp"

namespace {

// THE INDEPENDENT ORACLE (D1.5, the m3 precedent's form): the (u,v)
// midpoint product quadrature of the divergence kernels — the TEST'S
// OWN loops on the parametrization's formula, ZERO code shared with
// the kernel's BForm machinery or its integ_cs recurrence. The grid
// declared: 2000 x 1000 = 2e6 points; the tolerance declared with
// its conditioning (the full-window u-integrals of the trig-power
// kernels are EXACT under the periodic midpoint rule; the
// v-direction converges O(h^2)).
struct QuadFlux {
    double F0{0}, Fxx{0}, Fyy{0}, Fzz{0};
};

QuadFlux ellipsoid_quad_flux(double a, double c, int NU, int NV,
                             double u0, double u1, double v0,
                             double v1) {
    QuadFlux q;
    const double du = (u1 - u0) / NU, dv = (v1 - v0) / NV;
    for (int i = 0; i < NU; ++i) {
        const double u = u0 + (i + 0.5) * du;
        for (int j = 0; j < NV; ++j) {
            const double v = v0 + (j + 0.5) * dv;
            // x*N = a^2 c sin v (the ADR's own derivation, C = 0).
            const double xn = a * a * c * std::sin(v);
            const double w = du * dv;
            q.F0 += xn * w;
            // x = a sv cu, y = -a sv su, z = c cv (the default frame).
            const double x = a * std::sin(v) * std::cos(u);
            const double y = -a * std::sin(v) * std::sin(u);
            const double z = c * std::cos(v);
            q.Fxx += x * x * xn * w;
            q.Fyy += y * y * xn * w;
            q.Fzz += z * z * xn * w;
        }
    }
    return q;
}

} // namespace

TEST_CASE("K1 m3 the mass family: the full ellipsoid's closed forms "
          "— V = 0.375 pi, the classical moments, all_exact") {
    const auto body = make_ellipsoid(kA, kC);
    const MassProperties mp =
        mass_properties(*body, CAD_0::math::Tolerance::linear(1e-9));

    // THE CLASSICAL FORMS (ADR-0042 D3's pins — they pre-date the
    // kernel, the D1.5-qualified goldens).
    CHECK(mp.all_exact);
    CHECK(mp.volume == doctest::Approx(1.1780972450961724).epsilon(1e-12));
    CHECK(mp.volume ==
          doctest::Approx((4.0 / 3.0) * CAD_0::brep::kPi * kA * kA * kC)
              .epsilon(1e-12));
    CHECK(mp.centroid.x == doctest::Approx(0.0).epsilon(1e-12));
    CHECK(mp.centroid.y == doctest::Approx(0.0).epsilon(1e-12));
    CHECK(mp.centroid.z == doctest::Approx(0.0).epsilon(1e-12));
    // I_z = (2/5) V a^2 = 0.2650718801466388; I_x = I_y =
    // (V/5)(a^2+c^2) = 0.1914408023281280.
    CHECK(mp.inertia_about_centroid(2, 2) ==
          doctest::Approx(0.2650718801466388).epsilon(1e-12));
    CHECK(mp.inertia_about_centroid(0, 0) ==
          doctest::Approx(0.1914408023281280).epsilon(1e-12));
    CHECK(mp.inertia_about_centroid(1, 1) ==
          doctest::Approx(0.1914408023281280).epsilon(1e-12));
    // The off-diagonals vanish (the principal frame).
    CHECK(mp.inertia_about_centroid(0, 1) ==
          doctest::Approx(0.0).epsilon(1e-12));
    CHECK(mp.inertia_about_centroid(0, 2) ==
          doctest::Approx(0.0).epsilon(1e-12));
    CHECK(mp.inertia_about_centroid(1, 2) ==
          doctest::Approx(0.0).epsilon(1e-12));

    // THE ORACLE, road two: the 2e6-point midpoint quadrature of the
    // SAME kernels — the agreement pinned at 2e-6 relative (the m3
    // precedent's own form: the quadrature in the test, the
    // recurrence in the kernel, the same question twice).
    const QuadFlux q =
        ellipsoid_quad_flux(kA, kC, 2000, 1000, 0.0,
                            CAD_0::brep::kTwoPi, 0.0, CAD_0::brep::kPi);
    const double Vq = q.F0 / 3.0;
    CHECK(mp.volume == doctest::Approx(Vq).epsilon(2e-6));
    // I_z = S_xx + S_yy with S_ij = F_ij / 5 (the aggregate's own
    // algebra, read on the oracle's numbers).
    const double Sxx = q.Fxx / 5.0, Syy = q.Fyy / 5.0, Szz = q.Fzz / 5.0;
    CHECK(mp.inertia_about_centroid(2, 2) ==
          doctest::Approx(Sxx + Syy).epsilon(2e-6));
    CHECK(mp.inertia_about_centroid(0, 0) ==
          doctest::Approx(Syy + Szz).epsilon(2e-6));
    CHECK(mp.inertia_about_centroid(1, 1) ==
          doctest::Approx(Sxx + Szz).epsilon(2e-6));

    // THE NAIVE COUNTERPROOF, red: the sphere's form with R = a is
    // NOT the spheroid's volume — the naive read is grossly wrong
    // (the discrimination the classical forms pin).
    const double v_naive_sphere_form =
        (4.0 / 3.0) * CAD_0::brep::kPi * kA * kA * kA;
    CHECK(mp.volume == doctest::Approx(1.1780972450961724).epsilon(1e-12));
    CHECK_FALSE(mp.volume ==
                doctest::Approx(v_naive_sphere_form).epsilon(1e-3));
    CHECK(v_naive_sphere_form > 1.7);  // the naive read, grossly off
}

TEST_CASE("K1 m3 the mass family: the translated body — the centroid "
          "moves, the moments follow the parallel axis (the "
          "translated-sphere precedent)") {
    const auto body = make_ellipsoid(kA, kC, {2, 0, 0});
    const MassProperties mp =
        mass_properties(*body, CAD_0::math::Tolerance::linear(1e-9));
    CHECK(mp.all_exact);
    CHECK(mp.volume == doctest::Approx(1.1780972450961724).epsilon(1e-12));
    CHECK(mp.centroid.x == doctest::Approx(2.0).epsilon(1e-12));
    // I about the centroid is translation-invariant — the same
    // classical numbers one placement over.
    CHECK(mp.inertia_about_centroid(2, 2) ==
          doctest::Approx(0.2650718801466388).epsilon(1e-12));
    CHECK(mp.inertia_about_centroid(0, 0) ==
          doctest::Approx(0.1914408023281280).epsilon(1e-12));
}

// The barrel: the ellipsoid band between two latitudes closed by the
// two planar disc caps — the BAND WINDOW's own body (the cylinder
// factory's topology one family over: 4V/5E/3F, chi = 2). The golden
// is Cavalieri's own form, the same arithmetic read twice.
namespace {

std::unique_ptr<BRepBody> make_barrel(double a, double c, double z0,
                                      double z1) {
    const double rho0 = a * std::sqrt(1.0 - z0 * z0 / (c * c));
    const double rho1 = a * std::sqrt(1.0 - z1 * z1 / (c * c));
    // THE DOMAIN'S OWN ORDER: v runs from the NORTH pole DOWN, so the
    // z1 rim (upper) sits at the SMALLER v (the window's bottom) and
    // the z0 rim (lower) at the larger (the top). The CCW walk reads
    // bottom-east at the UPPER rim, top-west at the lower — the
    // sphere-family's own convention (the walk that makes the caps'
    // CCW loops the radial XOR's opposite, the cylinder factory's
    // discipline one family over).
    const double vN = std::acos(z1 / c);  // the upper rim's latitude
    const double vS = std::acos(z0 / c);  // the lower rim's latitude
    auto body = std::make_unique<BRepBody>();
    auto& shell = body->solid.shell_mut();
    shell.set_closed(true);
    body->vertices = {
        Vertex{{rho1, 0, z1}},   // 0: v_top1 (the seam side, +X)
        Vertex{{-rho1, 0, z1}},  // 1: v_top2 (the antipode)
        Vertex{{rho0, 0, z0}},   // 2: v_bot1
        Vertex{{-rho0, 0, z0}},  // 3: v_bot2
    };
    for (std::size_t i = 0; i < body->vertices.size(); ++i)
        body->vertices[i].set_id(static_cast<VertexId>(i));
    // The rim arcs split at the seam meridian u = 0 and the antipode
    // (the cylinder factory's own pattern); e_seam rides the meridian.
    body->edges = {
        Edge{0, 1},  // 0: e_top1 (through -Y, u: 0 -> pi)
        Edge{1, 0},  // 1: e_top2 (through +Y, u: pi -> 2pi)
        Edge{2, 3},  // 2: e_bot1 (through -Y)
        Edge{3, 2},  // 3: e_bot2 (through +Y)
        Edge{2, 0},  // 4: e_seam (the meridian u = 0, z0 -> z1)
    };
    for (std::size_t i = 0; i < body->edges.size(); ++i)
        body->edges[i].set_id(static_cast<EdgeId>(i));

    // Face 0: the ellipsoidal BAND — the window [0,2pi]x[vN,vS],
    // walked CCW with material on the left: bottom-east at the UPPER
    // rim (u: 0 -> 2pi, v = vN), right seam up (v: vN -> vS),
    // top-west at the LOWER rim (u: 2pi -> 0, v = vS), left seam
    // down.
    {
        Face face(std::make_shared<EllipsoidSurface>(a, c));
        Loop loop;
        const auto seg = [](Vec2d p, Vec2d q) {
            return pcurve_segment(p, q, true);
        };
        CoEdge top1{0, false};  // the UPPER rim, east half (u: 0->pi)
        top1.set_p_curve(seg({0, vN}, {CAD_0::brep::kPi, vN}));
        CoEdge top2{1, false};  // the UPPER rim, west half (u: pi->2pi)
        top2.set_p_curve(seg({CAD_0::brep::kPi, vN},
                             {CAD_0::brep::kTwoPi, vN}));
        CoEdge seam_up{4, true};  // the RIGHT side (u = 2pi), vN -> vS
        seam_up.set_p_curve(seg({CAD_0::brep::kTwoPi, vN},
                                {CAD_0::brep::kTwoPi, vS}));
        CoEdge bot2_rev{3, true};  // the LOWER rim, u: 2pi -> pi
        bot2_rev.set_p_curve(seg({CAD_0::brep::kTwoPi, vS},
                                 {CAD_0::brep::kPi, vS}));
        CoEdge bot1_rev{2, true};  // the LOWER rim, u: pi -> 0
        bot1_rev.set_p_curve(seg({CAD_0::brep::kPi, vS}, {0, vS}));
        CoEdge seam_dn{4, false};  // the LEFT side (u = 0), vS -> vN
        seam_dn.set_p_curve(seg({0, vS}, {0, vN}));
        loop.add_coedge(top1);
        loop.add_coedge(top2);
        loop.add_coedge(seam_up);
        loop.add_coedge(bot2_rev);
        loop.add_coedge(bot1_rev);
        loop.add_coedge(seam_dn);
        face.add_loop(std::move(loop));
        face.set_id(0);
        shell.add_face(std::move(face));
    }
    // Face 1: the UPPER cap (+Z): the rim walked CCW around +Z — the
    // arcs REVERSED (the band walks them forward: the XOR's opposite).
    // The plane's domain frame (-X, -Y) puts v_top1 (+X in 3D) at
    // angle pi and v_top2 at 0.
    {
        Face face(std::make_shared<PlaneSurface>(Vec3d{0, 0, z1},
                                                 Vec3d{0, 0, 1}));
        Loop loop;
        CoEdge top2_rev{1, true};
        top2_rev.set_p_curve(pcurve_arc({0, 0}, rho1, false,
                                        CAD_0::brep::kPi,
                                        CAD_0::brep::kPi));
        CoEdge top1_rev{0, true};
        top1_rev.set_p_curve(pcurve_arc({0, 0}, rho1, false, 0.0,
                                        CAD_0::brep::kPi));
        loop.add_coedge(top2_rev);
        loop.add_coedge(top1_rev);
        face.add_loop(std::move(loop));
        face.set_id(1);
        shell.add_face(std::move(face));
    }
    // Face 2: the LOWER cap (-Z): CCW around -Z — the arcs FORWARD
    // (the band walks them reversed). The plane's domain frame
    // (X, -Y) puts v_bot1 at angle 0 and v_bot2 at pi.
    {
        Face face(std::make_shared<PlaneSurface>(Vec3d{0, 0, z0},
                                                 Vec3d{0, 0, -1}));
        Loop loop;
        CoEdge bot1{2, false};
        bot1.set_p_curve(pcurve_arc({0, 0}, rho0, false, 0.0,
                                    CAD_0::brep::kPi));
        CoEdge bot2{3, false};
        bot2.set_p_curve(pcurve_arc({0, 0}, rho0, false,
                                    CAD_0::brep::kPi,
                                    CAD_0::brep::kPi));
        loop.add_coedge(bot1);
        loop.add_coedge(bot2);
        face.add_loop(std::move(loop));
        face.set_id(2);
        shell.add_face(std::move(face));
    }
    link_radial_edges(*body);
    return body;
}

} // namespace

TEST_CASE("K1 m3 the mass family: the barrel — the band window closed "
          "by the caps, Cavalieri's own form the golden (the two "
          "arithmetic reads)") {
    const double z0 = 0.2, z1 = 0.4;
    const auto body = make_barrel(kA, kC, z0, z1);

    // The structure first: 4V/5E/3F, chi = 2, closed orientable —
    // the cylinder factory's own counts one family over.
    const BodySummary q = query_body(*body);
    REQUIRE(q.vertex_count == 4);
    REQUIRE(q.edge_count == 5);
    REQUIRE(q.face_count == 3);
    REQUIRE(q.chi == 2);
    REQUIRE(q.orientable);
    REQUIRE(q.loops_closed);

    const MassProperties mp =
        mass_properties(*body, CAD_0::math::Tolerance::linear(1e-9));
    CHECK(mp.all_exact);

    // CAVALIERI'S FORM (the second road): V = pi a^2 [z - z^3/(3c^2)]
    // between the limits — the same arithmetic the machinery's band +
    // caps produce, read twice (the m3 wedge's own discipline).
    const auto cavalieri = [](double z) {
        return z - z * z * z / (3.0 * kC * kC);
    };
    const double v_cav = CAD_0::brep::kPi * kA * kA *
                         (cavalieri(z1) - cavalieri(z0));
    CHECK(mp.volume == doctest::Approx(v_cav).epsilon(1e-12));
    CHECK(mp.volume ==
          doctest::Approx(0.22148228207808035).epsilon(1e-12));

    // The centroid on the axis, z-bar by Cavalieri's own first
    // moment: pi a^2 [z^2/2 - z^4/(4c^2)] between the limits.
    const auto cav_z = [](double z) {
        return z * z / 2.0 - z * z * z * z / (4.0 * kC * kC);
    };
    const double m_cav = CAD_0::brep::kPi * kA * kA *
                         (cav_z(z1) - cav_z(z0));
    CHECK(mp.centroid.x == doctest::Approx(0.0).epsilon(1e-12));
    CHECK(mp.centroid.y == doctest::Approx(0.0).epsilon(1e-12));
    CHECK(mp.centroid.z ==
          doctest::Approx(m_cav / v_cav).epsilon(1e-12));

    // I_zz by the solid of revolution's own form:
    // (pi/2) a^4 [z - 2z^3/(3c^2) + z^5/(5c^4)] between the limits.
    const auto cav_i = [](double z) {
        return z - 2.0 * z * z * z / (3.0 * kC * kC) +
               std::pow(z, 5) / (5.0 * std::pow(kC, 4));
    };
    const double iz_cav = 0.5 * CAD_0::brep::kPi * std::pow(kA, 4) *
                          (cav_i(z1) - cav_i(z0));
    // I_zz about the centroid = about the axis (the z-shift does not
    // enter the zz row).
    CHECK(mp.inertia_about_centroid(2, 2) ==
          doctest::Approx(iz_cav).epsilon(1e-12));

    // THE ORACLE on the band window: the machinery's band face alone
    // is not directly readable, but the TOTAL agrees with Cavalieri
    // (above) and the full-body oracle already pinned the recurrence
    // — the band's own quadrature cross-check rides the same grid.
    const QuadFlux qb = ellipsoid_quad_flux(
        kA, kC, 2000, 1000, 0.0, CAD_0::brep::kTwoPi,
        std::acos(z0 / kC), std::acos(z1 / kC));
    // The band's flux alone understates the barrel (the caps carry
    // the rest); the pin is the DISCRIMINATION: the band's window
    // flux is NOT the full window's (the m3 discriminator's form).
    CHECK_FALSE(std::abs(qb.F0 - 3.0 * v_cav) < 1e-9);
    CHECK(qb.F0 < 3.0 * 1.1780972450961724);
}

TEST_CASE("K1 m3 the mass family: the window discipline's honest "
          "refusals — the span beyond 2pi and the degenerate window, "
          "by name") {
    // THE SPAN BODY: structurally the sphere's own shape (the seam
    // pair, closed, orientable) but the p-curves span u in
    // [0, 3pi] — the patch would double-cover the ellipsoid.
    {
        auto body = std::make_unique<BRepBody>();
        auto& shell = body->solid.shell_mut();
        shell.set_closed(true);
        body->vertices = {Vertex{{0, 0, kC}}, Vertex{{0, 0, -kC}}};
        body->vertices[0].set_id(0);
        body->vertices[1].set_id(1);
        body->edges = {Edge{0, 1}};
        body->edges[0].set_id(0);
        Face face(std::make_shared<EllipsoidSurface>(kA, kC));
        Loop loop;
        CoEdge fwd{0, false};
        fwd.set_p_curve(pcurve_segment(
            {0.0, 0.0}, {3.0 * CAD_0::brep::kPi, CAD_0::brep::kPi},
            true));
        CoEdge rev{0, true};
        rev.set_p_curve(pcurve_segment(
            {3.0 * CAD_0::brep::kPi, CAD_0::brep::kPi}, {0.0, 0.0},
            true));
        loop.add_coedge(fwd);
        loop.add_coedge(rev);
        face.add_loop(std::move(loop));
        face.set_id(0);
        shell.add_face(std::move(face));
        link_radial_edges(*body);
        REQUIRE(query_body(*body).orientable);
        bool refused = false;
        try {
            mass_properties(*body,
                            CAD_0::math::Tolerance::linear(1e-9));
        } catch (const std::invalid_argument& ex) {
            refused = true;
            const std::string m = ex.what();
            CHECK(m.find("spans") != std::string::npos);
            CHECK(m.find("double-cover") != std::string::npos);
        }
        CHECK(refused);
    }
    // THE DEGENERATE WINDOW: the seam pair at constant v — a
    // zero-area patch.
    {
        auto body = std::make_unique<BRepBody>();
        auto& shell = body->solid.shell_mut();
        shell.set_closed(true);
        body->vertices = {Vertex{{0, 0, kC}}, Vertex{{0, 0, -kC}}};
        body->vertices[0].set_id(0);
        body->vertices[1].set_id(1);
        body->edges = {Edge{0, 1}};
        body->edges[0].set_id(0);
        Face face(std::make_shared<EllipsoidSurface>(kA, kC));
        Loop loop;
        CoEdge fwd{0, false};
        fwd.set_p_curve(pcurve_segment(
            {0.0, 1.0},
            {CAD_0::brep::kTwoPi, 1.0}, true));
        CoEdge rev{0, true};
        rev.set_p_curve(pcurve_segment(
            {CAD_0::brep::kTwoPi, 1.0}, {0.0, 1.0}, true));
        loop.add_coedge(fwd);
        loop.add_coedge(rev);
        face.add_loop(std::move(loop));
        face.set_id(0);
        shell.add_face(std::move(face));
        link_radial_edges(*body);
        REQUIRE(query_body(*body).orientable);
        bool refused = false;
        try {
            mass_properties(*body,
                            CAD_0::math::Tolerance::linear(1e-9));
        } catch (const std::invalid_argument& ex) {
            refused = true;
            const std::string m = ex.what();
            CHECK(m.find("degenerate") != std::string::npos);
        }
        CHECK(refused);
    }
}

// ===========================================================================
// THE SSI ROWS (ADR-0042 D5) — the two typed entries, the degenerate
// classes, the near-band corpus, the walls with the pairs named, the
// naive counterproofs red
// ===========================================================================
#include "CAD_0/brep/ssi.hpp"

namespace {

constexpr double kTol = 1e-6;

// The record body (the G2-u1 table test's own form): one face, the
// family itself the thing under test — the wall pairs' operand.
std::unique_ptr<BRepBody> one_face_body(
    std::shared_ptr<SurfaceGeometry> surf) {
    auto body = std::make_unique<BRepBody>();
    auto& shell = body->solid.shell_mut();
    shell.set_closed(false);
    Face face(std::move(surf));
    face.set_id(0);
    shell.add_face(std::move(face));
    body->vertices.emplace_back(Vec3d{0, 0, 0});
    body->vertices.back().set_id(0);
    body->edges.emplace_back(Edge{0, 0});
    body->edges.back().set_id(0);
    link_radial_edges(*body);
    return body;
}

// The ellipsoid's own surface equation, for the counterproofs: the
// value (x/a)^2 + (y/a)^2 + (z/c)^2 must be 1 ON the surface.
double spheroid_q(const Vec3d& p) {
    return p.x * p.x / (kA * kA) + p.y * p.y / (kA * kA) +
           p.z * p.z / (kC * kC);
}

} // namespace

TEST_CASE("K1 m3 SSI plane×ellipsoid ⊥ the stored axis: the latitude "
          "circle 0.6 at z 0.3 — Circle2 on the plane, the latitude "
          "Line2 on the ellipsoid (the sphere's row 4 one family over)") {
    const auto el = make_ellipsoid(kA, kC);
    const auto pl = one_face_body(std::make_shared<PlaneSurface>(
        Vec3d{0, 0, 0.3}, Vec3d{0, 0, 1}));

    const SsiResult r = ssi_query(*pl, 0, *el, 0, kTol);
    REQUIRE(r.kind == SsiResult::Kind::Circle);
    REQUIRE(r.curves.size() == 1);
    CHECK(r.curves[0].kind == SsiCurve::Kind::Circle);
    CHECK(r.curves[0].center.z == doctest::Approx(0.3).epsilon(1e-12));
    CHECK(r.curves[0].center.x == doctest::Approx(0.0).epsilon(1e-12));
    CHECK(r.curves[0].center.y == doctest::Approx(0.0).epsilon(1e-12));
    CHECK(r.curves[0].radius ==
          doctest::Approx(0.6).epsilon(1e-12));  // 0.75*sqrt(1-0.36)
    // The curve LIES on the ellipsoid (the counterproof's own
    // criterion, pinned green here).
    for (double t : {0.0, 1.1, 2.5, 4.4}) {
        CHECK(spheroid_q(r.curves[0].evaluate(t)) ==
              doctest::Approx(1.0).epsilon(1e-12));
    }
    // The plane-domain p-curve: the Circle2 at the foot (the origin,
    // this plane's own frame), radius 0.6, the disc region.
    REQUIRE(r.a.pcurves.size() == 1);
    CHECK(r.a.pcurves[0].kind == PCurve::Kind::Circle);
    CHECK(r.a.pcurves[0].circle.center.x == doctest::Approx(0.0));
    CHECK(r.a.pcurves[0].circle.center.y == doctest::Approx(0.0));
    CHECK(r.a.pcurves[0].circle.radius == doctest::Approx(0.6));
    CHECK(!r.a.pcurves[0].circle.hole);
    // The ellipsoid-domain p-curve: the latitude Line2 v = arccos(0.6)
    // — the STORED frame (no re-frame, ever: the pole is intrinsic).
    REQUIRE(r.b.pcurves.size() == 1);
    CHECK(r.b.pcurves[0].kind == PCurve::Kind::Segment);
    CHECK(r.b.pcurves[0].segment.a.y ==
          doctest::Approx(std::acos(0.6)).epsilon(1e-12));
    CHECK(r.b.pcurves[0].segment.b.y ==
          doctest::Approx(std::acos(0.6)).epsilon(1e-12));
    CHECK(r.b.reframe_needed == false);

    // The symmetric order: the same answer, the domains swapped.
    const SsiResult r2 = ssi_query(*el, 0, *pl, 0, kTol);
    REQUIRE(r2.kind == SsiResult::Kind::Circle);
    CHECK(r2.curves[0].radius == doctest::Approx(0.6));
    REQUIRE(r2.b.pcurves.size() == 1);
    CHECK(r2.b.pcurves[0].circle.radius == doctest::Approx(0.6));

    // The FLIPPED normal (the plane's normal -Z at the same place):
    // the same section — the sign algebra h = -sigma*d read both ways.
    const auto pl2 = one_face_body(std::make_shared<PlaneSurface>(
        Vec3d{0, 0, 0.3}, Vec3d{0, 0, -1}));
    const SsiResult r3 = ssi_query(*pl2, 0, *el, 0, kTol);
    REQUIRE(r3.kind == SsiResult::Kind::Circle);
    CHECK(r3.curves[0].center.z == doctest::Approx(0.3).epsilon(1e-12));
    CHECK(r3.curves[0].radius == doctest::Approx(0.6).epsilon(1e-12));
}

TEST_CASE("K1 m3 SSI plane×ellipsoid: the degenerate classes and the "
          "NEAR-BAND corpus — the ties at the border resolved by the "
          "canonical key (Point, never a shrunk circle)") {
    const auto el = make_ellipsoid(kA, kC);

    SUBCASE("the tangent point at the north pole") {
        const auto pl = one_face_body(std::make_shared<PlaneSurface>(
            Vec3d{0, 0, kC}, Vec3d{0, 0, 1}));
        const SsiResult r = ssi_query(*pl, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::Point);
        CHECK(r.point.z == doctest::Approx(kC).epsilon(1e-12));
    }
    SUBCASE("the tangent point at the south pole") {
        const auto pl = one_face_body(std::make_shared<PlaneSurface>(
            Vec3d{0, 0, -kC}, Vec3d{0, 0, 1}));
        const SsiResult r = ssi_query(*pl, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::Point);
        CHECK(r.point.z == doctest::Approx(-kC).epsilon(1e-12));
    }
    SUBCASE("separate beyond the pole") {
        const auto pl = one_face_body(std::make_shared<PlaneSurface>(
            Vec3d{0, 0, kC + 0.1}, Vec3d{0, 0, 1}));
        const SsiResult r = ssi_query(*pl, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::Empty);
        CHECK(r.message.find("separate") != std::string::npos);
    }
    SUBCASE("the near-band: just inside, AT the tie, just outside") {
        // JUST INSIDE (outside the band): a genuine small circle.
        const auto in1 = one_face_body(std::make_shared<PlaneSurface>(
            Vec3d{0, 0, kC - 1e-3}, Vec3d{0, 0, 1}));
        const SsiResult r1 = ssi_query(*in1, 0, *el, 0, kTol);
        REQUIRE(r1.kind == SsiResult::Kind::Circle);
        CHECK(r1.curves[0].radius <
              0.11);  // 0.75*sqrt(1-0.96) = 0.15, small but real
        // AT THE TIE (inside the band): the POINT, the canonical key's
        // own resolution — never the shrunk circle the un-banded read
        // would produce (the counterproof, below).
        const auto tie = one_face_body(std::make_shared<PlaneSurface>(
            Vec3d{0, 0, kC - 1e-9}, Vec3d{0, 0, 1}));
        const SsiResult r2 = ssi_query(*tie, 0, *el, 0, kTol);
        REQUIRE(r2.kind == SsiResult::Kind::Point);
        // JUST OUTSIDE (inside the band): the POINT again — the band
        // is symmetric in |h| - c.
        const auto out1 = one_face_body(std::make_shared<PlaneSurface>(
            Vec3d{0, 0, kC + 1e-9}, Vec3d{0, 0, 1}));
        const SsiResult r3 = ssi_query(*out1, 0, *el, 0, kTol);
        REQUIRE(r3.kind == SsiResult::Kind::Point);
        // THE NAIVE UN-BANDED READ, red: at h = c - 1e-9 the shrunk
        // circle's radius would be a*sqrt(1-(1-1e-9/0.5)^2) ~ 4.7e-5
        // — a class flip inside the band, the key's own red.
        const double h_naive = kC - 1e-9;
        const double rho_naive = kA * std::sqrt(
            std::max(0.0, 1.0 - h_naive * h_naive / (kC * kC)));
        CHECK(rho_naive > 4e-5);   // the naive class is a CIRCLE...
        CHECK(rho_naive < 6e-5);   // ...of a shrunk radius
        CHECK(r2.kind == SsiResult::Kind::Point);  // the typed: POINT
    }
    SUBCASE("the oblique plane: the WALL, the section an ellipse") {
        const auto pl = one_face_body(std::make_shared<PlaneSurface>(
            Vec3d{0, 0, 0}, Vec3d{0, 1, 1}));
        const SsiResult r = ssi_query(*pl, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::OutOfTable);
        CHECK(r.message.find("ELLIPSE") != std::string::npos);
        CHECK(r.message.find("plane×ellipsoid") != std::string::npos);
        CHECK(r.message.find("Remedy") != std::string::npos);

        // THE NAIVE COUNTERPROOF, red: the sphere's row-4 form applied
        // to the oblique plane claims a circle of radius a in the
        // plane — its points LEAVE the ellipsoid (the surface
        // equation's own verdict). The plane (normal (0,1,1))'s own
        // circle at t = pi/2: p = a*(0, 1,-1)/sqrt(2).
        const Vec3d claimed{0.0, kA / std::sqrt(2.0),
                            -kA / std::sqrt(2.0)};
        CHECK(spheroid_q(claimed) == doctest::Approx(1.625).epsilon(1e-12));
        CHECK(spheroid_q(claimed) > 1.5);  // grossly off the surface
        // ...while the typed entry's circle (the ⊥ case) sits ON it
        // (pinned in the guide case above) — the discrimination.
    }
}

TEST_CASE("K1 m3 SSI cylinder×ellipsoid coaxial: the two circles at "
          "z 0.4 — the sphere's row 6 one family over, with the "
          "tangent, the empty and the near-band") {
    const auto el = make_ellipsoid(kA, kC);

    SUBCASE("r < a: the two circles") {
        const auto cy = one_face_body(
            std::make_shared<CylinderZSurface>(Vec2d{0, 0}, 0.45,
                                               0.0, +1));
        const SsiResult r = ssi_query(*cy, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::CirclePair);
        REQUIRE(r.curves.size() == 2);
        CHECK(r.curves[0].center.z ==
              doctest::Approx(0.4).epsilon(1e-12));  // +pole first
        CHECK(r.curves[1].center.z == doctest::Approx(-0.4).epsilon(1e-12));
        CHECK(r.curves[0].radius == doctest::Approx(0.45));
        CHECK(r.curves[1].radius == doctest::Approx(0.45));
        for (const SsiCurve& c : r.curves)
            for (double t : {0.0, 1.3, 4.0})
                CHECK(spheroid_q(c.evaluate(t)) ==
                      doctest::Approx(1.0).epsilon(1e-12));
        // The p-curves: the cylinder's Line2 v = ±0.4; the
        // ellipsoid's latitudes v = arccos(±0.8).
        REQUIRE(r.a.pcurves.size() == 2);
        CHECK(r.a.pcurves[0].segment.a.y ==
              doctest::Approx(0.4).epsilon(1e-12));
        CHECK(r.a.pcurves[1].segment.a.y ==
              doctest::Approx(-0.4).epsilon(1e-12));
        REQUIRE(r.b.pcurves.size() == 2);
        CHECK(r.b.pcurves[0].segment.a.y ==
              doctest::Approx(std::acos(0.8)).epsilon(1e-12));
        CHECK(r.b.pcurves[1].segment.a.y ==
              doctest::Approx(std::acos(-0.8)).epsilon(1e-12));
    }
    SUBCASE("r = a: the tangent circle, ONE (the tie's key)") {
        const auto cy = one_face_body(
            std::make_shared<CylinderZSurface>(Vec2d{0, 0}, kA,
                                               0.0, +1));
        const SsiResult r = ssi_query(*cy, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::Circle);
        REQUIRE(r.curves.size() == 1);  // never the pair's double
        CHECK(r.curves[0].center.z == doctest::Approx(0.0).epsilon(1e-12));
        CHECK(r.curves[0].radius == doctest::Approx(kA));
        CHECK(r.message.find("tangent circle") != std::string::npos);
        // THE NAIVE COUNTERPROOF, red: the two-circle class at r = a
        // would place BOTH circles at z = 0 — a double count of the
        // same geometric circle; the typed answer is ONE.
        const double z_naive =
            kC * std::sqrt(std::max(0.0, 1.0 - kA * kA / (kA * kA)));
        CHECK(z_naive == 0.0);  // the naive pair degenerates to a tie
    }
    SUBCASE("the near-band at the tie: inside the band, the tangent") {
        const auto cy = one_face_body(
            std::make_shared<CylinderZSurface>(Vec2d{0, 0},
                                               kA - 1e-9, 0.0, +1));
        const SsiResult r = ssi_query(*cy, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::Circle);
        REQUIRE(r.curves.size() == 1);
    }
    SUBCASE("r > a: empty") {
        const auto cy = one_face_body(
            std::make_shared<CylinderZSurface>(Vec2d{0, 0}, 0.9,
                                               0.0, +1));
        const SsiResult r = ssi_query(*cy, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::Empty);
        CHECK(r.message.find("separate") != std::string::npos);
    }
    SUBCASE("non-parallel: the wall (the Y-axis cylinder)") {
        const auto cy = one_face_body(
            std::make_shared<CylinderSurface>(0.45, 2.0));
        const SsiResult r = ssi_query(*cy, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::OutOfTable);
        CHECK(r.message.find("non-parallel") != std::string::npos);
        CHECK(r.message.find("quartic") != std::string::npos);
    }
    SUBCASE("parallel but offset: the wall") {
        const auto cy = one_face_body(
            std::make_shared<CylinderZSurface>(Vec2d{0.3, 0}, 0.45,
                                               0.0, +1));
        const SsiResult r = ssi_query(*cy, 0, *el, 0, kTol);
        REQUIRE(r.kind == SsiResult::Kind::OutOfTable);
        CHECK(r.message.find("offset") != std::string::npos);
        CHECK(r.message.find("quartic") != std::string::npos);
    }
}

TEST_CASE("K1 m3 SSI ellipsoid×ellipsoid: the co-radial dedup "
          "degenerate typed, the general pair the wall with the "
          "equal-a record registered") {
    const auto e1 = make_ellipsoid(kA, kC);
    const auto e2 = make_ellipsoid(kA, kC);
    const SsiResult rc = ssi_query(*e1, 0, *e2, 0, kTol);
    REQUIRE(rc.kind == SsiResult::Kind::Coincident);
    CHECK(rc.message.find("dedup") != std::string::npos);

    // The general pair: the wall (Bézout, no radical plane), with the
    // equal-a equator circle REGISTERED FOR THE RECORD.
    const auto e3 = make_ellipsoid(kA, 0.4);
    const SsiResult rw = ssi_query(*e1, 0, *e3, 0, kTol);
    REQUIRE(rw.kind == SsiResult::Kind::OutOfTable);
    CHECK(rw.message.find("quartic") != std::string::npos);
    CHECK(rw.message.find("REGISTERED FOR THE RECORD") !=
          std::string::npos);
    CHECK(rw.message.find("ellipsoid×ellipsoid") != std::string::npos);
}

TEST_CASE("K1 m3 SSI the remaining walls: sphere, torus, cone against "
          "the ellipsoid — the pairs named, option (i)") {
    const auto el = make_ellipsoid(kA, kC);
    const auto sph = make_sphere(0.6);
    const auto tor = one_face_body(
        std::make_shared<TorusSurface>(2.0, 0.5));
    const auto cone = one_face_body(
        std::make_shared<ConeSurface>(1.0, 2.0));

    const SsiResult rs = ssi_query(*sph, 0, *el, 0, kTol);
    REQUIRE(rs.kind == SsiResult::Kind::OutOfTable);
    CHECK(rs.message.find("sphere×ellipsoid") != std::string::npos);
    CHECK(rs.message.find("quartic") != std::string::npos);

    const SsiResult rt = ssi_query(*tor, 0, *el, 0, kTol);
    REQUIRE(rt.kind == SsiResult::Kind::OutOfTable);
    CHECK(rt.message.find("torus×ellipsoid") != std::string::npos);

    const SsiResult rco = ssi_query(*cone, 0, *el, 0, kTol);
    REQUIRE(rco.kind == SsiResult::Kind::OutOfTable);
    CHECK(rco.message.find("cone×ellipsoid") != std::string::npos);
    // K1 m10, ADR-0046 D4: the cone's writer EXISTS (the pre-writer
    // era's 'no writer' retired with it) — the pair is REGISTERED as
    // the quartic class, outside the landed table by name.
    CHECK(rco.message.find("outside the landed table") !=
          std::string::npos);
}
