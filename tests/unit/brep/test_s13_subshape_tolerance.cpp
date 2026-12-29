// tests/unit/brep/test_s13_subshape_tolerance.cpp
//
// S13 — PER-SUBSHAPE TOLERANCES (the frame's step 5, item b). Vertex,
// Edge and Face carry their own acceptance band (topology.hpp), the band
// of a pair is the MAX of the two, and the S10 fit reads the pair's band:
// the default (1e-7 mm) keeps every number the suite pins, a face
// declaring 1e-3 mm converges in strictly fewer controls.
//
//   A4  the field on all three classes, the default pinned at 1e-7 mm;
//   A5  the invariance under the default: F1 answers 515 controls and
//       the S10 epsilon, untouched and with the default declared;
//   A6  the live consumer: a face at 1e-3 mm, fewer controls, ε ≤ 1e-3;
//   A7  the constants are defaults only — pinned on the source text.
//
// The S11 baseline (12/4956/181/4764/11/192) is the harness TU's own
// check: it presents the corpus through these same classes, and under
// the default every face reads the band it always decided with.

#include <doctest/doctest.h>

#include "CAD_0/brep/analytic.hpp"
#include "CAD_0/brep/factory.hpp"
#include "CAD_0/brep/ssi.hpp"
#include "CAD_0/brep/topology.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

namespace b = CAD_0::brep;
using b::Face;
using b::SsiResult;
using CAD_0::math::Vec3d;

constexpr double kDefault = b::kDefaultSubshapeTolerance;
static_assert(kDefault == 1e-7, "the default is the S10 section band (A4)");

// The record-body mold (the S10 TU's own one_face_body).
std::unique_ptr<b::BRepBody> one_face_body(std::shared_ptr<b::SurfaceGeometry> surf) {
    auto body = std::make_unique<b::BRepBody>();
    auto& shell = body->solid.shell_mut();
    shell.set_closed(false);  // a record, not a solid — the query is
                              // surface-level on these families
    Face face(std::move(surf));
    face.set_id(0);
    shell.add_face(std::move(face));
    body->vertices.emplace_back(Vec3d{0, 0, 0});
    body->vertices.back().set_id(0);
    body->edges.emplace_back(b::Edge{0, 0});
    body->edges.back().set_id(0);
    b::link_radial_edges(*body);
    return body;
}

// F1 of S10 (test_s10_oblique.cpp): n = normalize(1, 0.35, 0.2), p0 =
// origin, R = 50 mm, the cylinder at (100, 0, -50), the axis-Y placement.
struct F1 {
    Vec3d n{Vec3d{1.0, 0.35, 0.2}.normalized()};
    Vec3d p0{0.0, 0.0, 0.0};
    double R{50.0};
    Vec3d cyl_origin{100.0, 0.0, -50.0};
};

std::unique_ptr<b::BRepBody> f1_plane() {
    const F1 f;
    return one_face_body(std::make_shared<b::PlaneSurface>(f.p0, f.n));
}

std::unique_ptr<b::BRepBody> f1_cylinder() {
    const F1 f;
    return one_face_body(std::make_shared<b::CylinderSurface>(f.R, 400.0, f.cyl_origin));
}

struct Oblique {
    b::SsiResult::Kind kind{};
    std::size_t controls{0};
    std::size_t cyl_pcurve{0};
    std::size_t plane_pcurve{0};
    double eps{0.0};
    std::string message;
};

Oblique ask(const b::BRepBody& plane, const b::BRepBody& cyl) {
    const SsiResult r = b::ssi_query(plane, 0, cyl, 0, 1e-6);
    Oblique o;
    o.kind = r.kind;
    o.message = r.message;
    if (r.kind == SsiResult::Kind::Spline) {
        REQUIRE(r.curves.size() == 1);
        o.controls = static_cast<std::size_t>(r.curves[0].spline.control_count());
        o.eps = r.curves[0].declared_error;
        REQUIRE(r.a.spline_pcurves.size() == 1);
        REQUIRE(r.b.spline_pcurves.size() == 1);
        o.plane_pcurve = static_cast<std::size_t>(r.a.spline_pcurves[0].control_count());
        o.cyl_pcurve = static_cast<std::size_t>(r.b.spline_pcurves[0].control_count());
    }
    return o;
}

