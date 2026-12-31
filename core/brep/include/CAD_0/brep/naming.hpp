// core/brep/include/CAD_0/brep/naming.hpp
//
// THE FACTORY ROOTS' NAMES — ADR-0036 D1 (the accepted act, H2-u6
// morso 2): the address is not the identity, and the identity is a
// STRUCTURE derived from the recipe, rendered to a string by ONE
// pure function. This header is that contract's code side:
//
//   * THE ABI IS ADR-0005's OWN — `ShapeId { FeatureId creator;
//     SubshapeRef path; Generation }` (geometry/shape_id.hpp), the
//     fields shipped in Phase A and never once populated. The name
//     IS the ShapeId filled with semantics (ADR-0036 D1: the
//     FeatureId is the creating DAG node; the path's components are
//     indices into the operation type's DECLARED ROLE TABLES — the
//     numbering tables the tests already pin, made normative; the
//     Generation keeps its feature-granularity role, ratified). NO
//     parallel type, NO ABI change — the amendment fills meaning.
//   * THE CANONICAL RENDER is ONE direction: structure -> string.
//     `render_name` is a pure function of (FeatureId, SubshapeRef,
//     role registry); equality, hash and comparison are STRUCTURAL
//     (ShapeId equality), and the string exists for the register,
//     the report and the human. THE KERNEL NEVER PARSES STRINGS:
//     there is NO constructor from a name in the public surface
//     (the negative is pinned by compile-time tests), and the only
//     reverse direction is the role tables' own frozen bijection
//     (index -> token), consulted as vocabulary, never as a parser.
//   * THE GRAMMAR v1, pinned formal (ADR-0036 D1's vocabulary, one
//     grammar for the SSI table and the boolean; the group production
//     is the morse-3 register's first gesture, derived from D1's
//     multi-chain clause and recorded in the ADR's D1 register):
//
//       name      := feature ':' role
//       feature   := kind '#' <FeatureId decimale>
//       kind      := 'box' | 'sph' | 'cyl' | 'sk' | 'ext' | 'sub'
//       role      := group? token
//                  | group? token '(' <arg> ')'       /* indexed  */
//                  | group? token '[' operands ']' ('@' level)?
//       group     := 'c' <chain group> ':'   /* ONLY multi-chain, and
//                  only the CHAIN-OWNED roles: D1 — "the chain index
//                  prefixes the role", the numbering table's own
//                  multi-chain layout (the outer first — group 0 —
//                  then each hole in sketch order). The caps are the
//                  extruded region's, never a chain's: no group. */
//       operands  := name (' × ' name)*   /* space-×-space, operands
//                                            in the DECLARED table
//                                            order, never reordered */
//       token     := [a-z][a-z0-9]*       /* lowercase, no escape */
//
//     The indexed form's <arg> is the path's own integer (the
//     extrude's lat(i) — the chain entity's position, the authored
//     root's own identity per D4) or the entry's own level word
//     (cap(lo)/cap(hi)). The renderer follows the grammar TO THE
//     LETTER: D1's names are the rendering goldens, character for
//     character — `sub#4:isect[box#1:top × ext#3:lat(0)]@hi` and
//     its siblings are pinned by the morse's tests, byte for byte.
//
//   * THE ROOT REFERENCE (ADR-0036 D4 + the morse-3 register): the
//     tavola's FROM names the AUTHORED ROOTS — the sketch's chain
//     entities, addressed by the sketch's own layout (the chain's
//     authored position, the entity's position in the chain: "the
//     chain position IS the root name", the buck stops at authored
//     data). Its render, ONE direction as everywhere:
//
//       root      := 'sk' '#' <FeatureId> ':' rootrole
//       rootrole  := <root position>                     /* the entity:
//                        its position in its chain, a bare number —
//                        there is no vocabulary to consult */
//                  | 'c' <chain> ':' <root position>     /* ONLY when
//                        the sketch itself is multi-chain — the same
//                        only-multi-chain elision as the roles; the
//                        chain is the SKETCH's own position, not the
//                        extrude's construction group */
//                  | 'face'                              /* the sketch's
//                        FACE — the extruded region, the caps' own
//                        parent: the region is the sketch's single
//                        output, the caps' genealogy names IT */
//
//     render_root is the same pure discipline as render_name: a
//     function of its arguments, loud on nothing, NEVER parsed.
//
//   * THE ROLE TABLES are the factories' construction tables made
//     NORMATIVE (below): the indices are those the goldens pin —
//     THE VALUES DO NOT MOVE. The act adds the VOCABULARY (index ->
//     token); it changes no number, and every existing golden,
//     count and positional query keeps working unchanged (the
//     address plane is untouched by construction).
//
// Purity (D1, the recipe doctrine's consequence): two identical
// calls of a factory produce identical names — no external input,
// no global counter, no state; a name that differs after a rebuild
// is a defect, not an event. Determinism (ADR-0014) is honored by
// construction: names are strings and integers, ZERO floating-point
// content anywhere in this header's data or render.
//
// H2-u6 morso 2 scope (ADR-0036 D6.1 — the roots): the three
// factories' tables are normative HERE; the extrude's and the
// subtract's tables arrive with their morsi (D6 rungs 2-3) — the
// renderer and the grammar are general from day one, pinned by the
// rendering goldens, so those morsi pin tables, not syntax.
//
// H2-u6 morso 3 scope (D6.2 — the extrude): the extrude's walk
// tables are normative HERE (kExtFaceRoles/kExtEdgeRoles), the
// group production and the root reference are pinned (the register
// above), and the subtract's tables remain morse 4's — the grammar
// now covers them all, the tables are what the morsi add.
#pragma once

#include "CAD_0/geometry/shape_id.hpp"

#include <cstdint>
#include <span>
#include <string>

