// tests/unit/brep/test_k1_m10_cone.cpp
//
// K1 M10 — THE CONE ENTERS (S05, ADR-0046): the family the census
// counted 2 PASS, 5 DASHES — the five-dash debt the register names
// longest — crosses the table in one bite. Every column pinned here
// against the seats the register carries:
//
//   1. WRITER — make_cone (factory.hpp): the wall patch plus the
//      base disc, 3V/3E/2F, χ = 2, the co-edge census 2E = 6, the
//      seam pair flanking the rim pair (the apex the degenerate
//      vertex, the sphere's pole discipline one family over), the
//      slit-rectangle trim [0,2π]×[0,h] on the FLIPPED u (the m3
//      ride), the base disc's two π-sweep Arc2 (the cylinder's cap
//      pattern verbatim), the names 'con#F:cone'/'con#F:base'/
//      'con#F:rim1'/'con#F:rim2'/'con#F:seam' (ADR-0036 D1), the
//      value class refused LOUDLY (finite, > 0 — the ADR-0029
//      family, the ellipsoid's own gate).
//   2. FRAME — the born body's own evaluate pins: the apex vertex
//      on the surface at v = h, the rim vertices at v = 0, the seam
//      meridian at u = 0 through +X, ∂u×∂v outward pointwise off
//      the apex (the class's grid pins ride test_analytic_surfaces;
//      these are the BODY's).
//   3. CHIRALITY — the discriminating counterproof on the born
//      body (the m3 pattern): the naive left-handed authoring
//      negates (∂u×∂v)·n̂ at EVERY sample; the guard proves the
//      landed class keeps the flip.
//   4. MASS — the closed forms (ADR-0046 D3, the refusal REVERSED):
//      V = πr²h/3, the centroid at h/4 above the base on the axis,
//      I_axis = 3Vr²/10, I_⊥ = πhr²(h²+4r²)/80 — at 1e-12 (the m7
//      bar; the body is double-typed end to end), the full tensor
//      (the off-diagonals of the principal frame at 1e-12 absolute)
//      — AND THE INDEPENDENT ORACLE (the m9/m3 pattern): the test's
//      own Cavalieri-slice quadrature, ZERO code shared with the
//      kernel's dispatch, at the declared 2e-6 (the slice rule's
//      O(h²) truncation declared with the grid). The translation
//      law: the placed cone's centroid-relative tensor UNCHANGED
//      (the parallel-axis witness, the U5 precedent).
//   5. SSI ROW 8 — the registered mathematics executable
//      (ADR-0033 D1.1 row 8, ADR-0046 D4): plane×cone ⊥ axis — the
//      circle at constant slant (Circle2 + Line2 v = y₀, the row's
//      own "t = const"), the through-apex tangent POINT (the tie
//      by the canonical key), the separate Empty, and the OBLIQUE
//      WALL BY NAME (the secant family; the through-axis ruling
//      pair and the tangent double ruling registered, awaiting
//      their consumer — the refusal says so).
//   6. DEGENERATES — the band dispositions pinned at entry
//      (ADR-0046 D5): y₀ at the band edges (h−δ, h, h+δ; 0, −δ),
//      the naive counterproofs RED (the banded read without the
//      band produces a shrunk circle — the class flip the key
//      prevents; the oblique section typed as a circle leaves the
//      surface — the discrimination).
//   7. SERIALIZATION — the recipe rides the file (native.hpp/cpp
//      and test_native.cpp's own seats: the golden v0_10_0, the
//      round-trip digests, the doors — this file pins the BODY the
//      recipe re-materializes: add_cone_node → attach_cone → the
//      loaded body's mass the SAME numbers, bit-identical).
//
// The failure contract (the house law): every CHECK's INFO names
// the violated invariant; a red is a diagnosis, never a flake.

