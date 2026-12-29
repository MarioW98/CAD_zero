// core/brep/include/CAD_0/brep/topology.hpp
//
// B-Rep topology — radial-edge structure (Weiler 1986, see ADR-0012).
//
// The full entity set, ownership rules, ID scheme, radial-edge population
// contract, and Euler invariant are documented in ADR-0021. This header
// is the canonical declaration; the implementation of the post-pass
// helpers lives in core/brep/src/topology.cpp.
//
#pragma once

#include "CAD_0/math/vec.hpp"
#include "CAD_0/math/bbox.hpp"
#include "CAD_0/math/tolerance.hpp"
#include "CAD_0/brep/pcurve.hpp"
// The naming ABI (ADR-0005, as amended by ADR-0036 D1): the ShapeId
// the naming morsi populate on the entities — a leaf header (no
// brep dependency on its side), included here so Face/Edge carry
// the identity beside the address.
#include "CAD_0/geometry/shape_id.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace CAD_0::brep {

class Vertex;
class Edge;
class CoEdge;
class Loop;
class Face;
class Shell;
class Solid;
class BRepBody;

using VertexId = std::uint64_t;
using EdgeId = std::uint64_t;
using FaceId = std::uint64_t;
using ShellId = std::uint64_t;

// ---------------------------------------------------------------------------
// Layer-2 honesty — tolerance + provenance (ADR-0032 D2.4 + D8)
// ---------------------------------------------------------------------------
//
// Every curve-carrying entity (vertex, edge, face) declares whether
// its geometry is exact mathematics or a sample within a declared
// linear bound. "Is this edge exact?" is a QUERY, not an
// investigation — the field is the enforcement point:
//
//   * factories write exact (closed forms, tolerance 0) — the
//     default below, which is the mathematical ideal of a
//     constructed point;
//   * the faceted bridge writes approximated with the grid tolerance
//     it already declares (ADR-0026's declared-error culture, now a
//     first-class field);
//   * the booleans propagate the worst of their operands — a
//     fragment of an approximated operand is a sample's descendant;
//     the tolerance is inherited, never diluted;
//   * no code path, UI surface, or export may present approximated
//     geometry as exact (D8) — checked by tests, per path.
//
// The default is exact/0 deliberately: an ideal constructed point
// needs no declaration, while a SAMPLING path must declare its bound
// — the burden sits on the path that would otherwise lie, and the
// per-path tests are the discipline that keeps it there.
enum class Provenance : std::uint8_t {
    Exact,        // closed-form mathematics; linear tolerance 0 by pairing
    Approximated  // a sample within the declared linear tolerance (mm)
};

// The paired record: provenance kind + linear tolerance bound (mm —
// the ToleranceAccumulator precedent of ADR-0004's math layer; the
// kind is always Linear here, so a raw double carries it without a
// redundant kind field).
struct ProvenanceInfo {
    Provenance kind{Provenance::Exact};
    double linear_tolerance{0.0};  // mm; 0 iff Exact — validated

    ProvenanceInfo() = default;

    // Validates the pairing (the house's construction-time
    // discipline — loud, never a silent clamp):
    //   * Approximated demands a finite tolerance > 0: a sample with
    //     a zero or non-finite bound would claim an exactness it does
    //     not have — the lie this field exists to prevent;
    //   * Exact demands tolerance == 0: the pairing IS the contract
    //     (exact | approximated(tol), never a fuzzy middle).
    // Throws std::invalid_argument naming the remedy.
    ProvenanceInfo(Provenance k, double tol);

    static ProvenanceInfo exact() noexcept { return {}; }
    static ProvenanceInfo approximated(double tol) {
        return ProvenanceInfo(Provenance::Approximated, tol);
    }

    bool is_exact() const noexcept { return kind == Provenance::Exact; }
};

// ---------------------------------------------------------------------------
// Per-subshape tolerance (S13)
// ---------------------------------------------------------------------------
//
// Vertex, Edge and Face each carry the acceptance band an operation may
// spend on them (mm) — the product kernels' per-subshape tolerance. The
// default is the band the kernel already decided with, the S10 section
// band (ADR-0050); a path declares its own through set_tolerance (finite,
// > 0, or std::invalid_argument — loud, never a silent clamp). The band
// of a PAIR is the MAX of the two (effective_tolerance below): the looser
// declaration wins, never the average. Distinct from
// ProvenanceInfo::linear_tolerance, which states what an approximated
// geometry IS; this states what an operation may ACCEPT on the subshape.
inline constexpr double kDefaultSubshapeTolerance = 1e-7; // mm, ADR-0050

