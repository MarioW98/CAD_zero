# bindings/python/tests/test_ui_sketch_grid.py
#
# SK2 — THE REFERENCE GRID (ADR-0056): the adaptive minor/major lines
# and the origin's axes behind the entities, toggled from the sketch
# toolbar and its shortcut.  VIEW STATE ONLY: the toggle pushes no
# command, writes nothing, marks nothing dirty, serializes nothing —
# the grid's step is its OWN world (world units through the view's
# scale), never the pick radius (pixels) and never the solver's bands.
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


def _draw_segment(canvas, p0, p1):
    from PySide6.QtCore import QPoint, Qt
    from PySide6.QtTest import QTest
    canvas.set_tool("segment")
    QTest.mousePress(canvas, Qt.LeftButton, Qt.NoModifier, QPoint(*p0))
    QTest.mouseMove(canvas, QPoint(*p1))
    QTest.mouseRelease(canvas, Qt.LeftButton, Qt.NoModifier, QPoint(*p1))


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_grid_step_adapts_on_the_125_ladder(sketch_app):
    """The step is a pure function of the view's scale: the smallest
    {1, 2, 5} x 10^k whose pixel spacing clears the 10 px floor — the
    same zoom always the same step (determinism's trivial case)."""
    _sid, canvas = _open(sketch_app)
    # (scale, expected step)
    for scale, step in ((60.0, 0.2), (120.0, 0.1), (6.0, 2.0),
                       (10.0, 1.0), (0.6, 20.0), (600.0, 0.02),
                       (2400.0, 0.005)):
        canvas._scale = scale
        assert canvas.grid_step() == pytest.approx(step, rel=1e-12), scale
    # The floor is honoured everywhere on the ladder.
    for scale in (7.0, 9.0, 23.0, 61.0, 400.0, 3.5):
        canvas._scale = scale
        assert canvas.grid_step() * scale >= 10.0
    # Degenerate scales refuse to invent a step.
    canvas._scale = 0.0
    assert canvas.grid_step() == 1.0


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_grid_toggles_from_the_toolbar_and_its_shortcut(sketch_app):
    """The toolbar carries a checkable Grid action with the Ctrl+G
    shortcut; the toggle flips the ACTIVE canvas's flag, and the
    selector mirrors the view's own state (per-view, like the tool)."""
    from PySide6.QtTest import QTest
    from PySide6.QtCore import Qt
    from PySide6.QtWidgets import QApplication

    win = sketch_app
    _sid, canvas = _open(win)
    act = getattr(win, "_grid_action", None)
    assert act is not None
    assert act.isCheckable() and act.isChecked()
    assert act.shortcut().toString() == "Ctrl+G"
    assert canvas.grid_visible() is True

    act.trigger()   # off
    assert canvas.grid_visible() is False
    assert act.isChecked() is False

    act.trigger()   # back on
    assert canvas.grid_visible() is True
    assert act.isChecked() is True

    # The shortcut rides the window (the action lives in its toolbar);
    # delivered to the FOCUSED canvas of a SHOWN window it reaches the
    # window's shortcut map — the same road the tools' own 1-5 keys
    # take (the tools' own test's own discipline).
    win.show()
    QApplication.instance().processEvents()
    canvas.setFocus()
    QApplication.instance().processEvents()
    assert canvas.hasFocus()
    QTest.keyClick(canvas, Qt.Key_G, Qt.ControlModifier)
    assert canvas.grid_visible() is False
    QTest.keyClick(canvas, Qt.Key_G, Qt.ControlModifier)
    assert canvas.grid_visible() is True


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_grid_is_view_state_only(sketch_app, tmp_path):
    """The toggle is INERT to the document: no undo entry, no dirty
    flag, and the saved file is byte-identical with the grid on and
    off — the grid never enters the recipe (ADR-0056's pin)."""
    from CAD_0 import io as cad_io

    win = sketch_app
    sid, canvas = _open(win)
    _draw_segment(canvas, (100, 300), (340, 220))
    undo = win._command_stack.undo_count()
    dirty = win._dirty
    assert dirty  # the DRAW marked the project — the toggle must not move it

    win._grid_action.trigger()      # off
    assert canvas.grid_visible() is False
    assert win._command_stack.undo_count() == undo
    assert win._dirty == dirty

    path = tmp_path / "grid-off.CAD_0"
    cad_io.save_native(str(path), win._scene)
    off = path.read_bytes()

    win._grid_action.trigger()      # back on
    path2 = tmp_path / "grid-on.CAD_0"
    cad_io.save_native(str(path2), win._scene)
    assert path2.read_bytes() == off
    assert win._dirty == dirty      # a save-through-route never moved it


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_grid_does_not_interfere_with_the_entities(sketch_app):
    """The grid is PAINT ONLY (behind the entities): with it on, the
    picking and the selection still answer — a click on an entity
    selects it, a click on empty grid lines selects nothing, and a
    gesture over grid lines still commits its entity."""
    from PySide6.QtCore import QPoint, Qt
    from PySide6.QtTest import QTest
    from PySide6.QtWidgets import QApplication

    win = sketch_app
    sid, canvas = _open(win)
    assert canvas.grid_visible()  # the default: ON
    _draw_segment(canvas, (100, 300), (340, 220))
    QApplication.instance().processEvents()
    chains = win._scene.sketch_chains(sid)
    assert sum(len(c) for c in chains) == 1

    # A click ON the drawn entity selects it (the grid behind it does
    # not steal the pick) — the SELECT tool, the picking's own gesture;
    # the click is computed on the entity's own midpoint, exactly.
    canvas.set_tool("select")
    chains = win._scene.sketch_chains(sid)
    seg = chains[0][0]
    mid = ((seg["a"][0] + seg["b"][0]) / 2.0,
           (seg["a"][1] + seg["b"][1]) / 2.0)
    hit = canvas.world_to_screen(*mid)
    QTest.mouseClick(canvas, Qt.LeftButton, Qt.NoModifier,
                     QPoint(int(round(hit[0])), int(round(hit[1]))))
    QApplication.instance().processEvents()
    assert canvas.selected_entity() == (0, 0)

    # A click on empty space (grid lines underneath, no entity) selects
    # nothing and stays a no-op.
    QTest.mouseClick(canvas, Qt.LeftButton, Qt.NoModifier, QPoint(220, 100))
    QApplication.instance().processEvents()
    assert canvas.selected_entity() is None

    # A second gesture, drawn across grid lines, still commits.
    canvas.set_tool("segment")
    _draw_segment(canvas, (400, 300), (520, 300))
    assert sum(len(c) for c in win._scene.sketch_chains(sid)) == 2
    assert canvas.status_message == ""


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_grid_draws_behind_the_entities_and_batches(sketch_app):
    """The paint order keeps the grid FIRST (behind every entity,
    preview and glyph) and the draw is BATCHED: one drawLines call per
    class — the code path pinned by construction (the count of line
    batches, read off the painted pen classes), never a call per line
    (the viewport's own measured lesson: 607.97 ms -> 11.16 ms)."""
    from PySide6.QtWidgets import QApplication

    win = sketch_app
    sid, canvas = _open(win)
    _draw_segment(canvas, (100, 300), (340, 220))
    canvas._scale = 60.0
    canvas._center = (0.0, 0.0)

    # The source's own shape: the grid's paint builds exactly three
    # batches (minors, majors, axes) and sits before every entity draw
    # in paintEvent — asserted from the code's order of calls, the
    # honest headless pin.
    import inspect
    src = inspect.getsource(canvas.paintEvent)
    grid_at = src.index("self._draw_grid(p)")
    entity_at = src.index("self._draw_entity(p,")
    assert grid_at < entity_at
    gsrc = inspect.getsource(canvas._draw_grid)
    assert gsrc.count("drawLines(") == 3   # minors, majors, axes — batches
    assert gsrc.count("drawLine(") == 0    # never a call per line

    # And the paint itself runs clean with the grid on and off.
    for visible in (True, False):
        canvas.set_grid_visible(visible)
        QApplication.instance().processEvents()
    assert canvas.grid_visible() is False
    canvas.set_grid_visible(True)
    assert canvas.grid_visible() is True
