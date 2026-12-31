// bindings/python/src/scene_bindings.cpp
//
// Python bindings for the Scene class, OrbitCamera, and CommandStack.
//
#include <nanobind/nanobind.h>
#include <nanobind/ndarray.h>
#include <nanobind/stl/string.h>
#include <nanobind/stl/function.h>
#include <nanobind/stl/pair.h>
#include <nanobind/stl/unique_ptr.h>
#include <nanobind/stl/tuple.h>
#include <nanobind/stl/vector.h>

#include "CAD_0/scene/scene.hpp"
#include "CAD_0/scene/builders.hpp"
#include "CAD_0/scene/operations.hpp"
#include "CAD_0/viewport/camera.hpp"
#include "CAD_0/viewport/command_stack.hpp"
#include "CAD_0/sdf/primitives.hpp"
#include "CAD_0/sdf/operators.hpp"
#include "CAD_0/sdf/transforms.hpp"
#include "CAD_0/sdf/sketch_entities.hpp"
#include "CAD_0/sdf/sketch_profile.hpp"
#include "CAD_0/sdf/sketch_solver.hpp"
#include "CAD_0/sdf/sketch_inference.hpp"
#include "CAD_0/brep/topology.hpp"
#include "CAD_0/math/vec.hpp"
#include "CAD_0/math/quat.hpp"

#include <tuple>

namespace nb = nanobind;
using namespace CAD_0;

namespace {

// 2-tuple -> Vec2f for the sketch entity factories (Vec2f is not a
// bound class; the canvas authors entities in plain (x, y) tuples).
math::Vec2f as_vec2(const std::tuple<float, float>& t) {
    return math::Vec2f{std::get<0>(t), std::get<1>(t)};
}
nb::tuple vec2_to_tuple(const math::Vec2f& p) {
    return nb::make_tuple(p.x, p.y);
}
// The sketch recipe's double storage (S13): Python floats cross as
// doubles — no float32 narrowing at the binding.
math::Vec2d as_vec2d(const std::tuple<double, double>& t) {
    return math::Vec2d{std::get<0>(t), std::get<1>(t)};
}
nb::tuple vec2d_to_tuple(const math::Vec2d& p) {
    return nb::make_tuple(p.x, p.y);
}

// The recipe as a plain dict — the subtract's shape (Phase F) or the
// extrude's (ADR-0030 D2), dispatched on the type. Read-only from
// Python: edits go through the scene entries (the recipe and the body
// never drift apart).
nb::dict operation_to_dict(const scene::OperationRecipe& r) {
    nb::dict d;
    if (r.type == scene::OperationType::Extrude) {
        d["type"] = "extrude";
        d["sketch"] = r.sketch;
        d["distance"] = r.distance;
        d["direction"] = r.direction;
    } else {
        d["type"] = "subtract";
        d["target"] = r.target;
        d["tool"] = r.tool;
        d["offset_x"] = r.offset_x;
        d["offset_y"] = r.offset_y;
        d["offset_z"] = r.offset_z;
    }
    return nb::dict(d);
}

} // namespace

