// core/io/src/native.cpp
//
// Implementation of the native .CAD_0 project format (ADR-0007).
// See native.hpp for the format rationale and API contract.
//
#include "CAD_0/io/native.hpp"

#include "CAD_0/scene/builders.hpp"
#include "CAD_0/scene/operations.hpp"
#include "CAD_0/sdf/operators.hpp"
#include "CAD_0/sdf/primitives.hpp"
#include "CAD_0/sdf/sketch_extrude.hpp"
#include "CAD_0/sdf/sketch_solver.hpp"
#include "CAD_0/sdf/transforms.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif

namespace CAD_0::io::native {

using json::JsonArray;
using json::JsonObject;
using json::JsonValue;

namespace {

// ---- Migrator registry (ADR-0007a: first real entry 0.1.0 -> 0.2.0) -----

struct MigratorKey {
    NativeVersion from, to;
    bool operator<(const MigratorKey& o) const noexcept {
        if (from.major != o.from.major) return from.major < o.from.major;
        if (from.minor != o.from.minor) return from.minor < o.from.minor;
        if (from.patch != o.from.patch) return from.patch < o.from.patch;
        if (to.major != o.to.major) return to.major < o.to.major;
        if (to.minor != o.to.minor) return to.minor < o.to.minor;
        return to.patch < o.to.patch;
    }
};

std::map<MigratorKey, Migrator>& migrator_registry() {
    static std::map<MigratorKey, Migrator> registry;
    return registry;
}

// The 0.1.0 -> 0.2.0 migrator (ADR-0007a): a deliberate no-op. v0.1.0
// documents carry no blob payloads, and a missing "meshes" member
// already parses as "no meshes" (the same tolerance PATCH files rely
// on). The entry exists so the upgrade path is explicit, registered and
// exercised by the frozen v0.1.0 golden file on every CI run.
const bool kMigrator0102Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 1, 0}, NativeVersion{0, 2, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0007a.
                      });
    return true;
}();

// The 0.2.0 -> 0.3.0 migrator (ADR-0027 D4): a deliberate CONTENT
// no-op. v0.2.0 documents carry no operation fields, and a missing
// "operation" member parses as "not an operation node" — the same
// field tolerance PATCH files rely on. The entry exists so the chain
// 0.1.0 → 0.2.0 → 0.3.0 is explicit, registered, and exercised by
// both frozen goldens on every CI run (the v0.1.0 one walks BOTH
// steps).
const bool kMigrator0203Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 2, 0}, NativeVersion{0, 3, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0027 D4.
                      });
    return true;
}();

// The 0.3.0 -> 0.4.0 migrator (ADR-0030 D4): a deliberate CONTENT
// no-op. v0.3.0 documents carry no sketch fields — the v0.3 writer
// refused Sketch-kind nodes and Extrude recipes LOUDLY (they are the
// v0.4 payload), so there is nothing to rewrite: a sketch section or
// an extrude recipe in a file that still declares 0.3.0 is an
// anachronism the READER rejects at the payload (the version check
// there). The entry exists so the chain
// 0.1.0 → 0.2.0 → 0.3.0 → 0.4.0 is explicit, registered, and
// exercised by all three frozen goldens on every CI run — the
// stricter-than-letter rule (a different MAJOR.MINOR without a
// registered migrator fails explicitly) holds again.
const bool kMigrator0304Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 3, 0}, NativeVersion{0, 4, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0030 D4.
                      });
    return true;
}();

// The 0.4.0 -> 0.5.0 migrator (ADR-0040 D6): a deliberate CONTENT
// no-op — and the step exists ONLY for the WALK, never for the door.
// A v0.1/v0.2/v0.3 document (pre-sketch: no sketch payload ever, the
// v0.3 writer refused Sketch nodes loudly) walks the whole chain to
// the current number through this step — a missing "constraints"
// member parses as the empty list, the same field tolerance PATCH
// files rely on. A file DECLARING 0.4.x never reaches this step: the
// version door refuses it first, with the remedy — the v0.4 writer
// never wrote a constraint (they were session state in that era, the
// register's own declaration), and this build refuses to open a
// constraints-bearing-era sketch as if nothing were lost. The entry
// exists so the chain 0.1.0 → … → 0.5.0 is explicit, registered, and
// exercised by the frozen pre-sketch goldens on every CI run; the
// stricter-than-letter rule (a different MAJOR.MINOR without a
// registered migrator fails explicitly) holds as before.
const bool kMigrator0405Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 4, 0}, NativeVersion{0, 5, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0040 D6.
                      });
    return true;
}();

// The 0.5.0 -> 0.6.0 migrator (ADR-0039 D6, the REBASED bump — G2-u3
// m4): the same deliberate CONTENT no-op, the same reason as the step
// above, one era over. A v0.1–v0.3 document walks the whole chain to
// the current number THROUGH this step; a v0.4-declaring file still
// meets the v0.5 door's own gate first (unchanged); a file DECLARING
// 0.5.x never reaches this step: the v0.6 version door refuses it
// first, with the remedy — the v0.5 writer never wrote a fillet
// recipe (the fillet lived in the kernel alone in that era — m2/m3
// landed it on the bodies, never in the file), and this build refuses
// to open a fillet-era model as if nothing were lost. The entry
// exists so the chain 0.1.0 → … → 0.6.0 is explicit, registered, and
// exercised by the frozen goldens on every CI run.
const bool kMigrator0506Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 5, 0}, NativeVersion{0, 6, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0039 D6.
                      });
    return true;
}();

// The 0.6.0 -> 0.7.0 migrator (K1 m3, ADR-0042 D6 — THE CAPABILITY
// BUMP, the honest rite): a deliberate CONTENT no-op, the step
// exists for the WALK and NO door stands before it — the reason
// named (ADR-0042 D6): the v0.6 era carried NO unpersisted
// ellipsoid content (no ellipsoid node existed), so a v0.6 file
// loses NOTHING at v0.7 — the CAPABILITY-ADDING bump of the
// v0.3→v0.4 precedent (the sketch payload), NOT the silent-loss
// doors of v0.4/v0.5 (constraints as session state; fillets
// kernel-only, on the bodies). The v0.6-DECLARING file walks this
// step WHOLE (its fillet recipes preserved verbatim by the no-op) —
// the frozen v0_6 golden's own new discipline; the anachronism gate
// at the payload refuses an ellipsoid node in any file declaring
// < 0.7 (the hand-edited lie, the fillet's own gate form). The
// entry exists so the chain 0.1.0 → … → 0.7.0 is explicit,
// registered, and exercised by the frozen goldens on every CI run.
const bool kMigrator0607Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 6, 0}, NativeVersion{0, 7, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0042 D6.
                      });
    return true;
}();

// The 0.7.0 -> 0.8.0 migrator (G5 m5, ADR-0043 D6.5 — THE
// CAPABILITY BUMP'S SECOND RITE, the ADDITIVITY LAW): a deliberate
// CONTENT no-op, the step exists for the WALK and NO door stands
// before it — the reason named (ADR-0043 D6.5): "every byte of
// v0.7 travels whole" — the v0.7 era carried NO unpersisted
// multi-fillet content (no fillet_multi node existed), so a v0.7
// file loses NOTHING at v0.8 — the capability-adding bump of the
// v0.3→v0.4 and v0.6→v0.7 precedent, NOT the silent-loss doors of
// v0.4/v0.5. The v0.7-DECLARING file walks this step WHOLE (the
// additivity law's own golden: the frozen v0_7 document's every
// byte preserved verbatim by the no-op, only the version field
// moving); the anachronism gate at the payload refuses a
// fillet_multi node in any file declaring < 0.8 (the hand-edited
// lie, the fillet's own gate form). The entry exists so the chain
// 0.1.0 → … → 0.8.0 is explicit, registered, and exercised by the
// frozen goldens on every CI run.
const bool kMigrator0708Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 7, 0}, NativeVersion{0, 8, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0043 D6.5.
                      });
    register_migrator(NativeVersion{0, 8, 0}, NativeVersion{0, 9, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0045 D7.2 (the
                          // third capability bump: the chamfer's era
                          // began at 0.9, every v0.8 byte travels
                          // whole).
                      });
    return true;
}();

// The 0.9.0 -> 0.10.0 migrator (K1 m10, ADR-0046 D6): a deliberate
// CONTENT no-op — THE FIRST TWO-DIGIT MINOR, the fourth capability
// bump. v0.9 documents carry no cone nodes (the v0.9 writer never
// emitted one: the cone rides the file since 0.10), so there is
// nothing to rewrite: a cone node in a file that still declares
// 0.9 is an anachronism the READER rejects at the payload (the
// version check there). The entry exists so the chain
// 0.1.0 → … → 0.10.0 is explicit, registered, and exercised by
// the frozen goldens on every CI run — the v0_9 golden now WALKS
// the ninth step, pinned by test.
const bool kMigrator0910Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 9, 0}, NativeVersion{0, 10, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0046 D6 (the
                          // fourth capability bump: the cone's era
                          // began at 0.10, every v0.9 byte travels
                          // whole).
                      });
    return true;
}();

// The 0.10.0 -> 0.11.0 migrator (K1 m11, ADR-0047 D2): a deliberate
// CONTENT no-op — THE FIFTH CAPABILITY BUMP, the last census dash's
// own rite. v0.10 documents carry no exact-sphere nodes (the
// v0.10 writer never emitted one: the exact sphere rode the file
// only as DERIVED state of fillet/chamfer flanks, never as a node
// — the recipe question the register named and this consumer
// pays), so there is nothing to rewrite: an exact-sphere node in a
// file that still declares 0.10 is an anachronism the READER
// rejects at the payload (the version check there). The entry
// exists so the chain 0.1.0 → … → 0.11.0 is explicit, registered,
// and exercised by the frozen goldens on every CI run — the
// v0_10 golden now WALKS the tenth step, pinned by test.
const bool kMigrator1011Registered [[maybe_unused]] = [] {
    register_migrator(NativeVersion{0, 10, 0}, NativeVersion{0, 11, 0},
                      [](json::JsonValue&) {
                          // no-op by design — see ADR-0047 D2 (the
                          // fifth capability bump: the exact
                          // sphere's era begins at 0.11, every
                          // v0.10 byte travels whole).
                      });
    return true;
}();

std::string version_to_string(const NativeVersion& v) {
    return std::to_string(v.major) + "." + std::to_string(v.minor) + "." +
           std::to_string(v.patch);
}

// ---- JSON <-> math helpers --------------------------------------------------

[[noreturn]] void type_error(const std::string& what, const JsonValue& where) {
    std::string kind = where.is_null() ? "null" :
                       where.is_bool() ? "bool" :
                       where.is_number() ? "number" :
                       where.is_string() ? "string" :
                       where.is_array() ? "array" : "object";
    throw std::runtime_error("native format: expected " + what + " but found " + kind);
}

double require_number(const JsonValue& v, const char* field) {
    if (!v.is_number()) type_error(std::string("number for field \"") + field + "\"", v);
    return v.as_number();
}

math::Vec3f json_to_vec3(const JsonValue& v, const char* field) {
    if (!v.is_array() || v.as_array().size() != 3)
        type_error(std::string("3-element array for field \"") + field + "\"", v);
    return math::Vec3f{
        static_cast<float>(require_number(v.at(0), field)),
        static_cast<float>(require_number(v.at(1), field)),
        static_cast<float>(require_number(v.at(2), field)),
    };
}

JsonValue vec2_to_json(const math::Vec2d& p) {
    return JsonValue(JsonArray{JsonValue(p.x), JsonValue(p.y)});
}

JsonValue vec3_to_json(const math::Vec3f& p) {
    return JsonValue(JsonArray{
        JsonValue(static_cast<double>(p.x)),
        JsonValue(static_cast<double>(p.y)),
        JsonValue(static_cast<double>(p.z)),
    });
}

math::Quatf json_to_quat(const JsonValue& v, const char* field) {
    if (!v.is_array() || v.as_array().size() != 4)
        type_error(std::string("4-element array [w,x,y,z] for field \"") + field + "\"", v);
    return math::Quatf{
        static_cast<float>(require_number(v.at(0), field)),
        static_cast<float>(require_number(v.at(1), field)),
        static_cast<float>(require_number(v.at(2), field)),
        static_cast<float>(require_number(v.at(3), field)),
    };
}

JsonValue quat_to_json(const math::Quatf& q) {
    return JsonValue(JsonArray{
        JsonValue(static_cast<double>(q.w)),
        JsonValue(static_cast<double>(q.x)),
        JsonValue(static_cast<double>(q.y)),
        JsonValue(static_cast<double>(q.z)),
    });
}

// ---- Sketch entities (ADR-0030 D4: the v0.4 payload) ------------------------
//
// The recipe IS the payload: each entity serializes its type, its
// EXPLICIT parameters and its orientation bit — the exact fields the
// kernel's constructors consume, nothing derived (arc endpoints are
// computed, never stored; a 1-ulp libm difference lands inside the
// joint coincidence tolerance, never on the other side of a check).
// The reader validates the PARAMETER CLASS only (finite, radius > 0,
// sweep in (0, 2π), p0 != p1) — the D3 construction checks, the
// loud-load-error family: a hand-edited NaN-class radius must not
// reach the kernel. The full certificate (pairwise intersections,
// chain closure) is MATERIALIZATION-time by design (ADR-0030 D2
// revision 1) — an open chain is a legal, visibly-flagged editing
// state. The SAME helpers serve two sites: the sketch node's payload
// (where = "sketch node N") and the extrude's cached body (where =
// "the extrude's cached body") — one shape, one validation, no drift.

JsonValue sketch_entity_to_json(const sdf::SketchEntity& e) {
    using Kind = sdf::SketchEntity::Kind;
    switch (e.kind) {
    case Kind::Segment: {
        const sdf::SketchSegment& s = e.segment;
        return JsonValue(JsonObject{})
            .set("type", JsonValue("segment"))
            .set("a", vec2_to_json(s.a))
            .set("b", vec2_to_json(s.b))
            .set("interior_left", JsonValue(s.interior_left));
    }
    case Kind::Circle: {
        const sdf::SketchCircle& c = e.circle;
        return JsonValue(JsonObject{})
            .set("type", JsonValue("circle"))
            .set("center", vec2_to_json(c.center))
            .set("radius", JsonValue(static_cast<double>(c.radius)))
            .set("hole", JsonValue(c.hole));
    }
    case Kind::Arc: {
        const sdf::SketchArc& a = e.arc;
        return JsonValue(JsonObject{})
            .set("type", JsonValue("arc"))
            .set("center", vec2_to_json(a.center))
            .set("radius", JsonValue(static_cast<double>(a.radius)))
            .set("hole", JsonValue(a.hole))
            .set("start_angle", JsonValue(static_cast<double>(a.start_angle)))
            .set("sweep", JsonValue(static_cast<double>(a.sweep)));
    }
    }
    throw std::logic_error("sketch_entity_to_json: unknown entity kind");
}

// A finite float from a JSON number, for the entity parameter class:
// JSON has no NaN/Infinity literals, but a huge number overflows the
// float cast to infinity — that overflow is exactly the corruption
// this catches (the only door JSON leaves open to the NaN class).
// A finite entity parameter from a JSON number. THE FORMAT'S NUMBER
// CLASS IS FLOAT32 (ADR-0007: the writer's shortest-float text), and the
// recipe's storage is double since S13: the file's value crosses as the
// float it names, promoted exactly — a float-authored recipe round-trips
// bit-exactly as it always did, and a solved double is quantized to the
// format's class on save (declared in the S13 record; the double file
// is a format bump, not this step's).
double require_finite_entity_number(const JsonValue& v, const char* field,
                                    const std::string& where,
                                    std::size_t entity_index) {
    if (!v.is_number())
        type_error(std::string("number for entity field \"") + field + "\"", v);
    const double d = v.as_number();
    // The FLOAT is the file's class: a huge-but-finite double (1e300)
    // overflows the cast to infinity. For a STANDALONE sketch the
    // kernel's own Disc2D/Halfplane2D checks never run (no
    // materialization ever happens) — this check is the only line of
    // defense, so it judges the class the file can carry.
    const float f = static_cast<float>(d);
    if (!std::isfinite(f))
        throw std::runtime_error(
            "native format: " + where + " entity #" +
            std::to_string(entity_index) + ": field \"" + field +
            "\" is not finite — parameter-class corruption (the ADR-0029 "
            "family): the field would poison every query the kernel "
            "makes of it. Remedy: fix the value in the file.");
    return static_cast<double>(f);
}

