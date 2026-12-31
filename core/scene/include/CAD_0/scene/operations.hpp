// core/scene/include/CAD_0/scene/operations.hpp
//
// The Phase F document layer over the Scene (ADR-0027 D2): the DAG
// rebuild pass and the dangling-reference reporting.
//
// Ownership of the decisions, stated once:
//
//   * The recipe is the SOURCE OF TRUTH of an operation node; the
//     materialized body is derived state (materialize_operation in
//     scene.hpp — THE pure function of (recipe, operand bodies)).
//   * rebuild_operations() re-materializes every operation node from
//     the CURRENT operand bodies in topological order. The document
//     layer calls it after any mutation that can change an operand
//     body (param edit, node delete, node restore) — the same pass
//     serves edits, dangling detection and recovery.
//   * A dangling reference is VISIBLE, never silent (ADR-0005's
//     generation rule at feature granularity): the node keeps its
//     last materialized body (display continues), flags
//     operand_missing, and operation_error() carries the actionable
//     message. NOTHING ever re-picks a reference — recovery happens
//     when the operand returns WITH ITS ORIGINAL ID (the LIFO command
//     stack guarantees the order in-app).
//   * Naming operands by geometric signature is FORBIDDEN here
//     (ADR-0005's documented wrong turn; ADR-0027 D2 violation
//     clause): references are FeatureIds, nothing else.
//
#pragma once

#include "CAD_0/scene/scene.hpp"

#include <cstddef>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace CAD_0::scene {

// What one rebuild_operations() pass did.
struct OperationRebuildResult {
    // Operation nodes whose body was re-materialized this pass
    // (operand edits propagate; an unchanged input re-materializes
    // deterministically to the same body — the pass is idempotent).
    std::size_t rebuilt{0};

    // Operation nodes currently dangling (an operand id has no live
    // node). Their last materialized body is retained for display.
    std::vector<std::uint32_t> dangling;

    // Operation nodes currently PENDING (ADR-0030 D2 revision 1): the
    // operand exists but the profile does not certify — an edit
    // opened the chain or crossed entities. Like dangling, the last
    // materialized body is retained and operation_error() carries the
    // certificate's actionable message; recovery is the next edit
    // (close the chain) away, not a re-pick.
    std::vector<std::uint32_t> pending;

    // THE ROOT RENAMES THIS PASS FOLLOWED (SK2-m1, ADR-0057): the
    // feature recipes whose reference strings a pending sketch root
    // edit moved - the from/to names and the declared map, the log's
    // own material (reference_renamed, the class's first authored
    // instances riding the real edit path). Empty when no edit was
    // in play.
    std::vector<RootRenameNotice> renamed;
};