namespace CAD_0::brep::naming {

// ---------------------------------------------------------------------------
// The grammar's vocabulary
// ---------------------------------------------------------------------------

// The feature kinds of the v1 grammar (ADR-0036 D1). The sketch is
// 'sk' — the authored roots' own feature (D4: the chain position IS
// the root name; the buck stops at authored data).
enum class FeatureKind : std::uint8_t {
    Box,       // "box" — the box factory
    Sphere,    // "sph" — the seam-wired sphere factory (ADR-0023 §1)
    Cylinder,  // "cyl" — the seam-wired cylinder factory (ADR-0023 §1)
    Sketch,    // "sk"  — the sketch document (the roots' own feature)
    Extrude,   // "ext" — the extrude operation
    Subtract,  // "sub" — the exact subtract operation
    Fillet,    // "fil" — the fillet operation (ADR-0039, G2-u3: the
               //         rolling ball — the first feature that
               //         substitutes instead of subtracting)
    Ellipsoid,  // "elp" — the ellipsoid of revolution (K1 m3, ADR-0042:
                //         the probe's family, the first to enter under
                //         ADR-0041's protocol — the exact-side primitive
                //         whose recipe rides the file since v0.7)
    Chamfer,   // "che" — the chamfer operation (ADR-0045, G6: the flat
               //         bevel — the second feature that substitutes
               //         instead of subtracting, every contact a line)
    Cone       // "con" — the cone primitive (K1 m10, ADR-0046: the
               //         five-dash family that crosses the census —
               //         the writer that makes the registered
               //         mathematics reachable, the recipe riding the
               //         file since v0.10)
};

// kind -> token, one switch, the single authority (the family_name
// precedent): a typo in a case label is a compile error.
const char* kind_token(FeatureKind k) noexcept;

// The role forms the grammar pins (see the grammar above). The form
// declares how many path components the role consumes and how they
// render — the renderer's consumption table:
//
//   Bare        token                          — 1 component
//   ArgIndex    token(<path integer>)          — 2 components
//   ArgWord     token(<the entry's own word>)  — 1 component
//   Relational  token[name × name](@level)?    — 1 + the operands'
//                 declared sub-paths (the genealogy, depth-bounded
//                 by SubshapeRef::kMaxDepth = 8)
//
// The GROUP component (the morse-3 register) rides in FRONT of the
// form's own consumption, and only under a grouped registry: +1
// component, rendered 'c<group>:' before the token.
enum class RoleForm : std::uint8_t {
    Bare,
    ArgIndex,
    ArgWord,
    Relational
};

// The role's ownership class (the morse-3 register's group rule,
// ADR-0036 D1's multi-chain clause): a CHAIN-OWNED role's name
// carries the chain group's prefix when the named body materialized
// from more than one chain ('c1:lat(0)', 'c1:seam') and spends the
// path's FIRST component on the group index; a FEATURE-OWNED role
// never does — the extrude's caps belong to the extruded REGION,
// not to any one chain, and their paths go straight to the role.
enum class RoleOwner : std::uint8_t {
    Feature,  // the operation's own output — no group, ever
    Chain     // a chain group's product — the group only multi-chain
};

// One operand slot of a relational role: which operand binding the
// sub-path belongs to (an index into the registry's operands), the
// operand's table the sub-path indexes (edges vs faces), and the
// FORM the operand's own role renders under — the declaration the
// renderer verifies against the operand's entry (a path that
// disagrees with the declared table is a defect, loud).
struct OperandSlot {
    std::uint8_t operand{0};
    bool edges{false};
    RoleForm form{RoleForm::Bare};
};

// One declared role — one row of a normative table.
struct RoleEntry {
    // [a-z][a-z0-9]* — the grammar's token, lowercase, no escape.
    const char* token{""};

    // The grammar alternative this role renders under.
    RoleForm form{RoleForm::Bare};

    // ArgWord's own argument (cap's "lo"/"hi") — nullptr otherwise.
    const char* word{nullptr};

    // The relational form's '@' level suffix ("lo"/"hi") — nullptr
    // when the role carries none. A LEVELLED relation is its own
    // table entry (the SSI entries' own discipline: the entry id
    // names the pair AND the level; the path spends no component
    // on it).
    const char* level{nullptr};

    // The relational form's operand slots, in DECLARED order — the
    // renderer never reorders (the grammar's own rule).
    std::span<const OperandSlot> slots{};

    // The ownership class (the morse-3 register): chain-owned roles
    // consume the group component under a grouped registry; the
    // factories' roles are all feature-owned (the default).
    RoleOwner owner{RoleOwner::Feature};
};

// The operand binding: the operand feature's id and its own naming
// declaration — the genealogy's render target. Names reference
// strictly older features (the DAG is acyclic; the registry is pure
// data, never state).
struct OperationNaming;

struct OperandBinding {
    geometry::FeatureId feature{};
    const OperationNaming* naming{};

    // THE INSTANCE'S GROUP DECLARATION (the morse-3 register's item
    // 4, landed here — H2-u6 morso 4, the subtract's own tables): a
    // relational role's OPERAND view renders the FEATURE form today;
    // when the named body materialized from MORE THAN ONE CHAIN the
    // operand view must render the GROUP form for its chain-owned
    // roles ('ext#F:c0:lat(0)' inside `isect[...]`), the path's own
    // first component the group — the binding carries the verdict,
    // the path carries the index, as in every body's own stamps. The
    // subtract's own class never produces a multi-chain operand (the
    // class checks refuse the caps' inner loops), so the flag rides
    // FALSE on every in-class render; the machinery is the landing,
    // pinned at the naming layer by morse 4's tests.
    bool multi_chain{false};
};

// The registry ONE render consults: the creating operation's kind,
// the role table for the entity kind being named (faces or edges),
// the operand bindings the relational roles read — and, since the
// morse-3 register, the INSTANCE's group declaration: true when the
// named body materialized from more than one chain (the numbering
// table's own multi-chain layout), in which case every CHAIN-OWNED
// role's path carries the chain group as its FIRST component and
// renders 'c<group>:' before its token. Single-chain bodies render
// the feature form — the prefix exists ONLY multi-chain.
struct RoleRegistry {
    FeatureKind kind{FeatureKind::Box};
    std::span<const RoleEntry> roles{};
    std::span<const OperandBinding> operands{};
    bool multi_chain{false};
};

// The full naming declaration of one operation type: both role
// tables plus the operand bindings. The factories' declarations are
// the normative tables below; the operations' arrive with their
// morsi, declaring their own.
struct OperationNaming {
    FeatureKind kind{FeatureKind::Box};
    std::span<const RoleEntry> face_roles{};
    std::span<const RoleEntry> edge_roles{};
    std::span<const OperandBinding> operands{};