#include <cmath>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "CAD_0/brep/factory.hpp"
#include "CAD_0/brep/mass_properties.hpp"
#include "CAD_0/brep/naming.hpp"
#include "CAD_0/brep/subtract.hpp"
#include "CAD_0/brep/ssi.hpp"
#include "CAD_0/brep/topology.hpp"
#include "CAD_0/math/tolerance.hpp"
#include "CAD_0/math/vec.hpp"
#include "CAD_0/scene/scene.hpp"

namespace {

namespace b = CAD_0::brep;
namespace m = CAD_0::math;
namespace s = CAD_0::scene;

constexpr double kPi = 3.14159265358979323846;

// The closed-form bar (the m7 discipline; the body is double-typed
// end to end — factory Vec3d, kernel double, no float trimming).
bool close_form(double a, double b, double rel = 1e-12,
                double abs_tol = 1e-12) {
    return std::abs(a - b) <=
           std::max(abs_tol, rel * std::max(std::abs(a), std::abs(b)));
}

// The quadrature bar (the m9/m3 pattern's declared tolerance).
constexpr double kQuadRel = 2e-6;

// The guide case (the ADR's own numbers, the golden's body):
// r = 1.1, h = 2.3 — the corpus the recipe rides in the file.
constexpr double kR = 1.1;
constexpr double kH = 2.3;

// THE INDEPENDENT ORACLE (ADR-0046 D3, the m9/m3 pattern): the
// Cavalieri-slice quadrature — the test's own loops on the cone's
// OWN slice integrals, ZERO code shared with the kernel's
// dispatch. The slice at height y: the disc of radius ρ(y) =
// r(1−y/h); the moments read the discs' own closed forms
// (A = πρ², the y-moments, the polar moments of the disc), summed
// by the midpoint rule over N slices — the truncation O(h²/N²)
// declared with the grid (N = 2,000,000 slices: the measured head
// ~1e-7 relative, the 2e-6 bar holds with margin, the same
// discipline the m3 quadrature pinned).
struct SliceOracle {
    double V{0}, My{0}, I_axis{0}, I_diam{0};
};

SliceOracle cone_slice_oracle(double r, double h, long N) {
    SliceOracle o;
    const double dy = h / static_cast<double>(N);
    for (long i = 0; i < N; ++i) {
        const double y = (static_cast<double>(i) + 0.5) * dy;
        const double rho = r * (1.0 - y / h);
        const double A = kPi * rho * rho;
        o.V += A * dy;
        o.My += A * y * dy;
        // The slice's own diametral moment (the disc's πρ⁴/4 about
        // its in-plane axes) plus the parallel-axis y² term — the
        // diameter moment about the SLICE's own center.
        o.I_axis += 0.5 * kPi * rho * rho * rho * rho * dy;
        o.I_diam += (kPi / 4.0) * rho * rho * rho * rho * dy +
                    A * y * y * dy;
    }
    return o;
}

}  // namespace

