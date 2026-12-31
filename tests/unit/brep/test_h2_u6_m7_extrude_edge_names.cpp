// tests/unit/brep/test_h2_u6_m7_extrude_edge_names.cpp
//
// H2 unit 6, morso 7 — I NOMI DEGLI SPIGOLI DELL'ESTRUSIONE (ADR-0054):
// the contour chain's edges enter the vocabulary. Until this morso a
// prism born of a sketch's rectangle carried NO edge name: the Fillet
// dialog read "0 edge(s) named" on it — the walk's bottom/top curves
// and the verticals stood outside D1's v1 extrude vocabulary, and
// joint(i) — declared in naming.hpp since G2-u2 m3 — was stamped only
// by the subtract's crossed corner ("REGISTERED, not landed").
//
// THE TABLE (the numbering extrude.hpp froze in unit 3 — verified
// against the construction before a line was written; n = the
// contour's entity count, e_base the chain's first edge):
//
//   e_base + i       rimlo(i)   entity i's curve at z_lo — between
//                               cap(lo) and lat(i)
//   e_base + n + i   rimhi(i)   entity i's curve at z_hi — between
//                               cap(hi) and lat(i)
//   e_base + 2n + i  joint(i)   the vertical at entity i's END joint —
//                               between lat(i) and lat((i+1) % n)
//
// lo/hi follow cap(lo)/cap(hi) — the LOWER and the GREATER z — whatever
// the direction; multi-chain bodies prefix the chain group on the three
// chain-owned roles exactly as lat does ('c0:rimlo(i)').
//
// THE TOKENS: the grammar's token is [a-z][a-z0-9]* (naming.hpp) — the
// underscore is refused, so the roles read rimlo/rimhi (ADR-0054's own
// declaration). The rows are APPENDED after seam (0) and joint (1):
// their indices do not move.
//
// THE DISCRIMINATING FAMILIES, every claim its own test:
//   1. THE TWELVE NAMES — the rectangle prism: 12 non-empty, unique,
//      the table's strings by address; the role-table indices pinned.
//   2. THE ADJACENCY — every named edge really BETWEEN the two faces
//      the table names (read from the loops, never from the name).
//   3. THE DIRECTION — +1 and −1: lo at the lower z on both.
//   4. THE OPPOSITE SENSE — the same region walked CW (material on the
//      right): the same table, entity for entity.
//   5. THE ARC — a contour with an arc (the sector): 9 edges named.
//   6. THE HOLE — the rectangle with a circular hole: the twelve outer
//      edges under c0:, the hole's rims still EMPTY, c1:seam unchanged.
//   7. THE STABILITY — a dimension changed, rebuilt: the corresponding
//      edges keep their names; the resolver answers class 1 on each.
//   8. THE TAVOLA — extrude_descent's edge rows carry the same names
//      (the drift guard's own agreement, row by row).
//
// OUT OF SCOPE, pinned as such: the circle chains' rims (the solid
// disc's halves, the holes' closed rims) stay unnamed; the vertices
// stay unnamed (D4's queue).
#include <doctest/doctest.h>

#include "CAD_0/brep/analytic.hpp"
#include "CAD_0/brep/descent.hpp"
#include "CAD_0/brep/extrude.hpp"
#include "CAD_0/brep/naming.hpp"
#include "CAD_0/brep/query.hpp"
#include "CAD_0/brep/resolve.hpp"
#include "CAD_0/brep/topology.hpp"
#include "CAD_0/sdf/sketch_profile.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace {

namespace b = CAD_0::brep;
namespace n = CAD_0::brep::naming;
namespace s = CAD_0::sdf;
using CAD_0::geometry::FeatureId;
using CAD_0::geometry::ShapeId;
using Vec2f = CAD_0::math::Vec2f;

constexpr float kPi_f = 3.14159265358979323846f;

