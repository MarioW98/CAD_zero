// tests/unit/scene/test_sk2_m1_split.cpp
//
// SK2-m1 — IL TAGLIO: THE SPLIT AND THE ROOT MAP IT OWES (ADR-0057,
// ADR-0036 D4's amendment landing its first real case).
//
// THE CORPUS:
//   1. THE PURE FUNCTION (sdf::split_sketch_entity): the halves' own
//      arithmetic (the first keeps the entity's start, the second its
//      end, the orientation verbatim), the loud refusals with their
//      words as the golden (the arc/circle class wall, the joint
//      band, the point outside the span).
//   2. THE SCENE SURFACE (Scene::sketch_split_entity): the middle
//      insert (the subsequent roots shift by construction), THE
//      EMITTED MAP's closure arithmetic (every old root except the
//      divided one EXACTLY ONCE — identity before, +1 after; the
//      divided root deliberately uncovered), the constraint
//      operands' shift with the same map (the divided entity's END
//      endpoint follows the born half), the whole-entity constraint's
//      refusal, the drain (the map is consumed by the pass and gone).
//   3. THE VERTICAL GUIDE CASE (chain -> extrude -> subtract ->
//      fillet on a NAMED rim): the split BEFORE the referenced
//      entity — the map follows, the recipe's string RENAMES
//      (reference_renamed's FIRST AUTHORED INSTANCE — 0036 D3.2's
//      registered boundary redeemed), the fillet re-runs on the SAME
//      geometry (the digest bit-identical), the log's notice with
//      from/to/map; the split ON the referenced entity — AMBIGUOUS
//      with every candidate named, the refusal the class payload, the
//      string cleared (the honest death, persistent across passes and
//      across the file); THE ABSENCE OF DECLARATION — the same edit
//      authored by the bare surfaces (no map emitted) answers
//      AMBIGUOUS through the resolver: without the declaration even
//      a benign edit never silently follows.
//   4. THE DETERMINISM (ADR-0014): the same split applied to the same
//      snapshot N=10 — the same halves, the same map, the same
//      digests; the save -> load -> re-run bit-identical (the map
//      NEVER serialized: the loaded scene carries no pending edit).
#include <doctest/doctest.h>

#include "CAD_0/scene/scene.hpp"
#include "CAD_0/scene/operations.hpp"
#include "CAD_0/scene/builders.hpp"
#include "CAD_0/brep/naming.hpp"
#include "CAD_0/brep/query.hpp"
#include "CAD_0/brep/resolve.hpp"
#include "CAD_0/brep/chain_gate.hpp"
#include "CAD_0/io/native.hpp"
#include "CAD_0/sdf/primitives.hpp"

#include <cmath>
#include <filesystem>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace CAD_0;
using scene::NodeKind;
using scene::OperationRecipe;
using scene::OperationType;
namespace b = CAD_0::brep;

namespace {

math::Vec2d v(double x, double y) { return math::Vec2d{x, y}; }

// The reference geometry caught refusing — the words ARE the golden.
std::string caught(void (*fn)()) {
    try {
        fn();
        return {};
    } catch (const std::invalid_argument& e) {
        return e.what();
    }
}

// ---------------------------------------------------------------------------
// THE GUIDE CASE'S OWN SHAPE: box#1 -> sk#2 [a four-segment rectangle
// chain] -> ext#3 (the box-family prism, its edges named
// rimlo/rimhi/joint per ROOT — the m7 delivery's own vocabulary) ->
// sub#4 (the through hole) -> fil#5 on `ext#3:rimhi(2)` — the third
// segment's top rim, a ROOT-CARRYING named reference. The split of
// the FIRST segment (root 0) shifts the referenced root 2 -> 3.
// ---------------------------------------------------------------------------
struct GuideCase {
    scene::Scene scene;
    std::uint32_t box{0}, sk{0}, ex{0}, sub{0}, fil{0};