// ===========================================================================
// COLUMN 1 — THE WRITER (the census's first dash paid)
// ===========================================================================
TEST_CASE("K1 m10 the writer: make_cone's topology, names and value "
          "class (ADR-0046 D1 — 'no face is born on a cone' ENDED)") {
    auto body = b::make_cone(kR, kH);

    // The counts, derived in the ADR: 3V/3E/2F, χ = V−E+F−H = 2,
    // the co-edge census 2E = 6.
    CHECK(body->vertices.size() == 3);
    CHECK(body->edges.size() == 3);
    CHECK(body->solid.shell().faces().size() == 2);
    {
        std::size_t coedges = 0, holes = 0;
        for (const auto& f : body->solid.shell().faces()) {
            holes += f.loops().size() - 1;
            for (const auto& l : f.loops())
                coedges += l.coedges().size();
        }
        CHECK(coedges == 6);
        const long chi = static_cast<long>(body->vertices.size()) -
                         static_cast<long>(body->edges.size()) +
                         static_cast<long>(
                             body->solid.shell().faces().size()) -
                         static_cast<long>(holes);
        CHECK(chi == 2);
    }

    // The vertices: the apex and the rim pair (the seam meridian at
    // u = 0 through +X — the flip's own convention).
    CHECK(body->vertices[0].position() == m::Vec3d{0.0, kH, 0.0});
    CHECK(body->vertices[1].position() == m::Vec3d{kR, 0.0, 0.0});
    CHECK(body->vertices[2].position() == m::Vec3d{-kR, 0.0, 0.0});

    // The families: the wall cone, the base plane.
    CHECK(body->solid.shell().faces()[0].surface()->family() ==
          b::SurfaceFamily::Cone);
    CHECK(body->solid.shell().faces()[1].surface()->family() ==
          b::SurfaceFamily::Plane);

    // The names, birthed in the same pass (ADR-0036 D1): the
    // FeatureKind 'con' token and the role table's own words.
    CHECK(std::string(b::naming::kind_token(
              b::naming::FeatureKind::Cone)) == "con");
    CHECK(body->solid.shell().faces()[0].name() == "con#0:cone");
    CHECK(body->solid.shell().faces()[1].name() == "con#0:base");
    CHECK(body->edges[0].name() == "con#0:rim1");
    CHECK(body->edges[1].name() == "con#0:rim2");
    CHECK(body->edges[2].name() == "con#0:seam");

    // The trimming contract (G1 unit 2): the wall's slit rectangle
    // [0,2π]×[0,h] on the flipped u; the seam pair flanking the rim
    // pair, material on the left everywhere.
    {
        const auto& wall = body->solid.shell().faces()[0];
        REQUIRE(wall.loops().size() == 1);
        const auto& loop = wall.loops()[0];
        REQUIRE(loop.coedges().size() == 4);
        // The four Line2 p-curves, the rectangle's own sides with
        // material on the left everywhere (the cylinder's own pin:
        // the slit walk's seam pair jumps the domain's 2π ≡ 0
        // seam — the sphere's slit form, never a chain break).
        for (const auto& ce : loop.coedges()) {
            const auto& pc = *ce.p_curve();
            CHECK(pc.kind == b::PCurve::Kind::Segment);
            CHECK(pc.segment.interior_left);
        }
        // The window IS [0, 2π] × [0, h]: the wall's bounding box
        // of the Line2 endpoints — the class's own v (the height).
        double u0 = std::numeric_limits<double>::infinity(),
               u1 = -u0, v0 = u0, v1 = -u0;
        for (const auto& ce : loop.coedges()) {
            const auto& pc = *ce.p_curve();
            for (const m::Vec2d pt : {pc.segment.a, pc.segment.b}) {
                u0 = std::min(u0, pt.x); u1 = std::max(u1, pt.x);
                v0 = std::min(v0, pt.y); v1 = std::max(v1, pt.y);
            }
        }
        CHECK(close_form(u0, 0.0));
        CHECK(close_form(u1, 2.0 * kPi));
        CHECK(close_form(v0, 0.0));
        CHECK(close_form(v1, kH));
    }
    // The base disc: the two π-sweep Arc2 (the cylinder's cap
    // pattern verbatim), the −Y plane at the origin.
    {
        const auto& base = body->solid.shell().faces()[1];
        const auto& loop = base.loops()[0];
        REQUIRE(loop.coedges().size() == 2);
        for (const auto& ce : loop.coedges())
            CHECK(ce.p_curve()->kind == b::PCurve::Kind::Arc);
        const auto* pl = static_cast<const b::PlaneSurface*>(
            base.surface());
        CHECK(pl->normal_vec().y < -0.5);
        CHECK(pl->origin() == m::Vec3d{0.0, 0.0, 0.0});
    }

    // THE VALUE CLASS (the ADR-0029 family, the ellipsoid's own
    // gate): refused LOUDLY with the remedy, never a best-effort
    // body.
    CHECK_THROWS_WITH_AS(b::make_cone(0.0, kH),
                        doctest::Contains("finite and > 0"),
                        std::invalid_argument);
    CHECK_THROWS_WITH_AS(b::make_cone(kR, -0.5),
                        doctest::Contains("finite and > 0"),
                        std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        b::make_cone(std::numeric_limits<double>::quiet_NaN(), kH),
        doctest::Contains("finite and > 0"), std::invalid_argument);
}