void bind_scene(nb::module_& m) {
    auto scene_mod = m.def_submodule("scene", "Scene management");

    // SceneChange enum
    nb::enum_<scene::SceneChange>(scene_mod, "SceneChange")
        .value("NodeAdded", scene::SceneChange::NodeAdded)
        .value("NodeRemoved", scene::SceneChange::NodeRemoved)
        .value("NodeModified", scene::SceneChange::NodeModified)
        .value("NodeVisibilityChanged", scene::SceneChange::NodeVisibilityChanged)
        .value("SceneCleared", scene::SceneChange::SceneCleared);

    // SceneNode — readable view; `body` and `mesh_dirty` are writable so the
    // UI can rebuild a node's SDF interactively (Bug 1 fix: assigning to a
    // read-only property raised "AttributeError: property of 'SceneNode'
    // object has no setter" and killed the app during parameter editing).
    nb::class_<scene::SceneNode>(scene_mod, "SceneNode")
        .def_ro("id", &scene::SceneNode::id)
        // `name` is writable (ADR-0027 D5): the subtract command names
        // its node after its operands ("Subtract (Box#1 - Cylinder#2)")
        // so the row, the file and the Debug report all identify what
        // was subtracted.
        .def_rw("name", &scene::SceneNode::name)
        .def_ro("visible", &scene::SceneNode::visible)
        // Node kind (ADR-0002 honest dispatch): "sdf", "mesh" or
        // "sketch". Python code that assumes an SDF body MUST check
        // this first — a Mesh node has no body to evaluate, a Sketch
        // node is 2D data with no body and no mesh at all.
        .def_prop_ro("kind", [](const scene::SceneNode& n) {
            return scene::node_kind_name(n.kind);
        })
        // Mesh-kind payload: THE geometry (imported STL/OBJ).
        .def_prop_ro("mesh", [](const scene::SceneNode& n) -> const sdf::TriangleMesh& {
            return n.mesh;
        }, nb::rv_policy::reference_internal)
        .def_rw("mesh_dirty", &scene::SceneNode::mesh_dirty)
        .def_prop_rw("body",
            [](const scene::SceneNode& n) -> const sdf::SDFBody& {
                return n.body;
            },
            [](scene::SceneNode& n, const sdf::SDFBody& b) {
                // Sdf-kind only: assigning an SDF body to a Mesh node is
                // a category error (the node would claim BOTH
                // representations — exactly the ambiguity ADR-0002
                // forbids). Fail loudly instead of corrupting the node.
                if (n.kind == scene::NodeKind::Mesh)
                    throw std::runtime_error(
                        "SceneNode.body: cannot assign an SDF body to a "
                        "\"mesh\"-kind node — the node's geometry is its "
                        "imported TriangleMesh payload (ADR-0002)");
                // Deep-clone the incoming tree (SDFBody copy ctor clones the
                // subtree) and flag the cached mesh for re-tessellation.
                n.body = b;
                n.mesh_dirty = true;
            },
            nb::rv_policy::reference_internal)
        // The mesh every consumer (viewport, export) sees: the
        // tessellation cache for Sdf nodes, THE geometry for Mesh
        // nodes (display_mesh() dispatch — see scene.hpp).
        .def_prop_ro("cached_mesh", [](const scene::SceneNode& n) -> const sdf::TriangleMesh& {
            return n.display_mesh();
        }, nb::rv_policy::reference_internal)
        .def("rebuild_body", &scene::SceneNode::rebuild_body)
        .def("set_param", [](scene::SceneNode& n, const std::string& key, float v) {
            n.set_param(key, v);
        }, nb::arg("key"), nb::arg("value"))
        // Builder tag + params — the editing metadata persisted by the
        // native format (ADR-0007). `builder` names the registered
        // NodeBuilder (e.g. "sphere"); `params` round-trips through
        // save/load so the property panel keeps working after a reopen.
        .def_rw("builder", &scene::SceneNode::builder)
        .def_prop_ro("params", [](const scene::SceneNode& n) {
            nb::dict out;
            for (const auto& [key, value] : n.params) {
                if (auto* f = std::get_if<float>(&value)) out[key.c_str()] = *f;
                else if (auto* s = std::get_if<std::string>(&value)) out[key.c_str()] = *s;
                else if (auto* b = std::get_if<bool>(&value)) out[key.c_str()] = *b;
            }
            return out;
        })
        .def("set_params", [](scene::SceneNode& n, const nb::dict& d) {
            for (auto [k, v] : d) {
                const std::string key = nb::cast<std::string>(k);
                if (nb::isinstance<nb::float_>(v) || nb::isinstance<nb::int_>(v))
                    n.params[key] = static_cast<float>(nb::cast<double>(v));
                else if (nb::isinstance<nb::str>(v))
                    n.params[key] = nb::cast<std::string>(v);
                else if (nb::isinstance<nb::bool_>(v))
                    n.params[key] = nb::cast<bool>(v);
                else
                    throw std::runtime_error("param \"" + key +
                                             "\" must be number, string or bool");
            }
        }, nb::arg("params"))
        // ---- Operation provenance (Phase F, ADR-0027 D2; ADR-0030 D2) ----
        // The recipe as a plain dict (None when the node is not an
        // operation): subtract -> {"type": "subtract", "target": id,
        // "tool": id, "offset_x"/"offset_y"/"offset_z": float};
        // extrude -> {"type": "extrude", "sketch": id, "distance":
        // float, "direction": ±1}. Read-only from Python: edits go
        // through the Scene entries (which re-materialize through the
        // DAG pass — the recipe and the body never drift apart).
        .def_prop_ro("operation", [](const scene::SceneNode& n) -> nb::object {
            if (!n.operation) return nb::none();
            return nb::object(operation_to_dict(*n.operation));
        })
        // The visible dangling state: an operand was deleted; the node
        // keeps its last materialized body and reports the error
        // (Scene.operation_error carries the actionable message).
        .def_ro("operand_missing", &scene::SceneNode::operand_missing)
        // The visible PENDING state (ADR-0030 D2 revision 1): the
        // sketch operand exists but its profile does not certify (an
        // edit opened the chain). The last materialized body is kept;
        // Scene.operation_error carries the certificate's message.
        .def_ro("operation_pending", &scene::SceneNode::operation_pending)
        // ---- The exact side (G1 unit 3, ADR-0032 D6) ------------------
        // The extrude node's exact B-Rep materialization — the
        // HybridBody's B-Rep member (bridge tolerance 0: the same
        // solid, dual NATIVE materializations). None for every other
        // node and for the out-of-class profiles (a hole-side arc),
        // whose actionable reason `hybrid_refusal` carries. The
        // returned handle is the SAME opaque BRepBody type the
        // bridge returns: inspect it with CAD_0.brep.face_count /
        // CAD_0.brep.face_query — the unit-2 query surface reads the
        // prism's faces, loops and p-curves end-to-end from Python.
        .def_prop_ro("exact_brep",
            [](const scene::SceneNode& n) -> const brep::BRepBody* {
                if (n.fillet_body != nullptr)
                    return n.fillet_body.get();
                return n.hybrid ? n.hybrid->brep.get() : nullptr;
            },
            nb::rv_policy::reference_internal,
            "The node's exact B-Rep (an opaque CAD_0.bridge.BRepBody) "
            "or None. Present for extrude operations whose profile "
            "is inside the exact class AND for fillet features "
            "(their materialized body — the chain's current state, "
            "m6-correttiva-ter; a refused re-run keeps the last "
            "good body); inspect via CAD_0.brep.face_query.")
        .def_prop_ro("hybrid_refusal",
            [](const scene::SceneNode& n) {
                return n.hybrid_refusal;
            },
            "The actionable reason the exact B-Rep refused to\n"
            "materialize (empty string when it did not): the honest\n"
            "absence record — the SDF display path always stands.")
        // ---- The fillet feature (G2-u3 m4, ADR-0039 D6 rung 4) ------
        // The exact side's first scene-side feature: the RECIPE rides
        // the node (the edge-reference STRING verbatim + the radius
        // its typed field, named fields, never a raw struct), the
        // materialized body is DERIVED state (inspect it with
        // CAD_0.brep.face_count / face_query — the m3 golden's own
        // surface), the refusal is the honest absence record (the
        // class-4 payload verbatim when the reference died).
        .def_prop_ro("fillet_edge",
            [](const scene::SceneNode& n) {
                return n.fillet ? n.fillet->edge_reference : std::string{};
            },
            "The recipe's edge-reference, the STRING verbatim (the\n"
            "grammar's own form, character for character) — empty for\n"
            "non-fillet nodes.")
        .def_prop_ro("sphere_radius",
            [](const scene::SceneNode& n) {
                return n.sphere ? n.sphere->radius : 0.0;
            },
            "The exact sphere primitive's recipe radius (K1 m11,\n"
            "ADR-0047) — the authored parameter, ONE named field.\n"
            "0.0 for non-sphere nodes (the registry's 'sphere' SDF\n"
            "tag lives in builder+params, never here — the two\n"
            "vocabularies never meet, ADR-0047 D1).")
        .def_prop_ro("cone_base_radius",
            [](const scene::SceneNode& n) {
                return n.cone ? n.cone->base_radius : 0.0;
            },
            "The exact cone primitive's recipe base radius (K1 m12,\n"
            "ADR-0048 D2 — the authored parameter, with the height\n"
            "the recipe's two named fields). 0.0 for non-cone nodes.")
        .def_prop_ro("cone_height",
            [](const scene::SceneNode& n) {
                return n.cone ? n.cone->height : 0.0;
            },
            "The exact cone primitive's recipe height (K1 m12,\n"
            "ADR-0048 D2). 0.0 for non-cone nodes.")
        .def_prop_ro("ellipsoid_equatorial",
            [](const scene::SceneNode& n) {
                return n.ellipsoid ? n.ellipsoid->equatorial_radius
                                   : 0.0;
            },
            "The exact ellipsoid primitive's equatorial semiaxis (K1\n"
            "m12, ADR-0048 D2 — with the polar the recipe's two\n"
            "named fields, ADR-0042 D6). 0.0 for non-ellipsoid nodes.")
        .def_prop_ro("ellipsoid_polar",
            [](const scene::SceneNode& n) {
                return n.ellipsoid ? n.ellipsoid->polar_semiaxis
                                   : 0.0;
            },
            "The exact ellipsoid primitive's polar semiaxis (K1 m12,\n"
            "ADR-0048 D2). 0.0 for non-ellipsoid nodes.")
        .def_prop_ro("cone_brep",
            [](const scene::SceneNode& n) -> const brep::BRepBody* {
                return n.cone_body.get();
            },
            nb::rv_policy::reference_internal,
            "The exact cone primitive's materialized body (K1 m10\n"
            "born, K1 m12 exposed — the panel's own door): an opaque\n"
            "CAD_0.bridge.BRepBody or None; inspect via\n"
            "CAD_0.brep.face_query. Re-materialized from the recipe\n"
            "at creation, at the load's pass 2 and at the silent\n"
            "recipe edits (attach_cone — ONE definition).")
        .def_prop_ro("ellipsoid_brep",
            [](const scene::SceneNode& n) -> const brep::BRepBody* {
                return n.ellipsoid_body.get();
            },
            nb::rv_policy::reference_internal,
            "The exact ellipsoid primitive's materialized body (K1 m3\n"
            "born, K1 m12 exposed): an opaque CAD_0.bridge.BRepBody\n"
            "or None; inspect via CAD_0.brep.face_query.\n"
            "Re-materialized from the recipe at creation, at the\n"
            "load's pass 2 and at the silent recipe edits\n"
            "(attach_ellipsoid — ONE definition).")
        .def_prop_ro("fillet_radius",
            [](const scene::SceneNode& n) {
                return n.fillet ? n.fillet->radius : 0.0;
            },
            "The recipe's radius (the ball radius r, its own typed\n"
            "field). 0.0 for non-fillet nodes.")
        .def_prop_ro("fillet_operand_id",
            [](const scene::SceneNode& n) {
                return n.fillet_operand_id;
            },
            "The scene id of the operand node the recipe consumed —\n"
            "the discovery's own answer, lodged beside the body\n"
            "(derived state: re-discovered at load, never serialized).\n"
            "0 for non-fillet nodes and refusals before the find.")
        .def_prop_ro("fillet_brep",
            [](const scene::SceneNode& n) -> const brep::BRepBody* {
                return n.fillet_body.get();
            },
            nb::rv_policy::reference_internal,
            "The fillet's materialized exact body (an opaque\n"
            "CAD_0.bridge.BRepBody) or None — the last good body kept\n"
            "when the re-run refused; inspect via CAD_0.brep.face_query.")
        .def_prop_ro("sphere_brep",
            [](const scene::SceneNode& n) -> const brep::BRepBody* {
                return n.sphere_body.get();
            },
            nb::rv_policy::reference_internal,
            "The exact sphere primitive's materialized body (K1 m11,\n"
            "ADR-0047 — an opaque CAD_0.bridge.BRepBody) or None;\n"
            "inspect via CAD_0.brep.face_query. Re-materialized from\n"
            "the recipe at creation, at the load's pass 2 and at the\n"
            "silent radius edit (attach_sphere — ONE definition).")
        .def_prop_ro("fillet_refusal",
            [](const scene::SceneNode& n) {
                return n.fillet_refusal;
            },
            "The actionable reason the fillet's re-run refused (empty\n"
            "string when it did not): the class-4 payload verbatim —\n"
            "what died, why, the remedy — never a mute 'not found'.")
        // ---- The contemporanea's recipe surface (G5 m5) --------------
        // The multi recipe read as VALUES: the entries list (the
        // edge-reference STRING verbatim + the radius, one pair per
        // consumed spigolo, the authored order) and the uniform
        // radius the panel edits (the FIRST entry's own — the
        // uniform edit's subject, the set_fillet_multi_radius door).
        .def_prop_ro("fillet_multi_entries",
            [](const scene::SceneNode& n) {
                std::vector<std::pair<std::string, double>> out;
                if (n.fillet_multi)
                    for (const brep::MultiFilletEntry& e :
                         n.fillet_multi->entries)
                        out.emplace_back(e.edge_reference, e.radius);
                return out;
            },
            "The contemporanea's entries — a list of (edge, radius)\n"
            "pairs, the references the grammar's own form verbatim,\n"
            "the authored order (the vertical passage replays in it).\n"
            "Empty for non-multi nodes.")
        .def_prop_ro("fillet_multi_radius",
            [](const scene::SceneNode& n) {
                if (!n.fillet_multi ||
                    n.fillet_multi->entries.empty())
                    return 0.0;
                return n.fillet_multi->entries.front().radius;
            },
            "The uniform radius edit's subject: the FIRST entry's\n"
            "radius (0.0 for non-multi nodes). The uniform edit\n"
            "(set_fillet_multi_radius) sets EVERY entry to the same\n"
            "value — the authored map's mixed radii (the partial\n"
            "world of D7.3) are the file's own; the editor speaks\n"
            "the uniform contract.")
        // ---- The chamfer feature's recipe surface (G6 m6, ADR-0045
        // D7.4 — the picker and the bindings this morse's own door).
        // The RECIPE rides the node as named fields (the
        // edge-reference STRING verbatim + the setback its own
        // typed field), the materialized body is DERIVED state
        // (chamfer_brep — the chain's current state, a refused
        // re-run keeps the last good body), the refusal the honest
        // absence record, the operand the discovery's own answer.
        .def_prop_ro("chamfer_edge",
            [](const scene::SceneNode& n) {
                return n.chamfer ? n.chamfer->edge_reference
                                 : std::string{};
            },
            "The chamfer recipe's edge-reference, the STRING\n"
            "verbatim (the grammar's own form, character for\n"
            "character) — empty for non-chamfer nodes.")
        .def_prop_ro("chamfer_setback",
            [](const scene::SceneNode& n) {
                return n.chamfer ? n.chamfer->setback : 0.0;
            },
            "The chamfer recipe's setback (the uniform retreat d,\n"
            "its own typed field). 0.0 for non-chamfer nodes.")
        .def_prop_ro("chamfer_operand_id",
            [](const scene::SceneNode& n) {
                return n.chamfer_operand_id;
            },
            "The scene id of the operand node the chamfer recipe\n"
            "consumed — the discovery's own answer, lodged beside\n"
            "the body (derived state: re-discovered at load, never\n"
            "serialized). 0 for non-chamfer nodes and refusals\n"
            "before the find.")
        .def_prop_ro("chamfer_brep",
            [](const scene::SceneNode& n) -> const brep::BRepBody* {
                return n.chamfer_body.get();
            },
            nb::rv_policy::reference_internal,
            "The chamfer's materialized exact body (an opaque\n"
            "CAD_0.bridge.BRepBody) or None — the last good body\n"
            "kept when the re-run refused; inspect via\n"
            "CAD_0.brep.face_query.")
        .def_prop_ro("chamfer_refusal",
            [](const scene::SceneNode& n) {
                return n.chamfer_refusal;
            },
            "The actionable reason the chamfer's re-run refused\n"
            "(empty string when it did not): the kernel's own words\n"
            "verbatim — the class families, the typed bands with\n"
            "their bounds, the VANISHED death with the killer —\n"
            "never a mute 'not found'.")
        // The contemporanea's multi recipe read as VALUES (the
        // fillet's own shape one feature over): the entries list
        // (the edge->setback map, the authored order) and the
        // uniform setback the panel edits.
        .def_prop_ro("chamfer_multi_entries",
            [](const scene::SceneNode& n) {
                std::vector<std::pair<std::string, double>> out;
                if (n.chamfer_multi)
                    for (const brep::MultiChamferEntry& e :
                         n.chamfer_multi->entries)
                        out.emplace_back(e.edge_reference,
                                         e.setback);
                return out;
            },
            "The chamfer contemporanea's entries — a list of\n"
            "(edge, setback) pairs, the references the grammar's\n"
            "own form verbatim, the authored order (the vertical\n"
            "passage replays in it). Empty for non-multi nodes.")
        .def_prop_ro("chamfer_multi_setback",
            [](const scene::SceneNode& n) {
                if (!n.chamfer_multi ||
                    n.chamfer_multi->entries.empty())
                    return 0.0;
                return n.chamfer_multi->entries.front().setback;
            },
            "The uniform setback edit's subject: the FIRST entry's\n"
            "setback (0.0 for non-multi nodes). The uniform edit\n"
            "(set_chamfer_multi_setback) sets EVERY entry to the\n"
            "same value — the authored map's mixed setbacks (the\n"
            "partial world of the free verticals) are the file's\n"
            "own; the editor speaks the uniform contract.");;

    // ---- Parametric builder registry (single source of truth) -----------
    //
    // core/scene/builders.hpp defines the builders (tags, param schemas,
    // defaults, body construction) ONCE; these bindings expose the
    // registry so the desktop UI consumes only the kernel API:
    //   builder_tags()   -> ["sphere", "box", ...] (Create-menu order)
    //   builder_specs()  -> [{"tag", "display_name", "params": {name: default}}]
    //   default_params(tag) -> {name: default}   (RuntimeError on unknown tag)
    //   make_body(tag, params) -> SDFBody        (RuntimeError on unknown tag;
    //                                              missing keys fall back to
    //                                              the table defaults)
    //   has_builder(tag) -> bool
    // The unknown-tag contract is deliberately different from the load
    // path: loading a file with an unknown builder tag stays tolerant
    // (non-parametric but loadable, ADR-0007 PATCH compatibility), while
    // asking the registry to BUILD one is a programming error and fails
    // loudly on both sides.
    scene_mod.def("builder_tags", []() {
        nb::list out;
        for (const auto& tag : scene::builder_tags()) out.append(tag);
        return out;
    });

    scene_mod.def("builder_specs", []() {
        nb::list out;
        for (const auto& spec : scene::builder_registry()) {
            nb::dict d;
            d["tag"] = spec.tag;
            d["display_name"] = spec.display_name;
            nb::dict params;
            for (const auto& p : spec.params) params[p.name.c_str()] = p.default_value;
            d["params"] = params;
            out.append(d);
        }
        return out;
    });

    scene_mod.def("default_params", [](const std::string& tag) {
        nb::dict out;
        for (const auto& [key, value] : scene::default_params(tag)) {
            if (auto* f = std::get_if<float>(&value)) out[key.c_str()] = *f;
            else if (auto* s = std::get_if<std::string>(&value)) out[key.c_str()] = *s;
            else if (auto* b = std::get_if<bool>(&value)) out[key.c_str()] = *b;
        }
        return out;
    }, nb::arg("tag"),
       "Default parameters for a registered builder. Raises RuntimeError "
       "for an unknown tag.");

    scene_mod.def("make_body", [](const std::string& tag, const nb::dict& params) {
        std::map<std::string, scene::ParamValue> p;
        for (auto [k, v] : params) {
            const std::string key = nb::cast<std::string>(k);
            if (nb::isinstance<nb::float_>(v) || nb::isinstance<nb::int_>(v))
                p[key] = static_cast<float>(nb::cast<double>(v));
            else if (nb::isinstance<nb::str>(v))
                p[key] = nb::cast<std::string>(v);
            else if (nb::isinstance<nb::bool_>(v))
                p[key] = nb::cast<bool>(v);
            else
                throw std::runtime_error("param \"" + key +
                                         "\" must be number, string or bool");
        }
        return scene::make_body(tag, p); // throws for an unknown tag
    }, nb::arg("tag"), nb::arg("params"),
       "Build an SDFBody from a builder tag + params dict. Missing keys "
       "fall back to the registry defaults. Raises RuntimeError for an "
       "unknown tag.");

    scene_mod.def("has_builder", [](const std::string& tag) {
        return scene::find_builder(tag) != nullptr;
    }, nb::arg("tag"));

    // ---- Sketch entities + chains (ADR-0030 D2/D3) ------------------
    //
    // The 2D recipe structures the canvas (unit 4) authors and the
    // property panel reads. Entities are addressed by (chain, index)
    // in the sketch node's payload — never by geometric match
    // (ADR-0005).
    nb::class_<sdf::SketchEntity>(scene_mod, "SketchEntity")
        .def_prop_ro("kind", [](const sdf::SketchEntity& e) {
            switch (e.kind) {
            case sdf::SketchEntity::Kind::Segment: return "segment";
            case sdf::SketchEntity::Kind::Circle:  return "circle";
            case sdf::SketchEntity::Kind::Arc:     return "arc";
            }
            return "?";
        })
        // The recipe's own fields, read-only (ADR-0055: the inference
        // hands the canvas native entities — the readers let the
        // canvas and the tests look at what a gesture authored).
        .def_prop_ro("interior_left", [](const sdf::SketchEntity& e) {
            return e.segment.interior_left;
        })
        .def_prop_ro("hole", [](const sdf::SketchEntity& e) {
            return e.kind == sdf::SketchEntity::Kind::Segment
                       ? false
                       : (e.kind == sdf::SketchEntity::Kind::Circle
                              ? e.circle.hole
                              : e.arc.hole);
        })
        .def_prop_ro("radius", [](const sdf::SketchEntity& e) {
            return e.kind == sdf::SketchEntity::Kind::Circle
                       ? e.circle.radius
                       : e.arc.radius;
        })
        .def_prop_ro("arc_start_angle", [](const sdf::SketchEntity& e) {
            return e.arc.start_angle;
        })
        .def_prop_ro("arc_sweep", [](const sdf::SketchEntity& e) {
            return e.arc.sweep;
        })
        .def_prop_ro("segment_a", [](const sdf::SketchEntity& e) {
            return std::make_tuple(e.segment.a.x, e.segment.a.y);
        })
        .def_prop_ro("segment_b", [](const sdf::SketchEntity& e) {
            return std::make_tuple(e.segment.b.x, e.segment.b.y);
        })
        .def_prop_ro("center", [](const sdf::SketchEntity& e) {
            const auto& c = e.kind == sdf::SketchEntity::Kind::Circle
                                ? e.circle.center
                                : e.arc.center;
            return std::make_tuple(c.x, c.y);
        });

    scene_mod.def("sketch_segment",
        [](const std::tuple<double, double>& a, const std::tuple<double, double>& b,
           bool interior_left) {
            return sdf::sketch_segment(as_vec2d(a), as_vec2d(b), interior_left);
        },
        nb::arg("a"), nb::arg("b"), nb::arg("interior_left") = true,
        "A segment entity: the half-plane bounded by the line through "
        "a and b, interior on the left of a->b by default.");
    scene_mod.def("sketch_circle",
        [](const std::tuple<double, double>& center, double radius, bool hole) {
            return sdf::sketch_circle(as_vec2d(center), radius, hole);
        },
        nb::arg("center"), nb::arg("radius"), nb::arg("hole") = false,
        "A circle entity: the disc (hole=False) or its complement "
        "(hole=True — the ring's hole).");
    scene_mod.def("sketch_arc",
        [](const std::tuple<double, double>& center, double radius, bool hole,
           double start_angle, double sweep) {
            return sdf::sketch_arc(as_vec2d(center), radius, hole, start_angle, sweep);
        },
        nb::arg("center"), nb::arg("radius"), nb::arg("hole") = false,
        nb::arg("start_angle"), nb::arg("sweep"),
        "An arc entity: the curved half-plane (disc or complement) of "
        "the CCW span [start_angle, start_angle + sweep)." );

    nb::class_<sdf::SketchChain>(scene_mod, "SketchChain")
        .def(nb::init<std::vector<sdf::SketchEntity>>(), nb::arg("entities"),
             "An ordered chain of entities, connected "
             "endpoint-to-endpoint (a single circle closes itself).");

    // ---- D5.5: the kernel's per-entity class checks, exposed for the
    // canvas's gesture/text validation (unit 4). ONE opinion: the UI
    // calls the kernel's predicates, it keeps no second copy of the
    // rules.
    scene_mod.def("sketch_entity_error",
        [](const sdf::SketchEntity& e) -> std::string {
            try {
                sdf::validate_sketch_entity(e);
                return "";
            } catch (const std::invalid_argument& ex) {
                return std::string(ex.what());
            }
        },
        nb::arg("entity"),
        "The per-entity construction checks of D3's table "
        "(endpoints finite and p0 != p1; center finite and "
        "r > 0; arc sweep finite in (0, 2π)) — the SAME "
        "predicates the SketchEntitySet certificate runs. "
        "Returns the kernel's error message, or an empty "
        "string when the entity is in class (ADR-0030 D5.5: "
        "the gesture/text validation calls the kernel, never "
        "a UI-side rulebook).");

    // ---- The constraint solver (ADR-0040 D2, G4 m2) --------------------
    //
    // THE BINDINGS' SURFACE — queryable from Python before the UI
    // consumes it (the H2-u6 discipline: the SSI table's own
    // precedent). The three instruments of D2.1 are all here: the
    // BILL (the counting), the ADMISSION (the rank test — the
    // returned record, never an exception), the SOLVE (the damped
    // min-norm Newton with the three honest classes). The bands are
    // the vocabulary's own row (ADR-0035 D2's SOLVE members,
    // re-homed from the sketch kernel's constants — one value per
    // world, two consumers, zero drift) and are exposed READ-ONLY:
    // eps_solve_lin / eps_solve_ang.
    nb::class_<sdf::SketchEntityRef>(scene_mod, "SketchEntityRef")
        .def(nb::init<std::size_t, std::size_t>(), nb::arg("chain"),
             nb::arg("entity"))
        .def_ro("chain", &sdf::SketchEntityRef::chain)
        .def_ro("entity", &sdf::SketchEntityRef::entity);

    nb::class_<sdf::SketchPointRef>(scene_mod, "SketchPointRef")
        .def(nb::init<sdf::SketchEntityRef, bool>(), nb::arg("entity"),
             nb::arg("end"))
        .def_ro("entity", &sdf::SketchPointRef::entity)
        .def_prop_ro("end", [](const sdf::SketchPointRef& p) {
            return p.end == sdf::SketchEnd::End;
        });

    nb::class_<sdf::SketchParamRef>(scene_mod, "SketchParamRef")
        .def(nb::init<sdf::SketchEntityRef, std::uint8_t>(), nb::arg("entity"),
             nb::arg("field"))
        .def_ro("entity", &sdf::SketchParamRef::entity)
        .def_ro("field", &sdf::SketchParamRef::field);

    nb::class_<sdf::SketchConstraint>(scene_mod, "SketchConstraint")
        .def_prop_ro("kind", [](const sdf::SketchConstraint& c) {
            // The kernel's own word (G4 m4): the file's "kind" field
            // and this property are the SAME vocabulary — one home
            // (sketch_constraint_kind_name), zero drift.
            return sdf::sketch_constraint_kind_name(c.kind);
        })
        .def_prop_ro("value", [](const sdf::SketchConstraint& c) {
            return c.value;
        })
        // The operands, READ-ONLY (the m3 workbench's consumer
        // surface): the panel's constraint rows and the tests'
        // independent verification navigate the recipe's own
        // addresses; every WRITE still goes through the factories
        // and the model's admission — the operands are data, never
        // a construction route.
        .def_prop_ro("a", [](const sdf::SketchConstraint& c) {
            return c.a;
        })
        .def_prop_ro("b", [](const sdf::SketchConstraint& c) {
            return c.b;
        })
        .def_prop_ro("ea", [](const sdf::SketchConstraint& c) {
            return c.ea;
        })
        .def_prop_ro("eb", [](const sdf::SketchConstraint& c) {
            return c.eb;
        })
        .def_prop_ro("pin", [](const sdf::SketchConstraint& c) {
            return c.pin;
        })
        .def_prop_ro("case_bit", [](const sdf::SketchConstraint& c) {
            return c.case_bit;
        });

    scene_mod.def("constraint_coincidence",
        [](sdf::SketchPointRef a, sdf::SketchPointRef b) {
            return sdf::constraint_coincidence(a, b);
        },
        nb::arg("a"), nb::arg("b"),
        "The coincidence: two endpoints equal (consumes 2). Any two "
        "endpoints of any two entities — a chain joint or not; the "
        "graph is sketch-wide (ADR-0040 D2.1).");
    scene_mod.def("constraint_parallel",
        [](sdf::SketchEntityRef a, sdf::SketchEntityRef b) {
            return sdf::constraint_parallel(a, b);
        },
        nb::arg("a"), nb::arg("b"),
        "The parallel: the unit directions' cross = 0 (consumes 1, "
        "the Angular world).");
    scene_mod.def("constraint_perpendicular",
        [](sdf::SketchEntityRef a, sdf::SketchEntityRef b) {
            return sdf::constraint_perpendicular(a, b);
        },
        nb::arg("a"), nb::arg("b"),
        "The perpendicular: the unit directions' dot = 0 (consumes 1, "
        "the Angular world).");
    scene_mod.def("constraint_tangent",
        [](sdf::SketchEntityRef segment, sdf::SketchEntityRef circle,
           int case_bit) {
            return sdf::constraint_tangent(segment, circle, case_bit);
        },
        nb::arg("segment"), nb::arg("circle"), nb::arg("case_bit"),
        "The tangent: the signed distance from the circle's center "
        "to the segment's line = case_bit * r (consumes 1). The case "
        "bit is DATA — +1 ESTERNO / -1 INTERNO — derived at creation "
        "by derive_tangent_case_bit, never chosen by the solver.");
    scene_mod.def("constraint_length",
        [](sdf::SketchEntityRef segment, double v) {
            return sdf::constraint_length(segment, v);
        },
        nb::arg("segment"), nb::arg("v"),
        "The length dimension: |AB| = v, v > 0 (consumes 1).");
    scene_mod.def("constraint_radius",
        [](sdf::SketchEntityRef circle_or_arc, double v) {
            return sdf::constraint_radius(circle_or_arc, v);
        },
        nb::arg("circle_or_arc"), nb::arg("v"),
        "The radius dimension: r = v, v > 0 (consumes 1).");
    scene_mod.def("constraint_distance",
        [](sdf::SketchPointRef a, sdf::SketchPointRef b, double v) {
            return sdf::constraint_distance(a, b, v);
        },
        nb::arg("a"), nb::arg("b"), nb::arg("v"),
        "The distance dimension: |PQ| = v, v > 0 (consumes 1). v = 0 "
        "is the coincidence's question — refused with the remedy.");
    scene_mod.def("constraint_pin",
        [](sdf::SketchParamRef p, double v) {
            return sdf::constraint_pin(p, v);
        },
        nb::arg("param"), nb::arg("v"),
        "The pin — D4's raw-parameter dimension: x_i = v, any v "
        "(consumes 1, Linear on coordinate fields, Angular on the "
        "arc's angle fields). The atom the named dimensions measure "
        "with; the under-constrained becomes FULL without the queued "
        "families.");
    scene_mod.def("derive_tangent_case_bit",
        [](const std::vector<sdf::SketchChain>& chains,
           sdf::SketchEntityRef segment, sdf::SketchEntityRef circle) {
            return sdf::derive_tangent_case_bit(chains, segment, circle);
        },
        nb::arg("chains"), nb::arg("segment"), nb::arg("circle"),
        "The tangent's case bit derived from the CURRENT geometry "
        "(the side the center is on): +1 ESTERNO / -1 INTERNO. "
        "Derived at creation, pinned in the recipe, consumed by the "
        "solver, never chosen.");

    // ---- The gesture's inference (ADR-0055, SK1 m1) --------------------
    //
    // A PURE function of the kernel: the typed gesture and the recipe
    // become the entities, the chain, the admitted constraints and the
    // declined proposals. The canvas consumes it through this surface
    // and never contains the inference; the TU and the pytest twin
    // exercise the same function headless.
    scene_mod.attr("kSnapPointPx") = sdf::kSnapPointPx;
    scene_mod.attr("kSnapHvAngleRad") = sdf::kSnapHvAngleRad;

    nb::class_<sdf::NotablePoint>(scene_mod, "NotablePoint")
        .def_prop_ro("kind", [](const sdf::NotablePoint& p) {
            switch (p.kind) {
            case sdf::NotableKind::Endpoint: return "endpoint";
            case sdf::NotableKind::Center:   return "center";
            case sdf::NotableKind::Midpoint: return "midpoint";
            case sdf::NotableKind::Quadrant: return "quadrant";
            }
            return "?";
        })
        .def_ro("entity", &sdf::NotablePoint::entity)
        .def_ro("is_end", &sdf::NotablePoint::is_end)
        .def_ro("quadrant", &sdf::NotablePoint::quadrant)
        .def_ro("x", &sdf::NotablePoint::x)
        .def_ro("y", &sdf::NotablePoint::y);

    scene_mod.def("notable_points", &sdf::notable_points,
        nb::arg("chains"),
        "Every notable point of the recipe in the fixed order (chain, "
        "entity, kind: endpoints, centre, midpoint, quadrants CCW) — "
        "the snap's material, the enumeration the tie-break's key.");
    scene_mod.def("notable_label", &sdf::notable_label,
        nb::arg("chains"), nb::arg("point"),
        "A notable point's render (the entity label is the solver's own).");

    nb::class_<sdf::PointSnap>(scene_mod, "PointSnap")
        .def_ro("snapped", &sdf::PointSnap::snapped)
        .def_ro("target", &sdf::PointSnap::target)
        .def_ro("distance_px", &sdf::PointSnap::distance_px);

    scene_mod.def("snap_point", &sdf::snap_point,
        nb::arg("points"), nb::arg("x"), nb::arg("y"),
        nb::arg("world_per_px"), nb::arg("radius_px") = sdf::kSnapPointPx,
        "The nearest notable point within radius_px (the boundary "
        "included; a tie goes to the earlier in the fixed order). The "
        "display world's door: distances in PIXELS through the view's "
        "scale — never the solver's bands.");

    nb::class_<sdf::SnapBands>(scene_mod, "SnapBands")
        .def(nb::init<>())
        .def_rw("point_radius_px", &sdf::SnapBands::point_radius_px)
        .def_rw("hv_angle_rad", &sdf::SnapBands::hv_angle_rad);

    nb::class_<sdf::SketchGesture>(scene_mod, "SketchGesture")
        .def(nb::init<>())
        .def_prop_rw("kind",
            [](const sdf::SketchGesture& g) {
                switch (g.kind) {
                case sdf::SketchGesture::Kind::Segment:   return "segment";
                case sdf::SketchGesture::Kind::Circle:    return "circle";
                case sdf::SketchGesture::Kind::Arc:       return "arc";
                case sdf::SketchGesture::Kind::Rectangle: return "rectangle";
                }
                return "?";
            },
            [](sdf::SketchGesture& g, const std::string& k) {
                if (k == "segment")        g.kind = sdf::SketchGesture::Kind::Segment;
                else if (k == "circle")    g.kind = sdf::SketchGesture::Kind::Circle;
                else if (k == "arc")       g.kind = sdf::SketchGesture::Kind::Arc;
                else if (k == "rectangle") g.kind = sdf::SketchGesture::Kind::Rectangle;
                else throw std::invalid_argument("SketchGesture.kind: unknown '" + k + "'");
            })
        .def_rw("ax", &sdf::SketchGesture::ax)
        .def_rw("ay", &sdf::SketchGesture::ay)
        .def_rw("bx", &sdf::SketchGesture::bx)
        .def_rw("by", &sdf::SketchGesture::by)
        .def_rw("cx", &sdf::SketchGesture::cx)
        .def_rw("cy", &sdf::SketchGesture::cy);

    nb::class_<sdf::GestureProposal>(scene_mod, "GestureProposal")
        .def_ro("what", &sdf::GestureProposal::what)
        .def_ro("constraint", &sdf::GestureProposal::constraint)
        .def_ro("admitted", &sdf::GestureProposal::admitted)
        .def_ro("reason", &sdf::GestureProposal::reason);

    nb::class_<sdf::GestureInference>(scene_mod, "GestureInference")
        .def_ro("entities", &sdf::GestureInference::entities)
        .def_ro("chain_target", &sdf::GestureInference::chain_target)
        .def_ro("constraints", &sdf::GestureInference::constraints)
        .def_ro("declined", &sdf::GestureInference::declined)
        .def_ro("notes", &sdf::GestureInference::notes)
        .def_ro("refusal", &sdf::GestureInference::refusal);

    scene_mod.def("infer_gesture", &sdf::infer_gesture,
        nb::arg("chains"), nb::arg("authored"), nb::arg("gesture"),
        nb::arg("world_per_px"), nb::arg("bands") = sdf::SnapBands{},
        nb::arg("snaps_enabled") = true,
        "THE GESTURE'S INFERENCE (ADR-0055) — pure: the recipe and the "
        "typed gesture become the entities (snapped to the notable "
        "points within the pixel radius; a segment's free end squared "
        "to the axis within the angular band — a VALUE, the axes "
        "family being queued), the chain they join, the coincidences "
        "the vocabulary owns PRE-ADMITTED at the gesture (a redundant "
        "one is declined with the admission's message), every declined "
        "proposal with its reason, and the words. snaps_enabled false "
        "writes the pointer's raw values and infers no constraint.");

    nb::class_<sdf::SketchBill>(scene_mod, "SketchBill")
        .def_ro("dof", &sdf::SketchBill::dof)
        .def_ro("consumed", &sdf::SketchBill::consumed)
        .def("free", &sdf::SketchBill::free)
        .def("full", &sdf::SketchBill::full)
        .def("describe", &sdf::SketchBill::describe);

    nb::class_<sdf::SketchAdmission>(scene_mod, "SketchAdmission")
        .def_ro("admitted", &sdf::SketchAdmission::admitted)
        .def_ro("rank_before", &sdf::SketchAdmission::rank_before)
        .def_ro("rank_after", &sdf::SketchAdmission::rank_after)
        .def_ro("consumption", &sdf::SketchAdmission::consumption)
        .def_ro("tail0", &sdf::SketchAdmission::tail0)
        .def_ro("tail1", &sdf::SketchAdmission::tail1)
        .def_ro("bill", &sdf::SketchAdmission::bill)
        .def_ro("message", &sdf::SketchAdmission::message);

    nb::enum_<sdf::SketchSolveStatus>(scene_mod, "SketchSolveStatus")
        .value("solved", sdf::SketchSolveStatus::Solved)
        .value("not_solvable", sdf::SketchSolveStatus::NotSolvable)
        .value("degenerate", sdf::SketchSolveStatus::Degenerate);

    nb::class_<sdf::SketchViolation>(scene_mod, "SketchViolation")
        .def_ro("constraint", &sdf::SketchViolation::constraint)
        .def_ro("label", &sdf::SketchViolation::label)
        .def_ro("value", &sdf::SketchViolation::value)
        .def_prop_ro("angular", [](const sdf::SketchViolation& v) {
            return v.angular;
        });

    nb::class_<sdf::SketchSolveResult>(scene_mod, "SketchSolveResult")
        .def_ro("status", &sdf::SketchSolveResult::status)
        .def_ro("iterations", &sdf::SketchSolveResult::iterations)
        .def_ro("bill", &sdf::SketchSolveResult::bill)
        .def_ro("chains", &sdf::SketchSolveResult::chains)
        .def_ro("violations", &sdf::SketchSolveResult::violations)
        .def_ro("largest", &sdf::SketchSolveResult::largest)
        .def_ro("residual_norm", &sdf::SketchSolveResult::residual_norm)
        .def_ro("exit_params", &sdf::SketchSolveResult::exit_params)
        .def_ro("diagnosis", &sdf::SketchSolveResult::diagnosis)
        .def_ro("degenerate_entity", &sdf::SketchSolveResult::degenerate_entity)
        .def_ro("degenerate_message", &sdf::SketchSolveResult::degenerate_message);

    nb::class_<sdf::SketchSolveModel>(scene_mod, "SketchSolveModel")
        .def(nb::init<std::vector<sdf::SketchChain>>(), nb::arg("chains"),
             "The constraint problem as recipe data: the chains and "
             "the admitted constraints in AUTHORED ORDER (append-only "
             "in v1). The entities are validated on construction — "
             "the canonical initial point must be in-class geometry.")
        .def("chains", &sdf::SketchSolveModel::chains)
        .def("constraints", &sdf::SketchSolveModel::constraints)
        .def("bill", &sdf::SketchSolveModel::bill)
        .def("add_constraint", &sdf::SketchSolveModel::add_constraint,
             nb::arg("constraint"),
             "THE ADMISSION (the rank test at the current geometry). "
             "Returns the record: admitted=True, or the class "
             "sketch_over_constrained with the culprit, the bill and "
             "the remedy — never an exception, never a silence.")
        .def("remove_constraint", &sdf::SketchSolveModel::remove_constraint,
             nb::arg("index"),
             "D3.3's remove (the v1 edit family: add, remove, "
             "re-value). False on an out-of-range index.")
        .def("revalue_constraint", &sdf::SketchSolveModel::revalue_constraint,
             nb::arg("index"), nb::arg("v"),
             "D3.3's re-value — the dimension edit (length/radius/"
             "distance/pin). The value rules are the factories' own.")
        .def("solve", &sdf::SketchSolveModel::solve,
             "THE SOLVE: the damped min-norm Newton from the CANONICAL "
             "initial point (the recipe's current values — never a "
             "random restart; same input, same output, bit for bit). "
             "On solved: the stored recipe (float32, verified on the "
             "stored bytes) and the bill. On the honest failures: the "
             "recipe untouched, the payload the answer.")
        .def("chains_dump",
             [](const sdf::SketchSolveModel& m) -> nb::list {
                 nb::list chains;
                 for (const auto& c : m.chains()) {
                     nb::list ents;
                     for (const auto& e : c.entities) {
                         nb::dict d;
                         switch (e.kind) {
                         case sdf::SketchEntity::Kind::Segment:
                             d["kind"] = "segment";
                             d["a"] = vec2d_to_tuple(e.segment.a);
                             d["b"] = vec2d_to_tuple(e.segment.b);
                             d["interior_left"] = e.segment.interior_left;
                             break;
                         case sdf::SketchEntity::Kind::Circle:
                             d["kind"] = "circle";
                             d["center"] = vec2d_to_tuple(e.circle.center);
                             d["radius"] = e.circle.radius;
                             d["hole"] = e.circle.hole;
                             break;
                         case sdf::SketchEntity::Kind::Arc:
                             d["kind"] = "arc";
                             d["center"] = vec2d_to_tuple(e.arc.center);
                             d["radius"] = e.arc.radius;
                             d["hole"] = e.arc.hole;
                             d["start_angle"] = e.arc.start_angle;
                             d["sweep"] = e.arc.sweep;
                             break;
                         }
                         ents.append(d);
                     }
                     chains.append(ents);
                 }
                 return chains;
             },
             "The model's chains as plain dicts (the sketch_chains "
             "shape — the same reader the canvas consumes): the "
             "recipe's own values, the solved state included.");

    // ---- The workbench's two renders (ADR-0040 D4, G4 m3) ----------
    //
    // The interface CONSUMES the register's own words — never a
    // Python-side paraphrase that could drift from the kernel's
    // vocabulary. The constraint's name is the culprit's render in
    // every refusal (describe_constraint, the m2's own function);
    // the field names are the recipe's own serialization order (the
    // pin's x_i addressing — the same names the format writes, so
    // the pin menu and the panel speak the recipe's language, not a
    // UI-side copy of it).
    scene_mod.def("describe_constraint",
        [](const sdf::SketchConstraint& c,
           const std::vector<sdf::SketchChain>& chains) {
            return sdf::describe_constraint(c, chains);
        },
        nb::arg("constraint"), nb::arg("chains"),
        "The constraint's own name — the culprit's render the "
        "refusals quote and the panel's constraint rows carry "
        "(VERBATIM from the kernel: the interface never paraphrases "
        "the register).");

    scene_mod.def("sketch_field_names",
        [](const std::vector<sdf::SketchChain>& chains,
           sdf::SketchEntityRef r) -> nb::list {
            if (r.chain >= chains.size() ||
                r.entity >= chains[r.chain].entities.size())
                throw std::runtime_error(
                    "sketch_field_names: no entity at chain " +
                    std::to_string(r.chain) + " index " +
                    std::to_string(r.entity) +
                    " — the names are the recipe's own fields, read "
                    "from a real entity.");
            nb::list names;
            const sdf::SketchEntity& e =
                chains[r.chain].entities[r.entity];
            const std::size_t dof = sdf::sketch_entity_dof(e.kind);
            for (std::size_t f = 0; f < dof; ++f)
                names.append(sdf::sketch_field_name(e.kind,
                                                    std::uint8_t(f)));
            return names;
        },
        nb::arg("chains"), nb::arg("entity"),
        "The entity's parameter field names in the recipe's own "
        "serialization order (segment: x0, y0, x1, y1; circle: cx, "
        "cy, r; arc: cx, cy, r, a0, sweep) — the pin's x_i "
        "addressing. The list's INDEX is the pin's field index; the "
        "names are the kernel's own (sketch_field_name), never a "
        "UI-side table.");

    scene_mod.attr("eps_solve_lin") = sdf::kSolveEpsLin;
    scene_mod.attr("eps_solve_ang") = sdf::kSolveEpsAng;

    // Scene
    nb::class_<scene::Scene>(scene_mod, "Scene")
        .def(nb::init<>())
        .def("add_node", [](scene::Scene& s, const std::string& name, sdf::SDFBody body) {
            return s.add_node(name, std::move(body));
        }, nb::arg("name"), nb::arg("body"))
        // Imported-mesh node: kind = "mesh", geometry = the payload
        // (welded by the loader). No body/factory/params — see
        // SceneNode.kind (ADR-0002).
        .def("add_node", [](scene::Scene& s, const std::string& name,
                            sdf::TriangleMesh mesh) {
            return s.add_node(name, std::move(mesh));
        }, nb::arg("name"), nb::arg("mesh"))
        .def("remove_node", &scene::Scene::remove_node, nb::arg("id"))
        // ---- Sketch nodes (ADR-0030 D2, unit 2) ----
        //
        // The sketch surface the canvas (unit 4) and the tests drive:
        // creation (with or without initial chains), the entity
        // editing primitives, the readable payload, and the derived
        // definition state. An open chain is a legal editing state —
        // the certificate runs at the extrude, never here.
        .def("add_sketch_node",
             [](scene::Scene& s, const std::string& name) {
                 return s.add_sketch_node(name);
             },
             nb::arg("name") = "",
             "Create an empty sketch node (kind = \"sketch\"): 2D entity "
             "chains on the world XY plane — no body, no mesh, no "
             "factory. Returns the new node id.")
        .def("add_sketch_node",
             [](scene::Scene& s, const std::string& name,
                std::vector<sdf::SketchChain> chains,
                std::vector<sdf::SketchConstraint> constraints) {
                 return s.add_sketch_node(name, std::move(chains),
                                          std::move(constraints));
             },
             nb::arg("name"), nb::arg("chains"),
             nb::arg("constraints") = std::vector<sdf::SketchConstraint>{},
             "Create a sketch node with initial chains (and, optionally, "
             "an initial authored constraint list — G4 m4: the list "
             "rides the payload beside the chains). Returns the new "
             "node id.")
        .def("restore_sketch_node",
             [](scene::Scene& s, std::uint32_t id, const std::string& name,
                std::vector<sdf::SketchChain> chains,
                std::vector<sdf::SketchConstraint> constraints) {
                 return s.restore_sketch_node(id, name, std::move(chains),
                                              std::move(constraints));
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("chains"),
             nb::arg("constraints") = std::vector<sdf::SketchConstraint>{},
             "Re-create a sketch node with a PINNED id (command redo "
             "of a sketch create/delete), chains AND authored "
             "constraint list together (G4 m4 — the payload's two "
             "members travel together). Raises RuntimeError if the id "
             "is in use — never a silent rebind.")
        .def("sketch_add_entity",
             &scene::Scene::sketch_add_entity,
             nb::arg("id"), nb::arg("chain"), nb::arg("entity"),
             "Append an entity to a chain (chain == the current chain "
             "count opens a new chain). Raises RuntimeError on a "
             "non-sketch node.")
        .def("sketch_set_entity",
             &scene::Scene::sketch_set_entity,
             nb::arg("id"), nb::arg("chain"), nb::arg("index"),
             nb::arg("entity"),
             "Replace an entity (a parameter edit). Entities are "
             "addressed by (chain, index).")
        .def("sketch_remove_entity",
             &scene::Scene::sketch_remove_entity,
             nb::arg("id"), nb::arg("chain"), nb::arg("index"),
             "Delete an entity; removing the last entity of a chain "
             "leaves the empty chain (a legal editing state).")
        .def("sketch_split_entity",
             [](scene::Scene& s, std::uint32_t id, std::size_t chain,
                std::size_t index, double x, double y) {
                 const std::vector<std::pair<std::uint32_t,
                                             std::uint32_t>> emitted =
                     s.sketch_split_entity(id, chain, index,
                                           math::Vec2d{x, y});
                 nb::list out;
                 for (const auto& [from, to] : emitted) {
                     nb::tuple pair = nb::make_tuple(from, to);
                     out.append(pair);
                 }
                 return out;
             },
             nb::arg("id"), nb::arg("chain"), nb::arg("index"),
             nb::arg("x"), nb::arg("y"),
             "THE SPLIT (SK2-m1, ADR-0057): one SEGMENT of a chain "
             "divides into two consecutive segments at the picked "
             "point's own projection — the first half keeps the "
             "entity's position, the second is born after it, every "
             "subsequent root shifts. Returns the EMITTED ROOT MAP, "
             "the (from, to) entity-root pairs of the chain's whole "
             "disposition (the roots before the divided one are "
             "identity entries, the ones after shift by one, the "
             "divided root itself is deliberately absent — the halves "
             "are two, the descent decides). The map is declared to "
             "the scene as derived state, consumed by the next "
             "rebuild_operations pass and drained there — never "
             "serialized. Raises RuntimeError on every refusal by "
             "name (the non-segment classes, the joint band, the "
             "point outside the span, a whole-entity constraint on "
             "the divided root — each with its remedy).")
        .def("restore_feature_references",
             [](scene::Scene& s, std::uint32_t id,
                const std::vector<std::string>& refs) {
                 s.restore_feature_references(id, refs);
             },
             nb::arg("id"), nb::arg("refs"),
             "The split gesture's UNDO material: write the feature "
             "recipe's reference strings back (one string for the "
             "single fillet/chamfer kinds, one PER ENTRY for the multi "
             "recipes — the count never moves at a split). The "
             "command stack's own act, never the file's format.")
        .def("sketch_closed", &scene::Scene::sketch_closed, nb::arg("id"),
             "The visible definition state: True when every chain is "
             "closed (an empty sketch is not closed). Derived, never "
             "stored — the extrude's closure precondition.")
        .def("sketch_chains",
             [](const scene::Scene& s, std::uint32_t id) -> nb::list {
                 const scene::SceneNode* n = s.get_node(id);
                 if (n == nullptr || n->kind != scene::NodeKind::Sketch)
                     throw std::runtime_error(
                         "sketch_chains: node " + std::to_string(id) +
                         " is not a sketch (ADR-0002 honest dispatch)");
                 nb::list chains;
                 for (const auto& c : n->sketch) {
                     nb::list ents;
                     for (const auto& e : c.entities) {
                         nb::dict d;
                         switch (e.kind) {
                         case sdf::SketchEntity::Kind::Segment:
                             d["kind"] = "segment";
                             d["a"] = vec2d_to_tuple(e.segment.a);
                             d["b"] = vec2d_to_tuple(e.segment.b);
                             d["interior_left"] = e.segment.interior_left;
                             break;
                         case sdf::SketchEntity::Kind::Circle:
                             d["kind"] = "circle";
                             d["center"] = vec2d_to_tuple(e.circle.center);
                             d["radius"] = e.circle.radius;
                             d["hole"] = e.circle.hole;
                             break;
                         case sdf::SketchEntity::Kind::Arc:
                             d["kind"] = "arc";
                             d["center"] = vec2d_to_tuple(e.arc.center);
                             d["radius"] = e.arc.radius;
                             d["hole"] = e.arc.hole;
                             d["start_angle"] = e.arc.start_angle;
                             d["sweep"] = e.arc.sweep;
                             break;
                         }
                         ents.append(d);
                     }
                     chains.append(ents);
                 }
                 return chains;
             },
             nb::arg("id"),
             "The sketch payload as [[entity dict, ...], ...] — the "
             "panel/canvas read surface.")
        // ---- The constraint list (ADR-0040 D3.1, G4 m4): the payload
        // member beside the chains — the session's flush route and the
        // file's ride. The objects are the bound kernel objects (the
        // factories' own products, read through the same fields the
        // format writes: never a second struct built by hand).
        .def("sketch_constraints",
             &scene::Scene::sketch_constraints_of, nb::arg("id"),
             "The sketch's AUTHORED constraint list, in authored order "
             "(the payload member beside the chains — G4 m4). The "
             "structural validity is the MODEL's own question, at the "
             "next solve; this is the recipe's data, never a verdict.")
        .def("sketch_set_constraints",
             &scene::Scene::sketch_set_constraints,
             nb::arg("id"), nb::arg("constraints"),
             "Write the WHOLE authored list back to the sketch node "
             "(the workbench session's flush route: every mutation — "
             "add, remove, re-value, restore — ends here, inside the "
             "same command). Raises RuntimeError on a non-sketch node.")
        // ---- D5.3: per-chain closure, the kernel's single opinion ——
        // the same chain_is_closed behind sketch_closed and the
        // extrude's closure precondition. The canvas's amber aspect
        // derives from this, never from a UI-side connectivity copy.
        .def("sketch_chain_closed",
             [](const scene::Scene& s, std::uint32_t id,
                std::size_t chain) {
                 const scene::SceneNode* n = s.get_node(id);
                 if (n == nullptr || n->kind != scene::NodeKind::Sketch)
                     throw std::runtime_error(
                         "sketch_chain_closed: node " +
                         std::to_string(id) +
                         " is not a sketch (ADR-0002 honest dispatch)");
                 if (chain >= n->sketch.size())
                     throw std::runtime_error(
                         "sketch_chain_closed: chain index " +
                         std::to_string(chain) + " is past the end (the "
                         "sketch has " +
                         std::to_string(n->sketch.size()) + " chains)");
                 return sdf::chain_is_closed(n->sketch[chain]);
             },
             nb::arg("id"), nb::arg("chain"),
             "The definition state of ONE chain (chain_is_closed, "
             "the kernel's single opinion). The canvas's amber "
             "aspect derives from this.")
        .def("get_node", [](scene::Scene& s, std::uint32_t id) -> scene::SceneNode* {
            return s.get_node_mut(id);
        }, nb::arg("id"), nb::rv_policy::reference_internal)
        .def("mark_dirty", &scene::Scene::mark_dirty, nb::arg("id"))
        .def("set_visible", &scene::Scene::set_visible, nb::arg("id"), nb::arg("visible"))
        .def("set_node_param", [](scene::Scene& s, std::uint32_t id, const std::string& key, float v) {
            s.set_node_param(id, key, v);
        }, nb::arg("id"), nb::arg("key"), nb::arg("value"))
        .def("clear", &scene::Scene::clear)
        .def("size", &scene::Scene::size)
        .def("empty", &scene::Scene::empty)
        .def("bounds", &scene::Scene::bounds)
        .def("update_meshes", &scene::Scene::update_meshes, nb::arg("resolution") = 48)
        // PERF 4 — the fine level's landing (the async road's ONLY
        // scene write, OWNER THREAD ONLY — the ownership rule at the
        // DisplaySourceSnapshot seat in scene.hpp, binding). The mesh
        // is COPIED into the node on purpose: the caller (the display
        // pipeline) keeps its derivation object alive for the mirror
        // and the VBO upload, the scene keeps its own contractual
        // cached_mesh — one owner each, no shared mutable state.
        .def("land_fine_mesh", [](scene::Scene& s, std::uint32_t id,
                                  const sdf::TriangleMesh& mesh) {
                 return s.land_fine_mesh(id, mesh);
             },
             nb::arg("id"), nb::arg("mesh"),
             "Install a derived FINE mesh as the node's cached_mesh and "
             "clear the dirty flag (the async display road's landing — "
             "owner thread only; the contractual mesh stays the FINE "
             "one, byte-identical to update_meshes' own).")
        .def("node_count", &scene::Scene::node_count)
        .def("node_at", [](scene::Scene& s, std::size_t i) -> scene::SceneNode* {
            return s.node_at(i);
        }, nb::arg("index"), nb::rv_policy::reference_internal)
        // ---- change notifications + native-format hooks ----
        //
        // set_change_callback(cb) installs a callable Scene(cb_kind, node_id).
        // All Scene mutations fire it (NodeAdded/NodeRemoved/NodeModified/
        // NodeVisibilityChanged/SceneCleared) — the UI uses it for its
        // dirty flag. Pass None to detach (done on window close to break
        // the Python↔C++ reference cycle).
        //
        // NOTE on thread-safety: callbacks fire from C++ while the GIL is
        // held (all Scene methods are invoked with it held; the native
        // loader re-acquires it before installing nodes), so calling back
        // into Python here is safe.
        .def("set_change_callback",
             [](scene::Scene& s, std::function<void(scene::SceneChange, std::uint32_t)> cb) {
                 // Passing None (accepted via .none()) yields an empty
                 // std::function — i.e. detach. This breaks the Python↔C++
                 // reference cycle when the window closes.
                 s.set_change_callback(std::move(cb));
             },
             nb::arg("callback").none())
        .def("next_id", &scene::Scene::next_id)
        // ---- Phase F operations (ADR-0027 D2) ----
        //
        // The subtract feature's scene surface. add_operation_node
        // creates the operation from LIVE operands (a later deletion
        // is what produces the visible dangling state — never a silent
        // rebind); restore_operation_node / restore_sdf_node are the
        // id-pinned re-creation entries the undo/redo commands use
        // (a redo that would land on a live id raises — references
        // never drift); rebuild_operations is the DAG pass (edit
        // propagation + dangling detection + recovery, one call);
        // set_operation_offset edits the placement and re-materializes
        // through the same pass; operation_error carries the
        // actionable dangling message for the property panel.
        .def("add_operation_node",
             [](scene::Scene& s, const std::string& name,
                std::uint32_t target, std::uint32_t tool,
                float ox, float oy, float oz) {
                 scene::OperationRecipe r;
                 r.type = scene::OperationType::Subtract;
                 r.target = target;
                 r.tool = tool;
                 r.offset_x = ox;
                 r.offset_y = oy;
                 r.offset_z = oz;
                 return s.add_operation_node(name, r);
             },
             nb::arg("name"), nb::arg("target"), nb::arg("tool"),
             nb::arg("offset_x") = 0.0f, nb::arg("offset_y") = 0.0f,
             nb::arg("offset_z") = 0.0f,
             "Create a subtract operation node referencing two live "
             "SDF operands by id, materialized from their current "
             "bodies (the tool offset is in world coordinates). "
             "Returns the new node id.")
        .def("restore_operation_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name,
                std::uint32_t target, std::uint32_t tool,
                float ox, float oy, float oz) {
                 scene::OperationRecipe r;
                 r.type = scene::OperationType::Subtract;
                 r.target = target;
                 r.tool = tool;
                 r.offset_x = ox;
                 r.offset_y = oy;
                 r.offset_z = oz;
                 return s.restore_operation_node(node_id, name, r);
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("target"),
             nb::arg("tool"), nb::arg("offset_x") = 0.0f,
             nb::arg("offset_y") = 0.0f, nb::arg("offset_z") = 0.0f,
             "Re-create a subtract operation node with a PINNED id "
             "(command redo). Raises RuntimeError if the id is in use "
             "or an operand is missing — never a silent rebind.")
        // ---- The fillet feature's scene surface (G2-u3 m4) ----------
        // add_fillet_node creates the feature from the recipe (the
        // edge-reference STRING + the radius, named fields): the
        // operand is DISCOVERED by the find (the genealogy implicit
        // in the chain, never a stored address). Creation refuses
        // loudly (RuntimeError) on a dead reference or an
        // out-of-class operand — no node, no id consumed.
        // set_fillet_radius is the class-1 SILENT edit: ONE scene
        // mutation, the re-run answers through the find; returns
        // "reference_resolved" when the feature re-ran (the counts
        // fixed for every in-band r), the refusal text when it did
        // not (the last good body kept — the visible state).
        .def("add_fillet_node",
             [](scene::Scene& s, const std::string& name,
                const std::string& edge, double radius) {
                 brep::FilletRecipe r;
                 r.edge_reference = edge;
                 r.radius = radius;
                 return s.add_fillet_node(name, std::move(r));
             },
             nb::arg("name"), nb::arg("edge"), nb::arg("radius"),
             "Create a fillet feature node from the recipe (the "
             "edge-reference string verbatim + the radius). The "
             "operand is discovered by the find across the features' "
             "exact sides. Returns the new node id; raises "
             "RuntimeError for every refusal (diagnosis + remedy).")
        .def("set_fillet_radius",
             [](scene::Scene& s, std::uint32_t node_id, double radius) {
                 return s.set_fillet_radius(node_id, radius);
             },
             nb::arg("node_id"), nb::arg("radius"),
             "Edit the fillet's radius (the class-1 SILENT edit, one "
             "scene mutation): returns 'reference_resolved' when the "
             "feature re-ran, or the refusal text when it did not. "
             "The DOWNSTREAM chain re-runs with it (every later "
             "fillet consuming this body — m6-correttiva-ter).")
        .def("fillet_admission",
             [](scene::Scene& s, const std::string& edge_reference,
                double radius) {
                 const auto a = s.fillet_admission(edge_reference,
                                                   radius);
                 nb::dict out;
                 out["admitted"] = a.admitted;
                 out["reason"] = a.reason;
                 out["operand_id"] = a.operand_id;
                 out["operand_name"] = a.operand_name;
                 return out;
             },
             nb::arg("edge_reference"), nb::arg("radius"),
             "The Apply's own path as a DRY RUN (the picker's "
             "declaration door, m6-correttiva-ter): the same "
             "chain-aware discovery, the same class dispatch, the "
             "same kernel admission — nothing installed. Returns "
             "{admitted, reason, operand_id, operand_name}: the "
             "kernel's own words verbatim when refused (the class "
             "families, the typed bands, the VANISHED death with "
             "the killer named), the operand the reference resolves "
             "on (the chain's CURRENT STATE) either way.")
        .def("restore_fillet_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name,
                const std::string& edge, double radius) {
                 brep::FilletRecipe r;
                 r.edge_reference = edge;
                 r.radius = radius;
                 return s.restore_fillet_node(node_id, name,
                                              std::move(r));
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("edge"),
             nb::arg("radius"),
             "Re-create a fillet feature node with a PINNED id "
             "(command redo of the application, the undo of a "
             "deletion — the restore_operation_node pattern, G2-u3 "
             "m5): the recipe re-materializes through the find, the "
             "id the tree and the stacked commands know is the id "
             "back. Raises RuntimeError if the id is in use (never a "
             "silent rebind) and ValueError/RuntimeError for every "
             "kernel refusal (diagnosis + remedy verbatim).")
        // ---- The fillet contemporanea's scene surface (G5 m5) -----
        // add_fillet_multi_node creates the many-edge feature from
        // the recipe (the edge->radius map, one (edge, radius) pair
        // per consumed spigolo): the operand is DISCOVERED by the
        // find (one body — the unanimity is the door's own law), the
        // ANGLES LAW read BEFORE any kernel call (the connected
        // edge-corner graph forces one radius per component,
        // ADR-0043 D6.6/D1), the derived chain REPLAYED (the
        // verticals first, then — when the map declares the ring —
        // THE ACT, indivisible). Creation refuses loudly (RuntimeError
        // or ValueError) on every door's law — no node, no id
        // consumed. set_fillet_multi_radius is the UNIFORM silent
        // edit: every entry's radius set to the same value, the
        // whole contemporanea re-run.
        .def("add_fillet_multi_node",
             [](scene::Scene& s, const std::string& name,
                const std::vector<std::pair<std::string, double>>&
                    entries) {
                 brep::MultiFilletRecipe r;
                 r.entries.reserve(entries.size());
                 for (const auto& [edge, radius] : entries)
                     r.entries.push_back(
                         brep::MultiFilletEntry{edge, radius});
                 return s.add_fillet_multi_node(name, std::move(r));
             },
             nb::arg("name"), nb::arg("entries"),
             "Create a fillet contemporanea feature node from the "
             "recipe (the edge->radius map: a list of (edge, radius) "
             "pairs, the references the grammar's own form verbatim). "
             "The angles law is read BEFORE any kernel call; the "
             "derived chain replays (the verticals first, then the "
             "ring and corners act when the map declares the ring). "
             "Returns the new node id; raises ValueError/RuntimeError "
             "for every refusal (diagnosis + remedy).")
        .def("restore_fillet_multi_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name,
                const std::vector<std::pair<std::string, double>>&
                    entries) {
                 brep::MultiFilletRecipe r;
                 r.entries.reserve(entries.size());
                 for (const auto& [edge, radius] : entries)
                     r.entries.push_back(
                         brep::MultiFilletEntry{edge, radius});
                 return s.restore_fillet_multi_node(
                     node_id, name, std::move(r));
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("entries"),
             "Re-create a fillet contemporanea feature node with a "
             "PINNED id (command redo, the restore pattern): the "
             "recipe re-materializes through the find, the id the "
             "tree and the stacked commands know is the id back. "
             "Raises RuntimeError if the id is in use and "
             "ValueError/RuntimeError for every refusal.")
        .def("set_fillet_multi_radius",
             [](scene::Scene& s, std::uint32_t node_id,
                double radius) {
                 return s.set_fillet_multi_radius(node_id, radius);
             },
             nb::arg("node_id"), nb::arg("radius"),
             "Edit the contemporanea's radius — the UNIFORM silent "
             "edit (every entry's radius set to the same value, the "
             "whole map re-run): returns 'reference_resolved' when "
             "the feature re-ran, or the refusal text when it did "
             "not (the last good body kept, the visible state). The "
             "downstream chain re-runs with it.")
        .def("fillet_admission_multi",
             [](scene::Scene& s,
                const std::vector<std::pair<std::string, double>>&
                    entries) {
                 // THE VERDICT IS THE VALUE, never a throw (the
                 // rows' own contract — the picker calls this on
                 // every selection change): even an unexpected
                 // exception is ANSWERED as the verdict, its own
                 // words carried, never raised across the binding.
                 try {
                     const auto a =
                         s.fillet_admission_multi(entries);
                     nb::dict out;
                     out["admitted"] = a.admitted;
                     out["reason"] = a.reason;
                     out["operand_id"] = a.operand_id;
                     out["operand_name"] = a.operand_name;
                     return out;
                 } catch (const std::exception& e) {
                     nb::dict out;
                     out["admitted"] = false;
                     out["reason"] = std::string(
                         "fillet_admission_multi: the dry run itself "
                         "refused (an implementation defect, loud by "
                         "design) - ") + e.what();
                     out["operand_id"] = 0;
                     out["operand_name"] = std::string("");
                     return out;
                 }
             },
             nb::arg("entries"),
             "The contemporanea's Apply path as a DRY RUN (the "
             "picker's declaration door, the law said BEFORE every "
             "Apply): the same discovery, the same angles law, the "
             "same machine — nothing installed. Returns "
             "{admitted, reason, operand_id, operand_name}: the "
             "machine's own words verbatim when refused (the "
             "corner's radii named, the indivisibility's counts, the "
             "kernel's bounds), the operand the map resolves on "
             "either way. Never raises — the verdict is the value "
             "(the rows' own contract).")
        // ---- The chamfer's scene surface (G6 m6, ADR-0045 D7.4: the
        // picker and the bindings this morse's own door) --------------
        // add_chamfer_node creates the feature from the recipe (the
        // edge-reference STRING verbatim + the setback, named
        // fields): the operand is DISCOVERED by the find (the
        // genealogy implicit in the chain, never a stored address).
        // Creation refuses loudly (RuntimeError) on a dead
        // reference, an out-of-class operand or the typed bands —
        // no node, no id consumed. set_chamfer_setback is the
        // class-1 SILENT edit: ONE scene mutation, the re-run
        // answers through the find. chamfer_admission is the
        // Apply's own path as a DRY RUN — the picker's declaration
        // door (the rows declare before every Apply, D7.4's own
        // register): the verdict is the kernel's own words verbatim,
        // the operand named, nothing installed.
        .def("add_chamfer_node",
             [](scene::Scene& s, const std::string& name,
                const std::string& edge, double setback) {
                 brep::ChamferRecipe r;
                 r.edge_reference = edge;
                 r.setback = setback;
                 return s.add_chamfer_node(name, std::move(r));
             },
             nb::arg("name"), nb::arg("edge"), nb::arg("setback"),
             "Create a chamfer feature node from the recipe (the\n"
             "edge-reference string verbatim + the setback, the\n"
             "uniform retreat d). The operand is discovered by the\n"
             "find across the features' exact sides. Returns the\n"
             "new node id; raises RuntimeError for every refusal\n"
             "(diagnosis + remedy).")
        .def("restore_chamfer_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name,
                const std::string& edge, double setback) {
                 brep::ChamferRecipe r;
                 r.edge_reference = edge;
                 r.setback = setback;
                 return s.restore_chamfer_node(node_id, name,
                                               std::move(r));
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("edge"),
             nb::arg("setback"),
             "Re-create a chamfer feature node with a PINNED id\n"
             "(command redo of the application, the undo of a\n"
             "deletion — the restore pattern): the recipe\n"
             "re-materializes through the find, the id the tree and\n"
             "the stacked commands know is the id back. Raises\n"
             "RuntimeError if the id is in use (never a silent\n"
             "rebind) and ValueError/RuntimeError for every kernel\n"
             "refusal (diagnosis + remedy verbatim).")
        .def("set_chamfer_setback",
             [](scene::Scene& s, std::uint32_t node_id,
                double setback) {
                 return s.set_chamfer_setback(node_id, setback);
             },
             nb::arg("node_id"), nb::arg("setback"),
             "Edit the chamfer's setback (the class-1 SILENT edit,\n"
             "one scene mutation): returns 'reference_resolved'\n"
             "when the feature re-ran, or the refusal text when it\n"
             "did not (the last good body kept — the visible\n"
             "state). The DOWNSTREAM chain re-runs with it (every\n"
             "later feature of either species consuming this body).")
        .def("chamfer_admission",
             [](scene::Scene& s, const std::string& edge_reference,
                double setback) {
                 const auto a = s.chamfer_admission(edge_reference,
                                                   setback);
                 nb::dict out;
                 out["admitted"] = a.admitted;
                 out["reason"] = a.reason;
                 out["operand_id"] = a.operand_id;
                 out["operand_name"] = a.operand_name;
                 return out;
             },
             nb::arg("edge_reference"), nb::arg("setback"),
             "The chamfer Apply's own path as a DRY RUN (the\n"
             "picker's declaration door, G6 m6): the same\n"
             "chain-aware discovery, the same geometric dispatch,\n"
             "the same kernel admission — nothing installed.\n"
             "Returns {admitted, reason, operand_id,\n"
             "operand_name}: the kernel's own words verbatim when\n"
             "refused (the class families — the curved edges out\n"
             "by structural signature, the fillet-occupied corners\n"
             "with their seat; the typed bands with their bounds;\n"
             "the VANISHED death with the killer named), the\n"
             "operand the reference resolves on (the chain's\n"
             "CURRENT STATE) either way.")
        // The contemporanea's own surface (the fillet's pattern one
        // feature over): the many-edge recipe — the EDGE->SETBACK
        // MAP. The SETBACK LAW is read BEFORE any kernel call at
        // the door (the connected edge-corner graph forces one
        // setback per component, ADR-0045 D5.4), the derived chain
        // REPLAYED. The multi admission NEVER raises — the verdict
        // is the value (the rows' own contract).
        .def("add_chamfer_multi_node",
             [](scene::Scene& s, const std::string& name,
                const std::vector<std::pair<std::string, double>>&
                    entries) {
                 brep::MultiChamferRecipe r;
                 r.entries.reserve(entries.size());
                 for (const auto& [edge, setback] : entries)
                     r.entries.push_back(
                         brep::MultiChamferEntry{edge, setback});
                 return s.add_chamfer_multi_node(name,
                                                 std::move(r));
             },
             nb::arg("name"), nb::arg("entries"),
             "Create a chamfer contemporanea feature node from the\n"
             "recipe (the edge->setback map: a list of (edge,\n"
             "setback) pairs, the references the grammar's own form\n"
             "verbatim). The setback law is read BEFORE any kernel\n"
             "call; the derived chain replays (the verticals\n"
             "first, then the ring and miter act when the map\n"
             "declares the ring). Returns the new node id; raises\n"
             "ValueError/RuntimeError for every refusal (diagnosis\n"
             "+ remedy).")
        .def("restore_chamfer_multi_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name,
                const std::vector<std::pair<std::string, double>>&
                    entries) {
                 brep::MultiChamferRecipe r;
                 r.entries.reserve(entries.size());
                 for (const auto& [edge, setback] : entries)
                     r.entries.push_back(
                         brep::MultiChamferEntry{edge, setback});
                 return s.restore_chamfer_multi_node(
                     node_id, name, std::move(r));
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("entries"),
             "Re-create a chamfer contemporanea feature node with\n"
             "a PINNED id (command redo, the restore pattern): the\n"
             "recipe re-materializes through the find, the id the\n"
             "tree and the stacked commands know is the id back.\n"
             "Raises RuntimeError if the id is in use and\n"
             "ValueError/RuntimeError for every refusal.")
        .def("set_chamfer_multi_setback",
             [](scene::Scene& s, std::uint32_t node_id,
                double setback) {
                 return s.set_chamfer_multi_setback(node_id,
                                                    setback);
             },
             nb::arg("node_id"), nb::arg("setback"),
             "Edit the chamfer contemporanea's setback — the\n"
             "UNIFORM silent edit (every entry's setback set to\n"
             "the same value, the whole map re-run): returns\n"
             "'reference_resolved' when the feature re-ran, or the\n"
             "refusal text when it did not (the last good body\n"
             "kept, the visible state). The downstream chain\n"
             "re-runs with it.")
        .def("chamfer_admission_multi",
             [](scene::Scene& s,
                const std::vector<std::pair<std::string, double>>&
                    entries) {
                 // THE VERDICT IS THE VALUE, never a throw (the
                 // rows' own contract — the picker calls this on
                 // every selection change): even an unexpected
                 // exception is ANSWERED as the verdict, its own
                 // words carried, never raised across the binding.
                 try {
                     const auto a =
                         s.chamfer_admission_multi(entries);
                     nb::dict out;
                     out["admitted"] = a.admitted;
                     out["reason"] = a.reason;
                     out["operand_id"] = a.operand_id;
                     out["operand_name"] = a.operand_name;
                     return out;
                 } catch (const std::exception& e) {
                     nb::dict out;
                     out["admitted"] = false;
                     out["reason"] = std::string(
                         "chamfer_admission_multi: the dry run "
                         "itself refused (an implementation "
                         "defect, loud by design) - ") + e.what();
                     out["operand_id"] = 0;
                     out["operand_name"] = std::string("");
                     return out;
                 }
             },
             nb::arg("entries"),
             "The chamfer contemporanea's Apply path as a DRY RUN\n"
             "(the picker's declaration door, the setback law said\n"
             "BEFORE every Apply): the same discovery, the same\n"
             "setback law, the same machine — nothing installed.\n"
             "Returns {admitted, reason, operand_id, operand_name}:\n"
             "the machine's own words verbatim when refused (the\n"
             "corner's setbacks named with both values, the\n"
             "indivisibility's counts, the kernel's bounds), the\n"
             "operand the map resolves on either way. Never raises\n"
             "— the verdict is the value (the rows' own contract).")
        // ---- The ellipsoid primitive's scene surface (K1 m3) -------
        // add_ellipsoid_node creates the exact-side primitive from
        // the recipe (the semiaxes, named fields — the recipe the
        // sphere never paid, ADR-0042 D6): the body materializes at
        // creation, the node rides the file at v0.7 as its own kind.
        .def("add_ellipsoid_node",
             [](scene::Scene& s, const std::string& name,
                double equatorial, double polar) {
                 brep::EllipsoidRecipe r;
                 r.equatorial_radius = equatorial;
                 r.polar_semiaxis = polar;
                 return s.add_ellipsoid_node(name, std::move(r));
             },
             nb::arg("name"), nb::arg("equatorial"),
             nb::arg("polar"),
             "Create an ellipsoid primitive node (K1 m3, ADR-0042): "
             "the spheroid of revolution, semiaxes (equatorial a, "
             "polar c) — the exact body materialized from the recipe "
             "(2V/1E/1F, chi=2), the names 'elp#<id>:ellipsoid' and "
             "'elp#<id>:seam'. Returns the new node id; raises "
             "ValueError for the semiaxis class (finite and > 0, the "
             "ADR-0029 family).")
        .def("restore_sdf_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name, sdf::SDFBody body) {
                 return s.restore_sdf_node(node_id, name, std::move(body));
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("body"),
             "Re-create a plain SDF node with a PINNED id (command "
             "redo of create/delete). Builder tag + params are "
             "re-attached by the caller. Raises RuntimeError if the id "
             "is in use.")
        // ---- The exact cone primitive's scene surface (K1 m12,
        // ADR-0048 D1/D2/D3 — the seat's second door: the create
        // voice the binding never carried, the id-stable restore,
        // the two silent recipe edits. ONE registration per name
        // (the m11 correttiva's own law, paid at its cost).)
        .def("add_cone_node",
             [](scene::Scene& s, const std::string& name,
                double base_radius, double height) {
                 brep::ConeRecipe r;
                 r.base_radius = base_radius;
                 r.height = height;
                 return s.add_cone_node(name, std::move(r));
             },
             nb::arg("name"), nb::arg("base_radius"),
             nb::arg("height"),
             "Create an exact cone primitive node (K1 m10 born, K1 "
             "m12 voiced — ADR-0048): the wall patch plus the base "
             "disc, 3V/3E/2F, chi=2, the names 'con#<id>:cone', "
             "'con#<id>:base', 'con#<id>:rim1', 'con#<id>:rim2', "
             "'con#<id>:seam'. NO builder tag (the kind is the "
             "vocabulary, ADR-0046 D1). Returns the new node id; "
             "raises ValueError for the value class (finite and > 0, "
             "the ADR-0029 family).")
        .def("restore_cone_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name, double base_radius,
                double height) {
                 brep::ConeRecipe r;
                 r.base_radius = base_radius;
                 r.height = height;
                 return s.restore_cone_node(node_id, name,
                                            std::move(r));
             },
             nb::arg("node_id"), nb::arg("name"),
             nb::arg("base_radius"), nb::arg("height"),
             "Re-create an exact cone primitive node with a PINNED "
             "id (command redo of create/delete — the "
             "restore_sphere_node contract one family over, "
             "ADR-0027 D2). Raises ValueError for the value class, "
             "RuntimeError if the id is in use.")
        .def("set_cone_base_radius",
             [](scene::Scene& s, std::uint32_t node_id,
                double base_radius) {
                 return s.set_cone_base_radius(node_id, base_radius);
             },
             nb::arg("node_id"), nb::arg("base_radius"),
             "The class-1 SILENT base-radius edit (K1 m12, ADR-0048 "
             "D1 — the set_sphere_radius pattern one family over): "
             "ONE scene mutation, the recipe's own field, the body "
             "re-materialized from the recipe, the mesh marked "
             "dirty, the height at its authored value. Returns the "
             "new base radius; raises ValueError for the value "
             "class (finite and > 0) or if the node is not an exact "
             "cone.")
        .def("set_cone_height",
             [](scene::Scene& s, std::uint32_t node_id,
                double height) {
                 return s.set_cone_height(node_id, height);
             },
             nb::arg("node_id"), nb::arg("height"),
             "The class-1 SILENT height edit (K1 m12, ADR-0048 D1): "
             "the same road on the recipe's other field. Returns "
             "the new height; raises ValueError for the value class "
             "(finite and > 0) or if the node is not an exact cone.")
        // ---- The exact ellipsoid primitive's scene surface, the
        // silent edits half (K1 m12, ADR-0048 — the create half is
        // K1 m3's own above; the restore and the two edits are the
        // seat's third door. ONE registration per name.)
        .def("restore_ellipsoid_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name, double equatorial,
                double polar) {
                 brep::EllipsoidRecipe r;
                 r.equatorial_radius = equatorial;
                 r.polar_semiaxis = polar;
                 return s.restore_ellipsoid_node(node_id, name,
                                                 std::move(r));
             },
             nb::arg("node_id"), nb::arg("name"),
             nb::arg("equatorial"), nb::arg("polar"),
             "Re-create an exact ellipsoid primitive node with a "
             "PINNED id (command redo of create/delete — the "
             "restore_sphere_node contract two families over, "
             "ADR-0027 D2; the ellipsoid rode the file since v0.7). "
             "Raises ValueError for the semiaxis class, "
             "RuntimeError if the id is in use.")
        .def("set_ellipsoid_equatorial_radius",
             [](scene::Scene& s, std::uint32_t node_id,
                double equatorial) {
                 return s.set_ellipsoid_equatorial_radius(node_id,
                                                           equatorial);
             },
             nb::arg("node_id"), nb::arg("equatorial"),
             "The class-1 SILENT equatorial edit (K1 m12, "
             "ADR-0048 D1 — the set_sphere_radius pattern): ONE "
             "scene mutation, the recipe's own field, the body "
             "re-materialized, the mesh marked dirty, the polar at "
             "its authored value. Returns the new equatorial "
             "semiaxis; raises ValueError for the semiaxis class "
             "(finite and > 0) or if the node is not an exact "
             "ellipsoid.")
        .def("set_ellipsoid_polar_semiaxis",
             [](scene::Scene& s, std::uint32_t node_id,
                double polar) {
                 return s.set_ellipsoid_polar_semiaxis(node_id,
                                                       polar);
             },
             nb::arg("node_id"), nb::arg("polar"),
             "The class-1 SILENT polar edit (K1 m12, ADR-0048 D1): "
             "the same road on the recipe's other field. Returns "
             "the new polar semiaxis; raises ValueError for the "
             "semiaxis class (finite and > 0) or if the node is "
             "not an exact ellipsoid.")
        // ---- The exact sphere primitive's scene surface (K1 m11,
        // ADR-0047 D1/D3/D4 — the FIRST FORMAT-BEARING CONSUMER's
        // own doors: the create, the id-stable restore, the silent
        // radius edit) -----------------------------------------------
        .def("add_sphere_node",
             [](scene::Scene& s, const std::string& name,
                double radius) {
                 brep::SphereRecipe r;
                 r.radius = radius;
                 return s.add_sphere_node(name, std::move(r));
             },
             nb::arg("name"), nb::arg("radius"),
             "Create an exact sphere primitive node (K1 m11, "
             "ADR-0047): the recipe the census's last dash demanded "
             "(the radius, one named field), the exact body "
             "materialized from the recipe (2V/1E/1F, chi=2 — G1 "
             "unit 2's own writer, the names 'sph#<id>:sphere' and "
             "'sph#<id>:seam'). NO builder tag: the registry's "
             "'sphere' stays the SDF world's own (ADR-0047 D1). "
             "Returns the new node id; raises ValueError for the "
             "value class (finite and > 0, the ADR-0029 family).")
        .def("restore_sphere_node",
             [](scene::Scene& s, std::uint32_t node_id,
                const std::string& name, double radius) {
                 brep::SphereRecipe r;
                 r.radius = radius;
                 return s.restore_sphere_node(node_id, name,
                                               std::move(r));
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("radius"),
             "Re-create an exact sphere primitive node with a PINNED "
             "id (command redo of create/delete — the "
             "restore_chamfer_node contract on the primitive's own "
             "economy, ADR-0027 D2). Raises ValueError for the value "
             "class, RuntimeError if the id is in use.")
        .def("set_sphere_radius",
             [](scene::Scene& s, std::uint32_t node_id, double radius) {
                 return s.set_sphere_radius(node_id, radius);
             },
             nb::arg("node_id"), nb::arg("radius"),
             "The class-1 SILENT radius edit (K1 m11, ADR-0047 D3 — "
             "the set_fillet_radius pattern on the primitive's own "
             "economy): ONE scene mutation, the recipe's own field, "
             "the body re-materialized from the recipe, the mesh "
             "marked dirty. Returns the new radius; raises "
             "ValueError for the value class (finite and > 0) or "
             "if the node is not an exact sphere.")
        // ---- Extrude (ADR-0030 D2, unit 2) ----
        //
        // The extrude's scene surface, mirroring the subtract's:
        // creation from a LIVE sketch (closure is the precondition —
        // an open sketch raises the certificate's ValueError, nothing
        // is written), id-pinned re-creation for the command redo.
        // The recipe edits (distance/direction) go through unit 4's
        // dialog entries; the canvas does not exist yet.
        .def("add_extrude_node",
             [](scene::Scene& s, const std::string& name,
                std::uint32_t sketch_id, float distance, int direction) {
                 scene::OperationRecipe r;
                 r.type = scene::OperationType::Extrude;
                 r.sketch = sketch_id;
                 r.distance = distance;
                 r.direction = direction;
                 return s.add_operation_node(name, r);
             },
             nb::arg("name") = "", nb::arg("sketch"),
             nb::arg("distance") = 1.0f, nb::arg("direction") = 1,
             "Create an extrude operation from a LIVE closed sketch, "
             "materialized as the prism body (SlabZ-bounded). Raises "
             "ValueError for an open/uncertifiable sketch (nothing "
             "written), RuntimeError for a missing or non-sketch "
             "operand. Returns the new node id.")
        .def("restore_extrude_node",
             [](scene::Scene& s, std::uint32_t node_id, const std::string& name,
                std::uint32_t sketch_id, float distance, int direction) {
                 scene::OperationRecipe r;
                 r.type = scene::OperationType::Extrude;
                 r.sketch = sketch_id;
                 r.distance = distance;
                 r.direction = direction;
                 return s.restore_operation_node(node_id, name, r);
             },
             nb::arg("node_id"), nb::arg("name"), nb::arg("sketch"),
             nb::arg("distance") = 1.0f, nb::arg("direction") = 1,
             "Re-create an extrude operation node with a PINNED id "
             "(command redo). Raises RuntimeError if the id is in use "
             "or the sketch is missing — never a silent rebind.")
        .def("rebuild_operations",
             [](scene::Scene& s) {
                 const scene::OperationRebuildResult r =
                     scene::rebuild_operations(s);
                 nb::dict out;
                 out["rebuilt"] = r.rebuilt;
                 nb::list dang;
                 for (const auto id : r.dangling) dang.append(id);
                 out["dangling"] = dang;
                 nb::list pend;
                 for (const auto id : r.pending) pend.append(id);
                 out["pending"] = pend;
                 // THE ROOT RENAMES the pass followed (SK2-m1): the
                 // recipe strings a pending sketch root edit moved,
                 // with the declared map - the log's own material.
                 nb::list ren;
                 for (const scene::RootRenameNotice& notice :
                      r.renamed) {
                     nb::dict d;
                     d["node"] = notice.node;
                     d["from"] = notice.from;
                     d["to"] = notice.to;
                     d["map"] = notice.map;
                     ren.append(d);
                 }
                 out["renamed"] = ren;
                 return out;
             },
             "The DAG rebuild pass: re-materialize every operation node "
             "from the current operand bodies (topological order). "
             "Returns {\"rebuilt\": count, \"dangling\": [ids], "
             "\"pending\": [ids], \"renamed\": [{node, from, to, "
             "map}]}. Raises RuntimeError on cyclic references "
             "(structurally corrupt). The renamed list carries the "
             "reference_renamed instances a pending sketch root edit "
             "followed (the split's own emission - the map is consumed "
             "and drained by THIS pass, never serialized).")
        .def("set_operation_offset",
             [](scene::Scene& s, std::uint32_t node_id,
                float ox, float oy, float oz) {
                 scene::SceneNode* n = s.get_node_mut(node_id);
                 if (n == nullptr || !n->operation)
                     throw std::runtime_error(
                         "set_operation_offset: node " +
                         std::to_string(node_id) +
                         " is not an operation node");
                 if (n->operation->type != scene::OperationType::Subtract)
                     throw std::runtime_error(
                         "set_operation_offset: node " +
                         std::to_string(node_id) +
                         " is an extrude operation - the tool offset is "
                         "a subtract field (the extrude placement is "
                         "the recipe's distance/direction, ADR-0030 "
                         "D2)");
                 n->operation->offset_x = ox;
                 n->operation->offset_y = oy;
                 n->operation->offset_z = oz;
                 const scene::OperationRebuildResult r =
                     scene::rebuild_operations(s);
                 nb::dict out;
                 out["rebuilt"] = r.rebuilt;
                 nb::list dang;
                 for (const auto id : r.dangling) dang.append(id);
                 out["dangling"] = dang;
                 nb::list pend;
                 for (const auto id : r.pending) pend.append(id);
                 out["pending"] = pend;
                 nb::list ren;
                 for (const scene::RootRenameNotice& notice :
                      r.renamed) {
                     nb::dict d;
                     d["node"] = notice.node;
                     d["from"] = notice.from;
                     d["to"] = notice.to;
                     d["map"] = notice.map;
                     ren.append(d);
                 }
                 out["renamed"] = ren;
                 return out;
             },
             nb::arg("node_id"), nb::arg("offset_x"), nb::arg("offset_y"),
             nb::arg("offset_z"),
             "Edit an operation's tool placement (world coordinates) "
             "and re-materialize through the DAG pass. Returns the "
             "rebuild result dict (see rebuild_operations).")
        .def("operation_error",
             [](const scene::Scene& s, std::uint32_t node_id) {
                 return scene::operation_error(s, node_id);
             },
             nb::arg("node_id"),
             "The actionable dangling message for an operation node "
             "(empty string when the node is not dangling).");

    // ---- PERF 4: the display derivation's async road ------------------
    //
    // The worker's three entries (the contract at the
    // DisplaySourceSnapshot seat in scene.hpp): the SNAPSHOT taken on
    // the owner thread, the DERIVE pure on the snapshot (the GIL
    // RELEASED for its whole body — the UI thread stays live while
    // the worker tessellates), the LANDING on the owner thread
    // (Scene.land_fine_mesh above). The Python pipeline
    // (app/src/CAD_0/ui/display_pipeline.py) drives them; the level
    // ladder and the generation gate live THERE — this side stays
    // pure and stateless.
    nb::class_<scene::DisplaySourceSnapshot>(scene_mod, "DisplaySourceSnapshot")
        .def_prop_ro("kind", [](const scene::DisplaySourceSnapshot& s) {
            return scene::node_kind_name(s.kind);
        });

    scene_mod.def("snapshot_display_source",
        [](const scene::SceneNode& n) {
            return scene::snapshot_display_source(n);
        },
        nb::arg("node"),
        "Deep-copy what the display derivation needs from the node "
        "(the SDF tree for an sdf node, the exact B-Rep for a "
        "fillet/ellipsoid) — OWNER THREAD ONLY (it reads the live "
        "node); the worker owns the result and never touches the "
        "mutable scene.");

    nb::class_<scene::DisplayDerivation>(scene_mod, "DisplayDerivation")
        .def_prop_ro("mesh", [](const scene::DisplayDerivation& d)
                           -> const sdf::TriangleMesh& {
            return d.mesh;
        }, nb::rv_policy::reference_internal)
        .def_prop_ro("display_normals", [](const scene::DisplayDerivation& d) {
            // A view over the derivation's own vector, the derivation
            // object its owner (the mesh_bindings pattern — the arrays
            // die with the derivation, never before it).
            return nb::ndarray<nb::numpy, float, nb::ndim<2>>(
                const_cast<float*>(reinterpret_cast<const float*>(
                    d.display_normals.data())),
                {d.display_normals.size(), std::size_t(3)},
                nb::find(&d));
        });

    scene_mod.def("derive_display_mesh",
        [](const scene::DisplaySourceSnapshot& s,
           std::uint32_t resolution) {
            return scene::derive_display_mesh(s, resolution);
        },
        nb::arg("snapshot"), nb::arg("resolution"),
        // THE GIL RELEASE — the whole point of the async road: the
        // tessellation (the field evaluation, PERF 3's batch kernels,
        // the slice-streamed walk) runs with the interpreter lock
        // released, so the UI thread keeps living while the worker
        // derives. The function is pure (the snapshot alone is read),
        // so releasing the GIL around it is sound by construction.
        nb::call_guard<nb::gil_scoped_release>(),
        "Derive the display payload (mesh + display normals) from a "
        "snapshot at a resolution — PURE, any thread, GIL released: "
        "the same bytes update_meshes produces at the FINE level "
        "(the bit-identity law, scene.hpp's own seat).");

    // OrbitCamera — bind to Python so the viewport widget can use it
    auto cam_mod = m.def_submodule("camera", "Camera system");

    nb::class_<viewport::OrbitCamera>(cam_mod, "OrbitCamera")
        .def(nb::init<>())
        .def(nb::init<const math::Vec3f&, float, float, float>(),
             nb::arg("target"), nb::arg("distance"),
             nb::arg("yaw") = 0.0f, nb::arg("pitch") = 0.3f)
        .def_prop_ro("target", [](const viewport::OrbitCamera& c) { return c.target(); })
        .def("distance", &viewport::OrbitCamera::distance)
        .def("yaw", &viewport::OrbitCamera::yaw)
        .def("pitch", &viewport::OrbitCamera::pitch)
        .def("fov_y", &viewport::OrbitCamera::fov_y)
        .def("set_fov_y", &viewport::OrbitCamera::set_fov_y)
        .def("aspect", &viewport::OrbitCamera::aspect)
        .def("set_aspect", &viewport::OrbitCamera::set_aspect)
        .def("near_plane", &viewport::OrbitCamera::near_plane)
        .def("far_plane", &viewport::OrbitCamera::far_plane)
        .def("set_clip_planes", &viewport::OrbitCamera::set_clip_planes)
        .def("position", &viewport::OrbitCamera::position)
        .def("forward", &viewport::OrbitCamera::forward)
        .def("right", &viewport::OrbitCamera::right)
        .def("up", &viewport::OrbitCamera::up)
        .def("orbit", &viewport::OrbitCamera::orbit, nb::arg("delta_yaw"), nb::arg("delta_pitch"))
        .def("pan", &viewport::OrbitCamera::pan, nb::arg("dx_screen"), nb::arg("dy_screen"))
        .def("zoom", &viewport::OrbitCamera::zoom, nb::arg("factor"))
        .def("frame_bounds", [](viewport::OrbitCamera& c, const math::Bboxf& b) {
            c.frame_bounds(b);
        }, nb::arg("bounds"))
        .def("view_matrix", &viewport::OrbitCamera::view_matrix)
        .def("projection_matrix", &viewport::OrbitCamera::projection_matrix)
        .def("view_projection_matrix", &viewport::OrbitCamera::view_projection_matrix);

    // CommandStack — undo/redo support.
    // CommandStack is move-only (contains vector<unique_ptr<Command>>),
    // so we use nb::is_final to prevent nanobind from trying to generate
    // a copy constructor.
    //
    // Bug 4 note: next_undo_description()/next_redo_description() return
    // `const std::string&` pointing at a string owned by the Command
    // inside the stack. They used to be bound with `rv_policy::reference`,
    // which does NOT tie the lifetime to the stack — safe today only
    // because nanobind's std::string caster copies the characters into an
    // immutable Python str. The (misleading) policy is removed; the copy
    // semantics are what we actually want.
    auto cmd_mod = m.def_submodule("commands", "Undo/redo command stack");

    nb::class_<viewport::Command>(cmd_mod, "Command")
        .def("execute", &viewport::Command::execute)
        .def("undo", &viewport::Command::undo)
        .def("description", &viewport::Command::description);

    nb::class_<viewport::LambdaCommand, viewport::Command>(cmd_mod, "LambdaCommand")
        .def(nb::init<std::function<void()>, std::function<void()>, std::string>(),
             nb::arg("execute_fn"), nb::arg("undo_fn"), nb::arg("desc") = "command");

    nb::class_<viewport::CommandStack>(cmd_mod, "CommandStack", nb::is_final())
        .def(nb::init<>())
        .def(nb::init<std::size_t>(), nb::arg("max_size"))
        .def("push", [](viewport::CommandStack& cs, std::function<void()> exec_fn,
                        std::function<void()> undo_fn, std::string desc) {
            cs.push(std::move(exec_fn), std::move(undo_fn), std::move(desc));
        }, nb::arg("execute_fn"), nb::arg("undo_fn"), nb::arg("desc") = "command")
        .def("undo", &viewport::CommandStack::undo)
        .def("redo", &viewport::CommandStack::redo)
        .def("can_undo", &viewport::CommandStack::can_undo)
        .def("can_redo", &viewport::CommandStack::can_redo)
        .def("undo_count", &viewport::CommandStack::undo_count)
        .def("redo_count", &viewport::CommandStack::redo_count)
        .def("next_undo_description", &viewport::CommandStack::next_undo_description)
        .def("next_redo_description", &viewport::CommandStack::next_redo_description)
        .def("clear", &viewport::CommandStack::clear)
        .def("max_size", &viewport::CommandStack::max_size)
        .def("set_max_size", &viewport::CommandStack::set_max_size);
}