namespace detail {

// The rebuild core, shared by the in-memory pass (rebuild_operations)
// and the loader's pass 2 (io/native.cpp: rebuild from the recipe,
// catching stale caches — ADR-0027 D4). `nodes` addresses EVERY node
// of the document (lookup set); `notify` fires per re-materialized or
// state-changed node (the Scene wrapper routes it to mark_dirty; the
// loader passes a no-op — no scene exists yet).
inline OperationRebuildResult rebuild_operations_core(
    const std::vector<SceneNode*>& nodes,
    const std::function<void(std::uint32_t)>& notify,
    const std::map<std::uint32_t, brep::EditContext>* root_edits = nullptr) {
    OperationRebuildResult result;

    auto find = [&nodes](std::uint32_t id) -> SceneNode* {
        for (SceneNode* n : nodes)
            if (n->id == id) return n;
        return nullptr;
    };

    // Operation nodes in document order.
    std::vector<std::uint32_t> ops;
    for (const SceneNode* n : nodes)
        if (n->operation) ops.push_back(n->id);
    // No early return on an empty operation set (G2-u3 m4): the
    // FILLET nodes at the tail of this core re-run regardless — their
    // operands may be factory nodes, outside this subgraph.

    // Topological order over the operation subgraph (Kahn). Edges run
    // operand-operation -> dependent-operation over the RECIPE'S OWN
    // ROLE LIST (the D2 generalization: {target, tool} was the Phase F
    // hardcode; the subtract's two roles and the extrude's one are
    // instances of recipe_roles); a self-reference (an operand id ==
    // own id) contributes a self-loop and is caught by the same cycle
    // check.
    //
    // THE LODGINGS' CAPTURE (G2-u3 m4, the morse-5 register's item 7
    // redeemed): every operation's OLD tavola — the generation the
    // downstream fillet's reference was made against — is COPIED
    // into `old_tavole` BEFORE the re-materialization replaces it.
    // A COPY, never a move: a refused re-materialization keeps the
    // LODGED tavola with the last good body (the bookkeeping the
    // reference was made against), exactly as the body itself is
    // kept. The value semantics: the tavola ALONE suffices for the
    // old side (the resolution never needs the old body).
    std::map<std::uint32_t, brep::DescentTable> old_tavole;
    std::map<std::uint32_t, std::size_t> index;  // op id -> ops index
    for (std::size_t i = 0; i < ops.size(); ++i) index.emplace(ops[i], i);

    std::vector<std::vector<std::size_t>> dependents(ops.size());
    std::vector<std::size_t> indegree(ops.size(), 0);
    for (std::size_t i = 0; i < ops.size(); ++i) {
        const SceneNode* n = find(ops[i]);
        const OperationRecipe& r = *n->operation;
        for (const std::uint32_t operand : recipe_roles(r)) {
            const auto it = index.find(operand);
            if (it == index.end()) continue;  // not an operation: ready
            dependents[it->second].push_back(i);
            ++indegree[i];  // includes the self-loop case
        }
    }

    std::vector<std::size_t> ready;
    for (std::size_t i = 0; i < ops.size(); ++i)
        if (indegree[i] == 0) ready.push_back(i);
    std::vector<std::size_t> order;
    order.reserve(ops.size());
    while (!ready.empty()) {
        const std::size_t i = ready.back();
        ready.pop_back();
        order.push_back(i);
        for (const std::size_t d : dependents[i])
            if (--indegree[d] == 0) ready.push_back(d);
    }
    if (order.size() != ops.size()) {
        // Cycle: name the ids still stuck (they reference each other).
        std::string stuck;
        for (std::size_t i = 0; i < ops.size(); ++i)
            if (indegree[i] > 0)
                stuck += (stuck.empty() ? "" : ", ") + std::to_string(ops[i]);
        throw std::runtime_error(
            "rebuild_operations: cyclic operation references (node ids " +
            stuck + ") - an operation must reference its operands, never "
            "form a cycle (ADR-0027 D2; the file is structurally corrupt)");
    }

    // Materialize in topological order. Operands are looked up by id
    // AFTER their own re-materialization, so chains propagate in one
    // pass.
    for (const std::size_t i : order) {
        const std::uint32_t id = ops[i];
        SceneNode* n = find(id);
        const OperationRecipe& r = *n->operation;

        // Resolve the operands over the recipe's role list.
        std::vector<const SceneNode*> operands;
        bool missing = false;
        for (const std::uint32_t rid : recipe_roles(r)) {
            const SceneNode* op = find(rid);
            if (op == nullptr) {
                missing = true;
                break;
            }
            operands.push_back(op);
        }

        if (missing) {
            // Dangling — visible, never silent: keep the last good body
            // (for the loader: the file body — exactly the cached
            // last-good state ADR-0027 D4 defines), flag it, report it.
            // No rebind, no guess, no geometric-signature fallback. A
            // stale pending message would lie about a sketch that is
            // no longer there — it goes too.
            if (!n->operand_missing) {
                n->operand_missing = true;
                n->operation_pending = false;
                n->operation_pending_error.clear();
                if (notify) notify(id);
            }
            result.dangling.push_back(id);
            continue;
        }

        // All operands present: re-materialize. The extrude's
        // certificate can REFUSE the current sketch (an edit opened
        // the chain, or crossed entities): the refusal is the VISIBLE
        // PENDING STATE — last good body kept, the certificate's own
        // message (entities and points named) carried — NEVER a throw:
        // one pending node must not kill the document-wide pass (the
        // same philosophy as dangling, extended to the extrude's
        // precondition).
        try {
            if (!n->tavola.rows.empty())
                old_tavole[id] = n->tavola;  // the COPY (see above)
            n->body = materialize_operation(r, operands);
            n->mesh_dirty = true;
            n->operand_missing = false;
            n->operation_pending = false;
            n->operation_pending_error.clear();
            // The exact side re-materializes with the body (G1 unit
            // 3, ADR-0032 D6): the same no-drift rule — this pass,
            // creation and the loader's pass 2 share ONE definition.
            // A class refusal is recorded on the node (the SDF
            // display path stands); a pending profile never reaches
            // here, so the last good hybrid is kept with the last
            // good body.
            attach_operation_hybrid(*n, r, operands);
            if (notify) notify(id);
            ++result.rebuilt;
        } catch (const std::invalid_argument& e) {
            if (!n->operation_pending || n->operand_missing) {
                n->operation_pending = true;
                if (notify) notify(id);
            }
            n->operand_missing = false;
            n->operation_pending_error = e.what();
            result.pending.push_back(id);
        }
    }

    // THE FILLET AND CHAMFER FEATURES (G2-u3 m4, ADR-0039 D6 rung 4
    // — the CONTEMPORANEA, G5 m5 — and the CHAMFER, G6 m5,
    // ADR-0045 D7.1: one family, ONE leg, document order across all
    // four kinds): re-run AFTER the operations — the operands'
    // exact sides are current, and the captured lodgings serve the
    // class-4 answer (the generation the reference was made against,
    // the value the resolution reads). Document order (the array IS
    // the construction order: each recipe reads only what precedes
    // it — a forward reference finds nothing and the refusal names
    // it; the four kinds share the chain discipline, so ONE leg
    // keeps the order honest across them — a downstream single
    // reads the contemporanea's re-run body, never a stale one; a
    // chamfer on a fillet chain and the reverse die at the kernels'
    // own class walls, their own words).
    // One node's refusal never kills the pass (the Phase F
    // philosophy): the last good body is KEPT and the actionable
    // reason rides the refusal field of its own kind.
    // THE PENDING ROOT EDITS' GATE LEG (SK2-m1): the same doors now
    // carry the declared maps - the gate resolves the recipe strings
    // through the resolver before the naive name match is trusted (the
    // loader's pass 2 carries none: the map is never serialized, and a
    // load's references were made against the file's own generation).
    for (SceneNode* n : nodes) {
        if (n->chamfer_multi.has_value()) {
            attach_chamfer_multi(*n, nodes, &old_tavole, root_edits,
                                 &result.renamed);
        } else if (n->chamfer.has_value()) {
            attach_chamfer(*n, nodes, &old_tavole, root_edits,
                           &result.renamed);
        } else if (n->fillet_multi.has_value()) {
            attach_fillet_multi(*n, nodes, &old_tavole, root_edits,
                                &result.renamed);
        } else if (n->fillet.has_value()) {
            attach_fillet(*n, nodes, &old_tavole, root_edits,
                          &result.renamed);
        } else {
            continue;
        }
        if (notify) notify(n->id);
    }

    // THE ELLIPSOID NODES (K1 m3, ADR-0042 D6): the primitive re-runs
    // with the same pass — no operands, no ordering, no refusal path
    // (the value class is the loader's own door), the body derived
    // state rebuilt from the recipe exactly as every recipe's is.
    for (SceneNode* n : nodes) {
        if (!n->ellipsoid.has_value()) continue;
        attach_ellipsoid(*n);
        if (notify) notify(n->id);
    }

    // THE CONE NODES (K1 m10, ADR-0046 D6): the five-dash family's
    // primitive re-runs the same way — no operands, no ordering, no
    // refusal path (the value class the loader's own door), the
    // body derived state rebuilt from the recipe.
    for (SceneNode* n : nodes) {
        if (!n->cone.has_value()) continue;
        attach_cone(*n);
        if (notify) notify(n->id);
    }

    // THE EXACT SPHERE NODES (K1 m11, ADR-0047 D1): the first
    // format-bearing consumer's primitive re-runs the same way —
    // no operands, no ordering, no refusal path (the value class
    // the loader's own door), the body derived state rebuilt from
    // the recipe's ONE number (attach_sphere — the same pass the
    // panel's silent edit walks).
    for (SceneNode* n : nodes) {
        if (!n->sphere.has_value()) continue;
        attach_sphere(*n);
        if (notify) notify(n->id);
    }
    return result;
}

} // namespace detail

