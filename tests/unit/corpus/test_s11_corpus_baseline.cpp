// tests/unit/corpus/test_s11_corpus_baseline.cpp
//
// S11 — THE REFUSAL-RATE BASELINE ON THE REAL STEP CORPUS (ADR-0051,
// the imposed frame's step 3): the harness that measures, never
// repairs. The question it answers is a product question the 42/42
// census and the synthetic suite could not: ON REAL PIECES, WHICH
// FRACTION OF THE ADJACENT SURFACE PAIRS DOES THE TABLE REFUSE TODAY?
//
// WHAT RUNS HERE IS OFFLINE AND DETERMINISTIC (ADR-0014): the only
// input is the committed corpus under tests/corpus/ — the real STEP
// parts (NIST MBE PMI test cases, public domain, byte-identical to
// the archive) and the oracle dumps a developer regenerates with
// scripts/occt_oracle/oracle.py on their own machine (OCCT, never
// linked, vendored, built or run in CI). CAD_0 reads no STEP file
// in S11: the reader is step 4. Zero diff under core/: the ingestion
// lives HERE, through the public kernel API alone; a gap of that API
// is RECORDED as a rejection with its name, never patched.
//
// THE UNIT — a SURFACE PAIR: two DISTINCT geometric surfaces of a part
// that share at least one edge (the same surface twice — a split
// face — is not a surface pair; the oracle only counts it). Every
// surface pair gets ONE trinary verdict:
//   PASS   — the table answered and every shared edge's curve is
//            within the kernel's band (1e-7 mm, the S10 section band)
//            of the answer, in both directions (below);
//   REJECT — an explicit refusal, BY NAME: a surface kind outside the
//            kernel vocabulary, a surface the public API cannot place
//            (the API gap), an exception, a table wall (OutOfTable)
//            or a declared degenerate (Coincident);
//   FAIL   — anything else: the table silent on a pair that shares an
//            edge (Empty/Point), a curve beyond the band, a crash.
// There is no "almost": the verdict is trinary by construction (the
// enums below), the measured distances ride the NOTE.
// Per part: INGEST_OK / INGEST_FAIL — a part is INGEST_FAIL when not
// one of its surface pairs could be presented to the table (an
// unreadable dump, a unit the dump does not normalize, no placeable
// kernel-typed surface); its pairs then count REJECT with the note.
//
// HOW A PAIR IS PRESENTED (the public API, nothing else): each surface
// is built as its public analytic class at the oracle's placement —
// PlaneSurface (any normal), SphereSurface (any pole), the cylinder
// placements the kernel classes carry (axis Y: CylinderSurface, axis
// Z: CylinderZSurface, axis X: CylinderXSurface), ConeSurface (axis
// +Y, narrowing along it, its base at the real face's lowest section
// — the kernel's cone is FINITE and its entry reads the height),
// TorusSurface / TorusZSurface (axes Y / Z). A cylinder, cone or torus
// on an axis the classes cannot express is the API GAP, by name. The
// face carrying a cylinder gets ONE authored coedge whose segment
// p-curve spans the real faces' axial extent: the table's line-pair
// entries read that v-window, and a real face always has one. Nothing
// else is authored — the faces are seam-only, so the frame-budget
// refusals (faces carrying typed cuts beyond the seam) are NOT
// measured by this baseline: a declared limit, the budget is an
// authoring property the dump does not carry.
//
// THE DISTANCE (per shared edge E, per kernel curve C of the answer):
//   C is ENGAGED with E iff EVERY oracle sample of E lies within the
//   band of C — the answer covers E;
//   the engaged portion of C must stay ON the oracle: every sample of
//   C within the engagement radius (four times the oracle polyline's
//   resolution) of E's samples lies within the band of the oracle
//   curve;
//   E passes iff some C is engaged and every engaged C passes the
//   reverse test. Distances to a conic (the kernel's circles and
//   lines, the oracle's line/circle/ellipse edges) are closed-form
//   (the ellipse: Newton on the normal equation); the kernel's Spline
//   kind (S10's periodic section) is located on a 16384-point grid and
//   REFINED with exact evaluations around the nearest node (a bare
//   polyline's chord error at this band would be the band itself); a
//   sampled oracle curve (a B-spline edge the writing system did not
//   store as a conic) is a polyline — its chord error is below the
//   oracle's own declared residual, which the dump records and the
//   report carries.
// A kernel curve NOT engaged with E (the other circle of a CirclePair,
// the other line of the infinite surfaces' intersection) is not judged
// against E: the table answers SURFACES, the faces own the trims.
//
// THE ORACLE CURVE is the STEP edge's 3D curve as OCCT reads it. Line,
// circle and ellipse edges are stored by their exact parameters plus
// three witness points; the harness evaluates them at 513 uniform
// parameter samples (the baseline demands >= 512) and CHECKS its own
// evaluation against OCCT's witnesses at 1e-9 mm. Every other edge is
// stored as 513 OCCT samples.
//
// CRASH GUARD (POSIX): each part is classified in a forked child; a
// child that dies (signal, sanitizer abort, non-zero exit) hands the
// parent the pairs it finished, the pair it died on is FAIL by name
// ("crash: ..."), and the parent restarts the child after it. The
// measurement survives a kernel crash; the suite stays honest and
// green while the report says FAIL. On Windows the guard is absent
// and the classification runs in-process (declared).
//
// THE REPORT — tests/corpus/report/baseline_v1.md is WRITTEN by this
// harness (CAD_0_S11_WRITE_REPORT=<path> sets the destination; the
// rite is scripts/s11_baseline.sh) and READ by the TU below: the
// counts it prints must equal the recomputed ones. The RATE is a
// product datum, not an assertion — nothing here asserts that the
// rejection rate is X; what is asserted is that the harness runs on
// the WHOLE corpus, twice identically, and that the committed report
// is the one the current kernel produces.

#include "CAD_0/brep/analytic.hpp"
#include "CAD_0/brep/pcurve.hpp"
#include "CAD_0/brep/ssi.hpp"
#include "CAD_0/brep/topology.hpp"
#include "CAD_0/io/json.hpp"
#include "CAD_0/math/tolerance.hpp"
#include "CAD_0/math/vec.hpp"

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#if !defined(_WIN32)
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

using CAD_0::brep::BRepBody;
using CAD_0::brep::Face;
using CAD_0::brep::PCurve;
using CAD_0::brep::Shell;
using CAD_0::brep::SsiCurve;
using CAD_0::brep::SsiResult;
using CAD_0::brep::SurfaceGeometry;
using CAD_0::io::json::JsonValue;
using CAD_0::math::Vec3d;

// The kernel's section band — ssi.cpp's own kSectionTol (ADR-0050,
// 1e-7 mm), restated here because it is not a public constant and
// core/ is untouched in S11.
constexpr double kBand = 1e-7;
// The decision tolerance every SSI test of the suite passes the table.
constexpr double kDecisionTol = 1e-6;
constexpr int kSamples = 513;        // >= 512, the baseline's floor
constexpr int kSplineGrid = 1 << 14; // the Spline kind's locating grid
constexpr int kSplineRefine = 64;    // exact sub-evaluations per interval

enum class PairVerdict { PASS, REJECT, FAIL };
enum class PartVerdict { INGEST_OK, INGEST_FAIL };

const char* verdict_name(PairVerdict v) {
    switch (v) {
    case PairVerdict::PASS:
        return "PASS";
    case PairVerdict::REJECT:
        return "REJECT";
    case PairVerdict::FAIL:
        return "FAIL";
    }
    return "?";
}

// doctest decomposes comparisons: a disjunction is a function here.
bool is_trinary(PairVerdict v) {
    return v == PairVerdict::PASS || v == PairVerdict::REJECT || v == PairVerdict::FAIL;
}

const char* ingest_name(PartVerdict v) {
    return v == PartVerdict::INGEST_OK ? "INGEST_OK" : "INGEST_FAIL";
}

[[noreturn]] void corpus_defect(const std::string& what) {
    throw std::runtime_error("S11 corpus: " + what);
}

std::string sanitize(std::string s) {
    for (char& c : s)
        if (c == '\n' || c == '\t' || c == '\r')
            c = ' ';
    return s;
}

std::string fmt(double v) {
    return std::to_string(v);
}

// ---------------------------------------------------------------------------
// The oracle dump, as read
// ---------------------------------------------------------------------------