// The sketch recipe's 2D point from the file: two numbers of the
// format's float32 class, promoted exactly to the recipe's double.
math::Vec2d sketch_vec2_from_json(const JsonValue& v, const char* field) {
    if (!v.is_array() || v.as_array().size() != 2)
        type_error(std::string("2-element array for field \"") + field + "\"", v);
    return math::Vec2d{
        static_cast<double>(static_cast<float>(require_number(v.at(0), field))),
        static_cast<double>(static_cast<float>(require_number(v.at(1), field))),
    };
}

void require_finite_vec2(const math::Vec2d& p, const char* field,
                         const std::string& where, std::size_t entity_index) {
    if (!std::isfinite(p.x) || !std::isfinite(p.y))
        throw std::runtime_error(
            "native format: " + where + " entity #" +
            std::to_string(entity_index) + ": field \"" + field +
            "\" must be finite — parameter-class corruption (the ADR-0029 "
            "family). Remedy: fix the coordinates in the file.");
}

sdf::SketchEntity parse_sketch_entity(const JsonValue& v,
                                      const std::string& where,
                                      std::size_t entity_index) {
    if (!v.is_object())
        type_error("object for sketch entity", v);
    const JsonValue& type_v = v.at("type");
    if (!type_v.is_string())
        type_error("string for sketch entity \"type\"", type_v);
    const std::string type = type_v.as_string();

    if (type == "segment") {
        const math::Vec2d a = sketch_vec2_from_json(v.at("a"), "a");
        const math::Vec2d b = sketch_vec2_from_json(v.at("b"), "b");
        const bool interior_left = v.at("interior_left").as_bool();
        // The parameter class of Halfplane2D's construction checks:
        // finite endpoints (the cast through double can overflow to
        // infinity — checked here, on the stored class) and p0 != p1.
        require_finite_vec2(a, "a", where, entity_index);
        require_finite_vec2(b, "b", where, entity_index);
        const math::Vec2d d = b - a;
        if (!(d.length_sq() > 0.0))
            throw std::runtime_error(
                "native format: " + where + " entity #" +
                std::to_string(entity_index) + " (segment): endpoints must "
                "satisfy p0 != p1 — a degenerate segment has no normal to "
                "orient (the ADR-0029 family). Remedy: give the segment "
                "non-zero length.");
        return sdf::sketch_segment(a, b, interior_left);
    }
    if (type == "circle") {
        const math::Vec2d center = sketch_vec2_from_json(v.at("center"), "center");
        const double radius = require_finite_entity_number(
            v.at("radius"), "radius", where, entity_index);
        const bool hole = v.at("hole").as_bool();
        require_finite_vec2(center, "center", where, entity_index);
        if (!(radius > 0.0))
            throw std::runtime_error(
                "native format: " + where + " entity #" +
                std::to_string(entity_index) + " (circle): radius must be "
                "> 0, got " + std::to_string(radius) +
                " — a non-positive radius degenerates the disc (the "
                "ADR-0029 family). Remedy: fix the radius in the file.");
        return sdf::sketch_circle(center, radius, hole);
    }
    if (type == "arc") {
        const math::Vec2d center = sketch_vec2_from_json(v.at("center"), "center");
        const double radius = require_finite_entity_number(
            v.at("radius"), "radius", where, entity_index);
        const bool hole = v.at("hole").as_bool();
        const double start_angle = require_finite_entity_number(
            v.at("start_angle"), "start_angle", where, entity_index);
        const double sweep = require_finite_entity_number(
            v.at("sweep"), "sweep", where, entity_index);
        require_finite_vec2(center, "center", where, entity_index);
        if (!(radius > 0.0))
            throw std::runtime_error(
                "native format: " + where + " entity #" +
                std::to_string(entity_index) + " (arc): radius must be "
                "> 0, got " + std::to_string(radius) +
                " — a non-positive radius degenerates the arc (the "
                "ADR-0029 family). Remedy: fix the radius in the file.");
        // The kernel's own form (SketchEntitySet: finite and in
        // (0, 2π) vs kTwoPi) mirrored at load — same constant, same
        // boundaries, no drift.
        if (!(sweep > 0.0f && sweep < sdf::kTwoPi))
            throw std::runtime_error(
                "native format: " + where + " entity #" +
                std::to_string(entity_index) + " (arc): sweep must lie in "
                "(0, 2π) radians, got " + std::to_string(sweep) +
                " — a full turn is a circle, a non-positive sweep is no "
                "arc at all (the ADR-0029 family). Remedy: fix the sweep "
                "in the file.");
        return sdf::sketch_arc(center, radius, hole, start_angle, sweep);
    }
    throw std::runtime_error(
        "native format: " + where + " entity #" +
        std::to_string(entity_index) + " has an unknown entity type \"" +
        type + "\" (this build reads \"segment\", \"circle\" and \"arc\"; "
        "the file was likely written by a newer CAD_0 version — "
        "ADR-0030 D4)");
}

// The chains array, shared by the sketch node's payload
// ("sketch": { "chains": [...] }) and the extrude's cached body
// ("op": "extrude", "chains": [...]) — one shape, one validation.
std::vector<sdf::SketchChain> parse_sketch_chains(const JsonValue& chains_v,
                                                  const std::string& where) {
    if (!chains_v.is_array())
        type_error("array for \"chains\"", chains_v);
    std::vector<sdf::SketchChain> chains;
    chains.reserve(chains_v.as_array().size());
    for (const JsonValue& cv : chains_v.as_array()) {
        if (!cv.is_object())
            type_error("object for sketch chain", cv);
        const JsonValue& entities_v = cv.at("entities");
        if (!entities_v.is_array())
            type_error("array for sketch chain \"entities\"", entities_v);
        sdf::SketchChain chain;
        chain.entities.reserve(entities_v.as_array().size());
        for (const JsonValue& ev : entities_v.as_array())
            chain.entities.push_back(
                parse_sketch_entity(ev, where, chain.entities.size()));
        chains.push_back(std::move(chain));
    }
    return chains;
}

// (The sketch node's own payload — chains + constraints — is parsed
// inline in parse_document's node loop, where the v0.5 constraints
// array joins the chains beside it; the chains helper above stays the
// extrude's cached body's shared route.)

// ---- Sketch constraints (ADR-0040 D3.1: the v0.5 payload) ------------------
//
// THE RULE, WITHOUT EXCEPTIONS: the constraints array writes FIELDS —
// kind, the operands as CANONICAL INDICES (chain → entity → field:
// the serialization's own order, the addressing stable by
// construction in the round-trip: a pin that points at the yoke field
// before the save points at the same field after the load), the
// value, the tangent's case bit, the pin with its parameter index —
// NEVER a raw struct, NEVER memcpy, NEVER sizeof. Every field named,
// read and written by name; the padding DOES NOT EXIST in the file.
// The m2's discovery is the reason this section exists: a raw-struct
// image carries the tail padding the language leaves unspecified —
// two saves of the same sketch, two digests, the silent death of
// ADR-0014's determinism. The entity payload (above) already
// practices the field discipline; this morso closes the door for the
// constraints' path, forever.
//
// The shape (one object per constraint, the kind's own fields only —
// an unused operand is NEVER written as a null):
//
//   { "kind": "coincidence",
//     "a":  { "entity": { "chain": C, "entity": E }, "end": "start" },
//     "b":  { "entity": { "chain": C, "entity": E }, "end": "end" } }
//   { "kind": "parallel",      "ea": {…}, "eb": {…} }
//   { "kind": "perpendicular", "ea": {…}, "eb": {…} }
//   { "kind": "tangent",       "ea": {…}, "eb": {…}, "case_bit": -1 }
//   { "kind": "length",        "ea": {…}, "value": 4 }
//   { "kind": "radius",        "ea": {…}, "value": 2 }
//   { "kind": "distance",      "a": {…}, "b": {…}, "value": 5 }
//   { "kind": "pin",
//     "pin": { "entity": { "chain": C, "entity": E }, "field": F },
//     "value": 0 }
//
// The parse builds through the KERNEL FACTORIES (the single
// construction route: the value rules — v > 0 for the named
// dimensions, any finite v for the pin — are the factories' own,
// enforced at load exactly as the entity payload enforces its
// parameter class). The structural rules (operand kinds, in-range
// addresses, the pin's field index) are NOT the loader's: they are
// the MODEL's, at the next solve, and the certificate's at
// materialization — a hand-edited file's inconsistency is the next
// solve's to overwrite (D2.3/D3.1, inchiodate: the load NEVER
// resolves, the recipe is the truth).

JsonValue entity_ref_to_json(const sdf::SketchEntityRef& r) {
    return JsonValue(JsonObject{})
        .set("chain", JsonValue(static_cast<double>(r.chain)))
        .set("entity", JsonValue(static_cast<double>(r.entity)));
}

JsonValue point_ref_to_json(const sdf::SketchPointRef& p) {
    return JsonValue(JsonObject{})
        .set("entity", entity_ref_to_json(p.entity))
        .set("end", JsonValue(p.end == sdf::SketchEnd::End ? "end" : "start"));
}

JsonValue sketch_constraint_to_json(const sdf::SketchConstraint& c) {
    using Kind = sdf::SketchConstraint::Kind;
    JsonValue v(JsonObject{});
    v.as_object().emplace_back(
        "kind", JsonValue(sdf::sketch_constraint_kind_name(c.kind)));
    switch (c.kind) {
    case Kind::Coincidence:
        v.as_object().emplace_back("a", point_ref_to_json(c.a));
        v.as_object().emplace_back("b", point_ref_to_json(c.b));
        break;
    case Kind::Parallel:
    case Kind::Perpendicular:
        v.as_object().emplace_back("ea", entity_ref_to_json(c.ea));
        v.as_object().emplace_back("eb", entity_ref_to_json(c.eb));
        break;
    case Kind::Tangent:
        v.as_object().emplace_back("ea", entity_ref_to_json(c.ea));
        v.as_object().emplace_back("eb", entity_ref_to_json(c.eb));
        v.as_object().emplace_back("case_bit", JsonValue(static_cast<double>(c.case_bit)));
        break;
    case Kind::Length:
    case Kind::Radius:
        v.as_object().emplace_back("ea", entity_ref_to_json(c.ea));
        v.as_object().emplace_back("value", JsonValue(c.value));
        break;
    case Kind::Distance:
        v.as_object().emplace_back("a", point_ref_to_json(c.a));
        v.as_object().emplace_back("b", point_ref_to_json(c.b));
        v.as_object().emplace_back("value", JsonValue(c.value));
        break;
    case Kind::Pin:
        v.as_object().emplace_back(
            "pin", JsonValue(JsonObject{})
                       .set("entity", entity_ref_to_json(c.pin.entity))
                       .set("field", JsonValue(static_cast<double>(c.pin.field))));
        v.as_object().emplace_back("value", JsonValue(c.value));
        break;
    }
    return v;
}

// The sketch node's constraints array (the payload member beside the
// chains — D3.1). ALWAYS written by the v0.5 writer, empty or not:
// the payload's own shape, no conditional formatting (byte-stable
// round-trips by construction).
JsonValue sketch_constraints_to_json(
    const std::vector<sdf::SketchConstraint>& constraints) {
    JsonArray arr;
    arr.reserve(constraints.size());
    for (const sdf::SketchConstraint& c : constraints)
        arr.push_back(sketch_constraint_to_json(c));
    return JsonValue(std::move(arr));
}

// A non-negative integer index (chain/entity/field): the JSON parser
// stores every number as a double; an index must be integral and
// >= 0 — a negative or fractional index is a TYPE error (in-range is
// the MODEL's own question, at the next solve, never the loader's).
std::size_t require_index(const JsonValue& v, const std::string& where,
                          const char* field) {
    if (!v.is_number())
        type_error(std::string("number for constraint field \"") + field + "\"", v);
    const double d = v.as_number();
    if (!(d >= 0.0) || d != std::floor(d) ||
        d > static_cast<double>(
                std::numeric_limits<std::size_t>::max() / 4))
        throw std::runtime_error(
            "native format: " + where + ": field \"" + field +
            "\" must be a non-negative integer index (got " +
            std::to_string(d) + ")");
    return static_cast<std::size_t>(d);
}

sdf::SketchEntityRef parse_entity_ref(const JsonValue& v,
                                      const std::string& where,
                                      const char* field) {
    if (!v.is_object())
        type_error(std::string("object for constraint field \"") + field + "\"", v);
    return sdf::SketchEntityRef{
        require_index(v.at("chain"), where, "chain"),
        require_index(v.at("entity"), where, "entity")};
}

sdf::SketchPointRef parse_point_ref(const JsonValue& v,
                                    const std::string& where,
                                    const char* field) {
    if (!v.is_object())
        type_error(std::string("object for constraint field \"") + field + "\"", v);
    const JsonValue& end_v = v.at("end");
    if (!end_v.is_string())
        type_error("string for constraint field \"end\"", end_v);
    const std::string end = end_v.as_string();
    if (end != "start" && end != "end")
        throw std::runtime_error(
            "native format: " + where + ": field \"end\" must be \"start\" "
            "or \"end\", got \"" + end + "\" — the point operand names its "
            "own endpoint (the arc's are derived, the circle has none)");
    return sdf::SketchPointRef(parse_entity_ref(v.at("entity"), where, "entity"),
                               end == "end" ? sdf::SketchEnd::End
                                             : sdf::SketchEnd::Start);
}

double require_constraint_value(const JsonValue& v, const std::string& where) {
    if (!v.is_number())
        type_error("number for constraint field \"value\"", v);
    return v.as_number();
}