    GuideCase(const std::string& reference = "ext#3:rimhi(2)") {
        const scene::BuilderSpec* box_spec = scene::find_builder("box");
        REQUIRE(box_spec != nullptr);
        box = scene.add_node("Box", box_spec->make({}),
                             box_spec->factory(),
                             box_spec->default_params());
        sk = scene.add_sketch_node("Sketch");
        const float h = 0.25f;
        for (const auto& [a, bb] :
             {std::pair{v(-h, -h), v(h, -h)}, {v(h, -h), v(h, h)},
              {v(h, h), v(-h, h)}, {v(-h, h), v(-h, -h)}})
            scene.sketch_add_entity(
                sk, 0,
                sdf::sketch_segment(a, bb, true));
        {
            OperationRecipe r;
            r.type = OperationType::Extrude;
            r.sketch = sk;
            r.distance = 3.0f;
            r.direction = 1;
            ex = scene.add_operation_node("Extrude", r);
        }
        {
            OperationRecipe r;
            r.type = OperationType::Subtract;
            r.target = box;
            r.tool = ex;
            r.offset_x = 0.0f;
            r.offset_y = 0.0f;
            r.offset_z = -1.5f;
            sub = scene.add_operation_node("Subtract", r);
        }
        scene::rebuild_operations(scene);
        if (!reference.empty()) {
            fil = scene.add_fillet_node(
                "Fillet", brep::FilletRecipe{reference, 0.05});
            scene::rebuild_operations(scene);
        }
    }

    // The extrude's CURRENT exact body (the reference's carrier).
    const b::BRepBody* ext_body() const {
        const scene::SceneNode* n = scene.get_node(ex);
        return n->hybrid ? n->hybrid->brep.get() : nullptr;
    }
};

} // namespace

// ===========================================================================
// 1. THE PURE FUNCTION
// ===========================================================================

TEST_CASE("SK2 m1 the pure split: the halves' arithmetic, the "
          "orientation verbatim, the refusals' words as the golden") {
    // The halves: the first keeps the start, the second the end, the
    // split point shared exactly (the projection's own foot).
    const auto [first, second] =
        sdf::split_sketch_entity(
            sdf::sketch_segment(v(-1.0, 0.0), v(1.0, 0.0), true),
            v(0.25, 0.0000001));
    REQUIRE(first.kind == sdf::SketchEntity::Kind::Segment);
    REQUIRE(second.kind == sdf::SketchEntity::Kind::Segment);
    CHECK(first.segment.a == v(-1.0, 0.0));
    CHECK(first.segment.b == v(0.25, 0.0));
    CHECK(second.segment.a == v(0.25, 0.0));
    CHECK(second.segment.b == v(1.0, 0.0));
    CHECK(first.segment.interior_left);
    CHECK(second.segment.interior_left);  // inherited verbatim

    // The right-hand orientation inherits too.
    const auto [f2, s2] =
        sdf::split_sketch_entity(
            sdf::sketch_segment(v(0.0, 0.0), v(0.0, 2.0), false),
            v(0.0, 0.5));
    CHECK_FALSE(f2.segment.interior_left);
    CHECK_FALSE(s2.segment.interior_left);

    // ---- THE REFUSALS' WORDS (the golden) ----
    const std::string arc_refusal = caught([] {
        (void)sdf::split_sketch_entity(
            sdf::sketch_arc(v(0, 0), 0.5, false, 0.0, 3.14159),
            v(0.2, 0.2));
    });
    CHECK(arc_refusal.find(
        "the arc class is not divisible in this reach") !=
        std::string::npos);
    CHECK(arc_refusal.find("SAME circle") != std::string::npos);
    CHECK(arc_refusal.find("Remedy:") != std::string::npos);

    const std::string circle_refusal = caught([] {
        (void)sdf::split_sketch_entity(
            sdf::sketch_circle(v(0, 0), 0.5, false), v(0.2, 0.2));
    });
    CHECK(circle_refusal.find(
        "the circle class is not divisible in this reach") !=
        std::string::npos);

    const std::string band_refusal = caught([] {
        (void)sdf::split_sketch_entity(
            sdf::sketch_segment(v(-1.0, 0.0), v(1.0, 0.0), true),
            v(-0.9998, 0.0));
    });
    CHECK(band_refusal.find("ON the entity's joint") !=
          std::string::npos);
    CHECK(band_refusal.find("the declared band is") !=
          std::string::npos);
    CHECK(band_refusal.find("Remedy:") != std::string::npos);

    const std::string outside_refusal = caught([] {
        (void)sdf::split_sketch_entity(
            sdf::sketch_segment(v(-1.0, 0.0), v(1.0, 0.0), true),
            v(2.5, 0.0));
    });
    CHECK(outside_refusal.find("projects OUTSIDE") !=
          std::string::npos);
    CHECK(outside_refusal.find("t = ") != std::string::npos);
    CHECK(outside_refusal.find("Remedy:") != std::string::npos);
}

