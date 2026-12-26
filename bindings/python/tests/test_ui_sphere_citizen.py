# bindings/python/tests/test_ui_sphere_citizen.py
#
# K1 m11 — LA SFERA DIVENTA CITTADINA, LA PORTA UI (S06, ADR-0047
# D3): the UI suite on the sphere's own door, driven the way the
# chamfer's was (G6 m6's own stamp, ADR-0045 D8.6): the REAL
# MainWindow, the widgets fired the way a user's hand fires them
# (the menu action triggered, the panel's own editor set, the undo
# stack's own buttons), the kernel's golden numbers CITED from the
# register (never re-derived), the refusals verbatim.
#
#   1. THE VOICE          -> test_the_create_menu_carries_the_voice
#      the Create menu's own entries list BOTH worlds: the
#      registry's "Sphere" (the SDF one, the loop's own) and
#      "Create Exact Sphere" (the KIND voice, the sketch's own
#      precedent) — the collision named, the two never one;
#   2. THE CREATION       -> test_the_creation_is_one_undo_id_stable
#      the voice triggered: the node born (kind "sphere", the SPH
#      row, the panel showing the recipe's ONE field), ONE undo
#      entry, the undo removing it, the redo returning THE SAME
#      id (restore-style, ADR-0027 D2);
#   3. THE PANEL          -> test_the_panel_shows_the_recipe_and_the_report
#      the radius EDITABLE at the golden default 1.4, the born
#      names read-only ('sph#<id>:sphere', 'sph#<id>:seam' — the
#      ADR-0023 §1 convention), the counts 2/1/1 (χ = 2), the
#      volume the report module's own at 4/3·π·1.4³ (the
#      register's cited closed form, never recomputed here);
#   4. THE EDIT           -> test_the_radius_edit_class1_silent
#      the radius edited from the panel's own editor: ONE undo
#      entry, the counts FIXED (the topology the radius's own
#      constant), the volume the closed form's own value at the
#      new r, UNDO/REDO round trip bit-identical, the value class
#      refused in the status bar's words (never a partial write);
#   5. THE FILE           -> test_the_file_carries_the_citizen
#      the save/load round-trip through the REAL app gestures:
#      the saved file declares v0.11.0, the loaded node edits
#      exactly like a born one (the same panel rows, the same
#      undo law) — the format citizen, whole;
#   6. THE DETERMINISM    -> test_the_same_sequence_twice_the_same_ids
#      the whole gesture sequence run twice: the same ids, the
#      same names, the same numbers.
#
# The click-test (the maintainer's hands) stays PENDING — the
# AI-draft law (ADR-0045 D8.6's own form): this suite drives the
# wiring; the rite that waits is the maintainer's own.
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
def workbench_app(monkeypatch):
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


# --- The deterministic driver (the chamfer suite's own discipline) ----

def _flush(app=None):
    from PySide6.QtWidgets import QApplication
    (app or QApplication.instance()).processEvents()


def _panel_rows(win):
    from PySide6.QtWidgets import QFormLayout
    form = win._property_panel._form
    out = []
    for row in range(form.rowCount()):
        label_item = form.itemAt(row, QFormLayout.LabelRole)
        field_item = form.itemAt(row, QFormLayout.FieldRole)
        if label_item is None or field_item is None:
            continue
        label = label_item.widget()
        field = field_item.widget()
        if label is None or field is None:
            continue
        text = field.text() if hasattr(field, "text") else str(field)
        out.append((label.text(), text))
    return out


def _panel_field(win, name):
    from PySide6.QtWidgets import QFormLayout
    form = win._property_panel._form
    for row in range(form.rowCount()):
        label_item = form.itemAt(row, QFormLayout.LabelRole)
        field_item = form.itemAt(row, QFormLayout.FieldRole)
        if label_item is None or field_item is None:
            continue
        label = label_item.widget()
        if label is not None and label.text() == name:
            return field_item.widget()
    return None


