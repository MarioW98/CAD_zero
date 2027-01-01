# bindings/python/tests/test_ui_sk2_m1_click_test_split.py
#
# SK2-m1 click-test, SINTOMO B through the canvas (the maintainer's
# "dopo un po' di lavoro con Split compare un RuntimeError ... si sono
# persi i constraint"), each fact red on the base (96eb165):
#
#   1. THE REFUSAL IN THE HOUSE'S WORDS. The macro rectangle (nine
#      constraints, thirteen consumptions) refuses the split of a side
#      BY NAME — the solver's
#      render, the authored position, the removal route — and the
#      canvas's channel never shows the exception's class name (the
#      base printed "gesture refused: RuntimeError: ...").
#   2. THE LIST SURVIVES THE REFUSAL. The base's in-place remap left
#      the four corner coincidences shifted over a half that was never
#      born: the DoF counter moved, the constraint list lied. Here the
#      node, the session and the counter all stand as they were.
#   3. ONE SESSION PER NODE. The base dropped the canvas's session at
#      every split and let a fresh one hydrate while the session the
#      main window registered for the node stayed on the pre-split
#      list. Here the registered session IS the canvas's, and it reads
#      the node's list at every step of an N-cycle of splits, undo and
#      redo — the recipe bit-identical at every revisit.
from __future__ import annotations

import gc
import pathlib
import tempfile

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
    for name in ("question", "critical", "warning", "information"):
        monkeypatch.setattr(
            QMessageBox, name,
            staticmethod(lambda *a, **k: QMessageBox.Discard))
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


def _open(win):
    from PySide6.QtWidgets import QApplication
    win.on_create_sketch()
    QApplication.instance().processEvents()
    assert win._sketch_views
    sid = max(win._sketch_views)
    canvas = win._sketch_views[sid]
    canvas.resize(800, 600)
    canvas.show()
    QApplication.instance().processEvents()
    return sid, canvas


def _drag(canvas, p0, p1, tool):
    from PySide6.QtCore import QPoint, Qt
    from PySide6.QtTest import QTest
    from PySide6.QtWidgets import QApplication
    canvas.set_tool(tool)
    s0 = canvas.world_to_screen(*p0)
    s1 = canvas.world_to_screen(*p1)
    QTest.mousePress(canvas, Qt.LeftButton, Qt.NoModifier,
                     QPoint(int(round(s0[0])), int(round(s0[1]))))
    QTest.mouseMove(canvas, QPoint(int(round(s1[0])), int(round(s1[1]))))
    QTest.mouseRelease(canvas, Qt.LeftButton, Qt.NoModifier,
                       QPoint(int(round(s1[0])), int(round(s1[1]))))
    QApplication.instance().processEvents()


def _split_click(canvas, world):
    _drag(canvas, world, world, "split")


def _open_authored(win, constraints):
    """A sketch whose chain AND constraint list are on the node BEFORE
    the view opens: the registered session hydrates on them (the
    session's own contract — no re-read needed at the setup)."""
    from PySide6.QtWidgets import QApplication
    from CAD_0 import scene as scene_mod
    H = 0.25
    s = win._scene
    sid = s.add_sketch_node("Sketch")
    for a, b in [((-H, -H), (H, -H)), ((H, -H), (H, H)),
                 ((H, H), (-H, H)), ((-H, H), (-H, -H))]:
        s.sketch_add_entity(sid, 0, scene_mod.sketch_segment(a, b, True))
    s.sketch_set_constraints(sid, constraints)
    win.open_sketch_view(sid)
    QApplication.instance().processEvents()
    canvas = win._sketch_views[sid]
    canvas.resize(800, 600)
    canvas.show()
    QApplication.instance().processEvents()
    return sid, canvas


def _shape(c):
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


def _shapes(constraints):
    return [_shape(c) for c in constraints]


