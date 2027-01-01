# bindings/python/tests/test_sk2_m1_click_test_split.py
#
# SK2-m1 click-test, SINTOMO B — THE SPLIT AND ITS CONSTRAINTS, through
# the bindings (the maintainer's "dopo un po' di lavoro con Split
# compare un RuntimeError ... si sono persi i constraint"). Three
# facts this file pins, each one red on the base (96eb165):
#
#   1. THE REFUSED SPLIT IS WHOLE. The operand remap ran IN PLACE over
#      the node's list and the whole-entity refusal threw mid-list: the
#      constraints before the culprit stayed shifted while the entities
#      never split — a coincidence addressing an entity that does not
#      exist, a constraint the solver silently drops from the count.
#      The constraint set is a consumer of the root map like every
#      other: the refusal lands whole or the list never moves.
#   2. THE REFUSAL NAMES THE CONSTRAINT. The house's error carries the
#      constraint's own render (the solver's words), its position in
#      the authored list, and a remedy the workbench can actually walk
#      (the remove route takes the LAST constraint: the message says
#      how many sit after the culprit, or that none does).
#   3. THE MAP COVERS EVERY OPERAND. Point operands follow the halves
#      by their endpoint (the existing rule); a pin's FIELD operand
#      follows by its end — the start fields stay on the first half,
#      the end fields move to the born one (the pin addresses a point,
#      never the whole); the whole-entity operands refuse by name. An
#      operand on a shifted root moves with it, whatever the kind.
#
# Requires only the compiled extension (no numpy, no PySide6).
from __future__ import annotations

import pytest

import CAD_0
from CAD_0 import scene as scene_mod

H = 1.0
ER = scene_mod.SketchEntityRef
PR = scene_mod.SketchPointRef
PAR = scene_mod.SketchParamRef
END, START = True, False


def rectangle(constraints):
    """The four-segment closed rectangle with the authored list on it."""
    s = scene_mod.Scene()
    sk = s.add_sketch_node("Sketch")
    for a, b in [((-H, -H), (H, -H)), ((H, -H), (H, H)),
                 ((H, H), (-H, H)), ((-H, H), (-H, -H))]:
        s.sketch_add_entity(sk, 0, scene_mod.sketch_segment(a, b, True))
    s.sketch_set_constraints(sk, constraints)
    return s, sk


def corner_coincidences():
    """The four joints' coincidences — the hand-drawn rectangle's own
    list (the gesture authors exactly these)."""
    e = [ER(0, i) for i in range(4)]
    return [scene_mod.constraint_coincidence(PR(e[i], END),
                                             PR(e[(i + 1) % 4], START))
            for i in range(4)]


def shape(c):
    """The constraint's addressing: every operand as a plain tuple."""
    kind = str(c.kind)
    if kind in ("coincidence", "distance"):
        return (kind, (c.a.entity.chain, c.a.entity.entity, c.a.end),
                (c.b.entity.chain, c.b.entity.entity, c.b.end), c.value)
    if kind in ("parallel", "perpendicular", "tangent"):
        return (kind, (c.ea.chain, c.ea.entity), (c.eb.chain, c.eb.entity))
    if kind in ("length", "radius"):
        return (kind, (c.ea.chain, c.ea.entity), c.value)
    return (kind, (c.pin.entity.chain, c.pin.entity.entity, c.pin.field),
            c.value)


def shapes(s, sk):
    return [shape(c) for c in s.sketch_constraints(sk)]


def every_constraint_admits(s, sk):
    """The solver's own verdict on the recipe as it stands: every
    authored constraint still admits (an operand left addressing an
    entity that is not there is refused — the constraint the count
    silently drops)."""
    chains = [scene_mod.SketchChain(
        [scene_mod.sketch_segment(e["a"], e["b"], e["interior_left"])
         for e in chain]) for chain in s.sketch_chains(sk)]
    m = CAD_0.scene.SketchSolveModel(chains)
    for c in s.sketch_constraints(sk):
        record = m.add_constraint(c)
        assert record.admitted, record.message


def refuses(s, sk, chain, index, x, y):
    with pytest.raises(RuntimeError) as caught:
        s.sketch_split_entity(sk, chain, index, x, y)
    return str(caught.value)


# ---- 1. the refused split is whole --------------------------------------

def test_a_refused_split_leaves_the_constraint_list_whole():
    s, sk = rectangle(corner_coincidences() +
                      [scene_mod.constraint_length(ER(0, 0), 2.0 * H)])
    before = shapes(s, sk)
    assert len(before) == 5
    words = refuses(s, sk, 0, 0, 0.0, -H)
    assert "addresses the DIVIDED entity as a whole" in words
    # The entities never moved (the refusal precedes the write)...
    assert len(s.sketch_chains(sk)[0]) == 4
    # ...and NEITHER did the list: the four coincidences still address
    # the four entities the recipe has (base: the first one had
    # already followed a born half that was never born — s1.end = s2.start).
    assert shapes(s, sk) == before
    assert before[0] == ("coincidence", (0, 0, END), (0, 1, START), 0.0)
    # The solver agrees: every constraint still admits on the recipe.
    every_constraint_admits(s, sk)


def test_a_refused_split_is_whole_whatever_the_culprits_position():
    """The culprit last, in the middle, or repeated: the list never
    moves (the remap is computed on a copy and lands with the split)."""
    base = corner_coincidences()
    for culprit_at in (0, 2, 4):
        cs = list(base)
        cs.insert(culprit_at, scene_mod.constraint_length(ER(0, 1), 2.0 * H))
        s, sk = rectangle(cs)
        before = shapes(s, sk)
        words = refuses(s, sk, 0, 1, H, 0.0)
        assert "addresses the DIVIDED entity as a whole" in words
        assert shapes(s, sk) == before