struct OracleCurve {
    enum class Kind { Line, Circle, Ellipse, Sampled };
    Kind kind{Kind::Sampled};
    double t0{0.0};
    double t1{0.0};
    Vec3d location{};
    Vec3d direction{1.0, 0.0, 0.0};
    Vec3d axis{0.0, 1.0, 0.0};
    Vec3d x_dir{1.0, 0.0, 0.0};
    double radius{0.0};
    double major_radius{0.0};
    double minor_radius{0.0};
    std::vector<Vec3d> samples; // Sampled: the 513 OCCT samples
    std::vector<Vec3d> witness; // Line/Circle/Ellipse: OCCT's three
};

Vec3d evaluate(const OracleCurve& c, double t) {
    const Vec3d y_dir = c.axis.cross(c.x_dir);
    switch (c.kind) {
    case OracleCurve::Kind::Line:
        return c.location + c.direction * t;
    case OracleCurve::Kind::Circle:
        return c.location + c.x_dir * (c.radius * std::cos(t)) + y_dir * (c.radius * std::sin(t));
    case OracleCurve::Kind::Ellipse:
        return c.location + c.x_dir * (c.major_radius * std::cos(t)) +
               y_dir * (c.minor_radius * std::sin(t));
    case OracleCurve::Kind::Sampled:
        break;
    }
    corpus_defect("a sampled curve has no parametric evaluation");
}

struct OracleSurface {
    int id{-1};
    std::string kind;
    Vec3d origin{};
    Vec3d axis{0.0, 1.0, 0.0};
    Vec3d normal{0.0, 1.0, 0.0};
    Vec3d pole{0.0, 1.0, 0.0};
    Vec3d azimuth{1.0, 0.0, 0.0};
    double radius{0.0};
    double ref_radius{0.0};
    double tan_semi_angle{0.0};
    double major_radius{0.0};
    double minor_radius{0.0};
};

struct OraclePair {
    int surface_a{-1};
    int surface_b{-1};
    double residual{0.0};
    OracleCurve curve;
    std::vector<Vec3d> pts; // the 513 evaluated samples
    double spacing{0.0};    // the max consecutive-sample distance
};

struct OraclePart {
    std::string id;
    std::string path;
    int dump_version{0};
    std::string occt_version;
    std::string units;
    int faces{0};
    std::vector<OracleSurface> surfaces;
    std::vector<OraclePair> pairs;
};

Vec3d read_vec3(const JsonValue& a) {
    if (!a.is_array() || a.as_array().size() != 3)
        corpus_defect("a 3-component numeric array is malformed");
    const auto& v = a.as_array();
    return {v[0].as_number(), v[1].as_number(), v[2].as_number()};
}

const JsonValue& field(const JsonValue& obj, const char* key) {
    const JsonValue* f = obj.find(key);
    if (f == nullptr)
        corpus_defect(std::string("missing field '") + key + "'");
    return *f;
}

OracleCurve read_curve(const JsonValue& j) {
    OracleCurve c;
    const std::string& kind = field(j, "kind").as_string();
    if (kind == "line")
        c.kind = OracleCurve::Kind::Line;
    else if (kind == "circle")
        c.kind = OracleCurve::Kind::Circle;
    else if (kind == "ellipse")
        c.kind = OracleCurve::Kind::Ellipse;
    else if (kind == "sampled")
        c.kind = OracleCurve::Kind::Sampled;
    else
        corpus_defect("unknown oracle curve kind '" + kind + "'");
    const JsonValue& range = field(j, "range");
    if (!range.is_array() || range.as_array().size() != 2)
        corpus_defect("oracle curve range is malformed");
    c.t0 = range.as_array()[0].as_number();
    c.t1 = range.as_array()[1].as_number();
    if (c.kind == OracleCurve::Kind::Line) {
        c.location = read_vec3(field(j, "location"));
        c.direction = read_vec3(field(j, "direction")).normalized();
    } else if (c.kind == OracleCurve::Kind::Circle) {
        c.location = read_vec3(field(j, "location"));
        c.axis = read_vec3(field(j, "axis")).normalized();
        c.x_dir = read_vec3(field(j, "x_dir")).normalized();
        c.radius = field(j, "radius").as_number();
    } else if (c.kind == OracleCurve::Kind::Ellipse) {
        c.location = read_vec3(field(j, "location"));
        c.axis = read_vec3(field(j, "axis")).normalized();
        c.x_dir = read_vec3(field(j, "x_dir")).normalized();
        c.major_radius = field(j, "major_radius").as_number();
        c.minor_radius = field(j, "minor_radius").as_number();
    } else {
        const JsonValue& s = field(j, "samples");
        if (!s.is_array())
            corpus_defect("sampled curve without samples");
        for (const JsonValue& p : s.as_array())
            c.samples.push_back(read_vec3(p));
    }
    const JsonValue& w = field(j, "witness");
    if (!w.is_array() || w.as_array().size() != 3)
        corpus_defect("oracle curve without three witness points");
    for (const JsonValue& p : w.as_array())
        c.witness.push_back(read_vec3(p));
    return c;
}

OracleSurface read_surface(const JsonValue& j) {
    OracleSurface s;
    s.id = field(j, "id").as_int();
    s.kind = field(j, "kind").as_string();
    if (s.kind == "plane") {
        s.origin = read_vec3(field(j, "origin"));
        s.normal = read_vec3(field(j, "normal")).normalized();
    } else if (s.kind == "cylinder") {
        s.origin = read_vec3(field(j, "origin"));
        s.axis = read_vec3(field(j, "axis")).normalized();
        s.radius = field(j, "radius").as_number();
    } else if (s.kind == "cone") {
        s.origin = read_vec3(field(j, "origin"));
        s.axis = read_vec3(field(j, "axis")).normalized();
        s.ref_radius = field(j, "ref_radius").as_number();
        s.tan_semi_angle = field(j, "tan_semi_angle").as_number();
    } else if (s.kind == "sphere") {
        s.origin = read_vec3(field(j, "origin"));
        s.radius = field(j, "radius").as_number();
        s.pole = read_vec3(field(j, "pole")).normalized();
        s.azimuth = read_vec3(field(j, "azimuth")).normalized();
    } else if (s.kind == "torus") {
        s.origin = read_vec3(field(j, "origin"));
        s.axis = read_vec3(field(j, "axis")).normalized();
        s.major_radius = field(j, "major_radius").as_number();
        s.minor_radius = field(j, "minor_radius").as_number();
    }
    // Every other kind is listed by name alone: not ingestible.
    return s;
}

