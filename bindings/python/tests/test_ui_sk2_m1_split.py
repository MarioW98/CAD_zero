# bindings/python/tests/test_ui_sk2_m1_split.py
#
# SK2-m1 — THE SPLIT GESTURE through the canvas (ADR-0057): the click
# on a chain entity divides it at the projected point, ONE command on
# the shared stack carries the whole act (the split + the emitted root
# map consumed by the rebuild inside the command + the downstream
# recipes' renames), the undo restores the entities, the constraints
# and the reference strings together, the redo re-executes the same
# split — id-stable, the recipe bit-identical across an N=10 cycle.
# The rename's OWN LOG lands on the canvas's pinned channel.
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
    monkeypatch.setattr(
        QMessageBox, "question",
        staticmethod(lambda *a, **k: QMessageBox.Discard))
    monkeypatch.setattr(
        QMessageBox, "critical",
        staticmethod(lambda *a, **k: None))
    monkeypatch.setattr(
        QMessageBox, "warning",
        staticmethod(lambda *a, **k: None))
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


def _guide_dag(win, sid):
    """The vertical guide case's DAG authored from the scene surfaces:
    ext -> sub -> fil on a NAMED rim of the extrude (the canvas's own
    scene and command stack)."""
    import CAD_0
    from CAD_0 import scene as scene_mod
    V3 = CAD_0.math.Vec3f
    H = 0.25
    s = win._scene
    box = s.add_node("Box", CAD_0.sdf.box(V3(1.0, 1.0, 1.0)))
    for a, b in [((-H, -H), (H, -H)), ((H, -H), (H, H)),
                 ((H, H), (-H, H)), ((-H, H), (-H, -H))]:
        s.sketch_add_entity(
            sid, 0, scene_mod.sketch_segment(a, b, True))
    ex = s.add_extrude_node("Extrude", sid, distance=3.0, direction=1)
    sub = s.add_operation_node("Subtract", target=box, tool=ex,
                                offset_z=-1.5)
    s.rebuild_operations()
    fil = s.add_fillet_node("Fillet", "ext#3:rimhi(2)", 0.05)
    s.rebuild_operations()
    return box, ex, sub, fil