// The band of a pair of subshapes: the maximum of their tolerances.
template <class A, class B>
double effective_tolerance(const A& a, const B& b) noexcept {
    return std::max(a.tolerance(), b.tolerance());
}

// The one validation every set_tolerance shares (topology.cpp): throws
// std::invalid_argument naming the entity and the remedy.
void validate_subshape_tolerance(double t, const char* entity);

// Vertex — a 3D point with an ID
//
// H1 (ADR-0034): the position is DOUBLE — the exact path's stored
// geometry. The display/mesh boundary converts, one direction,
// declared at its site; nothing converts back silently.
class Vertex {
public:
    Vertex() = default;
    explicit Vertex(math::Vec3d pos) : position_(pos) {}
    const math::Vec3d& position() const noexcept { return position_; }
    void set_position(math::Vec3d p) noexcept { position_ = p; }
    VertexId id() const noexcept { return id_; }
    void set_id(VertexId id) noexcept { id_ = id; }
    // Layer-2 (ADR-0032 D2.4): exact/0 unless a sampling path
    // declares its bound.
    const ProvenanceInfo& provenance() const noexcept { return provenance_; }
    void set_provenance(ProvenanceInfo p) noexcept { provenance_ = p; }
    // The per-subshape tolerance (S13): the band this vertex accepts,
    // kDefaultSubshapeTolerance until a path declares its own.
    double tolerance() const noexcept { return tolerance_; }
    void set_tolerance(double t) { validate_subshape_tolerance(t, "Vertex"); tolerance_ = t; }
private:
    math::Vec3d position_{};
    VertexId id_{0};
    ProvenanceInfo provenance_{};
    double tolerance_{kDefaultSubshapeTolerance};
};

// Edge — connects two vertices, has radial co-edges.
//
// `coedges_` is the radial-edge list mandated by ADR-0012 §Decision.
// The pointers are **non-owning** (ADR-0021 §3): each CoEdge is owned
// by the Loop that uses it. `link_radial_edges(BRepBody&)` is the only
// sanctioned way to populate this list (ADR-0021 §4).
//
// The list stores `const CoEdge*` because the Edge never mutates the
// CoEdge instances it references — it only reads them (for orientation,
// adjacency queries, future radial walking). The owning Loop retains
// exclusive mutation rights.
class Edge {
public:
    Edge() = default;
    Edge(VertexId v0, VertexId v1) : v_{v0, v1} {}
    VertexId vertex(int i) const noexcept { return v_[i]; }
    void set_vertex(int i, VertexId vid) noexcept { v_[i] = vid; }
    EdgeId id() const noexcept { return id_; }
    void set_id(EdgeId id) noexcept { id_ = id; }
    const std::vector<const CoEdge*>& coedges() const noexcept { return coedges_; }
    void add_coedge(const CoEdge* ce) { coedges_.push_back(ce); }
    void clear_coedges() noexcept { coedges_.clear(); }
    bool is_manifold() const noexcept { return coedges_.size() == 2; }
    // Layer-2 (ADR-0032 D2.4 + D8): "is this edge exact?" — the
    // query the exact-kernel rungs consume.
    const ProvenanceInfo& provenance() const noexcept { return provenance_; }
    void set_provenance(ProvenanceInfo p) noexcept { provenance_ = p; }
    // The per-subshape tolerance (S13): the band this edge accepts.
    double tolerance() const noexcept { return tolerance_; }
    void set_tolerance(double t) { validate_subshape_tolerance(t, "Edge"); tolerance_ = t; }