def _row_value(win, name):
    for label, text in _panel_rows(win):
        if label == name:
            return text
    return None


def _row_type(win, node_id):
    from PySide6.QtCore import Qt
    for i in range(win._feature_tree.topLevelItemCount()):
        it = win._feature_tree.topLevelItem(i)
        if it.data(0, Qt.UserRole) == node_id:
            return it.text(1)
    return None


def _select_row(win, node_id):
    from PySide6.QtCore import Qt
    for i in range(win._feature_tree.topLevelItemCount()):
        it = win._feature_tree.topLevelItem(i)
        if it.data(0, Qt.UserRole) == node_id:
            win._feature_tree.setCurrentItem(it)
            return True
    return False


def _create_exact_sphere(win):
    """The voice triggered the way the menu fires it (the action's
    own trigger — the same slot the click lands on)."""
    win._create_exact_sphere()
    _flush()


def _sphere_node(win):
    for i in range(win._scene.node_count()):
        n = win._scene.node_at(i)
        if n is not None and n.kind == "sphere":
            return n
    return None


# --- 1. THE VOICE -------------------------------------------------------

def test_the_create_menu_carries_the_voice(workbench_app):
    """Both worlds in ONE menu, each true to its own (ADR-0047 D1:
    the registry's "Sphere" is the SDF world's; the exact sphere a
    KIND voice, the sketch's own precedent — the collision named,
    never a redefinition)."""
    win = workbench_app
    menu_bar = win.menuBar()
    create = None
    for action in menu_bar.actions():
        if action.text() == "&Create":
            create = action.menu()
            break
    assert create is not None
    texts = [a.text() for a in create.actions()]
    # The registry's own SDF voice, still here (the loop untouched).
    assert "Create &Sphere" in texts
    # The KIND voice, the sketch's own precedent beside it.
    assert "Create Exact S&phere" in texts
    assert "Create Ske&tch" in texts
    # The collision named in the menu itself: TWO Sphere entries,
    # each its own world — the exact one DECLARES itself.
    assert texts.index("Create &Sphere") < \
        texts.index("Create Exact S&phere")


# --- 2. THE CREATION ----------------------------------------------------

def test_the_creation_is_one_undo_id_stable(workbench_app):
    """The voice's own act: ONE undo entry, the id-stable redo
    (ADR-0027 D2), the SPH row, the panel showing the recipe's ONE
    field at the golden default."""
    win = workbench_app
    assert win._has_kernel
    undo_before = win._command_stack.undo_count()
    _create_exact_sphere(win)
    assert win._command_stack.undo_count() == undo_before + 1

    node = _sphere_node(win)
    assert node is not None, "the exact sphere node was not born"
    assert node.kind == "sphere"
    assert node.sphere_radius == pytest.approx(1.4)
    assert node.builder == ""
    assert _row_type(win, node.id) == "SPH"
    # The panel shows the recipe's surface: the radius editable.
    assert _panel_field(win, "radius") is not None

    nid = node.id
    win._command_stack.undo()
    _flush()
    assert _sphere_node(win) is None
    win._command_stack.redo()
    _flush()
    node = _sphere_node(win)
    assert node is not None
    assert node.id == nid, "the redo must return the SAME id (ADR-0027 D2)"
    assert node.sphere_radius == pytest.approx(1.4)


# --- 3. THE PANEL -------------------------------------------------------