// The rectangle [-hx, hx] x [-hy, hy]. ccw = true walks it
// counter-clockwise with the material on the LEFT; ccw = false walks
// the SAME region clockwise with the material on the RIGHT — the
// opposite sense, entity for entity.
std::vector<s::SketchChain> rect_chains(float hx = 1.0f, float hy = 1.0f,
                                        bool ccw = true) {
    const Vec2f a{-hx, -hy}, bpt{hx, -hy}, c{hx, hy}, d{-hx, hy};
    if (ccw) {
        return {s::SketchChain{{
            s::sketch_segment(a, bpt, true),
            s::sketch_segment(bpt, c, true),
            s::sketch_segment(c, d, true),
            s::sketch_segment(d, a, true),
        }}};
    }
    return {s::SketchChain{{
        s::sketch_segment(a, d, false),
        s::sketch_segment(d, c, false),
        s::sketch_segment(c, bpt, false),
        s::sketch_segment(bpt, a, false),
    }}};
}

// The rectangle with a circular hole (the m3 TU's own ring recipe,
// parameterized): the outer is the sketch's chain 0 (c0), the hole
// chain 1 (c1).
std::vector<s::SketchChain> ring_chains() {
    return {rect_chains().front(),
            s::SketchChain{
                {s::sketch_circle({0.0f, 0.0f}, 0.2f, true)}}};
}

// The sector (unit 3's own recipe): radius out, the arc, radius home
// — n = 3, one arc among the entities.
std::vector<s::SketchChain> sector_chains() {
    const float a0 = -0.2f * kPi_f, a1 = 0.35f * kPi_f;
    const float r = 1.5f;
    const Vec2f c{0.0f, 0.0f};
    const Vec2f ps = c + Vec2f{r * std::cos(a0), r * std::sin(a0)};
    const Vec2f pe = c + Vec2f{r * std::cos(a1), r * std::sin(a1)};
    return {s::SketchChain{{
        s::sketch_segment(c, ps, true),
        s::sketch_arc(c, r, false, a0, a1 - a0),
        s::sketch_segment(pe, c, true),
    }}};
}

std::string edge_name(const b::BRepBody& body, b::EdgeId i) {
    return b::query_edge(body, i).name;
}

std::string face_name(const b::BRepBody& body, b::FaceId i) {
    return b::query_face(body, i).name;
}