    // The FEATURE view (the default since morso 2): the path's first
    // component is the role index — the single-chain form, and the
    // feature-owned roles' form in every body.
    constexpr RoleRegistry faces() const noexcept {
        return RoleRegistry{kind, face_roles, operands};
    }
    constexpr RoleRegistry edges() const noexcept {
        return RoleRegistry{kind, edge_roles, operands};
    }

    // The GROUP views (the morse-3 register): the multi-chain
    // instance's own — the chain-owned roles' paths carry the chain
    // group as their FIRST component ('c0:lat(3)', 'c1:seam'). A
    // feature-owned role under a group view refuses LOUDLY (the
    // caps belong to the region: render them under faces()); a
    // chain-owned path under the feature view leaves its group
    // component unconsumed and refuses the same way — the two views
    // are disjoint by construction, and the misuses are loud.
    constexpr RoleRegistry grouped_faces() const noexcept {
        return RoleRegistry{kind, face_roles, operands,
                            /*multi_chain=*/true};
    }
    constexpr RoleRegistry grouped_edges() const noexcept {
        return RoleRegistry{kind, edge_roles, operands,
                            /*multi_chain=*/true};
    }
};

// ---------------------------------------------------------------------------
// THE NORMATIVE FACTORY ROLE TABLES — ADR-0036 D1 (morso 2, the roots)
// ---------------------------------------------------------------------------
//
// NORMATIVE — ADR-0036 D1; the numbering is frozen by the goldens.
// These tables ARE the factories' construction tables (the comment
// blocks of factory.hpp) with the vocabulary added: the index is the
// position of the entity in the construction — the same number the
// existing goldens pin — and the token is the ADR's own word for it.
// THE VALUES DO NOT MOVE: an index that changed would move every
// golden that pins it, and a golden that moves is a defect (D5's
// declaration), not a re-pin.

// make_box — FACES (factory.hpp:126-131, the construction comment's
// own order and words: bottom/top/front/back/left/right, the
// outward-normal planes -Z/+Z/-Y/+Y/-X/+X).
inline constexpr RoleEntry kBoxFaceRoles[6] = {
    {"bottom", RoleForm::Bare, nullptr, nullptr, {}},
    {"top",    RoleForm::Bare, nullptr, nullptr, {}},
    {"front",  RoleForm::Bare, nullptr, nullptr, {}},
    {"back",   RoleForm::Bare, nullptr, nullptr, {}},
    {"left",   RoleForm::Bare, nullptr, nullptr, {}},
    {"right",  RoleForm::Bare, nullptr, nullptr, {}},
};

// make_box — EDGES (factory.hpp:117-120's construction comment: the
// bottom ring 0..3, the top ring 4..7, the verticals 8..11; the
// token is the ring's word with the ring position appended — the
// numbering comment's own vocabulary, token-legal).
inline constexpr RoleEntry kBoxEdgeRoles[12] = {
    {"bottom0",   RoleForm::Bare, nullptr, nullptr, {}},
    {"bottom1",   RoleForm::Bare, nullptr, nullptr, {}},
    {"bottom2",   RoleForm::Bare, nullptr, nullptr, {}},
    {"bottom3",   RoleForm::Bare, nullptr, nullptr, {}},
    {"top0",      RoleForm::Bare, nullptr, nullptr, {}},
    {"top1",      RoleForm::Bare, nullptr, nullptr, {}},
    {"top2",      RoleForm::Bare, nullptr, nullptr, {}},
    {"top3",      RoleForm::Bare, nullptr, nullptr, {}},
    {"vertical0", RoleForm::Bare, nullptr, nullptr, {}},
    {"vertical1", RoleForm::Bare, nullptr, nullptr, {}},
    {"vertical2", RoleForm::Bare, nullptr, nullptr, {}},
    {"vertical3", RoleForm::Bare, nullptr, nullptr, {}},
};

// make_sphere — the ADR-0023 §1 convention's own names, cited:
// F = {f_sphere} (the one spherical face, the seam-wired disk of
// the slit rectangle [0,2pi]x[0,pi]); E = {e_seam} (the meridian
// seam, north -> south). Vertex names are OUT of v1 (ADR-0036 D4's
// queue: no consumer today).
inline constexpr RoleEntry kSphereFaceRoles[1] = {
    {"sphere", RoleForm::Bare, nullptr, nullptr, {}},
};
inline constexpr RoleEntry kSphereEdgeRoles[1] = {
    {"seam", RoleForm::Bare, nullptr, nullptr, {}},
};

// make_cylinder — the ADR-0023 §1 convention's own names, cited:
// F = {f_lateral, f_top (+Y plane), f_bot (-Y plane)}; E = {e_top1
// (-Z half), e_top2 (+Z half), e_bot1 (+Z half), e_bot2 (-Z half),
// e_seam (the vertical at u=0)} — the four rim arcs are the
// CONSTRUCTION entities, each named beside the seam (no anonymous
// citizens); the LOGICAL one-name rim circle is the SUBTRACT's born
// role (morso 4's territory), not the factory's.
inline constexpr RoleEntry kCylinderFaceRoles[3] = {
    {"lateral", RoleForm::Bare, nullptr, nullptr, {}},
    {"top",     RoleForm::Bare, nullptr, nullptr, {}},
    {"bot",     RoleForm::Bare, nullptr, nullptr, {}},
};
inline constexpr RoleEntry kCylinderEdgeRoles[5] = {
    {"top1", RoleForm::Bare, nullptr, nullptr, {}},
    {"top2", RoleForm::Bare, nullptr, nullptr, {}},
    {"bot1", RoleForm::Bare, nullptr, nullptr, {}},
    {"bot2", RoleForm::Bare, nullptr, nullptr, {}},
    {"seam", RoleForm::Bare, nullptr, nullptr, {}},
};

// The factories' naming declarations — no operands, the pure
// bootstrap: every entity's name is the feature and the table index
// already in hand at the construction site.
inline constexpr OperationNaming kBoxNaming{
    FeatureKind::Box, kBoxFaceRoles, kBoxEdgeRoles, {}};
inline constexpr OperationNaming kSphereNaming{
    FeatureKind::Sphere, kSphereFaceRoles, kSphereEdgeRoles, {}};
inline constexpr OperationNaming kCylinderNaming{
    FeatureKind::Cylinder, kCylinderFaceRoles, kCylinderEdgeRoles, {}};

// make_ellipsoid — the probe's family (K1 m3, ADR-0042 D1): the
// sphere's own vocabulary one family over — F = {f_ellipsoid} (the
// one ellipsoidal face, the seam-wired disk of the slit rectangle
// [0,2pi]x[0,pi]); E = {e_seam} (the meridian seam, north -> south,
// the poles the degenerate endpoints that carry no co-edges).
inline constexpr RoleEntry kEllipsoidFaceRoles[1] = {
    {"ellipsoid", RoleForm::Bare, nullptr, nullptr, {}},
};
inline constexpr RoleEntry kEllipsoidEdgeRoles[1] = {
    {"seam", RoleForm::Bare, nullptr, nullptr, {}},
};
inline constexpr OperationNaming kEllipsoidNaming{
    FeatureKind::Ellipsoid, kEllipsoidFaceRoles, kEllipsoidEdgeRoles,
    {}};

// make_cone — the five-dash family's writer (K1 m10, ADR-0046 D1):
// the cylinder's own vocabulary one family over — F = {cone, base}
// (the conical wall, the seam-wired flank; the base disc, the
// cylinder's caps' own pattern), E = {rim1, rim2, seam} (the base
// circle split at the seam meridian and its antipode, the rim
// pair; the seam meridian rim→apex, the apex the degenerate
// endpoint that carries no co-edge — the sphere's pole discipline
// one family over).
inline constexpr RoleEntry kConeFaceRoles[2] = {
    {"cone", RoleForm::Bare, nullptr, nullptr, {}},
    {"base", RoleForm::Bare, nullptr, nullptr, {}},
};
inline constexpr RoleEntry kConeEdgeRoles[3] = {
    {"rim1", RoleForm::Bare, nullptr, nullptr, {}},
    {"rim2", RoleForm::Bare, nullptr, nullptr, {}},
    {"seam", RoleForm::Bare, nullptr, nullptr, {}},
};
inline constexpr OperationNaming kConeNaming{
    FeatureKind::Cone, kConeFaceRoles, kConeEdgeRoles, {}};

// ---------------------------------------------------------------------------
// THE NORMATIVE EXTRUDE ROLE TABLES — ADR-0036 D1 (morso 3, the walk
// roles) + the morse-3 register
// ---------------------------------------------------------------------------
//
// NORMATIVE — ADR-0036 D1; the walk orders are frozen by the goldens
// (extrude.hpp:73-93's numbering tables, the unit-3 pins). These
// tables ARE those walk tables with the vocabulary added: the index
// is the ROW of the role table the path consults, the token the
// ADR's own word for the walk's product. THE VALUES DO NOT MOVE:
// the walk indices the goldens pin are untouched — the names ride
// BESIDE them, stamped in the pass that builds.

// make_prism — FACES (D1: "lat(i) for chain entity i's lateral,
// cap(lo)/cap(hi), the circle special case's single lat(0) wall"):
// the laterals are the CHAIN ENTITIES' own walls (chain-owned: the
// multi-chain group prefixes them, 'c0:lat(i)'); the caps are the
// extruded REGION's two planar lids (feature-owned: no group, in
// any body — the caps' FROM is the sketch's face, not a chain).
inline constexpr RoleEntry kExtFaceRoles[3] = {
    {"lat", RoleForm::ArgIndex, nullptr, nullptr, {},
     RoleOwner::Chain},
    {"cap", RoleForm::ArgWord, "lo", nullptr, {}, RoleOwner::Feature},
    {"cap", RoleForm::ArgWord, "hi", nullptr, {}, RoleOwner::Feature},
};

// make_prism — EDGES: the seam-wired vertical, ADR-0023 §1's own
// e_seam convention (the solid circle's wall and every hole's wall
// are seam-wired — "the pair seam-wired is the materialized form,
// the name is one"): born of the chain's entity, chain-owned with
// the rest ('c1:seam' multi-chain). THE JOINT(i) ROW (G2-u2 m3,
// ADR-0038 D2/D3 — the bill this unit pays, ADR-0036's morse
// registers' "the joints' verticals have no vocabulary row yet"
// redeemed by declaration): the vertical at the chain's joint i —
// entity i's END joint, between lat(i) and lat((i+1) % n) —
// chain-owned (the multi-chain group prefix exactly as lat), the
// genealogy the authored root's (the sketch's entity i — the root
// reference's own form). Its first instance was the subtract's
// crossed corner (the absorbed 'ext#3:joint(3)'); since ADR-0054
// (H2-u6 m7) the extrude stamps it on every contour prism's
// verticals, the same numbering the subtract reads.
// THE RIM ROWS (ADR-0054, H2-u6 m7): rimlo(i) — entity i's contour
// curve at the LOWER lid, between cap(lo) and lat(i); rimhi(i) —
// the same curve at the GREATER lid, between cap(hi) and lat(i).
// lo/hi follow cap(lo)/cap(hi) (the smaller and the greater z),
// whatever the extrusion's direction; chain-owned like the rest.
// The tokens carry no underscore — the grammar's token is
// [a-z][a-z0-9]* (the proposed rim_lo/rim_hi were refused by it;
// the two words are joined instead, declared in the ADR). The rows
// are APPENDED after seam and joint: their indices never move.
// The circle chains' edges — the solid circle's rim halves, the
// holes' closed rims — stay OUTSIDE the vocabulary: they read
// honestly EMPTY, never a guess (the same queue discipline as the
// vertex names, D4; the extension is a table row away when a
// consumer arrives).
inline constexpr RoleEntry kExtEdgeRoles[4] = {
    {"seam",  RoleForm::Bare,     nullptr, nullptr, {}, RoleOwner::Chain},
    {"joint", RoleForm::ArgIndex, nullptr, nullptr, {}, RoleOwner::Chain},
    {"rimlo", RoleForm::ArgIndex, nullptr, nullptr, {}, RoleOwner::Chain},
    {"rimhi", RoleForm::ArgIndex, nullptr, nullptr, {}, RoleOwner::Chain},
};

// The extrude's naming declaration — the sketch operand's roots are
// named by the ROOT REFERENCE below (the tavola's FROM), not by an
// operand binding: the roots are authored data, and D4's buck stops
// there; the subtract's relational roles (the operand-binding
// machinery's first consumer) arrive with their own morso.
inline constexpr OperationNaming kExtNaming{
    FeatureKind::Extrude, kExtFaceRoles, kExtEdgeRoles, {}};

// The extrude's own role-table indices, named for the construction
// sites (D1: the path's components ARE these indices — the sites
// push them beside the walk indices they already hold).
inline constexpr std::uint32_t kExtLatRole = 0;    // faces: lat(i)
inline constexpr std::uint32_t kExtCapLoRole = 1;  // faces: cap(lo)
inline constexpr std::uint32_t kExtCapHiRole = 2;  // faces: cap(hi)
inline constexpr std::uint32_t kExtSeamRole = 0;    // edges: seam
inline constexpr std::uint32_t kExtJointRole = 1;  // edges: joint(i) —
// the vertical at the chain's joint i (G2-u2 m3: the morse
// registers' vocabulary row, landed with the crossed corner; stamped
// by the extrude itself since ADR-0054)
inline constexpr std::uint32_t kExtRimLoRole = 2;  // edges: rimlo(i) —
// entity i's contour curve at the lower lid (ADR-0054)
inline constexpr std::uint32_t kExtRimHiRole = 3;  // edges: rimhi(i) —
// entity i's contour curve at the greater lid (ADR-0054)

// ---------------------------------------------------------------------------
// THE NORMATIVE SUBTRACT ROLE TABLES — ADR-0036 D1 (morso 4, the
// relational roles' first real consumer) + the morse-3 register's
// landing
// ---------------------------------------------------------------------------
//
// NORMATIVE — ADR-0036 D1; the born-edge layout is frozen by the
// exact path's numbering tables (subtract.hpp's NUMBERING block, the
// unit-4 pins) read through the ADR's own grammar:
//
//   the SSI curves   'sub#F:isect[<A-face-name> × <B-entity-name>]@lo|hi'
//                     — the operands PER NAME, in the DECLARED table
//                     order, never reordered (the grammar's own rule);
//                     a LEVELLED relation is its own table row (the
//                     SSI entries' discipline: the entry names the
//                     pair AND the level; the path spends no
//                     component on it).
//   the seam          'sub#F:seam[<B-role>]' — the wall's periodic
//                     identification (ADR-0023's own e_seam
//                     convention), the operand the B entity whose
//                     wall carries it.
//
// THE FACE TABLE IS EMPTY, honestly (D1's own derivation): the exact
// subtract births no faces — the wall is the tool's own lateral
// ABSORBED (re-framed to the window; it keeps its birth name, the
// inheritance the stamping copies), the pierced faces are the
// target's own. An empty span is the honest table; there is no dummy
// row to invent (the same discipline as the extrude's single-seam
// edge table).
//
// THE SLOTS' operand order is the SSI table's own: the TARGET's
// pierced face first (bare — the box's six or the prism target's
// cap(hi), D5.4's own name), the TOOL's wall second (indexed —
// lat(i), the chain entity's own lateral).
inline constexpr OperandSlot kSubIsectSlots[2] = {
    {0, false, RoleForm::Bare},      // the target's pierced face (bare)
    {1, false, RoleForm::ArgIndex},  // the tool's wall (indexed: lat(i))
};
inline constexpr OperandSlot kSubSeamSlots[1] = {
    {1, false, RoleForm::ArgIndex},  // the wall whose seam this is
};
// THE INTRA-BODY SLOTS (G2-u2 m4, ADR-0038 D3 — the blind hole's
// floor rim): the carried cap × the wall, BOTH legs the tool's own
// faces — the slots' forms follow the operands' own entries (the
// cap's face role is ArgWord — cap(lo)/cap(hi), the word riding the
// operand's own path component; the wall's is ArgIndex — lat(i)).
inline constexpr OperandSlot kSubIsectIntraSlots[2] = {
    {0, false, RoleForm::ArgWord},   // the tool's carried cap
    {1, false, RoleForm::ArgIndex},  // the tool's wall
};
inline constexpr RoleEntry kSubEdgeRoles[5] = {
    {"isect", RoleForm::Relational, nullptr, "lo", kSubIsectSlots},
    {"isect", RoleForm::Relational, nullptr, "hi", kSubIsectSlots},
    {"seam",  RoleForm::Relational, nullptr, nullptr, kSubSeamSlots},
    // THE UNLEVELLED ISECT (G2-u2 m3, ADR-0038 D3 — the crossed
    // corner's exit edges, the plane×plane entry): the pair's
    // planes ARE the line, so the level is ABSENT (the overlay's
    // cross-edge elision, ADR-0037 D6's own form). The row APPENDS —
    // the levelled indices are frozen by the goldens and do not
    // move; the frozen bijection's first hit ('isect' -> row 0)
    // is unchanged, the round-trip's levelled knowledge riding leg
    // 2 as the morse-4 register already pins for the @lo/@hi pair.
    {"isect", RoleForm::Relational, nullptr, nullptr, kSubIsectSlots},
    // THE INTRA-BODY ISECT (G2-u2 m4, ADR-0038 D3 — the blind
    // hole's floor rim): the carried cap × the wall of the SAME
    // body — the grammar's FIRST intra-body row (the same operand
    // twice; the level ABSENT: the cap's plane IS the level — the
    // same elision the exit edges taught). The legs are the TOOL's
    // own cap (the cap's face role, ArgWord: cap(lo)/cap(hi)) and
    // the tool's wall (indexed: lat(0)) — the slots' operand
    // indices address the INSTANCE's bindings, which the stamping
    // site builds with BOTH legs bound to the tool. The row
    // APPENDS again — the m3's indices stay frozen.
    {"isect", RoleForm::Relational, nullptr, nullptr,
     kSubIsectIntraSlots},
};

// The subtract's TYPE-level declaration: the operand bindings are
// INSTANCE data (the operands' feature ids flow from their own
// stamped ShapeIds; their tables are the caller's naming context —
// subtract.hpp's SubtractNaming), so the static declaration binds
// NONE; the stamping site builds the pair in the pass that builds.
inline constexpr OperationNaming kSubNaming{
    FeatureKind::Subtract, {}, kSubEdgeRoles, {}};

// The subtract's own role-table indices, named for the stamping
// sites (the levelled entries' own rows: the rim at @lo, the rim at
// @hi, the seam).
inline constexpr std::uint32_t kSubIsectLoRole = 0;  // edges: isect@lo
inline constexpr std::uint32_t kSubIsectHiRole = 1;  // edges: isect@hi
inline constexpr std::uint32_t kSubSeamRole = 2;     // edges: seam
inline constexpr std::uint32_t kSubIsectRole = 3;    // edges: isect (the
// UNLEVELLED row — the exit edges, the pair's planes ARE the line;
// G2-u2 m3)
inline constexpr std::uint32_t kSubIsectIntraRole = 4;  // edges: isect
// (the INTRA-BODY row — the carried cap × the wall of the same
// body, the blind hole's floor rim, the level absent: the cap's
// plane IS the level; G2-u2 m4)

// ---------------------------------------------------------------------------
// THE NORMATIVE FILLET ROLE TABLES — ADR-0039 D3 (G2-u3 m2, the
// cylindrical flank's landing; the grammar's `fil` kind)
// ---------------------------------------------------------------------------
//
// NORMATIVE — ADR-0039 D3; the born layout is frozen by the m2
// goldens (fillet.hpp's NUMBERING block, the unit tests' pins) read
// through the grammar the mothers declared (ADR-0036 D1, amended by
// the same-feature sentence at 0039's acceptance):
//
//   the flank        'fil#F:flank[<face-A> × <face-B>]'
//                     — the ONE born face: the swept envelope's
//                     patch. The operands are the referenced edge's
//                     two adjacent faces IN THE EDGE'S OWN DECLARED
//                     CO-EDGE ORDER (the shell's face order at the
//                     edge — deterministic, input-order-independent;
//                     the guide case: fil#2:flank[box#1:back ×
//                     box#1:right], the edge 10's first co-edge
//                     sitting on face 3).
//   the tangent
//   wires           'fil#F:isect[<the landing face> × <the flank>]'
//                     — the SSI isect grammar, THE LEVEL ABSENT:
//                     the tangency IS the level (the m3/m4 elisions'
//                     own form — "the pair's planes ARE the line",
//                     "the cap's plane IS the level"). The landing
//                     face is the adjacent face the tangent line
//                     retires (the guide case: fil#2:isect[box#1:back
//                     × fil#2:flank[box#1:back × box#1:right]] and
//                     the right-face twin).
//
// THE SAME-FEATURE EXTENSION (ADR-0036 D1's amendment, landed with
// this table): the isect's SECOND operand is the flank — a row of
// the SAME feature, born EARLIER in the construction's own walk
// (the surface before its trimming curves). The reference is
// acyclic (the construction is a DAG: the flank renders through the
// BODY's binding alone, never back through the isect); the rule's
// purpose (finiteness, acyclicity) is preserved; the stamping site
// builds the self-binding in the pass that builds.
//
// THE SEAT LEFT EMPTY, honestly (the m2 vocabulary's boundary): the
// box class's flank is a BOUNDED QUARTER PATCH — no seam (a periodic
// closure the rim class's torus will carry, m3's row); the two
// quarter arcs (the end faces' trimming curves) read honestly
// UNNAMED (the extrude's walk edges' own precedent) — the isect
// grammar names the CONTACT curves (the tangent lines), and the
// arcs are the flank's boundary at the caps' planes, not ball
// contacts.
//
// THE SLOT FORMS are advisory to the renderer (the operand's own
// table drives its leg's render): Bare covers the m2 body (the
// factory box's faces); the orthogonal prism joints — the class's
// registered next instance (ADR-0039 D1.1's formula) — will bind
// ArgIndex legs (lat(i)) when their first consumer lands.
inline constexpr OperandSlot kFilFlankSlots[2] = {
    {0, false, RoleForm::Bare},  // the edge's first-co-edge face
    {0, false, RoleForm::Bare},  // the second (the shell's order)
};
// THE RIM FLANK'S SLOTS (G2-u3 m3, ADR-0039 D1.2): the blind body's
// two face creators need TWO bindings - the pierced face (the box's
// tables, bare: top) and the wall (the extrude's tables, indexed:
// lat(i)) - the same row-per-class pattern the subtract's four
// isect rows practice. The flank row APPENDS; the m2 row's index
// stays frozen by the m2 goldens.
inline constexpr OperandSlot kFilFlankRimSlots[2] = {
    {0, false, RoleForm::Bare},      // the pierced face (bare: top)
    {1, false, RoleForm::ArgIndex},  // the wall (indexed: lat(i))
};
inline constexpr OperandSlot kFilIsectSlots[2] = {
    {0, false, RoleForm::Bare},  // the landing face (the adjacent)
    {1, false, RoleForm::Bare},  // the flank — the SAME feature's
                                 // born face (the same-feature
                                 // extension, born earlier)
};
// The rim class's two tangent wires (G2-u3 m3): the plane contact
// lands on the pierced face (bare), the wall contact on the wall
// (indexed) - one row each, the level ABSENT both times.
inline constexpr OperandSlot kFilIsectPlaneSlots[2] = {
    {0, false, RoleForm::Bare},      // the pierced landing (top)
    {2, false, RoleForm::Bare},      // the flank (the same feature)
};
inline constexpr OperandSlot kFilIsectWallSlots[2] = {
    {1, false, RoleForm::ArgIndex},  // the wall landing (lat(i))
    {2, false, RoleForm::Bare},      // the flank (the same feature)
};
// THE COAXIAL WIRE'S SLOTS (G5 m3, ADR-0043 D2.5: 'fil#F:isect[
// fil#F:corner[...] x fil#F:flank[...]]' — the corner sphere's
// contact arcs): BOTH legs are the fillet's OWN born faces (the
// corner and the flank ride the same-feature operand, never the
// body's tables) — the level absent like every isect (the coaxial
// tangency IS the level). The row APPENDS after the rim's.
inline constexpr OperandSlot kFilIsectCoaxSlots[2] = {
    {1, false, RoleForm::Bare},  // the corner sphere (the same
                                 // feature's born face)
    {1, false, RoleForm::Bare},  // the flank (the same feature)
};
inline constexpr OperandSlot kFilSeamSlots[1] = {
    {2, false, RoleForm::Bare},  // the flank itself — the seam
                                 // is the flank's own (G2-u3 m3: the
                                 // periodic closure the box class's
                                 // bounded patch never carries)
};
// THE CORNER SPHERE'S SLOTS (G5 m3, ADR-0043 D2.5 — "l'estensione è
// UN ruolo nuovo"): the corner act's born sphere names its THREE
// adjacent planes in the picker's own order — the first the
// reference edge's first face, then its second, then the corner's
// third plane (the one the requested edge does not border). All
// bare: the box family's faces are the factory's own (the m2
// flank's own precedent), the row APPENDS after the rim's — the m2
// indices stay frozen by the m2 goldens.
inline constexpr OperandSlot kFilCornerSlots[3] = {
    {0, false, RoleForm::Bare},  // the reference edge's first face
    {0, false, RoleForm::Bare},  // its second (the co-edge order)
    {0, false, RoleForm::Bare},  // the corner's third plane
};
inline constexpr RoleEntry kFilletFaceRoles[3] = {
    {"flank", RoleForm::Relational, nullptr, nullptr, kFilFlankSlots},
    // The rim flank (G2-u3 m3): the pierced face x the wall, the
    // same token, its own slots - the row APPENDS, the m2 index
    // frozen (the subtract's own four-isect pattern).
    {"flank", RoleForm::Relational, nullptr, nullptr,
     kFilFlankRimSlots},
    // The corner sphere (G5 m3, ADR-0043 D2.5): 'fil#F:corner[<A> ×
    // <B> × <C>]' — the three adjacent planes, the creator the
    // fillet that birthed it. The row APPENDS; the flank rows'
    // indices stay frozen by their own goldens.
    {"corner", RoleForm::Relational, nullptr, nullptr,
     kFilCornerSlots},
};
inline constexpr RoleEntry kFilletEdgeRoles[5] = {
    {"isect", RoleForm::Relational, nullptr, nullptr, kFilIsectSlots},
    {"seam", RoleForm::Relational, nullptr, nullptr,
     kFilSeamSlots},  // the flank's own seam (G2-u3 m3, ADR-0039
                      // D3: the sub's seam form, the same-feature
                      // operand riding the same extension)
    // The rim class's two tangent wires (G2-u3 m3): the level
    // ABSENT both times (the tangency IS the level).
    {"isect", RoleForm::Relational, nullptr, nullptr,
     kFilIsectPlaneSlots},
    {"isect", RoleForm::Relational, nullptr, nullptr,
     kFilIsectWallSlots},
    // The corner act's coaxial wires (G5 m3, ADR-0043 D2.5): the
    // sphere's contact arcs, both legs the fillet's own (the
    // level absent — the coaxial tangency IS the level).
    {"isect", RoleForm::Relational, nullptr, nullptr,
     kFilIsectCoaxSlots},
};

// The fillet's TYPE-level declaration: the operand bindings are
// INSTANCE data (the body's feature id and table flow from the
// caller's naming context; the flank's self-binding is built by the
// stamping site), so the static declaration binds NONE — the
// subtract's own pattern.
inline constexpr OperationNaming kFilletNaming{
    FeatureKind::Fillet, kFilletFaceRoles, kFilletEdgeRoles, {}};

// The fillet's own role-table indices, named for the stamping site.
inline constexpr std::uint32_t kFilFlankRole = 0;  // faces: flank
inline constexpr std::uint32_t kFilIsectRole = 0;  // edges: isect (the
// tangent wires, the level absent — the tangency IS the level)
inline constexpr std::uint32_t kFilSeamRole = 1;   // edges: the flank's
// own seam (G2-u3 m3, ADR-0039 D3: 'fil#F:seam[<the flank>]' —
// the level absent like every isect, the sub's seam form)
inline constexpr std::uint32_t kFilFlankRimRole = 1;  // faces: the rim
// flank (G2-u3 m3: the m2's flank row 0 stays frozen, the rim row
// APPENDS - the subtract's own pattern)
inline constexpr std::uint32_t kFilIsectPlaneRole = 2;  // edges: the
// plane contact's wire (the pierced landing, bare)
inline constexpr std::uint32_t kFilIsectWallRole = 3;   // edges: the
// wall contact's wire (the wall landing, indexed)
inline constexpr std::uint32_t kFilCornerRole = 2;  // faces: the corner
// sphere (G5 m3, ADR-0043 D2.5: 'fil#F:corner[<A> × <B> × <C>]' —
// the three adjacent planes in the picker's order; the flank rows'
// indices stay frozen)
inline constexpr std::uint32_t kFilIsectCoaxRole = 4;  // edges: the
// corner act's coaxial wires (G5 m3: the sphere's contact arcs,
// corner × flank, both the fillet's own — the rim rows' indices
// stay frozen)

// ---------------------------------------------------------------------------
// THE CHAMFER'S ROLE TABLES (ADR-0045 D3, G6 m1: the flat bevel — the
// second feature that substitutes). The rows APPEND after the whole
// fillet block: the fillet's indices stay frozen by its own goldens,
// and the chamfer's tables live in their own section — one kind, its
// own tables, the m2 flank's own pattern verbatim (the token BEVEL a
// NEW role for a NEW geometry, never an overload of the cylinder's
// flank: the same discipline that named the sphere's 'corner').
//
// The bevel's slots: BOTH legs the referenced edge's adjacent faces,
// in the edge's own declared co-edge order (the shell's order) —
// rendered through the OPERAND's binding (the carrier's tables, bare:
// the box family's faces are the factory's own).
inline constexpr OperandSlot kCheBevelSlots[2] = {
    {0, false, RoleForm::Bare},  // the edge's first-co-edge face
    {0, false, RoleForm::Bare},  // the second (the shell's order)
};
// The setback wires' slots (the isect form, the level ABSENT — the
// setback IS the line, the m3/m4 elisions' own form): the landing
// face (the adjacent the wire retires) via the carrier's binding,
// the bevel via the SAME-FEATURE self-binding (the extension
// ADR-0039 bought for the flank's wires, born earlier in the walk).
inline constexpr OperandSlot kCheIsectSlots[2] = {
    {0, false, RoleForm::Bare},  // the landing face (the adjacent)
    {1, false, RoleForm::Bare},  // the bevel — the SAME feature's
                                 // born face (the same-feature
                                 // extension, born earlier)
};
inline constexpr RoleEntry kChamferFaceRoles[1] = {
    {"bevel", RoleForm::Relational, nullptr, nullptr, kCheBevelSlots},
};
// The corner act's miter wires (G6 m3, ADR-0045 D4.2/D3): the row
// APPENDS after the isect — the m1/m2 indices stay frozen by their
// own goldens, and the miter is a NEW animal (the bevel×bevel
// concurrence at the corner vertex, never a landing face's
// retreat). Both legs are BEVEL refs — the carrier's vertical
// bevel and the act's own ring bevel (or the act's two ring
// bevels) — rendered through the SAME-FEATURE binding (the
// extension ADR-0039 bought, the fillet's coaxial wires' own
// pattern: the nested bevel renders under the act's table, its
// box-face legs through the carrier's binding).
inline constexpr OperandSlot kCheMiterSlots[2] = {
    {1, false, RoleForm::Bare},  // the first bevel of the pair
    {1, false, RoleForm::Bare},  // the second (the act's own
                                 // declared order)
};
inline constexpr RoleEntry kChamferEdgeRoles[2] = {
    {"isect", RoleForm::Relational, nullptr, nullptr, kCheIsectSlots},
    {"miter", RoleForm::Relational, nullptr, nullptr, kCheMiterSlots},
};

// The chamfer's TYPE-level declaration: the operand bindings are
// INSTANCE data (the carrier's feature id and table flow from the
// caller's naming context; the bevel's self-binding is built by the
// stamping site) — the fillet's own pattern.
inline constexpr OperationNaming kChamferNaming{
    FeatureKind::Chamfer, kChamferFaceRoles, kChamferEdgeRoles, {}};

// The chamfer's own role-table indices, named for the stamping site.
inline constexpr std::uint32_t kCheBevelRole = 0;  // faces: bevel
inline constexpr std::uint32_t kCheIsectRole = 0;  // edges: isect (the
// setback wires, the level absent — the setback IS the line)
inline constexpr std::uint32_t kCheMiterRole = 1;  // edges: miter (the
// corner act's bevel×bevel wires, G6 m3 — the concurrence at the
// miter vertex, the level absent as ever)

// ---------------------------------------------------------------------------
// THE ROOT REFERENCE — the authored roots the tavola's FROM names
// (ADR-0036 D4 + the morse-3 register)
// ---------------------------------------------------------------------------

// What a FROM points at (D4: the buck stops at authored data):
// a sketch CHAIN ENTITY — the root — or the sketch's FACE, the
// extruded region (the caps' own parent; the region is the sketch's
// single output, and the caps' genealogy names it, not the chains
// that bound it).
enum class RootKind : std::uint8_t {
    Entity,  // a sketch chain entity (the authored root)
    Face     // the sketch's face — the extruded region
};

// One authored-root reference: the sketch's own feature, the kind,
// and — for the entity roots — the SKETCH's own address (the
// chain's authored position, the entity's position in the chain:
// "the chain position IS the root name", and an add-at-end edit
// shifts NOTHING). The extrude's construction GROUP (the outer
// first) is a different index that happens to coincide when the
// outer is the sketch's chain 0 — the root always speaks the
// sketch's own layout, the authored data's own order.
struct RootRef {
    geometry::FeatureId feature{};
    RootKind kind{RootKind::Entity};
    std::uint32_t chain{0};
    std::uint32_t entity{0};