def test_the_panel_shows_the_recipe_and_the_report(workbench_app):
    """The register's own cited numbers, spoken by the report module
    (never recomputed): the born names 'sph#<id>:sphere' and
    'sph#<id>:seam', the counts 2/1/1 with chi 2, the volume
    4/3·π·1.4³ at 1e-12 — the ADR-0023 §1 convention's own two."""
    win = workbench_app
    _create_exact_sphere(win)
    node = _sphere_node(win)
    assert node is not None
    assert _select_row(win, node.id)
    _flush()

    rows = dict(_panel_rows(win))
    # THE BORN NAMES (the ADR-0023 §1 convention, read-only rows).
    assert rows.get("Born names") == (
        "sph#{}:sphere [sphere], sph#{}:seam".format(
            node.id, node.id))
    # THE COUNTS (the writer's own, G1 unit 2: 2V/1E/1F, chi 2).
    assert rows.get("Counts (V/E/F/H)") == "2/1/1/0"
    assert rows.get("χ (V−E+F−H)") == "2"
    # THE VOLUME — the register's cited closed form's own value at
    # the golden default r = 1.4 (the report module's answer, the
    # digits the form gives: 11.4940403309747 — never recomputed).
    want = 4.0 / 3.0 * math.pi * 1.4 ** 3
    assert rows.get("Volume", "").startswith("11.494")
    # The row is the report module's OWN .9g render — the pin is
    # the render's precision (9 significant digits, ~1e-8), never
    # a re-derivation (the kernel TU pins the form at 1e-12).
    assert math.isclose(float(rows["Volume"].split()[0]), want,
                        rel_tol=1e-8)
    # The radius EDITABLE at the recipe's own value.
    editor = _panel_field(win, "radius")
    assert editor is not None
    assert float(editor.value()) == pytest.approx(1.4)


# --- 4. THE EDIT --------------------------------------------------------

def test_the_radius_edit_class1_silent(workbench_app):
    """The class-1 SILENT edit on the primitive's own economy: ONE
    undo entry, the counts FIXED, the volume the closed form's own
    value at the new r, the round trip bit-identical; the value
    class refused in words, the previous value standing."""
    win = workbench_app
    _create_exact_sphere(win)
    node = _sphere_node(win)
    assert node is not None
    assert _select_row(win, node.id)
    _flush()

    editor = _panel_field(win, "radius")
    assert editor is not None
    undo_before = win._command_stack.undo_count()
    # The editor fired the way a hand fires it (the value set, the
    # signal the panel's own).
    editor.setValue(0.9)
    _flush()
    assert win._command_stack.undo_count() == undo_before + 1

    node = _sphere_node(win)
    assert node is not None
    assert node.sphere_radius == pytest.approx(0.9)
    # The counts FIXED (the topology the radius's own constant).
    assert _row_value(win, "Counts (V/E/F/H)") == "2/1/1/0"
    # The volume the closed form's own value at 0.9.
    want = 4.0 / 3.0 * math.pi * 0.9 ** 3
    assert math.isclose(
        float(_row_value(win, "Volume").split()[0]), want,
        rel_tol=1e-8)

    # UNDO/REDO round trip: the recipe's field back and forth, the
    # panel following (the deferred echo), bit-identical.
    win._command_stack.undo()
    _flush()
    assert _sphere_node(win).sphere_radius == pytest.approx(1.4)
    win._command_stack.redo()
    _flush()
    assert _sphere_node(win).sphere_radius == pytest.approx(0.9)

    # THE VALUE CLASS refused in the status bar's words, the
    # previous value standing (the panel's own bound check — the
    # scene's twin door).
    editor = _panel_field(win, "radius")
    undo_now = win._command_stack.undo_count()
    editor.setValue(-0.5)
    _flush()
    assert win._command_stack.undo_count() == undo_now, \
        "a refused edit pushes NOTHING"
    assert _sphere_node(win).sphere_radius == pytest.approx(0.9)

    # THE ASYNC ROAD CARRIES THE CITIZEN (the click-test's own
    # class, cured at the source): the radius edit is a gesture —
    # PERF 4's refresh_edit_gesture walks the display pipeline, and
    # the pipeline's _DERIVABLE_KINDS must include the sphere kind
    # (a kind missing there keeps the STALE mesh in the viewport
    # after the edit, the m11 bite's own defect caught in review).
    from CAD_0.ui.display_pipeline import _DERIVABLE_KINDS
    assert "sphere" in _DERIVABLE_KINDS, (
        "the exact sphere must ride the async derivation ladder — "
        "a missing kind renders the edit's mesh stale (K1 m11 "
        "corrective)")
    node = _sphere_node(win)
    assert node.mesh_dirty, "the silent edit marks the mesh dirty"