    // The NAME (ADR-0036 D1, H2-u6 morso 2): the entity's identity
    // BESIDE its address — the ShapeId (structure: creating feature
    // + path of indices into the declared role tables + generation)
    // and its canonical render, stamped at materialization by the
    // site that owns the table. Additive, defaulted: an entity no
    // path named reads the default id and the EMPTY name — honestly
    // unnamed (the faceted world, the booleans' born entities until
    // their morso, the classes outside v1's tables), never a guess.
    // Equality, hash and comparison are STRUCTURAL (ShapeId's own
    // operators); the string serves the register, the report and
    // the human. The address plan is INTACT (D1's split): every
    // existing golden, count and positional query is untouched.
    const geometry::ShapeId& shape_id() const noexcept {
        return shape_id_;
    }
    void set_shape_id(geometry::ShapeId id) noexcept { shape_id_ = id; }
    const std::string& name() const noexcept { return name_; }
    void set_name(std::string n) noexcept { name_ = std::move(n); }

private:
    VertexId v_[2]{0, 0};
    EdgeId id_{0};
    std::vector<const CoEdge*> coedges_;  // ADR-0012 radial-edge list; ADR-0021 ownership
    ProvenanceInfo provenance_{};
    double tolerance_{kDefaultSubshapeTolerance};
    geometry::ShapeId shape_id_{};
    std::string name_{};
};

// CoEdge — oriented use of an Edge within a Loop
class CoEdge {
public:
    CoEdge() = default;
    CoEdge(EdgeId edge, bool reversed) : edge_(edge), reversed_(reversed) {}
    EdgeId edge() const noexcept { return edge_; }
    void set_edge(EdgeId e) noexcept { edge_ = e; }
    bool reversed() const noexcept { return reversed_; }
    void set_reversed(bool r) noexcept { reversed_ = r; }
    VertexId start_vertex(const std::vector<Edge>& edges) const;
    VertexId end_vertex(const std::vector<Edge>& edges) const;

    // The p-curve (ADR-0032 D2.2, as amended by ADR-0035 D4): this
    // co-edge's use of its edge, typed in the OWNING face's surface
    // parameter domain, alongside the 3D edge reference above — the
    // pair that defines an exact B-Rep. The type is the BREP
    // parametric domain's OWN double vocabulary (pcurve.hpp, one
    // opinion PER WORLD since morso 3: the sketch kernel's float set
    // stays the sketch world's; the only bridge is the one-direction
    // pcurve_from_sketch, at the extrude caps' frontier). The
    // mirrored construction rules keep a trimming loop and the chain
    // that produced it in the same mathematics — they cannot diverge
    // in either world. Conventions (direction, region side, faceted
    // world) are pinned in pcurve.hpp.
    //
    // Returns nullptr when the co-edge carries no p-curve — the
    // faceted world (bridge output, plane-per-triangle) never does;
    // the provenance field distinguishes the worlds, never a guess.
    // Unit 1 plants the field: no existing path writes a p-curve
    // (the writers arrive with G1 units 3–4), and a test pins that.
    const PCurve* p_curve() const noexcept {
        return p_curve_ ? &*p_curve_ : nullptr;
    }
    void set_p_curve(PCurve c) noexcept { p_curve_ = std::move(c); }

private:
    EdgeId edge_{0};
    bool reversed_{false};
    std::optional<PCurve> p_curve_{};  // ADR-0032 D2.2; empty in the faceted world
};

// Loop — closed sequence of co-edges bounding a face
class Loop {
public:
    Loop() = default;
    const std::vector<CoEdge>& coedges() const noexcept { return coedges_; }
    void add_coedge(CoEdge ce) { coedges_.push_back(std::move(ce)); }
    bool is_outer() const noexcept { return is_outer_; }
    void set_outer(bool outer) noexcept { is_outer_ = outer; }
private:
    std::vector<CoEdge> coedges_;
    bool is_outer_{true};
};

// SurfaceGeometry — abstract base for analytic surfaces
//
// H1 (ADR-0034) THE TYPED DISPATCH: the family is a TYPED ENUM (a
// typo in a case label is a compile error), and the concrete-class
// payload extraction is the classic VISITOR below — no string
// comparison, no dynamic_cast chains anywhere in the exact path.
// type_name() is DERIVED from family() through one switch
// (family_name, topology.cpp): the string keeps serving the messages
// and the reports, and can no longer drift from the truth.
enum class SurfaceFamily : std::uint8_t {
    None,     // no surface on the face
    Plane,
    Cylinder, // both placements (the class split carries the placement)
    Sphere,
    Cone,
    Torus,
    Ellipsoid, // the spheroid of revolution (K1 m3, ADR-0042): the
               // probe's family — the first to enter under ADR-0041's
               // protocol, the sphere's one-parameter generalization
    Unknown   // a subclass the vocabulary does not know (future/foreign)
};