// The names of the faces whose loops carry the edge — read from the
// TOPOLOGY (the loops' co-edges), never from the edge's own name.
std::vector<std::string> faces_of_edge(const b::BRepBody& body,
                                       b::EdgeId e) {
    std::vector<std::string> out;
    const auto& faces = body.solid.shell().faces();
    for (b::FaceId f = 0; f < faces.size(); ++f) {
        bool carries = false;
        for (const auto& loop : faces[f].loops()) {
            for (const auto& ce : loop.coedges())
                if (ce.edge() == e) carries = true;
            if (carries) break;
        }
        if (carries) out.push_back(face_name(body, f));
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::vector<std::string> sorted(std::vector<std::string> v) {
    std::sort(v.begin(), v.end());
    return v;
}

// The table's adjacency on a body whose FIRST chain is an n-entity
// contour at e_base 0: every edge between the two faces the table
// names. prefix = the chain-owned roles' render prefix ('ext#7:' or
// 'ext#7:c0:'); cap_prefix = the caps' ('ext#7:' in every body).
void check_adjacency(const b::BRepBody& body,
                     const std::string& prefix,
                     const std::string& cap_prefix, std::size_t n) {
    for (std::size_t i = 0; i < n; ++i) {
        const std::string k = std::to_string(i);
        const std::string kn = std::to_string((i + 1) % n);
        CAPTURE(i);
        CHECK(faces_of_edge(body, static_cast<b::EdgeId>(i)) ==
              sorted({cap_prefix + "cap(lo)", prefix + "lat(" + k + ")"}));
        CHECK(faces_of_edge(body, static_cast<b::EdgeId>(n + i)) ==
              sorted({cap_prefix + "cap(hi)", prefix + "lat(" + k + ")"}));
        CHECK(faces_of_edge(body, static_cast<b::EdgeId>(2 * n + i)) ==
              sorted({prefix + "lat(" + k + ")",
                      prefix + "lat(" + kn + ")"}));
    }
}

// The table's strings by address, on the same body layout.
void check_table(const b::BRepBody& body, const std::string& prefix,
                 std::size_t n) {
    std::set<std::string> unique;
    for (std::size_t i = 0; i < n; ++i) {
        const std::string k = std::to_string(i);
        CAPTURE(i);
        CHECK(edge_name(body, static_cast<b::EdgeId>(i)) ==
              prefix + "rimlo(" + k + ")");
        CHECK(edge_name(body, static_cast<b::EdgeId>(n + i)) ==
              prefix + "rimhi(" + k + ")");
        CHECK(edge_name(body, static_cast<b::EdgeId>(2 * n + i)) ==
              prefix + "joint(" + k + ")");
        unique.insert(edge_name(body, static_cast<b::EdgeId>(i)));
        unique.insert(edge_name(body, static_cast<b::EdgeId>(n + i)));
        unique.insert(edge_name(body, static_cast<b::EdgeId>(2 * n + i)));
    }
    CHECK(unique.size() == 3 * n);
}

double vertex_z(const b::BRepBody& body, b::VertexId v) {
    return body.vertices[static_cast<std::size_t>(v)].position().z;
}

double face_origin_z(const b::BRepBody& body, b::FaceId f) {
    const auto* plane =
        dynamic_cast<const b::PlaneSurface*>(body.solid.shell()
                                                 .faces()[f]
                                                 .surface());
    REQUIRE(plane != nullptr);
    return plane->origin().z;
}

// The cap faces' addresses by NAME (the caps are the region's own —
// feature-owned, no group in any body).
b::FaceId face_by_name(const b::BRepBody& body, const std::string& name) {
    for (b::FaceId f = 0; f < body.face_count(); ++f)
        if (face_name(body, f) == name) return f;
    FAIL("no face named " << name);
    return 0;
}

} // namespace

// ===========================================================================
// FAMILY 1 — THE TWELVE NAMES, string for string
// ===========================================================================

TEST_CASE("H2-U6-M7 the rectangle prism: twelve edges named — rimlo(i), "
          "rimhi(i), joint(i), the table by address") {
    const auto body = b::make_prism(rect_chains(), 1.0f, +1, FeatureId{7});
    REQUIRE(body->edge_count() == 12);
    check_table(*body, "ext#7:", 4);

    // Non-empty, unique, and the whole edge array covered — no
    // thirteenth name, no empty slot.
    std::set<std::string> names;
    for (b::EdgeId i = 0; i < body->edge_count(); ++i) {
        const std::string name = edge_name(*body, i);
        REQUIRE_FALSE(name.empty());
        CHECK(names.insert(name).second);
    }
    CHECK(names.size() == 12);

    // The structure beside the string: the path [role, i] under the
    // OFFICIAL table, depth 2 (single chain — no group).
    const b::EdgeInfo e = b::query_edge(*body, 5);  // rimhi(1)
    CHECK(e.name == "ext#7:rimhi(1)");
    REQUIRE(e.id.subshape.depth == 2);
    CHECK(e.id.subshape.path[0] == n::kExtRimHiRole);
    CHECK(e.id.subshape.path[1] == 1);
    CHECK(e.id.feature == FeatureId{7});

    // The indices, FROZEN: seam 0 and joint 1 do not move; the new
    // rows follow them. The vocabulary's frozen bijection.
    CHECK(n::kExtSeamRole == 0);
    CHECK(n::kExtJointRole == 1);
    CHECK(n::kExtRimLoRole == 2);
    CHECK(n::kExtRimHiRole == 3);
    CHECK(n::role_index_of(n::kExtEdgeRoles, "seam") == 0);
    CHECK(n::role_index_of(n::kExtEdgeRoles, "joint") == 1);
    CHECK(n::role_index_of(n::kExtEdgeRoles, "rimlo") == 2);
    CHECK(n::role_index_of(n::kExtEdgeRoles, "rimhi") == 3);
    CHECK(std::size(n::kExtEdgeRoles) == 4);

    // The faces' names did not move (the m3 TU's own strings).
    CHECK(face_name(*body, 0) == "ext#7:lat(0)");
    CHECK(face_name(*body, 3) == "ext#7:lat(3)");
    CHECK(face_name(*body, 4) == "ext#7:cap(lo)");
    CHECK(face_name(*body, 5) == "ext#7:cap(hi)");
}

// ===========================================================================
// FAMILY 2 — THE ADJACENCY: between the two faces the table names
// ===========================================================================

TEST_CASE("H2-U6-M7 adjacency: every named edge lies between the two "
          "faces of the table — read from the loops, not the name") {
    const auto body = b::make_prism(rect_chains(), 1.0f, +1, FeatureId{7});
    check_adjacency(*body, "ext#7:", "ext#7:", 4);
    // The hole's ring: the OUTER contour under its group prefix, the
    // caps without one.
    const auto ring = b::make_prism(ring_chains(), 1.5f, +1, FeatureId{5});
    check_adjacency(*ring, "ext#5:c0:", "ext#5:", 4);
}

// ===========================================================================
// FAMILY 3 — THE DIRECTION: lo and hi follow the caps, whatever it is
// ===========================================================================

TEST_CASE("H2-U6-M7 the direction +1 and -1: lo and hi follow cap(lo) and "
          "cap(hi) — the lower and the greater z on both") {
    for (const int direction : {+1, -1}) {
        CAPTURE(direction);
        const auto body =
            b::make_prism(rect_chains(), 2.5f, direction, FeatureId{7});
        REQUIRE(body->edge_count() == 12);
        check_table(*body, "ext#7:", 4);
        const b::FaceId lo = face_by_name(*body, "ext#7:cap(lo)");
        const b::FaceId hi = face_by_name(*body, "ext#7:cap(hi)");
        const double z_lo = face_origin_z(*body, lo);
        const double z_hi = face_origin_z(*body, hi);
        REQUIRE(z_lo < z_hi);
        // The span the slab convention declares: +1 → [0, d], −1 →
        // [−d, 0]; in BOTH cases cap(lo) is the lower lid.
        const double span_lo = direction < 0 ? -2.5 : 0.0;
        const double span_hi = direction < 0 ? 0.0 : 2.5;
        CHECK(z_lo == span_lo);
        CHECK(z_hi == span_hi);
        for (b::EdgeId i = 0; i < 4; ++i) {
            const b::EdgeInfo rimlo = b::query_edge(*body, i);
            const b::EdgeInfo rimhi = b::query_edge(*body, 4 + i);
            const b::EdgeInfo joint = b::query_edge(*body, 8 + i);
            CHECK(vertex_z(*body, rimlo.v0) == z_lo);
            CHECK(vertex_z(*body, rimlo.v1) == z_lo);
            CHECK(vertex_z(*body, rimhi.v0) == z_hi);
            CHECK(vertex_z(*body, rimhi.v1) == z_hi);
            // The joint runs from the lower lid to the greater one.
            const double jz0 = vertex_z(*body, joint.v0);
            const double jz1 = vertex_z(*body, joint.v1);
            const bool runs_lo_to_hi = jz0 == z_lo && jz1 == z_hi;
            const bool runs_hi_to_lo = jz0 == z_hi && jz1 == z_lo;
            CHECK((runs_lo_to_hi || runs_hi_to_lo));
        }
    }
}

// ===========================================================================
// FAMILY 4 — THE OPPOSITE SENSE: the same region walked the other way
// ===========================================================================

TEST_CASE("H2-U6-M7 the contour walked in the opposite sense (CW, the "
          "material on the right): the same table, entity for entity") {
    const float hx = 1.0f, hy = 1.0f;
    const auto body = b::make_prism(rect_chains(hx, hy, false), 1.0f, +1,
                                    FeatureId{7});
    REQUIRE(body->edge_count() == 12);
    check_table(*body, "ext#7:", 4);
    check_adjacency(*body, "ext#7:", "ext#7:", 4);

    // The joint(i) is ENTITY i's END joint whatever the sense: the CW
    // walk's entity i ends where the CCW walk's entity (i+1) % 4
    // does — d, c, b, a.
    const Vec2f ends[4] = {{-hx, hy}, {hx, hy}, {hx, -hy}, {-hx, -hy}};
    for (std::size_t i = 0; i < 4; ++i) {
        const b::EdgeInfo joint =
            b::query_edge(*body, static_cast<b::EdgeId>(8 + i));
        const auto& v = body->vertices[static_cast<std::size_t>(
            joint.v0)];
        CAPTURE(i);
        CHECK(v.position().x == ends[i].x);
        CHECK(v.position().y == ends[i].y);
    }
    // The rimlo(i) is entity i's own curve: the CW entity 0 runs up
    // the left side — its rim joins the two left corners.
    const b::EdgeInfo rimlo0 = b::query_edge(*body, 0);
    const auto& r0 = body->vertices[static_cast<std::size_t>(rimlo0.v0)];
    const auto& r1 = body->vertices[static_cast<std::size_t>(rimlo0.v1)];
    CHECK(r0.position().x == -hx);
    CHECK(r1.position().x == -hx);
    CHECK(r0.position().y != r1.position().y);
}

// ===========================================================================
// FAMILY 5 — THE ARC: a contour with an arc among its entities
// ===========================================================================

TEST_CASE("H2-U6-M7 a contour with an arc: the sector's nine edges named "
          "— the arc's own rimlo(1)/rimhi(1) beside its lat(1)") {
    const auto body = b::make_prism(sector_chains(), 1.0f, +1,
                                    FeatureId{7});
    REQUIRE(body->edge_count() == 9);
    check_table(*body, "ext#7:", 3);
    check_adjacency(*body, "ext#7:", "ext#7:", 3);
    // The arc's lateral is the cylinder; its two rims answer to it.
    CHECK(std::string(body->solid.shell().faces()[1].surface()->type_name())
          == "cylinder");
    CHECK(edge_name(*body, 1) == "ext#7:rimlo(1)");
    CHECK(edge_name(*body, 4) == "ext#7:rimhi(1)");
}

// ===========================================================================
// FAMILY 6 — THE HOLE: the outer's twelve under c0:, the hole's rims
// still empty, c1:seam unchanged
// ===========================================================================

TEST_CASE("H2-U6-M7 the rectangle with a circular hole: the twelve outer "
          "edges under c0:, the hole's rims still empty, c1:seam "
          "unchanged") {
    const auto ring = b::make_prism(ring_chains(), 1.5f, +1, FeatureId{5});
    REQUIRE(ring->edge_count() == 15);
    check_table(*ring, "ext#5:c0:", 4);
    check_adjacency(*ring, "ext#5:c0:", "ext#5:", 4);
    // The hole circle's three edges: the two closed rims stay
    // OUTSIDE the vocabulary (circle edges — out of scope, honestly
    // empty), the seam keeps the m3 TU's own string.
    CHECK(edge_name(*ring, 12).empty());
    CHECK(edge_name(*ring, 13).empty());
    CHECK(edge_name(*ring, 14) == "ext#5:c1:seam");
    // The face names did not move.
    CHECK(face_name(*ring, 0) == "ext#5:c0:lat(0)");
    CHECK(face_name(*ring, 4) == "ext#5:c1:lat(0)");
    CHECK(face_name(*ring, 5) == "ext#5:cap(lo)");
    CHECK(face_name(*ring, 6) == "ext#5:cap(hi)");
    // Uniqueness over the whole body: 12 + 1 names, no collision.
    std::set<std::string> names;
    for (b::EdgeId i = 0; i < ring->edge_count(); ++i) {
        const std::string name = edge_name(*ring, i);
        if (!name.empty()) CHECK(names.insert(name).second);
    }
    CHECK(names.size() == 13);

    // The solid circle alone: its rim halves stay empty, the seam at
    // its address — the m3 pins stand verbatim.
    const auto disc = b::make_prism(
        std::vector<s::SketchChain>{s::SketchChain{
            {s::sketch_circle({0.5f, 0.25f}, 1.25f, false)}}},
        3.0f, +1, FeatureId{3});
    for (b::EdgeId i = 0; i < 4; ++i) CHECK(edge_name(*disc, i).empty());
    CHECK(edge_name(*disc, 4) == "ext#3:seam");
}

// ===========================================================================
// FAMILY 7 — THE STABILITY: a dimension changed, the names kept
// ===========================================================================

TEST_CASE("H2-U6-M7 stability: a dimension changed and the body rebuilt "
          "— the corresponding edges keep their names; the resolver "
          "answers class 1 on each") {
    const auto before =
        b::make_prism(rect_chains(1.0f, 1.0f), 1.0f, +1, FeatureId{7});
    const auto after = b::make_prism(rect_chains(2.5f, 0.75f), 3.0f, +1,
                                     FeatureId{7});
    REQUIRE(before->edge_count() == after->edge_count());
    std::vector<ShapeId> references;
    std::vector<std::string> names;
    for (b::EdgeId i = 0; i < before->edge_count(); ++i) {
        CHECK(edge_name(*before, i) == edge_name(*after, i));
        CHECK(b::query_edge(*before, i).id.subshape ==
              b::query_edge(*after, i).id.subshape);
        references.push_back(b::query_edge(*before, i).id);
        names.push_back(edge_name(*before, i));
    }

    // THE RESOLVER on every one of the twelve: the old tavola, the
    // new generation, the no-shift declaration the parameter edit
    // emits — class 1, MATCH, every time, the render the reference's
    // own.
    const b::DescentTable tavola =
        b::extrude_descent(*before, rect_chains(1.0f, 1.0f),
                           FeatureId{7}, FeatureId{2});
    const b::Generation old_gen{before.get(), &tavola, &n::kExtNaming,
                                false};
    const b::Generation new_gen{after.get(), nullptr, &n::kExtNaming,
                                false};
    const b::EditContext edit_ctx{/*roots_no_shift=*/true, {}};
    for (std::size_t k = 0; k < references.size(); ++k) {
        const b::Resolution r =
            b::resolve(references[k], old_gen, new_gen, edit_ctx);
        CHECK(r.kind == b::Resolution::Kind::Resolved);
        CHECK(r.resolved.name == names[k]);
    }
}

// ===========================================================================
// FAMILY 8 — THE TAVOLA: the descent's edge rows carry the names
// ===========================================================================

TEST_CASE("H2-U6-M7 the tavola: extrude_descent's twelve edge rows carry "
          "the body's names, the drift guard green") {
    const auto chains = rect_chains();
    const auto body = b::make_prism(chains, 1.0f, +1, FeatureId{7});
    const b::DescentTable t =
        b::extrude_descent(*body, chains, FeatureId{7}, FeatureId{2});
    REQUIRE(t.rows.size() == 8 + 12 + 6);
    std::size_t named_edges = 0;
    for (const auto& row : t.rows) {
        if (row.entity != b::EntityKind::Edge) continue;
        REQUIRE(row.address < body->edge_count());
        CHECK(row.name == edge_name(*body, static_cast<b::EdgeId>(
                                               row.address)));
        if (!row.name.empty()) ++named_edges;
        // Each curve and joint is born of ITS OWN entity — the
        // genealogy the lat(i) row already carried.
        REQUIRE(row.from.size() == 1);
        const std::size_t i = row.address % 4;
        CHECK(row.from[0].entity == i);
    }
    CHECK(named_edges == 12);
    std::string why;
    CHECK(b::descent_closed(*body, t, &why));
    CHECK(b::extrude_froms_resolve(t, chains, &why));
}