void print(const char* label, const Oblique& o) {
    std::printf("  S13 %s: kind %d, controls %zu (p-curves %zu + %zu), epsilon %.3e mm\n",
                label, static_cast<int>(o.kind), o.controls, o.plane_pcurve, o.cyl_pcurve, o.eps);
}

// plane × sphere at the distance d from the center: the tangency band's
// own entry (Empty beyond R + tol, Point within).
std::unique_ptr<b::BRepBody> plane_at(const Vec3d& origin) {
    return one_face_body(std::make_shared<b::PlaneSurface>(origin, Vec3d{0.0, 1.0, 0.0}));
}

std::unique_ptr<b::BRepBody> sphere_at(const Vec3d& center, double R) {
    return one_face_body(std::make_shared<b::SphereSurface>(R, center));
}

std::string read_file(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

} // namespace

TEST_CASE("S13 A4: Face, Edge and Vertex carry a tolerance, 1e-7 mm by default, settable, validated") {
    Face face;
    b::Edge edge;
    b::Vertex vertex;
    CHECK(face.tolerance() == kDefault);
    CHECK(edge.tolerance() == kDefault);
    CHECK(vertex.tolerance() == kDefault);

    // A factory body: every subshape reads the default.
    auto box = b::make_box({1.0, 1.0, 1.0});
    REQUIRE(box->vertices.size() == 8);
    REQUIRE(box->edges.size() == 12);
    REQUIRE(box->face_count() == 6);
    for (const b::Vertex& v : box->vertices) CHECK(v.tolerance() == kDefault);
    for (const b::Edge& e : box->edges) CHECK(e.tolerance() == kDefault);
    for (const Face& f : box->solid.shell().faces()) CHECK(f.tolerance() == kDefault);

    // Set and get: the declared band, exactly.
    face.set_tolerance(1e-3);
    edge.set_tolerance(1e-5);
    vertex.set_tolerance(1e-4);
    CHECK(face.tolerance() == 1e-3);
    CHECK(edge.tolerance() == 1e-5);
    CHECK(vertex.tolerance() == 1e-4);

    // The validation, loud: zero, negative, NaN and infinite are no band.
    const double bad[] = {0.0, -1e-3, std::numeric_limits<double>::quiet_NaN(),
                          std::numeric_limits<double>::infinity()};
    for (const double t : bad) {
        CHECK_THROWS_AS(face.set_tolerance(t), std::invalid_argument);
        CHECK_THROWS_AS(edge.set_tolerance(t), std::invalid_argument);
        CHECK_THROWS_AS(vertex.set_tolerance(t), std::invalid_argument);
    }
    // The refused call leaves the declared band untouched.
    CHECK(face.tolerance() == 1e-3);
    CHECK(edge.tolerance() == 1e-5);
    CHECK(vertex.tolerance() == 1e-4);
    // The message names the entity and the remedy.
    try {
        (void)face.set_tolerance(0.0);
        FAIL("a zero band was accepted");
    } catch (const std::invalid_argument& e) {
        CHECK(std::string(e.what()).find("Face::set_tolerance") != std::string::npos);
        CHECK(std::string(e.what()).find("Remedy") != std::string::npos);
    }
}

TEST_CASE("S13: the band of a pair is the max of the two tolerances - the looser declaration wins") {
    Face loose, tight, plain;
    b::Edge edge;
    b::Vertex vertex;
    loose.set_tolerance(1e-3);
    tight.set_tolerance(1e-9);
    edge.set_tolerance(1e-5);
    vertex.set_tolerance(1e-4);

    CHECK(b::effective_tolerance(loose, plain) == 1e-3);
    CHECK(b::effective_tolerance(plain, loose) == 1e-3);
    CHECK(b::effective_tolerance(plain, plain) == kDefault);
    // A tighter declaration never narrows the default: the max is the rule.
    CHECK(b::effective_tolerance(tight, plain) == kDefault);
    CHECK(b::effective_tolerance(tight, loose) == 1e-3);
    // Across kinds: the rule is the subshape's, not the class's.
    CHECK(b::effective_tolerance(edge, plain) == 1e-5);
    CHECK(b::effective_tolerance(vertex, loose) == 1e-3);
    CHECK(b::effective_tolerance(vertex, edge) == 1e-4);
}