sdf::SketchConstraint parse_sketch_constraint(const JsonValue& v,
                                              const std::string& where,
                                              std::size_t index) {
    if (!v.is_object())
        type_error("object for sketch constraint", v);
    const JsonValue& kind_v = v.at("kind");
    if (!kind_v.is_string())
        type_error("string for constraint field \"kind\"", kind_v);
    const std::string kind = kind_v.as_string();
    sdf::SketchConstraint::Kind k;
    if (!sdf::sketch_constraint_kind_from_name(kind, k))
        throw std::runtime_error(
            "native format: " + where + " constraint #" +
            std::to_string(index) + " has an unknown constraint kind \"" +
            kind + "\" (this build reads coincidence, parallel, "
            "perpendicular, tangent, length, radius, distance and pin — "
            "ADR-0040 D1; the file was likely written by a newer CAD_0 "
            "version or hand-edited)");
    const std::string at = where + " constraint #" + std::to_string(index);
    switch (k) {
    case sdf::SketchConstraint::Kind::Coincidence:
        return sdf::constraint_coincidence(
            parse_point_ref(v.at("a"), at, "a"),
            parse_point_ref(v.at("b"), at, "b"));
    case sdf::SketchConstraint::Kind::Parallel:
        return sdf::constraint_parallel(parse_entity_ref(v.at("ea"), at, "ea"),
                                        parse_entity_ref(v.at("eb"), at, "eb"));
    case sdf::SketchConstraint::Kind::Perpendicular:
        return sdf::constraint_perpendicular(
            parse_entity_ref(v.at("ea"), at, "ea"),
            parse_entity_ref(v.at("eb"), at, "eb"));
    case sdf::SketchConstraint::Kind::Tangent: {
        const JsonValue& cb = v.at("case_bit");
        if (!cb.is_number())
            type_error("number for constraint field \"case_bit\"", cb);
        const double bit = cb.as_number();
        return sdf::constraint_tangent(
            parse_entity_ref(v.at("ea"), at, "ea"),
            parse_entity_ref(v.at("eb"), at, "eb"),
            static_cast<int>(bit));
    }
    case sdf::SketchConstraint::Kind::Length:
        return sdf::constraint_length(parse_entity_ref(v.at("ea"), at, "ea"),
                                      require_constraint_value(v.at("value"), at));
    case sdf::SketchConstraint::Kind::Radius:
        return sdf::constraint_radius(parse_entity_ref(v.at("ea"), at, "ea"),
                                      require_constraint_value(v.at("value"), at));
    case sdf::SketchConstraint::Kind::Distance:
        return sdf::constraint_distance(
            parse_point_ref(v.at("a"), at, "a"),
            parse_point_ref(v.at("b"), at, "b"),
            require_constraint_value(v.at("value"), at));
    case sdf::SketchConstraint::Kind::Pin: {
        const JsonValue& p = v.at("pin");
        if (!p.is_object())
            type_error("object for constraint field \"pin\"", p);
        const std::size_t field = require_index(p.at("field"), at, "field");
        if (field > static_cast<std::size_t>(
                        std::numeric_limits<std::uint8_t>::max()))
            throw std::runtime_error(
                "native format: " + at + ": field \"field\" must be a "
                "parameter index 0..255 (got " + std::to_string(field) + ")");
        return sdf::constraint_pin(
            sdf::SketchParamRef{
                parse_entity_ref(p.at("entity"), at, "entity"),
                static_cast<std::uint8_t>(field)},
            require_constraint_value(v.at("value"), at));
    }
    }
    throw std::logic_error("parse_sketch_constraint: unreachable kind");
}

// The constraints array beside the chains: present in every v0.5
// file; a MISSING member is the empty list (the field tolerance PATCH
// files rely on — the pre-0.5 walks of the migrator chain and the
// PATCH-compat rule both arrive here).
std::vector<sdf::SketchConstraint> parse_sketch_constraints(
    const JsonValue& sk, std::uint32_t node_id) {
    const JsonValue* constraints_v = sk.find("constraints");
    if (constraints_v == nullptr)
        return {};
    if (!constraints_v->is_array())
        type_error("array for sketch \"constraints\"", *constraints_v);
    const std::string where = "sketch node " + std::to_string(node_id);
    std::vector<sdf::SketchConstraint> constraints;
    constraints.reserve(constraints_v->as_array().size());
    for (const JsonValue& cv : constraints_v->as_array())
        constraints.push_back(
            parse_sketch_constraint(cv, where, constraints.size()));
    return constraints;
}

// ---- Mesh blob headers (ADR-0007a) -----------------------------------------

// The blob id of a scene node's mesh: stable across save/load because
// node ids round-trip exactly (deterministic, no extra state).
std::string mesh_blob_id(const scene::SceneNode& node) {
    return "mesh" + std::to_string(node.id);
}

// The document's full mesh library, in "meshes" array order: every
// Mesh-kind scene node (node order) followed by the caller's extra
// entries (e.g. the unattached meshes of a previously loaded document,
// preserved for byte-identical re-serialization). Duplicate ids are an
// explicit error — a reference would be ambiguous.
std::vector<DocumentMesh> collect_document_meshes(
    const scene::Scene& s, const std::vector<DocumentMesh>& extra_meshes) {
    std::vector<DocumentMesh> meshes;
    meshes.reserve(extra_meshes.size());
    for (const auto& node : s.nodes())
        if (node.kind == scene::NodeKind::Mesh)
            meshes.push_back(DocumentMesh{mesh_blob_id(node), node.mesh});
    for (const auto& dm : extra_meshes)
        meshes.push_back(dm);

    for (std::size_t i = 0; i < meshes.size(); ++i)
        for (std::size_t j = i + 1; j < meshes.size(); ++j)
            if (meshes[i].id == meshes[j].id)
                throw std::runtime_error(
                    "native format: duplicate mesh blob id \"" + meshes[i].id +
                    "\" (a mesh node and an extra library entry, or two "
                    "entries, share the same id — references would be "
                    "ambiguous)");
    return meshes;
}

// Header record for one mesh blob, as it appears in the JSON "meshes"
// array. Internal: parse_document uses it to locate and validate the
// payload inside the blob section before decoding.
struct MeshHeaderRecord {
    std::string id;
    std::string encoding;
    std::size_t offset{0};
    std::size_t size{0};
    std::size_t vertex_count{0};
    std::size_t triangle_count{0};
    bool has_normals{false};
};

// Non-negative, integral double -> size_t. The JSON parser stores every
// number as double; header fields are counts/offsets and must be exact.
std::size_t require_count(const JsonValue& v, const std::string& blob_id,
                          const char* field) {
    if (!v.is_number())
        type_error(std::string("number for mesh blob field \"") + field + "\"", v);
    const double d = v.as_number();
    if (!(d >= 0.0) || d != std::floor(d) ||
        d > static_cast<double>(std::numeric_limits<std::uint32_t>::max()))
        throw std::runtime_error(
            "native format: mesh blob \"" + blob_id + "\": field \"" + field +
            "\" must be a non-negative integer (got " + std::to_string(d) + ")");
    return static_cast<std::size_t>(d);
}

// Parse + validate the JSON "meshes" array into header records. Strict:
// unknown encodings, duplicate ids and non-integer counts are explicit
// errors (ADR-0007/0007a — surface, never silently drop).
std::vector<MeshHeaderRecord> parse_mesh_headers(const JsonValue& meshes_v) {
    if (!meshes_v.is_array())
        type_error("array for \"meshes\"", meshes_v);

    std::vector<MeshHeaderRecord> records;
    records.reserve(meshes_v.as_array().size());
    for (const auto& entry : meshes_v.as_array()) {
        if (!entry.is_object())
            type_error("object for \"meshes\" entry", entry);

        MeshHeaderRecord r;
        if (const JsonValue* id_v = entry.find("id")) {
            if (!id_v->is_string())
                type_error("string for mesh blob \"id\"", *id_v);
            r.id = id_v->as_string();
        } else {
            throw std::runtime_error(
                "native format: \"meshes\" entry is missing required field \"id\"");
        }
        if (r.id.empty())
            throw std::runtime_error(
                "native format: mesh blob id must be a non-empty string");

        if (const JsonValue* enc = entry.find("encoding")) {
            if (!enc->is_string())
                type_error("string for mesh blob \"encoding\"", *enc);
            r.encoding = enc->as_string();
        } else {
            throw std::runtime_error(
                "native format: mesh blob \"" + r.id +
                "\" is missing required field \"encoding\"");
        }
        if (r.encoding != "raw")
            throw std::runtime_error(
                "native format: mesh blob \"" + r.id + "\" uses unsupported "
                "encoding \"" + r.encoding + "\" (this build reads \"raw\"; "
                "zstd arrives with a future version bump — ADR-0007a)");

        r.offset = require_count(entry.at("offset"), r.id, "offset");
        r.size = require_count(entry.at("size"), r.id, "size");
        r.vertex_count =
            require_count(entry.at("vertex_count"), r.id, "vertex_count");
        r.triangle_count =
            require_count(entry.at("triangle_count"), r.id, "triangle_count");
        if (const JsonValue* hn = entry.find("has_normals")) {
            if (!hn->is_bool())
                type_error("bool for mesh blob \"has_normals\"", *hn);
            r.has_normals = hn->as_bool();
        }

        for (const auto& prev : records)
            if (prev.id == r.id)
                throw std::runtime_error(
                    "native format: duplicate mesh blob id \"" + r.id + "\"");
        records.push_back(std::move(r));
    }
    return records;
}

// Decode every mesh from the blob section according to its header.
// Validates offset/size against the section and leaves a clear error
// trail naming the blob id (transactional: throws before any scene use).
std::vector<DocumentMesh> decode_meshes(
    const std::vector<MeshHeaderRecord>& records,
    std::string_view blob_section) {
    std::vector<DocumentMesh> meshes;
    meshes.reserve(records.size());
    for (const auto& r : records) {
        if (r.offset > blob_section.size() ||
            r.size > blob_section.size() - r.offset)
            throw std::runtime_error(
                "native format: mesh blob \"" + r.id + "\" extends beyond the "
                "blob section (offset " + std::to_string(r.offset) + ", size " +
                std::to_string(r.size) + ", section is " +
                std::to_string(blob_section.size()) + " bytes)");
        const auto payload =
            blob_section.substr(r.offset, r.size);
        meshes.push_back(DocumentMesh{
            r.id, decode_blob_raw(payload, r.id, r.vertex_count,
                                  r.triangle_count, r.has_normals)});
    }
    return meshes;
}

// ---- SDF tree serialization -------------------------------------------------

JsonValue serialize_node_impl(const sdf::SDFNode& n) {
    using namespace sdf;
    if (auto* s = dynamic_cast<const SphereSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "sphere").set("radius", s->radius());
    }
    if (auto* b = dynamic_cast<const BoxSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "box").set("extent", vec3_to_json(b->extent()));
    }
    if (auto* c = dynamic_cast<const CylinderSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "cylinder")
            .set("radius", c->radius()).set("height", c->height());
    }
    if (auto* t = dynamic_cast<const TorusSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "torus")
            .set("R", t->major_radius()).set("r", t->minor_radius());
    }
    if (auto* k = dynamic_cast<const ConeSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "cone")
            .set("r", k->base_radius()).set("h", k->height());
    }
    if (auto* cap = dynamic_cast<const CapsuleSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "capsule")
            .set("a", vec3_to_json(cap->point_a()))
            .set("b", vec3_to_json(cap->point_b()))
            .set("r", cap->radius());
    }
    if (dynamic_cast<const PlaneSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "plane");
    }
    if (auto* u = dynamic_cast<const UnionSDF*>(&n)) {
        JsonArray children;
        children.reserve(u->children().size());
        for (const auto& c : u->children())
            children.push_back(serialize_node_impl(*c));
        return JsonValue(JsonObject{}).set("op", "union").set("children", std::move(children));
    }
    if (auto* i = dynamic_cast<const IntersectionSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "intersect")
            .set("a", serialize_node_impl(*i->child_a()))
            .set("b", serialize_node_impl(*i->child_b()));
    }
    if (auto* d = dynamic_cast<const SubtractionSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "subtract")
            .set("a", serialize_node_impl(*d->child_a()))
            .set("b", serialize_node_impl(*d->child_b()));
    }
    if (auto* m = dynamic_cast<const SmoothMinSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "smooth_min")
            .set("a", serialize_node_impl(*m->child_a()))
            .set("b", serialize_node_impl(*m->child_b()))
            .set("k", m->blend_k());
    }
    if (auto* tr = dynamic_cast<const TranslateSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "translate")
            .set("offset", vec3_to_json(tr->offset()))
            .set("child", serialize_node_impl(*tr->wrapped()));
    }
    if (auto* ro = dynamic_cast<const RotateSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "rotate")
            .set("q", quat_to_json(ro->quat()))
            .set("child", serialize_node_impl(*ro->wrapped()));
    }
    if (auto* sc = dynamic_cast<const ScaleSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "scale")
            .set("s", sc->scale())
            .set("child", serialize_node_impl(*sc->wrapped()));
    }
    if (auto* tw = dynamic_cast<const TwistSDF*>(&n)) {
        return JsonValue(JsonObject{}).set("op", "twist")
            .set("k", tw->twist_k())
            .set("child", serialize_node_impl(*tw->wrapped()));
    }
    if (auto* ex = dynamic_cast<const sdf::ExtrudeSDF*>(&n)) {
        // v0.4.0 (ADR-0030 D4): the extrude's cached body — the recipe's
        // materialized prism. The chains carry the sketch payload's own
        // shape (the last-good geometry keeps its provenance: the
        // self-contained-files clause, the dangling state's display
        // body). The recipe on the NODE stays the source of truth; this
        // tree is the cache it explains.
        JsonArray chains;
        chains.reserve(ex->profile().entity_set().chains().size());
        for (const sdf::SketchChain& c : ex->profile().entity_set().chains()) {
            JsonArray entities;
            entities.reserve(c.entities.size());
            for (const sdf::SketchEntity& e : c.entities)
                entities.push_back(sketch_entity_to_json(e));
            chains.push_back(JsonValue(JsonObject{})
                                  .set("entities",
                                       JsonValue(std::move(entities))));
        }
        return JsonValue(JsonObject{})
            .set("op", "extrude")
            .set("chains", JsonValue(std::move(chains)))
            .set("distance", JsonValue(static_cast<double>(ex->distance())))
            .set("direction",
                 JsonValue(static_cast<double>(ex->direction())));
    }
    throw std::runtime_error(
        "native format: cannot serialize SDF node of type '" + n.describe() +
        "' — no native-format serializer registered for this node type");
}

// ---- SDF tree deserialization -----------------------------------------------

const JsonValue& require_field(const JsonValue& v, const char* field) {
    if (!v.is_object()) type_error("object for SDF node", v);
    const JsonValue* f = v.find(field);
    if (!f)
        throw std::runtime_error(std::string("native format: SDF node is missing "
            "required field \"") + field + "\"");
    return *f;
}