    // Structural equality (the house pattern, defaulted): two
    // references are the same root iff they point at the same
    // authored thing — never the render's string.
    constexpr bool operator==(const RootRef&) const noexcept = default;
};

// render_root — the root reference's canonical render, ONE direction
// (the grammar block above): 'sk#2:0' (the single-chain sketch's
// entity 0), 'sk#2:c1:0' (the multi-chain sketch's chain 1, entity
// 0 — the chain component ONLY when the sketch itself is
// multi-chain), 'sk#2:face' (the region). `sketch_multi_chain` is
// the SKETCH's own chain count's verdict (chains.size() > 1) — the
// caller holds the sketch; the reference itself is pure structure,
// never state. Strings and integers only (ADR-0014 trivially
// honored); never parsed, never compared as a string.
std::string render_root(const RootRef& root, bool sketch_multi_chain);

// ---------------------------------------------------------------------------
// THE CANONICAL RENDER — structure -> string, ONE direction
// ---------------------------------------------------------------------------

// render_name — the canonical render of a ShapeId's (FeatureId,
// SubshapeRef) pair under the operation's declared role table.
//
// PURE: a function of its three arguments and nothing else — no
// state, no memoization, no environment; the same triple renders
// the same bytes on every call, every platform (ADR-0014 honored
// trivially: strings and integers only). The factories call it in
// the pass that builds (the name is computed at materialization,
// zero extra passes); the tests call it to pin the goldens.
//
// LOUD on disagreement, the P2 culture: an empty or over-deep path,
// an index outside the declared table, a path that leaves
// components unconsumed, an operand slot the registry does not
// bind, an operand entry whose form disagrees with the slot's
// declaration — each throws std::invalid_argument naming the index,
// the table and the remedy. A silent wrong render would be a name
// that lies; this kernel's names do not lie.
std::string render_name(const geometry::FeatureId& feature,
                        const geometry::SubshapeRef& ref,
                        const RoleRegistry& registry);

// The role tables' own frozen bijection, the VOCABULARY reverse:
// the token's index in the declared table (the round-trip's name ->
// SubshapeRef leg — a table lookup, ONE word, never a string
// parser; the full name never crosses back). Returns the index, or
// throws std::invalid_argument naming the token and the table when
// the token is not the table's own (a foreign token is a caller
// bug, loud).
std::uint32_t role_index_of(std::span<const RoleEntry> roles,
                            const std::string& token);

} // namespace CAD_0::brep::naming
