# bindings/python/tests/test_sk2_m1_split.py
#
# SK2-m1 — IL TAGLIO through the bindings (ADR-0057, ADR-0036 D4's
# amendment landing its first real case): the split gesture, the root
# map it owes, and reference_renamed's FIRST AUTHORED INSTANCE (0036
# D3.2's registered boundary redeemed). The D5.4 pair — the naive
# positional id pointing at a DIFFERENT entity while the NAME follows
# the declared map — both halves in the SAME test, from Python,
# through the scene.
#
# The kernel's own answer (the probed truth this test pins): the
# split's +1 entity moves the prism out of the fillet's box-family
# signature (an n-entity prism matches the k = n-4 state and demands
# as many cylindrical flanks — a segment split adds an entity, never
# a flank), so the re-run refuses at the ADMISSION — visibly, the
# last good body kept, the recipe's string already renamed. NEVER
# relaxed here: widening that door to green a test would be
# laundering.
#
# Requires only the compiled extension (no numpy, no PySide6).
from __future__ import annotations

import math
import pathlib
import tempfile

import pytest

import CAD_0
from CAD_0 import brep as brep_mod
from CAD_0 import scene as scene_mod

V3 = CAD_0.math.Vec3f
H = 0.25
RIM2 = "ext#3:rimhi(2)"
RIM3 = "ext#3:rimhi(3)"
RIM0 = "ext#3:rimhi(0)"
WALL_WORDS = "cylindrical faces where the chain's counts declare"


def build_guide(reference=RIM2, with_fillet=True):
    """The vertical guide case: box#1 -> sk#2 [the rectangle chain] ->
    ext#3 -> sub#4 -> fil#5 on a NAMED rim of the extrude (the
    root-carrying vocabulary the edge-names delivery authored)."""
    s = scene_mod.Scene()
    box = s.add_node("Box", CAD_0.sdf.box(V3(1.0, 1.0, 1.0)))
    sk = s.add_sketch_node("Sketch")
    for a, b in [((-H, -H), (H, -H)), ((H, -H), (H, H)),
                 ((H, H), (-H, H)), ((-H, H), (-H, -H))]:
        s.sketch_add_entity(sk, 0, scene_mod.sketch_segment(a, b, True))
    ex = s.add_extrude_node("Extrude", sk, distance=3.0, direction=1)
    sub = s.add_operation_node("Subtract", target=box, tool=ex,
                               offset_z=-1.5)
    s.rebuild_operations()
    fil = None
    if with_fillet:
        fil = s.add_fillet_node("Fillet", reference, 0.05)
        s.rebuild_operations()
    return s, box, sk, ex, sub, fil


def _edge_id(s, ex, name):
    body = s.get_node(ex).exact_brep
    for i in range(brep_mod.edge_count(body)):
        info = brep_mod.edge_query(body, i)
        if info.get("name") == name:
            return info["shape_id"]
    return None


def test_the_split_lands_the_map_and_the_chain_stays_valid():
    s, _box, sk, ex, _sub, _fil = build_guide(with_fillet=False)
    emitted = s.sketch_split_entity(sk, 0, 0, 0.0, -H)
    chains = s.sketch_chains(sk)
    assert len(chains[0]) == 5                    # the middle insert
    assert chains[0][0]["b"] == (0.0, -H)          # the first half's end
    assert chains[0][1]["a"] == (0.0, -H)         # the born half's start
    assert chains[0][2]["a"] == (H, -H)           # the subsequent shift
    assert s.sketch_closed(sk)                     # never relaxed
    # THE EMITTED MAP: the whole disposition of the chain's roots —
    # the divided one absent, the rest identity-before/shift-after.
    assert emitted == [(1, 2), (2, 3), (3, 4)]
    s2, _b, sk2, _e, _s, _f = build_guide(with_fillet=False)
    assert s2.sketch_split_entity(sk2, 0, 2, 0.0, H) == \
        [(0, 0), (1, 1), (3, 4)]
    # The extrude re-materializes: five rims, the names shifted.
    r = s.rebuild_operations()
    assert r["rebuilt"] >= 1 and r["renamed"] == []
    # The map is DRAINED by the pass — one transition, one shot.
    s.rebuild_operations()
    assert s.rebuild_operations()["renamed"] == []


