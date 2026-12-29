// core/io/include/CAD_0/io/step.hpp
//
// STEP Part 21 — the AP203 writer and reader of the kernel's body
// (ADR-0052, the imposed frame's step 4). CAD_0 reads and writes its
// own pieces: the oracle's dumps stay the cross-check's truth, never
// the door.
//
// THE VOCABULARY, rigid:
//   * surfaces — the kernel's analytic classes only: PLANE,
//     CYLINDRICAL_SURFACE (the axis Y / Z / X placements), CONICAL_SURFACE
//     (the kernel's cone narrows along +Y: representable when the file's
//     cone does too), SPHERICAL_SURFACE, TOROIDAL_SURFACE (axes Y / Z).
//     Every other surface entity — B_SPLINE_SURFACE_WITH_KNOTS and the
//     rest — is REFUSED BY NAME per face: listed, counted, never silently
//     skipped and never silently taken.
//   * curves — LINE (point + vector), CIRCLE, ELLIPSE and B-spline
//     (B_SPLINE_CURVE_WITH_KNOTS, with or without RATIONAL_B_SPLINE_CURVE;
//     periodic forms read as their unclamped knot vectors). Every other
//     curve entity is REFUSED BY NAME per edge. The edge's 3D curve is
//     the authority (ADR-0051's rule): no p-curve is read as truth.
//   * NOT here: assemblies (more than one solid), PMI, colours, validation
//     properties, more than one length unit, booleans, per-subshape
//     anything.
//
// THE READER. `read_body(text)` parses a whole Part 21 file (CRLF and LF
// line endings alike; the bytes are read, never normalized), follows the
// units chain — the solid's representation → its geometric context →
// the context's length unit (SI_UNIT with a prefix, or a
// CONVERSION_BASED_UNIT through its LENGTH_MEASURE_WITH_UNIT) and its
// plane-angle unit (DEGREE → radians: the cone's semi-angle is an
// angle) — and scales every length to the kernel's millimetre world.
// It then builds the kernel body: vertices, edges, faces with their
// loops and orientations, one shell; the coedges carry NO p-curve (the
// kernel's exact path authors those in its own factories — a read body
// is topologically whole and p-curve-free, the `p_curve()` query's
// "faceted world" answer), and every edge's 3D curve lives in its
// ReadEdge record, with its parameter range derived from the edge's
// vertices and the EDGE_CURVE's own sense flags (the oracle's
// convention: a closed curve reads [0, 2π)). TRIMMED_CURVE and
// SURFACE_CURVE / SEAM_CURVE hand down their basis curve — the 3D
// curve is the authority, the p-curves are never read as truth.
// A face whose surface the kernel classes cannot place (a cylinder on
// an oblique axis, a cone that does not narrow along +Y, a torus off
// Y/Z) is a REFUSAL BY NAME recorded in the result and left out of the
// body; its edges stay (the neighbouring faces own them too). A file
// the reader cannot digest at all — truncated, no DATA section, no
// solid, two solids, two length units, an EDGE_CURVE without
// vertices, a reference to nothing — throws `StepError` carrying the
// name. Nothing is silent: the faces of a shell-based surface model a
// representation carries are listed outside the body, by name; a model
// no representation lists is an orphan, counted among the ignored.
//
// THE WRITER. `write_body(body, explicit_curves)` serializes a body to
// Part 21 AP203 (FILE_SCHEMA CONFIG_CONTROL_DESIGN), canonical and
// deterministic: the PDM chain (application context, protocol
// definition, product, formation, definition, definition shape, the
// shape representation with the geometric context in millimetres),
// one closed shell, one MANIFOLD_SOLID_BREP; ids are assigned in a
// stable pass (the shell's faces, their loops, the edges and vertices
// in first-encounter order — never a pointer's order), entities are
// emitted in id order in the oracle's own spacing ("#n = NAME("), every
// number goes through `std::to_chars` (the shortest round-trip form of
// the double, locale-free, always a real literal), the line ending is
// LF, the header's time stamp is a fixed epoch string. Two writes of
// one body give the same bytes (ADR-0014).
//
// The kernel's edges carry p-curves, not 3D curves: the writer DERIVES
// each edge's 3D curve from its first coedge's p-curve mapped through
// its face's surface — a line or a circle when the samples lie on one
// (the kernel's authored edges always do), refused by name otherwise —
// and cross-checks the other coedge's derivation against it. A caller
// may instead supply the curve of an edge (the spline vocabulary at the
// io level: a rational or periodic BSpline3 as the edge's curve, written
// as B_SPLINE_CURVE_WITH_KNOTS — the rational one as the complex entity
// in the oracle's own shape).
//
// Design notes, per the house rules: free functions, pure in their
// inputs; no third-party code (ADR-0003) — the grammar is parsed here;
// zero oracle code anywhere (ADR-0051).
#pragma once

#include "CAD_0/brep/topology.hpp"
#include "CAD_0/math/vec.hpp"

#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace CAD_0::io::step {

// A refusal, by name: what the reader or the writer could not take and
// why, with the entity's id when there is one.
class StepError : public std::runtime_error {
public:
    explicit StepError(std::string what) : std::runtime_error(std::move(what)) {}
};

