# bindings/python/tests/test_ui_cone_ellipsoid_voices.py
#
# K1 M12 — THE SEAT COMPLETES (S07, ADR-0048): the cone's and the
# ellipsoid's Create voices, the UI door the register's desktop-app
# row and ADR-0047's Neutral/D1 seats registered ("the NEXT
# consumer's morso on the same registered seat"). The sphere's own
# suite (test_ui_sphere_citizen.py) is the mold, one and two
# families over; the format is UNTOUCHED (NO-BUMP: the cone rode
# the file since v0.10, the ellipsoid since v0.7 — this morso adds
# the UI door alone, the census stays 42/42).
#
#   1. THE VOICES        -> test_the_create_menu_carries_the_voices
#      the Create menu's whole exact world: Sphere, Cone, Ellipsoid
#      (KIND voices, the sketch's precedent), the registry's SDF
#      loop untouched, the order the family's register row.
#   2. THE CREATION      -> test_the_creation_is_one_undo_id_stable
#      ONE undo per act, the id-stable redo (ADR-0027 D2), the
#      CON/ELP rows, the panel's recipe fields at the goldens' own
#      defaults (cone 1.1/2.3, ellipsoid 0.75/0.5).
#   3. THE PANEL         -> test_the_panel_shows_the_recipe_and_report
#      the born names read STRUCTURALLY, the counts, the volume the
#      register's cited closed forms (V = πr²h/3; V = 4/3·πa²c) —
#      the report module's answers, never recomputed.
#   4. THE EDIT          -> test_the_recipe_edits_class1_silent
#      both fields, one act each: ONE undo, the counts FIXED, the
#      value class refused with NOTHING pushed, the OTHER field
#      at its authored value, _DERIVABLE_KINDS carrying the cone
#      (the correttiva's own lesson, paid for the new kind).
#   5. THE FILE          -> test_the_file_carries_the_citizens
#      the round-trip: the citizens were ALREADY format-bound; the
#      born-from-the-menu node rides the same file, the loaded
#      node edits exactly like a born one.
#   6. THE DETERMINISM   -> test_the_same_sequence_twice_the_same_ids
#      the whole gesture sequence twice: the same numbers, the same
#      role tails, the same counts (the chamfer suite's sixth).
#
# The failure contract (the house law): every assert's message
# names the violated invariant; a red is a diagnosis, never a flake.

from __future__ import annotations

import gc
import math

import pytest


# --- The workbench fixture (the sphere suite's own) --------------------

@pytest.fixture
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


# --- The deterministic driver (the sphere suite's own discipline) -------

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


def _create(win, kind: str):
    """The voice triggered the way the menu fires it (the action's
    own slot — the same road the click lands on)."""
    getattr(win, "_create_exact_" + kind)()
    _flush()


def _node_of(win, kind: str):
    for i in range(win._scene.node_count()):
        n = win._scene.node_at(i)
        if n is not None and n.kind == kind:
            return n
    return None


# The two families' own numbers (the goldens', read at the seats
# that pinned them — ADR-0048 D3): the cone r = 1.1, h = 2.3 (the
# m10 corpus, test_k1_m10_cone.cpp:99); the ellipsoid a = 0.75,
# c = 0.5 (the v0.7 guide case, test_native.cpp:1729).
CONE = {"kind": "cone", "row": "CON", "defaults": (1.1, 2.3),
        "fields": ("base_radius", "height")}
ELP = {"kind": "ellipsoid", "row": "ELP", "defaults": (0.75, 0.5),
       "fields": ("equatorial", "polar")}
FAMILIES = [CONE, ELP]


# --- 1. THE VOICES -------------------------------------------------------