OraclePart read_part(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        corpus_defect("cannot open " + path.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    const JsonValue j = JsonValue::parse(ss.str());

    OraclePart part;
    part.path = path.string();
    part.id = field(j, "part_id").as_string();
    part.dump_version = field(j, "dump_version").as_int();
    part.occt_version = field(j, "occt_version").as_string();
    part.units = field(j, "units").as_string();
    part.faces = field(field(j, "counts"), "faces").as_int();
    const int declared_samples = field(j, "sample_count").as_int();
    if (declared_samples < 512)
        corpus_defect(part.id + ": the dump declares < 512 samples");
    for (const JsonValue& s : field(j, "surfaces").as_array())
        part.surfaces.push_back(read_surface(s));
    for (const JsonValue& p : field(j, "face_pairs").as_array()) {
        OraclePair pair;
        pair.surface_a = field(p, "surface_a").as_int();
        pair.surface_b = field(p, "surface_b").as_int();
        pair.residual = field(p, "on_surface_residual").as_number();
        pair.curve = read_curve(field(p, "oracle_curve"));
        if (pair.surface_a < 0 || pair.surface_b < 0 ||
            pair.surface_a >= static_cast<int>(part.surfaces.size()) ||
            pair.surface_b >= static_cast<int>(part.surfaces.size()))
            corpus_defect(part.id + ": a face pair references an unknown surface");
        // The 513 uniform parameter samples — and, for a conic, the
        // harness's own evaluation CHECKED against OCCT's witnesses.
        const OracleCurve& c = pair.curve;
        if (c.kind == OracleCurve::Kind::Sampled) {
            pair.pts = c.samples;
        } else {
            for (int k = 0; k < kSamples; ++k) {
                const double t = c.t0 + (c.t1 - c.t0) * static_cast<double>(k) /
                                            static_cast<double>(kSamples - 1);
                pair.pts.push_back(evaluate(c, t));
            }
            const double checks[3] = {c.t0, 0.5 * (c.t0 + c.t1), c.t1};
            for (std::size_t k = 0; k < 3; ++k) {
                const double d = (evaluate(c, checks[k]) - c.witness[k]).length();
                if (!(d <= 1e-9))
                    corpus_defect(part.id +
                                  ": the harness's conic evaluation disagrees with OCCT's "
                                  "witness point " +
                                  std::to_string(k) + " by " + std::to_string(d) + " mm");
            }
        }
        if (static_cast<int>(pair.pts.size()) < 512)
            corpus_defect(part.id + ": a curve carries < 512 samples");
        for (std::size_t k = 1; k < pair.pts.size(); ++k)
            pair.spacing = std::max(pair.spacing, (pair.pts[k] - pair.pts[k - 1]).length());
        part.pairs.push_back(std::move(pair));
    }
    return part;
}

// ---------------------------------------------------------------------------
// Geometry: closed-form distances to conics, polyline distance
// ---------------------------------------------------------------------------

double dist_to_circle(const Vec3d& p, const Vec3d& center, const Vec3d& axis, double radius) {
    const Vec3d q = p - center;
    const double h = q.dot(axis);
    const Vec3d radial = q - axis * h;
    const double rho = radial.length();
    return std::sqrt((rho - radius) * (rho - radius) + h * h);
}

double dist_to_line(const Vec3d& p, const Vec3d& origin, const Vec3d& dir) {
    const Vec3d q = p - origin;
    return (q - dir * q.dot(dir)).length();
}

// Distance from p to the ellipse {c + a cos t X + b sin t Y}: Newton on
// the normal equation (E(t) - p) . E'(t) = 0, started at the angular
// position of p — the near branch by construction.
double dist_to_ellipse(const Vec3d& p, const OracleCurve& e) {
    const Vec3d y_dir = e.axis.cross(e.x_dir);
    const Vec3d q = p - e.location;
    const double px = q.dot(e.x_dir);
    const double py = q.dot(y_dir);
    const double pz = q.dot(e.axis);
    const double a = e.major_radius;
    const double b = e.minor_radius;
    double t = std::atan2(py / b, px / a);
    for (int it = 0; it < 24; ++it) {
        const double ct = std::cos(t), st = std::sin(t);
        const double f = a * px * st - b * py * ct - (a * a - b * b) * st * ct;
        const double df = a * px * ct + b * py * st - (a * a - b * b) * (ct * ct - st * st);
        if (!(std::abs(df) > 1e-300))
            break;
        const double step = f / df;
        t -= step;
        if (std::abs(step) < 1e-15)
            break;
    }
    const double dx = px - a * std::cos(t);
    const double dy = py - b * std::sin(t);
    return std::sqrt(dx * dx + dy * dy + pz * pz);
}

double dist_to_segment(const Vec3d& p, const Vec3d& a, const Vec3d& b) {
    const Vec3d ab = b - a;
    const double len2 = ab.dot(ab);
    double s = 0.0;
    if (len2 > 0.0)
        s = std::clamp((p - a).dot(ab) / len2, 0.0, 1.0);
    return (p - (a + ab * s)).length();
}

double dist_to_polyline(const Vec3d& p, const std::vector<Vec3d>& pts) {
    double best = std::numeric_limits<double>::infinity();
    for (std::size_t k = 1; k < pts.size(); ++k)
        best = std::min(best, dist_to_segment(p, pts[k - 1], pts[k]));
    return best;
}

// Distance from a point to the oracle curve — closed-form for a conic.
double dist_to_oracle(const Vec3d& p, const OraclePair& pair) {
    switch (pair.curve.kind) {
    case OracleCurve::Kind::Line:
        return dist_to_line(p, pair.curve.location, pair.curve.direction);
    case OracleCurve::Kind::Circle:
        return dist_to_circle(p, pair.curve.location, pair.curve.axis, pair.curve.radius);
    case OracleCurve::Kind::Ellipse:
        return dist_to_ellipse(p, pair.curve);
    case OracleCurve::Kind::Sampled:
        return dist_to_polyline(p, pair.pts);
    }
    return std::numeric_limits<double>::infinity();
}

// The kernel's Spline kind, located on a grid and refined by exact
// evaluation: the chord error of a 16384-point polyline on a 50 mm
// section is ~2e-6 mm — twenty bands — so the nearest node is only the
// START; the two intervals around it are re-evaluated 64 times each.
struct SplineLocator {
    std::vector<Vec3d> grid; // kSplineGrid points over [0, 2π)
    double step{0.0};
    const SsiCurve* curve{nullptr};

    explicit SplineLocator(const SsiCurve& c) : curve(&c) {
        step = 2.0 * CAD_0::brep::kTwoPi / static_cast<double>(kSplineGrid);
        grid.reserve(static_cast<std::size_t>(kSplineGrid));
        for (int i = 0; i < kSplineGrid; ++i)
            grid.push_back(c.evaluate(step * static_cast<double>(i)));
    }

    Vec3d at(std::size_t i0, int k) const {
        double t = step * (static_cast<double>(i0) +
                           static_cast<double>(k) / static_cast<double>(kSplineRefine));
        t = std::fmod(t, 2.0 * CAD_0::brep::kTwoPi);
        return curve->evaluate(t);
    }

    double distance(const Vec3d& p) const {
        std::size_t best_i = 0;
        double best = std::numeric_limits<double>::infinity();
        for (std::size_t i = 0; i < grid.size(); ++i) {
            const double d = (p - grid[i]).length_sq();
            if (d < best) {
                best = d;
                best_i = i;
            }
        }
        // Refine the two intervals that meet at the nearest node (the
        // curve is periodic: the indices wrap).
        double result = std::numeric_limits<double>::infinity();
        for (std::size_t side = 0; side < 2; ++side) {
            const std::size_t i0 =
                (best_i + kSplineGrid - 1 + side) % static_cast<std::size_t>(kSplineGrid);
            Vec3d prev = at(i0, 0);
            for (int k = 1; k <= kSplineRefine; ++k) {
                const Vec3d cur = at(i0, k);
                result = std::min(result, dist_to_segment(p, prev, cur));
                prev = cur;
            }
        }
        return result;
    }
};

double dist_to_kernel(const Vec3d& p, const SsiCurve& curve, const SplineLocator* locator) {
    switch (curve.kind) {
    case SsiCurve::Kind::Circle:
        return dist_to_circle(p, curve.center, curve.u_ref.cross(curve.v_ref), curve.radius);
    case SsiCurve::Kind::Line:
        return dist_to_line(p, curve.point, curve.dir);
    case SsiCurve::Kind::Spline:
        return locator != nullptr ? locator->distance(p) : std::numeric_limits<double>::infinity();
    }
    return std::numeric_limits<double>::infinity();
}

// ---------------------------------------------------------------------------
// The kernel's side: surfaces through the public API
// ---------------------------------------------------------------------------

std::string axis_name(const Vec3d& axis) {
    const Vec3d a = axis.normalized();
    if (std::abs(std::abs(a.y) - 1.0) <= 1e-9)
        return "axis Y";
    if (std::abs(std::abs(a.z) - 1.0) <= 1e-9)
        return "axis Z";
    if (std::abs(std::abs(a.x) - 1.0) <= 1e-9)
        return "axis X";
    return "an oblique axis";
}

bool axis_is(const Vec3d& axis, const Vec3d& want) {
    return std::abs(axis.normalized().dot(want)) >= 1.0 - 1e-9;
}

// One operand: the built face's body, or the gap's name.
struct Operand {
    std::unique_ptr<BRepBody> body;
    std::string gap;
};

std::unique_ptr<BRepBody> body_of(std::shared_ptr<SurfaceGeometry> surface, bool window, double v0,
                                  double v1) {
    auto body = std::make_unique<BRepBody>();
    Shell shell;
    Face face(std::move(surface));
    face.set_id(0);
    if (window) {
        // The authored v-window: one coedge, one segment p-curve along
        // the seam meridian u = 0 — the kernel's line-pair entries read
        // the faces' windows, and a real face always has one.
        PCurve pc;
        pc.kind = PCurve::Kind::Segment;
        pc.segment.a = {0.0, v0};
        pc.segment.b = {0.0, v1};
        CAD_0::brep::CoEdge ce(/*edge=*/0, false);
        ce.set_p_curve(pc);
        CAD_0::brep::Loop loop;
        loop.add_coedge(ce);
        face.add_loop(loop);
    }
    shell.add_face(std::move(face));
    body->solid.set_shell(std::move(shell));
    return body;
}

// The surface at the oracle's placement through its public class, or
// nullptr when no public class can place it (the API gap). [v_min, v_max]
// is the real faces' axial extent along the oracle's axis — the kernel's
// cone is FINITE, and its base must sit at the face's WIDEST section.
std::unique_ptr<SurfaceGeometry> build_surface(const OracleSurface& s, double v_min, double v_max) {
    if (s.kind == "plane")
        return std::make_unique<CAD_0::brep::PlaneSurface>(s.origin, s.normal);
    if (s.kind == "sphere")
        return std::make_unique<CAD_0::brep::SphereSurface>(s.radius, s.origin, s.pole, s.azimuth);
    if (s.kind == "cylinder") {
        if (axis_is(s.axis, {0.0, 1.0, 0.0}))
            return std::make_unique<CAD_0::brep::CylinderSurface>(s.radius, 2.0, s.origin);
        if (axis_is(s.axis, {0.0, 0.0, 1.0}))
            return std::make_unique<CAD_0::brep::CylinderZSurface>(
                CAD_0::math::Vec2d{s.origin.x, s.origin.y}, s.radius, s.origin.z, +1);
        if (axis_is(s.axis, {1.0, 0.0, 0.0}))
            return std::make_unique<CAD_0::brep::CylinderXSurface>(s.radius, s.origin.x, s.origin.y,
                                                                   s.origin.z);
        return nullptr;
    }
    if (s.kind == "cone") {
        // The kernel's cone narrows along +Y from its base; the oracle's
        // cone narrows along d = -sign(tan a) . axis. Representable iff
        // d is +Y.
        const Vec3d narrowing = s.axis * (s.tan_semi_angle > 0.0 ? -1.0 : 1.0);
        if (!axis_is(narrowing, {0.0, 1.0, 0.0}))
            return nullptr;
        // The widest section: the radius grows with v when tan a > 0.
        const double v_base = s.tan_semi_angle > 0.0 ? v_max : v_min;
        const double base = s.ref_radius + v_base * s.tan_semi_angle;
        const double height = base / std::abs(s.tan_semi_angle);
        if (!(base > 0.0) || !(height > 0.0) || !std::isfinite(height))
            return nullptr;
        return std::make_unique<CAD_0::brep::ConeSurface>(base, height, s.origin + s.axis * v_base);
    }
    if (s.kind == "torus") {
        if (axis_is(s.axis, {0.0, 1.0, 0.0}))
            return std::make_unique<CAD_0::brep::TorusSurface>(s.major_radius, s.minor_radius,
                                                               s.origin);
        if (axis_is(s.axis, {0.0, 0.0, 1.0}))
            return std::make_unique<CAD_0::brep::TorusZSurface>(
                CAD_0::math::Vec2d{s.origin.x, s.origin.y}, s.major_radius, s.minor_radius,
                s.origin.z);
        return nullptr;
    }
    return nullptr; // a kernel kind this harness does not know how to place
}

Operand make_operand(const OracleSurface& s, double v_min, double v_max) {
    Operand op;
    try {
        std::unique_ptr<SurfaceGeometry> surface = build_surface(s, v_min, v_max);
        if (!surface) {
            op.gap = s.kind + " on " + axis_name(s.axis) + ": no public class places it";
            return op;
        }
        const bool finite_extent = std::isfinite(v_min) && std::isfinite(v_max) && v_max >= v_min;
        op.body = body_of(std::move(surface), s.kind == "cylinder", finite_extent ? v_min : -1.0,
                          finite_extent ? v_max : 1.0);
    } catch (const std::exception& e) {
        op.gap =
            s.kind + ": the public constructor refused (" + sanitize(e.what()).substr(0, 100) + ")";
    }
    return op;
}

// ---------------------------------------------------------------------------
// The verdicts
// ---------------------------------------------------------------------------

struct GroupResult {
    PairVerdict verdict{PairVerdict::FAIL};
    std::string note;
    double distance{0.0};    // the measured max distance when curves were compared
    bool answered{false};    // the table returned curve(s)
    bool presented{false};   // the pair reached the table
    double residual{0.0};    // the oracle's own residual on this pair's edges
    std::string cause;       // a FAIL's cause: silence / beyond band / crash
    std::string answer_kind; // the table's answer kind when it returned curve(s)
};

std::string kind_name(SsiResult::Kind k) {
    switch (k) {
    case SsiResult::Kind::Empty:
        return "Empty";
    case SsiResult::Kind::Point:
        return "Point";
    case SsiResult::Kind::Circle:
        return "Circle";
    case SsiResult::Kind::CirclePair:
        return "CirclePair";
    case SsiResult::Kind::LinePair:
        return "LinePair";
    case SsiResult::Kind::TangentLine:
        return "TangentLine";
    case SsiResult::Kind::Coincident:
        return "Coincident";
    case SsiResult::Kind::OutOfTable:
        return "OutOfTable";
    case SsiResult::Kind::Spline:
        return "Spline";
    }
    return "?";
}

bool kernel_kind(const std::string& k) {
    return k == "plane" || k == "cylinder" || k == "cone" || k == "sphere" || k == "torus" ||
           k == "ellipsoid";
}

// The refusal's NAME, derived from the table's own words: the pair and
// the branch that refused it — the registered owners stay in the name.
std::string refusal_name(const SsiResult& r) {
    const std::string& m = r.message;
    const std::string pair = r.family_a + "×" + r.family_b;
    auto has = [&m](const char* s) { return m.find(s) != std::string::npos; };
    if (has("the exact table consults exact faces"))
        return pair + " — outside the SSI table: provenance gate (approximated operand)";
    if (has("refused — the frame budget"))
        return pair + " — outside the SSI table: frame budget (typed cuts beyond the seam)";
    if (has("plane×plane"))
        return pair + " — outside the SSI table (owner: the polygon booleans)";
    if (has("plane×cylinder (perpendicular or parallel)"))
        return pair + " ⊥/∥ axis — outside the SSI table (owner: the exact subtract)";
    if (has("plane×cone oblique"))
        return pair + " oblique/vertical — outside the landed entry (only ⊥ axis landed)";
    if (has("cylinder×cylinder non-parallel"))
        return pair + " non-parallel — the irreducible quartic, typed in neither domain";
    if (has("cylinder×cylinder parallel with unequal radii"))
        return pair + " parallel, unequal radii — outside the registered entry (equal radii only)";
    if (has("Viviani"))
        return pair + " non-coaxial — the Viviani-class quartic, typed in neither domain";
    if (has("outside the landed table"))
        return pair + " — outside the landed table (cone: only plane×cone ⊥ axis landed)";
    if (has("the toroidal entries"))
        return pair + " — toroidal rows not landed (owner: the fillet unit)";
    if (has("quadric-pair quartic"))
        return pair + " — quartic-or-worse intersection, typed in neither domain";
    if (has("a face without a surface"))
        return pair + " — face without a surface";
    if (has("a cylinder face's window is not derivable"))
        return pair + " — outside the SSI table: the faces' v-window is not derivable";
    if (has("outside the analytic table's dispatch"))
        return pair + " — outside the analytic table's dispatch";
    // The generic wall's own words, up to its first elaboration.
    std::string own = sanitize(m);
    const std::size_t prefix = own.find("ssi_query: ");
    if (prefix == 0)
        own.erase(0, 11);
    const std::size_t cut = own.find_first_of(":—");
    if (cut != std::string::npos)
        own.erase(cut);
    while (!own.empty() && (own.back() == ' ' || own.back() == '('))
        own.pop_back();
    return pair + " — " + (own.empty() ? "outside the analytic table" : own) +
           " (the table's wall)";
}

// The engagement radius: four times the oracle polyline's resolution.
double engagement_radius(const OraclePair& pair) {
    return 4.0 * pair.spacing;
}

// The geometric comparison of one shared edge against the answer.
// Returns true when the edge passes; `why` names the failure.
bool edge_passes(const OraclePair& pair, const SsiResult& r,
                 const std::vector<std::unique_ptr<SplineLocator>>& locators, std::string& why,
                 double& worst) {
    const std::size_t n = r.curves.size();
    std::vector<double> worst_per_curve(n, 0.0);
    for (std::size_t k = 0; k < n; ++k) {
        for (const Vec3d& p : pair.pts)
            worst_per_curve[k] =
                std::max(worst_per_curve[k], dist_to_kernel(p, r.curves[k], locators[k].get()));
    }
    // Engagement: EVERY oracle sample within the band of the curve.
    double fwd = std::numeric_limits<double>::infinity();
    bool any = false;
    for (std::size_t k = 0; k < n; ++k) {
        if (worst_per_curve[k] <= kBand) {
            any = true;
            fwd = std::min(fwd, worst_per_curve[k]);
        }
    }
    if (!any) {
        double miss = std::numeric_limits<double>::infinity();
        for (double w : worst_per_curve)
            miss = std::min(miss, w);
        why = "beyond band: no kernel curve covers the edge (the best curve misses by up to " +
              fmt(miss) + " mm)";
        worst = miss;
        return false;
    }
    worst = fwd;
    // Reverse: the engaged portion of each engaged curve stays on the oracle.
    const double radius = engagement_radius(pair);
    for (std::size_t k = 0; k < n; ++k) {
        if (worst_per_curve[k] > kBand)
            continue;
        const SsiCurve& c = r.curves[k];
        double rev = 0.0;
        const auto judge = [&](const Vec3d& q) {
            double near_d = std::numeric_limits<double>::infinity();
            for (const Vec3d& p : pair.pts)
                near_d = std::min(near_d, (q - p).length());
            if (near_d <= radius)
                rev = std::max(rev, dist_to_oracle(q, pair));
        };
        if (c.kind == SsiCurve::Kind::Line) {
            // The infinite reference line, over the edge's own span.
            double s0 = std::numeric_limits<double>::infinity();
            double s1 = -s0;
            for (const Vec3d& p : pair.pts) {
                const double s = (p - c.point).dot(c.dir);
                s0 = std::min(s0, s);
                s1 = std::max(s1, s);
            }
            for (int i = 0; i < kSamples; ++i)
                judge(c.point + c.dir * (s0 + (s1 - s0) * static_cast<double>(i) /
                                                  static_cast<double>(kSamples - 1)));
        } else if (c.kind == SsiCurve::Kind::Circle) {
            for (int i = 0; i < kSamples; ++i)
                judge(c.evaluate(2.0 * CAD_0::brep::kTwoPi * static_cast<double>(i) /
                                 static_cast<double>(kSamples)));
        } else {
            for (const Vec3d& q : locators[k]->grid)
                judge(q);
        }
        if (!(rev <= kBand)) {
            why = "beyond band: the kernel curve leaves the oracle edge (reverse " + fmt(rev) +
                  " mm, forward " + fmt(fwd) + " mm)";
            worst = std::max(worst, rev);
            return false;
        }
    }
    return true;
}

// A FAIL is one of the three named causes — never an unnamed fourth.
bool fail_is_named(const GroupResult& g) {
    return g.answered || g.note.rfind("silence", 0) == 0 || g.note.rfind("crash", 0) == 0;
}

// One surface pair: the trinary verdict.
GroupResult classify_group(const OraclePart& part, const std::vector<int>& edges,
                           const std::vector<Operand>& operands) {
    const OraclePair& first = part.pairs[static_cast<std::size_t>(edges[0])];
    const OracleSurface& A = part.surfaces[static_cast<std::size_t>(first.surface_a)];
    const OracleSurface& B = part.surfaces[static_cast<std::size_t>(first.surface_b)];
    const bool axis_x_cylinder = (A.kind == "cylinder" && axis_is(A.axis, {1.0, 0.0, 0.0})) ||
                                 (B.kind == "cylinder" && axis_is(B.axis, {1.0, 0.0, 0.0}));
    GroupResult g;
    for (int e : edges)
        g.residual = std::max(g.residual, part.pairs[static_cast<std::size_t>(e)].residual);
    if (!kernel_kind(A.kind) || !kernel_kind(B.kind)) {
        g.verdict = PairVerdict::REJECT;
        g.note =
            std::string("non-kernel surface kind: ") + (!kernel_kind(A.kind) ? A.kind : B.kind);
        return g;
    }
    const Operand& op_a = operands[static_cast<std::size_t>(first.surface_a)];
    const Operand& op_b = operands[static_cast<std::size_t>(first.surface_b)];
    if (!op_a.gap.empty() || !op_b.gap.empty()) {
        g.verdict = PairVerdict::REJECT;
        g.note = "api gap: " + (!op_a.gap.empty() ? op_a.gap : op_b.gap);
        return g;
    }
    g.presented = true;
    SsiResult r;
    try {
        r = CAD_0::brep::ssi_query(*op_a.body, 0, *op_b.body, 0, kDecisionTol);
    } catch (const std::exception& e) {
        g.verdict = PairVerdict::REJECT;
        g.note = "exception: " + sanitize(e.what()).substr(0, 120);
        return g;
    }
    if (r.kind == SsiResult::Kind::OutOfTable) {
        g.verdict = PairVerdict::REJECT;
        g.note = refusal_name(r);
        // The table's generic wall for a pair it dispatches nowhere: when
        // the presented cylinder is the axis-X placement, the table's own
        // header says why — it reads the Y and Z placements only.
        if (axis_x_cylinder &&
            r.message.find("outside the analytic table's dispatch") != std::string::npos)
            g.note = "cylinder (axis X) ×" + (A.kind == "cylinder" ? B.kind : A.kind) +
                     " — the axis-X cylinder placement is not in the table's dispatch (it reads Y "
                     "and Z)";
    } else if (r.kind == SsiResult::Kind::Coincident) {
        g.verdict = PairVerdict::REJECT;
        g.note = "co-radial degenerate (Coincident — the dedup rule's trigger)";
    } else if (r.curves.empty()) {
        g.verdict = PairVerdict::FAIL;
        g.cause = "silence";
        g.note = "silence: the table answered " + kind_name(r.kind) + " on a pair that shares " +
                 std::to_string(edges.size()) + " edge(s) — " + sanitize(r.message).substr(0, 80);
    } else {
        g.answered = true;
        g.answer_kind = kind_name(r.kind);
        std::vector<std::unique_ptr<SplineLocator>> locators(r.curves.size());
        for (std::size_t k = 0; k < r.curves.size(); ++k)
            if (r.curves[k].kind == SsiCurve::Kind::Spline)
                locators[k] = std::make_unique<SplineLocator>(r.curves[k]);
        std::string why;
        double worst = 0.0;
        bool pass = true;
        for (int e : edges) {
            double w = 0.0;
            if (!edge_passes(part.pairs[static_cast<std::size_t>(e)], r, locators, why, w)) {
                pass = false;
                worst = std::max(worst, w);
                break;
            }
            worst = std::max(worst, w);
        }
        g.distance = worst;
        if (pass) {
            g.verdict = PairVerdict::PASS;
            g.note = kind_name(r.kind) + ", max distance " + fmt(worst) + " mm";
        } else {
            g.verdict = PairVerdict::FAIL;
            g.cause = "beyond band";
            g.note = kind_name(r.kind) + ": " + why;
        }
    }
    return g;
}

// ---------------------------------------------------------------------------
// The corpus run
// ---------------------------------------------------------------------------

struct Group {
    int a{-1};
    int b{-1};
    std::vector<int> edges; // indices into part.pairs
};

std::vector<Group> group_pairs(const OraclePart& part) {
    std::map<std::pair<int, int>, std::vector<int>> by_key;
    for (std::size_t i = 0; i < part.pairs.size(); ++i)
        by_key[{part.pairs[i].surface_a, part.pairs[i].surface_b}].push_back(static_cast<int>(i));
    std::vector<Group> out;
    out.reserve(by_key.size());
    for (const auto& [key, edges] : by_key)
        out.push_back(Group{key.first, key.second, edges});
    return out;
}

struct PartOutcome {
    PartVerdict ingest{PartVerdict::INGEST_OK};
    std::string note;
    std::vector<GroupResult> results;
    int presented{0}; // surface pairs that reached the table
    int crashes{0};
};

// The per-group record a child hands the parent: one line per group.
std::string encode(const GroupResult& g) {
    std::ostringstream os;
    os << (g.verdict == PairVerdict::PASS     ? "P"
           : g.verdict == PairVerdict::REJECT ? "R"
                                              : "F")
       << '\t' << (g.answered ? 1 : 0) << '\t' << (g.presented ? 1 : 0) << '\t' << g.cause << '\t'
       << std::setprecision(17) << g.distance << '\t' << std::setprecision(17) << g.residual << '\t'
       << sanitize(g.answer_kind) << '\t' << sanitize(g.note) << '\n';
    return os.str();
}

GroupResult decode(const std::string& line) {
    GroupResult g;
    std::istringstream is(line);
    std::string verdict, answered, presented, cause, distance, residual, answer_kind, note;
    std::getline(is, verdict, '\t');
    std::getline(is, answered, '\t');
    std::getline(is, presented, '\t');
    std::getline(is, cause, '\t');
    std::getline(is, distance, '\t');
    std::getline(is, residual, '\t');
    std::getline(is, answer_kind, '\t');
    std::getline(is, note);
    g.verdict = verdict == "P"   ? PairVerdict::PASS
                : verdict == "R" ? PairVerdict::REJECT
                                 : PairVerdict::FAIL;
    g.answered = answered == "1";
    g.presented = presented == "1";
    g.cause = cause;
    g.answer_kind = answer_kind;
    g.distance = std::strtod(distance.c_str(), nullptr);
    g.residual = std::strtod(residual.c_str(), nullptr);
    g.note = note;
    return g;
}

std::vector<std::string> complete_lines(const std::string& buffer) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    for (;;) {
        const std::size_t nl = buffer.find('\n', start);
        if (nl == std::string::npos)
            break;
        lines.push_back(buffer.substr(start, nl - start));
        start = nl + 1;
    }
    return lines;
}

