# bindings/python/tests/test_ui_sketch_gesture_commit.py
#
# SK2 — THE GESTURE COMMITS (the maintainer's click-test defect, fixed):
# drawing showed the preview but released nothing — no entity, no
# refusal, the preview following the cursor forever.  The accertata cause
# (the launcher route): the pure-Python UI is rsynced over a compiled
# extension that predates it, the completing handler dies on the missing
# kernel surface, and Qt swallows the exception — the gesture dies
# SILENTLY (the defect of record: a refusal without a name).
#
# These tests pin the contract, red-first on the reported tree:
#
#   * every drawing tool commits its entity (segment, circle, arc,
#     rectangle) — ONE undo entry per gesture;
#   * a gesture that cannot run its inference is REFUSED BY NAME on the
#     status channel (never a swallowed exception, never a silence);
#   * the stale-extension condition itself is detected and named;
#   * undo/redo: ONE entry per gesture, redo id-stable, the recipe
#     bit-identical to the re-run.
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
    """Create -> Sketch (the maintainer's first act): the view opens on
    its own; the canvas is the ACTIVE one the toolbar acts on."""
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


def _draw(canvas, tool, p0, p1, click=None, shift=False):
    """An injected gesture at SCREEN points, the toolbar's own tool
    (the maintainer's hand: click the tool button, then draw)."""
    from PySide6.QtCore import QPoint, Qt
    from PySide6.QtTest import QTest
    win_tool = {"segment": "segment", "circle": "circle",
                "arc": "arc", "rectangle": "rectangle"}[tool]
    canvas.set_tool(win_tool)
    mods = Qt.ShiftModifier if shift else Qt.NoModifier
    QTest.mousePress(canvas, Qt.LeftButton, Qt.NoModifier, QPoint(*p0))
    QTest.mouseMove(canvas, QPoint(*p1))
    QTest.mouseRelease(canvas, Qt.LeftButton, mods, QPoint(*p1))
    if click is not None:  # the arc's second click fixes a1
        QTest.mouseMove(canvas, QPoint(*click))
        QTest.mouseClick(canvas, Qt.LeftButton, Qt.NoModifier,
                         QPoint(*click))