def test_the_create_menu_carries_the_voices(workbench_app):
    """The whole exact world in ONE menu, each voice its own kind
    (ADR-0048 D3 — the register's clause consumed: "the cone's and
    ellipsoid's voices the SAME seat's next morso" PAID). The order
    is the family's register row: the sphere (the seat's opener,
    m11), the cone (m10), the ellipsoid (m3)."""
    win = workbench_app
    menu_bar = win.menuBar()
    create = None
    for action in menu_bar.actions():
        if action.text() == "&Create":
            create = action.menu()
            break
    assert create is not None
    texts = [a.text() for a in create.actions()]
    # The registry's own SDF voices, still here (the loop untouched
    # — the four builders the registry carries).
    assert "Create &Sphere" in texts
    assert "Create &Box" in texts
    # The THREE KIND voices, the sketch's own precedent beside them.
    assert "Create Ske&tch" in texts
    assert "Create Exact S&phere" in texts
    assert "Create Exact C&one" in texts
    assert "Create Exact &Ellipsoid" in texts
    # The order: sketch first (the precedent), sphere, cone,
    # ellipsoid — the register's own row, the menu follows.
    assert texts.index("Create Ske&tch") < \
        texts.index("Create Exact S&phere")
    assert texts.index("Create Exact S&phere") < \
        texts.index("Create Exact C&one")
    assert texts.index("Create Exact C&one") < \
        texts.index("Create Exact &Ellipsoid")


# --- 2. THE CREATION ------------------------------------------------------

@pytest.mark.parametrize("fam", FAMILIES, ids=["cone", "ellipsoid"])
def test_the_creation_is_one_undo_id_stable(workbench_app, fam):
    """The voice's own act: ONE undo entry, the id-stable redo
    (ADR-0027 D2), the CON/ELP row, the panel showing the recipe's
    TWO fields at the goldens' own defaults."""
    win = workbench_app
    assert win._has_kernel
    undo_before = win._command_stack.undo_count()
    _create(win, fam["kind"])
    assert win._command_stack.undo_count() == undo_before + 1

    node = _node_of(win, fam["kind"])
    assert node is not None, "the exact node was not born"
    assert node.builder == ""
    assert _row_type(win, node.id) == fam["row"]
    # The panel shows the recipe's surface: both fields editable.
    for field, want in zip(fam["fields"], fam["defaults"]):
        editor = _panel_field(win, field)
        assert editor is not None
        assert float(editor.value()) == pytest.approx(want)

    nid = node.id
    win._command_stack.undo()
    _flush()
    assert _node_of(win, fam["kind"]) is None
    win._command_stack.redo()
    _flush()
    node = _node_of(win, fam["kind"])
    assert node is not None
    assert node.id == nid, "the redo must return the SAME id (ADR-0027 D2)"


# --- 3. THE PANEL ---------------------------------------------------------

@pytest.mark.parametrize("fam", FAMILIES, ids=["cone", "ellipsoid"])
def test_the_panel_shows_the_recipe_and_report(workbench_app, fam):
    """The register's own cited numbers, spoken by the report module
    (never recomputed): the born names read STRUCTURALLY, the
    counts the writer's own, the volume the closed form's value at
    the goldens' numbers — the cone V = πr²h/3, the ellipsoid
    V = 4/3·πa²c (the kernel TU pins the forms at 1e-12; here the
    report module's own .9g render)."""
    win = workbench_app
    _create(win, fam["kind"])
    node = _node_of(win, fam["kind"])
    assert node is not None
    assert _select_row(win, node.id)
    _flush()

    rows = dict(_panel_rows(win))
    if fam is CONE:
        # THE BORN NAMES (the m10 writer's own, ADR-0023 §1's
        # convention on kConeNaming: F={cone,base} — the wall patch
        # [cone], the base disc [plane] — E={rim1,rim2,seam}).
        assert rows.get("Born names") == (
            "con#{}:cone [cone], con#{}:base [plane], "
            "con#{}:rim1, con#{}:rim2, con#{}:seam".format(
                node.id, node.id, node.id, node.id, node.id))
        assert rows.get("Counts (V/E/F/H)") == "3/3/2/0"
        assert rows.get("χ (V−E+F−H)") == "2"
        want = math.pi * 1.1 ** 2 * 2.3 / 3.0
    else:
        assert rows.get("Born names") == (
            "elp#{}:ellipsoid [ellipsoid], elp#{}:seam".format(
                node.id, node.id))
        assert rows.get("Counts (V/E/F/H)") == "2/1/1/0"
        assert rows.get("χ (V−E+F−H)") == "2"
        want = 4.0 / 3.0 * math.pi * 0.75 ** 2 * 0.5
    # The row is the report module's OWN .9g render (9 significant
    # digits) — never a re-derivation.
    assert math.isclose(float(rows["Volume"].split()[0]), want,
                       rel_tol=1e-8)


