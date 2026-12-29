// tests/unit/io/test_s12_step_reader_corpus.cpp
//
// S12 — THE READER ON THE REAL CORPUS, CROSS-CHECKED AGAINST THE ORACLE
// (ADR-0052, the imposed frame's step 4): the kernel's own reader
// digests the twelve NIST parts byte for byte (the CRLF lesson of S11:
// nothing is normalized) and its inventory is compared, part by part,
// with the committed dumps of tests/corpus/oracle/ — the comparison
// truth, never the door (zero oracle code here: the dumps are data).
//
// WHAT IS COMPARED, per part (the prompt's product criterion):
//   * the surfaces: the multiset kind → count of the kernel-typed
//     geometric surfaces (the reader's records, deduplicated by their
//     parameters within the band) equals the dump's; every dump record
//     finds one reader record within band (positions and radii ≤ 1e-9 mm,
//     directions ≤ 1e-12 relative — the dump's own numbers are quantized
//     at 1e-12, so the band is pinned at 1e-9 / 1e-12 here, in code);
//   * the non-kernel surfaces: the reader lists them by their STEP
//     entity name, mapped to the oracle's kind name, and the counts
//     coincide with the dump's "listed by name alone";
//   * the surface pairs: the multiset of families (kindA × kindB) of
//     the edges two distinct surfaces share equals the dump's;
//   * the edges: every dump pair's conic curve matches a reader edge's
//     curve in parameters and range within band; every sampled (B-spline)
//     edge of the dump lies within the oracle's declared residual plus
//     the band of the reader's curve.
// A delta is a failure with its name; there is no "almost".
//
// DECLARED METADATA DELTA (not a geometry delta): the dump's
// `units_original` was read by a text regex — the first SI_UNIT in the
// file — and says MILLI.METRE for five parts and CENTI.METRE for
// nist_ftc_07_asme1_rd, while the solid of all six lives in a context
// whose LENGTH_UNIT is the INCH (a CONVERSION_BASED_UNIT over
// CENTI.METRE, 2.54 × 10 mm): the reader follows the chain and declares
// INCH, factor 25.4; the dumps' coordinates were always mm (the oracle
// converts on read), so every geometric comparison below holds. The TU
// pins the reader's declaration and names the six parts.
//
// THE ORACLE'S EDGE REPAIRS, declared: its reader splits an edge closed
// on itself (the same vertex at both ends) into halves or quarters — on
// the corpus, 48 of the 310 closed shared edges — and turns a closed
// B-spline edge into a PERIODIC curve, which is the file's curve only
// when the first `degree` poles repeat at its end. The reader keeps the
// file's edge and the file's curve (ADR-0051: the 3D curve is the
// authority). Every dump pair is therefore matched to a reader edge —
// the pieces of a split edge to the one closed edge, their sweeps tiling
// its full turn — and a split edge counts twice in the family multiset.
// The dump pairs whose samples lie off the file's curve (FTC-10's
// re-parametrized B-splines, up to 0.0053 mm) are the cross-check's
// NAMED DELTAS, pinned by count and by signature; any other delta is a
// failure.

#include <doctest/doctest.h>

#include "CAD_0/io/json.hpp"
#include "CAD_0/io/step.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

using CAD_0::io::json::JsonValue;
using CAD_0::io::step::CurveRecord;
using CAD_0::io::step::ReadResult;
using CAD_0::io::step::SurfaceRecord;
using CAD_0::math::Vec3d;

// The bands, pinned on the dumps' format: their numbers are quantized at
// 1e-12 mm, the files carry ~15 significant digits.
constexpr double kPosBand = 1e-9;   // mm — positions and radii
constexpr double kDirBand = 1e-12;  // relative — directions
constexpr double kTwoPi = 6.28318530717958647692;
constexpr int kNoRecord = -1000;    // a dump kernel-typed surface without a reader record

std::filesystem::path corpus_dir() { return std::filesystem::path(CAD_0_SOURCE_DIR) / "tests" / "corpus"; }