def _coherent(win, sid):
    """The sketch's whole state agrees: the node's list, the registered
    session's list, and the solver's admission of every constraint."""
    from CAD_0.ui.sketch_workbench import SketchSolverSession
    s = win._scene
    session = win._sketch_sessions[sid]
    canvas = win._sketch_views[sid]
    assert canvas.session() is session
    assert _shapes(session.constraints()) == \
        _shapes(s.sketch_constraints(sid))
    model, refused = session._model_with_list(session.constraints())
    assert refused == []
    assert session.bill_text() == model.bill().describe()
    assert s.sketch_closed(sid)


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_macro_rectangle_refuses_by_name_and_the_list_stands(sketch_app):
    """The maintainer's own act: the Rectangle macro (nine constraints,
    thirteen consumptions — the bill's 16 - 13 = 3), then Split on a
    side — the refusal names the constraint, the channel never shows
    "RuntimeError", and NOTHING moved (node, session, DoF)."""
    win = sketch_app
    sid, canvas = _open(win)
    H = 0.25
    _drag(canvas, (1.0, 1.0), (5.0, 4.0), "rectangle")
    s = win._scene
    assert len(s.sketch_chains(sid)[0]) == 4
    session = win._sketch_sessions[sid]
    assert session.constraint_count() == 9
    before = _shapes(s.sketch_constraints(sid))
    bill_before = session.bill_text()
    undo_before = win._command_stack.undo_count()

    _split_click(canvas, (3.0, 1.0))              # the bottom side's middle
    msg = canvas.status_message
    # THE HOUSE'S WORDS: the named refusal, never the exception's class.
    assert msg.startswith(
        "gesture refused: Scene::sketch_split_entity: the constraint #")
    assert "RuntimeError" not in msg
    assert "addresses the DIVIDED entity as a whole" in msg
    assert "the constraint #5 of 9 (the parallel on (s0 ∥ s2), " in msg
    assert "4 constraint(s) follow it" in msg
    assert "Constraints → Remove last constraint takes the list's LAST" in msg
    # NOTHING MOVED: the entities, the node's list, the session's list,
    # the DoF counter, the undo stack.
    assert len(s.sketch_chains(sid)[0]) == 4
    assert _shapes(s.sketch_constraints(sid)) == before
    assert _shapes(session.constraints()) == before
    assert session.bill_text() == bill_before
    assert canvas.bill_text() == bill_before
    assert win._command_stack.undo_count() == undo_before
    _coherent(win, sid)
    # The next gestures still work on the intact sketch: the remove
    # route the message names takes the list's last two (the macro's
    # lengths), the refusal re-names itself over the shorter list (the
    # parallels and the perpendicular still own the whole), and the
    # list, the session and the counter agree at every step.
    canvas.remove_last_constraint()
    canvas.remove_last_constraint()
    assert session.constraint_count() == 7
    _split_click(canvas, (3.0, 1.0))
    assert "addresses the DIVIDED entity as a whole" in canvas.status_message
    assert "the constraint #5 of 7 (the parallel on (s0 ∥ s2), " \
        in canvas.status_message
    assert "2 constraint(s) follow it" in canvas.status_message
    _coherent(win, sid)


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_one_session_per_node_through_splits_undo_redo(sketch_app):
    """A chain carrying every following kind (the corner coincidences,
    a length on a side that only SHIFTS, a pin on a side that only
    shifts, a pin's END field on the divided side): two splits land, N
    undo/redo cycles run, and at every step the registered session is
    the canvas's, reads the node's list, the solver admits every
    constraint, the DoF counter is the graph's own, the recipe bytes
    are identical at every revisit of the same stack position."""
    import CAD_0
    from CAD_0 import scene as scene_mod
    from PySide6.QtWidgets import QApplication

    win = sketch_app
    H = 0.25
    ER, PR, PAR = (scene_mod.SketchEntityRef, scene_mod.SketchPointRef,
                   scene_mod.SketchParamRef)
    e = [ER(0, i) for i in range(4)]
    sid, canvas = _open_authored(win, [
        scene_mod.constraint_coincidence(PR(e[0], True), PR(e[1], False)),
        scene_mod.constraint_coincidence(PR(e[1], True), PR(e[2], False)),
        scene_mod.constraint_coincidence(PR(e[2], True), PR(e[3], False)),
        scene_mod.constraint_coincidence(PR(e[3], True), PR(e[0], False)),
        scene_mod.constraint_length(e[1], 2 * H),
        scene_mod.constraint_pin(PAR(e[2], 0), H),        # s2.x0
        scene_mod.constraint_pin(PAR(e[0], 2), H),        # s0.x1 (an END field)
    ])
    s = win._scene
    _coherent(win, sid)
    undo0 = win._command_stack.undo_count()

    with tempfile.TemporaryDirectory() as tmp:
        path = str(pathlib.Path(tmp) / "cycle.CAD_0")

        def saved():
            CAD_0.io.save(path, s)
            return pathlib.Path(path).read_bytes()

        _split_click(canvas, (0.0, -H))                # s0 -> [s0a, s0b, ..]
        assert len(s.sketch_chains(sid)[0]) == 5
        assert win._command_stack.undo_count() == undo0 + 1   # ONE entry
        _coherent(win, sid)
        got = _shapes(s.sketch_constraints(sid))
        assert got[0] == ("coincidence", (0, 1, True), (0, 2, False), 0.0)
        assert got[4] == ("length", (0, 2), 2 * H)
        assert got[5] == ("pin", (0, 3, 0), H)
        assert got[6] == ("pin", (0, 1, 2), H)          # the END field
        # followed to the born half
        after_first = saved()

        _split_click(canvas, (H / 2, -H))              # the born half again
        assert len(s.sketch_chains(sid)[0]) == 6
        assert win._command_stack.undo_count() == undo0 + 2
        _coherent(win, sid)
        top = saved()

        for _ in range(6):
            win._command_stack.undo()
            QApplication.instance().processEvents()
            _coherent(win, sid)
            assert saved() == after_first
            win._command_stack.undo()
            QApplication.instance().processEvents()
            _coherent(win, sid)
            assert len(s.sketch_chains(sid)[0]) == 4
            win._command_stack.redo()
            QApplication.instance().processEvents()
            _coherent(win, sid)
            assert saved() == after_first
            win._command_stack.redo()
            QApplication.instance().processEvents()
            _coherent(win, sid)
            assert saved() == top
            assert len(s.sketch_chains(sid)[0]) == 6
        # The ids never drifted: the sketch is the same node.
        assert s.get_node(sid) is not None


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_refused_split_inside_a_cycle_leaves_no_trace(sketch_app):
    """The maintainer's "dopo un po'": a refused split between two
    landed ones, then undo across all three positions — the list at
    every position is the list that position authored (the base's
    half-shifted list survived into the undo's restore)."""
    from CAD_0 import scene as scene_mod
    from PySide6.QtWidgets import QApplication

    win = sketch_app
    H = 0.25
    ER = scene_mod.SketchEntityRef
    sid, canvas = _open_authored(win, [
        scene_mod.constraint_length(ER(0, 2), 2 * H)])   # on the TOP side
    s = win._scene
    _coherent(win, sid)
    undo0 = win._command_stack.undo_count()

    _split_click(canvas, (0.0, -H))                    # lands (s0)
    assert win._command_stack.undo_count() == undo0 + 1
    landed = _shapes(s.sketch_constraints(sid))
    _split_click(canvas, (0.0, H))                     # s2 now: REFUSED
    assert "addresses the DIVIDED entity as a whole" in canvas.status_message
    assert "RuntimeError" not in canvas.status_message
    assert win._command_stack.undo_count() == undo0 + 1  # no entry
    _coherent(win, sid)
    assert _shapes(s.sketch_constraints(sid)) == landed
    _split_click(canvas, (H, 0.0))                     # the right side: lands
    assert win._command_stack.undo_count() == undo0 + 2
    _coherent(win, sid)
    for _ in range(4):
        win._command_stack.undo()
        QApplication.instance().processEvents()
        _coherent(win, sid)
        assert _shapes(s.sketch_constraints(sid)) == landed
        win._command_stack.undo()
        QApplication.instance().processEvents()
        _coherent(win, sid)
        assert _shapes(s.sketch_constraints(sid)) == \
            [("length", (0, 2), 2 * H)]
        win._command_stack.redo()
        QApplication.instance().processEvents()
        win._command_stack.redo()
        QApplication.instance().processEvents()
        _coherent(win, sid)
        assert len(s.sketch_chains(sid)[0]) == 6