# --- 4. THE EDIT ----------------------------------------------------------

@pytest.mark.parametrize("fam", FAMILIES, ids=["cone", "ellipsoid"])
def test_the_recipe_edits_class1_silent(workbench_app, fam):
    """Both fields, one act each: ONE undo per edit, the value class
    refused with NOTHING pushed, the OTHER field at its authored
    value (the recipe the source of truth), the counts FIXED, the
    mesh dirty — and _DERIVABLE_KINDS carrying the kind (the m11
    correttiva's own lesson: a missing kind renders the edit's mesh
    stale, the click-test's class)."""
    win = workbench_app
    _create(win, fam["kind"])
    node = _node_of(win, fam["kind"])
    assert _select_row(win, node.id)
    _flush()

    # THE ASYNC ROAD CARRIES THE KIND (the correttiva's assertion
    # model, paid here for the CONE — the new kind of this morso).
    from CAD_0.ui.display_pipeline import _DERIVABLE_KINDS
    assert fam["kind"] in _DERIVABLE_KINDS, (
        "the exact {} must ride the async derivation ladder — a "
        "missing kind renders the edit's mesh stale (K1 m12)".format(
            fam["kind"]))

    f0, f1 = fam["fields"]
    new0 = 0.8 if fam is CONE else 0.9
    undo_now = win._command_stack.undo_count()
    editor = _panel_field(win, f0)
    editor.setValue(new0)
    _flush()
    assert win._command_stack.undo_count() == undo_now + 1, \
        "the edit must push ONE undo"
    node_now = _node_of(win, fam["kind"])
    assert _panel_field(win, f0) is not None
    assert float(_panel_field(win, f0).value()) == pytest.approx(new0)
    # The OTHER field stands at its authored value (the recipe is
    # ONE truth, never a params-table echo).
    assert float(_panel_field(win, f1).value()) == \
        pytest.approx(fam["defaults"][1])
    # The mesh dirty (the async road's own input).
    assert node_now.mesh_dirty
    # The counts never move (the topology the recipe's constant).
    assert _row_value(win, "Counts (V/E/F/H)") == (
        "3/3/2/0" if fam is CONE else "2/1/1/0")

    # The UNDO returns the recipe's previous value (ONE act undone).
    win._command_stack.undo()
    _flush()
    assert float(_panel_field(win, f0).value()) == \
        pytest.approx(fam["defaults"][0])

    # THE VALUE CLASS refused in the status bar's words, the
    # previous value standing — NOTHING pushed (the refusal asserted
    # on the NODE, the recipe's truth: the editor's own row may
    # still hold the refused value until the deferred re-route).
    editor = _panel_field(win, f0)
    undo_now = win._command_stack.undo_count()
    editor.setValue(-0.5)
    _flush()
    assert win._command_stack.undo_count() == undo_now, \
        "a refused edit pushes NOTHING"
    node_now = _node_of(win, fam["kind"])
    assert getattr(node_now, _recipe_prop(fam, 0)) == \
        pytest.approx(fam["defaults"][0])


# --- 5. THE FILE ----------------------------------------------------------