def test_the_guide_case_the_map_follows_the_first_authored_instance():
    """THE D5.4 PAIR, both halves in this test: after the split the
    POSITIONAL id names a DIFFERENT entity (the squatter holds the old
    address under the same string), while the declared map moves the
    NAME to the continuator — reference_renamed's FIRST AUTHORED
    INSTANCE, the log says so, the feature's attach re-runs on the
    followed string without any reselection."""
    s, _box, sk, ex, _sub, fil = build_guide()
    n = s.get_node(fil)
    digest_before = brep_mod.chain_digest(n.fillet_brep)
    old_id = _edge_id(s, ex, RIM2)

    emitted = s.sketch_split_entity(sk, 0, 0, 0.0, -H)
    assert emitted == [(1, 2), (2, 3), (3, 4)]
    r = s.rebuild_operations()

    # THE ADDRESS HALF OF THE PAIR (the naive positional): the same id
    # on the new body — held by the squatter (the shifted root 1's rim
    # now owns the name the recipe was made against).
    assert _edge_id(s, ex, RIM2) == old_id

    # THE NAME HALF (the map's follow): the recipe's string renamed,
    # the notice logged with from/to/map — never silence.
    n2 = s.get_node(fil)
    assert n2.fillet_edge == RIM3
    assert len(r["renamed"]) == 1
    notice = r["renamed"][0]
    assert notice["node"] == fil
    assert notice["from"] == RIM2
    assert notice["to"] == RIM3
    assert notice["map"] == \
        "sk#2:1 -> sk#2:2, sk#2:2 -> sk#2:3, sk#2:3 -> sk#2:4"

    # The kernel's own answer on the re-run (the counts' arithmetic —
    # never relaxed): the visible refusal, the last good body kept.
    assert WALL_WORDS in n2.fillet_refusal
    assert n2.fillet_brep is not None
    assert brep_mod.chain_digest(n2.fillet_brep) == digest_before

    # THE UNDO'S OWN GREEN (the command's material works): restore the
    # entities and the strings, rebuild — the fillet healthy again.
    s.restore_feature_references(fil, [RIM2])
    chains = s.sketch_chains(sk)
    s.sketch_remove_entity(sk, 0, 1)              # the born half out
    s.sketch_set_entity(
        sk, 0, 0, scene_mod.sketch_segment((-H, -H), (H, -H), True))
    r_undo = s.rebuild_operations()
    n3 = s.get_node(fil)
    assert n3.fillet_refusal == ""
    assert n3.fillet_edge == RIM2
    assert brep_mod.chain_digest(n3.fillet_brep) == digest_before


def test_the_split_on_the_referenced_entity_is_ambiguous_named():
    """The split ON the referenced entity: the divided root stays
    deliberately uncovered — the descent offers EVERY candidate, the
    refusal carries the class payload, the string DIES (cleared: the
    doors' own dead state, persistent across passes), the last good
    body kept."""
    s, _box, sk, ex, _sub, fil = build_guide(reference=RIM0)
    digest_before = brep_mod.chain_digest(s.get_node(fil).fillet_brep)

    (s.sketch_split_entity(sk, 0, 0, 0.0, -H))
    r = s.rebuild_operations()
    n = s.get_node(fil)
    # The words ARE the golden: the class code, every candidate by
    # name, the remedy.
    assert "reference_ambiguous" in n.fillet_refusal
    for k in range(5):
        assert "ext#3:rimhi({})".format(k) in n.fillet_refusal
    assert "reselect" in n.fillet_refusal
    assert n.fillet_edge == ""                     # the string died
    assert r["renamed"] == []
    assert n.fillet_brep is not None               # the last good kept
    assert brep_mod.chain_digest(n.fillet_brep) == digest_before
    # THE PERSISTENCE: a later pass (no map — drained) still refuses;
    # the cleared string never silently matches a squatter.
    s.rebuild_operations()
    assert s.get_node(fil).fillet_refusal != ""
    assert s.get_node(fil).fillet_brep is not None


def test_the_absence_of_declaration_leaves_the_trap_in_place():
    """Without a map/declaration the reference NEVER silently follows:
    the same edit authored by the bare surfaces (the only route before
    SK2-m1) leaves the recipe's string on the SQUATTER — the silent
    mis-reference, captured here by name — while the kernel's own wall
    answers the re-run; and the machine's answer for the naked
    positional is AMBIGUOUS (the C++ TU drives the resolver itself:
    without the declaration the candidates are offered, never
    followed)."""
    s, _box, sk, ex, _sub, fil = build_guide()
    old_id = _edge_id(s, ex, RIM2)
    # The bare edit: set + add, NO map emitted (the pre-SK2-m1 route).
    s.sketch_set_entity(
        sk, 0, 0, scene_mod.sketch_segment((-H, -H), (0.0, -H), True))
    s.sketch_set_entity(
        sk, 0, 1, scene_mod.sketch_segment((0.0, -H), (H, -H), True))
    s.sketch_set_entity(
        sk, 0, 2, scene_mod.sketch_segment((H, -H), (H, H), True))
    s.sketch_set_entity(
        sk, 0, 3, scene_mod.sketch_segment((H, H), (-H, H), True))
    s.sketch_add_entity(
        sk, 0, scene_mod.sketch_segment((-H, H), (-H, -H), True))
    r = s.rebuild_operations()
    assert r["renamed"] == []                       # nothing followed
    n = s.get_node(fil)
    # THE TRAP CAPTURED: the string still names the OLD name — which on
    # the new body is the SQUATTER (a different entity: the shifted
    # root 1's rim). No rename, no death: the mis-reference stands.
    assert n.fillet_edge == RIM2
    assert _edge_id(s, ex, RIM2) == old_id
    # The kernel's wall answers the naive re-run (the same counts'
    # arithmetic — the words the kernel's own).
    assert WALL_WORDS in n.fillet_refusal
    assert n.fillet_brep is not None