std::string crash_status(int status) {
#if !defined(_WIN32)
    if (WIFEXITED(status))
        return "exit status " + std::to_string(WEXITSTATUS(status));
    if (WIFSIGNALED(status))
        return "signal " + std::to_string(WTERMSIG(status));
    return "unknown status";
#else
    (void)status;
    return "unknown status";
#endif
}

#if !defined(_WIN32)
// The child's work: groups [start, end), one line each, flushed as it goes.
void classify_range_write(const OraclePart& part, const std::vector<Group>& groups,
                          const std::vector<Operand>& operands, int start, int end, int fd) {
    for (int i = start; i < end; ++i) {
        // One write per line: the parent's line count IS the progress.
        const Group& group = groups[static_cast<std::size_t>(i)];
        const std::string line = encode(classify_group(part, group.edges, operands));
        std::size_t written = 0;
        while (written < line.size()) {
            const ssize_t n = ::write(fd, line.data() + written, line.size() - written);
            if (n <= 0)
                return;
            written += static_cast<std::size_t>(n);
        }
    }
}
#endif

PartOutcome run_part(const OraclePart& part, const std::vector<Group>& groups,
                     const std::vector<Operand>& operands) {
    PartOutcome outcome;
    const int n = static_cast<int>(groups.size());
    outcome.results.assign(static_cast<std::size_t>(n), GroupResult{});
#if defined(_WIN32)
    for (int i = 0; i < n; ++i)
        outcome.results[static_cast<std::size_t>(i)] =
            classify_group(part, groups[static_cast<std::size_t>(i)].edges, operands);
#else
    int done = 0;
    while (done < n) {
        int fds[2];
        if (::pipe(fds) != 0)
            throw std::runtime_error("S11 harness: pipe() failed");
        const pid_t pid = ::fork();
        if (pid < 0) {
            ::close(fds[0]);
            ::close(fds[1]);
            throw std::runtime_error("S11 harness: fork() failed");
        }
        if (pid == 0) {
            ::close(fds[0]);
            classify_range_write(part, groups, operands, done, n, fds[1]);
            ::_exit(0);
        }
        ::close(fds[1]);
        std::string buffer;
        char chunk[4096];
        for (;;) {
            const ssize_t got = ::read(fds[0], chunk, sizeof(chunk));
            if (got <= 0)
                break;
            buffer.append(chunk, static_cast<std::size_t>(got));
        }
        int status = 0;
        while (::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
        }
        ::close(fds[0]);
        const std::vector<std::string> lines = complete_lines(buffer);
        for (const std::string& line : lines) {
            outcome.results[static_cast<std::size_t>(done)] = decode(line);
            ++done;
        }
        if (done == n) {
            if (!(WIFEXITED(status) && WEXITSTATUS(status) == 0)) {
                // The child died after its last line (a sanitizer at
                // exit): nothing is left to blame it on; the death is
                // on the record.
                ++outcome.crashes;
            }
            break;
        }
        GroupResult& crashed = outcome.results[static_cast<std::size_t>(done)];
        crashed.verdict = PairVerdict::FAIL;
        crashed.presented = true;
        crashed.cause = "crash";
        crashed.note = "crash: " + crash_status(status) + " — the kernel died on this pair";
        ++done;
        ++outcome.crashes;
    }
#endif
    for (const GroupResult& g : outcome.results)
        outcome.presented += g.presented ? 1 : 0;
    if (outcome.presented == 0 && n > 0) {
        outcome.ingest = PartVerdict::INGEST_FAIL;
        outcome.note = "no surface pair could be presented to the table";
        for (GroupResult& g : outcome.results) {
            g.verdict = PairVerdict::REJECT;
            g.note = "INGEST_FAIL (" + outcome.note + "): " + g.note;
        }
    }
    return outcome;
}