@pytest.mark.parametrize("fam", FAMILIES, ids=["cone", "ellipsoid"])
def test_the_file_carries_the_citizens(workbench_app, fam, tmp_path):
    """The citizens were ALREADY format-bound (v0.10/v0.7 — the
    NO-BUMP law): the born-from-the-menu node rides the same file
    the loader always carried, and the loaded node edits exactly
    like a born one — the round-trip's own proof at the app's door."""
    import CAD_0.io as cad_io
    win = workbench_app
    _create(win, fam["kind"])
    node = _node_of(win, fam["kind"])
    assert node is not None
    nid = node.id

    path = tmp_path / "citizen.CAD_0"
    cad_io.save_native(str(path), win._scene)
    text = path.read_text(errors="replace")
    # NO-BUMP, pinned at the file's own version seat: the format is
    # v0.11.0 (the sphere's era), the kinds ride it as they did.
    assert '"version": "0.11.0"' in text
    assert '"kind": "{}"'.format(fam["kind"]) in text
    # The recipe's SERIALIZED field names (the file speaks the
    # recipe's own, native.cpp's pass — never the panel's label).
    if fam is CONE:
        for field, want in zip(fam["fields"], fam["defaults"]):
            assert '"{}": {}'.format(field, want) in text
    else:
        assert '"equatorial_radius": 0.75' in text
        assert '"polar_semiaxis": 0.5' in text

    # The load: a fresh scene, the app's own road.
    s2 = type(win._scene)()
    cad_io.load_native(str(path), s2)
    loaded = None
    for i in range(s2.node_count()):
        n = s2.node_at(i)
        if n is not None and n.kind == fam["kind"]:
            loaded = n
            break
    assert loaded is not None
    assert loaded.id == nid
    assert loaded.builder == ""
    for field, want in zip(fam["fields"], fam["defaults"]):
        assert getattr(loaded, _recipe_prop(fam, field)) == \
            pytest.approx(want)
    # And the loaded citizen edits exactly like a born one.
    s2_set = getattr(s2, _setter(fam, 0))
    s2_set(nid, 0.6)
    for i in range(s2.node_count()):
        n = s2.node_at(i)
        if n is not None and n.id == nid:
            loaded = n
            break
    assert getattr(loaded, _recipe_prop(fam, 0)) == \
        pytest.approx(0.6)


def _recipe_prop(fam, field_or_index):
    """The binding's node property for a recipe field (the panel's
    own door, K1 m12 D2)."""
    if isinstance(field_or_index, int):
        field = fam["fields"][field_or_index]
    else:
        field = field_or_index
    if fam is CONE:
        return {"base_radius": "cone_base_radius",
                "height": "cone_height"}[field]
    return {"equatorial": "ellipsoid_equatorial",
            "polar": "ellipsoid_polar"}[field]


def _setter(fam, index):
    """The binding's silent-edit method for a recipe field."""
    if fam is CONE:
        return {"base_radius": "set_cone_base_radius",
                "height": "set_cone_height"}[fam["fields"][index]]
    return {"equatorial": "set_ellipsoid_equatorial_radius",
            "polar": "set_ellipsoid_polar_semiaxis"}[
        fam["fields"][index]]


# --- 6. THE DETERMINISM ----------------------------------------------------

@pytest.mark.parametrize("fam", FAMILIES, ids=["cone", "ellipsoid"])
def test_the_same_sequence_twice_the_same_ids(workbench_app, fam):
    """The whole gesture sequence run twice: the same numbers, the
    same role tails, the same counts — the determinism the house
    pins at every door (the sphere suite's own sixth; the id
    counter SESSION state by design, the role tail compared)."""
    results = []
    for _ in range(2):
        win = workbench_app
        _create(win, fam["kind"])
        node = _node_of(win, fam["kind"])
        assert node is not None
        assert _select_row(win, node.id)
        _flush()
        editor = _panel_field(win, fam["fields"][0])
        editor.setValue(0.6 if fam is CONE else 0.8)
        _flush()
        born = _row_value(win, "Born names")
        born_tail = tuple(
            part.split(":", 1)[1] if ":" in part else part
            for part in born.split(", "))
        results.append((_row_value(win, "Counts (V/E/F/H)"),
                        born_tail,
                        _row_value(win, "Volume")))
        win.on_new()
        _flush()
    assert results[0] == results[1]
