# bindings/python/tests/test_ui_sketch_inference.py
#
# SK1 m1 — THE GESTURE'S INFERENCE THROUGH THE SCENE (ADR-0055):
# offscreen, the real MainWindow + the real SketchCanvas driven with
# injected mouse events (QTest) — the same handlers a hand triggers.
# The C++ TU (tests/unit/sdf/test_sk1_m1_inference.cpp) judges the pure
# function headless; THESE tests pin what crosses to the recipe:
#
#   the gesture authors entity + constraints  -> test_the_gesture_authors_
#                                                 entity_and_constraints
#   ONE undo, redo id-stabile                 -> test_one_undo_redo_id_stable
#   the recipe bit-identical to the re-run    -> test_the_recipe_is_bit_
#                                                 identical_to_the_rerun
#   the H/V VALUE, visible; no constraint     -> test_the_hv_value_snap_is_
#                                                 visible_and_no_constraint
#   Shift suppresses: raw values, nothing     -> test_shift_suppresses_the_snaps
#   a declined proposal is visible, named     -> test_a_declined_proposal_is_
#                                                 visible_by_name
from __future__ import annotations

import gc
import math

import pytest


def _pyside6_available() -> bool:
    try:
        import importlib.util
        return importlib.util.find_spec("PySide6") is not None
    except ImportError:
        return False


@pytest.fixture()
def sketch_app(monkeypatch):
    pytest.importorskip("PySide6")
    monkeypatch.setenv("QT_QPA_PLATFORM", "offscreen")
    from PySide6.QtWidgets import QApplication, QMessageBox

    monkeypatch.setattr(
        QMessageBox, "question",
        staticmethod(lambda *a, **k: QMessageBox.Discard))
    monkeypatch.setattr(
        QMessageBox, "critical", staticmethod(lambda *a, **k: None))
    monkeypatch.setattr(
        QMessageBox, "warning", staticmethod(lambda *a, **k: None))
    app = QApplication.instance() or QApplication([])
    from CAD_0.ui.main_window import MainWindow

    window = MainWindow()
    window._current_path = None
    yield window
    from PySide6.QtCore import QCoreApplication, QEvent
    window.close()
    window.deleteLater()
    QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)
    app.processEvents()
    del window
    gc.collect()


def _seed_sketch(win, chains):
    from PySide6.QtCore import Qt
    from PySide6.QtWidgets import QTreeWidgetItem
    sid = win._scene.add_sketch_node("S", chains)
    item = QTreeWidgetItem([win._scene.get_node(sid).name, "Sketch"])
    item.setData(0, Qt.UserRole, sid)
    win._feature_tree.addTopLevelItem(item)
    return sid


def _canvas_for(win, sid):
    canvas = win.open_sketch_view(sid)
    assert canvas is not None
    canvas.resize(800, 600)
    canvas.show()
    # The deterministic view the D6 smoke pins: 60 px per world unit.
    canvas._center = (0.0, 0.0)
    canvas._scale = 60.0
    return canvas


def _pt(canvas, wx, wy):
    from PySide6.QtCore import QPoint
    sx, sy = canvas.world_to_screen(wx, wy)
    return QPoint(int(round(sx)), int(round(sy)))


def _draw_segment(canvas, p0, p1, shift=False):
    """An injected press-drag-release at WORLD points; Shift at the
    release suppresses the snaps (ADR-0055)."""
    from PySide6.QtCore import Qt
    from PySide6.QtTest import QTest
    mods = Qt.ShiftModifier if shift else Qt.NoModifier
    canvas.set_tool("segment")
    QTest.mousePress(canvas, Qt.LeftButton, Qt.NoModifier, _pt(canvas, *p0))
    QTest.mouseMove(canvas, _pt(canvas, *p1))
    QTest.mouseRelease(canvas, Qt.LeftButton, mods, _pt(canvas, *p1))