std::unique_ptr<sdf::SDFNode> deserialize_node_impl(const JsonValue& v, int depth) {
    using namespace sdf;
    // Depth guard: reject runaway SDF nesting with an explicit error
    // naming the limit BEFORE the recursion can overflow the stack.
    // (The JSON parser independently caps nesting at 256; this check
    // fires first for trees between the two limits and also protects
    // the public deserialize_node() on programmatically built JSON.)
    if (depth > kMaxSDFNestingDepth)
        throw std::runtime_error(
            "native format: SDF tree too deeply nested (max " +
            std::to_string(kMaxSDFNestingDepth) + " levels) — a legitimate "
            "SDF tree is far shallower; the file is likely corrupt or hostile");
    if (!v.is_object()) type_error("object for SDF node", v);
    const JsonValue* op_v = v.find("op");
    if (!op_v || !op_v->is_string())
        throw std::runtime_error("native format: SDF node has no \"op\" field "
                                 "(explicit error per ADR-0007: unsupported "
                                 "features must surface, not drop silently)");
    const std::string op = op_v->as_string();

    if (op == "sphere")
        return std::make_unique<SphereSDF>(
            static_cast<float>(require_number(require_field(v, "radius"), "radius")));
    if (op == "box")
        return std::make_unique<BoxSDF>(json_to_vec3(require_field(v, "extent"), "extent"));
    if (op == "cylinder")
        return std::make_unique<CylinderSDF>(
            static_cast<float>(require_number(require_field(v, "radius"), "radius")),
            static_cast<float>(require_number(require_field(v, "height"), "height")));
    if (op == "torus")
        return std::make_unique<TorusSDF>(
            static_cast<float>(require_number(require_field(v, "R"), "R")),
            static_cast<float>(require_number(require_field(v, "r"), "r")));
    if (op == "cone")
        return std::make_unique<ConeSDF>(
            static_cast<float>(require_number(require_field(v, "r"), "r")),
            static_cast<float>(require_number(require_field(v, "h"), "h")));
    if (op == "capsule")
        return std::make_unique<CapsuleSDF>(
            json_to_vec3(require_field(v, "a"), "a"),
            json_to_vec3(require_field(v, "b"), "b"),
            static_cast<float>(require_number(require_field(v, "r"), "r")));
    if (op == "plane")
        return std::make_unique<PlaneSDF>();
    if (op == "extrude") {
        // v0.4.0 (ADR-0030 D4): the cached prism — chains in the sketch
        // payload's own shape + the slab parameters. The construction
        // certificate runs inside ExtrudeSDF's constructor
        // (construction-time validation, the ADR-0029 family): a
        // corrupt cached profile is a loud load error, exactly as a
        // corrupt cached primitive would be. The parameter class is
        // validated first, with the recipe's own messages.
        std::vector<SketchChain> chains =
            parse_sketch_chains(require_field(v, "chains"),
                                "the extrude's cached body");
        const double distance =
            require_number(require_field(v, "distance"), "distance");
        const float distance_f = static_cast<float>(distance);
        // The FLOAT is the stored class (see the recipe path's note).
        if (!std::isfinite(distance_f) || distance_f <= 0.0f)
            throw std::runtime_error(
                "native format: the extrude's cached body \"distance\" must "
                "be finite and > 0, got " + std::to_string(distance) +
                " — a non-positive or non-finite extrusion distance "
                "degenerates the slab (the ADR-0029 family). Remedy: fix "
                "the value in the file.");
        const double direction =
            require_number(require_field(v, "direction"), "direction");
        if (direction != 1.0 && direction != -1.0)
            throw std::runtime_error(
                "native format: the extrude's cached body \"direction\" must "
                "be +1 or -1 (±Z), got " + std::to_string(direction) +
                " — the MVP extrudes along the world Z axis only "
                "(ADR-0030 D2). Remedy: fix the value in the file.");
        return std::make_unique<ExtrudeSDF>(
            std::move(chains), distance_f, static_cast<int>(direction));
    }
    if (op == "union") {
        const JsonValue& children = require_field(v, "children");
        if (!children.is_array())
            type_error("array for field \"children\"", children);
        std::vector<std::unique_ptr<SDFNode>> cs;
        cs.reserve(children.as_array().size());
        for (const auto& c : children.as_array())
            cs.push_back(deserialize_node_impl(c, depth + 1));
        return std::make_unique<UnionSDF>(std::move(cs));
    }
    if (op == "intersect")
        return std::make_unique<IntersectionSDF>(
            deserialize_node_impl(require_field(v, "a"), depth + 1),
            deserialize_node_impl(require_field(v, "b"), depth + 1));
    if (op == "subtract")
        return std::make_unique<SubtractionSDF>(
            deserialize_node_impl(require_field(v, "a"), depth + 1),
            deserialize_node_impl(require_field(v, "b"), depth + 1));
    if (op == "smooth_min")
        return std::make_unique<SmoothMinSDF>(
            deserialize_node_impl(require_field(v, "a"), depth + 1),
            deserialize_node_impl(require_field(v, "b"), depth + 1),
            static_cast<float>(require_number(require_field(v, "k"), "k")));
    if (op == "translate")
        return std::make_unique<TranslateSDF>(
            deserialize_node_impl(require_field(v, "child"), depth + 1),
            json_to_vec3(require_field(v, "offset"), "offset"));
    if (op == "rotate")
        return std::make_unique<RotateSDF>(
            deserialize_node_impl(require_field(v, "child"), depth + 1),
            json_to_quat(require_field(v, "q"), "q"));
    if (op == "scale")
        return std::make_unique<ScaleSDF>(
            deserialize_node_impl(require_field(v, "child"), depth + 1),
            static_cast<float>(require_number(require_field(v, "s"), "s")));
    if (op == "twist")
        return std::make_unique<TwistSDF>(
            deserialize_node_impl(require_field(v, "child"), depth + 1),
            static_cast<float>(require_number(require_field(v, "k"), "k")));

    throw std::runtime_error("native format: unknown SDF op \"" + op + "\" "
        "(explicit error per ADR-0007 — this file was likely written by a "
        "newer CAD_0 version)");
}

// ---- Transform / params / camera --------------------------------------------

JsonValue transform_to_json(const geometry::Transform& t) {
    return JsonValue(JsonObject{})
        .set("translation", vec3_to_json(t.translation))
        .set("rotation", quat_to_json(t.rotation))
        .set("scale", t.scale);
}

geometry::Transform json_to_transform(const JsonValue& v) {
    geometry::Transform t;
    t.translation = json_to_vec3(v.at("translation"), "translation");
    t.rotation = json_to_quat(v.at("rotation"), "rotation");
    t.scale = static_cast<float>(require_number(v.at("scale"), "scale"));
    return t;
}

JsonValue params_to_json(const std::map<std::string, scene::ParamValue>& params) {
    JsonObject out;
    for (const auto& [key, value] : params) {
        if (auto* f = std::get_if<float>(&value)) {
            out.emplace_back(key, JsonValue(static_cast<double>(*f)));
        } else if (auto* s = std::get_if<std::string>(&value)) {
            out.emplace_back(key, JsonValue(*s));
        } else if (auto* b = std::get_if<bool>(&value)) {
            out.emplace_back(key, JsonValue(*b));
        }
    }
    return JsonValue(std::move(out));
}

std::map<std::string, scene::ParamValue> json_to_params(const JsonValue& v) {
    std::map<std::string, scene::ParamValue> out;
    if (!v.is_object()) type_error("object for node \"params\"", v);
    for (const auto& [key, value] : v.as_object()) {
        if (value.is_number()) {
            out[key] = static_cast<float>(value.as_number());
        } else if (value.is_string()) {
            out[key] = value.as_string();
        } else if (value.is_bool()) {
            out[key] = value.as_bool();
        } else {
            throw std::runtime_error("native format: param \"" + key +
                "\" has unsupported value type (expected number, string or bool)");
        }
    }
    return out;
}

// ---- Parametric builder registry consumption ------------------------------
//
// The builders themselves (tags, parameter schemas, defaults, body
// construction) live in ONE place: core/scene/builders.hpp
// (scene::builder_registry — the single source of truth, also exposed to
// Python via the scene bindings so the desktop UI consumes only it).
// This file is a pure CONSUMER: after a load it re-wires each parsed
// node's factory from the persisted `builder` tag so post-load editing
// works through the kernel API.
//
// Unknown or missing builder tags deliberately stay non-parametric: the
// body itself is fully serialized, so such a file still opens and
// round-trips — the tag is editing metadata, not scene data (ADR-0007
// PATCH compatibility: unknown fields degrade gracefully rather than
// failing the load). The explicit creation API (scene::default_params /
// scene::make_body) DOES fail loudly on unknown tags — the tolerant and
// strict contracts are deliberately distinct.

JsonValue camera_to_json(const NativeCamera& cam) {
    return JsonValue(JsonObject{})
        .set("target", vec3_to_json(cam.target))
        .set("distance", cam.distance)
        .set("yaw", cam.yaw)
        .set("pitch", cam.pitch)
        .set("fov_deg", cam.fov_deg);
}

NativeCamera json_to_camera(const JsonValue& v) {
    NativeCamera cam;
    cam.target = json_to_vec3(v.at("target"), "target");
    cam.distance = static_cast<float>(require_number(v.at("distance"), "distance"));
    cam.yaw = static_cast<float>(require_number(v.at("yaw"), "yaw"));
    cam.pitch = static_cast<float>(require_number(v.at("pitch"), "pitch"));
    cam.fov_deg = static_cast<float>(require_number(v.at("fov_deg"), "fov_deg"));
    return cam;
}

} // anonymous namespace

// ---- public API -------------------------------------------------------------

void register_migrator(NativeVersion from, NativeVersion to, Migrator m) {
    migrator_registry()[MigratorKey{from, to}] = std::move(m);
}

std::size_t migrator_count() noexcept {
    return migrator_registry().size();
}

NativeVersion parse_version(std::string_view text) {
    unsigned major = 0, minor = 0, patch = 0;
    char dot1 = 0, dot2 = 0;
    const int fields = std::sscanf(std::string(text).c_str(), "%u.%u.%u%c",
                                   &major, &minor, &patch, &dot2);
    (void)dot1;
    if (fields < 3 || (fields == 4 && dot2 != '\0'))
        throw std::runtime_error("native format: malformed version string \"" +
                                 std::string(text) + "\" (expected \"MAJOR.MINOR.PATCH\")");
    return NativeVersion{major, minor, patch};
}

json::JsonValue serialize_node(const sdf::SDFNode& node) {
    return serialize_node_impl(node);
}

std::unique_ptr<sdf::SDFNode> deserialize_node(const json::JsonValue& v) {
    return deserialize_node_impl(v, 0);
}

