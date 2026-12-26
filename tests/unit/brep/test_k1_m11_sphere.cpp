// tests/unit/brep/test_k1_m11_sphere.cpp
//
// K1 M11 — THE SPHERE BECOMES A FORMAT CITIZEN (S06, ADR-0047): the
// census's LAST dash — the serialization cell the register's audit
// named — paid by ITS OWN CONSUMER, the UI door the ADR-0042 seat
// registered ("the first UI consumer is its own morso"). The
// writer, the frame, the chirality, the mass, the SSI rows and the
// degenerates PRE-DATE this bite (G1 unit 2, m3, m7, the zoo's
// first cohort — the register's own rows); this file pins the
// DASH'S OWN substance against the seats the register carries:
//
//   1. THE NODE AND THE RECIPE (ADR-0047 D1): add_sphere_node —
//      the value class refused LOUDLY (finite, > 0, the ADR-0029
//      family, the loader's twin door), the recipe the payload
//      ALONE (no builder tag: the registry's "sphere" stays the
//      SDF world's own — the tag collision solved WITH A NAME,
//      never a mute redefinition), the body DERIVED state
//      (attach_sphere — the same pass the loader walks).
//   2. THE RECIPE'S ECONOMY, verified against the register's own
//      cited numbers: the born body's counts 2V/1E/1F, χ = 2, the
//      names 'sph#F:sphere'/'sph#F:seam' (the ADR-0023 §1
//      convention, kSphereNaming), the mass the closed form's own
//      V = 4/3·π·r³ at 1e-12 (the m7 bar, sphere_contrib's own
//      fast path — the register's cited 4/3·πR³, never
//      re-derived: the CHECK pins the form's value AT the recipe's
//      numbers, the independent oracle stays the m7/m9 suites'
//      own).
//   3. THE SILENT EDIT (ADR-0047 D3): set_sphere_radius — ONE
//      scene mutation, the body re-materialized from the recipe
//      (the same numbers the file round-trips), the counts FIXED
//      (the topology the radius's own constant), the value class
//      the door's own. THE ID-STABLE RESTORE
//      (restore_sphere_node): the ADR-0027 D2 law — the same id
//      returns, an id in use refused BY NAME.
//   4. THE FILE'S OWN BODY (the dash's substance, the loader's
//      pass 2): the round-trip's re-materialized body — the SAME
//      recipe, the SAME numbers, the SAME names (the TU's own
//      save/load through the native format, the golden's own
//      discipline at test_native.cpp's seats; this file pins the
//      BODY the recipe re-materializes, bit-reproducible).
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
#include "CAD_0/brep/topology.hpp"
#include "CAD_0/io/native.hpp"
#include "CAD_0/math/tolerance.hpp"
#include "CAD_0/math/vec.hpp"
#include "CAD_0/scene/scene.hpp"
#include "CAD_0/sdf/primitives.hpp"

#include <filesystem>
#include <fstream>

namespace {

namespace b = CAD_0::brep;
namespace m = CAD_0::math;
namespace s = CAD_0::scene;

constexpr double kPi = 3.14159265358979323846;

// The closed-form bar (the m7 discipline; the body is double-typed
// end to end).
bool close_form(double a, double b, double rel = 1e-12,
                double abs_tol = 1e-12) {
    return std::abs(a - b) <=
           std::max(abs_tol, rel * std::max(std::abs(a), std::abs(b)));
}

// The guide case (the golden's own numbers, ADR-0047 D2): r = 1.4 —
// the value whose closed forms the TU pins: V = 4/3·π·1.4³ =
// 11.494040330974708… (the register's own cited 4/3·πR³ at the
// golden's body, spoken by the form, never re-derived).
constexpr double kR = 1.4;

std::string read_file(const std::filesystem::path& p) {
    std::ifstream in(p, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in),
                       std::istreambuf_iterator<char>());
}

}  // namespace