// ===========================================================================
// 2. THE SCENE SURFACE: the insert, the emitted map's closure, the
//    constraints' shift, the drain
// ===========================================================================

TEST_CASE("SK2 m1 the surface: the middle insert, the emitted map's "
          "closure HARD, the constraint operands' shift, the drain") {
    scene::Scene s;
    const std::uint32_t sk = s.add_sketch_node("S");
    const float h = 0.5f;
    for (const auto& [a, bb] :
         {std::pair{v(-h, -h), v(h, -h)}, {v(h, -h), v(h, h)},
          {v(h, h), v(-h, h)}, {v(-h, h), v(-h, -h)}})
        s.sketch_add_entity(sk, 0, sdf::sketch_segment(a, bb, true));
    // A coincidence on the LAST entity's start (the operand shifts),
    // a length on the SECOND (whole-entity, shifts).
    s.sketch_set_constraints(
        sk,
        {sdf::SketchConstraint{
             sdf::SketchConstraint::Kind::Coincidence,
             {{0, 3}, sdf::SketchEnd::Start},
             {{0, 0}, sdf::SketchEnd::End},
             {}, {}, 0.0, 0, {}},
         sdf::SketchConstraint{
             sdf::SketchConstraint::Kind::Length, {}, {},
             {0, 1}, {}, 0.4, 0, {}}});

    // ---- THE SPLIT of the FIRST entity (root 0) ----
    const auto emitted =
        s.sketch_split_entity(sk, 0, 0, v(0.0, -h));
    REQUIRE(s.get_node(sk)->sketch.size() == 1);
    const auto& chain = s.get_node(sk)->sketch[0];
    REQUIRE(chain.entities.size() == 5);  // the middle insert's count
    CHECK(chain.entities[0].segment.a == v(-h, -h));
    CHECK(chain.entities[0].segment.b == v(0.0, -h));
    CHECK(chain.entities[1].segment.a == v(0.0, -h));
    CHECK(chain.entities[1].segment.b == v(h, -h));
    CHECK(chain.entities[2].segment.a == v(h, -h));  // the shifted

    // ---- THE EMITTED MAP'S CLOSURE, HARD: every old root except the
    // divided one appears EXACTLY ONCE (identity before, +1 after);
    // the divided root is deliberately UNCOVERED; the new count is
    // old + 1; the born half sits at the divided root + 1.
    std::map<std::uint32_t, std::uint32_t> as_map(emitted.begin(),
                                                  emitted.end());
    CHECK(as_map.size() == 3);  // roots 1, 2, 3 (the divided 0 absent)
    CHECK(as_map[1] == 2);
    CHECK(as_map[2] == 3);
    CHECK(as_map[3] == 4);
    // The identities: an entity BEFORE the split point carries one.
    scene::Scene s2;
    const std::uint32_t sk2 = s2.add_sketch_node("S");
    for (const auto& [a, bb] :
         {std::pair{v(-h, -h), v(h, -h)}, {v(h, -h), v(h, h)},
          {v(h, h), v(-h, h)}, {v(-h, h), v(-h, -h)}})
        s2.sketch_add_entity(sk2, 0, sdf::sketch_segment(a, bb, true));
    const auto emitted2 =
        s2.sketch_split_entity(sk2, 0, 2, v(0.0, h));  // root 2
    std::map<std::uint32_t, std::uint32_t> as_map2(
        emitted2.begin(), emitted2.end());
    CHECK(as_map2.size() == 3);
    CHECK(as_map2[0] == 0);   // the identity entry (before the point)
    CHECK(as_map2[1] == 1);   // identity too
    CHECK(as_map2[3] == 4);   // the shift
    CHECK(as_map2.count(2) == 0);  // the divided root: uncovered

    // ---- THE CONSTRAINT OPERANDS' SHIFT (the same map's arithmetic):
    // the coincidence on (3, Start) moves to (4, Start); the length on
    // entity 1 moves to entity 2.
    const auto cons = s.sketch_constraints_of(sk);
    REQUIRE(cons.size() == 2);
    CHECK(cons[0].a.entity.entity == 4);  // 3 -> 4 (the shift)
    CHECK(cons[0].b.entity.entity == 1);  // the divided entity's END
                                          // endpoint follows the BORN
                                          // half (the geometric truth)
    CHECK(cons[1].ea.entity == 2);         // 1 -> 2

    // The divided entity's END endpoint follows the BORN half.
    scene::Scene s3;
    const std::uint32_t sk3 = s3.add_sketch_node("S");
    for (const auto& [a, bb] :
         {std::pair{v(-h, -h), v(h, -h)}, {v(h, -h), v(h, h)}})
        s3.sketch_add_entity(sk3, 0, sdf::sketch_segment(a, bb, true));
    s3.sketch_set_constraints(
        sk3,
        {sdf::SketchConstraint{
            sdf::SketchConstraint::Kind::Coincidence,
            {{0, 0}, sdf::SketchEnd::End},
            {{0, 1}, sdf::SketchEnd::Start},
            {}, {}, 0.0, 0, {}}});
    (void)s3.sketch_split_entity(sk3, 0, 0, v(0.0, -h));
    const auto cons3 = s3.sketch_constraints_of(sk3);
    REQUIRE(cons3.size() == 1);
    CHECK(cons3[0].a.entity.entity == 1);  // the END on the born half
    CHECK(cons3[0].b.entity.entity == 2);  // the successor shifted 1->2

    // ---- THE WHOLE-ENTITY CONSTRAINT ON THE DIVIDED ROOT REFUSES:
    // the length owns the whole — the split never lands half.
    scene::Scene s4;
    const std::uint32_t sk4 = s4.add_sketch_node("S");
    s4.sketch_add_entity(sk4, 0,
                         sdf::sketch_segment(v(-h, -h), v(h, -h), true));
    s4.sketch_set_constraints(
        sk4,
        {sdf::SketchConstraint{
            sdf::SketchConstraint::Kind::Length, {}, {},
            {0, 0}, {}, 1.0, 0, {}}});
    bool refused = false;
    try {
        (void)s4.sketch_split_entity(sk4, 0, 0, v(0.0, -h));
    } catch (const std::runtime_error& e) {
        refused = true;
        const std::string what = e.what();
        CHECK(what.find("addresses the DIVIDED entity as a whole") !=
              std::string::npos);
        CHECK(what.find("Remedy:") != std::string::npos);
    }
    CHECK(refused);
    // Nothing was written: the entity count and the constraint stand.
    CHECK(s4.get_node(sk4)->sketch[0].entities.size() == 1);

    // ---- THE REFUSAL IS WHOLE FOR THE LIST TOO (the click-test's
    // morso): the operand pass runs on a COPY — a coincidence BEFORE
    // the culprit in the authored list still addresses the entities
    // the recipe has (the in-place pass left it shifted onto a half
    // that was never born), and the refusal names the constraint by
    // its render and its position with the removal route.
    scene::Scene s4b;
    const std::uint32_t sk4b = s4b.add_sketch_node("S");
    for (const auto& [a, bb] :
         {std::pair{v(-h, -h), v(h, -h)}, {v(h, -h), v(h, h)}})
        s4b.sketch_add_entity(sk4b, 0, sdf::sketch_segment(a, bb, true));
    s4b.sketch_set_constraints(
        sk4b,
        {sdf::SketchConstraint{
             sdf::SketchConstraint::Kind::Coincidence,
             {{0, 0}, sdf::SketchEnd::End},
             {{0, 1}, sdf::SketchEnd::Start}, {}, {}, 0.0, 0, {}},
         sdf::SketchConstraint{
             sdf::SketchConstraint::Kind::Length, {}, {},
             {0, 0}, {}, 2 * h, 0, {}}});
    refused = false;
    try {
        (void)s4b.sketch_split_entity(sk4b, 0, 0, v(0.0, -h));
    } catch (const std::runtime_error& e) {
        refused = true;
        const std::string what = e.what();
        CHECK(what.find("constraint #2 of 2") != std::string::npos);
        CHECK(what.find("the length |s0| = 1") != std::string::npos);
        CHECK(what.find("Remove last constraint") != std::string::npos);
    }
    CHECK(refused);
    const auto cons4b = s4b.sketch_constraints_of(sk4b);
    REQUIRE(cons4b.size() == 2);
    CHECK(cons4b[0].a.entity.entity == 0);   // untouched: END of s0...
    CHECK(cons4b[0].b.entity.entity == 1);   // ...= START of s1, as authored
    CHECK(cons4b[1].ea.entity == 0);

    // ---- A PIN'S FIELD FOLLOWS ITS END: the start fields stay on the
    // first half, the end fields move to the born half (the pin
    // addresses a point through a field, never the whole).
    scene::Scene s4c;
    const std::uint32_t sk4c = s4c.add_sketch_node("S");
    s4c.sketch_add_entity(sk4c, 0,
                          sdf::sketch_segment(v(-h, -h), v(h, -h), true));
    s4c.sketch_set_constraints(
        sk4c,
        {sdf::SketchConstraint{
             sdf::SketchConstraint::Kind::Pin, {}, {}, {}, {},
             -h, 0, {{0, 0}, 0}},                  // s0.x0
         sdf::SketchConstraint{
             sdf::SketchConstraint::Kind::Pin, {}, {}, {}, {},
             h, 0, {{0, 0}, 2}}});                 // s0.x1
    (void)s4c.sketch_split_entity(sk4c, 0, 0, v(0.0, -h));
    const auto cons4c = s4c.sketch_constraints_of(sk4c);
    REQUIRE(cons4c.size() == 2);
    CHECK(cons4c[0].pin.entity.entity == 0);     // x0: the first half
    CHECK(cons4c[0].pin.field == 0);
    CHECK(cons4c[1].pin.entity.entity == 1);     // x1: the born half
    CHECK(cons4c[1].pin.field == 2);

    // ---- THE DRAIN: the map is declared to the scene and consumed by
    // the pass; after the pass it is GONE (never serialized, never a
    // second application).
    scene::Scene s5;
    const std::uint32_t sk5 = s5.add_sketch_node("S");
    for (const auto& [a, bb] :
         {std::pair{v(-h, -h), v(h, -h)}, {v(h, -h), v(h, h)}})
        s5.sketch_add_entity(sk5, 0, sdf::sketch_segment(a, bb, true));
    (void)s5.sketch_split_entity(sk5, 0, 0, v(0.0, -h));
    CHECK(!s5.pending_root_edits().empty());
    scene::rebuild_operations(s5);
    CHECK(s5.pending_root_edits().empty());
}