struct ManifestPart {
    std::string id;
    std::string step_file;
    std::string dump_file;
    std::string license;
    std::string source_url;
    std::string sha256;
};

std::vector<ManifestPart> read_manifest(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        corpus_defect("cannot open " + path.string());
    std::ostringstream ss;
    ss << in.rdbuf();
    const JsonValue doc = JsonValue::parse(ss.str());
    std::vector<ManifestPart> parts;
    for (const JsonValue& p : field(doc, "parts").as_array()) {
        ManifestPart m;
        m.id = field(p, "id").as_string();
        m.step_file = field(p, "step_file").as_string();
        m.dump_file = field(p, "dump_file").as_string();
        m.license = field(p, "license").as_string();
        m.source_url = field(p, "source_url").as_string();
        m.sha256 = field(p, "sha256").as_string();
        parts.push_back(m);
    }
    return parts;
}

struct Aggregate {
    int parts{0};
    int pairs{0};
    int pass{0};
    int reject{0};
    int fail{0};
    int answered{0};
    int presented{0};
    int ingest_fail{0};
    int crashes{0};
    std::map<std::string, int> reject_by_name;
    std::map<std::string, int> fail_by_cause;
    std::map<std::string, int> pass_by_answer;
};

struct CorpusRun {
    std::vector<PartOutcome> outcomes;
    Aggregate total;
};