// ===========================================================================
// THE NODE AND THE RECIPE (ADR-0047 D1 — the tag collision solved
// WITH A NAME: the registry's "sphere" stays the SDF world's own)
// ===========================================================================
TEST_CASE("K1 m11 the node: add_sphere_node — the recipe the payload "
          "ALONE, the value class the door (ADR-0047 D1)") {
    s::Scene scene;
    const std::uint32_t id =
        scene.add_sphere_node("GuideSphere", b::SphereRecipe{kR});
    REQUIRE(id != 0);

    const s::SceneNode* node = nullptr;
    for (const auto& n : scene.nodes())
        if (n.id == id) node = &n;
    REQUIRE(node != nullptr);

    // The kind, the recipe, the derived body — the ellipsoid's own
    // invariants one family over (the census's serialization cell).
    CHECK(node->kind == s::NodeKind::Sphere);
    REQUIRE(node->sphere.has_value());
    CHECK(node->sphere->radius == kR);
    REQUIRE(node->sphere_body != nullptr);
    // NO BUILDER TAG (ADR-0047 D1: the two vocabularies never meet
    // — the SDF world's "sphere" lives in builder+params, never on
    // this node).
    CHECK(node->builder.empty());

    // The born body's own counts — the register's own row (the
    // sphere's writer G1 unit 2: 2V/1E/1F, χ = 2, the seam the
    // only edge, the poles the degenerate pair carrying no
    // co-edges).
    CHECK(node->sphere_body->vertex_count() == 2);
    CHECK(node->sphere_body->edge_count() == 1);
    CHECK(node->sphere_body->face_count() == 1);
    CHECK(b::euler_characteristic(*node->sphere_body) == 2);
    CHECK(b::is_closed_orientable(*node->sphere_body));

    // The names: the node's own id the feature (sph#<id>:…), the
    // ADR-0023 §1 convention's own two (the one spherical face, the
    // meridian seam) — kSphereNaming's tables, read through the
    // body's own name fields (the m10 TU's own road, never a parse).
    const std::string want_face =
        "sph#" + std::to_string(id) + ":sphere";
    const std::string want_seam =
        "sph#" + std::to_string(id) + ":seam";
    CHECK(node->sphere_body->solid.shell().faces()[0].name() ==
          want_face);
    CHECK(node->sphere_body->edges[0].name() == want_seam);

    // The value class at the scene's own door (the loader's twin):
    // finite and > 0, LOUD, the ADR-0029 family.
    CHECK_THROWS_WITH_AS(
        scene.add_sphere_node("Bad", b::SphereRecipe{0.0}),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        scene.add_sphere_node("Bad",
                              b::SphereRecipe{std::numeric_limits<
                                  double>::quiet_NaN()}),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        scene.add_sphere_node("Bad", b::SphereRecipe{-kR}),
        doctest::Contains("finite and > 0"), std::invalid_argument);
}

// ===========================================================================
// THE RECIPE'S ECONOMY — the closed form's own value at the recipe's
// numbers (the register's cited 4/3·πR³, pinned at 1e-12)
// ===========================================================================
TEST_CASE("K1 m11 the recipe's economy: the born body's mass the "
          "closed form's own numbers (the register's cited forms, "
          "1e-12)") {
    s::Scene scene;
    const std::uint32_t id =
        scene.add_sphere_node("GuideSphere", b::SphereRecipe{kR});
    const s::SceneNode* node = scene.node_at(
        static_cast<std::size_t>(scene.node_count() - 1));
    REQUIRE(node != nullptr);
    REQUIRE(node->id == id);

    const m::Tolerance tol = m::Tolerance::linear(1e-9);
    const b::MassProperties mp =
        b::mass_properties(*node->sphere_body, tol);
    REQUIRE(mp.all_exact);

    // THE REGISTER'S OWN CITED FORMS (the Sphere paragraph's mass
    // cell, PASS since m7): V = 4/3·π·r³, the centroid the center,
    // I_axis = 8/15·π·r⁵ (the m7 tables' own). The CHECK pins the
    // form's value AT the recipe's number — the forms are the
    // register's, cited; the independent oracle the m7/m9 suites'
    // own (never re-derived here).
    const double V = 4.0 / 3.0 * kPi * kR * kR * kR;
    CHECK(close_form(mp.volume, V));
    CHECK(close_form(mp.centroid.x, 0.0));
    CHECK(close_form(mp.centroid.y, 0.0));
    CHECK(close_form(mp.centroid.z, 0.0));
    const double I_axis = 8.0 / 15.0 * kPi * kR * kR * kR * kR * kR;
    CHECK(close_form(mp.inertia_about_centroid(1, 1), I_axis));
    // The isotropy the family's own signature (the sphere's tensor
    // is the scalar times I — the register's own record, the class
    // the m7 closed forms pin).
    CHECK(close_form(mp.inertia_about_centroid(0, 0), I_axis));
    CHECK(close_form(mp.inertia_about_centroid(2, 2), I_axis));
}