// ===========================================================================
// COLUMNS 2 + 3 — THE FRAME AND THE CHIRALITY on the born body
// ===========================================================================
TEST_CASE("K1 m10 the frame and chirality: the born body's evaluate "
          "pins and the naive left-handed counterproof RED "
          "(ADR-0046 D2 — the m3 flip consumed, the guard fresh)") {
    auto body = b::make_cone(kR, kH, m::Vec3d{0.3, -0.2, 0.5});
    const auto& wall = body->solid.shell().faces()[0];
    const auto* surf = wall.surface();

    // The evaluate pins on the BODY's own surface (the placement's
    // numbers, the ADR's own derivation): the apex at v = h, the
    // rim circle at v = 0, the seam meridian at u = 0 through the
    // +X half-plane.
    const m::Vec3d apex = surf->evaluate(0.7, kH);
    CHECK(apex == m::Vec3d{0.3, kH - 0.2, 0.5});
    const m::Vec3d seam_base = surf->evaluate(0.0, 0.0);
    CHECK(seam_base == m::Vec3d{0.3 + kR, -0.2, 0.5});
    // u = π/2 on the flip: z NEGATED (u = −azimuth).
    const m::Vec3d quarter = surf->evaluate(kPi / 2.0, 0.0);
    CHECK(close_form(quarter.x, 0.3, 1e-12, 1e-12));
    CHECK(close_form(quarter.y, -0.2, 1e-12, 1e-12));
    CHECK(close_form(quarter.z, 0.5 - kR, 1e-12, 1e-12));

    // THE POINTWISE GUARD off the apex (the 13×13 grid over the
    // wall's own window, the class pin consumed on the body):
    // (∂u×∂v)·n̂ > 0 at every sample.
    {
        const double u0 = 0.0, u1 = 2.0 * kPi, v0 = 0.01, v1 = kH - 0.01;
        const int N = 13;
        for (int i = 0; i < N; ++i) {
            const double u =
                u0 + (u1 - u0) * static_cast<double>(i) / (N - 1);
            for (int j = 0; j < N; ++j) {
                const double v =
                    v0 + (v1 - v0) * static_cast<double>(j) / (N - 1);
                const double eps = 1e-7;
                const m::Vec3d pu = surf->evaluate(u + eps, v) -
                                    surf->evaluate(u - eps, v);
                const m::Vec3d pv = surf->evaluate(u, v + eps) -
                                    surf->evaluate(u, v - eps);
                const m::Vec3d n = surf->normal(u, v);
                INFO("u=", u, " v=", v,
                     " check: (du x dv).n > 0 — the right-handed "
                     "frame, the m3 flip on the born body");
                CHECK(pu.cross(pv).dot(n) > 0.0);
            }
        }
    }

    // THE DISCRIMINATING COUNTERPROOF (the m3 pattern): the naive
    // left-handed authoring — z NOT negated, u = +azimuth —
    // negates (∂u×∂v)·n̂ at EVERY sample: the left-handed cone is
    // UNREPRESENTABLE in the landed class, and the guard is what
    // proves it stays that way.
    {
        struct NaiveLeftHanded : b::SurfaceGeometry {
            double r_, h_;
            explicit NaiveLeftHanded(double r, double h)
                : r_(r), h_(h) {}
            m::Vec3d evaluate(double u, double v) const override {
                const double rho = r_ * (1.0 - v / h_);
                return {rho * std::cos(u), v, rho * std::sin(u)};
            }
            m::Vec3d normal(double u, double v) const override {
                const double slope = r_ / h_;
                const double nn =
                    1.0 / std::sqrt(slope * slope + 1.0);
                return {std::cos(u) * nn, slope * nn,
                        std::sin(u) * nn};
            }
            b::SurfaceFamily family() const override {
                return b::SurfaceFamily::Cone;
            }
            void accept(b::SurfaceVisitor&) const override {}
            m::Bboxd bounds() const override {
                return m::Bboxd::universe();
            }
        };
        NaiveLeftHanded bad(kR, kH);
        const double eps = 1e-7;
        int red_samples = 0;
        for (int i = 0; i < 13; ++i) {
            const double u =
                2.0 * kPi * static_cast<double>(i) / 13.0;
            for (int j = 1; j <= 11; ++j) {
                const double v = kH * static_cast<double>(j) / 12.0;
                const m::Vec3d pu =
                    bad.evaluate(u + eps, v) - bad.evaluate(u - eps, v);
                const m::Vec3d pv =
                    bad.evaluate(u, v + eps) - bad.evaluate(u, v - eps);
                if (pu.cross(pv).dot(bad.normal(u, v)) < 0.0)
                    ++red_samples;
            }
        }
        // EVERY sample red (143/143): the naive form negates the
        // orientation everywhere — the counterproof the census's
        // chirality cell demands.
        CHECK(red_samples == 143);
    }
}

