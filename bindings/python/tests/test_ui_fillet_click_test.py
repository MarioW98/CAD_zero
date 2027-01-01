# bindings/python/tests/test_ui_fillet_click_test.py
#
# The click-test's SINTOMO A through the command itself — Feature →
# Fillet, the menu handler (`MainWindow.on_fillet`), not the dialog
# constructed by hand. The maintainer's report: "il comando Feature →
# Fillet, cliccato, NON FA NULLA. Nessuna dialog, nessun messaggio."
# The base (96eb165) had no refusal floor: the handler runs inside a
# Qt slot, where an exception is printed to stderr and swallowed — the
# import, the dialog's construction (the kernel's operand query over
# every node) and the modal loop were all unguarded, and the two
# "quiet" answers (no operand with an exact side, a selection that is
# not an operand) reached the user as an empty list.
#
# THE COMMAND'S CONTRACT, pinned here: it opens the dialog, or it says
# WHY it did not — the cause and the remedy on the status channel (the
# status bar, and the message box the window's own refusals use), the
# exception NAMED by type and text when the cause is internal. Every
# refusal path of the dialog itself quotes the kernel's words too.
from __future__ import annotations

import gc

import pytest

MSG = []


def _pyside6_available() -> bool:
    try:
        import importlib.util
        return importlib.util.find_spec("PySide6") is not None
    except ImportError:
        return False


@pytest.fixture()
def fillet_app(monkeypatch):
    pytest.importorskip("PySide6")
    monkeypatch.setenv("QT_QPA_PLATFORM", "offscreen")
    from PySide6.QtWidgets import QApplication, QMessageBox
    MSG.clear()
    for name in ("question", "critical", "warning", "information"):
        monkeypatch.setattr(
            QMessageBox, name,
            staticmethod(lambda *a, _n=name, **k:
                         MSG.append("{}: {}".format(_n, a[2] if len(a) > 2
                                                    else a)) or
                         QMessageBox.Discard))
    app = QApplication.instance() or QApplication([])
    from CAD_0.ui import fillet_dialog as fd
    opened = {"exec": 0}
    real_exec = fd.FilletDialog.exec

    def counted_exec(self):
        opened["exec"] += 1
        return 0                       # never block the test loop
    monkeypatch.setattr(fd.FilletDialog, "exec", counted_exec)
    from CAD_0.ui.main_window import MainWindow
    window = MainWindow()
    window._current_path = None
    window._status_texts = []
    real_show = window._status.showMessage

    def show(message, timeout=0):
        window._status_texts.append(message)
        real_show(message, timeout)
    monkeypatch.setattr(window._status, "showMessage", show)
    window._opened = opened
    yield window
    from PySide6.QtCore import QCoreApplication, QEvent
    window.close()
    window.deleteLater()
    QCoreApplication.sendPostedEvents(None, QEvent.Type.DeferredDelete)
    app.processEvents()
    del window
    gc.collect()


def _spoken(win):
    """Everything the command said on the status channel."""
    return list(MSG) + list(win._status_texts)