// The corpus, read once: the manifest's parts in the manifest's order.
struct Corpus {
    std::vector<ManifestPart> manifest;
    std::vector<OraclePart> parts;
};

std::filesystem::path corpus_dir() {
    return std::filesystem::path(CAD_0_SOURCE_DIR) / "tests" / "corpus";
}

Corpus load_corpus() {
    Corpus corpus;
    corpus.manifest = read_manifest(corpus_dir() / "MANIFEST.json");
    for (const ManifestPart& m : corpus.manifest)
        corpus.parts.push_back(read_part(corpus_dir() / m.dump_file));
    return corpus;
}

CorpusRun run_corpus(const Corpus& corpus) {
    CorpusRun run;
    for (const OraclePart& part : corpus.parts) {
        // The axial extent of every cylinder and cone, from the real
        // edges: the kernel's finite classes need it.
        std::vector<double> v_min(part.surfaces.size(), std::numeric_limits<double>::infinity());
        std::vector<double> v_max(part.surfaces.size(), -std::numeric_limits<double>::infinity());
        for (const OraclePair& p : part.pairs) {
            for (const int sid : {p.surface_a, p.surface_b}) {
                const OracleSurface& s = part.surfaces[static_cast<std::size_t>(sid)];
                if (s.kind != "cylinder" && s.kind != "cone")
                    continue;
                for (const Vec3d& q : p.pts) {
                    const double v = (q - s.origin).dot(s.axis);
                    v_min[static_cast<std::size_t>(sid)] =
                        std::min(v_min[static_cast<std::size_t>(sid)], v);
                    v_max[static_cast<std::size_t>(sid)] =
                        std::max(v_max[static_cast<std::size_t>(sid)], v);
                }
            }
        }
        std::vector<Operand> operands;
        operands.reserve(part.surfaces.size());
        for (std::size_t i = 0; i < part.surfaces.size(); ++i)
            operands.push_back(make_operand(part.surfaces[i], v_min[i], v_max[i]));
        const std::vector<Group> groups = group_pairs(part);
        run.outcomes.push_back(run_part(part, groups, operands));
    }
    for (const PartOutcome& o : run.outcomes) {
        ++run.total.parts;
        if (o.ingest == PartVerdict::INGEST_FAIL)
            ++run.total.ingest_fail;
        run.total.crashes += o.crashes;
        run.total.presented += o.presented;
        for (const GroupResult& g : o.results) {
            ++run.total.pairs;
            switch (g.verdict) {
            case PairVerdict::PASS:
                ++run.total.pass;
                ++run.total.pass_by_answer[g.answer_kind];
                break;
            case PairVerdict::REJECT:
                ++run.total.reject;
                ++run.total.reject_by_name[g.note];
                break;
            case PairVerdict::FAIL:
                ++run.total.fail;
                ++run.total.fail_by_cause[g.cause.empty() ? "unnamed" : g.cause];
                break;
            }
            run.total.answered += g.answered ? 1 : 0;
        }
    }
    return run;
}