// ===========================================================================
// 3. THE VERTICAL GUIDE CASE — the map followed, the rename, the
//    ambiguity, the absence of declaration
// ===========================================================================

TEST_CASE("SK2 m1 the guide case: the split BEFORE the reference "
          "RENAMEs the recipe (the first authored instance) and the "
          "fillet re-runs; the split ON it is AMBIGUOUS with every "
          "candidate named; without the declaration, AMBIGUOUS") {
    GuideCase guide;
    REQUIRE(guide.ext_body() != nullptr);
    const scene::SceneNode* f = guide.scene.get_node(guide.fil);
    REQUIRE(f != nullptr);
    REQUIRE(f->fillet_body != nullptr);
    CHECK(f->fillet_refusal.empty());
    CHECK(f->fillet->edge_reference == "ext#3:rimhi(2)");
    const std::string digest_before =
        b::chain_digest(*f->fillet_body);
    const std::string chains_digest_before =
        b::sketch_digest(guide.scene.get_node(guide.sk)->sketch);

    // THE OLD REFERENCE'S OWN POSITIONAL ID (the D5.4 material): the
    // id the recipe was made against.
    geometry::ShapeId old_id{};
    bool found = false;
    for (std::size_t i = 0;
         i < guide.ext_body()->edge_count() && !found; ++i) {
        if (b::query_edge(*guide.ext_body(), i).name ==
            "ext#3:rimhi(2)") {
            old_id = b::query_edge(*guide.ext_body(), i).id;
            found = true;
        }
    }
    REQUIRE(found);

    // ---- THE SPLIT of the FIRST segment (root 0): the referenced
    // root 2 shifts to 3 — the map emitted, the pass follows.
    const auto emitted =
        guide.scene.sketch_split_entity(guide.sk, 0, 0, v(0.0, -0.25));
    const scene::OperationRebuildResult result =
        scene::rebuild_operations(guide.scene);

    // THE NAIVE POSITIONAL WITNESS (the D5.4 pair, both halves in
    // this test): the positional id [rimhi, 2] on the NEW body names
    // the entity that SQUATS there (the shifted root 1's rim) — the
    // same NAME, a DIFFERENT entity; the machine's answer with the
    // map names the CONTINUATOR (rimhi(3)) instead. The two names ARE
    // the pair: the address points at the squatter, the name follows.
    const b::BRepBody* new_body = guide.ext_body();
    REQUIRE(new_body != nullptr);
    bool squatter_named = false;
    for (std::size_t i = 0; i < new_body->edge_count(); ++i) {
        if (b::query_edge(*new_body, i).id == old_id &&
            b::query_edge(*new_body, i).name == "ext#3:rimhi(2)") {
            squatter_named = true;
        }
    }
    CHECK(squatter_named);  // the squatter holds the old address

    // THE RENAMED REFERENCE (the class's FIRST AUTHORED INSTANCE,
    // 0036 D3.2's boundary redeemed): the recipe's string moved, the
    // notice logged with from/to/map — the reference FOLLOWED the map
    // without any reselection, and the feature's attach RE-RAN on the
    // followed string.
    const scene::SceneNode* f2 = guide.scene.get_node(guide.fil);
    REQUIRE(f2->fillet_body != nullptr);
    CHECK(f2->fillet->edge_reference == "ext#3:rimhi(3)");
    REQUIRE(result.renamed.size() == 1);
    CHECK(result.renamed[0].node == guide.fil);
    CHECK(result.renamed[0].from == "ext#3:rimhi(2)");
    CHECK(result.renamed[0].to == "ext#3:rimhi(3)");
    CHECK(result.renamed[0].map ==
          "sk#2:1 -> sk#2:2, sk#2:2 -> sk#2:3, sk#2:3 -> sk#2:4");
    // THE KERNEL'S OWN ANSWER (the probed truth, the reading that wins
    // over any assumption): the split's +1 entity moves the prism OUT
    // of the fillet's box-family signature (an n-entity prism matches
    // the k = n-4 state and demands as many cylindrical flanks — the
    // segment split adds an entity, never a flank), so the re-run
    // REFUSES at the admission — VISIBLY, the last good body kept (the
    // digest identical because the body is the KEPT one), the words
    // the kernel's own. NEVER relaxed here: widening that door to
    // green this test would be laundering.
    CHECK(f2->fillet_refusal.find("cylindrical faces where the "
                                   "chain's counts declare") !=
          std::string::npos);
    CHECK(b::chain_digest(*f2->fillet_body) == digest_before);
    // The sketch itself DID change (the split landed — an edit, not a
    // drift): the upstream digest differs.
    CHECK(b::sketch_digest(guide.scene.get_node(guide.sk)->sketch) !=
          chains_digest_before);
    // The named rim of the CONTINUATOR answers on the new body.
    bool continuator = false;
    for (std::size_t i = 0; i < new_body->edge_count(); ++i)
        if (b::query_edge(*new_body, i).name == "ext#3:rimhi(3)")
            continuator = true;
    CHECK(continuator);
    // The map is DRAINED (one transition, one consumption).
    CHECK(guide.scene.pending_root_edits().empty());

    // ---- THE ABSENCE OF DECLARATION: the same edit authored by the
    // bare surfaces (no map emitted) — the resolver answers AMBIGUOUS
    // (the machine NEVER silently follows a naked positional).
    GuideCase bare;
    (void)bare;
    {
        // The same split, authored by set/add (the only route before
        // SK2-m1): the entities identical, NO map declared.
        const float h = 0.25f;
        bare.scene.sketch_set_entity(
            bare.sk, 0, 0,
            sdf::sketch_segment(v(-h, -h), v(0.0, -h), true));
        bare.scene.sketch_set_entity(
            bare.sk, 0, 1,
            sdf::sketch_segment(v(0.0, -h), v(h, -h), true));
        bare.scene.sketch_set_entity(
            bare.sk, 0, 2, sdf::sketch_segment(v(h, -h), v(h, h), true));
        bare.scene.sketch_set_entity(
            bare.sk, 0, 3, sdf::sketch_segment(v(h, h), v(-h, h), true));
        bare.scene.sketch_add_entity(
            bare.sk, 0, sdf::sketch_segment(v(-h, h), v(-h, -h), true));
        CHECK(bare.scene.pending_root_edits().empty());
        // The resolver's own answer on the transition's generations:
        // without the map, the one candidate set is OFFERED, never
        // followed — class 3, deliberately.
        const scene::SceneNode* ext_old =
            bare.scene.get_node(bare.ex);
        REQUIRE(ext_old->tavola.rows.size() > 0);
        const b::DescentTable old_tav = ext_old->tavola;  // pre-split
        scene::rebuild_operations(bare.scene);
        const b::BRepBody* new_bare = bare.ext_body();
        REQUIRE(new_bare != nullptr);
        const b::naming::OperationNaming* decl =
            &b::naming::kExtNaming;
        const b::Generation old_gen{nullptr, &old_tav, decl, false};
        const b::Generation new_gen{new_bare, nullptr, decl, false};
        const b::Resolution res =
            b::resolve(old_id, old_gen, new_gen, b::EditContext{});
        CHECK(res.kind == b::Resolution::Kind::Ambiguous);
        CHECK(res.ambiguous.candidate_names.size() == 5);
        CHECK(res.ambiguous.candidate_names[0] == "ext#3:rimhi(0)");
        CHECK(res.ambiguous.candidate_names[4] == "ext#3:rimhi(4)");
    }

    // ---- THE SPLIT ON THE REFERENCED ENTITY: the fillet eats root 0's
    // rim; the split of root 0 leaves the root UNCOVERED — the descent
    // offers every candidate, the refusal is the class payload, the
    // string is CLEARED (the honest death, persistent across passes).
    GuideCase on_case("ext#3:rimhi(0)");
    const scene::SceneNode* f3 =
        on_case.scene.get_node(on_case.fil);
    REQUIRE(f3->fillet_body != nullptr);
    const std::string digest_on_before =
        b::chain_digest(*f3->fillet_body);
    (void)on_case.scene.sketch_split_entity(
        on_case.sk, 0, 0, v(0.0, -0.25));
    const scene::OperationRebuildResult r_on =
        scene::rebuild_operations(on_case.scene);
    const scene::SceneNode* f4 = on_case.scene.get_node(on_case.fil);
    CHECK(f4->fillet_body != nullptr);  // the last good body kept
    CHECK(b::chain_digest(*f4->fillet_body) == digest_on_before);
    CHECK(f4->fillet->edge_reference.empty());  // the string died
    CHECK(f4->fillet_refusal.find("reference_ambiguous") !=
          std::string::npos);
    CHECK(f4->fillet_refusal.find("ext#3:rimhi(0)") !=
          std::string::npos);
    CHECK(f4->fillet_refusal.find("ext#3:rimhi(4)") !=
          std::string::npos);
    CHECK(f4->fillet_refusal.find("reselect") != std::string::npos);
    CHECK(r_on.renamed.empty());  // a refusal, never a rename

    // THE PERSISTENCE: a second pass (no map — drained) still refuses
    // (the cleared string never matches, never a silent resurrection).
    scene::rebuild_operations(on_case.scene);
    const scene::SceneNode* f5 = on_case.scene.get_node(on_case.fil);
    CHECK(!f5->fillet_refusal.empty());
    CHECK(f5->fillet_body != nullptr);
}