std::string serialize_document(const scene::Scene& s, const NativeCamera& cam,
                               const std::vector<DocumentMesh>& extra_meshes) {
    // Full document mesh library (ADR-0007a): Mesh-kind nodes' payloads
    // (node order, ids "mesh<node id>") + the caller's extra entries.
    // collect_document_meshes() validates id uniqueness.
    const std::vector<DocumentMesh> meshes =
        collect_document_meshes(s, extra_meshes);

    JsonObject scene_json;
    scene_json.emplace_back("next_id", JsonValue(static_cast<double>(s.next_id())));

    JsonArray nodes;
    nodes.reserve(s.nodes().size());
    for (const auto& node : s.nodes()) {
        JsonObject n;
        n.emplace_back("id", JsonValue(static_cast<double>(node.id)));
        n.emplace_back("name", JsonValue(node.name));
        n.emplace_back("visible", JsonValue(node.visible));
        n.emplace_back("transform", transform_to_json(node.transform));
        if (node.kind == scene::NodeKind::Mesh) {
            // A Mesh node IS its geometry: kind + blob reference, no
            // builder/params/body (ADR-0002 honest dispatch — an imported
            // mesh is never faked as an SDF).
            n.emplace_back("kind", JsonValue("mesh"));
            n.emplace_back("mesh", JsonValue(JsonObject{})
                                      .set("blob", JsonValue(mesh_blob_id(node))));
        } else if (node.kind == scene::NodeKind::Sketch) {
            // v0.4.0 (ADR-0030 D4): the 2D document — ordered chains of
            // typed entities. Each entity carries its type, its EXPLICIT
            // parameters and its orientation bit (the recipe is the
            // payload; arc endpoints are derived, never stored). No
            // builder, no params, no body, no mesh (ADR-0002 honest
            // dispatch: a sketch is 2D data, never faked as an SDF).
            // v0.5.0 (ADR-0040 D3.1): the CONSTRAINTS array rides the
            // payload beside the chains — named fields, never raw
            // structs (the m2's padding discovery paid, once and
            // forever on this path).
            JsonArray chains;
            chains.reserve(node.sketch.size());
            for (const sdf::SketchChain& c : node.sketch) {
                JsonArray entities;
                entities.reserve(c.entities.size());
                for (const sdf::SketchEntity& e : c.entities)
                    entities.push_back(sketch_entity_to_json(e));
                chains.push_back(
                    JsonValue(JsonObject{})
                        .set("entities", JsonValue(std::move(entities))));
            }
            n.emplace_back("kind", JsonValue("sketch"));
            n.emplace_back("sketch",
                JsonValue(JsonObject{})
                    .set("chains", JsonValue(std::move(chains)))
                    .set("constraints",
                         sketch_constraints_to_json(node.sketch_constraints)));
        } else if (node.kind == scene::NodeKind::Fillet) {
            // v0.6.0 (ADR-0039 D6, G2-u3 m4): the fillet feature — the
            // exact side's first scene-side payload. The recipe rides
            // NAMED FIELDS: the edge-reference as the STRING verbatim
            // (the grammar's own form, 'sub#4:isect[box#1:top ×
            // ext#3:lat(0)]@hi' — never an address, never a dump: a
            // raw image would carry the string's heap address, the
            // ABI hole the m4 counterproof pins), the radius its own
            // typed field. The materialized exact body is DERIVED
            // state, never serialized — the recipe is the source of
            // truth (the v0.3 discipline carried to the exact side);
            // the loader's pass 2 re-materializes deterministically.
            // The kind is guaranteed to carry the payload (the scene
            // sets them together, add_fillet_node's own invariant).
            n.emplace_back("kind", JsonValue("fillet"));
            n.emplace_back(
                "fillet",
                JsonValue(JsonObject{})
                    .set("edge", JsonValue(node.fillet->edge_reference))
                    .set("radius",
                         JsonValue(static_cast<double>(
                             node.fillet->radius))));
        } else if (node.kind == scene::NodeKind::Ellipsoid) {
            // v0.7.0 (K1 m3, ADR-0042 D6): the exact side's first
            // scene-side PRIMITIVE — the recipe the sphere never paid,
            // paid here. The named fields (the semiaxes), never a raw
            // struct image (the m4 padding lesson), never an address;
            // the materialized exact body DERIVED state, never
            // serialized (the recipe the truth, the loader's pass 2
            // the rebuild — attach_ellipsoid). The kind is guaranteed
            // to carry the payload (add_ellipsoid_node's own
            // invariant, the fillet's).
            n.emplace_back("kind", JsonValue("ellipsoid"));
            n.emplace_back(
                "ellipsoid",
                JsonValue(JsonObject{})
                    .set("equatorial_radius",
                         JsonValue(static_cast<double>(
                             node.ellipsoid->equatorial_radius)))
                    .set("polar_semiaxis",
                         JsonValue(static_cast<double>(
                             node.ellipsoid->polar_semiaxis))));
        } else if (node.kind == scene::NodeKind::Cone) {
            // v0.10.0 (K1 m10, ADR-0046 D6): the five-dash family's
            // exact-side PRIMITIVE — the recipe the census's
            // serialization dash demanded, paid here (the
            // ellipsoid's own form one kind over). The named fields
            // (base_radius, height), never a raw struct image (the
            // m4 padding lesson), never an address; the materialized
            // exact body DERIVED state, never serialized (the recipe
            // the truth, the loader's pass 2 the rebuild —
            // attach_cone). The kind is guaranteed to carry the
            // payload (add_cone_node's own invariant).
            n.emplace_back("kind", JsonValue("cone"));
            n.emplace_back(
                "cone",
                JsonValue(JsonObject{})
                    .set("base_radius",
                         JsonValue(static_cast<double>(
                             node.cone->base_radius)))
                    .set("height",
                         JsonValue(static_cast<double>(
                             node.cone->height))));
        } else if (node.kind == scene::NodeKind::Sphere) {
            // v0.11.0 (K1 m11, ADR-0047 D1/D2): the exact sphere
            // PRIMITIVE — the FIRST FORMAT-BEARING CONSUMER's own
            // payload, the census's LAST dash paid (the cone's own
            // form one family over). The named field (radius — the
            // recipe's ONE, the family's own economy), never a raw
            // struct image (the m4 padding lesson), never an
            // address; the materialized exact body DERIVED state,
            // never serialized (the recipe the truth, the loader's
            // pass 2 the rebuild — attach_sphere). NO BUILDER TAG
            // (ADR-0047 D1's own discipline: the registry's
            // "sphere" stays the SDF world's; this node's payload
            // is the recipe ALONE, the mix refused at the read).
            // The kind is guaranteed to carry the payload
            // (add_sphere_node's own invariant).
            n.emplace_back("kind", JsonValue("sphere"));
            n.emplace_back(
                "sphere",
                JsonValue(JsonObject{})
                    .set("radius",
                         JsonValue(static_cast<double>(
                             node.sphere->radius))));
        } else if (node.kind == scene::NodeKind::FilletMulti) {
            // v0.8.0 (G5 m5, ADR-0043 D6.5): the fillet
            // CONTEMPORANEA — the multi-edge recipe, the EDGE→RADIUS
            // MAP. The entries ride NAMED FIELDS (the single
            // recipe's own two, one map over: the edge-reference as
            // the STRING verbatim, the radius its own typed field —
            // never an address, never a struct image: the m4 padding
            // doctrine one recipe over), the order the AUTHORED
            // order (the vertical passage replays in it). The
            // materialized exact body is DERIVED state, never
            // serialized (the recipe is the source of truth; the
            // loader's pass 2 re-materializes deterministically
            // through the machine). The kind is guaranteed to carry
            // the payload (add_fillet_multi_node's own invariant).
            //
            // THE SAVE DOOR (D6.5/D6.6, the law read at the WRITE —
            // the write and the re-materialization, two doors one
            // law): the recipe's ANGLES LAW read through the scene's
            // own resolution (the same discovery the machine walks,
            // the resolvable subset — a dead reference is the Phase
            // F state and rides the file), and a map whose entries
            // disagree at a shared corner is REFUSED at the write
            // with D6.6's own name: this build never blesses a
            // self-incoherent map with a file.
            {
                const std::string law =
                    s.fillet_multi_save_law(*node.fillet_multi);
                if (!law.empty())
                    throw std::runtime_error(
                        "native format: node " +
                        std::to_string(node.id) +
                        " (fillet_multi) - " + law);
            }
            JsonArray edges;
            edges.reserve(node.fillet_multi->entries.size());
            for (const brep::MultiFilletEntry& e :
                 node.fillet_multi->entries) {
                edges.emplace_back(JsonValue(JsonObject{})
                    .set("edge", JsonValue(e.edge_reference))
                    .set("radius",
                         JsonValue(static_cast<double>(e.radius))));
            }
            n.emplace_back("kind", JsonValue("fillet_multi"));
            n.emplace_back(
                "fillet_multi",
                JsonValue(JsonObject{})
                    .set("edges", JsonValue(std::move(edges))));
        } else if (node.kind == scene::NodeKind::Chamfer) {
            // v0.9.0 (G6 m5, ADR-0045 D7.1/D7.2): the chamfer
            // feature — the second replacing feature's own
            // scene-side payload. The recipe rides NAMED FIELDS: the
            // edge-reference as the STRING verbatim (the grammar's
            // own form — never an address, never a dump: a raw image
            // would carry the string's heap address, the ABI hole
            // the m4 padding doctrine refuses), the setback its own
            // typed field. The materialized exact body is DERIVED
            // state, never serialized — the recipe is the source of
            // truth; the loader's pass 2 re-materializes
            // deterministically through the machine. The kind is
            // guaranteed to carry the payload (add_chamfer_node's
            // own invariant, the fillet's).
            n.emplace_back("kind", JsonValue("chamfer"));
            n.emplace_back(
                "chamfer",
                JsonValue(JsonObject{})
                    .set("edge", JsonValue(node.chamfer->edge_reference))
                    .set("setback",
                         JsonValue(static_cast<double>(
                             node.chamfer->setback))));
        } else if (node.kind == scene::NodeKind::ChamferMulti) {
            // v0.9.0 (G6 m5, ADR-0045 D7.1/D7.2): the chamfer
            // CONTEMPORANEA — the many-edge recipe, the EDGE→SETBACK
            // MAP. The entries ride NAMED FIELDS (the single
            // recipe's own two, one map over: the edge-reference as
            // the STRING verbatim, the setback its own typed field),
            // the order the AUTHORED order (the vertical passage
            // replays in it). The materialized exact body is
            // DERIVED state, never serialized. The kind is
            // guaranteed to carry the payload
            // (add_chamfer_multi_node's own invariant).
            //
            // THE SAVE DOOR (the SETBACK LAW read at the WRITE —
            // the write and the re-materialization, two doors one
            // law): the recipe's law read through the scene's own
            // resolution (the same discovery the machine walks, the
            // resolvable subset — a dead reference is the Phase F
            // state and rides the file), and a map whose entries
            // disagree at a shared corner is REFUSED at the write
            // with D5.4's own name: this build never blesses a
            // self-incoherent map with a file.
            {
                const std::string law =
                    s.chamfer_multi_save_law(*node.chamfer_multi);
                if (!law.empty())
                    throw std::runtime_error(
                        "native format: node " +
                        std::to_string(node.id) +
                        " (chamfer_multi) - " + law);
            }
            JsonArray edges;
            edges.reserve(node.chamfer_multi->entries.size());
            for (const brep::MultiChamferEntry& e :
                 node.chamfer_multi->entries) {
                edges.emplace_back(JsonValue(JsonObject{})
                    .set("edge", JsonValue(e.edge_reference))
                    .set("setback",
                         JsonValue(static_cast<double>(e.setback))));
            }
            n.emplace_back("kind", JsonValue("chamfer_multi"));
            n.emplace_back(
                "chamfer_multi",
                JsonValue(JsonObject{})
                    .set("edges", JsonValue(std::move(edges))));
        } else {
            if (!node.builder.empty())
                n.emplace_back("builder", JsonValue(node.builder));
            if (!node.params.empty())
                n.emplace_back("params", params_to_json(node.params));
            n.emplace_back("body", serialize_node_impl(*node.body.root()));
            // v0.3.0 (ADR-0027 D4): the operation recipe — the node's
            // provenance, serialized right after the cached body it
            // explains. The exact ADR-0027 D4 shape:
            //   "operation": { "type": "subtract", "target": 2,
            //                  "tool": 3, "params": { "offset_x": … } }
            if (node.operation) {
                JsonValue op(JsonObject{});
                if (node.operation->type == scene::OperationType::Subtract) {
                    op.as_object().emplace_back(
                        "type",
                        JsonValue("subtract"));
                    op.as_object().emplace_back(
                        "target",
                        JsonValue(static_cast<double>(node.operation->target)));
                    op.as_object().emplace_back(
                        "tool",
                        JsonValue(static_cast<double>(node.operation->tool)));
                    op.as_object().emplace_back(
                        "params",
                        JsonValue(JsonObject{})
                            .set("offset_x",
                                 JsonValue(static_cast<double>(
                                     node.operation->offset_x)))
                            .set("offset_y",
                                 JsonValue(static_cast<double>(
                                     node.operation->offset_y)))
                            .set("offset_z",
                                 JsonValue(static_cast<double>(
                                     node.operation->offset_z))));
                } else {
                    // v0.4.0 (ADR-0030 D4): the extrude recipe — the
                    // exact ADR shape: { "type": "extrude",
                    // "sketch": 12, "params": { "distance": 2.0,
                    // "direction": 1 } }. The recipe is the source of
                    // truth; the materialized prism serialized in
                    // "body" is the cache (self-contained files, the
                    // dangling state's last-good geometry — every
                    // D4-of-0027 clause carries over).
                    op.as_object().emplace_back(
                        "type",
                        JsonValue("extrude"));
                    op.as_object().emplace_back(
                        "sketch",
                        JsonValue(static_cast<double>(
                            node.operation->sketch)));
                    op.as_object().emplace_back(
                        "params",
                        JsonValue(JsonObject{})
                            .set("distance",
                                 JsonValue(static_cast<double>(
                                     node.operation->distance)))
                            .set("direction",
                                 JsonValue(static_cast<double>(
                                     node.operation->direction))));
                }
                n.emplace_back("operation", std::move(op));
            }
        }
        nodes.push_back(JsonValue(std::move(n)));
    }
    scene_json.emplace_back("nodes", JsonValue(std::move(nodes)));

    JsonValue doc(JsonObject{});
    doc.as_object().emplace_back("format", JsonValue("CAD_0 native"));
    doc.as_object().emplace_back("version", JsonValue(version_to_string(kNativeVersion)));
    doc.as_object().emplace_back("scene", JsonValue(std::move(scene_json)));
    doc.as_object().emplace_back("camera", camera_to_json(cam));

    // ADR-0007a: the top-level "meshes" blob-header array. Omitted when
    // empty — a mesh-free v0.2.0 document differs from its v0.1.0
    // counterpart ONLY in the version string. Offsets are relative to the
    // start of the blob section and are assigned in array order (the
    // writer packs payloads back-to-back in the same order).
    if (!meshes.empty()) {
        JsonArray mesh_headers;
        mesh_headers.reserve(meshes.size());
        std::size_t offset = 0;
        for (const auto& dm : meshes) {
            const bool has_normals = !dm.mesh.normals.empty();
            const std::size_t size =
                raw_blob_size(dm.mesh.positions.size(),
                              dm.mesh.triangle_count(), has_normals);
            mesh_headers.push_back(JsonValue(JsonObject{})
                .set("id", JsonValue(dm.id))
                .set("encoding", JsonValue("raw"))
                .set("offset", JsonValue(static_cast<double>(offset)))
                .set("size", JsonValue(static_cast<double>(size)))
                .set("vertex_count",
                     JsonValue(static_cast<double>(dm.mesh.positions.size())))
                .set("triangle_count",
                     JsonValue(static_cast<double>(dm.mesh.triangle_count())))
                .set("has_normals", JsonValue(has_normals)));
            offset += size;
        }
        doc.as_object().emplace_back("meshes", JsonValue(std::move(mesh_headers)));
    }
    return doc.dump(true);
}