// The single naming authority: family -> string, one switch, topology.cpp.
const char* family_name(SurfaceFamily f) noexcept;

class PlaneSurface;
class CylinderSurface;
class CylinderZSurface;
class SphereSurface;
class ConeSurface;
class TorusSurface;
class TorusZSurface;
class EllipsoidSurface;
// The general fillet's ring flanks (G5 m1, ADR-0043 D2.1): the X
// and Y placements of the cylinder family — the same mathematics
// one axis under CylinderZ, the flank writer's own classes (the
// TorusZ precedent: the family class and the writer class side by
// side).
class CylinderXSurface;
class CylinderYSurface;

// The surface visitor: typed overloads, one per concrete class. A
// handler that implements the wrong class name does not compile;
// families a handler does not care about fall through to unhandled()
// (override for the loud default).
class SurfaceVisitor {
public:
    virtual ~SurfaceVisitor() = default;
    virtual void visit(const PlaneSurface&) { unhandled(); }
    virtual void visit(const CylinderSurface&) { unhandled(); }
    virtual void visit(const CylinderZSurface&) { unhandled(); }
    virtual void visit(const SphereSurface&) { unhandled(); }
    virtual void visit(const ConeSurface&) { unhandled(); }
    virtual void visit(const TorusSurface&) { unhandled(); }
    // The Z-axis torus writer (G2-u3 m3, ADR-0039 D1.2): the flank's
    // own class, right-handed from birth like every analytic frame.
    virtual void visit(const TorusZSurface&) { unhandled(); }
    // The probe's family (K1 m3, ADR-0042): the spheroid — the first
    // class born under the family protocol, right-handed by the
    // sphere's own e1 = e0 x pole construction.
    virtual void visit(const EllipsoidSurface&) { unhandled(); }
    // The general fillet's ring flanks (G5 m1, ADR-0043 D2.1): the
    // X and Y cylinder placements — right-handed by the constructor's
    // own e1 = axis x e0 derivation, the chirality not a knob.
    virtual void visit(const CylinderXSurface&) { unhandled(); }
    virtual void visit(const CylinderYSurface&) { unhandled(); }
protected:
    virtual void unhandled() {}
};

class SurfaceGeometry {
public:
    virtual ~SurfaceGeometry() = default;
    // H1 (ADR-0034): the exact path's arithmetic is double — the
    // parameters, the evaluated points, the normals, the bounds.
    virtual math::Vec3d evaluate(double u, double v) const = 0;
    virtual math::Vec3d normal(double u, double v) const = 0;
    virtual SurfaceFamily family() const = 0;
    virtual void accept(SurfaceVisitor& v) const = 0;
    // Derived from family() through family_name(): one naming
    // authority, typo-proof (ADR-0034 D3).
    virtual const char* type_name() const {
        return family_name(family());
    }
    virtual math::Bboxd bounds() const = 0;
};

// Face — bounded region of a surface
class Face {
public:
    Face() = default;
    explicit Face(std::shared_ptr<SurfaceGeometry> surf) : surface_(std::move(surf)) {}
    const SurfaceGeometry* surface() const noexcept { return surface_.get(); }
    void set_surface(std::shared_ptr<SurfaceGeometry> surf) { surface_ = std::move(surf); }
    const std::vector<Loop>& loops() const noexcept { return loops_; }
    void add_loop(Loop loop) { loops_.push_back(std::move(loop)); }
    FaceId id() const noexcept { return id_; }
    void set_id(FaceId id) noexcept { id_ = id; }
    bool forward() const noexcept { return forward_; }
    void set_forward(bool f) noexcept { forward_ = f; }
    // Layer-2 (ADR-0032 D2.4 + D8): a faceted face declares its
    // sampling bound; an analytic face reads exact/0.
    const ProvenanceInfo& provenance() const noexcept { return provenance_; }
    void set_provenance(ProvenanceInfo p) noexcept { provenance_ = p; }
    // The per-subshape tolerance (S13): the band this face accepts —
    // the SSI fit reads the PAIR's band (the max of the two faces).
    double tolerance() const noexcept { return tolerance_; }
    void set_tolerance(double t) { validate_subshape_tolerance(t, "Face"); tolerance_ = t; }