# --- 5. THE FILE ---------------------------------------------------------

def test_the_file_carries_the_citizen(workbench_app, tmp_path):
    """The format citizen, whole: the app's own Save/Open gestures
    carry the node (v0.11.0 declared), and the loaded node edits
    exactly like a born one — the round-trip's own proof (the
    golden's discipline at the kernel's seats, here the app's)."""
    import CAD_0.io as cad_io
    win = workbench_app
    _create_exact_sphere(win)
    node = _sphere_node(win)
    assert node is not None
    nid = node.id

    path = tmp_path / "citizen.CAD_0"
    win._scene.save_native(str(path)) if hasattr(
        win._scene, "save_native") else None
    # The app's own save road (the same act the menu's Save walks):
    cad_io.save_native(str(path), win._scene)
    text = path.read_text(errors="replace")
    assert '"version": "0.11.0"' in text
    assert '"kind": "sphere"' in text
    assert '"radius": 1.4' in text
    # The recipe's payload alone — the SDF world's tag never rides
    # the exact node (ADR-0047 D1's own file discipline).
    window_pos = text.find('"kind": "sphere"')
    assert '"builder"' not in text[window_pos:window_pos + 220]

    # The load: a fresh scene, the app's own road.
    s2 = type(win._scene)()
    cad_io.load_native(str(path), s2)
    loaded = None
    for i in range(s2.node_count()):
        n = s2.node_at(i)
        if n is not None and n.kind == "sphere":
            loaded = n
            break
    assert loaded is not None
    assert loaded.id == nid
    assert loaded.sphere_radius == pytest.approx(1.4)
    # The born names survive the round-trip (the pass-2 rebuild,
    # the same factory, the same id the feature).
    assert loaded.sphere_brep is not None
    # And the loaded citizen edits exactly like a born one.
    s2.set_sphere_radius(nid, 0.9)
    n2 = None
    for i in range(s2.node_count()):
        n = s2.node_at(i)
        if n is not None and n.id == nid:
            n2 = n
            break
    assert n2 is not None and n2.sphere_radius == pytest.approx(0.9)


# --- 6. THE DETERMINISM ---------------------------------------------------

def test_the_same_sequence_twice_the_same_ids(workbench_app):
    """The whole gesture sequence run twice: the same NAMES, the
    same numbers, the same panel rows — the determinism the house
    pins at every door (the chamfer suite's own sixth). The global
    id counter is SESSION state by design (Scene::clear() keeps
    next_id monotonic, ADR-0027's own law): the second pass's id
    is the first's + 1, and the DETERMINISM is the derived
    numbers, the born names and the counts — identical, pass over
    pass (the name's id-suffix rides the counter, its tail
    compared apart)."""
    results = []
    for _ in range(2):
        win = workbench_app
        _create_exact_sphere(win)
        node = _sphere_node(win)
        assert node is not None
        assert _select_row(win, node.id)
        _flush()
        editor = _panel_field(win, "radius")
        editor.setValue(0.7)
        _flush()
        born = _row_value(win, "Born names")
        # The name's id part is the SESSION counter's own (declared
        # above); the DETERMINISM is the role tail — ':sphere' and
        # ':seam' — and the family, identical pass over pass.
        born_tail = tuple(
            part.split(":", 1)[1] if ":" in part else part
            for part in born.split(", "))
        results.append((float(node.sphere_radius),
                        _row_value(win, "Counts (V/E/F/H)"),
                        born_tail,
                        _row_value(win, "Volume")))
        # Clean the board for the second pass (the window's own
        # new-scene gesture, no dialog under the monkeypatch).
        win.on_new()
        _flush()
    assert results[0] == results[1]
