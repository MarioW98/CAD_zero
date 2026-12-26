// tests/unit/brep/test_k1_m12_voices.cpp
//
// K1 M12 — THE SEAT COMPLETES (S07, ADR-0048): the cone's and the
// ellipsoid's Create voices — the scene surface's own half (the
// restore and the silent edits), the API half the UI door needs.
// The census is TAVOLA PIENA (42/42, K1 m11): this morso is NOT a
// dash — the cone's writer/mass/SSI/naming landed at m10
// (test_k1_m10_cone.cpp), the ellipsoid's at m3
// (test_k1_m3_ellipsoid.cpp), both rode the file since v0.10/v0.7;
// this file pins the SURFACE'S OWN substance:
//
//   1. THE ID-STABLE RESTORE (ADR-0048 D1 / ADR-0027 D2): the
//      same id returns, an id in use refused BY NAME, the value
//      class the create's twin door — for BOTH families.
//   2. THE SILENT RECIPE EDITS (ADR-0048 D1): ONE scene mutation
//      per field, the body re-materialized by the same pass the
//      loader walks (attach_*), the OTHER field at its authored
//      value, the counts FIXED (the topology the recipe's own
//      constant — the cone 3V/3E/2F, the ellipsoid 2V/1E/1F at
//      every in-band value), the mesh dirty, the value class
//      refused LOUDLY, a non-kind node refused BY NAME.
//   3. THE MASS AFTER THE EDIT: the closed forms the register
//      cites — the cone V = πr²h/3, the ellipsoid V = 4/3·πa²c —
//      the form's value AT the recipe's numbers, the m7 bar
//      (sphere's own TU shape), never re-derived.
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
#include "CAD_0/brep/topology.hpp"
#include "CAD_0/math/tolerance.hpp"
#include "CAD_0/scene/scene.hpp"
#include "CAD_0/sdf/primitives.hpp"

namespace {

namespace b = CAD_0::brep;
namespace m = CAD_0::math;
namespace s = CAD_0::scene;

constexpr double kPi = 3.14159265358979323846;

bool close_form(double a, double b, double rel = 1e-12,
                double abs_tol = 1e-12) {
    return std::abs(a - b) <=
           std::max(abs_tol, rel * std::max(std::abs(a), std::abs(b)));
}

// The goldens' own numbers, read from the seats that pinned them:
// the cone's pair the m10 corpus (r = 1.1, h = 2.3,
// test_k1_m10_cone.cpp:99); the ellipsoid's pair the v0.7 guide
// case (a = 0.75, c = 0.5, test_native.cpp:1729) — the same numbers
// the Create voices speak (ADR-0048 D3).
constexpr double kConeR = 1.1;
constexpr double kConeH = 2.3;
constexpr double kElpA = 0.75;
constexpr double kElpC = 0.5;

const s::SceneNode* find_node(const s::Scene& scene,
                              std::uint32_t id) {
    for (const auto& n : scene.nodes())
        if (n.id == id) return &n;
    return nullptr;
}

}  // namespace