def _entities(win, sid):
    return sum(len(c) for c in win._scene.sketch_chains(sid))


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_every_drawing_tool_commits_its_entity(sketch_app):
    """The symptom's cure, per tool: press-drag-release -> the entity IS
    in the recipe (the rectangle writes 4 + 1 seeded), ONE undo entry per
    gesture, nothing refused."""
    win = sketch_app
    sid, canvas = _open(win)
    before = win._command_stack.undo_count()

    _draw(canvas, "segment", (100, 300), (340, 220))
    assert _entities(win, sid) == 1
    assert win._command_stack.undo_count() == before + 1

    _draw(canvas, "circle", (400, 300), (520, 300))
    assert _entities(win, sid) == 2
    assert win._command_stack.undo_count() == before + 2

    _draw(canvas, "rectangle", (100, 100), (300, 260))
    assert _entities(win, sid) == 6
    assert win._command_stack.undo_count() == before + 3

    _draw(canvas, "arc", (280, 300), (400, 300), click=(280, 180))
    assert _entities(win, sid) == 7
    assert win._command_stack.undo_count() == before + 4
    assert canvas.status_message == ""
    # The preview channel closed with the gesture.
    assert canvas._gesture is None


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_a_gesture_that_cannot_infer_is_refused_by_name(sketch_app,
                                                         monkeypatch):
    """THE DEFECT: a completing handler that dies (the stale-extension
    route: the UI newer than the compiled kernel it runs on) must be a
    REFUSAL ON THE STATUS CHANNEL, naming the cause and the remedy —
    never a swallowed exception, never a silence. RED on the reported
    tree: the release died on the missing surface with the entity
    missing and NO message."""
    import CAD_0

    win = sketch_app
    sid, canvas = _open(win)
    # The stale-extension condition, exactly as the launcher leaves it:
    # the rsynced UI over an extension that predates the surface. The
    # surface is restored BY HAND mid-test (monkeypatch's own undo would
    # also strip the modal patches the teardown's close() relies on).
    scene = CAD_0.scene
    sketch_gesture = scene.SketchGesture
    monkeypatch.delattr(scene, "SketchGesture")

    _draw(canvas, "segment", (100, 300), (340, 220))

    assert _entities(win, sid) == 0            # nothing written
    assert canvas._gesture is None             # the gesture ENDED
    words = canvas.status_message              # ...by NAME:
    assert words
    assert "SketchGesture" in words            # the missing surface named
    assert "rebuild" in words.lower()          # the remedy, actionable
    assert "untouched" in words.lower()        # the recipe's state
    # And the canvas still works for the NEXT gesture (the dead release
    # used to leave the preview following the cursor forever).
    scene.SketchGesture = sketch_gesture
    _draw(canvas, "segment", (100, 300), (340, 220))
    assert _entities(win, sid) == 1


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_stale_extension_is_detected_and_named(sketch_app,
                                                   monkeypatch):
    """The root cause surfaces AT STARTUP, not at the first gesture: the
    probe names every kernel surface the pure-Python UI requires, with
    the rebuild remedy. Empty when the extension is current."""
    import CAD_0
    from CAD_0.ui.sketch_canvas import kernel_surface_message

    assert kernel_surface_message() == ""
    scene = CAD_0.scene
    sketch_gesture = scene.SketchGesture
    monkeypatch.delattr(scene, "SketchGesture")
    words = kernel_surface_message()
    assert "SketchGesture" in words
    assert "rebuild" in words.lower()
    scene.SketchGesture = sketch_gesture
    assert kernel_surface_message() == ""


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_undo_redo_one_entry_id_stable(sketch_app, tmp_path):
    """ONE undo removes the gesture's whole act (entity and constraints);
    the redo re-executes from the restored state — the same chain, the
    same index, the same positions in the append-only list; the recipe
    bit-identical to the re-run."""
    from CAD_0 import io as cad_io

    win = sketch_app
    sid, canvas = _open(win)
    stack = win._command_stack
    _draw(canvas, "segment", (100, 300), (340, 220))
    count = stack.undo_count()
    seg = win._scene.sketch_chains(sid)[0][0]
    assert seg["kind"] == "segment"
    assert seg["a"] == (-5.0, 0.0)

    stack.undo()
    assert stack.undo_count() == count - 1
    assert _entities(win, sid) == 0
    stack.redo()
    assert stack.undo_count() == count
    assert win._scene.sketch_chains(sid)[0][0] == seg   # bit-identical

    # The same gesture re-drawn after an undo leaves the file identical.
    path = tmp_path / "a.CAD_0"
    cad_io.save_native(str(path), win._scene)
    first = path.read_bytes()
    stack.undo()
    _draw(canvas, "segment", (100, 300), (340, 220))
    path2 = tmp_path / "b.CAD_0"
    cad_io.save_native(str(path2), win._scene)
    assert path2.read_bytes() == first


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_every_refusal_is_named_per_tool(sketch_app):
    """The refusing paths speak: a degenerate release per tool is a
    NAMED status message (the class, the bound, the remedy's door), and
    the gesture ends — never a silence, never a stuck preview."""
    win = sketch_app
    sid, canvas = _open(win)

    _draw(canvas, "segment", (100, 300), (101, 300))
    words = canvas.status_message
    assert words.startswith("segment refused")
    assert "2 px" in words
    assert canvas._gesture is None

    _draw(canvas, "circle", (400, 300), (401, 300))    # r = 1 px
    assert canvas.status_message.startswith("circle refused")
    assert "2 px" in canvas.status_message

    _draw(canvas, "rectangle", (100, 100), (102, 100))
    assert canvas.status_message.startswith("rectangle refused")
    assert "2 px" in canvas.status_message

    # The arc's degenerate radius: r = 1 px past the centre.
    _draw(canvas, "arc", (400, 300), (401, 300), click=(402, 300))
    assert canvas.status_message.startswith("arc refused")
    assert _entities(win, sid) == 0
    # Every refusal left the canvas ready for the next gesture.
    _draw(canvas, "segment", (100, 300), (340, 220))
    assert _entities(win, sid) == 1