def _split_click(canvas, world):
    from PySide6.QtCore import QPoint, Qt
    from PySide6.QtTest import QTest
    canvas.set_tool("split")
    hit = canvas.world_to_screen(*world)
    QTest.mouseClick(canvas, Qt.LeftButton, Qt.NoModifier,
                     QPoint(int(round(hit[0])), int(round(hit[1]))))


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_split_gesture_one_command_the_rename_logged(sketch_app):
    """The click on the first segment's midpoint: TWO entities where
    one was, ONE undo entry, the reference RENAMED (the first authored
    instance) with the log on the pinned channel, the re-run's own
    answer the kernel's (the box-family wall — never relaxed)."""
    from PySide6.QtWidgets import QApplication
    import CAD_0
    from CAD_0 import brep as brep_mod

    win = sketch_app
    sid, canvas = _open(win)
    box, ex, sub, fil = _guide_dag(win, sid)
    H = 0.25
    n = win._scene.get_node(fil)
    digest_before = brep_mod.chain_digest(n.fillet_brep)
    undo_before = win._command_stack.undo_count()

    # ---- THE GESTURE: the click on the first segment's midpoint ----
    QApplication.instance().processEvents()
    _split_click(canvas, (0.0, -H))
    QApplication.instance().processEvents()
    chains = win._scene.sketch_chains(sid)
    assert len(chains[0]) == 5                     # the division landed
    assert chains[0][0]["b"] == (0.0, -H)
    assert win._scene.sketch_closed(sid)           # never relaxed
    # ONE undo entry for the whole act.
    assert win._command_stack.undo_count() == undo_before + 1
    # THE RENAME'S OWN LOG on the pinned channel (the map with it).
    assert canvas.status_message.startswith("the reference renamed:")
    assert "ext#3:rimhi(2) -> ext#3:rimhi(3)" in canvas.status_message
    # The map rides the notice (the UI-created sketch's own id).
    assert "the map sk#1:1 -> sk#1:2, sk#1:2 -> sk#1:3, sk#1:3 -> " \
           "sk#1:4" in canvas.status_message
    # The recipe's string followed; the kernel's own answer on the
    # re-run (the counts' arithmetic — the last good body kept).
    n2 = win._scene.get_node(fil)
    assert n2.fillet_edge == "ext#3:rimhi(3)"
    assert n2.fillet_brep is not None
    assert brep_mod.chain_digest(n2.fillet_brep) == digest_before
    assert "cylindrical faces" in n2.fillet_refusal

    # ---- THE UNDO: the whole act reverts together ----
    win._command_stack.undo()
    QApplication.instance().processEvents()
    chains = win._scene.sketch_chains(sid)
    assert len(chains[0]) == 4                     # the entities back
    n3 = win._scene.get_node(fil)
    assert n3.fillet_edge == "ext#3:rimhi(2)"      # the string back
    assert n3.fillet_refusal == ""                 # healthy again
    assert brep_mod.chain_digest(n3.fillet_brep) == digest_before

    # ---- THE REDO: the same split, id-stable, deterministic ----
    win._command_stack.redo()
    QApplication.instance().processEvents()
    chains = win._scene.sketch_chains(sid)
    assert len(chains[0]) == 5
    assert chains[0][0]["b"] == (0.0, -H)
    n4 = win._scene.get_node(fil)
    assert n4.fillet_edge == "ext#3:rimhi(3)"
    assert canvas.status_message.startswith("the reference renamed:")


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_split_recipe_bit_identical_over_ten_cycles(sketch_app):
    """The undo/redo cycle N=10: the recipe bit-identical at every turn
    of the cycle (the saved file's bytes equal — ADR-0014's own floor:
    the same gesture, the same bytes), the ids never drift."""
    from PySide6.QtWidgets import QApplication
    import CAD_0

    win = sketch_app
    sid, canvas = _open(win)
    box, ex, sub, fil = _guide_dag(win, sid)
    H = 0.25
    QApplication.instance().processEvents()
    _split_click(canvas, (0.0, -H))
    QApplication.instance().processEvents()
    with tempfile.TemporaryDirectory() as tmp:
        path = str(pathlib.Path(tmp) / "cycle.CAD_0")
        CAD_0.io.save(path, win._scene)
        first = pathlib.Path(path).read_bytes()
        for _ in range(10):
            win._command_stack.undo()
            QApplication.instance().processEvents()
            win._command_stack.redo()
            QApplication.instance().processEvents()
            CAD_0.io.save(path, win._scene)
            assert pathlib.Path(path).read_bytes() == first
        # The tree's ids stable through the whole cycle.
        assert win._scene.get_node(sid) is not None
        assert win._scene.get_node(fil) is not None
        assert len(win._scene.sketch_chains(sid)[0]) == 5


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_split_refusals_speak_on_the_channel(sketch_app):
    """The degenerate gestures refuse BY NAME on the pinned channel and
    the recipe is untouched (nothing written, no undo entry): the
    click on empty space, the click too near a joint."""
    from PySide6.QtWidgets import QApplication

    win = sketch_app
    sid, canvas = _open(win)
    box, ex, sub, fil = _guide_dag(win, sid)
    H = 0.25
    undo_before = win._command_stack.undo_count()
    entities_before = len(win._scene.sketch_chains(sid)[0])

    # A click on empty space (no entity under the pick radius).
    _split_click(canvas, (2.0, 2.0))
    QApplication.instance().processEvents()
    assert canvas.status_message.startswith("split refused:")
    assert "no entity within the pick radius" in canvas.status_message

    # A click within the joint band of the first segment's start.
    _split_click(canvas, (-H + 1e-5, -H))
    QApplication.instance().processEvents()
    assert "ON the entity's joint" in canvas.status_message

    # Nothing was written, no undo entry, the next gesture still works.
    assert len(win._scene.sketch_chains(sid)[0]) == entities_before
    assert win._command_stack.undo_count() == undo_before
    _split_click(canvas, (0.0, -H))
    QApplication.instance().processEvents()
    assert len(win._scene.sketch_chains(sid)[0]) == 5
    assert win._command_stack.undo_count() == undo_before + 1