// The DAG rebuild pass (ADR-0027 D2). For every node carrying an
// OperationRecipe, re-materialize its body from the CURRENT operand
// bodies in topological order (an operand that is itself an operation
// is materialized first). Throws std::runtime_error — with the ids
// involved — on CYCLIC references: impossible to build in-app (an
// operation is created from live operands, so it is strictly newer
// than both), reachable only through a corrupt or hand-edited file,
// and exactly as corrupt as it sounds. A MISSING operand is not an
// error: it is the visible dangling state (see above).
inline OperationRebuildResult rebuild_operations(Scene& s) {
    std::vector<SceneNode*> nodes;
    nodes.reserve(s.node_count());
    for (std::size_t i = 0; i < s.node_count(); ++i)
        nodes.push_back(s.node_at(i));
    OperationRebuildResult result = detail::rebuild_operations_core(
        nodes, [&s](std::uint32_t id) { s.mark_dirty(id); },
        &s.pending_root_edits());
    // THE DRAIN: the map is ONE transition's declaration, consumed by
    // the pass that followed the gesture (renamed strings are current
    // now; a refused reference's string carries its own death). A
    // second pass never re-applies a spent map - the chase would be
    // its own mis-reference.
    s.clear_pending_root_edits();
    return result;
}

// The actionable dangling/pending message for the property panel /
// tree (ADR-0027 D2 + ADR-0030 D2 revision 1): empty when the node is
// a healthy operation. The PENDING case carries the certificate's own
// message (entities and points named, remedy included — unit 1's
// error paths, inherited for free). The DANGLING case names every
// missing operand by id and role, and the two remedies the state
// actually admits (undo the deletion — the operand returns with its
// original id — or delete the operation). Never a suggestion to
// "pick another operand": references are never re-picked.
inline std::string operation_error(const Scene& s, std::uint32_t id) {
    const SceneNode* n = s.get_node(id);
    if (n == nullptr || !n->operation) return {};

    if (n->operation_pending && !n->operand_missing)
        return "the sketch does not certify - " + n->operation_pending_error;

    if (!n->operand_missing) return {};

    const OperationRecipe& r = *n->operation;
    std::string out = "operand ";
    bool first = true;
    const auto roles = recipe_roles(r);
    for (std::size_t role = 0; role < roles.size(); ++role) {
        if (s.get_node(roles[role]) != nullptr) continue;
        if (!first) out += " and ";
        first = false;
        out += "#" + std::to_string(roles[role]) + " (" +
               recipe_role_name(r, role) + ")";
    }
    out += " was deleted - undo its deletion, or delete this operation "
           "(references are never re-picked automatically)";
    return out;
}

// The loader's pass-2 entry (ADR-0027 D4): the SAME DAG protocol over
// a bare node list — the parsed document, pre-install. Operands that
// exist re-materialize from the recipe (deterministic; catches stale
// cached bodies); a missing operand keeps the FILE body and enters
// the error state; cycles/self-references throw the explicit error.
inline OperationRebuildResult rebuild_document_operations(
    std::vector<SceneNode>& nodes) {
    std::vector<SceneNode*> ptrs;
    ptrs.reserve(nodes.size());
    for (SceneNode& n : nodes) ptrs.push_back(&n);
    return detail::rebuild_operations_core(ptrs, nullptr);
}

} // namespace CAD_0::scene