    // The NAME (ADR-0036 D1, H2-u6 morso 2): the entity's identity
    // BESIDE its address — the ShapeId (structure: creating feature
    // + path of indices into the declared role tables + generation)
    // and its canonical render, stamped at materialization by the
    // site that owns the table. Additive, defaulted: an entity no
    // path named reads the default id and the EMPTY name — honestly
    // unnamed (the faceted world, the booleans' born entities until
    // their morso, the classes outside v1's tables), never a guess.
    // Equality, hash and comparison are STRUCTURAL (ShapeId's own
    // operators); the string serves the register, the report and
    // the human. The address plan is INTACT (D1's split): every
    // existing golden, count and positional query is untouched.
    const geometry::ShapeId& shape_id() const noexcept {
        return shape_id_;
    }
    void set_shape_id(geometry::ShapeId id) noexcept { shape_id_ = id; }
    const std::string& name() const noexcept { return name_; }
    void set_name(std::string n) noexcept { name_ = std::move(n); }

private:
    std::shared_ptr<SurfaceGeometry> surface_;
    std::vector<Loop> loops_;
    FaceId id_{0};
    bool forward_{true};
    ProvenanceInfo provenance_{};
    double tolerance_{kDefaultSubshapeTolerance};
    geometry::ShapeId shape_id_{};
    std::string name_{};
};

// Shell — set of connected faces
class Shell {
public:
    Shell() = default;
    const std::vector<Face>& faces() const noexcept { return faces_; }
    std::vector<Face>& faces_mut() { return faces_; }
    void add_face(Face face) { faces_.push_back(std::move(face)); }
    ShellId id() const noexcept { return id_; }
    void set_id(ShellId id) noexcept { id_ = id; }
    bool is_closed() const noexcept { return is_closed_; }
    void set_closed(bool c) noexcept { is_closed_ = c; }
private:
    std::vector<Face> faces_;
    ShellId id_{0};
    bool is_closed_{false};
};

// Solid — closed shell forming a volume
class Solid {
public:
    Solid() = default;
    explicit Solid(Shell shell) : shell_(std::move(shell)) {}
    const Shell& shell() const noexcept { return shell_; }
    Shell& shell_mut() { return shell_; }
    void set_shell(Shell shell) { shell_ = std::move(shell); }
private:
    Shell shell_;
};

// BRepBody — public-facing B-Rep body
class BRepBody {
public:
    BRepBody() = default;
    // T1 m2 (ADR-0044 D3.4/D7-m2, accepted 2026-11-16): the body is a
    // GENERATION, and a generation has exactly ONE sanctioned producer
    // of a copy — clone_body() below. The implicit members were the
    // audited hazard: the user-declared destructor below suppressed
    // the implicit moves, so std::move on a body silently selected the
    // COPY — every Edge::coedges_ pointer aliasing the SOURCE's loops,
    // dangling the moment the moved-from temporary died — and the
    // implicit copy assignment could mint unlinked bodies the same
    // way. All four are DELETED, loudly, at compile time: a body is
    // born from a factory or from clone_body(), travels by unique_ptr
    // (the scene's, the fillet chain's, the subtract's own idiom),
    // and dies whole with its node (D3.1). The moves are deleted too,
    // deliberately: a value-move would be a second producer of "the
    // same" generation under a different address, no call site in the
    // tree needs one (bodies move at the pointer level), and rejecting
    // it here turns the audited silent fallback into a compile error.
    BRepBody(const BRepBody&) = delete;
    BRepBody& operator=(const BRepBody&) = delete;
    BRepBody(BRepBody&&) = delete;
    BRepBody& operator=(BRepBody&&) = delete;
    Solid solid;
    std::vector<Vertex> vertices;
    std::vector<Edge> edges;