ParsedDocument parse_document(std::string_view text,
                               std::string_view blob_section) {
    JsonValue root = json::JsonValue::parse(text);

    if (!root.is_object())
        type_error("object at document root", root);

    // "format" tag — explicit check so foreign files fail loudly.
    if (const JsonValue* fmt = root.find("format")) {
        if (!fmt->is_string() || fmt->as_string() != "CAD_0 native")
            throw std::runtime_error("native format: unexpected \"format\" tag — "
                                     "this is not a CAD_0 native document");
    } else {
        throw std::runtime_error("native format: missing \"format\" tag");
    }

    // Version + ADR-0007 compatibility rules.
    const JsonValue& version_v = root.at("version");
    if (!version_v.is_string())
        type_error("version string", version_v);
    NativeVersion file_version = parse_version(version_v.as_string());

    if (!file_version.same_major_minor(kNativeVersion)) {
        // THE NEWER DOOR, by name (first): a file of THIS major but a
        // LATER minor is from a build this one cannot follow — the
        // walk below would only say "no migrator", which hides the
        // direction; the honest gate names it (the house's own
        // phrasing, ADR-0007: surface, never silently drop).
        if (file_version.major == kNativeVersion.major &&
            file_version.minor > kNativeVersion.minor)
            throw std::runtime_error(
                "native format: file version " +
                version_to_string(file_version) +
                " cannot be read by this build (expects " +
                version_to_string(kNativeVersion) +
                "): the file was likely written by a NEWER CAD_0 "
                "version — migrators run upgrade-only (ADR-0007), and "
                "this build never guesses a downgrade. Remedy: open "
                "the file with the CAD_0 version that wrote it.");
        // THE v0.4 DOOR, with the remedy (G4 m4, ADR-0040 D3.1/D6):
        // the constraints are the v0.5 payload, and the v0.4 writer
        // never wrote one (they were session state in that era — the
        // register's own declaration). A v0.4 file's sketches are
        // exactly the thing the file cannot carry whole; opening it
        // as v0.5 would present a constraint-less sketch as if
        // nothing were lost — the silent loss ADR-0007's culture
        // refuses. The gate is the anachronism discipline the reader
        // already practices at the payload (a v0.3 file cannot carry
        // a sketch), lifted to the version door.
        if (file_version.major == 0 && file_version.minor == 4)
            throw std::runtime_error(
                "native format: file version " +
                version_to_string(file_version) +
                " cannot be read by this build (expects " +
                version_to_string(kNativeVersion) +
                "): the format moved to v0.5: re-save from the sketch. "
                "The constraints ride named fields since v0.5 "
                "(ADR-0040 D3.1) and the v0.4 writer never wrote one "
                "(they were session state in that era) — a v0.4 "
                "sketch's authored constraints are exactly what the "
                "file cannot carry, and this build refuses to open it "
                "as if nothing were lost. Remedy: re-author the "
                "constraints from the sketch in this build and save — "
                "they ride named fields from v0.5 on.");
        // THE v0.5 DOOR, with the remedy (G2-u3 m4, ADR-0039 D6 —
        // the REBASED bump): the fillet recipe is the v0.6 payload,
        // and the v0.5 writer never wrote one (the fillet lived in
        // the kernel alone in that era — m2/m3 landed it on the
        // bodies, never in the file). A v0.5-era model's fillets are
        // exactly the thing the file cannot carry; opening it as v0.6
        // would present the model as if nothing were lost — the
        // silent loss ADR-0007's culture refuses. The gate is the
        // anachronism discipline the reader already practices at the
        // payload (a v0.3 file cannot carry a sketch; a v0.4 file
        // cannot carry a constraint), lifted to the version door,
        // exactly as the v0.5 bump lifted it before.
        if (file_version.major == 0 && file_version.minor == 5)
            throw std::runtime_error(
                "native format: file version " +
                version_to_string(file_version) +
                " cannot be read by this build (expects " +
                version_to_string(kNativeVersion) +
                "): the format moved to v0.6: re-apply the fillets. "
                "The recipes ride named fields since v0.6 "
                "(ADR-0039 D6, the edge-reference string verbatim + "
                "the radius its typed field) and the v0.5 writer "
                "never wrote one (the fillet lived in the kernel "
                "alone in that era) — a v0.5-era model's fillets are "
                "exactly what the file cannot carry, and this build "
                "refuses to open it as if nothing were lost. Remedy: "
                "re-apply the fillets in this build and save — the "
                "recipes ride named fields from v0.6 on.");
        // MAJOR or MINOR mismatch → the migrator CHAIN, walked one
        // MINOR step at a time (ADR-0007): 0.1.0 → 0.2.0 → 0.3.0 → …
        // Each step's lookup key normalizes the file's PATCH to zero:
        // a migrator registered from (M.m.0) upgrades EVERY M.m.x —
        // PATCH differences are compatible in both directions
        // (ADR-0007), so 0.1.3 opens with the 0.1.0 → 0.2.0 step.
        // Migrators run forward (upgrade) only; a missing step is an
        // explicit error naming both ends. The step search is bounded
        // to the current MAJOR.MINOR and the minor strictly increases,
        // so the walk always terminates. ParsedDocument::version keeps
        // reporting the FILE's original version (the historical fact);
        // the migrated representation is the one this build produces.
        const auto& registry = migrator_registry();
        NativeVersion current = file_version;
        while (!current.same_major_minor(kNativeVersion)) {
            const NativeVersion from{current.major, current.minor, 0};
            const auto it = std::find_if(
                registry.begin(), registry.end(),
                [&from](const std::pair<MigratorKey, Migrator>& kv) {
                    return kv.first.from == from &&
                           kv.first.to.major == from.major &&
                           kv.first.to.minor > from.minor &&
                           kv.first.to.minor <= kNativeVersion.minor;
                });
            if (it == registry.end()) {
                throw std::runtime_error(
                    "native format: file version " +
                    version_to_string(file_version) +
                    " cannot be read by this build (expects " +
                    version_to_string(kNativeVersion) +
                    "): no migrator registered from " +
                    version_to_string(from) +
                    " — ADR-0007 requires an explicit migrator chain "
                    "for MAJOR/MINOR changes");
            }
            it->second(root);
            current = it->first.to;
        }
    }
    // PATCH differences are forward/backward compatible (ADR-0007).

    // Mesh blob library (ADR-0007a; optional) — parsed and decoded BEFORE
    // the nodes so Mesh-kind nodes can wire their payload inline. The
    // header array is validated in every mode; the payload decode needs
    // the blob section, which only load_file can supply.
    std::vector<DocumentMesh> mesh_library;
    if (const JsonValue* meshes_v = root.find("meshes")) {
        const std::vector<MeshHeaderRecord> records =
            parse_mesh_headers(*meshes_v);
        if (!records.empty())
            mesh_library = decode_meshes(records, blob_section);
    }

    const JsonValue& scene_v = root.at("scene");
    if (!scene_v.is_object())
        type_error("object for \"scene\"", scene_v);

    ParsedDocument doc;
    doc.version = file_version;

    // next_id (required).
    doc.next_id = static_cast<std::uint32_t>(require_number(scene_v.at("next_id"), "next_id"));
    if (doc.next_id == 0)
        throw std::runtime_error("native format: \"next_id\" must be >= 1");

    // nodes.
    const JsonValue& nodes_v = scene_v.at("nodes");
    if (!nodes_v.is_array())
        type_error("array for scene \"nodes\"", nodes_v);

    for (const auto& node_v : nodes_v.as_array()) {
        if (!node_v.is_object())
            type_error("object for scene node", node_v);

        scene::SceneNode node;
        node.id = static_cast<std::uint32_t>(require_number(node_v.at("id"), "id"));

        // Node kind: absent -> Sdf (v0.1.0/v0.2.0 SDF nodes stay
        // byte-identical); "mesh" -> an imported-geometry node;
        // "sketch" -> the 2D document layer (v0.4.0, ADR-0030 D4);
        // anything else is an explicit error (honest dispatch,
        // ADR-0002).
        std::string mesh_ref; // blob id for Mesh-kind nodes
        if (const JsonValue* kind_v = node_v.find("kind")) {
            if (!kind_v->is_string())
                type_error("string for node \"kind\"", *kind_v);
            const std::string kind = kind_v->as_string();
            if (kind == "mesh") {
                node.kind = scene::NodeKind::Mesh;
                const JsonValue& mesh_v = node_v.at("mesh");
                if (!mesh_v.is_object())
                    type_error("object for node \"mesh\"", mesh_v);
                const JsonValue& blob_v = mesh_v.at("blob");
                if (!blob_v.is_string())
                    type_error("string for node \"mesh\" \"blob\"", blob_v);
                mesh_ref = blob_v.as_string();
                if (mesh_ref.empty())
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " has an empty mesh blob reference");
            } else if (kind == "sketch") {
                node.kind = scene::NodeKind::Sketch;
                // v0.4.0 payload (ADR-0030 D4). A sketch section in a
                // file whose ORIGINAL version predates 0.4.0 is an
                // anachronism: the v0.3 writer refused Sketch nodes
                // loudly, so no legitimate file carries one — the file
                // is not what its version claims.
                if (file_version.major == 0 && file_version.minor < 4)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " is a \"sketch\" node but the file declares " +
                        version_to_string(file_version) +
                        " — sketch nodes are the v0.4.0 payload (ADR-0030 "
                        "D4) and no " + version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
            } else if (kind == "fillet") {
                node.kind = scene::NodeKind::Fillet;
                // The v0.6.0 payload (ADR-0039 D6, G2-u3 m4). The same
                // anachronism discipline as the sketch's: a file whose
                // ORIGINAL version predates 0.6.0 cannot carry a fillet
                // node — the v0.5 writer refused them loudly, so no
                // legitimate file carries one: the file is not what its
                // version claims.
                if (file_version.major == 0 && file_version.minor < 6)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " is a \"fillet\" node but the file declares " +
                        version_to_string(file_version) +
                        " — fillet nodes are the v0.6.0 payload (ADR-0039 "
                        "D6, G2-u3 m4) and no " +
                        version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
            } else if (kind == "ellipsoid") {
                node.kind = scene::NodeKind::Ellipsoid;
                // The v0.7.0 payload (K1 m3, ADR-0042 D6). The same
                // anachronism discipline: a file whose ORIGINAL
                // version predates 0.7.0 cannot carry an ellipsoid
                // node — no earlier writer ever emitted one: the file
                // is not what its version claims.
                if (file_version.major == 0 && file_version.minor < 7)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " is an \"ellipsoid\" node but the file declares "
                        + version_to_string(file_version) +
                        " — ellipsoid nodes are the v0.7.0 payload (K1 "
                        "m3, ADR-0042 D6) and no " +
                        version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
            } else if (kind == "cone") {
                node.kind = scene::NodeKind::Cone;
                // The v0.10.0 payload (K1 m10, ADR-0046 D6). The same
                // anachronism discipline: a file whose ORIGINAL
                // version predates 0.10.0 cannot carry a cone node —
                // no earlier writer ever emitted one: the file is not
                // what its version claims.
                if (file_version.major == 0 && file_version.minor < 10)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " is an \"cone\" node but the file declares "
                        + version_to_string(file_version) +
                        " — cone nodes are the v0.10.0 payload (K1 "
                        "m10, ADR-0046 D6) and no " +
                        version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
            } else if (kind == "sphere") {
                node.kind = scene::NodeKind::Sphere;
                // The v0.11.0 payload (K1 m11, ADR-0047 D2): the
                // exact sphere PRIMITIVE's recipe — the census's
                // LAST dash. THE TAG COLLISION (ADR-0047 D1), named
                // at the gate: the kind string "sphere" is ALSO the
                // builder registry's SDF tag, but THIS gate reads
                // the KIND field alone (an SDF node's kind is
                // "sdf" — the two vocabularies never collide here,
                // and the leftover doors below refuse the mix).
                // The same anachronism discipline: a file whose
                // ORIGINAL version predates 0.11.0 cannot carry an
                // exact-sphere node — no earlier writer ever
                // emitted one: the file is not what its version
                // claims.
                if (file_version.major == 0 && file_version.minor < 11)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " is an \"sphere\" node but the file declares "
                        + version_to_string(file_version) +
                        " — exact sphere nodes are the v0.11.0 payload "
                        "(K1 m11, ADR-0047 D2) and no " +
                        version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
            } else if (kind == "fillet_multi") {
                node.kind = scene::NodeKind::FilletMulti;
                // The v0.8.0 payload (G5 m5, ADR-0043 D6.5). The same
                // anachronism discipline: a file whose ORIGINAL
                // version predates 0.8.0 cannot carry a fillet_multi
                // node — no earlier writer ever emitted one: the file
                // is not what its version claims.
                if (file_version.major == 0 && file_version.minor < 8)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " is a \"fillet_multi\" node but the file "
                        "declares " + version_to_string(file_version) +
                        " — fillet_multi nodes are the v0.8.0 payload "
                        "(G5 m5, ADR-0043 D6.5) and no " +
                        version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
            } else if (kind == "chamfer") {
                node.kind = scene::NodeKind::Chamfer;
                // The v0.9.0 payload (G6 m5, ADR-0045 D7.2). The same
                // anachronism discipline: a file whose ORIGINAL
                // version predates 0.9.0 cannot carry a chamfer node
                // — no earlier writer ever emitted one (the kind did
                // not exist before the third capability bump): the
                // file is not what its version claims.
                if (file_version.major == 0 && file_version.minor < 9)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " is a \"chamfer\" node but the file declares " +
                        version_to_string(file_version) +
                        " — chamfer nodes are the v0.9.0 payload "
                        "(G6 m5, ADR-0045 D7.2) and no " +
                        version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
            } else if (kind == "chamfer_multi") {
                node.kind = scene::NodeKind::ChamferMulti;
                // The v0.9.0 payload (G6 m5, ADR-0045 D7.2), the
                // contemporanea's own kind. The same anachronism
                // discipline: a file whose ORIGINAL version predates
                // 0.9.0 cannot carry a chamfer_multi node — no
                // earlier writer ever emitted one: the file is not
                // what its version claims.
                if (file_version.major == 0 && file_version.minor < 9)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " is a \"chamfer_multi\" node but the file "
                        "declares " + version_to_string(file_version) +
                        " — chamfer_multi nodes are the v0.9.0 payload "
                        "(G6 m5, ADR-0045 D7.2) and no " +
                        version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
            } else {
                throw std::runtime_error(
                    "native format: unknown node \"kind\" \"" + kind +
                    "\" (this build reads Sdf, \"mesh\", \"sketch\", "
                    "\"fillet\", \"fillet_multi\", \"ellipsoid\", "
                    "\"cone\", \"chamfer\" and \"chamfer_multi\" "
                    "nodes; the file was "
                    "likely written by a newer CAD_0 version)");
            }
        }

        if (node.kind == scene::NodeKind::Sdf ||
            node.kind == scene::NodeKind::Fillet ||
            node.kind == scene::NodeKind::FilletMulti ||
            node.kind == scene::NodeKind::Ellipsoid ||
            node.kind == scene::NodeKind::Cone ||
            node.kind == scene::NodeKind::Chamfer ||
            node.kind == scene::NodeKind::ChamferMulti) {
            node.mesh_dirty = true; // re-tessellate SDF caches after load;
                                    // the fillet's, the ellipsoid's and
                                    // the chamfer's display meshes are
                                    // the exact bodies' own
                                    // tessellations (m6-correttiva) — a
                                    // cache like any other, never
                                    // serialized (D11).
        } else {
            node.mesh_dirty = false; // Mesh: the payload IS final — never
                                     // re-tessellated. Sketch: no mesh at
                                     // all (update_meshes skips by kind).
        }

        if (const JsonValue* name = node_v.find("name")) {
            if (!name->is_string()) type_error("string for node \"name\"", *name);
            node.name = name->as_string();
        } else {
            switch (node.kind) {
            case scene::NodeKind::Mesh:
                node.name = "Mesh_" + std::to_string(node.id); break;
            case scene::NodeKind::Sketch:
                node.name = "Sketch_" + std::to_string(node.id); break;
            case scene::NodeKind::Fillet:
                node.name = "Fillet_" + std::to_string(node.id); break;
            case scene::NodeKind::FilletMulti:
                node.name = "FilletMulti_" + std::to_string(node.id); break;
            case scene::NodeKind::Ellipsoid:
                node.name = "Ellipsoid_" + std::to_string(node.id); break;
            case scene::NodeKind::Cone:
                node.name = "Cone_" + std::to_string(node.id); break;
            case scene::NodeKind::Chamfer:
                node.name = "Chamfer_" + std::to_string(node.id); break;
            case scene::NodeKind::ChamferMulti:
                node.name = "ChamferMulti_" + std::to_string(node.id); break;
            default:
                node.name = "Shape_" + std::to_string(node.id); break;
            }
        }

        if (const JsonValue* vis = node_v.find("visible")) {
            if (!vis->is_bool()) type_error("bool for node \"visible\"", *vis);
            node.visible = vis->as_bool();
        }

        if (const JsonValue* tr = node_v.find("transform"))
            node.transform = json_to_transform(*tr);

        if (node.kind == scene::NodeKind::Mesh) {
            // No builder/params/body for an imported mesh (ADR-0002):
            // those fields belong to the SDF representation. Surprising
            // leftovers on a mesh node are surfaced, not ignored.
            for (const char* leftover : {"builder", "params", "body", "operation"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        std::string("native format: node ") +
                        std::to_string(node.id) + " is a \"mesh\" node but "
                        "carries an SDF-only field \"" + leftover + "\" — "
                        "the two representations never mix");
            // Wire the payload from the decoded library (references are
            // validated HERE — transactional, before any scene use).
            const auto entry = std::find_if(
                mesh_library.begin(), mesh_library.end(),
                [&](const DocumentMesh& dm) { return dm.id == mesh_ref; });
            if (entry == mesh_library.end())
                throw std::runtime_error(
                    "native format: node " + std::to_string(node.id) +
                    " references mesh blob \"" + mesh_ref +
                    "\" which is not declared in the document's \"meshes\" "
                    "array (missing or truncated blob section?)");
            node.mesh = entry->mesh;
            doc.nodes.push_back(std::move(node));
            continue;
        }

        if (node.kind == scene::NodeKind::Sketch) {
            // v0.4.0 (ADR-0030 D4): the sketch payload. No builder, no
            // params, no body, no operation, no mesh — those belong to
            // the SDF/Mesh representations, and a sketch carrying any
            // of them is the same never-mix corruption a mesh node
            // with SDF fields is. The payload parse validates the
            // PARAMETER CLASS of every entity (finite, radius > 0,
            // sweep in (0, 2π), p0 != p1) loudly — the full certificate
            // (pairwise intersections, chain closure) is
            // materialization-time by design (ADR-0030 D2 revision 1):
            // an open chain is a legal, visibly-flagged editing state.
            // v0.5.0 (ADR-0040 D3.1/D2.3): the CONSTRAINTS array rides
            // beside the chains. The load NEVER solves and never
            // validates the constraints' structure against the chains:
            // the recipe is the truth (the same doctrine that keeps
            // the body a cache) — a hand-edited file's inconsistency
            // is the NEXT solve's to overwrite, the certificate's to
            // catch at materialization. Only the VALUE class is the
            // loader's (the factories' own rules, exactly as the
            // entities' parameter class above).
            for (const char* leftover :
                 {"builder", "params", "body", "operation", "mesh"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        std::string("native format: node ") +
                        std::to_string(node.id) + " is a \"sketch\" node "
                        "but carries a non-sketch field \"" + leftover +
                        "\" — the representations never mix (ADR-0002 "
                        "honest dispatch; a sketch is 2D data)");
            {
                const JsonValue& sk = node_v.at("sketch");
                if (!sk.is_object())
                    type_error("object for node \"sketch\"", sk);
                node.sketch = parse_sketch_chains(
                    sk.at("chains"), "sketch node " + std::to_string(node.id));
                node.sketch_constraints = parse_sketch_constraints(sk, node.id);
            }
            doc.nodes.push_back(std::move(node));
            continue;
        }

        if (node.kind == scene::NodeKind::Fillet) {
            // v0.6.0 (ADR-0039 D6, G2-u3 m4): the fillet payload. The
            // recipe rides NAMED FIELDS — the edge-reference as the
            // STRING verbatim (the grammar's own form, never an
            // address, never a dump), the radius its own TYPED field.
            // No builder, no params, no body, no operation, no mesh:
            // the representations never mix (the same corruption a
            // mesh node with SDF fields is). The VALUE class is the
            // loader's (the same doctrine as the constraints'): the
            // edge non-empty, the radius finite and > 0 — corruption
            // of this class is a loud load error, never a default,
            // never a best-effort guess. The REFERENCE's own class
            // (dead or alive) is NOT the loader's to judge: the
            // recipe is the truth, the pass-2 re-materialization
            // answers it (the visible refusal state, the class-4
            // payload when the old tavola can speak).
            for (const char* leftover :
                 {"builder", "params", "body", "operation", "mesh",
                  "fillet_multi"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        std::string("native format: node ") +
                        std::to_string(node.id) + " is a \"fillet\" node "
                        "but carries a non-fillet field \"" + leftover +
                        "\" — the representations never mix (ADR-0002 "
                        "honest dispatch; a fillet is an exact-side "
                        "feature, its payload is the recipe alone)");
            {
                const JsonValue& fl = node_v.at("fillet");
                if (!fl.is_object())
                    type_error("object for node \"fillet\"", fl);
                brep::FilletRecipe recipe{};
                const JsonValue& edge = fl.at("edge");
                if (!edge.is_string())
                    type_error("string for fillet \"edge\"", edge);
                recipe.edge_reference = edge.as_string();
                if (recipe.edge_reference.empty())
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " fillet \"edge\" is empty — the reference is the "
                        "grammar's own form (the pick's own answer, never "
                        "an address); an empty string names no edge. "
                        "Remedy: fix the value in the file.");
                const JsonValue& rad = fl.at("radius");
                if (!rad.is_number())
                    type_error("number for fillet \"radius\"", rad);
                const double r = rad.as_number();
                if (!std::isfinite(r) || !(r > 0.0))
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " fillet \"radius\" must be finite and > 0, got " +
                        std::to_string(r) +
                        " — a non-positive or non-finite ball radius "
                        "degenerates the rolling ball (the ADR-0029 "
                        "family, the typed value class). Remedy: fix the "
                        "value in the file.");
                recipe.radius = r;
                node.fillet = std::move(recipe);
            }
            doc.nodes.push_back(std::move(node));
            continue;
        }

        if (node.kind == scene::NodeKind::FilletMulti) {
            // v0.8.0 (G5 m5, ADR-0043 D6.5): the fillet
            // CONTEMPORANEA payload — the multi-edge recipe, the
            // EDGE→RADIUS MAP. The entries ride NAMED FIELDS (the
            // single's own two, one map over). No builder, no
            // params, no body, no operation, no mesh — the
            // representations never mix. THE VALUE CLASS is the
            // loader's (the same doctrine as the single's): the
            // entries array non-empty, each edge non-empty, each
            // radius finite and > 0, and THE MAP'S UNIQUENESS (the
            // same edge string twice is not a map) — corruption of
            // this class is a loud load error, never a default,
            // never a best-effort guess. THE ANGLES LAW and the
            // references' own aliveness are NOT the parse's to
            // judge: the law is read where the body is (the pass-2
            // machine — the visible refusal state — and the save
            // door's own reading), the dead reference is the Phase F
            // state the pass-2 answers.
            for (const char* leftover :
                 {"builder", "params", "body", "operation", "mesh",
                  "fillet"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        std::string("native format: node ") +
                        std::to_string(node.id) +
                        " is a \"fillet_multi\" node but carries a "
                        "non-multi field \"" + leftover +
                        "\" — the representations never mix (ADR-0002 "
                        "honest dispatch; the contemporanea's payload "
                        "is the edge->radius map alone)");
            {
                const JsonValue& fm = node_v.at("fillet_multi");
                if (!fm.is_object())
                    type_error("object for node \"fillet_multi\"", fm);
                const JsonValue& edges = fm.at("edges");
                if (!edges.is_array())
                    type_error("array for fillet_multi \"edges\"",
                               edges);
                if (edges.as_array().empty())
                    throw std::runtime_error(
                        "native format: node " +
                        std::to_string(node.id) +
                        " fillet_multi \"edges\" is empty — the "
                        "contemporanea consumes at least one spigolo "
                        "(the edge->radius map, one entry per "
                        "consumed edge). Remedy: fix the value in the "
                        "file.");
                brep::MultiFilletRecipe recipe{};
                recipe.entries.reserve(edges.as_array().size());
                for (const JsonValue& entry :
                     edges.as_array()) {
                    if (!entry.is_object())
                        type_error("object for fillet_multi entry",
                                   entry);
                    brep::MultiFilletEntry e{};
                    const JsonValue& edge = entry.at("edge");
                    if (!edge.is_string())
                        type_error("string for fillet_multi \"edge\"",
                                   edge);
                    e.edge_reference = edge.as_string();
                    if (e.edge_reference.empty())
                        throw std::runtime_error(
                            "native format: node " +
                            std::to_string(node.id) +
                            " fillet_multi \"edge\" is empty — the "
                            "reference is the grammar's own form (the "
                            "pick's own answer, never an address); an "
                            "empty string names no edge. Remedy: fix "
                            "the value in the file.");
                    const JsonValue& rad = entry.at("radius");
                    if (!rad.is_number())
                        type_error(
                            "number for fillet_multi \"radius\"", rad);
                    const double r = rad.as_number();
                    if (!std::isfinite(r) || !(r > 0.0))
                        throw std::runtime_error(
                            "native format: node " +
                            std::to_string(node.id) +
                            " fillet_multi \"radius\" must be finite "
                            "and > 0, got " + std::to_string(r) +
                            " — a non-positive or non-finite ball "
                            "radius degenerates the rolling ball (the "
                            "ADR-0029 family, the typed value class). "
                            "Remedy: fix the value in the file.");
                    e.radius = r;
                    recipe.entries.push_back(std::move(e));
                }
                for (std::size_t i = 0;
                     i < recipe.entries.size(); ++i)
                    for (std::size_t j = i + 1;
                         j < recipe.entries.size(); ++j)
                        if (recipe.entries[i].edge_reference ==
                            recipe.entries[j].edge_reference)
                            throw std::runtime_error(
                                "native format: node " +
                                std::to_string(node.id) +
                                " fillet_multi \"edges\" declares "
                                "the edge '" +
                                recipe.entries[i].edge_reference +
                                "' twice — the edge->radius map is a "
                                "MAP: one entry per spigolo, the "
                                "radius one field. Remedy: fix the "
                                "value in the file.");
                node.fillet_multi = std::move(recipe);
            }
            doc.nodes.push_back(std::move(node));
            continue;
        }

        if (node.kind == scene::NodeKind::Chamfer) {
            // v0.9.0 (G6 m5, ADR-0045 D7.1/D7.2): the chamfer payload.
            // The recipe rides NAMED FIELDS — the edge-reference as
            // the STRING verbatim (the grammar's own form, never an
            // address, never a dump), the setback its own TYPED
            // field. No builder, no params, no body, no operation,
            // no mesh: the representations never mix. The VALUE
            // class is the loader's (the same doctrine as the
            // fillet's): the edge non-empty, the setback finite and
            // > 0 — corruption of this class is a loud load error,
            // never a default, never a best-effort guess. The
            // REFERENCE's own class (dead or alive) is NOT the
            // loader's to judge: the recipe is the truth, the pass-2
            // re-materialization answers it (the visible refusal
            // state, the class-4 payload when the old tavola can
            // speak).
            for (const char* leftover :
                 {"builder", "params", "body", "operation", "mesh",
                  "fillet", "fillet_multi", "chamfer_multi"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        std::string("native format: node ") +
                        std::to_string(node.id) +
                        " is a \"chamfer\" node but carries a "
                        "non-chamfer field \"" + leftover +
                        "\" — the representations never mix (ADR-0002 "
                        "honest dispatch; a chamfer is an exact-side "
                        "feature, its payload is the recipe alone)");
            {
                const JsonValue& ch = node_v.at("chamfer");
                if (!ch.is_object())
                    type_error("object for node \"chamfer\"", ch);
                brep::ChamferRecipe recipe{};
                const JsonValue& edge = ch.at("edge");
                if (!edge.is_string())
                    type_error("string for chamfer \"edge\"", edge);
                recipe.edge_reference = edge.as_string();
                if (recipe.edge_reference.empty())
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " chamfer \"edge\" is empty — the reference is "
                        "the grammar's own form (the pick's own answer, "
                        "never an address); an empty string names no "
                        "edge. Remedy: fix the value in the file.");
                const JsonValue& sb = ch.at("setback");
                if (!sb.is_number())
                    type_error("number for chamfer \"setback\"", sb);
                const double d = sb.as_number();
                if (!std::isfinite(d) || !(d > 0.0))
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " chamfer \"setback\" must be finite and > 0, "
                        "got " + std::to_string(d) +
                        " — a non-positive or non-finite setback "
                        "degenerates the bevel plane (the typed value "
                        "class). Remedy: fix the value in the file.");
                recipe.setback = d;
                node.chamfer = std::move(recipe);
            }
            doc.nodes.push_back(std::move(node));
            continue;
        }

        if (node.kind == scene::NodeKind::ChamferMulti) {
            // v0.9.0 (G6 m5, ADR-0045 D7.1/D7.2): the chamfer
            // CONTEMPORANEA payload — the many-edge recipe, the
            // EDGE→SETBACK MAP. The entries ride NAMED FIELDS (the
            // single's own two, one map over). No builder, no
            // params, no body, no operation, no mesh — the
            // representations never mix. THE VALUE CLASS is the
            // loader's (the same doctrine as the single's): the
            // entries array non-empty, each edge non-empty, each
            // setback finite and > 0, and THE MAP'S UNIQUENESS (the
            // same edge string twice is not a map) — corruption of
            // this class is a loud load error, never a default,
            // never a best-effort guess. THE SETBACK LAW and the
            // references' own aliveness are NOT the parse's to
            // judge: the law is read where the body is (the pass-2
            // machine — the visible refusal state — and the save
            // door's own reading), the dead reference is the Phase F
            // state the pass-2 answers.
            for (const char* leftover :
                 {"builder", "params", "body", "operation", "mesh",
                  "fillet", "fillet_multi", "chamfer"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        std::string("native format: node ") +
                        std::to_string(node.id) +
                        " is a \"chamfer_multi\" node but carries a "
                        "non-multi field \"" + leftover +
                        "\" — the representations never mix (ADR-0002 "
                        "honest dispatch; the contemporanea's payload "
                        "is the edge->setback map alone)");
            {
                const JsonValue& cm = node_v.at("chamfer_multi");
                if (!cm.is_object())
                    type_error("object for node \"chamfer_multi\"", cm);
                const JsonValue& edges = cm.at("edges");
                if (!edges.is_array())
                    type_error("array for chamfer_multi \"edges\"",
                               edges);
                if (edges.as_array().empty())
                    throw std::runtime_error(
                        "native format: node " +
                        std::to_string(node.id) +
                        " chamfer_multi \"edges\" is empty — the "
                        "contemporanea consumes at least one spigolo "
                        "(the edge->setback map, one entry per "
                        "consumed edge). Remedy: fix the value in the "
                        "file.");
                brep::MultiChamferRecipe recipe{};
                recipe.entries.reserve(edges.as_array().size());
                for (const JsonValue& entry :
                     edges.as_array()) {
                    if (!entry.is_object())
                        type_error("object for chamfer_multi entry",
                                   entry);
                    brep::MultiChamferEntry e{};
                    const JsonValue& edge = entry.at("edge");
                    if (!edge.is_string())
                        type_error("string for chamfer_multi \"edge\"",
                                   edge);
                    e.edge_reference = edge.as_string();
                    if (e.edge_reference.empty())
                        throw std::runtime_error(
                            "native format: node " +
                            std::to_string(node.id) +
                            " chamfer_multi \"edge\" is empty — the "
                            "reference is the grammar's own form (the "
                            "pick's own answer, never an address); an "
                            "empty string names no edge. Remedy: fix "
                            "the value in the file.");
                    const JsonValue& sb = entry.at("setback");
                    if (!sb.is_number())
                        type_error(
                            "number for chamfer_multi \"setback\"", sb);
                    const double d = sb.as_number();
                    if (!std::isfinite(d) || !(d > 0.0))
                        throw std::runtime_error(
                            "native format: node " +
                            std::to_string(node.id) +
                            " chamfer_multi \"setback\" must be finite "
                            "and > 0, got " + std::to_string(d) +
                            " — a non-positive or non-finite setback "
                            "degenerates the bevel plane (the typed "
                            "value class). Remedy: fix the value in "
                            "the file.");
                    e.setback = d;
                    recipe.entries.push_back(std::move(e));
                }
                for (std::size_t i = 0;
                     i < recipe.entries.size(); ++i)
                    for (std::size_t j = i + 1;
                         j < recipe.entries.size(); ++j)
                        if (recipe.entries[i].edge_reference ==
                            recipe.entries[j].edge_reference)
                            throw std::runtime_error(
                                "native format: node " +
                                std::to_string(node.id) +
                                " chamfer_multi \"edges\" declares "
                                "the edge '" +
                                recipe.entries[i].edge_reference +
                                "' twice — the edge->setback map is a "
                                "MAP: one entry per spigolo, the "
                                "setback one field. Remedy: fix the "
                                "value in the file.");
                node.chamfer_multi = std::move(recipe);
            }
            doc.nodes.push_back(std::move(node));
            continue;
        }

        if (node.kind == scene::NodeKind::Cone) {
            // v0.10.0 (K1 m10, ADR-0046 D6): the cone payload — the
            // five-dash family's recipe, the serialization dash paid
            // as the ellipsoid paid its. The NAMED FIELDS
            // (base_radius, height), the VALUE class the loader's
            // (finite and > 0, the ADR-0029 family): corruption of
            // this class is a loud load error, never a default,
            // never a best-effort guess. No builder, no params, no
            // body, no operation, no mesh — the representations
            // never mix. The body is DERIVED state: the pass-2 tail
            // re-materializes it from the recipe (attach_cone),
            // deterministically.
            for (const char* leftover :
                 {"builder", "params", "body", "operation", "mesh"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        "native format: node " +
                        std::to_string(node.id) +
                        " is an \"cone\" node but carries a field \"" +
                        std::string(leftover) + "\" — the cone is a "
                        "primitive recipe; the representations never "
                        "mix (ADR-0046 D6).");
            const JsonValue& co = node_v.at("cone");
            if (!co.is_object())
                type_error("object for node \"cone\"", co);
            brep::ConeRecipe recipe{};
            if (const JsonValue* br = co.find("base_radius")) {
                if (!br->is_number())
                    type_error("number for cone base_radius", *br);
                recipe.base_radius = br->as_number();
            }
            if (const JsonValue* hh = co.find("height")) {
                if (!hh->is_number())
                    type_error("number for cone height", *hh);
                recipe.height = hh->as_number();
            }
            if (!(recipe.base_radius > 0.0) ||
                !std::isfinite(recipe.base_radius) ||
                !(recipe.height > 0.0) || !std::isfinite(recipe.height))
                throw std::runtime_error(
                    "native format: node " + std::to_string(node.id) +
                    " cone recipe: base_radius and height must be "
                    "finite and > 0 (base_radius=" +
                    std::to_string(recipe.base_radius) + ", height=" +
                    std::to_string(recipe.height) +
                    ") — the cone degenerates (the ADR-0029 family, "
                    "the typed value class).");
            node.cone = std::move(recipe);
            doc.nodes.push_back(std::move(node));
            continue;
        } else if (node.kind == scene::NodeKind::Sphere) {
            // v0.11.0 (K1 m11, ADR-0047 D1/D2): the exact sphere
            // payload — the FIRST FORMAT-BEARING CONSUMER's recipe,
            // the last census dash paid as the cone paid its. The
            // NAMED FIELD (radius), the VALUE class the loader's
            // (finite and > 0, the ADR-0029 family): corruption of
            // this class is a loud load error, never a default,
            // never a best-effort guess. NO builder, no params, no
            // body, no operation, no mesh — the representations
            // never mix (the registry's "sphere" SDF tag lives in
            // the BUILDER field of SDF nodes, a vocabulary this
            // branch never reads). The body is DERIVED state: the
            // pass-2 tail re-materializes it from the recipe
            // (attach_sphere), deterministically.
            for (const char* leftover :
                 {"builder", "params", "body", "operation", "mesh"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        "native format: node " +
                        std::to_string(node.id) +
                        " is an \"sphere\" node but carries a field \"" +
                        std::string(leftover) + "\" — the exact sphere "
                        "is a primitive recipe; the representations "
                        "never mix (ADR-0047 D1).");
            const JsonValue& sp = node_v.at("sphere");
            if (!sp.is_object())
                type_error("object for node \"sphere\"", sp);
            brep::SphereRecipe recipe{};
            if (const JsonValue* rr = sp.find("radius")) {
                if (!rr->is_number())
                    type_error("number for sphere radius", *rr);
                recipe.radius = rr->as_number();
            }
            if (!(recipe.radius > 0.0) ||
                !std::isfinite(recipe.radius))
                throw std::runtime_error(
                    "native format: node " + std::to_string(node.id) +
                    " sphere recipe: the radius must be "
                    "finite and > 0 (radius=" +
                    std::to_string(recipe.radius) +
                    ") — the surface degenerates (the ADR-0029 "
                    "family, the typed value class).");
            node.sphere = std::move(recipe);
            doc.nodes.push_back(std::move(node));
            continue;
        } else if (node.kind == scene::NodeKind::Ellipsoid) {
            // v0.7.0 (K1 m3, ADR-0042 D6): the ellipsoid payload — the
            // exact-side PRIMITIVE's recipe, the sphere's debt paid as
            // a pattern. The NAMED FIELDS (the semiaxes), the VALUE
            // class the loader's (finite and > 0, the ADR-0029
            // family): corruption of this class is a loud load error,
            // never a default, never a best-effort guess. No builder,
            // no params, no body, no operation, no mesh — the
            // representations never mix. The body is DERIVED state:
            // the pass-2 tail re-materializes it from the recipe
            // (attach_ellipsoid), deterministically.
            for (const char* leftover :
                 {"builder", "params", "body", "operation", "mesh"})
                if (node_v.find(leftover))
                    throw std::runtime_error(
                        std::string("native format: node ") +
                        std::to_string(node.id) + " is an \"ellipsoid\" "
                        "node but carries a non-ellipsoid field \"" +
                        leftover + "\" — the representations never mix "
                        "(ADR-0002 honest dispatch; the primitive's "
                        "payload is the recipe alone)");
            {
                const JsonValue& el = node_v.at("ellipsoid");
                if (!el.is_object())
                    type_error("object for node \"ellipsoid\"", el);
                brep::EllipsoidRecipe recipe{};
                const JsonValue& a = el.at("equatorial_radius");
                if (!a.is_number())
                    type_error("number for ellipsoid "
                               "\"equatorial_radius\"", a);
                const JsonValue& c = el.at("polar_semiaxis");
                if (!c.is_number())
                    type_error("number for ellipsoid "
                               "\"polar_semiaxis\"", c);
                recipe.equatorial_radius = a.as_number();
                recipe.polar_semiaxis = c.as_number();
                const bool bad_a = !std::isfinite(recipe.equatorial_radius) ||
                                   !(recipe.equatorial_radius > 0.0);
                const bool bad_c = !std::isfinite(recipe.polar_semiaxis) ||
                                   !(recipe.polar_semiaxis > 0.0);
                if (bad_a || bad_c)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " ellipsoid semiaxes must be finite and > 0 "
                        "(equatorial_radius=" +
                        std::to_string(recipe.equatorial_radius) +
                        ", polar_semiaxis=" +
                        std::to_string(recipe.polar_semiaxis) +
                        ") — a non-positive or non-finite semiaxis "
                        "degenerates the surface (the ADR-0029 family, "
                        "the typed value class). Remedy: fix the values "
                        "in the file.");
                node.ellipsoid = std::move(recipe);
            }
            doc.nodes.push_back(std::move(node));
            continue;
        }

        if (const JsonValue* builder = node_v.find("builder")) {
            if (!builder->is_string()) type_error("string for node \"builder\"", *builder);
            node.builder = builder->as_string();
        }

        if (const JsonValue* params = node_v.find("params"))
            node.params = json_to_params(*params);

        // Re-wire the parametric factory from the persisted builder tag so
        // post-load editing works through the kernel API (set_node_param
        // rebuilds the body and flags mesh_dirty). The builders themselves
        // live in scene/builders.hpp (single source); unknown tags
        // deliberately leave the node non-parametric (tolerant load path).
        if (const scene::BuilderSpec* spec = scene::find_builder(node.builder))
            node.factory = spec->factory();

        // v0.3.0 (ADR-0027 D4) — the operation recipe (optional). The
        // recipe is parsed HERE (pass 1); reference validation and
        // re-materialization run in pass 2 below, once every node is
        // known. "operand_missing" is NEVER read from the file — it is
        // derived state, recomputed by the pass.
        if (const JsonValue* op_v = node_v.find("operation")) {
            if (!op_v->is_object())
                type_error("object for node \"operation\"", *op_v);
            scene::OperationRecipe recipe;

            const JsonValue& type_v = op_v->at("type");
            if (!type_v.is_string())
                type_error("string for operation \"type\"", type_v);
            const std::string type = type_v.as_string();
            if (type == "subtract") {
                recipe.type = scene::OperationType::Subtract;
            } else if (type == "extrude") {
                // v0.4.0 (ADR-0030 D4). Same anachronism rule as the
                // sketch payload: no pre-0.4 writer ever emitted an
                // extrude recipe (they refused loudly).
                if (file_version.major == 0 && file_version.minor < 4)
                    throw std::runtime_error(
                        "native format: node " + std::to_string(node.id) +
                        " carries an \"extrude\" recipe but the file "
                        "declares " + version_to_string(file_version) +
                        " — extrude recipes are the v0.4.0 payload "
                        "(ADR-0030 D4) and no " +
                        version_to_string(file_version) +
                        " writer ever emitted one: the file is not what "
                        "its version claims");
                recipe.type = scene::OperationType::Extrude;
            } else {
                throw std::runtime_error(
                    "native format: node " + std::to_string(node.id) +
                    " has an unknown operation type \"" + type +
                    "\" (this build reads \"subtract\" and \"extrude\"; "
                    "the file was likely written by a newer CAD_0 version "
                    "— ADR-0027 D4 / ADR-0030 D4)");
            }

            const auto operand_id =
                [&node](const JsonValue& v, const char* field) -> std::uint32_t {
                    if (!v.is_number())
                        type_error(std::string("number for operation \"") +
                                   field + "\"", v);
                    const double d = v.as_number();
                    if (!(d >= 0.0) || d != std::floor(d) ||
                        d > static_cast<double>(
                            std::numeric_limits<std::uint32_t>::max()))
                        throw std::runtime_error(
                            "native format: node " +
                            std::to_string(node.id) + " operation \"" +
                            field + "\" must be a non-negative integer "
                            "(got " + std::to_string(d) + ")");
                    return static_cast<std::uint32_t>(d);
                };
            if (recipe.type == scene::OperationType::Subtract) {
                recipe.target = operand_id(op_v->at("target"), "target");
                recipe.tool = operand_id(op_v->at("tool"), "tool");

                // Offsets live under "params" (the ADR-0027 D4 shape);
                // each defaults to 0 when absent (the same field tolerance
                // PATCH files rely on — a writer always emits all three).
                if (const JsonValue* prm = op_v->find("params")) {
                    if (!prm->is_object())
                        type_error("object for operation \"params\"", *prm);
                    if (const JsonValue* v = prm->find("offset_x"))
                        recipe.offset_x =
                            static_cast<float>(require_number(*v, "offset_x"));
                    if (const JsonValue* v = prm->find("offset_y"))
                        recipe.offset_y =
                            static_cast<float>(require_number(*v, "offset_y"));
                    if (const JsonValue* v = prm->find("offset_z"))
                        recipe.offset_z =
                            static_cast<float>(require_number(*v, "offset_z"));
                }
            } else {
                // Extrude (v0.4.0, ADR-0030 D4): the recipe's own fields —
                // { "sketch": 12, "params": { "distance": 2.0,
                // "direction": 1 } }. The parameter class mirrors the
                // kernel's own construction checks (SlabZ): distance
                // finite and > 0, direction exactly ±1 — corruption of
                // this class is a loud load error, never a default.
                recipe.sketch = operand_id(op_v->at("sketch"), "sketch");
                if (const JsonValue* prm = op_v->find("params")) {
                    if (!prm->is_object())
                        type_error("object for operation \"params\"", *prm);
                    if (const JsonValue* v = prm->find("distance")) {
                        const double d = require_number(*v, "distance");
                        const float f = static_cast<float>(d);
                        // The FLOAT is the stored class: a huge-but-finite
                        // double (1e300) overflows the cast to infinity —
                        // caught here, never left to the kernel.
                        if (!std::isfinite(f) || f <= 0.0f)
                            throw std::runtime_error(
                                "native format: node " +
                                std::to_string(node.id) +
                                " operation \"distance\" must be finite and "
                                "> 0, got " + std::to_string(d) +
                                " — a non-positive or non-finite extrusion "
                                "distance degenerates the slab (the "
                                "ADR-0029 family). Remedy: fix the value "
                                "in the file.");
                        recipe.distance = f;
                    }
                    if (const JsonValue* v = prm->find("direction")) {
                        const double d = require_number(*v, "direction");
                        if (d != 1.0 && d != -1.0)
                            throw std::runtime_error(
                                "native format: node " +
                                std::to_string(node.id) +
                                " operation \"direction\" must be +1 or -1 "
                                "(±Z), got " + std::to_string(d) +
                                " — the MVP extrudes along the world Z axis "
                                "only (ADR-0030 D2). Remedy: fix the value "
                                "in the file.");
                        recipe.direction = static_cast<int>(d);
                    }
                }
            }
            node.operation = recipe;
        }

        node.body = sdf::SDFBody(deserialize_node_impl(node_v.at("body"), 0));
        doc.nodes.push_back(std::move(node));
    }

    // ---- Pass 2 (ADR-0027 D4): validate the operation DAG over the
    // FULL node list, then re-materialize. Self-references and cycles
    // are structural corruption — explicit load errors (the load stays
    // transactional: nothing was installed yet). A missing operand is
    // NOT corruption: the node keeps its file body and enters the
    // visible error state; a present operand re-materializes the body
    // from the recipe (deterministic — catches stale caches).
    {
        bool has_ops = false;
        for (const auto& n : doc.nodes)
            if (n.operation || n.fillet || n.fillet_multi ||
                n.ellipsoid || n.chamfer || n.chamfer_multi ||
                n.cone || n.sphere) {
                has_ops = true;
                break;
            }
        if (has_ops) {
            for (const auto& n : doc.nodes) {
                if (!n.operation) continue;
                // The self-reference pre-check, over the RECIPE'S ROLE
                // LIST (the D2 generalization — an Extrude referencing
                // itself as its own sketch is caught here, exactly as a
                // Subtract referencing itself as its own target).
                const auto roles = scene::recipe_roles(*n.operation);
                for (std::size_t role = 0; role < roles.size(); ++role)
                    if (roles[role] == n.id)
                        throw std::runtime_error(
                            "native format: node " + std::to_string(n.id) +
                            " operation references ITSELF (" +
                            scene::recipe_role_name(*n.operation, role) +
                            " == own id) — structurally corrupt "
                            "(ADR-0027 D2)");
                // The operand-KIND check (ADR-0002 honest dispatch): an
                // operand of the wrong kind is structurally corrupt in
                // the same family as a self-reference — no writer can
                // produce it (creation validates kinds; a node's kind
                // never mutates). The materializer would read the wrong
                // payload (an empty body, an empty chain list) and
                // either crash or lie: refuse before that, by role.
                for (std::size_t role = 0; role < roles.size(); ++role) {
                    const scene::SceneNode* operand = nullptr;
                    for (const auto& cand : doc.nodes)
                        if (cand.id == roles[role]) { operand = &cand; break; }
                    if (operand == nullptr) continue; // dangling: the
                        // visible state, judged by the rebuild pass —
                        // the KIND of an absent operand is unknowable.
                    if (operand->kind !=
                        scene::recipe_operand_kind(*n.operation, role))
                        throw std::runtime_error(
                            "native format: node " + std::to_string(n.id) +
                            " operation operand " +
                            std::to_string(roles[role]) + " (role " +
                            scene::recipe_role_name(*n.operation, role) +
                            ") must be a " +
                            scene::node_kind_name(
                                scene::recipe_operand_kind(*n.operation, role)) +
                            "-kind node — structurally corrupt (ADR-0002 "
                            "honest dispatch: the materializer would read "
                            "the wrong payload)");
                }
            }
            scene::rebuild_document_operations(doc.nodes);
        }
    }

    // camera (optional — default if absent).
    if (const JsonValue* cam = root.find("camera"))
        doc.camera = json_to_camera(*cam);

    // The full decoded library travels with the document: referenced
    // entries back the scene nodes; unreferenced entries (e.g. the
    // golden file's) survive for byte-identical re-serialization.
    doc.meshes = std::move(mesh_library);

    return doc;
}

ParsedDocument parse_document(std::string_view text) {
    // JSON-only entry point. A document that carries mesh blobs is
    // rejected explicitly: the geometry lives in the file's blob section,
    // not in the text — silently returning header-only meshes (empty
    // geometry) would be a data-loss footgun (ADR-0007a).
    {
        const JsonValue root = json::JsonValue::parse(text);
        if (const JsonValue* meshes_v = root.find("meshes");
            meshes_v && meshes_v->is_array() && !meshes_v->as_array().empty())
            throw std::runtime_error(
                "native format: document carries " +
                std::to_string(meshes_v->as_array().size()) +
                " mesh blob(s); the geometry lives in the file's blob "
                "section, not in the JSON text — use load_file() "
                "(ADR-0007a)");
    }
    return parse_document(text, {});
}

void install_document(scene::Scene& s, ParsedDocument&& doc) {
    s.clear();
    for (auto& node : doc.nodes)
        s.restore_node(std::move(node));
    s.set_next_id(doc.next_id);
    // NOTE (ADR-0007a): doc.meshes — the decoded mesh library — is NOT
    // consumed here in the format layer. The scene layer wires
    // "mesh"-kind nodes to these entries by blob id (see the import
    // feature); callers that need the meshes keep the ParsedDocument.
}

void save_file(const std::filesystem::path& path,
               const scene::Scene& s, const NativeCamera& cam,
               const std::vector<DocumentMesh>& extra_meshes) {
    // Two blocks, one file (ADR-0007a): the JSON document (structure +
    // blob headers) and the blob section (payloads, packed back-to-back
    // in "meshes" array order). collect_document_meshes(s, extra) is the
    // single source of that order — serialize_document performs the
    // SAME collect for its headers, so the JSON offsets and this loop
    // agree by construction (both start from the scene + the SAME extra
    // entries; passing the already-collected list here would double the
    // scene entries and trip the duplicate-id guard).
    const std::vector<DocumentMesh> meshes =
        collect_document_meshes(s, extra_meshes);
    const std::string json_text = serialize_document(s, cam, extra_meshes);
    std::string blob_section;
    for (const auto& dm : meshes)
        blob_section += encode_blob_raw(dm.mesh);
    const std::string file = build_container(json_text, blob_section);

    const std::filesystem::path tmp = path.string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out)
            throw std::runtime_error("native format: cannot open \"" + tmp.string() +
                                     "\" for writing");
        out.write(file.data(), static_cast<std::streamsize>(file.size()));
        out.flush();
        if (!out) {
            out.close();
            std::error_code ec;
            std::filesystem::remove(tmp, ec);
            throw std::runtime_error("native format: failed writing \"" + tmp.string() + "\"");
        }
#ifndef _WIN32
        // Durability: fsync before rename so a crash never leaves a
        // half-written file at the final path. (POSIX; skipped on Windows.)
        if (FILE* f = std::fopen(tmp.string().c_str(), "rb")) {
            ::fsync(::fileno(f));
            std::fclose(f);
        }
#endif
    }
    // Atomic replace (rename is atomic on POSIX).
    std::error_code ec;
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        throw std::runtime_error("native format: cannot replace \"" + path.string() +
                                 "\": " + ec.message());
    }
}