std::string read_bytes(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    REQUIRE(in.good());
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

const JsonValue& field(const JsonValue& obj, const char* key) {
    const JsonValue* f = obj.find(key);
    REQUIRE_MESSAGE(f != nullptr, "the dump lacks the field '", key, "'");
    return *f;
}

double number(const JsonValue& v) {
    REQUIRE(v.is_number());
    return v.as_number();
}

Vec3d read_vec3(const JsonValue& a) {
    REQUIRE(a.is_array());
    REQUIRE(a.as_array().size() == 3);
    return {number(a.as_array()[0]), number(a.as_array()[1]), number(a.as_array()[2])};
}

std::string v3(const Vec3d& v) { return std::to_string(v.x) + "," + std::to_string(v.y) + "," + std::to_string(v.z); }

std::string kind_of(const JsonValue& surface) { return field(surface, "kind").as_string(); }

double range_of(const JsonValue& pair) {
    const JsonValue& range = field(field(pair, "oracle_curve"), "range");
    return number(range.as_array()[1]) - number(range.as_array()[0]);
}

// The oracle's kind name for a surface the kernel vocabulary does not carry.
std::string oracle_kind(const std::string& entity) {
    static const std::map<std::string, std::string> names = {
        {"B_SPLINE_SURFACE_WITH_KNOTS", "bspline_surface"}, {"B_SPLINE_SURFACE", "bspline_surface"},
        {"BEZIER_SURFACE", "bezier_surface"},               {"SURFACE_OF_REVOLUTION", "surface_of_revolution"},
        {"SURFACE_OF_LINEAR_EXTRUSION", "surface_of_extrusion"}, {"OFFSET_SURFACE", "offset_surface"}};
    const auto it = names.find(entity);
    return it != names.end() ? it->second : "other_surface";
}

std::string kind_name(const SurfaceRecord& s) {
    switch (s.kind) {
    case SurfaceRecord::Kind::Plane: return "plane";
    case SurfaceRecord::Kind::Cylinder: return "cylinder";
    case SurfaceRecord::Kind::Cone: return "cone";
    case SurfaceRecord::Kind::Sphere: return "sphere";
    case SurfaceRecord::Kind::Torus: return "torus";
    case SurfaceRecord::Kind::NotKernel: return oracle_kind(s.entity);
    }
    return "?";
}

bool within_pos(const Vec3d& a, const Vec3d& b) { return (a - b).length() <= kPosBand; }
bool within_dir(const Vec3d& a, const Vec3d& b) {
    const double len = a.length() * b.length();
    if (!(len > 0.0)) return false;
    return std::abs(a.dot(b) / len) >= 1.0 - kDirBand;
}

bool kernel_typed(const std::string& kind) {
    return kind == "plane" || kind == "cylinder" || kind == "cone" || kind == "sphere" || kind == "torus";
}

// Does a reader record agree with a dump record within band?
bool surface_agrees(const SurfaceRecord& r, const JsonValue& d) {
    const std::string kind = kind_of(d);
    if (kind_name(r) != kind) return false;
    if (!within_pos(r.origin, read_vec3(field(d, "origin")))) return false;
    if (kind == "plane") return within_dir(r.normal, read_vec3(field(d, "normal")));
    if (kind == "cylinder")
        return within_dir(r.axis, read_vec3(field(d, "axis"))) &&
               std::abs(r.radius - number(field(d, "radius"))) <= kPosBand;
    if (kind == "cone")
        return within_dir(r.axis, read_vec3(field(d, "axis"))) &&
               std::abs(r.ref_radius - number(field(d, "ref_radius"))) <= kPosBand &&
               std::abs(r.tan_semi_angle - number(field(d, "tan_semi_angle"))) <= kPosBand;
    if (kind == "sphere")
        return within_dir(r.pole, read_vec3(field(d, "pole"))) &&
               within_dir(r.azimuth, read_vec3(field(d, "azimuth"))) &&
               std::abs(r.radius - number(field(d, "radius"))) <= kPosBand;
    return within_dir(r.axis, read_vec3(field(d, "axis"))) &&
           std::abs(r.major_radius - number(field(d, "major_radius"))) <= kPosBand &&
           std::abs(r.minor_radius - number(field(d, "minor_radius"))) <= kPosBand;
}

// The reader's unique surfaces: the kernel-typed records deduplicated by
// their parameters within band; every face gets a key — the unique index
// for a kernel-typed record, or -1000 - (the face's index) for a
// non-kernel one (the oracle lists those per face).
struct Inventory {
    std::vector<SurfaceRecord> unique;  // kernel-typed, in first-seen order
    std::vector<int> face_surface;      // per face: the key
    std::map<std::string, int> not_kernel;  // the oracle's kind name → faces
};

Inventory inventory_of(const ReadResult& r) {
    Inventory inv;
    for (const auto& face : r.faces) {
        if (face.surface.kind == SurfaceRecord::Kind::NotKernel) {
            ++inv.not_kernel[oracle_kind(face.surface.entity)];
            inv.face_surface.push_back(-1000 - static_cast<int>(inv.face_surface.size()));
            continue;
        }
        int index = -1;
        for (std::size_t i = 0; i < inv.unique.size() && index < 0; ++i) {
            // The same record within band: the candidate against the face's.
            const SurfaceRecord& u = inv.unique[i];
            if (u.kind != face.surface.kind) continue;
            bool same = within_pos(u.origin, face.surface.origin);
            if (same) {
                switch (face.surface.kind) {
                case SurfaceRecord::Kind::Plane: same = within_dir(u.normal, face.surface.normal); break;
                case SurfaceRecord::Kind::Cylinder:
                    same = within_dir(u.axis, face.surface.axis) && std::abs(u.radius - face.surface.radius) <= kPosBand;
                    break;
                case SurfaceRecord::Kind::Cone:
                    same = within_dir(u.axis, face.surface.axis) &&
                           std::abs(u.ref_radius - face.surface.ref_radius) <= kPosBand &&
                           std::abs(u.tan_semi_angle - face.surface.tan_semi_angle) <= kPosBand;
                    break;
                case SurfaceRecord::Kind::Sphere:
                    same = within_dir(u.pole, face.surface.pole) && within_dir(u.azimuth, face.surface.azimuth) &&
                           std::abs(u.radius - face.surface.radius) <= kPosBand;
                    break;
                case SurfaceRecord::Kind::Torus:
                    same = within_dir(u.axis, face.surface.axis) &&
                           std::abs(u.major_radius - face.surface.major_radius) <= kPosBand &&
                           std::abs(u.minor_radius - face.surface.minor_radius) <= kPosBand;
                    break;
                case SurfaceRecord::Kind::NotKernel: same = false; break;
                }
            }
            if (same) index = static_cast<int>(i);
        }
        if (index < 0) {
            index = static_cast<int>(inv.unique.size());
            inv.unique.push_back(face.surface);
        }
        inv.face_surface.push_back(index);
    }
    return inv;
}

// The distance of a point from the reader's curve, restricted to the edge's range.
double distance_in_range(const CurveRecord& c, const Vec3d& p) {
    if (c.kind == CurveRecord::Kind::Line) {
        double s = (p - c.location).dot(c.direction);
        s = std::max(c.t0, std::min(c.t1, s));
        return (c.evaluate(s) - p).length();
    }
    if (c.kind == CurveRecord::Kind::Circle) {
        const Vec3d d = p - c.location;
        const double h = d.dot(c.axis);
        const Vec3d radial = d - c.axis * h;
        const double rho = radial.length();
        const Vec3d y = c.axis.cross(c.x_dir);
        const double ang = std::atan2(radial.dot(y), radial.dot(c.x_dir));
        double a = ang;
        while (a < c.t0) a += kTwoPi;
        if (a <= c.t1) return std::sqrt((rho - c.radius) * (rho - c.radius) + h * h);
        return std::min((c.evaluate(c.t0) - p).length(), (c.evaluate(c.t1) - p).length());
    }
    // ellipse / B-spline: a scan over the range, then a golden-section refinement
    constexpr int kScan = 1024;
    double best_t = c.t0, best = std::numeric_limits<double>::infinity();
    const double step = (c.t1 - c.t0) / kScan;
    for (int i = 0; i <= kScan; ++i) {
        const double t = c.t0 + step * i;
        const double d = (c.evaluate(t) - p).length_sq();
        if (d < best) {
            best = d;
            best_t = t;
        }
    }
    double lo = std::max(c.t0, best_t - step), hi = std::min(c.t1, best_t + step);
    constexpr double gr = 0.6180339887498949;
    double x1 = hi - gr * (hi - lo), x2 = lo + gr * (hi - lo);
    double f1 = (c.evaluate(x1) - p).length_sq(), f2 = (c.evaluate(x2) - p).length_sq();
    for (int it = 0; it < 60; ++it) {
        if (f1 < f2) {
            hi = x2; x2 = x1; f2 = f1; x1 = hi - gr * (hi - lo); f1 = (c.evaluate(x1) - p).length_sq();
        } else {
            lo = x1; x1 = x2; f1 = f2; x2 = lo + gr * (hi - lo); f2 = (c.evaluate(x2) - p).length_sq();
        }
    }
    return std::sqrt(std::min(f1, f2));
}

// The oracle's periodic conversion: its reader turns a closed B-spline edge
// (the same vertex at both ends, the first pole equal to the last) into a
// PERIODIC curve, which is the file's curve only when the first `degree`
// poles repeat at the end; otherwise the dump's samples come from a curve
// the file does not carry (ADRs 0051/0052: the file's curve is the authority).
bool periodic_conversion_signature(const ReadResult& r, std::size_t ei) {
    const auto& e = r.edges[ei];
    const CurveRecord& c = e.curve;
    if (e.v0 != e.v1 || c.kind != CurveRecord::Kind::BSpline || c.poles.size() <= c.degree) return false;
    return (c.poles.front() - c.poles.back()).length() <= 1e-9;
}

// Does a reader edge's curve agree with a dump pair's oracle curve?
bool curve_agrees(const ReadResult& r, std::size_t edge_index, const JsonValue& pair, std::string& why,
                  double& worst_point) {
    worst_point = 0.0;
    const JsonValue& oc = field(pair, "oracle_curve");
    // A closed edge (the same vertex at both ends) serves the pieces the
    // oracle split it into: its range contains the dump's.
    const bool closed = r.edges[edge_index].v0 == r.edges[edge_index].v1;
    const std::string kind = field(oc, "kind").as_string();
    const CurveRecord& c = r.edges[edge_index].curve;
    const bool kind_ok = (kind == "line" && c.kind == CurveRecord::Kind::Line) ||
                         (kind == "circle" && c.kind == CurveRecord::Kind::Circle) ||
                         (kind == "ellipse" && c.kind == CurveRecord::Kind::Ellipse) ||
                         (kind == "sampled" && c.kind == CurveRecord::Kind::BSpline);
    if (!kind_ok) {
        why = "the curve kinds differ (dump " + kind + ", reader " + c.entity + ")";
        return false;
    }
    const double residual = number(field(pair, "on_surface_residual"));
    const double band = kind == "sampled" ? residual + kPosBand : kPosBand;
    if (kind == "line") {
        if (!within_pos(c.location, read_vec3(field(oc, "location")))) {
            why = "the line's location differs";
            return false;
        }
        if (!within_dir(c.direction, read_vec3(field(oc, "direction")))) {
            why = "the line's direction differs";
            return false;
        }
    } else if (kind == "circle") {
        if (!within_pos(c.location, read_vec3(field(oc, "location")))) {
            why = "the circle's centre differs: reader " + v3(c.location) + " vs dump " + v3(read_vec3(field(oc, "location")));
            return false;
        }
        if (std::abs(c.radius - number(field(oc, "radius"))) > kPosBand) {
            why = "the circle's radius differs";
            return false;
        }
        if (!within_dir(c.axis, read_vec3(field(oc, "axis"))) || !within_dir(c.x_dir, read_vec3(field(oc, "x_dir")))) {
            why = "the circle's axis or parameter-zero direction differs: reader " + v3(c.axis) + " x " + v3(c.x_dir) +
                  " vs dump " + v3(read_vec3(field(oc, "axis"))) + " x " + v3(read_vec3(field(oc, "x_dir")));
            return false;
        }
    } else if (kind == "ellipse") {
        if (!within_pos(c.location, read_vec3(field(oc, "location")))) {
            why = "the ellipse's centre differs: reader " + v3(c.location) + " vs dump " + v3(read_vec3(field(oc, "location")));
            return false;
        }
        if (std::abs(c.major_radius - number(field(oc, "major_radius"))) > kPosBand ||
            std::abs(c.minor_radius - number(field(oc, "minor_radius"))) > kPosBand) {
            why = "the ellipse's semi-axes differ";
            return false;
        }
        if (!within_dir(c.axis, read_vec3(field(oc, "axis"))) || !within_dir(c.x_dir, read_vec3(field(oc, "x_dir")))) {
            why = "the ellipse's axis or parameter-zero direction differs: reader " + v3(c.axis) + " x " + v3(c.x_dir) +
                  " vs dump " + v3(read_vec3(field(oc, "axis"))) + " x " + v3(read_vec3(field(oc, "x_dir")));
            return false;
        }
    }
    // The range: the oracle keeps a TRIMMED_CURVE's parameters as written
    // (beyond 2π) and splits some closed edges into halves or quarters (see
    // the header); the dump's range must lie INSIDE the reader's — modulo
    // the full turn for the periodic kinds — never the reverse.
    const JsonValue& range = field(oc, "range");
    const double r0 = number(range.as_array()[0]), r1 = number(range.as_array()[1]);
    const bool periodic = kind == "circle" || kind == "ellipse";
    // A closed periodic edge is the full turn: the oracle's range may start
    // anywhere (the vertex's parameter); the dump's sweep is at most a period.
    const bool inside = closed && periodic ? (r1 - r0) <= (c.t1 - c.t0) + kPosBand
                       : closed           ? r0 >= c.t0 - kPosBand && r1 <= c.t1 + kPosBand
                       : periodic         ? (r1 - r0) <= (c.t1 - c.t0) + kPosBand
                                          : std::abs(c.t0 - r0) <= kPosBand && std::abs(c.t1 - r1) <= kPosBand;
    if (!inside) {
        why = "the dump's range [" + std::to_string(r0) + ", " + std::to_string(r1) + "] lies outside the reader's [" +
              std::to_string(c.t0) + ", " + std::to_string(c.t1) + "]";
        return false;
    }
    // The points: the witnesses, and every sample for a sampled curve.
    for (const JsonValue& p : field(oc, "witness").as_array()) {
        const double d = distance_in_range(c, read_vec3(p));
        if (d > band) {
            why = "a witness point lies outside the band: " + std::to_string(d) + " mm";
            return false;
        }
    }
    if (const JsonValue* samples = oc.find("samples")) {
        for (const JsonValue& p : samples->as_array()) {
            const double d = distance_in_range(c, read_vec3(p));
            if (d > worst_point) worst_point = d;
        }
        if (worst_point > band) {
            why = "a sample lies outside the band: " + std::to_string(worst_point) + " mm (residual " + std::to_string(residual) + ")";
            return false;
        }
    }
    return true;
}

struct PartVerdict {
    std::string id;
    bool read{false};
    std::string error;
    std::string units_declared;
    double units_factor{1.0};
    std::size_t faces{0}, built{0}, dump_faces{0};
    std::map<std::string, int> reader_kinds_all, dump_kinds, reader_not_kernel, dump_not_kernel;
    std::map<std::string, int> reader_pairs, dump_pairs;
    std::size_t pairs_total{0}, pairs_matched{0}, pairs_unmatched{0}, pairs_named_delta{0};
    std::size_t edges_without_pair{0}, closed_shared{0}, closed_split{0};
    double named_delta_worst{0.0};
    std::map<std::string, int> unmatched_by, named_delta_by;
    std::vector<std::string> failures;
};

std::string families(const std::map<std::string, int>& m) {
    std::ostringstream os;
    for (const auto& [k, n] : m) os << k << "=" << n << " ";
    return os.str();
}

} // namespace