    std::size_t vertex_count() const noexcept { return vertices.size(); }
    std::size_t edge_count() const noexcept { return edges.size(); }
    std::size_t face_count() const noexcept {
        return solid.shell().faces().size();
    }
    math::Bboxd bounds() const noexcept {
        math::Bboxd b;
        for (const auto& v : vertices) b.expand(v.position());
        return b;
    }
    ~BRepBody() = default;
};

// Inline implementations
inline VertexId CoEdge::start_vertex(const std::vector<Edge>& edges) const {
    if (edge_ >= edges.size()) return 0;
    return reversed_ ? edges[edge_].vertex(1) : edges[edge_].vertex(0);
}
inline VertexId CoEdge::end_vertex(const std::vector<Edge>& edges) const {
    if (edge_ >= edges.size()) return 0;
    return reversed_ ? edges[edge_].vertex(0) : edges[edge_].vertex(1);
}

// ---------------------------------------------------------------------------
// Post-pass helpers — ADR-0021 §4 and §5
// ---------------------------------------------------------------------------

// link_radial_edges — populate Edge::coedges_ from the (Face, Loop, CoEdge)
// hierarchy. Idempotent: clears every edge's radial list before rebuilding.
// Must be called after every body mutation that adds or removes a face
// (factories call it once at the end of construction).
//
// The registered CoEdge* pointers are valid as long as the owning Loop is
// not reallocated (ADR-0021 §3). After this call returns, factories must
// not add further co-edges to existing loops.
void link_radial_edges(BRepBody& body);

// clone_body — THE SANCTIONED COPY (ADR-0044 D3.4, T1 m2): a fully
// independent topology generation in ONE call — the copy-plus-relink
// idiom the scene's copy ctor and the fillet chain have always
// practiced, promoted from a comment to a name. Every value is
// preserved verbatim: geometry, vertex/edge/face ids, ShapeIds,
// names, provenance, p-curves, the solid's own bookkeeping; the
// analytic surfaces stay SHARED (the shared_ptr of immutable values,
// D1's own row). The radial links are rebuilt into the CLONE's own
// Loop storage — no pointer in the clone aliases the source, and the
// source is never touched. The source is VALIDATED first: a co-edge
// referencing an EdgeId outside the source's edge storage is refused
// loudly (std::invalid_argument) — the silent omission of
// link_radial_edges is not inherited by the sanctioned copy, and a
// partially linked body is never returned. Strong guarantee: on
// failure nothing escapes (the exception fires before the clone
// exists). Returns by unique_ptr so the return itself cannot invoke
// any implicit copy or move of the value (they are deleted at the
// class).
std::unique_ptr<BRepBody> clone_body(const BRepBody& src);

// euler_characteristic — χ = V − E + F − H for the body's single
// shell, with H the INNER-LOOP count (inner_loop_count below): every
// loop beyond the first of each face, H = L − F over the total loop
// count L. For a closed manifold solid of disk-faced bodies (H = 0)
// the result is the classical V − E + F (e.g. make_box output: 2).
//
// DERIVATION (ADR-0032 D3, from first principles; Mäntylä 1988
// carries the generalized Euler-Poincaré relation for B-Reps with
// holed faces). A closed surface decomposed into F faces, where face
// f has b(f) boundary loops, has
//
//     χ = V − E + Σ_f (2 − b(f))
//
// — the face-wise characteristics glued along edges and vertices. A
// disk face (one loop) contributes 2 − 1 = 1: the classical
// V − E + F. An ANNULUS face (outer loop + one hole) contributes
// 2 − 2 = 0: a pierced face is not a disk, and counting it as one
// inflates χ by exactly its hole count. With L the total loop count
// and H = L − F the inner-loop count:
//
//     χ = V − E + F − H = 2(S − G)      (Euler-Poincaré, loop term)
//
// THE COUNTEREXAMPLE (why the extension is not optional): the
// annulus as ONE face — outer square loop (4 edges) + inner square
// loop (4 edges) — has V = 8, E = 8, F = 1, H = 1. The disk-faced
// formula reads 8 − 8 + 1 = 1, wrong: an annulus has χ = 0. The
// extended formula reads 8 − 8 + 1 − 1 = 0, right. The guide case's
// subtract produces exactly these holed faces (box minus a
// through-hole: 12V / 17E / 7F / H=2 → χ = 0, genus 1, ADR-0032
// D7.5), agreeing with the faceted report's χ = 0 as it must — same
// topology, better geometry.
//
// BACKWARD COMPATIBILITY (proven by tests, not asserted): every body
// the tree produces today is disk-faced — the bridge's triangles,
// the factories' faces (the seam-wired sphere/cylinder faces are
// disks precisely because the seam wire slits the periodic surface
// open), the booleans' convex fragments — so H = 0 and every
// existing pinned value is unchanged. A periodic surface WITHOUT a
// seam wire (no sanctioned path produces one) would still
// miscount: the seam wire is what makes a periodic face a disk.
//
// The count is POSITIONAL — every loop beyond each face's first,
// independent of Loop::is_outer bookkeeping: a face's boundary
// components are its loops, whatever a flag claims.
//
// Returns a signed 64-bit integer to avoid overflow on large meshes.
std::int64_t euler_characteristic(const BRepBody& body) noexcept;