// ===========================================================================
// THE CONE'S OWN HALF (ADR-0048 D1): the id-stable restore, the two
// silent edits, the value class at every door
// ===========================================================================
TEST_CASE("K1 m12 the cone's restore and silent edits: the id never "
          "rebinds, the recipe the source of truth (ADR-0048 D1 / "
          "ADR-0027 D2)") {
    s::Scene scene;
    const std::uint32_t id =
        scene.add_cone_node("GuideCone", b::ConeRecipe{kConeR, kConeH});
    REQUIRE(id != 0);
    REQUIRE(find_node(scene, id) != nullptr);

    // THE SILENT BASE-RADIUS EDIT: the recipe's own field, the
    // OTHER field at its authored value, the body re-materialized,
    // the counts FIXED (3V/3E/2F, chi = 2 — the m10 writer's own
    // topology, the recipe's constant), the mesh dirty.
    const double new_r = 0.8;
    CHECK(scene.set_cone_base_radius(id, new_r) == new_r);
    {
        const s::SceneNode* node = find_node(scene, id);
        REQUIRE(node != nullptr);
        REQUIRE(node->cone.has_value());
        CHECK(node->cone->base_radius == new_r);
        CHECK(node->cone->height == kConeH);  // the other field stands
        REQUIRE(node->cone_body != nullptr);
        CHECK(node->cone_body->vertex_count() == 3);
        CHECK(node->cone_body->edge_count() == 3);
        CHECK(node->cone_body->face_count() == 2);
        CHECK(node->mesh_dirty);
        // The register's cited closed form AT the recipe's numbers:
        // V = πr²h/3 (the m10 mass cell's own form, never
        // re-derived: the CHECK pins the form's value).
        const auto mp = b::mass_properties(
            *node->cone_body, m::Tolerance::linear(1e-9));
        REQUIRE(mp.all_exact);
        CHECK(close_form(mp.volume,
                         kPi * new_r * new_r * kConeH / 3.0));
    }

    // THE SILENT HEIGHT EDIT on the SAME node: the same road on
    // the recipe's other field, the base radius at its edited
    // value (the recipe is ONE truth, never a params echo).
    const double new_h = 1.7;
    CHECK(scene.set_cone_height(id, new_h) == new_h);
    {
        const s::SceneNode* node = find_node(scene, id);
        REQUIRE(node != nullptr);
        REQUIRE(node->cone.has_value());
        CHECK(node->cone->height == new_h);
        CHECK(node->cone->base_radius == new_r);
        const auto mp = b::mass_properties(
            *node->cone_body, m::Tolerance::linear(1e-9));
        REQUIRE(mp.all_exact);
        CHECK(close_form(mp.volume,
                         kPi * new_r * new_r * new_h / 3.0));
    }

    // The value class at BOTH doors — the loader's twin words.
    CHECK_THROWS_WITH_AS(
        scene.set_cone_base_radius(id, 0.0),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        scene.set_cone_height(id, std::numeric_limits<
                                  double>::infinity()),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    // A non-cone node is refused BY NAME (the honest dispatch —
    // the kind decides, never a body probe).
    const auto sdf_id = scene.add_node(
        "Plain", CAD_0::sdf::make_sphere(1.0f));
    CHECK_THROWS_WITH_AS(
        scene.set_cone_base_radius(sdf_id, 1.0),
        doctest::Contains("is not an exact cone"),
        std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        scene.set_cone_height(sdf_id, 1.0),
        doctest::Contains("is not an exact cone"),
        std::invalid_argument);

    // THE ID-STABLE RESTORE: an id in use refused BY NAME, the
    // same id returns after the delete (ADR-0027 D2 — references
    // never rebind), the body the recipe re-materializes.
    CHECK_THROWS_WITH_AS(
        scene.restore_cone_node(id, "Again",
                                 b::ConeRecipe{kConeR, kConeH}),
        doctest::Contains("already in use"), std::runtime_error);
    REQUIRE(scene.remove_node(id));
    const std::uint32_t back = scene.restore_cone_node(
        id, "Back", b::ConeRecipe{kConeR, kConeH});
    CHECK(back == id);
    {
        const s::SceneNode* node = find_node(scene, back);
        REQUIRE(node != nullptr);
        REQUIRE(node->cone.has_value());
        CHECK(node->cone->base_radius == kConeR);
        CHECK(node->cone->height == kConeH);
        REQUIRE(node->cone_body != nullptr);
        CHECK(node->cone_body->vertex_count() == 3);
        CHECK(node->cone_body->face_count() == 2);
    }
    // The restore's own value class (the create's twin door) and
    // the id-in-use refusal for the SECOND family too.
    CHECK_THROWS_WITH_AS(
        scene.restore_cone_node(9999, "Bad",
                                b::ConeRecipe{0.0, kConeH}),
        doctest::Contains("finite and > 0"), std::invalid_argument);
}

// ===========================================================================
// THE ELLIPSOID'S OWN HALF (ADR-0048 D1): the same discipline two
// families over (the ellipsoid rode the file since v0.7 — the
// restore/edit are the UI's own half, paid here)
// ===========================================================================
TEST_CASE("K1 m12 the ellipsoid's restore and silent edits: the "
          "semiaxes' own roads, the id never rebinds (ADR-0048 D1 / "
          "ADR-0027 D2)") {
    s::Scene scene;
    const std::uint32_t id = scene.add_ellipsoid_node(
        "GuideEllipsoid", b::EllipsoidRecipe{kElpA, kElpC});
    REQUIRE(id != 0);

    // THE SILENT EQUATORIAL EDIT: the recipe's own field, the
    // polar at its authored value, the counts FIXED (2V/1E/1F —
    // the m3 writer's own topology), the mesh dirty.
    const double new_a = 0.9;
    CHECK(scene.set_ellipsoid_equatorial_radius(id, new_a) == new_a);
    {
        const s::SceneNode* node = find_node(scene, id);
        REQUIRE(node != nullptr);
        REQUIRE(node->ellipsoid.has_value());
        CHECK(node->ellipsoid->equatorial_radius == new_a);
        CHECK(node->ellipsoid->polar_semiaxis == kElpC);
        REQUIRE(node->ellipsoid_body != nullptr);
        CHECK(node->ellipsoid_body->vertex_count() == 2);
        CHECK(node->ellipsoid_body->edge_count() == 1);
        CHECK(node->ellipsoid_body->face_count() == 1);
        CHECK(node->mesh_dirty);
        // The register's cited closed form AT the recipe's numbers:
        // V = 4/3·πa²c (the m3 mass cell's own form).
        const auto mp = b::mass_properties(
            *node->ellipsoid_body, m::Tolerance::linear(1e-9));
        REQUIRE(mp.all_exact);
        CHECK(close_form(mp.volume,
                         4.0 / 3.0 * kPi * new_a * new_a * kElpC));
    }

    // THE SILENT POLAR EDIT: the same road on the other semiaxis.
    const double new_c = 0.6;
    CHECK(scene.set_ellipsoid_polar_semiaxis(id, new_c) == new_c);
    {
        const s::SceneNode* node = find_node(scene, id);
        REQUIRE(node != nullptr);
        REQUIRE(node->ellipsoid.has_value());
        CHECK(node->ellipsoid->polar_semiaxis == new_c);
        CHECK(node->ellipsoid->equatorial_radius == new_a);
        const auto mp = b::mass_properties(
            *node->ellipsoid_body, m::Tolerance::linear(1e-9));
        REQUIRE(mp.all_exact);
        CHECK(close_form(mp.volume,
                         4.0 / 3.0 * kPi * new_a * new_a * new_c));
    }

    // The value class at BOTH doors, the non-kind refusal BY NAME.
    CHECK_THROWS_WITH_AS(
        scene.set_ellipsoid_equatorial_radius(id, 0.0),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        scene.set_ellipsoid_polar_semiaxis(
            id, std::numeric_limits<double>::infinity()),
        doctest::Contains("finite and > 0"), std::invalid_argument);
    const auto sdf_id = scene.add_node(
        "Plain", CAD_0::sdf::make_sphere(1.0f));
    CHECK_THROWS_WITH_AS(
        scene.set_ellipsoid_equatorial_radius(sdf_id, 1.0),
        doctest::Contains("is not an exact ellipsoid"),
        std::invalid_argument);
    CHECK_THROWS_WITH_AS(
        scene.set_ellipsoid_polar_semiaxis(sdf_id, 1.0),
        doctest::Contains("is not an exact ellipsoid"),
        std::invalid_argument);

    // THE ID-STABLE RESTORE: the v0.7 citizen gains the redo's own
    // half — the same id returns, the id-in-use refusal verbatim.
    CHECK_THROWS_WITH_AS(
        scene.restore_ellipsoid_node(id, "Again",
                                     b::EllipsoidRecipe{kElpA, kElpC}),
        doctest::Contains("already in use"), std::runtime_error);
    REQUIRE(scene.remove_node(id));
    const std::uint32_t back = scene.restore_ellipsoid_node(
        id, "Back", b::EllipsoidRecipe{kElpA, kElpC});
    CHECK(back == id);
    {
        const s::SceneNode* node = find_node(scene, back);
        REQUIRE(node != nullptr);
        REQUIRE(node->ellipsoid.has_value());
        CHECK(node->ellipsoid->equatorial_radius == kElpA);
        CHECK(node->ellipsoid->polar_semiaxis == kElpC);
        REQUIRE(node->ellipsoid_body != nullptr);
        CHECK(node->ellipsoid_body->face_count() == 1);
    }
    CHECK_THROWS_WITH_AS(
        scene.restore_ellipsoid_node(9999, "Bad",
                                      b::EllipsoidRecipe{kElpA, 0.0}),
        doctest::Contains("finite and > 0"), std::invalid_argument);
}