std::string percent(int num, int den) {
    std::ostringstream os;
    os << std::fixed << std::setprecision(2)
       << (den == 0 ? 0.0 : 100.0 * static_cast<double>(num) / static_cast<double>(den));
    return os.str();
}

std::string residual_str(double r) {
    std::ostringstream os;
    os << std::scientific << std::setprecision(1) << r;
    return os.str();
}

std::string build_report(const Corpus& corpus, const CorpusRun& run) {
    const Aggregate& t = run.total;
    std::ostringstream os;
    os << "# S11 — the refusal-rate baseline on the real STEP corpus (v1)\n\n";
    os << "Generated by `tests/unit/corpus/test_s11_corpus_baseline.cpp` over `tests/corpus/` — "
       << t.parts << " parts, oracle dumps from OCCT " << corpus.parts.front().occt_version
       << ". Kernel band 1e-7 mm; decision tolerance 1e-6 mm. Reproduce with "
          "`scripts/s11_baseline.sh` (or "
          "`CAD_0_S11_WRITE_REPORT=tests/corpus/report/baseline_v1.md "
          "<build>/bin/CAD_0_tests -tc=\"S11*\").` The rate is a product datum: the harness "
          "asserts that this report is the one the current kernel produces, never that the rate "
          "is a given number.\n\n";
    os << "## Aggregate\n\n";
    os << "| parts | surface pairs | PASS | REJECT | FAIL |\n";
    os << "|---|---|---|---|---|\n";
    os << "| " << t.parts << " | " << t.pairs << " | " << t.pass << " | " << t.reject << " | "
       << t.fail << " |\n\n";
    os << "- rate PASS: " << percent(t.pass, t.pairs) << " %\n";
    os << "- rate REJECT: " << percent(t.reject, t.pairs) << " %\n";
    os << "- rate FAIL: " << percent(t.fail, t.pairs) << " %\n";
    os << "- pairs the table answered (a curve returned): " << t.answered << " of " << t.pairs
       << " (" << percent(t.answered, t.pairs) << " %)\n";
    os << "- surface pairs presented to the table (kernel-typed and placeable): " << t.presented
       << " of " << t.pairs << "\n";
    os << "- parts INGEST_FAIL: " << t.ingest_fail
       << "; kernel crashes caught by the guard: " << t.crashes << "\n\n";
    os << "## REJECT by name\n\n| refusal | pairs |\n|---|---|\n";
    for (const auto& [name, count] : t.reject_by_name)
        os << "| " << name << " | " << count << " |\n";
    os << "\n## FAIL by cause\n\n| cause | pairs |\n|---|---|\n";
    for (const auto& [name, count] : t.fail_by_cause)
        os << "| " << name << " | " << count << " |\n";
    os << "\n## PASS by the table's answer kind\n\n| answer | pairs |\n|---|---|\n";
    for (const auto& [name, count] : t.pass_by_answer)
        os << "| " << name << " | " << count << " |\n";
    os << "\n## Per part\n\n";
    os << "| part | faces | surface pairs | PASS | REJECT | FAIL | INGEST | answered | max oracle "
          "residual on answered |\n";
    os << "|---|---|---|---|---|---|---|---|---|\n";
    for (std::size_t p = 0; p < corpus.parts.size(); ++p) {
        const OraclePart& part = corpus.parts[p];
        const PartOutcome& o = run.outcomes[p];
        int pass = 0, reject = 0, fail = 0, answered = 0;
        double residual = 0.0;
        for (const GroupResult& g : o.results) {
            pass += g.verdict == PairVerdict::PASS ? 1 : 0;
            reject += g.verdict == PairVerdict::REJECT ? 1 : 0;
            fail += g.verdict == PairVerdict::FAIL ? 1 : 0;
            if (g.answered) {
                ++answered;
                residual = std::max(residual, g.residual);
            }
        }
        os << "| " << part.id << " | " << part.faces << " | " << o.results.size() << " | " << pass
           << " | " << reject << " | " << fail << " | " << ingest_name(o.ingest) << " | "
           << answered << " | " << residual_str(residual) << " |\n";
    }
    os << "\n## Notes\n\n";
    os << "- REJECT names an explicit refusal. Its families: the non-kernel surface kinds (the "
          "oracle's `bspline_surface` and the like), the API gaps (a cylinder, cone or torus on an "
          "axis no public class places) and the table's own walls (OutOfTable, with the registered "
          "owner in the name).\n";
    os << "- FAIL is a pair the table neither refused nor answered within the band: silence "
          "(Empty/Point on a pair that shares an edge), a curve beyond the band, or a crash caught "
          "by the guard.\n";
    os << "- The oracle residual is the STEP edge curve's own distance from the two surfaces, as "
          "OCCT measures it: a FAIL on a pair whose residual exceeds the band is the oracle's "
          "noise, not the kernel's — the column is the discriminator.\n";
    return os.str();
}

// A Markdown table row split into cells (the report's own layout).
std::vector<std::string> table_cells(const std::string& line) {
    std::vector<std::string> cells;
    if (line.rfind("| ", 0) != 0)
        return cells;
    std::size_t start = 2;
    for (;;) {
        const std::size_t bar = line.find(" |", start);
        if (bar == std::string::npos)
            break;
        cells.push_back(line.substr(start, bar - start));
        start = bar + 3;
    }
    return cells;
}

bool numeric(const std::string& s) {
    return !s.empty() &&
           std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); });
}

// Parses the aggregate row and the by-name tables of a report.
bool parse_report_counts(const std::string& text, Aggregate& parsed) {
    std::istringstream is(text);
    std::string line;
    std::string section;
    while (std::getline(is, line)) {
        if (line.rfind("## ", 0) == 0)
            section = line.substr(3);
        const std::vector<std::string> cells = table_cells(line);
        if (cells.empty())
            continue;
        if (section == "Aggregate" && cells.size() == 5 && numeric(cells[0])) {
            parsed.parts = std::atoi(cells[0].c_str());
            parsed.pairs = std::atoi(cells[1].c_str());
            parsed.pass = std::atoi(cells[2].c_str());
            parsed.reject = std::atoi(cells[3].c_str());
            parsed.fail = std::atoi(cells[4].c_str());
        } else if (section == "REJECT by name" && cells.size() == 2 && numeric(cells[1])) {
            parsed.reject_by_name[cells[0]] = std::atoi(cells[1].c_str());
        } else if (section == "FAIL by cause" && cells.size() == 2 && numeric(cells[1])) {
            parsed.fail_by_cause[cells[0]] = std::atoi(cells[1].c_str());
        } else if (section == "PASS by the table's answer kind" && cells.size() == 2 &&
                   numeric(cells[1])) {
            parsed.pass_by_answer[cells[0]] = std::atoi(cells[1].c_str());
        }
    }
    return parsed.pairs > 0;
}

// SHA-256 (FIPS 180-4), in-house: the corpus's integrity is verified by
// the suite, not trusted — and no shell-out from a unit test.
class Sha256 {
public:
    void update(const void* data, std::size_t size) {
        const auto* bytes = static_cast<const unsigned char*>(data);
        for (std::size_t i = 0; i < size; ++i) {
            block_[used_++] = bytes[i];
            if (used_ == 64) {
                transform();
                used_ = 0;
            }
        }
        total_ += size;
    }

    std::string hexdigest() {
        const std::uint64_t bits = total_ * 8u;
        const unsigned char pad = 0x80u;
        update(&pad, 1);
        const unsigned char zero = 0u;
        while (used_ != 56)
            update(&zero, 1);
        std::array<unsigned char, 8> len{};
        for (int i = 0; i < 8; ++i)
            len[static_cast<std::size_t>(i)] =
                static_cast<unsigned char>((bits >> (56 - 8 * i)) & 0xffu);
        update(len.data(), 8); // used_ reaches 64 here: the final transform
        std::ostringstream os;
        for (const std::uint32_t w : h_)
            os << std::hex << std::setfill('0') << std::setw(8) << w;
        return os.str();
    }

private:
    static std::uint32_t rotr(std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

    void transform() {
        static const std::uint32_t k[64] = {
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u,
            0x923f82a4u, 0xab1c5ed5u, 0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
            0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u, 0xe49b69c1u, 0xefbe4786u,
            0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u,
            0x06ca6351u, 0x14292967u, 0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
            0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u, 0xa2bfe8a1u, 0xa81a664bu,
            0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au,
            0x5b9cca4fu, 0x682e6ff3u, 0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
            0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u};
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = (static_cast<std::uint32_t>(block_[4 * i]) << 24) |
                   (static_cast<std::uint32_t>(block_[4 * i + 1]) << 16) |
                   (static_cast<std::uint32_t>(block_[4 * i + 2]) << 8) |
                   static_cast<std::uint32_t>(block_[4 * i + 3]);
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::uint32_t a = h_[0], b = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6],
                      hh = h_[7];
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const std::uint32_t ch = (e & f) ^ (~e & g);
            const std::uint32_t t1 =
                hh + s1 + ch + k[static_cast<std::size_t>(i)] + w[static_cast<std::size_t>(i)];
            const std::uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const std::uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t t2 = s0 + maj;
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        h_[0] += a;
        h_[1] += b;
        h_[2] += c;
        h_[3] += d;
        h_[4] += e;
        h_[5] += f;
        h_[6] += g;
        h_[7] += hh;
    }