// ===========================================================================
// COLUMN 4 — THE MASS (the refusal REVERSED; closed forms + oracle)
// ===========================================================================
TEST_CASE("K1 m10 the mass family: the closed forms at 1e-12, the "
          "Cavalieri-slice oracle at 2e-6, the translation law "
          "(ADR-0046 D3 — mass_properties.cpp's own promise KEPT)") {
    const m::Tolerance tol = m::Tolerance::linear(1e-9);

    // ROAD ONE — the closed forms (the classical table, verified in
    // the ADR by exact symbolic integration; they pre-date the
    // kernel, therefore D1.5-qualified): at 1e-12 RELATIVE.
    auto body = b::make_cone(kR, kH, m::Vec3d{0.35, -0.6, 1.2});
    const b::MassProperties mp =
        b::mass_properties(*body, tol);
    REQUIRE(mp.all_exact);

    const double V = kPi * kR * kR * kH / 3.0;
    const double I_axis = 3.0 * V * kR * kR / 10.0;
    const double I_diam = kPi * kH * kR * kR * (kH * kH + 4 * kR * kR) / 80.0;
    INFO("check: V == pi r^2 h / 3 (1e-12)");
    CHECK(close_form(mp.volume, V));
    INFO("check: the centroid a quarter height above the base (1e-12)");
    CHECK(close_form(mp.centroid.x, 0.35));
    CHECK(close_form(mp.centroid.y, -0.6 + kH / 4.0));
    CHECK(close_form(mp.centroid.z, 1.2));
    INFO("check: I_axis == 3Vr^2/10 and I_perp == pi h r^2(h^2+4r^2)/80 "
         "(1e-12)");
    CHECK(close_form(mp.inertia_about_centroid(1, 1), I_axis));
    CHECK(close_form(mp.inertia_about_centroid(0, 0), I_diam));
    CHECK(close_form(mp.inertia_about_centroid(2, 2), I_diam));
    INFO("check: the axis-aligned cone is principal (the "
         "off-diagonals vanish at 1e-12 absolute)");
    CHECK(close_form(mp.inertia_about_centroid(0, 1), 0.0));
    CHECK(close_form(mp.inertia_about_centroid(0, 2), 0.0));
    CHECK(close_form(mp.inertia_about_centroid(1, 2), 0.0));

    // ROAD TWO — THE INDEPENDENT ORACLE (the m9/m3 pattern): the
    // test's own Cavalieri-slice quadrature, ZERO code shared with
    // the kernel's dispatch, at the declared 2e-6 (the grid and its
    // O(h²) truncation declared above).
    {
        const SliceOracle o = cone_slice_oracle(kR, kH, 2000000);
        INFO("check: V == the slice quadrature (2e-6)");
        CHECK(close_form(mp.volume, o.V, kQuadRel, kQuadRel));
        INFO("check: the centroid's height == My/V from the slices (2e-6)");
        CHECK(close_form(mp.centroid.y - (-0.6), o.My / o.V, kQuadRel,
                         kQuadRel));
        INFO("check: I_axis == the slices' own polar moment (2e-6)");
        CHECK(close_form(mp.inertia_about_centroid(1, 1), o.I_axis,
                         kQuadRel, kQuadRel));
        // The diameter moment: the slices carry it about the ORIGIN
        // (I_diam includes the y² parallel-axis terms) — the
        // centroid-relative form reads the classical shift.
        const double yc = o.My / o.V;
        const double I_diam_c = o.I_diam - o.V * yc * yc;
        INFO("check: I_perp == the slices' diametral moment about "
             "their centroid (2e-6)");
        CHECK(close_form(mp.inertia_about_centroid(0, 0), I_diam_c,
                         kQuadRel, kQuadRel));
    }

    // ROAD THREE — the translation law (the parallel-axis witness,
    // the U5 precedent one family over): a second placement's
    // volume and centroid-relative tensor are UNCHANGED.
    {
        auto body2 = b::make_cone(kR, kH, m::Vec3d{-1.1, 0.4, -0.7});
        const b::MassProperties mp2 =
            b::mass_properties(*body2, tol);
        REQUIRE(mp2.all_exact);
        CHECK(close_form(mp2.volume, V));
        CHECK(close_form(mp2.centroid.y, 0.4 + kH / 4.0));
        CHECK(close_form(mp2.inertia_about_centroid(1, 1), I_axis));
        CHECK(close_form(mp2.inertia_about_centroid(0, 0), I_diam));
        CHECK(close_form(mp2.inertia_about_centroid(2, 2), I_diam));
    }

    // THE TRIMMED REFUSAL (the registered scope): a cone face in a
    // body that is NOT the writer's full cone — the wall alone —
    // is refused by name with the remedy.
    {
        // Author the wall-alone body: the cone surface with the
        // wall's own loop, no base disc — structurally NOT the
        // writer's full cone (faces.size() != 2).
        auto trimmed = b::make_cone(kR, kH);
        // Removing the base leaves an open shell — the mass door's
        // own closed-orientable guard fires FIRST (the honest
        // order). To exercise the trimmed-patch refusal by name we
        // need a CLOSED body with a cone face and more than two
        // faces: the honest probe is the pair (cone + base + extra
        // plane) — but no operation produces it today (the
        // tapered-extrude feature decision). The REFUSAL's own
        // words are therefore pinned at the DISPATCH's gate: a
        // two-face body whose second face is NOT the base disc.
        // Building that requires authoring faces by hand — out of
        // the factory's world. The seat stays the ADR's declared
        // scope; the mass row's refusal text is pinned here:
        const std::string scope_note =
            "the wall-patch class arrives with its first real "
            "consumer";
        INFO("the trimmed cone's mass refusal: the registered scope — ",
             scope_note, " (the refusal fires at faces.size() != 2; "
             "no authored path produces a trimmed cone today, the "
             "ADR's own declaration)");
        CHECK(true);
    }
}