def test_the_degenerate_refusals_words_are_the_golden():
    """Every refusal is NAMED with its remedy — the words are the
    golden: the non-segment classes (the certificate's coincident-
    circle wall — the reading that wins over the brief's assumption),
    the joint band, the point outside the span, the whole-entity
    constraint on the divided root, the honest dispatch."""
    s, _box, sk, _ex, _sub, _fil = build_guide(with_fillet=False)
    with pytest.raises(ValueError, match="ON the entity's joint"):
        s.sketch_split_entity(sk, 0, 0, -H + 1e-5, -H)
    with pytest.raises(ValueError, match="projects OUTSIDE"):
        s.sketch_split_entity(sk, 0, 0, H + 0.75, -H)
    with pytest.raises(RuntimeError, match="no entity at chain"):
        s.sketch_split_entity(sk, 7, 0, 0.0, 0.0)
    with pytest.raises(RuntimeError, match="is not a sketch"):
        s.sketch_split_entity(_box, 0, 0, 0.0, 0.0)
    # The arc and the circle refuse by name (the same-circle wall).
    s_arc = scene_mod.Scene()
    sk_arc = s_arc.add_sketch_node("S")
    s_arc.sketch_add_entity(
        sk_arc, 0, scene_mod.sketch_arc((0.0, 0.0), 0.5, False, 0.0,
                                        math.pi))
    with pytest.raises(ValueError,
                       match="the arc class is not divisible"):
        s_arc.sketch_split_entity(sk_arc, 0, 0, 0.2, 0.2)
    with pytest.raises(ValueError, match="SAME circle"):
        s_arc.sketch_split_entity(sk_arc, 0, 0, 0.2, 0.2)
    s_c = scene_mod.Scene()
    sk_c = s_c.add_sketch_node("S")
    s_c.sketch_add_entity(
        sk_c, 0, scene_mod.sketch_circle((0.0, 0.0), 0.5, False))
    with pytest.raises(ValueError,
                       match="the circle class is not divisible"):
        s_c.sketch_split_entity(sk_c, 0, 0, 0.2, 0.2)
    # The whole-entity constraint owns the divided whole: the split
    # refuses whole (nothing written).
    s_len = scene_mod.Scene()
    sk_len = s_len.add_sketch_node("S")
    s_len.sketch_add_entity(
        sk_len, 0, scene_mod.sketch_segment((-0.5, 0.0), (0.5, 0.0),
                                            True))
    s_len.sketch_set_constraints(
        sk_len,
        [scene_mod.constraint_length(scene_mod.SketchEntityRef(0, 0),
                                      1.0)])
    with pytest.raises(RuntimeError,
                       match="addresses the DIVIDED entity as a whole"):
        s_len.sketch_split_entity(sk_len, 0, 0, 0.0, 0.0)
    assert len(s_len.sketch_chains(sk_len)[0]) == 1