// inner_loop_count — H, the inner-loop term of the extended
// euler_characteristic: Σ_f max(0, loops(f) − 1). A disk-faced body
// reads 0 (the backward-compatibility proof's own query); the
// annulus reads 1; the guide case's two pierced faces read 2 (one
// inner loop each). Pure integer arithmetic — ADR-0014 honored.
std::int64_t inner_loop_count(const BRepBody& body) noexcept;

// combined_provenance — the worst of two operands' Layer-2 records
// (ADR-0032 D2.4 + D8, hoisted to the post-pass helpers by G1 unit 4
// so the exact subtract and the polygon booleans share ONE
// definition): if ANY entity of either operand is approximated, the
// combination is approximated with the MAXIMUM of the declared
// bounds — a fragment of an approximated operand is a sample's
// descendant; the tolerance is inherited, never diluted, never
// averaged, never silently reset to exact. Both operands fully
// exact → exact. Overstating a bound is conservative honesty;
// understating it is the lie the provenance field exists to prevent.
ProvenanceInfo combined_provenance(const BRepBody& a,
                                    const BRepBody& b);

// loops_are_closed — for every loop of every face, check that the end
// vertex of co-edge i equals the start vertex of co-edge (i+1) mod n.
// Returns false on the first violation. Used by tests as a regression
// guard (ADR-0021 §6).
bool loops_are_closed(const BRepBody& body) noexcept;

// ---------------------------------------------------------------------------
// Query operators — ADR-0022 §2
// ---------------------------------------------------------------------------
//
// Free functions, not methods. Read-only. Pure integer + pointer
// bookkeeping; no floating-point evaluation (ADR-0014 honored).
//
// All return `std::vector` by value; for the MVP scale (cube = 12
// entries, tetrahedron = 6) the copy is trivial. Switch to
// `std::span<const T>` (C++26) when the kernel starts handling real
// CAD bodies (10^4+ edges).
//

// faces_around_edge — the faces that use this edge, in radial order
// (the order in which their co-edges were registered on the edge).
// Empty if `edge_id` is out of range. For a manifold solid, always
// size 2.
std::vector<FaceId> faces_around_edge(const BRepBody& body, EdgeId edge_id);

// edges_around_vertex — the edges incident on this vertex, in no
// particular order. Radial sort needs curve tangents and is deferred
// to Phase D step (c).
std::vector<EdgeId> edges_around_vertex(const BRepBody& body, VertexId vertex_id);

// faces_around_vertex — the faces touching this vertex, deduplicated.
// Order matches the edge incidence order (each edge contributes its
// face set in turn).
std::vector<FaceId> faces_around_vertex(const BRepBody& body, VertexId vertex_id);

// opposite_coedge — for a manifold edge, the other co-edge on the same
// edge. Returns nullptr if the edge is non-manifold (3+ co-edges) or
// the input co-edge is not registered radially on its edge.
//
// For non-manifold edges the function returns the first non-input
// entry in radial order; callers needing the full radial ring should
// access `body.edges[ce->edge()].coedges()` directly.
const CoEdge* opposite_coedge(const BRepBody& body, const CoEdge* ce) noexcept;