TEST_CASE("S13: clone_body carries each subshape's tolerance verbatim") {
    auto box = b::make_box({1.0, 1.0, 1.0});
    box->vertices[2].set_tolerance(1e-4);
    box->edges[1].set_tolerance(1e-5);
    auto& faces = box->solid.shell_mut().faces_mut();
    faces[0].set_tolerance(1e-3);

    auto clone = b::clone_body(*box);
    CHECK(clone->vertices[2].tolerance() == 1e-4);
    CHECK(clone->edges[1].tolerance() == 1e-5);
    CHECK(clone->solid.shell().faces()[0].tolerance() == 1e-3);
    // And nothing else moved.
    CHECK(clone->vertices[0].tolerance() == kDefault);
    CHECK(clone->edges[0].tolerance() == kDefault);
    CHECK(clone->solid.shell().faces()[1].tolerance() == kDefault);
}

TEST_CASE("S13 A5/A6: the consumer - F1 at the default answers S10's 515 controls; a face at 1e-3 mm converges in fewer") {
    const Oblique d = ask(*f1_plane(), *f1_cylinder());
    print("F1 default", d);
    REQUIRE(d.kind == SsiResult::Kind::Spline);
    // A5 — the numbers S10 pinned, untouched: 515 controls, ε 9.097e-09 mm.
    CHECK(d.controls == 515);
    CHECK(d.eps <= 1e-7);
    CHECK(d.eps > 9.09e-9);
    CHECK(d.eps < 9.10e-9);

    // A5 — the default DECLARED is the default: byte for byte the same answer.
    {
        auto plane = f1_plane();
        auto cyl = f1_cylinder();
        plane->solid.shell_mut().faces_mut()[0].set_tolerance(kDefault);
        cyl->solid.shell_mut().faces_mut()[0].set_tolerance(kDefault);
        const Oblique declared = ask(*plane, *cyl);
        CHECK(declared.controls == d.controls);
        CHECK(declared.plane_pcurve == d.plane_pcurve);
        CHECK(declared.cyl_pcurve == d.cyl_pcurve);
        CHECK(declared.eps == d.eps);
    }

    // A6 — one face declares 1e-3 mm: strictly fewer controls, ε ≤ 1e-3 mm.
    {
        auto plane = f1_plane();
        auto cyl = f1_cylinder();
        cyl->solid.shell_mut().faces_mut()[0].set_tolerance(1e-3);
        const Oblique loose = ask(*plane, *cyl);
        print("F1 cylinder face at 1e-3 mm", loose);
        REQUIRE(loose.kind == SsiResult::Kind::Spline);
        CHECK(loose.controls < 515);
        CHECK(loose.controls < d.controls);
        CHECK(loose.eps <= 1e-3);
        CHECK(loose.plane_pcurve < d.plane_pcurve);
        CHECK(loose.cyl_pcurve < d.cyl_pcurve);
        // The answer names the band it was fitted at.
        CHECK(loose.message.find("the pair's band 0.001000 mm") != std::string::npos);
    }

    // A6 — the other face declares: the same pair, the same band, the same answer.
    {
        auto plane = f1_plane();
        auto cyl = f1_cylinder();
        plane->solid.shell_mut().faces_mut()[0].set_tolerance(1e-3);
        const Oblique loose = ask(*plane, *cyl);
        print("F1 plane face at 1e-3 mm", loose);
        REQUIRE(loose.kind == SsiResult::Kind::Spline);
        CHECK(loose.controls < 515);
        CHECK(loose.eps <= 1e-3);
        // Operand order swapped: the answer is a function of the pair.
        const Oblique swapped = ask(*cyl, *plane);
        CHECK(swapped.controls == loose.controls);
        CHECK(swapped.eps == loose.eps);
        CHECK(swapped.plane_pcurve == loose.plane_pcurve);
        CHECK(swapped.cyl_pcurve == loose.cyl_pcurve);
    }

    // A5 — the untouched bodies still answer the default: no state leaked.
    const Oblique again = ask(*f1_plane(), *f1_cylinder());
    CHECK(again.controls == 515);
    CHECK(again.eps == d.eps);
}