    std::array<unsigned char, 64> block_{};
    std::size_t used_{0};
    std::uint64_t total_{0};
    std::array<std::uint32_t, 8> h_{0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                    0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u};
};

std::string read_text(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

void write_text(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

bool file_contains_occt(const std::filesystem::path& path) {
    const std::string text = read_text(path);
    for (const char* needle : {"OCCT", "occt", "OpenCASCADE", "TKernel", "TKMath", "TKBRep",
                               "TKGeomAlgo", "TDocStd", "STEPControl", "Interface_Static"}) {
        if (text.find(needle) != std::string::npos)
            return true;
    }
    return false;
}

} // namespace

TEST_CASE("S11 corpus: the manifest is complete - license, provenance and hash for every part, "
          "dump present") {
    const Corpus corpus = load_corpus();
    const std::filesystem::path dir = corpus_dir();
    REQUIRE(corpus.manifest.size() >= 12);
    int shared_edges = 0;
    int classified_pairs = 0;
    for (std::size_t i = 0; i < corpus.manifest.size(); ++i) {
        const ManifestPart& m = corpus.manifest[i];
        const OraclePart& part = corpus.parts[i];
        CHECK_MESSAGE(m.id == part.id, "the dump's part_id must be the manifest's id");
        CHECK_FALSE(m.license.empty());
        CHECK_FALSE(m.source_url.empty());
        CHECK(m.step_file.rfind("step/", 0) == 0);
        CHECK(m.dump_file.rfind("oracle/", 0) == 0);
        const std::filesystem::path step = dir / m.step_file;
        REQUIRE_MESSAGE(std::filesystem::exists(step), "missing STEP file " << m.step_file);
        Sha256 hash;
        const std::string bytes = read_text(step);
        hash.update(bytes.data(), bytes.size());
        CHECK_MESSAGE(hash.hexdigest() == m.sha256, "sha256 mismatch on " << m.step_file);
        shared_edges += static_cast<int>(part.pairs.size());
        classified_pairs += static_cast<int>(group_pairs(part).size());
    }
    CHECK_MESSAGE(classified_pairs >= 50, "the corpus must carry >= 50 classifiable surface pairs");
    MESSAGE("S11 corpus: " << corpus.manifest.size() << " parts, " << shared_edges
                           << " shared edges, " << classified_pairs
                           << " surface pairs, oracle OCCT " << corpus.parts.front().occt_version);
}

TEST_CASE("S11 corpus: every dump is complete - versions, units, >= 512 samples per curve") {
    const Corpus corpus = load_corpus();
    // The harness's own digest of the empty string, against the known
    // answer: the hash above is verified before it verifies the corpus.
    Sha256 empty;
    CHECK(empty.hexdigest() == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    for (const OraclePart& part : corpus.parts) {
        CHECK_MESSAGE(part.dump_version == 1, part.id << ": dump_version");
        CHECK_FALSE(part.occt_version.empty());
        CHECK_MESSAGE(part.units == "mm",
                      part.id << ": the dump must be normalized to the kernel's mm");
        // read_part() already refused a dump declaring < 512 samples, a
        // curve carrying fewer, and a conic evaluation off OCCT's witnesses.
        for (const OraclePair& p : part.pairs)
            CHECK(static_cast<int>(p.pts.size()) >= 512);
    }
}

TEST_CASE("S11 harness: the baseline runs over the whole corpus, twice identically, and the "
          "committed report is its own") {
    const Corpus corpus = load_corpus();
    const CorpusRun first = run_corpus(corpus);
    const std::string report = build_report(corpus, first);
    // Every part accounted for, every pair classified exactly once.
    REQUIRE(first.outcomes.size() == corpus.parts.size());
    for (std::size_t p = 0; p < first.outcomes.size(); ++p) {
        const PartOutcome& o = first.outcomes[p];
        const std::vector<Group> groups = group_pairs(corpus.parts[p]);
        REQUIRE_MESSAGE(o.results.size() == groups.size(),
                        corpus.parts[p].id << ": every surface pair classified");
        const char* verbose_env = std::getenv("CAD_0_S11_VERBOSE");
        const bool verbose = verbose_env != nullptr;
        const bool verbose_all = verbose && std::string(verbose_env) == "all";
        for (std::size_t gi = 0; gi < o.results.size(); ++gi) {
            const GroupResult& g = o.results[gi];
            CHECK_MESSAGE(is_trinary(g.verdict), "the verdict is trinary");
            CHECK_FALSE(g.note.empty());
            if (g.verdict == PairVerdict::FAIL && g.presented)
                CHECK_MESSAGE(fail_is_named(g),
                              "a FAIL is silence, beyond-band or a crash: " << g.note);
            if (verbose && (verbose_all || g.verdict != PairVerdict::PASS))
                MESSAGE(std::string(verdict_name(g.verdict))
                        << " " << corpus.parts[p].id << " surfaces "
                        << corpus.parts[p].surfaces[static_cast<std::size_t>(groups[gi].a)].kind
                        << "×"
                        << corpus.parts[p].surfaces[static_cast<std::size_t>(groups[gi].b)].kind
                        << " | oracle residual " << g.residual << " | " << g.note);
        }
    }
    CHECK(first.total.pass + first.total.reject + first.total.fail - first.total.pairs == 0);
    // The names the report prints are the verdicts' own.
    int named = 0;
    for (const PartOutcome& o : first.outcomes)
        for (const GroupResult& g : o.results)
            named += verdict_name(g.verdict)[0] != '?' ? 1 : 0;
    CHECK(named == first.total.pairs);
    CHECK(first.total.pairs >= 50);
    if (const char* dest = std::getenv("CAD_0_S11_WRITE_REPORT")) {
        write_text(std::filesystem::path(dest), report);
        MESSAGE("S11: report written to " << std::string(dest));
    }
    // Twice identically: the same corpus, the same kernel, the same report.
    const CorpusRun second = run_corpus(corpus);
    CHECK(build_report(corpus, second) == report);
    // The committed report is the one this kernel produces.
    const std::filesystem::path committed = corpus_dir() / "report" / "baseline_v1.md";
    REQUIRE_MESSAGE(std::filesystem::exists(committed), "missing " << committed.string());
    Aggregate parsed;
    REQUIRE(parse_report_counts(read_text(committed), parsed));
    CHECK(parsed.parts == first.total.parts);
    CHECK(parsed.pairs == first.total.pairs);
    CHECK(parsed.pass == first.total.pass);
    CHECK(parsed.reject == first.total.reject);
    CHECK(parsed.fail == first.total.fail);
    CHECK(parsed.reject_by_name == first.total.reject_by_name);
    CHECK(parsed.fail_by_cause == first.total.fail_by_cause);
    CHECK(parsed.pass_by_answer == first.total.pass_by_answer);
    MESSAGE("S11 baseline: " << first.total.parts << " parts, " << first.total.pairs
                             << " pairs - PASS " << first.total.pass << ", REJECT "
                             << first.total.reject << ", FAIL " << first.total.fail << " (answered "
                             << first.total.answered << ")");
}

TEST_CASE("S11 scope: OCCT is absent from the build, the CI, core/ and bindings/") {
    const std::filesystem::path root = CAD_0_SOURCE_DIR;
    std::vector<std::filesystem::path> files = {root / "CMakeLists.txt",
                                                root / "CMakePresets.json"};
    for (const char* sub : {"cmake", ".github", "core", "bindings"})
        if (std::filesystem::exists(root / sub))
            for (const auto& entry : std::filesystem::recursive_directory_iterator(root / sub))
                if (entry.is_regular_file())
                    files.push_back(entry.path());
    for (const std::filesystem::path& f : files)
        if (file_contains_occt(f))
            FAIL_CHECK("OCCT named in " << f.string() << " - the oracle is offline (ADR-0051)");
}