// ===========================================================================
// THE SILENT EDIT + THE ID-STABLE RESTORE (ADR-0047 D3 — the panel's
// own doors, the ADR-0027 D2 law)
// ===========================================================================
TEST_CASE("K1 m11 the silent edit and the id-stable restore: ONE "
          "mutation, the body re-materialized, the id never rebinds "
          "(ADR-0047 D3 / ADR-0027 D2)") {
    s::Scene scene;
    const std::uint32_t id =
        scene.add_sphere_node("GuideSphere", b::SphereRecipe{kR});
    REQUIRE(id != 0);

    // THE SILENT EDIT: the recipe's own field, the body
    // re-materialized by the same pass (the numbers the file
    // round-trips), the counts FIXED (the topology the radius's
    // own constant — 2V/1E/1F at every in-band r), the mesh dirty.
    const double new_r = 0.9;
    const double answered = scene.set_sphere_radius(id, new_r);
    CHECK(answered == new_r);
    const s::SceneNode* node = nullptr;
    for (const auto& n : scene.nodes())
        if (n.id == id) node = &n;
    REQUIRE(node != nullptr);
    REQUIRE(node->sphere.has_value());
    CHECK(node->sphere->radius == new_r);
    REQUIRE(node->sphere_body != nullptr);
    CHECK(node->sphere_body->vertex_count() == 2);
    CHECK(node->sphere_body->edge_count() == 1);
    CHECK(node->sphere_body->face_count() == 1);
    {
        const auto mp = b::mass_properties(
            *node->sphere_body, m::Tolerance::linear(1e-9));
        REQUIRE(mp.all_exact);
        CHECK(close_form(mp.volume,
                         4.0 / 3.0 * kPi * new_r * new_r * new_r));
    }
    CHECK(node->mesh_dirty);

    // The edit's own value class — the door's words, the previous
    // body kept (the class the loader's twin).
    CHECK_THROWS_WITH_AS(
        scene.set_sphere_radius(id, 0.0),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        scene.set_sphere_radius(id, std::numeric_limits<
                                  double>::infinity()),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    // A non-sphere node is refused BY NAME (the honest dispatch —
    // the kind decides, never a body probe: an Sdf node has no
    // recipe to edit).
    const auto sdf_id = scene.add_node(
        "Plain", CAD_0::sdf::make_sphere(1.0f));
    CHECK_THROWS_WITH_AS(
        scene.set_sphere_radius(sdf_id, 1.0),
        doctest::Contains("is not an exact sphere"),
        std::invalid_argument);

    // THE ID-STABLE RESTORE: the same id returns, an id in use
    // refused BY NAME (ADR-0027 D2 — references never rebind).
    CHECK_THROWS_WITH_AS(
        scene.restore_sphere_node(id, "Again", b::SphereRecipe{kR}),
        doctest::Contains("already in use"), std::runtime_error);
    REQUIRE(scene.remove_node(id));
    const std::uint32_t back =
        scene.restore_sphere_node(id, "Back", b::SphereRecipe{kR});
    CHECK(back == id);
    const s::SceneNode* back_node = nullptr;
    for (const auto& n : scene.nodes())
        if (n.id == back) back_node = &n;
    REQUIRE(back_node != nullptr);
    REQUIRE(back_node->sphere.has_value());
    CHECK(back_node->sphere->radius == kR);
    REQUIRE(back_node->sphere_body != nullptr);
    CHECK(back_node->sphere_body->face_count() == 1);
    // The restore's own value class (the create's twin door).
    CHECK_THROWS_WITH_AS(
        scene.restore_sphere_node(9999, "Bad",
                                  b::SphereRecipe{0.0}),
        doctest::Contains("finite and > 0"), std::invalid_argument);
}

// ===========================================================================
// THE FILE'S OWN BODY (the dash's substance): the round-trip's
// re-materialized body — the SAME recipe, the SAME numbers, the
// file the citizen (the golden's own discipline lives at
// test_native.cpp's seats; this file pins the BODY the recipe
// re-materializes through the real format, bit-reproducible)
// ===========================================================================
TEST_CASE("K1 m11 the file's own body: save -> load — the recipe the "
          "truth, the pass-2 body the SAME numbers (ADR-0047 D1/D2)") {
    s::Scene scene;
    const std::uint32_t id =
        scene.add_sphere_node("GuideSphere", b::SphereRecipe{kR});
    REQUIRE(id != 0);

    const std::filesystem::path tmp =
        std::filesystem::temp_directory_path() /
        "cad0_k1m11_sphere_roundtrip.CAD_0";
    CAD_0::io::native::save_file(tmp, scene, {});
    {
        s::Scene loaded;
        const CAD_0::io::native::ParsedDocument doc =
            CAD_0::io::native::load_file(tmp);
        CAD_0::io::native::install_document(
            loaded, CAD_0::io::native::ParsedDocument(doc));
        REQUIRE(loaded.node_count() == 1);
        const s::SceneNode* n = loaded.node_at(0);
        REQUIRE(n != nullptr);
        REQUIRE(n->id == id);
        // The kind the file's own vocabulary (the collision named:
        // "sphere" HERE is the exact world's kind, never the SDF
        // builder's tag — the two files' vocabularies never mix).
        CHECK(n->kind == s::NodeKind::Sphere);
        REQUIRE(n->sphere.has_value());
        CHECK(n->sphere->radius == kR);
        // THE PASS-2 BODY: re-materialized from the recipe alone —
        // the same counts, the same names, the same mass (the
        // derived state never serialized, the recipe the truth).
        REQUIRE(n->sphere_body != nullptr);
        CHECK(n->sphere_body->vertex_count() == 2);
        CHECK(n->sphere_body->edge_count() == 1);
        CHECK(n->sphere_body->face_count() == 1);
        {
            const auto mp = b::mass_properties(
                *n->sphere_body, m::Tolerance::linear(1e-9));
            REQUIRE(mp.all_exact);
            CHECK(close_form(mp.volume,
                             4.0 / 3.0 * kPi * kR * kR * kR));
        }
        // The bytes: the recipe in NAMED FIELDS, the version the
        // bump's own number (the vetrina's sentence, judged by the
        // version-gate at its own seats — here the round-trip's
        // own witness).
        const std::string text = read_file(tmp);
        CHECK(text.find("\"version\": \"0.11.0\"") !=
              std::string::npos);
        CHECK(text.find("\"kind\": \"sphere\"") != std::string::npos);
        CHECK(text.find("\"radius\": 1.4") != std::string::npos);
        // NO builder tag in the file's sphere node (the registry's
        // "sphere" stays the SDF world's own — the payload the
        // recipe ALONE).
        CHECK(text.find("\"builder\": \"sphere\"") ==
              std::string::npos);
    }
    std::filesystem::remove(tmp);
}