def _seg_chain(points):
    import CAD_0
    scene = CAD_0.scene
    return scene.SketchChain(
        [scene.sketch_segment(a, b, True) for a, b in zip(points, points[1:])])


def _constraints(win, sid):
    out = []
    for c in win._scene.sketch_constraints(sid):
        out.append((c.kind, (c.a.entity.chain, c.a.entity.entity, c.a.end),
                    (c.b.entity.chain, c.b.entity.entity, c.b.end),
                    (c.ea.chain, c.ea.entity), (c.eb.chain, c.eb.entity),
                    c.value))
    return out


def _recipe_bytes(win, sid, path):
    """The sketch node's recipe as the file writes it — the chains and
    the constraints, through the serializer (bit-identical or not)."""
    from CAD_0 import io as cad_io
    cad_io.save_native(str(path), win._scene)
    return path.read_bytes()


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_gesture_authors_entity_and_constraints(sketch_app):
    """The press 3 px off an existing endpoint, the release 4 px off
    another: the segment lands EXACTLY on both, joins the start's
    chain, and its two coincidences are in the recipe — ONE undo
    entry for entity and constraints together."""
    win = sketch_app
    sid = _seed_sketch(win, [_seg_chain([(0.0, 0.0), (2.0, 0.0)]),
                             _seg_chain([(5.0, 5.0), (7.0, 5.0)])])
    canvas = _canvas_for(win, sid)
    before = win._command_stack.undo_count()
    assert canvas.inference_message() == ""

    _draw_segment(canvas, (0.05, 0.0), (7.0 - 4.0 / 60.0, 5.0))

    assert win._command_stack.undo_count() == before + 1   # ONE entry
    chains = win._scene.sketch_chains(sid)
    assert len(chains) == 2
    assert len(chains[0]) == 2                # joined the start's chain
    seg = chains[0][1]
    assert seg["a"] == (0.0, 0.0)             # the pointer was 0.05 off
    assert seg["b"] == (7.0, 5.0)             # the pointer was 4 px off
    assert _constraints(win, sid) == [
        ("coincidence", (0, 1, False), (0, 0, False), (0, 0), (0, 0), 0.0),
        ("coincidence", (0, 1, True), (1, 0, True), (0, 0), (0, 0), 0.0),
    ]
    # Visible: the words name both landings and both coincidences.
    words = canvas.inference_message()
    assert "start → c0 s0.start" in words
    assert "end → c1 s0.end" in words
    assert words.count("coincidence authored") == 2
    # The graph's own voice: the two coincidences consumed.
    assert canvas.bill_text() == "12 - 4 = 8 free"
    assert canvas.status_message == ""


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_one_undo_redo_id_stable(sketch_app, tmp_path):
    """ONE undo removes the entity AND its constraints; the redo
    re-executes from the restored state — the same chain, the same
    index, the same positions in the append-only list."""
    win = sketch_app
    sid = _seed_sketch(win, [_seg_chain([(0.0, 0.0), (2.0, 0.0)]),
                             _seg_chain([(5.0, 5.0), (7.0, 5.0)])])
    canvas = _canvas_for(win, sid)
    _draw_segment(canvas, (0.05, 0.0), (7.0 - 4.0 / 60.0, 5.0))
    stack = win._command_stack
    count = stack.undo_count()
    landed = _constraints(win, sid)

    stack.undo()
    assert stack.undo_count() == count - 1
    assert _constraints(win, sid) == []
    assert len(win._scene.sketch_chains(sid)[0]) == 1
    assert canvas.bill_text() == "8 - 0 = 8 free"

    stack.redo()
    assert stack.undo_count() == count
    assert _constraints(win, sid) == landed           # the same positions
    assert win._scene.sketch_chains(sid)[0][1]["a"] == (0.0, 0.0)
    assert canvas.bill_text() == "12 - 4 = 8 free"


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_recipe_is_bit_identical_to_the_rerun(sketch_app, tmp_path):
    """The same gesture re-drawn after an undo — another hand, another
    sub-pixel landing inside the radius — leaves the file BYTE-IDENTICAL:
    the snaps absorb the noise, the proposals never depend on it."""
    win = sketch_app
    sid = _seed_sketch(win, [_seg_chain([(0.0, 0.0), (2.0, 0.0)]),
                             _seg_chain([(5.0, 5.0), (7.0, 5.0)])])
    canvas = _canvas_for(win, sid)
    _draw_segment(canvas, (0.05, 0.0), (7.0 - 4.0 / 60.0, 5.0))
    first = _recipe_bytes(win, sid, tmp_path / "first.CAD_0")

    win._command_stack.undo()
    _draw_segment(canvas, (-0.06, 0.02), (7.03, 5.04))
    second = _recipe_bytes(win, sid, tmp_path / "second.CAD_0")
    assert second == first
    assert len(first) > 0


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_hv_value_snap_is_visible_and_no_constraint(sketch_app):
    """A segment within the angular band of an axis: the free
    coordinate takes the anchor's — a VALUE, written and NAMED, never
    a constraint (the axes family is queued, ADR-0040 D1)."""
    win = sketch_app
    sid = _seed_sketch(win, [])
    canvas = _canvas_for(win, sid)
    band = 2.0 * math.pi / 180.0
    _draw_segment(canvas, (0.0, 0.0), (4.0, 4.0 * math.tan(band) * 0.5))
    seg = win._scene.sketch_chains(sid)[0][0]
    assert seg["a"] == (0.0, 0.0)
    assert seg["b"][0] == 4.0
    assert seg["b"][1] == 0.0                    # y1 := y0
    assert _constraints(win, sid) == []
    words = canvas.inference_message()
    assert words.startswith("horizontal: y1 := y0 = 0")
    assert "a VALUE, not a constraint" in words
    assert "axes family is queued" in words


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_shift_suppresses_the_snaps(sketch_app):
    """Shift at the release: the pointer's raw values, no snap, no
    constraint, nothing inferred — the way to draw a near-miss."""
    win = sketch_app
    sid = _seed_sketch(win, [_seg_chain([(0.0, 0.0), (2.0, 0.0)])])
    canvas = _canvas_for(win, sid)
    _draw_segment(canvas, (0.05, 0.0), (2.03, -0.02), shift=True)
    chains = win._scene.sketch_chains(sid)
    assert len(chains) == 2                       # not joined
    seg = chains[1][0]
    # Raw: the pointer's pixel-rounded world positions, verbatim.
    for got, want in ((seg["a"], (0.05, 0.0)), (seg["b"], (2.03, -0.02))):
        q = _pt(canvas, *want)
        assert got == canvas.screen_to_world(q.x(), q.y())
    assert _constraints(win, sid) == []
    assert canvas.inference_message() == ""
    assert canvas.status_message == ""


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_a_declined_proposal_is_visible_by_name(sketch_app):
    """A landing the vocabulary cannot constrain (the end on a
    circle's quadrant): the VALUE snaps, the implied coincidence is
    DECLINED with its reason on the canvas — never a silent drop."""
    import CAD_0
    scene = CAD_0.scene
    win = sketch_app
    sid = _seed_sketch(win, [scene.SketchChain(
        [scene.sketch_circle((5.0, 0.0), 1.0, False)])])
    canvas = _canvas_for(win, sid)
    _draw_segment(canvas, (-3.0, 3.0), (5.0, 1.1))
    seg = win._scene.sketch_chains(sid)[1][0]
    assert seg["b"][0] == pytest.approx(5.0, abs=1e-6)
    assert seg["b"][1] == pytest.approx(1.0, abs=1e-6)
    assert _constraints(win, sid) == []
    words = canvas.inference_message()
    assert "end → s0 quadrant 1" in words   # the chain elided: one chain
    assert "the coincidence (the end = s0 quadrant 1): " in words
    assert "addresses endpoints only" in words
