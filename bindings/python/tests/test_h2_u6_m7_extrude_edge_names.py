"""H2 unit 6, morso 7 — THE EXTRUSION'S EDGE NAMES through the binding
(ADR-0054: the contour chain's edges enter the vocabulary).

The C++ side pins the whole table (tests/unit/brep/
test_h2_u6_m7_extrude_edge_names.cpp — the twelve names by address, the
adjacency read from the loops, the direction, the opposite sense, the
arc, the hole, the stability, the tavola). What THESE tests pin is the
problem the morso opens with, measured where the user meets it:

  * a rectangle sketch -> an extrusion -> ``CAD_0.brep.edge_query``
    answers TWELVE names (``rimlo(i)``, ``rimhi(i)``, ``joint(i)``) —
    the Fillet dialog's own enumeration no longer reads
    "0 edge(s) named";
  * a reference picked by name still resolves after save and reopen:
    the by-name query answers the same address before and after, and
    the fillet's admission (the Apply's own path as a dry run) finds
    the edge on the reloaded scene — never "names no edge".

Requires only the compiled extension (no numpy, no PySide6).
"""

from __future__ import annotations

import pytest

import CAD_0
from CAD_0 import brep as brep_mod
from CAD_0 import io as cad_io
from CAD_0 import scene as scene_mod

RIMLO = ["ext#1:rimlo({})".format(i) for i in range(4)]
RIMHI = ["ext#1:rimhi({})".format(i) for i in range(4)]
JOINT = ["ext#1:joint({})".format(i) for i in range(4)]
THE_TWELVE = RIMLO + RIMHI + JOINT


def _rect_chains(hx=1.0, hy=1.0):
    pts = [((-hx, -hy), (hx, -hy)), ((hx, -hy), (hx, hy)),
           ((hx, hy), (-hx, hy)), ((-hx, hy), (-hx, -hy))]
    return [scene_mod.SketchChain(
        [scene_mod.sketch_segment(p, q, True) for p, q in pts])]


def _edge_names(body):
    return [brep_mod.edge_query(body, i)["name"]
            for i in range(brep_mod.edge_count(body))]


def test_edge_query_returns_the_twelve_names():
    body = brep_mod.make_prism(_rect_chains(), 1.0, 1, 1)
    assert brep_mod.edge_count(body) == 12
    names = _edge_names(body)
    # Twelve non-empty, unique names — the table's strings by address.
    assert len(set(names)) == 12 and all(names)
    assert names == THE_TWELVE
    # The structure beside the string: [rimlo's row, i], depth 2.
    e = brep_mod.edge_query(body, 0)
    assert e["name"] == "ext#1:rimlo(0)"
    assert e["shape_id"]["path"][0] == 2 and e["shape_id"]["path"][1] == 0
    # The positional query's own fields intact (the pick's door).
    assert e["v0"] != e["v1"]
    # The faces' names did not move.
    faces = [brep_mod.face_query(body, i)["name"] for i in range(6)]
    assert faces == ["ext#1:lat({})".format(i) for i in range(4)] + \
        ["ext#1:cap(lo)", "ext#1:cap(hi)"]


def test_the_by_name_query_answers_the_addresses():
    """The structural door (never a parse of the string): the path
    [role's row, i] under the extrude's tables finds the edge the
    string names; the loud miss on a row/index the body lacks."""
    from CAD_0 import geometry as geom_mod
    body = brep_mod.make_prism(_rect_chains(), 1.0, 1, 1)
    rows = {"rimlo": 2, "rimhi": 3, "joint": 1}
    for address, name in enumerate(THE_TWELVE):
        token, i = name.split(":")[1].split("(")
        i = int(i.rstrip(")"))
        ref = geom_mod.ShapeId(geom_mod.FeatureId(1), [rows[token], i])
        assert brep_mod.query_edge_by_name(body, ref) == [address]
    with pytest.raises(ValueError):
        brep_mod.query_edge_by_name(
            body, geom_mod.ShapeId(geom_mod.FeatureId(1), [2, 4]))


def _sketch_prism(scene, name="Extrude"):
    sk = scene.add_sketch_node("Sketch", _rect_chains(), [])
    ex = scene.add_extrude_node(name, sketch=sk, distance=1.0,
                                direction=1)
    return sk, ex


def test_a_reference_resolves_after_save_and_reopen(tmp_path):
    scene = scene_mod.Scene()
    _sk, ex = _sketch_prism(scene)
    node = scene.get_node(ex)
    assert node.exact_brep is not None
    prefix = "ext#{}:".format(ex)
    before = _edge_names(node.exact_brep)
    assert before == [prefix + n.split(":", 1)[1] for n in THE_TWELVE]
    reference = prefix + "joint(0)"
    # The reference resolves BEFORE the save: the structural by-name
    # query ([joint's row, 0] under the extrude node's id) and the
    # fillet's admission (the STRING, matched whole) both find the edge.
    from CAD_0 import geometry as geom_mod
    ref = geom_mod.ShapeId(geom_mod.FeatureId(ex), [1, 0])
    addresses = brep_mod.query_edge_by_name(node.exact_brep, ref)
    assert addresses == [8]
    admission_before = scene.fillet_admission(reference, 0.1)
    assert "names no edge" not in admission_before["reason"]

    path = tmp_path / "spigoli.CAD_0"
    cad_io.save_native(str(path), scene)
    reopened = scene_mod.Scene()
    cad_io.load_native(str(path), reopened)
    loaded = reopened.get_node(ex)
    assert loaded is not None and loaded.exact_brep is not None
    # The same twelve names, the same reference, the same address.
    assert _edge_names(loaded.exact_brep) == before
    assert brep_mod.query_edge_by_name(loaded.exact_brep, ref) == addresses
    # The admission on the RELOADED scene: the edge is found (the
    # operand named) — the verdict is the kernel's own on both scenes.
    admission_after = reopened.fillet_admission(reference, 0.1)
    assert "names no edge" not in admission_after["reason"]
    assert admission_after["admitted"] == admission_before["admitted"]
    assert admission_after["operand_id"] == ex