TEST_CASE("S12 corpus: the reader digests the twelve parts byte for byte and its inventory matches the oracle") {
    const std::filesystem::path root = corpus_dir();
    const JsonValue manifest = JsonValue::parse(read_bytes(root / "MANIFEST.json"));
    std::vector<PartVerdict> verdicts;
    for (const JsonValue& m : field(manifest, "parts").as_array()) {
        PartVerdict v;
        v.id = field(m, "id").as_string();
        const std::string step_file = field(m, "step_file").as_string();
        const std::string dump_file = field(m, "dump_file").as_string();
        const std::string bytes = read_bytes(root / step_file);
        const JsonValue dump = JsonValue::parse(read_bytes(root / dump_file));
        const JsonValue& counts = field(dump, "counts");
        v.dump_faces = static_cast<std::size_t>(number(field(counts, "faces")));
        try {
            const ReadResult r = CAD_0::io::step::read_body(bytes);
            v.read = true;
            v.units_declared = r.units_declared;
            v.units_factor = r.units_factor_to_mm;
            v.faces = r.faces.size();
            for (const auto& f : r.faces)
                if (f.built) ++v.built;
            // ---- the surfaces
            Inventory inv = inventory_of(r);
            for (const SurfaceRecord& s : inv.unique) ++v.reader_kinds_all[kind_name(s)];
            for (const auto& [k, n] : inv.not_kernel) {
                v.reader_not_kernel[k] += n;
                v.reader_kinds_all[k] += n;
            }
            const JsonValue& dump_surfaces = field(dump, "surfaces");
            std::vector<int> dump_to_reader;
            for (const JsonValue& s : dump_surfaces.as_array()) {
                const std::string kind = kind_of(s);
                ++v.dump_kinds[kind];
                int found = kNoRecord;
                if (kernel_typed(kind)) {
                    for (std::size_t i = 0; i < inv.unique.size(); ++i) {
                        if (std::find(dump_to_reader.begin(), dump_to_reader.end(), static_cast<int>(i)) != dump_to_reader.end())
                            continue;
                        if (surface_agrees(inv.unique[i], s)) {
                            found = static_cast<int>(i);
                            break;
                        }
                    }
                } else {
                    found = -2000;  // a non-kernel record: matched per face below
                }
                dump_to_reader.push_back(found);
            }
            for (std::size_t di = 0; di < dump_to_reader.size(); ++di) {
                if (dump_to_reader[di] != kNoRecord || v.failures.size() >= 10) continue;
                const JsonValue& ds = dump_surfaces.as_array()[di];
                std::ostringstream line;
                line << "dump surface " << di << " (" << kind_of(ds) << ") has no reader record; nearest: ";
                double best = 1e300;
                std::string desc;
                for (const SurfaceRecord& u : inv.unique) {
                    if (kind_name(u) != kind_of(ds)) continue;
                    const double d = (u.origin - read_vec3(field(ds, "origin"))).length();
                    if (d < best) {
                        best = d;
                        std::ostringstream os;
                        os << "origin off " << d << " mm";
                        if (kind_of(ds) == "cylinder")
                            os << ", axis dot " << u.axis.dot(read_vec3(field(ds, "axis"))) << ", radius off "
                               << std::abs(u.radius - number(field(ds, "radius")));
                        if (kind_of(ds) == "sphere")
                            os << ", pole dot " << u.pole.dot(read_vec3(field(ds, "pole"))) << ", azimuth dot "
                               << u.azimuth.dot(read_vec3(field(ds, "azimuth")));
                        desc = os.str();
                    }
                }
                v.failures.push_back(line.str() + desc);
            }
            v.dump_not_kernel = v.dump_kinds;
            for (const char* k : {"plane", "cylinder", "cone", "sphere", "torus"}) v.dump_not_kernel.erase(k);
            // ---- the adjacency: every edge's faces, with multiplicity
            std::vector<std::vector<int>> edge_faces(r.edges.size());
            for (std::size_t fi = 0; fi < r.faces.size(); ++fi)
                for (const auto& loop : r.faces[fi].loops)
                    for (const auto& ce : loop.coedges)
                        edge_faces[static_cast<std::size_t>(ce.edge)].push_back(static_cast<int>(fi));
            std::vector<bool> edge_used(r.edges.size(), false);
            std::vector<int> served(r.edges.size(), 0);
            std::vector<int> named_served(r.edges.size(), 0);
            std::vector<double> served_sweep(r.edges.size(), 0.0);
            // ---- the surface pairs and their curves
            for (const JsonValue& pair : field(dump, "face_pairs").as_array()) {
                ++v.pairs_total;
                const int da = static_cast<int>(number(field(pair, "surface_a")));
                const int db = static_cast<int>(number(field(pair, "surface_b")));
                const JsonValue& sa = dump_surfaces.as_array()[static_cast<std::size_t>(da)];
                const JsonValue& sb = dump_surfaces.as_array()[static_cast<std::size_t>(db)];
                std::string ka = kind_of(sa), kb = kind_of(sb);
                if (ka > kb) std::swap(ka, kb);
                ++v.dump_pairs[ka + "x" + kb];
                int ua = dump_to_reader[static_cast<std::size_t>(da)];
                int ub = dump_to_reader[static_cast<std::size_t>(db)];
                if (ua > ub) std::swap(ua, ub);
                bool matched = false;
                std::string best_why;
                int candidates = 0;
                bool signature = false;  // some candidate carries the periodic-conversion signature
                double worst_deviation = 0.0;
                for (std::size_t ei = 0; ei < r.edges.size() && !matched; ++ei) {
                    if (r.edges[ei].degenerate) continue;
                    const auto& fl = edge_faces[ei];
                    std::set<int> distinct(fl.begin(), fl.end());
                    if (distinct.size() != 2) continue;
                    // The two sides must pair up: a kernel-typed dump record meets its
                    // matched reader record; a non-kernel one meets any reader face of
                    // that kind.
                    const int ra = inv.face_surface[static_cast<std::size_t>(fl[0])];
                    const int rb = inv.face_surface[static_cast<std::size_t>(fl[1])];
                    const std::string k0 = kind_name(r.faces[static_cast<std::size_t>(fl[0])].surface);
                    const std::string k1 = kind_name(r.faces[static_cast<std::size_t>(fl[1])].surface);
                    const bool direct = (ua >= 0 ? ra == ua : ra < 0 && k0 == ka) &&
                                        (ub >= 0 ? rb == ub : rb < 0 && k1 == kb);
                    const bool crossed = (ua >= 0 ? rb == ua : rb < 0 && k1 == ka) &&
                                         (ub >= 0 ? ra == ub : ra < 0 && k0 == kb);
                    if (!direct && !crossed) continue;
                    // A closed edge (the same vertex at both ends) serves every piece the
                    // oracle split it into; any other edge serves one.
                    const bool closed = r.edges[ei].v0 == r.edges[ei].v1;
                    if (!closed && edge_used[ei]) continue;
                    std::string why;
                    double worst = 0.0;
                    ++candidates;
                    if (curve_agrees(r, ei, pair, why, worst)) {
                        matched = true;
                        edge_used[ei] = true;
                        ++served[ei];
                        served_sweep[ei] += range_of(pair);
                    } else {
                        best_why = best_why.empty() ? why : best_why + " | " + why;
                        if (periodic_conversion_signature(r, ei)) {
                            signature = true;
                            worst_deviation = std::max(worst_deviation, worst);
                        }
                    }
                }
                if (matched) {
                    ++v.pairs_matched;
                } else if (candidates > 0 && signature && kind_of(field(pair, "oracle_curve")) == "sampled" &&
                           worst_deviation <= 0.006) {
                    // The named delta: the oracle's periodic conversion of a closed
                    // B-spline edge (measured: up to 0.0054 mm on nist_ftc_10).
                    ++v.pairs_named_delta;
                    for (std::size_t ei = 0; ei < r.edges.size(); ++ei) {
                        const auto& fl2 = edge_faces[ei];
                        std::set<int> d2(fl2.begin(), fl2.end());
                        if (d2.size() != 2 || !periodic_conversion_signature(r, ei)) continue;
                        const int p0 = inv.face_surface[static_cast<std::size_t>(fl2[0])];
                        const int p1 = inv.face_surface[static_cast<std::size_t>(fl2[1])];
                        if (p0 == ua || p0 == ub || p1 == ua || p1 == ub) {
                            ++named_served[ei];
                            break;
                        }
                    }
                    v.named_delta_worst = std::max(v.named_delta_worst, worst_deviation);
                    ++v.named_delta_by["the oracle's periodic conversion of a closed B-spline edge"];
                } else {
                    ++v.pairs_unmatched;
                    const char* category = ua == kNoRecord ? "a dump surface without a reader record"
                                           : best_why.empty() ? "no reader edge joins those surfaces"
                                                              : "the curves disagree";
                    ++v.unmatched_by[category];
                    if (v.failures.size() < 14) {
                        const JsonValue& oc = field(pair, "oracle_curve");
                        std::ostringstream line;
                        line << std::string(category) << ": pair " << da << "/" << db << " (" << ka << "x" << kb
                             << ") dump curve " << field(oc, "kind").as_string();
                        if (const JsonValue* l = oc.find("location")) line << " at " << v3(read_vec3(*l));
                        if (const JsonValue* a = oc.find("axis")) line << " axis " << v3(read_vec3(*a));
                        if (const JsonValue* x = oc.find("x_dir")) line << " x " << v3(read_vec3(*x));
                        line << " range [" << number(field(oc, "range").as_array()[0]) << ", "
                             << number(field(oc, "range").as_array()[1]) << "]";
                        line << " candidates: " << best_why;
                        v.failures.push_back(line.str());
                    }
                }
            }
            // The reader's own pair families, for the multiset comparison: a
            // shared edge counts once, or as many times as the oracle split it
            // (a closed edge: the pieces' sweeps must tile its full turn).
            for (std::size_t ei = 0; ei < r.edges.size(); ++ei) {
                const auto& fl = edge_faces[ei];
                std::set<int> distinct(fl.begin(), fl.end());
                if (fl.size() != 2 || distinct.size() != 2 || r.edges[ei].degenerate) continue;
                const int ra = inv.face_surface[static_cast<std::size_t>(fl[0])];
                const int rb = inv.face_surface[static_cast<std::size_t>(fl[1])];
                if (ra == rb && ra >= 0) continue;  // the same kernel-typed record twice
                const std::string ka = kind_name(r.faces[static_cast<std::size_t>(fl[0])].surface);
                const std::string kb = kind_name(r.faces[static_cast<std::size_t>(fl[1])].surface);
                const std::string family = std::min(ka, kb) + "x" + std::max(ka, kb);
                const bool closed = r.edges[ei].v0 == r.edges[ei].v1;
                const bool signature = periodic_conversion_signature(r, ei);
                const int n = served[ei] + (closed && signature ? named_served[ei] : 0);
                if (n == 0) {
                    ++v.edges_without_pair;
                    v.failures.push_back("the reader has a " + family + " edge the oracle has no pair for");
                    continue;
                }
                if (!closed && n != 1) {
                    ++v.edges_without_pair;
                    v.failures.push_back("an open " + family + " edge served " + std::to_string(n) + " dump pairs");
                    continue;
                }
                if (closed && !signature) {
                    ++v.closed_shared;
                    if (n > 1) ++v.closed_split;
                    const CurveRecord& c = r.edges[ei].curve;
                    const bool periodic = c.kind == CurveRecord::Kind::Circle || c.kind == CurveRecord::Kind::Ellipse;
                    const double whole = periodic ? kTwoPi : c.t1 - c.t0;
                    if (std::abs(served_sweep[ei] - whole) > 1e-6) {
                        ++v.edges_without_pair;
                        v.failures.push_back("a closed " + family + " edge's oracle pieces sweep " + std::to_string(served_sweep[ei]) +
                                             ", not its full turn");
                        continue;
                    }
                }
                v.reader_pairs[family] += n;
            }
        } catch (const CAD_0::io::step::StepError& e) {
            v.error = e.what();
        }
        verdicts.push_back(v);
    }

    REQUIRE(verdicts.size() == 12);
    std::ostringstream report;
    for (const PartVerdict& v : verdicts) {
        report << "\n== " << v.id << ": ";
        if (!v.read) {
            report << "REFUSED: " << v.error;
            CHECK_MESSAGE(false, "S12 corpus: " << v.id << " was refused: " << v.error);
            continue;
        }
        report << "units " << v.units_declared << " (x" << v.units_factor << "), faces " << v.faces << " (built " << v.built
               << ", dump " << v.dump_faces << "), pairs " << v.pairs_matched << "/" << v.pairs_total;
        CHECK_MESSAGE(v.faces == v.dump_faces, "S12 corpus ", v.id, ": faces ", v.faces, " vs dump ", v.dump_faces);
        CHECK_MESSAGE(v.reader_kinds_all == v.dump_kinds, "S12 corpus ", v.id, ": the surface kinds differ (reader vs dump)");
        CHECK_MESSAGE(v.reader_not_kernel == v.dump_not_kernel, "S12 corpus ", v.id,
                      ": the non-kernel surface counts differ (reader vs dump)");
        CHECK_MESSAGE(v.reader_pairs == v.dump_pairs, "S12 corpus ", v.id, ": the surface pair families differ (reader vs dump)");
        CHECK_MESSAGE(v.edges_without_pair == 0, "S12 corpus ", v.id, ": ", v.edges_without_pair,
                      " reader edges have no oracle pair");
        for (const auto& [k, n] : v.unmatched_by) report << "\n   unmatched: " << n << " x " << k;
        report << "\n   closed shared edges: " << v.closed_split << " split by the oracle of " << v.closed_shared
               << "; reader edges without an oracle pair: " << v.edges_without_pair;
        for (const auto& [k, n] : v.named_delta_by)
            report << "\n   named deltas: " << n << " x " << k << " (worst " << v.named_delta_worst << " mm)";
        for (const std::string& f : v.failures) report << "\n   " << f;
        report << "\n   surfaces: " << families(v.reader_kinds_all) << "| dump: " << families(v.dump_kinds);
        report << "\n   pairs: " << families(v.reader_pairs) << "| dump: " << families(v.dump_pairs);
        CHECK_MESSAGE(v.pairs_unmatched == 0, "S12 corpus ", v.id, ": ", v.pairs_unmatched, " of ", v.pairs_total,
                      " dump pairs unmatched; first: ", v.failures.empty() ? std::string("-") : v.failures.front());
        // The named deltas exist on one part only, and there by the measured count.
        if (v.id == "nist_ftc_10_asme1_rb") CHECK(v.pairs_named_delta == 5);
        else CHECK(v.pairs_named_delta == 0);
    }
    MESSAGE(report.str());
}