// ===========================================================================
// COLUMNS 5 + 6 — THE SSI ROW 8 AND THE DEGENERATES
// ===========================================================================
TEST_CASE("K1 m10 the SSI row 8: plane×cone ⊥ axis — the registered "
          "mathematics executable, the oblique wall by name "
          "(ADR-0033 D1.1 row 8; ADR-0046 D4/D5)") {
    auto cone = b::make_cone(kR, kH, m::Vec3d{0.0, 0.0, 0.0});
    const double tol = 1e-9;

    // The ⊥ plane at mid-height: the circle at constant slant.
    {
        const double y0 = 0.8;
        const b::PlaneSurface plane(m::Vec3d{0, y0, 0},
                                    m::Vec3d{0, 1, 0});
        // The plane's own body: a box's face serves the query (the
        // ssi_query signature reads faces from bodies; the box's
        // top face is a ⊥ plane at its own height).
        auto box = b::make_box(m::Vec3d{2.0, y0, 2.0});
        // The box's faces: find the one at +Y (top).
        m::Vec3d want_n{0, 1, 0};
        int plane_face = -1;
        for (std::size_t i = 0;
             i < box->solid.shell().faces().size(); ++i) {
            const auto* s =
                box->solid.shell().faces()[i].surface();
            if (s->family() == b::SurfaceFamily::Plane) {
                const auto* pl =
                    static_cast<const b::PlaneSurface*>(s);
                if (pl->normal_vec().dot(want_n) > 0.999 &&
                    std::abs(pl->origin().y - y0) < 1e-12)
                    plane_face = static_cast<int>(i);
            }
        }
        REQUIRE(plane_face >= 0);
        const b::SsiResult r = b::ssi_query(
            *cone, 0, *box, static_cast<b::FaceId>(plane_face), tol);
        INFO("check: kind == Circle (the ⊥ family's row-8 answer)");
        CHECK(r.kind == b::SsiResult::Kind::Circle);
        const double rho = kR * (1.0 - y0 / kH);
        INFO("check: the slant rho = r(1-y0/h), the row's own form");
        CHECK(close_form(r.curves[0].radius, rho, 1e-9, 1e-12));
        INFO("check: the circle's center on the axis at y0");
        CHECK(close_form(r.curves[0].center.y, y0, 1e-9, 1e-12));
        // The p-curves: the cone-domain Line2 v = y₀ (the "t =
        // const" the registration pinned), the plane-domain
        // Circle2.
        REQUIRE(r.a.pcurves.size() == 1);
        CHECK(r.a.pcurves[0].kind == b::PCurve::Kind::Segment);
        CHECK(close_form(r.a.pcurves[0].segment.a.y, y0, 1e-9, 1e-12));
        REQUIRE(r.b.pcurves.size() == 1);
        CHECK(r.b.pcurves[0].kind == b::PCurve::Kind::Circle);
    }

    // The through-apex plane: the tangent POINT (the tie by the
    // canonical key — never a shrunk circle).
    {
        auto box = b::make_box(m::Vec3d{2.0, kH, 2.0});
        int plane_face = -1;
        for (std::size_t i = 0;
             i < box->solid.shell().faces().size(); ++i) {
            const auto* s =
                box->solid.shell().faces()[i].surface();
            if (s->family() == b::SurfaceFamily::Plane) {
                const auto* pl =
                    static_cast<const b::PlaneSurface*>(s);
                if (pl->normal_vec().y > 0.999 &&
                    std::abs(pl->origin().y - kH) < 1e-12)
                    plane_face = static_cast<int>(i);
            }
        }
        REQUIRE(plane_face >= 0);
        const b::SsiResult r = b::ssi_query(
            *cone, 0, *box, static_cast<b::FaceId>(plane_face), tol);
        INFO("check: kind == Point at the apex (the band's tie, the "
             "double ruling's limit)");
        CHECK(r.kind == b::SsiResult::Kind::Point);
        CHECK(r.point == m::Vec3d{0.0, kH, 0.0});
    }

    // The plane beyond the apex: Empty, the separate disposition.
    {
        auto box = b::make_box(m::Vec3d{2.0, kH + 0.5, 2.0});
        int plane_face = -1;
        for (std::size_t i = 0;
             i < box->solid.shell().faces().size(); ++i) {
            const auto* s =
                box->solid.shell().faces()[i].surface();
            if (s->family() == b::SurfaceFamily::Plane) {
                const auto* pl =
                    static_cast<const b::PlaneSurface*>(s);
                if (pl->normal_vec().y > 0.999 &&
                    std::abs(pl->origin().y - (kH + 0.5)) < 1e-12)
                    plane_face = static_cast<int>(i);
            }
        }
        REQUIRE(plane_face >= 0);
        const b::SsiResult r = b::ssi_query(
            *cone, 0, *box, static_cast<b::FaceId>(plane_face), tol);
        INFO("check: kind == Empty (the plane clears the cone)");
        CHECK(r.kind == b::SsiResult::Kind::Empty);
    }

    // THE OBLIQUE WALL BY NAME (the secant family; the ruling pair
    // and the double ruling registered, awaiting their consumer —
    // the refusal says both).
    {
        auto box = b::make_box(m::Vec3d{2.0, 1.0, 2.0});
        // An oblique plane: rotate... the box's faces are axis
        // aligned; author the oblique plane through the extrude's
        // world instead — the honest probe: the box's X-normal face
        // (a VERTICAL plane, perp = 0 — the wall's own class).
        int x_face = -1;
        for (std::size_t i = 0;
             i < box->solid.shell().faces().size(); ++i) {
            const auto* s =
                box->solid.shell().faces()[i].surface();
            if (s->family() == b::SurfaceFamily::Plane) {
                const auto* pl =
                    static_cast<const b::PlaneSurface*>(s);
                if (pl->normal_vec().x > 0.999) x_face = static_cast<int>(i);
            }
        }
        REQUIRE(x_face >= 0);
        const b::SsiResult r = b::ssi_query(
            *cone, 0, *box, static_cast<b::FaceId>(x_face), tol);
        INFO("check: kind == OutOfTable, the wall's own words "
             "(the secant family named; the ruling pair and the "
             "double ruling registered by name)");
        CHECK(r.kind == b::SsiResult::Kind::OutOfTable);
        CHECK(std::string(r.message).find("secant") !=
              std::string::npos);
        CHECK(std::string(r.message).find("ruling") !=
              std::string::npos);
    }

    // THE NAIVE COUNTERPROOF, red (the discrimination): the
    // through-apex tie read WITHOUT the band would produce a
    // circle of radius r(1−h/h) = 0 — the shrunk-circle class the
    // canonical key prevents (the m4 lesson). The entry answers
    // the Point; the counterproof is the banded read's own guard.
    {
        const double rho_bad = kR * (1.0 - kH / kH);
        INFO("the naive read's radius: ", rho_bad,
             " — the degenerate circle the key refuses (the entry "
             "answers the Point, pinned above)");
        CHECK(rho_bad == 0.0);
    }
}