ParsedDocument load_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in)
        throw std::runtime_error("native format: cannot open \"" + path.string() +
                                 "\" for reading");
    std::ostringstream ss;
    ss << in.rdbuf();
    if (in.bad())
        throw std::runtime_error("native format: I/O error reading \"" + path.string() + "\"");
    const std::string bytes = ss.str();

    // Framing auto-detection (ADR-0007a), checked BEFORE any parsing:
    //   1. CAD0BLOB magic -> v0.2.0 binary container;
    //   2. leading '{'   -> legacy v0.1.0 pure-JSON (migrator path);
    //   3. anything else -> explicit "not a CAD_0 document" error.
    if (has_container_magic(bytes)) {
        const ContainerParts parts = split_container(bytes);
        return parse_document(parts.json_text, parts.blob_section);
    }
    if (!bytes.empty() && bytes.front() == '{')
        return parse_document(bytes); // legacy pure-JSON v0.1.0

    std::string first_byte = "<none: empty file>";
    if (!bytes.empty()) {
        char buf[8];
        std::snprintf(buf, sizeof(buf), "0x%02X",
                      static_cast<unsigned>(static_cast<unsigned char>(bytes.front())));
        first_byte = buf;
    }
    throw std::runtime_error(
        "native format: cannot open \"" + path.string() +
        "\": not a CAD_0 native document — expected the CAD0BLOB container "
        "or a legacy JSON document (first byte is " + first_byte + ")");
}

} // namespace CAD_0::io::native