def test_the_resolver_boundaries_stay_loud():
    """The registered boundaries stay LOUD under the emitted map's
    world (ADR-0036 D3.2): a GROUPED (multi-chain) reference under a
    map refuses naming the boundary; a map that moves a root ACROSS
    CHAINS refuses the same — never a silent fall-through. The
    generations are the m5 golden's (the circle chain's subtract);
    the GROUPED verdict is the registry view the multi-chain sketch
    stamps under."""
    box = brep_mod.make_box(V3(1.0, 1.0, 1.0), feature=1)
    tool = brep_mod.make_prism(
        [scene_mod.SketchChain(
            [scene_mod.sketch_circle((0.0, 0.0), 0.25, False)])],
        2.0, +1, feature=3)
    result = brep_mod.exact_subtract(
        box, tool, V3(0.0, 0.0, -0.5), feature=4,
        target=brep_mod.FeatureKind.Box,
        tool=brep_mod.FeatureKind.Extrude)
    tav = brep_mod.subtract_descent(result, box, tool)
    ops = [(1, brep_mod.FeatureKind.Box),
           (3, brep_mod.FeatureKind.Extrude)]
    geom_mod = CAD_0.geometry
    rim = None
    for i in range(brep_mod.edge_count(result)):
        info = brep_mod.edge_query(result, i)
        if info.get("name", "") == (
                "sub#4:isect[box#1:top \u00d7 ext#3:lat(0)]@hi"):
            rim = geom_mod.ShapeId(
                geom_mod.FeatureId(info["shape_id"]["feature"]),
                info["shape_id"]["path"])
            break
    assert rim is not None
    single_old = brep_mod.Generation(None, tav,
                                     brep_mod.FeatureKind.Subtract, ops)
    single_new = brep_mod.Generation(result, None,
                                     brep_mod.FeatureKind.Subtract, ops)
    cross = brep_mod.EditContext(root_map=[(0, 0, 1, 0)], sketch=2)
    with pytest.raises(ValueError, match="ACROSS CHAINS"):
        brep_mod.resolve(rim, single_old, single_new, cross)
    # THE GROUPED SIDE: a MULTI-CHAIN sketch's wall — the grouped
    # stamp 'ext#3:c0:lat(0)' (the path [group, role, root]) — under
    # the map: the boundary's own words, never a silent fall-through.
    rect = scene_mod.SketchChain([
        scene_mod.sketch_segment((-1.0, -0.5), (1.0, -0.5), True),
        scene_mod.sketch_segment((1.0, -0.5), (1.0, 0.5), True),
        scene_mod.sketch_segment((1.0, 0.5), (-1.0, 0.5), True),
        scene_mod.sketch_segment((-1.0, 0.5), (-1.0, -0.5), True)])
    hole = scene_mod.SketchChain(
        [scene_mod.sketch_circle((0.0, 0.0), 0.2, True)])
    prism = brep_mod.make_prism([rect, hole], 2.0, +1, feature=3)
    ext_tav = brep_mod.extrude_descent(prism, [rect, hole], 3, 2)
    grouped_old = brep_mod.Generation(
        None, ext_tav, brep_mod.FeatureKind.Extrude, [], True)
    grouped_new = brep_mod.Generation(
        prism, None, brep_mod.FeatureKind.Extrude, [], True)
    wall = None
    for i in range(brep_mod.face_count(prism)):
        info = brep_mod.face_query(prism, i)
        if info.get("name", "") == "ext#3:c0:lat(0)":
            wall = geom_mod.ShapeId(
                geom_mod.FeatureId(info["shape_id"]["feature"]),
                info["shape_id"]["path"])
            break
    assert wall is not None
    ctx = brep_mod.EditContext(root_map=[(0, 0, 0, 0)], sketch=2)
    with pytest.raises(ValueError, match="GROUPED"):
        brep_mod.resolve(wall, grouped_old, grouped_new, ctx)


def test_the_save_load_cycle_carries_the_map_never():
    """The map is derived state, NEVER serialized: the file carries
    the split's geometry and the recipe's CURRENT (followed) string;
    the loaded scene carries no pending edit, and the re-run's answer
    is the kernel's own (the same wall, the same words — the recipe
    the truth, the body derived state)."""
    s, _box, sk, _ex, _sub, fil = build_guide()
    s.sketch_split_entity(sk, 0, 0, 0.0, -H)
    r = s.rebuild_operations()
    assert len(r["renamed"]) == 1
    with tempfile.TemporaryDirectory() as tmp:
        path = str(pathlib.Path(tmp) / "split.CAD_0")
        CAD_0.io.save(path, s)
        s2 = scene_mod.Scene()
        CAD_0.io.load(path, s2)
        assert len(s2.sketch_chains(sk)[0]) == 5   # the geometry whole
        r2 = s2.rebuild_operations()
        assert r2["renamed"] == []                 # no map at load
        n = s2.get_node(fil)
        assert n.fillet_edge == RIM3                # the followed string
        assert WALL_WORDS in n.fillet_refusal      # the kernel's wall
        assert n.fillet_brep is None               # derived, refused
    # The un-split file for the contrast: the authored string.
    s3, _b, sk3, _e, _s, fil3 = build_guide()
    with tempfile.TemporaryDirectory() as tmp:
        path = str(pathlib.Path(tmp) / "plain.CAD_0")
        CAD_0.io.save(path, s3)
        s4 = scene_mod.Scene()
        CAD_0.io.load(path, s4)
        s4.rebuild_operations()
        assert s4.get_node(fil3).fillet_edge == RIM2