TEST_CASE("S13: the wall's decisions read the pair's band - a face at 1e-3 mm decides the tangency at 1e-3") {
    const double R = 2.0;
    const Vec3d center{0.0, 0.0, 0.0};
    // d = R + 5e-4: outside the historical 1e-6 band, inside a declared 1e-3.
    const Vec3d origin{0.0, R + 5e-4, 0.0};

    // The default: the caller's 1e-6 decides — separate.
    {
        auto plane = plane_at(origin);
        auto sphere = sphere_at(center, R);
        const SsiResult r = b::ssi_query(*plane, 0, *sphere, 0, 1e-6);
        CHECK(r.kind == SsiResult::Kind::Empty);
    }
    // One face at 1e-3 mm: the pair's band floors the decision — the tangency.
    {
        auto plane = plane_at(origin);
        auto sphere = sphere_at(center, R);
        sphere->solid.shell_mut().faces_mut()[0].set_tolerance(1e-3);
        const SsiResult r = b::ssi_query(*plane, 0, *sphere, 0, 1e-6);
        std::printf("  S13 plane x sphere at R + 5e-4 with a face at 1e-3 mm: kind %d\n",
                    static_cast<int>(r.kind));
        CHECK(r.kind == SsiResult::Kind::Point);
    }
    // A5 — inside the historical band the default and the declared floor agree.
    {
        auto plane = plane_at(Vec3d{0.0, R + 5e-7, 0.0});
        auto sphere = sphere_at(center, R);
        const SsiResult plain = b::ssi_query(*plane, 0, *sphere, 0, 1e-6);
        sphere->solid.shell_mut().faces_mut()[0].set_tolerance(1e-7);
        const SsiResult declared = b::ssi_query(*plane, 0, *sphere, 0, 1e-6);
        REQUIRE(plain.kind == SsiResult::Kind::Point);
        CHECK(declared.kind == plain.kind);
        CHECK(declared.point.x == plain.point.x);
        CHECK(declared.point.y == plain.point.y);
        CHECK(declared.point.z == plain.point.z);
    }
}

TEST_CASE("S13 A7: the constants are defaults only - no hardcoded band in the decision path") {
    const std::filesystem::path ssi = std::filesystem::path(CAD_0_SOURCE_DIR) / "core" / "brep" / "src" / "ssi.cpp";
    const std::string text = read_file(ssi);

    // The code without its comments, one statement at a time.
    std::string code;
    {
        std::istringstream lines(text);
        std::string line;
        while (std::getline(lines, line)) code += line.substr(0, line.find("//")) + '\n';
    }
    std::size_t fits = 0;
    for (std::size_t at = code.find("fit_periodic"); at != std::string::npos;
         at = code.find("fit_periodic", at + 1)) {
        const std::size_t end = code.find(");", at);
        REQUIRE(end != std::string::npos);
        const std::string call = code.substr(at, end - at);
        ++fits;
        // Every fit reads the pair's band, never the constant.
        CHECK_MESSAGE(call.find("band") != std::string::npos, "a fit without the pair's band: ", call);
        CHECK_MESSAGE(call.find("kSectionTol") == std::string::npos, "a fit hardcoded at kSectionTol: ", call);
    }
    CHECK(fits == 3);
    // The constant appears only as the default: never as a Tolerance::linear(...) target.
    for (std::size_t at = code.find("Tolerance::linear(kSectionTol"); at != std::string::npos;
         at = code.find("Tolerance::linear(kSectionTol", at + 1))
        FAIL("kSectionTol used as a band at offset ", at);
    CHECK(text.find("kSectionTol = kDefaultSubshapeTolerance") != std::string::npos);
}