// is_closed_orientable — the STRUCTURAL closed-orientable-manifold
// contract (ADR-0022 §7 invariants 0–3, as amended by ADR-0027 D6 —
// Phase F):
//
//   0. V > 0, E > 0, F > 0, shell.is_closed()
//   1. Every edge has exactly 2 co-edges (manifoldness).
//   2. For every edge, the two co-edges have OPPOSITE orientations
//      (one forward, one reversed) — the orientability invariant.
//      A duplicated interface ring (same orientation on both co-edges)
//      fails this check immediately.
//   3. loops_are_closed(body) — every loop's co-edges form a cycle.
//
// These are the ASSEMBLY-DETECTING invariants: everything a correct
// builder of closed orientable manifolds can get wrong in assembly.
// What this predicate deliberately does NOT decide is the input's
// TOPOLOGY CLASSIFICATION — χ (sphere-like χ=2, torus-like χ=0,
// multi-shell χ>2) is a property of the modeled input, not of
// assembly correctness. It is REPORTED via euler_characteristic()
// and genus_from_chi(), never asserted here. The first genus > 0
// body of the repository (the ADR-0027 pierced box) passes this
// predicate exactly as it should.
bool is_closed_orientable(const BRepBody& body) noexcept;

// genus_from_chi — the REPORTED (never asserted) genus of a closed
// orientable body (ADR-0027 D6, acceptance correction 1 — the
// blocking rule). genus = (2 − χ)/2 is derived ONLY when χ ≤ 2 AND χ
// is even; otherwise std::nullopt. The clauses, so nobody has to
// guess why:
//
//   * χ = 2 − 2g holds per connected component of a closed
//     orientable surface, so χ ≤ 2 and even reads as ONE shell of
//     genus (2 − χ)/2 (χ = 0 → genus 1, the pierced box; χ = −2 →
//     genus 2, a double torus).
//   * χ > 2 means multiple shells (χ = 2s − 2g): the components
//     counter is deferred (ADR-0027 out of scope), so the genus is
//     NOT derived — callers report "multi-shell, genus n/d" — and a
//     negative "genus" can never be displayed as if it were one.
//   * an odd χ cannot come from closed orientable components (each
//     has even χ, hence so does any sum): an odd χ under a passing
//     is_closed_orientable is an assembly defect the structural
//     invariants cannot see — deriving a half-integer genus would be
//     an assertion, not a report.
//
// Pure integer arithmetic — ADR-0014 honored, like the rest of the
// post-pass helpers.
std::optional<std::int64_t> genus_from_chi(std::int64_t chi) noexcept;

// is_closed_manifold — COMPATIBILITY WRAPPER (ADR-0022 §7 as amended
// by ADR-0027 D6):
//
//     is_closed_orientable(body) && euler_characteristic(body) == 2
//
// i.e. the exact historical 4-invariant contract, structural
// invariants AND spherical topology. Kept so every pre-Phase-F call
// site — the bridge's pre-amendment postcondition, the bridge and
// boolean test guards — keeps its exact current meaning: nothing
// that passed starts failing, nothing that failed starts passing.
// A correctly extracted pierced box (genus 1) FAILS this wrapper —
// that is the wrapper telling the truth about its own contract, not
// an error.
//
// DEPRECATED for new code (kept indefinitely for compatibility):
// prefer is_closed_orientable() + an explicit euler_characteristic()
// assertion + genus_from_chi().
//
// Strict enough to reject:
//   - periodic-surface sphere/torus (no seam wire → V=E=0)
//   - two faces glued back-to-back (co-edges same orientation)
//   - non-connected shells (χ ≠ 2)
//   - any topology defect from a broken boolean op
bool is_closed_manifold(const BRepBody& body) noexcept;

// wireframe_edges — one (v0, v1) pair per edge, canonicalised so that
// v0 < v1. Useful as input for a future wireframe renderer; pure
// topology here.
std::vector<std::pair<VertexId, VertexId>> wireframe_edges(const BRepBody& body);

// vertex_valence — number of edges incident on the vertex.
// Convenience wrapper around edges_around_vertex(body, v).size().
std::size_t vertex_valence(const BRepBody& body, VertexId vertex_id);

} // namespace CAD_0::brep