// A surface as read: its STEP kind and its parameters in the kernel's
// vocabulary (the oracle's dump shape, ADR-0051) — lengths in mm.
struct SurfaceRecord {
    enum class Kind { Plane, Cylinder, Cone, Sphere, Torus, NotKernel };
    Kind kind{Kind::NotKernel};
    std::string entity;   // the STEP entity's type name, verbatim
    math::Vec3d origin{};
    math::Vec3d axis{0.0, 1.0, 0.0};     // cylinder/cone/torus: the placement's axis
    math::Vec3d normal{0.0, 1.0, 0.0};   // plane: the placement's axis
    math::Vec3d pole{0.0, 1.0, 0.0};     // sphere: the placement's axis
    math::Vec3d azimuth{1.0, 0.0, 0.0};  // sphere: the placement's reference direction
    double radius{0.0};                  // cylinder / sphere
    double ref_radius{0.0};              // cone: the radius at the placement's location
    double tan_semi_angle{0.0};          // cone: tan(semi_angle), signed
    double major_radius{0.0};            // torus
    double minor_radius{0.0};            // torus
};

// A curve as read or as supplied for writing — the edge's 3D curve.
struct CurveRecord {
    enum class Kind { None, Line, Circle, Ellipse, BSpline };
    Kind kind{Kind::None};
    std::string entity;                  // the STEP entity's type name when read
    math::Vec3d location{};              // line: a point; circle/ellipse: the center;
                                         // B-spline: unused
    math::Vec3d direction{1.0, 0.0, 0.0};// line: the unit direction
    math::Vec3d axis{0.0, 1.0, 0.0};     // circle/ellipse: the normal
    math::Vec3d x_dir{1.0, 0.0, 0.0};    // circle/ellipse: the parameter-zero direction
    double radius{0.0};                  // circle
    double major_radius{0.0};            // ellipse
    double minor_radius{0.0};            // ellipse
    std::size_t degree{0};               // B-spline
    std::vector<double> knots;           // B-spline: n + degree + 1 values, non-decreasing
    std::vector<math::Vec3d> poles;      // B-spline: n control points
    std::vector<double> weights;         // B-spline: n weights (> 0)
    double t0{0.0};                      // the edge's parameter range, as the reader
    double t1{0.0};                      // derives it from the vertices (the oracle's
                                         // convention: a closed curve reads [0, 2π))
    // The curve as the kernel's own vocabulary carries it.
    math::Vec3d evaluate(double t) const;
};

// One oriented coedge of a loop as read: the edge (index into
// ReadResult::edges), its traversal, and the vertex it starts from.
struct ReadCoEdge {
    int edge{-1};
    bool forward{true};
};

struct ReadLoop {
    bool outer{true};
    std::vector<ReadCoEdge> coedges;   // empty for a VERTEX_LOOP
};

struct ReadFace {
    SurfaceRecord surface;             // the record, as read
    std::shared_ptr<brep::SurfaceGeometry> placed;  // the kernel class, when one places it
    bool built{false};                 // the face is in the body
    bool same_sense{true};
    std::vector<ReadLoop> loops;
    std::string refusal;               // empty when built
};

struct ReadEdge {
    CurveRecord curve;                 // kind None: a degenerate or refused edge
    int v0{-1};                        // indices into ReadResult::points
    int v1{-1};
    bool same_sense{true};             // EDGE_CURVE's same_sense, verbatim
    bool v0_at_t0{true};               // v0 sits at the curve's t0 (the wrappers' reversals folded in)
    bool degenerate{false};            // no curve by design: a pole edge ('$')
    std::string refusal;               // empty when the curve was taken
};

// Everything the reader took out of one file.
struct ReadResult {
    std::string schema;                // FILE_SCHEMA, verbatim
    std::string units_declared;        // "MILLI.METRE", "CENTI.METRE", "METRE", "INCH", ...
    double units_factor_to_mm{1.0};
    double angles_factor_to_rad{1.0};  // the context's plane-angle unit (DEGREE → π/180)
    std::unique_ptr<brep::BRepBody> body;   // vertices, edges, the built faces, one shell
    std::vector<math::Vec3d> points;        // the vertices' positions (mm)
    std::vector<ReadEdge> edges;
    std::vector<ReadFace> faces;            // the shell's faces, in the shell's order
    std::vector<std::string> refusals;      // every per-face / per-edge refusal, by name
    std::size_t ignored_entities{0};        // entities outside the geometry graph (PMI, styles...)

    bool complete() const noexcept { return refusals.empty(); }
};

// Read one Part 21 file. Throws StepError, by name, when the file is not
// a readable single-solid body (see the header). Per-face and per-edge
// refusals do not throw: they are recorded in the result.
ReadResult read_body(std::string_view text);

struct WriteOptions {
    std::string part_name{"body"};     // PRODUCT / MANIFOLD_SOLID_BREP names
};

// Write one body to Part 21 AP203. The curves of the kernel's edges are
// derived from their p-curves (see the header) unless `explicit_curves`
// carries the edge's id: then that curve is written as the edge's. Throws
// StepError, by name, for anything the vocabulary does not carry.
std::string write_body(const brep::BRepBody& body,
                       const std::map<brep::EdgeId, CurveRecord>& explicit_curves = {},
                       const WriteOptions& options = {});

} // namespace CAD_0::io::step