def _box(win):
    import CAD_0
    return win._scene.add_node("Box", CAD_0.sdf.box(
        CAD_0.math.Vec3f(1.0, 1.0, 1.0)))


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_an_internal_exception_is_named_never_silence(fillet_app, monkeypatch):
    """The dialog's construction dies inside the kernel's operand query:
    the base let the exception leave the Qt slot (no dialog, no
    message). The command answers: the exception's type and text, the
    remedy, on both voices of the status channel."""
    from CAD_0.ui import fillet_dialog as fd
    win = fillet_app
    _box(win)

    def boom(scene):
        raise RuntimeError("the kernel's own words")
    monkeypatch.setattr(fd, "operand_candidates", boom)
    win.on_fillet()                              # returns; never raises
    assert win._opened["exec"] == 0              # no dialog came up
    spoken = _spoken(win)
    assert any("Feature → Fillet did not open" in m for m in spoken)
    assert any("RuntimeError: the kernel's own words" in m for m in spoken)
    assert any("Remedy:" in m for m in spoken)
    assert any("information" in m or "warning" in m for m in spoken)
    # The status bar keeps the words after the box closes.
    assert any("the kernel's own words" in m for m in win._status_texts)


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_a_body_without_an_exact_side_says_why(fillet_app):
    """A scene with nothing the fillet consumes (a sketch alone): the
    base opened an EMPTY dialog; the command now says why it did not,
    and how to make an operand."""
    win = fillet_app
    win.on_create_sketch()
    win.on_fillet()
    assert win._opened["exec"] == 0
    spoken = _spoken(win)
    assert any("no body in the scene carries an exact side" in m
               for m in spoken)
    assert any("Remedy: create a Box" in m for m in spoken)
    assert any("Create a Box" in m or "Extrude" in m for m in spoken)
    # With a Box in the scene the dialog opens on it.
    _box(win)
    win.on_fillet()
    assert win._opened["exec"] == 1


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_a_candidate_without_named_edges_is_named(fillet_app, monkeypatch):
    """An operand whose exact side names no edge: the base listed it
    as "0 edge(s) named" with an empty list and an empty status; the
    dialog now says the query's answer and the remedy."""
    import CAD_0
    win = fillet_app
    _box(win)
    real_query = CAD_0.brep.edge_query
    monkeypatch.setattr(
        CAD_0.brep, "edge_query",
        lambda body, i: dict(real_query(body, i), name=""))
    from CAD_0.ui import fillet_dialog as fd
    dlg = fd.FilletDialog(win._scene, None, lambda r, v: 0, None, win)
    assert dlg._edges.count() == 0
    status = dlg._status.text()
    assert "names no edge" in status
    assert "Remedy:" in status
    assert "by name" in status.lower()


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_selected_node_that_is_not_an_operand_is_named(fillet_app):
    """The tree's selection is a sketch (no exact side) while a Box is
    an operand: the dialog opens on the operands and SAYS the
    selection is not one of them (the base pre-selected silently)."""
    win = fillet_app
    _box(win)
    sk = win._scene.add_sketch_node("Sketch")
    win._selected_node_id = sk
    from CAD_0.ui import fillet_dialog as fd
    dlg = fd.FilletDialog(win._scene, win._selected_node_id,
                          lambda r, v: 0, None, win)
    assert dlg._combo.count() == 1               # the Box is offered
    status = dlg._status.text()
    assert "Sketch" in status and f"id {sk}" in status
    assert "no exact side" in status
    assert "Pick an operand from the list" in status


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_an_apply_refusal_of_any_class_is_quoted(fillet_app, monkeypatch):
    """The Apply route dying with a class the base did not catch
    (IndexError — an out-of-range operand inside the kernel) left the
    slot silently; the dialog quotes every refusal by type and text
    and stays open."""
    win = fillet_app
    _box(win)
    from CAD_0.ui import fillet_dialog as fd

    def route(ref, radius):
        raise IndexError("the operand's index left the range")
    dlg = fd.FilletDialog(win._scene, None, route, None, win)
    item = dlg._edges.item(0)
    item.setSelected(True)
    dlg._on_apply()
    status = dlg._status.text()
    assert "IndexError" in status
    assert "the operand's index left the range" in status
    assert dlg.result() != 1                   # not accepted: still open


@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_out_of_class_hand_drawn_chain_the_extrude_refuses_and_the_fillet_says_why(
        fillet_app):
    """The click-test protocol's own scene, drawn the way the hand
    draws it on screen (clockwise: the top-left corner first, then
    rightwards — every segment's interior on its left). The extrude's
    certificate refuses the profile BY NAME (the message box carries
    the kernel's words), so NO exact body exists; Feature → Fillet
    then says why it did not open and how to make an operand — and
    opens on the Box once there is one (the dialog lists it; the
    refused sketch never became an operand)."""
    from PySide6.QtCore import QPoint, Qt
    from PySide6.QtTest import QTest
    from PySide6.QtWidgets import QApplication
    win = fillet_app
    win.on_create_sketch()
    QApplication.instance().processEvents()
    sid = max(win._sketch_views)
    canvas = win._sketch_views[sid]
    canvas.resize(800, 600)
    canvas.show()
    QApplication.instance().processEvents()
    corners = [(-100, 150), (300, 150), (300, 420), (-100, 420)]
    for i in range(4):
        canvas.set_tool("segment")
        a, b = corners[i], corners[(i + 1) % 4]
        QTest.mousePress(canvas, Qt.LeftButton, Qt.NoModifier, QPoint(*a))
        QTest.mouseMove(canvas, QPoint(*b))
        QTest.mouseRelease(canvas, Qt.LeftButton, Qt.NoModifier,
                           QPoint(*b))
        QApplication.instance().processEvents()
    assert len(win._scene.sketch_chains(sid)[0]) == 4
    # THE EXTRUDE'S REFUSAL, visible: the certificate's own words.
    MSG.clear()
    assert win._do_extrude(sid, 1.0, 1) is None
    assert any("critical: " in m and
               "the composed profile must vanish at the joint" in m
               for m in MSG), MSG
    assert win._scene.node_count() == 1               # nothing was written
    # FEATURE → FILLET SAYS WHY: no operand yet.
    MSG.clear()
    win.on_fillet()
    assert win._opened["exec"] == 0
    assert any("no body in the scene carries an exact side" in m
               for m in _spoken(win))
    assert any("Remedy: create a Box" in m for m in _spoken(win))
    # With the Box the dialog opens — on the Box, the only operand.
    _box(win)
    MSG.clear()
    win.on_fillet()
    assert win._opened["exec"] == 1
    assert not MSG