TEST_CASE("S12 corpus: the reader declares the units the solid's context carries - INCH on six parts where the dump's regex said otherwise") {
    const std::filesystem::path root = corpus_dir();
    // The six parts whose solid lives in an INCH context: the reader follows
    // the chain and declares it; the dumps' coordinates were mm all along.
    for (const char* id : {"nist_ctc_03_asme1_rc", "nist_ftc_06_asme1_rd", "nist_ftc_07_asme1_rd", "nist_ftc_08_asme1_rc",
                           "nist_ftc_09_asme1_rd", "nist_stc_09_asme1_ap242-e4"}) {
        const ReadResult r = CAD_0::io::step::read_body(read_bytes(root / "step" / (std::string(id) + ".stp")));
        CHECK_MESSAGE(r.units_declared == "INCH", id, ": units_declared = ", r.units_declared);
        CHECK(std::abs(r.units_factor_to_mm - 25.4) <= 1e-12);
    }
    // ftc_07 carries a CENTI.METRE unit in its chain — as the INCH's base —
    // and its cones' semi-angles in degrees.
    {
        const ReadResult r = CAD_0::io::step::read_body(read_bytes(root / "step" / "nist_ftc_07_asme1_rd.stp"));
        CHECK(r.angles_factor_to_rad > 0.017);    // DEGREE → π/180
        CHECK(r.angles_factor_to_rad < 0.0175);
    }
    // A plain millimetre part reads factor 1.
    const ReadResult r = CAD_0::io::step::read_body(read_bytes(root / "step" / "nist_ctc_01_asme1_rd.stp"));
    CHECK(r.units_declared == "MILLI.METRE");
    CHECK(r.units_factor_to_mm == 1.0);
}