# ---- 2. the refusal names the constraint --------------------------------

def test_the_refusal_names_the_constraint_and_the_route_to_its_removal():
    # The list: four coincidences, then the length on s0 — the culprit
    # is LAST: the remove route reaches it directly.
    s, sk = rectangle(corner_coincidences() +
                      [scene_mod.constraint_length(ER(0, 0), 2.0 * H)])
    words = refuses(s, sk, 0, 0, 0.0, -H)
    assert "the length |s0| = 2" in words            # the solver's render
    assert "constraint #5 of 5" in words             # its authored position
    assert "Constraints → Remove last constraint" in words
    assert "split another entity" in words
    # The culprit in the middle of the list: the message counts what
    # sits after it (the remove route takes the last — the user is told
    # how many to remove first, never sent to a route that cannot reach).
    s, sk = rectangle(corner_coincidences()[:2] +
                      [scene_mod.constraint_length(ER(0, 0), 2.0 * H)] +
                      corner_coincidences()[2:])
    words = refuses(s, sk, 0, 0, 0.0, -H)
    assert "constraint #3 of 5" in words
    assert "2 constraint(s) follow it" in words


def test_the_whole_entity_kinds_refuse_by_name():
    for make, name in [
            (lambda: scene_mod.constraint_length(ER(0, 0), 2.0 * H), "length"),
            (lambda: scene_mod.constraint_parallel(ER(0, 0), ER(0, 2)),
             "parallel"),
            (lambda: scene_mod.constraint_perpendicular(ER(0, 0), ER(0, 1)),
             "perpendicular")]:
        s, sk = rectangle(corner_coincidences() + [make()])
        before = shapes(s, sk)
        words = refuses(s, sk, 0, 0, 0.0, -H)
        assert name in words.lower(), (name, words)
        assert shapes(s, sk) == before


# ---- 3. the map covers every operand ------------------------------------

def test_the_shifted_roots_move_whatever_the_kind():
    """Every operand addressing a root AFTER the divided one moves +1:
    the split of s0 lands, and each constraint still binds the entity
    it bound before (by the map's own arithmetic)."""
    e = ER
    cs = corner_coincidences() + [
        scene_mod.constraint_length(e(0, 1), 2.0 * H),
        scene_mod.constraint_parallel(e(0, 1), e(0, 3)),
        scene_mod.constraint_perpendicular(e(0, 2), e(0, 3)),
        scene_mod.constraint_distance(PR(e(0, 1), START), PR(e(0, 2), END),
                                      1.5),
        scene_mod.constraint_pin(PAR(e(0, 2), 0), H),
    ]
    s, sk = rectangle(cs)
    s.sketch_split_entity(sk, 0, 0, 0.0, -H)
    got = shapes(s, sk)
    assert got[0] == ("coincidence", (0, 1, END), (0, 2, START), 0.0)
    assert got[1] == ("coincidence", (0, 2, END), (0, 3, START), 0.0)
    assert got[2] == ("coincidence", (0, 3, END), (0, 4, START), 0.0)
    assert got[3] == ("coincidence", (0, 4, END), (0, 0, START), 0.0)
    assert got[4] == ("length", (0, 2), 2.0 * H)
    assert got[5] == ("parallel", (0, 2), (0, 4))
    assert got[6] == ("perpendicular", (0, 3), (0, 4))
    assert got[7] == ("distance", (0, 2, START), (0, 3, END), 1.5)
    assert got[8] == ("pin", (0, 3, 0), H)


def test_the_divided_entitys_pin_fields_follow_their_end():
    """A pin addresses a POINT through a field: the start fields (x0,
    y0) stay on the first half — the root the divided entity keeps —
    and the end fields (x1, y1) move to the born half. Never the whole
    (base: refused as 'pin ... as a whole')."""
    e = ER(0, 0)
    s, sk = rectangle(corner_coincidences() + [
        scene_mod.constraint_pin(PAR(e, 0), -H),     # x0
        scene_mod.constraint_pin(PAR(e, 1), -H),     # y0
        scene_mod.constraint_pin(PAR(e, 2), H),       # x1
    ])
    s.sketch_split_entity(sk, 0, 0, 0.0, -H)
    got = shapes(s, sk)
    assert got[4] == ("pin", (0, 0, 0), -H)
    assert got[5] == ("pin", (0, 0, 1), -H)
    assert got[6] == ("pin", (0, 1, 2), H)
    # The pins still say the truth about the geometry they pin.
    chains = s.sketch_chains(sk)
    assert chains[0][0]["a"] == (-H, -H)      # the first half's start
    assert chains[0][1]["b"] == (H, -H)       # the born half's end
    every_constraint_admits(s, sk)


def test_the_split_chain_of_splits_keeps_every_operand_true():
    """Three consecutive splits (s0, then the born half, then s2): each
    list is the previous one remapped by that split's map only, and
    every constraint still admits on the recipe at every step."""
    s, sk = rectangle(corner_coincidences())
    steps = [(0, 0, 0.0, -H), (0, 1, H / 2, -H), (0, 3, H, 0.0)]
    for chain, index, x, y in steps:
        s.sketch_split_entity(sk, chain, index, x, y)
        every_constraint_admits(s, sk)
        assert s.sketch_closed(sk)
    assert [len(c) for c in s.sketch_chains(sk)] == [7]
    got = shapes(s, sk)
    assert got[0] == ("coincidence", (0, 2, END), (0, 3, START), 0.0)
    assert got[3] == ("coincidence", (0, 6, END), (0, 0, START), 0.0)