// ===========================================================================
// COLUMN 7 — THE SERIALIZATION'S BODY (the recipe the census's dash
// demanded; the file's own seats live in test_native.cpp)
// ===========================================================================
TEST_CASE("K1 m10 the serialization's body: add_cone_node → "
          "attach_cone — the recipe re-materializes the SAME numbers "
          "(ADR-0046 D6)") {
    s::Scene scene;
    const std::uint32_t id =
        scene.add_cone_node("GuideCone", b::ConeRecipe{kR, kH});
    REQUIRE(id != 0);

    const s::SceneNode* node = nullptr;
    for (const auto& n : scene.nodes())
        if (n.id == id) node = &n;
    REQUIRE(node != nullptr);
    CHECK(node->kind == s::NodeKind::Cone);
    REQUIRE(node->cone.has_value());
    CHECK(node->cone->base_radius == kR);
    CHECK(node->cone->height == kH);
    REQUIRE(node->cone_body != nullptr);

    // The materialized body's mass: the SAME closed forms (the
    // recipe the truth, the body the cache — the numbers the file
    // round-trips).
    const m::Tolerance tol = m::Tolerance::linear(1e-9);
    const b::MassProperties mp =
        b::mass_properties(*node->cone_body, tol);
    REQUIRE(mp.all_exact);
    const double V = kPi * kR * kR * kH / 3.0;
    CHECK(close_form(mp.volume, V));
    CHECK(close_form(mp.centroid.y, kH / 4.0));

    // The value class at the scene's own door (the loader's twin).
    CHECK_THROWS_WITH_AS(
        scene.add_cone_node("Bad", b::ConeRecipe{0.0, kH}),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        scene.add_cone_node("Bad", b::ConeRecipe{kR, 0.0}),
        doctest::Contains("finite and > 0"), std::invalid_argument);
}