// ===========================================================================
// 4. THE DETERMINISM — N=10 (ADR-0014): the same snapshot, the same
//    split, the same bytes; the save -> load -> re-run bit-identical
// ===========================================================================

TEST_CASE("SK2 m1 the determinism: N=10 — the same halves, the same "
          "map, the same digests; the map never serialized") {
    std::string first_digest, first_map_text;
    for (int i = 0; i < 10; ++i) {
        GuideCase guide;
        const auto emitted =
            guide.scene.sketch_split_entity(
                guide.sk, 0, 0, v(0.0, -0.25));
        scene::rebuild_operations(guide.scene);
        const scene::SceneNode* f =
            guide.scene.get_node(guide.fil);
        REQUIRE(f->fillet_body != nullptr);
        std::string map_text;
        for (std::size_t j = 0; j < emitted.size(); ++j) {
            if (j) map_text += ",";
            map_text += " " + std::to_string(emitted[j].first) +
                        "->" + std::to_string(emitted[j].second);
        }
        const std::string digest = b::chain_digest(*f->fillet_body);
        if (i == 0) {
            first_digest = digest;
            first_map_text = map_text;
        } else {
            CHECK(digest == first_digest);
            CHECK(map_text == first_map_text);
        }

        // THE SAVE -> LOAD -> RE-RUN: the map never serialized (the
        // loaded scene carries no pending edit — the reference rides
        // the file's own string, the FOLLOWED one), the re-run's
        // answer deterministic (the kernel's own wall, the same words
        // — the recipe the truth, the body derived state: a refused
        // re-run at load keeps no body, the honest state).
        if (i == 0) {
            const auto tmp =
                std::filesystem::temp_directory_path() /
                "sk2_m1_split.CAD_0";
            io::native::save_file(
                tmp, guide.scene, io::native::NativeCamera{});
            const io::native::ParsedDocument doc =
                io::native::load_file(tmp);
            std::filesystem::remove(tmp);
            scene::Scene loaded;
            io::native::install_document(
                loaded, io::native::ParsedDocument(doc));
            CHECK(loaded.pending_root_edits().empty());
            const scene::OperationRebuildResult rr =
                scene::rebuild_operations(loaded);
            CHECK(rr.renamed.empty());  // no map at load: nothing to
                                        // follow — the string is the
                                        // file's own current one
            const scene::SceneNode* lf =
                loaded.get_node(guide.fil);
            REQUIRE(lf != nullptr);
            CHECK(lf->fillet->edge_reference == "ext#3:rimhi(3)");
            CHECK(lf->fillet_refusal.find(
                "cylindrical faces where the chain's counts declare") !=
                std::string::npos);
            CHECK(lf->fillet_body == nullptr);  // derived state, refused
            // The split's geometry rides the file whole.
            REQUIRE(loaded.get_node(guide.sk) != nullptr);
            CHECK(loaded.get_node(guide.sk)->sketch[0].entities.size() ==
                  5);
        }
    }
}
