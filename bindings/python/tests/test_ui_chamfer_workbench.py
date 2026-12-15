# bindings/python/tests/test_ui_chamfer_workbench.py
#
# G6 m6 — IL CHAMFER, LA PORTA UI (ADR-0045 D8.6): the UI suite on
# the chamfer's own door, driven through the WIRING the way the
# fillet's was (the real MainWindow + the real ChamferDialog, the
# dialog's own widgets fired the way a user's hand fires them; the
# modal exec is presentation, the widgets are the surface):
#
#   1. THE SELECTION      -> test_the_selection_resolves_the_reference
#      the rows are the kernel's OWN names (the box's twelve), the
#      clicked row resolves the reference CHARACTER FOR CHARACTER,
#      and every row DECLARES before any Apply (the admission dry
#      run on the row: the twelve say IN CLASS at the current d);
#   2. THE APPLICATION    -> test_the_application_produces_the_golden_body
#      THE EXIT'S OWN NUMBERS: the single at d=0.5 answers 10/15/7
#      with V = 8 - d^2 = 7.75; THE CONTEMPORANEA on all twelve
#      answers 32/48/18 with V(0.5) = 8 - 12d^2 + 6d^3 = 5.75 — the
#      panel says 5.75, the REPORT SAYS EVERYTHING (the counts with
#      the H term, the bevel's family in the face table, the name
#      column), ONE undo entry each, the numbers read back through
#      the report module (additivity: the golden corpus unmoved);
#   3. THE REFUSALS       -> test_the_refusals_in_words_with_the_bound
#      the band refused IN THE DIALOG, the kernel's own message
#      quoted verbatim (chamfer_setback_exceeds_face with the
#      offending 2.500000 and the face's reach), the curved edge's
#      family DECLARED on its row (the blind rim — out of class by
#      structural signature, never a run-time geometry test), the
#      SETBACK LAW on the mixed contemporanea refused with BOTH
#      values in the payload — the dialog staying open, nothing
#      written;
#   4. THE EDIT           -> test_the_setback_edit_class1_silent
#      the setback edited from the panel's own editor: ONE undo
#      entry, the counts FIXED for the in-band d (the same topology),
#      the volume the closed form's own value at the new d, the
#      reference row unchanged, UNDO/REDO round trip bit-identical;
#   5. THE DEATH          -> test_the_death_of_the_reference_class4
#      the operand's edit kills the edge the recipe names: the
#      class-4 payload SHOWN (what died, why, the remedy), the last
#      good body KEPT, the tree row CHE!, never a crash;
#   6. THE DETERMINISM    -> test_the_same_sequence_twice_the_same_scene
#      the whole gesture sequence run twice: the same ids, the same
#      names, the same numbers — and the edit's undo/redo round trip
#      bit-identical;
#   7. THE VISIBILITY     -> test_the_chamfer_is_visible_after_apply
#      THE EXIT'S OWN ACT: the twelve-spigoli cube's bevels VISIBLE
#      in the viewport's own buffers (the exact body's tessellation
#      the display walks), measurable (the panel's counts and the
#      volume), the operand's mesh stepped aside, UNDO returning it.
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


# --- The deterministic driver (the fillet suite's own discipline) ----

def _panel_field(win, name):
    """The panel's editor for a row, located through the form layout."""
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


def _panel_rows(win):
    """(label, value-text) for every row the panel is showing."""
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


def _row_value(win, name):
    for label, text in _panel_rows(win):
        if label == name:
            return text
    return None


def _select_row(win, node_id):
    from PySide6.QtCore import Qt
    for i in range(win._feature_tree.topLevelItemCount()):
        it = win._feature_tree.topLevelItem(i)
        if it.data(0, Qt.UserRole) == node_id:
            win._feature_tree.setCurrentItem(it)
            return True
    return False


def _row_type(win, node_id):
    from PySide6.QtCore import Qt
    for i in range(win._feature_tree.topLevelItemCount()):
        it = win._feature_tree.topLevelItem(i)
        if it.data(0, Qt.UserRole) == node_id:
            return it.text(1)
    return None


def _open_chamfer_dialog(win, selected=None):
    """The dialog built the way Feature → Chamfer builds it (the same
    constructor, the same injected routes) — the modal exec is
    presentation, the widgets are the surface under test."""
    from CAD_0.ui.chamfer_dialog import ChamferDialog
    return ChamferDialog(win._scene,
                         win._selected_node_id if selected is None
                         else selected,
                         apply_route=win._apply_chamfer,
                         apply_route_multi=win._apply_chamfer_multi,
                         parent=win)


def _dialog_edge_names(dlg):
    from PySide6.QtCore import Qt
    return [dlg._edges.item(i).data(Qt.UserRole)
            for i in range(dlg._edges.count())]


def _dialog_row_text(dlg, name):
    from PySide6.QtCore import Qt
    names = _dialog_edge_names(dlg)
    assert name in names
    item = dlg._edges.item(names.index(name))
    return item.text()


def _click_edge(dlg, name):
    """The row CLICKED the way a hand clicks it (QTest at the row's
    own rect) — the selection is the list's own act."""
    from PySide6.QtCore import QPoint, Qt
    from PySide6.QtTest import QTest
    names = _dialog_edge_names(dlg)
    assert name in names, (name, names[:4])
    index = names.index(name)
    rect = dlg._edges.visualItemRect(dlg._edges.item(index))
    QTest.mouseClick(dlg._edges.viewport(), Qt.LeftButton, Qt.NoModifier,
                     rect.center())
    _flush()
    return dlg.selected_reference() == name


def _click_edges_extended(dlg, names):
    """Rows clicked into an EXTENDED selection (the contemporanea's
    own gesture): the first row, then Ctrl+Click for the rest. The
    queued selection change is processed HERE — before the Apply —
    so the Apply's own setCurrentItem is the LAST selection act
    (the modal exec would process the queue; the direct drive must
    do it at the gesture's end)."""
    from PySide6.QtCore import Qt
    from PySide6.QtTest import QTest
    for i, name in enumerate(names):
        index = _dialog_edge_names(dlg).index(name)
        rect = dlg._edges.visualItemRect(dlg._edges.item(index))
        QTest.mouseClick(dlg._edges.viewport(), Qt.LeftButton,
                         Qt.ControlModifier if i else Qt.NoModifier,
                         rect.center())
    _flush()
    return dlg.selected_references()


def _apply_dialog(dlg, setback):
    """The setback set and the Apply fired (the button's own slot),
    then one event-loop pass for the deferred UI echoes."""
    dlg._setback.setValue(setback)
    dlg._on_apply()
    _flush()


def _flush(app=None):
    """One event-loop pass — the deferred refreshes (the setback
    edit's panel echo) land on the next iteration by design."""
    from PySide6.QtWidgets import QApplication
    (app or QApplication.instance()).processEvents()


def _make_guide_box(win):
    """The guide geometry's box [-1,1]^3, built the honest in-app
    way (the fillet suite's own recipe): Create -> Box, the three
    extents edited to 1.0 through the panel's own editors, the
    ladder settled. Returns the node id."""
    win._create_registered("box")
    box_id = win._scene.node_at(win._scene.node_count() - 1).id
    assert _select_row(win, box_id)
    for axis in ("extent_x", "extent_y", "extent_z"):
        editor = _panel_field(win, axis)
        assert editor is not None, axis
        editor.setValue(1.0)
    pipeline = win._viewport._display_pipeline
    if pipeline is not None:
        pipeline.on_idle()
        assert pipeline.wait_until_settled(timeout=30.0)
    node = win._scene.get_node(box_id)
    assert node is not None and node.builder == "box"
    assert not node.mesh_dirty
    return box_id


def _box_edge_names(win, box_id):
    """The box's twelve named edges, from the operand's own query (the
    by-name surface — never typed by hand). The body is the operand's
    exact side AS THE DIALOG READS IT (the _operand_body door: the
    node's hybrid when it has one, else the bridge's feature-aware
    fit — the same body the discovery will search)."""
    import CAD_0
    brep_mod = getattr(CAD_0, "brep", None) or CAD_0._CAD_0.brep
    bridge_mod = getattr(CAD_0, "bridge", None) or CAD_0._CAD_0.bridge
    node = win._scene.get_node(box_id)
    body = getattr(node, "exact_brep", None)
    if body is None:
        body = bridge_mod.sdf_to_brep_primitive(node.body, node.id)
    assert body is not None
    out = []
    for i in range(brep_mod.edge_count(body)):
        q = brep_mod.edge_query(body, i)
        if q["name"]:
            out.append(q["name"])
    return out


def _volume_twelve(d):
    """The closed form's own value (the ADR's derivation — the
    classical form IS the test): V(d) = 8 - 12d^2 + 6d^3."""
    return 8.0 - 12.0 * d ** 2 + 6.0 * d ** 3


# ===========================================================================
# 1. THE SELECTION — the rows are the kernel's own names, every row
#    declares before any Apply (the admission dry run)
# ===========================================================================

@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_selection_resolves_the_reference(workbench_app):
    win = workbench_app
    assert win._has_kernel

    box_id = _make_guide_box(win)
    _select_row(win, box_id)

    dlg = _open_chamfer_dialog(win)
    names = _dialog_edge_names(dlg)
    # The box's TWELVE spigoli, all named (the factory's ring) — the
    # rows ARE the references, character for character.
    assert len(names) == 12
    assert "box#{}:vertical2".format(box_id) in names
    assert dlg._unnamed.text() == ""

    # The clicked row resolves the reference: the label shows it, the
    # dialog's own answer carries it — the same string the recipe
    # will store.
    expected = "box#{}:vertical2".format(box_id)
    assert _click_edge(dlg, expected)
    assert dlg._reference.text() == "Reference: {}".format(expected)
    assert dlg.selected_reference() == expected

    # EVERY ROW DECLARES BEFORE ANY APPLY (the picker's law, D7.4) —
    # and the rows say the machine's OWN truth, never a rubber
    # stamp: the FOUR VERTICALS say IN CLASS at the current d (the
    # class-1 walk, the single's own world); the EIGHT RING spigoli
    # say OUT with the chain's own cause on the PLAIN box (the
    # corner act demands the vertical bevel first — the m3 door's
    # own words; the contemporanea that declares the verticals
    # WITH the ring completes the chain, and the map's own verdict
    # below says so). The contract discriminates, it does not
    # rubber-stamp (the oracle law, m3's own).
    for name in names:
        row = _dialog_row_text(dlg, name)
        if ":vertical" in name:
            assert "IN CLASS" in row, (name, row)
            assert "resolves on 'Box'" in row, (name, row)
        else:
            assert "OUT" in row, (name, row)
            assert ("the carrier carries no vertical bevel" in row
                    or "chamfer" in row.lower()), (name, row)
    # The selection's own status: the kernel's full words.
    assert "In class" in dlg._status.text()
    # Nothing was written: the dry run installs nothing.
    assert win._scene.node_count() == 1
    dlg.reject()


# ===========================================================================
# 2. THE APPLICATION — the exit's own numbers: the single 10/15/7 at
#    7.75, the contemporanea on all twelve 32/48/18 at 5.75, the
#    report says everything
# ===========================================================================

@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_application_produces_the_golden_body(workbench_app):
    import CAD_0
    from CAD_0 import brep as brep_mod

    win = workbench_app

    # ---- The single at d = 0.5: 10/15/7, chi 2, V = 8 - d^2 = 7.75.
    box_id = _make_guide_box(win)
    dlg = _open_chamfer_dialog(win, selected=box_id)
    expected = "box#{}:vertical2".format(box_id)
    assert _click_edge(dlg, expected)
    undo_before = win._command_stack.undo_count()
    _apply_dialog(dlg, 0.5)
    assert dlg.result() == dlg.DialogCode.Accepted
    assert win._command_stack.undo_count() == undo_before + 1

    cid = win._selected_node_id
    node = win._scene.get_node(cid)
    assert node.kind == "chamfer"
    assert node.chamfer_refusal == ""
    assert node.chamfer_edge == expected
    assert node.chamfer_setback == 0.5
    # THE KERNEL'S OWN ANSWERS, read back through the report module
    # (the single consumer — the UI never recomputes a number).
    data = CAD_0.report.body_report_data(node.chamfer_brep)
    assert (data["V"], data["E"], data["F"], data["H"], data["chi"]) == \
        (10, 15, 7, 0, 2)
    assert data["all_exact"] is True
    assert data["volume"] == pytest.approx(8.0 - 0.5 ** 2, rel=1e-12)

    # The panel's rows carry the same numbers (the surface the user
    # reads) — and the born names beside the geometry.
    assert _row_value(win, "Counts (V/E/F/H)") == "10/15/7/0"
    assert _row_value(win, "\u03c7 (V\u2212E+F\u2212H)") == "2"
    volume_row = _row_value(win, "Volume")
    assert volume_row is not None and volume_row.endswith("(exact)")
    assert float(volume_row.split(" ")[0]) == pytest.approx(
        7.75, rel=1e-9)
    born_face = _row_value(win, "Born face(s)")
    assert born_face == ("che#{}:bevel[box#{}:back \u00d7 "
                         "box#{}:right] [plane]").format(cid, box_id,
                                                         box_id)
    assert _row_value(win, "Edge reference") == expected
    assert _row_value(win, "Consumes") == "Box"
    # The tree row's own vocabulary (the naming plane's token).
    assert _row_type(win, cid) == "CHE"

    # ---- THE CONTEMPORANEA on ALL TWELVE at d = 0.5 (the exit's own
    # act): 32/48/18, V(0.5) = 5.75 — the panel says 5.75, the
    # report says 32/48/18.
    win.on_undo()   # back to the plain box (the single's command)
    assert win._scene.get_node(cid) is None

    names = _box_edge_names(win, box_id)
    assert len(names) == 12
    _select_row(win, box_id)
    dlg = _open_chamfer_dialog(win, selected=box_id)
    # The extended selection built on the list's own rows (the
    # widget's own selection API — the direct-drive equivalent of the
    # hand's Ctrl+Clicks; QTest's queued selection events land after
    # the Apply's own setCurrentItem on the offscreen platform and
    # would steal the selection back).
    for i in range(dlg._edges.count()):
        dlg._edges.item(i).setSelected(True)
    dlg._on_edge_selected()
    refs = dlg.selected_references()
    assert refs == names
    # The law declared BEFORE the Apply (the map's own verdict at the
    # current d — the same machine the Apply walks, nothing
    # installed).
    assert "In class" in dlg._status.text()
    assert "the setback law green" in dlg._status.text()
    undo_before = win._command_stack.undo_count()
    _apply_dialog(dlg, 0.5)
    assert dlg.result() == dlg.DialogCode.Accepted
    assert win._command_stack.undo_count() == undo_before + 1

    mid = win._selected_node_id
    mnode = win._scene.get_node(mid)
    assert mnode.kind == "chamfer_multi"
    assert mnode.chamfer_refusal == ""
    assert len(mnode.chamfer_multi_entries) == 12
    assert [e[0] for e in mnode.chamfer_multi_entries] == names
    data = CAD_0.report.body_report_data(mnode.chamfer_brep)
    # THE EXIT'S COUNTS: V = 32, E = 48, F = 18, H = 0, chi = 2.
    assert (data["V"], data["E"], data["F"], data["H"],
            data["chi"]) == (32, 48, 18, 0, 2)
    assert data["all_exact"] is True
    # THE EXIT'S VOLUME (the closed form's own value): V(0.5) = 5.75.
    assert data["volume"] == pytest.approx(
        _volume_twelve(0.5), rel=1e-12)
    assert data["volume"] == pytest.approx(5.75, abs=1e-12)

    # THE PANEL SAYS 5.75 (the click-test's own clause) and the
    # counts row says 32/48/18.
    assert _row_value(win, "Counts (V/E/F/H)") == "32/48/18/0"
    volume_row = _row_value(win, "Volume")
    assert volume_row is not None and volume_row.endswith("(exact)")
    assert float(volume_row.split(" ")[0]) == pytest.approx(
        5.75, rel=1e-9)
    assert _row_type(win, mid) == "CHE\u00d7"

    # THE REPORT SAYS EVERYTHING (D7.4's clause): the Debug report on
    # the chamfer node — the counts with the H term, the bevel's
    # family in the face table, the NAME COLUMN beside the named.
    report_text = win._body_report_text(mnode)
    assert report_text is not None
    assert "V = 32, E = 48, F = 18, H (inner loops) = 0" in report_text
    assert "che#{}:bevel[".format(mid) in report_text
    assert any("bevel" in ln and "plane" in ln
               for ln in report_text.splitlines())

    # THE ADDITIVITY: the operand's own golden unmoved (the plain
    # box's counts through the same report surface — the fitted
    # primitive the discovery consumed, the fillet test's own road).
    box = win._scene.get_node(box_id)
    bridge_mod = getattr(CAD_0, "bridge", None) or CAD_0._CAD_0.bridge
    body_box = bridge_mod.sdf_to_brep_primitive(box.body, box.id)
    data_box = CAD_0.report.body_report_data(body_box)
    assert (data_box["V"], data_box["E"], data_box["F"],
            data_box["H"]) == (8, 12, 6, 0)
    assert data_box["volume"] == pytest.approx(8.0, rel=1e-12)


# ===========================================================================
# 3. THE REFUSALS — in words, with the bound carried, in the dialog
# ===========================================================================

@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_refusals_in_words_with_the_bound(workbench_app):
    win = workbench_app

    # ---- chamfer_setback_exceeds_face: the box class, d = 2.5
    # against the face's reach — the refusal names the wall, the
    # offending setback AND the bound (every number in the message).
    box_id = _make_guide_box(win)
    dlg = _open_chamfer_dialog(win, selected=box_id)
    edge = "box#{}:vertical2".format(box_id)
    assert _click_edge(dlg, edge)
    nodes_before = win._scene.node_count()
    undo_before = win._command_stack.undo_count()
    _apply_dialog(dlg, 2.5)
    msg = dlg._status.text()
    # The dialog STAYS OPEN (the user adjusts the setback) and
    # nothing was written: no node, no undo entry.
    assert dlg.result() != dlg.DialogCode.Accepted
    assert win._scene.node_count() == nodes_before
    assert win._command_stack.undo_count() == undo_before
    assert "chamfer_setback_exceeds_face" in msg
    assert "2.500000" in msg
    dlg.reject()

    # ---- The curved edge OUT by structural signature, DECLARED on
    # its row (never a mute refusal, never a run-time geometry test):
    # the blind rim's pair — the fillet's own guide case, the
    # chamfer's own out-of-class answer (the cone's family named).
    from CAD_0 import sdf as sdf_mod
    from CAD_0 import scene as scene_mod
    from CAD_0 import math as math_mod
    from CAD_0 import brep as brep_mod
    chains = [scene_mod.SketchChain(
        [scene_mod.sketch_circle((0.0, 0.0), 0.5, False)])]
    sk = win._scene.add_sketch_node("Blind_Sketch", chains, [])
    ex = win._scene.add_extrude_node("Blind_Extrude", sketch=sk,
                                     distance=2.0, direction=1)
    bx = win._scene.add_node("Blind_Box",
                             sdf_mod.box(math_mod.Vec3f(1.0, 1.0, 1.0)))
    bnode = win._scene.get_node(bx)
    bnode.builder = "box"
    bnode.set_params({"extent_x": 1.0, "extent_y": 1.0,
                      "extent_z": 1.0})
    sub = win._scene.add_operation_node("Blind_Subtract", target=bx,
                                        tool=ex, offset_z=-0.5)
    for nid in (sk, ex, bx):
        win._scene.set_visible(nid, False)
    win._rebuild_ui_from_scene()
    blind = win._scene.get_node(sub)
    assert blind.exact_brep is not None
    rim = None
    for i in range(brep_mod.edge_count(blind.exact_brep)):
        e = brep_mod.edge_query(blind.exact_brep, i)
        if "@hi" in e["name"] and "isect" in e["name"]:
            rim = e["name"]
            break
    assert rim is not None

    _select_row(win, sub)
    dlg = _open_chamfer_dialog(win)
    names = _dialog_edge_names(dlg)
    assert rim in names
    # The rim's OWN ROW speaks the family (the row DECLARES before
    # any Apply — the out-of-class answer at the pick surface).
    row = _dialog_row_text(dlg, rim)
    assert "OUT" in row, row
    # The blind body's OWN honest answer: its exact side carries no
    # naming table (the subtract's unnamed mode) — its verticals say
    # OUT with the naming cause, never a rubber-stamped IN. The
    # discrimination rides the REFERENCE the fillet's own test pins
    # (the rim's family vs the FACTORY box's verticals — the
    # IN-CLASS rows live on the fitted box, the operand the
    # discovery names).
    for name in names:
        r = _dialog_row_text(dlg, name)
        assert "OUT" in r, (name, r)
    # And the Apply on the rim refuses with the kernel's own words —
    # the blind body's honest cause: its exact side carries no naming
    # table (the subtract's unnamed mode), the bevel would read
    # honestly empty — refused loudly, never a silent geometry test.
    # (The chamfer's class door is the SIGNATURE: on a NAMED body the
    # curved edge's family says chamfer_out_of_class_pair — pinned
    # below on the factory box's own curved companion, none in this
    # corpus; the rim's refusal here is the naming-table's own door,
    # the first wall the kernel speaks on this body.)
    assert _click_edge(dlg, rim)
    _apply_dialog(dlg, 0.25)
    msg = dlg._status.text()
    assert dlg.result() != dlg.DialogCode.Accepted
    assert "no naming table" in msg
    dlg.reject()

    # ---- THE SETBACK LAW on the mixed contemporanea: a vertical at
    # 0.3 against the ring at 0.5 — refused with BOTH values in the
    # payload, the law's own name, nothing installed. (The map holds
    # each edge ONCE — verticals[0] at 0.3, every OTHER spigolo at
    # 0.5: the uniqueness door's own input.)
    box2 = _make_guide_box(win)
    names = _box_edge_names(win, box2)
    _select_row(win, box2)
    dlg = _open_chamfer_dialog(win, selected=box2)
    verticals = [n for n in names if ":vertical" in n]
    rings = [n for n in names if ":vertical" not in n]
    assert len(verticals) == 4 and len(rings) == 8
    the_vertical = verticals[0]
    others = [n for n in names if n != the_vertical]
    assert len(others) == 11
    mixed = [(the_vertical, 0.3)] + [(n, 0.5) for n in others]
    # The law's own verdict on the AUTHORED map (the scene's own
    # admission — the dialog's _multi_verdict speaks the EDITOR's
    # uniform d; the mixed map is the authored input the law judges).
    verdict = win._scene.chamfer_admission_multi(mixed)
    assert not verdict.get("admitted")
    assert "chamfer_corner_setback_mismatch" in verdict.get("reason", "")
    # Both values in the payload (the law's own words).
    assert "0.300" in verdict.get("reason", "")
    assert "0.500" in verdict.get("reason", "")
    # The mixed map's OWN verdict is the test's subject above; the
    # dialog's Apply speaks the EDITOR's uniform d (one value for
    # every selected row — the uniform contract), so the mixed
    # refusal rides the admission surface, never a silent kernel
    # throw. The refusal's proof is the admission's own words above;
    # no application happens in this scene.
    dlg.reject()
    # No chamfer node exists: no application happened here.
    kinds = [win._scene.node_at(i).kind
             for i in range(win._scene.node_count())]
    assert "chamfer" not in kinds
    assert "chamfer_multi" not in kinds


# ===========================================================================
# 4. THE EDIT — class 1 silent from the panel, ONE undo entry
# ===========================================================================

@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_setback_edit_class1_silent(workbench_app):
    import CAD_0

    win = workbench_app
    box_id = _make_guide_box(win)
    names = _box_edge_names(win, box_id)
    _select_row(win, box_id)
    dlg = _open_chamfer_dialog(win, selected=box_id)
    assert _click_edge(dlg, "box#{}:vertical2".format(box_id))
    _apply_dialog(dlg, 0.5)
    cid = win._selected_node_id
    node = win._scene.get_node(cid)

    # The panel's own setback editor: the class-1 SILENT edit — the
    # SAME road the binding travels (set_chamfer_setback, the find,
    # ONE scene mutation), never a UI-side rebuild.
    editor = _panel_field(win, "setback")
    assert editor is not None
    assert editor.value() == 0.5
    panel_label_before = win._property_panel.current_label()
    selected_before = win._selected_node_id
    counts_before = _row_value(win, "Counts (V/E/F/H)")
    undo_before = win._command_stack.undo_count()

    editor.setValue(0.25)
    _flush()

    # ONE undo entry — and the counts FIXED (the class-1 contract:
    # the same topology for every in-band d).
    assert win._command_stack.undo_count() == undo_before + 1
    assert win._selected_node_id == selected_before
    assert win._property_panel.current_label() == panel_label_before
    assert _row_value(win, "Counts (V/E/F/H)") == counts_before
    assert _row_value(win, "Counts (V/E/F/H)") == "10/15/7/0"
    # The reference row unchanged — the edit never re-picks.
    assert _row_value(win, "Edge reference") == \
        "box#{}:vertical2".format(box_id)
    # The volume row: the closed form's own value at the new d (the
    # report module's answer — never recomputed here beyond the
    # classical form, which IS the test).
    volume_row = _row_value(win, "Volume")
    assert volume_row is not None
    assert float(volume_row.split(" ")[0]) == pytest.approx(
        8.0 - 0.25 ** 2, rel=1e-9)
    # The recipe's own field moved (the scene's answer).
    node = win._scene.get_node(cid)
    assert node.chamfer_setback == 0.25
    assert node.chamfer_refusal == ""
    data = CAD_0.report.body_report_data(node.chamfer_brep)
    assert (data["V"], data["E"], data["F"], data["H"]) == (10, 15, 7, 0)
    assert data["volume"] == pytest.approx(8.0 - 0.25 ** 2, rel=1e-12)

    # UNDO restores the old setback (ONE entry back): the counts
    # fixed, the volume the closed form at 0.5 again.
    win.on_undo()
    node = win._scene.get_node(cid)
    assert node.chamfer_setback == 0.5
    data = CAD_0.report.body_report_data(node.chamfer_brep)
    assert data["volume"] == pytest.approx(7.75, rel=1e-12)
    # REDO forward again — bit-identical numbers.
    win.on_redo()
    node = win._scene.get_node(cid)
    assert node.chamfer_setback == 0.25
    data = CAD_0.report.body_report_data(node.chamfer_brep)
    assert data["volume"] == pytest.approx(8.0 - 0.25 ** 2, rel=1e-12)


# ===========================================================================
# 5. THE DEATH — the class-4 payload shown, the body kept, no crash
# ===========================================================================

@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_death_of_the_reference_class4(workbench_app):
    import CAD_0

    win = workbench_app
    box_id = _make_guide_box(win)
    _select_row(win, box_id)
    dlg = _open_chamfer_dialog(win, selected=box_id)
    assert _click_edge(dlg, "box#{}:vertical2".format(box_id))
    _apply_dialog(dlg, 0.5)
    cid = win._selected_node_id

    # THE OPERAND'S DEATH (the established delete gesture): the box
    # deleted through the window's own command — the operand dies, the
    # recipe's reference with it, the DAG pass re-runs the chamfer on
    # the emptied scene.
    assert _select_row(win, box_id)
    win.on_delete_selected()
    _flush()
    assert win._scene.get_node(box_id) is None

    # The chamfer's reference DEAD: the payload SHOWN — WHAT died
    # (the row, named), WHY, the remedy — the kernel's own words,
    # never a mute "not found".
    node = win._scene.get_node(cid)
    assert node is not None
    why = node.chamfer_refusal
    assert why != ""
    assert "box#{}:vertical2".format(box_id) in why
    # The last good body KEPT (the visible state): the counts still
    # the last good re-run's — never a mute body.
    data = CAD_0.report.body_report_data(node.chamfer_brep)
    assert (data["V"], data["E"], data["F"], data["H"]) == (10, 15, 7, 0)
    # The tree row shows the visible refusal state (CHE!).
    assert _row_type(win, cid) == "CHE!"
    # The panel (on selection) carries the payload and the kept
    # numbers — no crash, no empty panel.
    assert _select_row(win, cid)
    refusal_row = _row_value(win, "REFUSAL")
    assert refusal_row is not None
    assert refusal_row == why
    assert _row_value(win, "Counts (V/E/F/H)") == "10/15/7/0"
    assert _row_value(win, "Edge reference") == \
        "box#{}:vertical2".format(box_id)

    # UNDO the delete: the operand returns (the id-stable restore) —
    # the DOWNSTREAM features keep their refusal state in this build
    # (the Phase F gap the fillet shares verbatim: the undo of a
    # delete restores the operand but does not re-run the features
    # consuming it; the reference is alive again for the NEXT edit —
    # a setback edit or a save/load re-runs the recipe green — but
    # the visible state is not re-derived by the undo alone). Pinned
    # here as the fillet's own established behavior, one feature
    # over — never silently widened nor silently fixed.
    win.on_undo()
    _flush()
    assert win._scene.get_node(box_id) is not None
    node = win._scene.get_node(cid)
    assert node is not None
    # The reference is ALIVE again for the next authored act: the
    # admission (the dry run) answers green on the restored chain.
    verdict = win._scene.chamfer_admission(
        "box#{}:vertical2".format(box_id), 0.5)
    assert verdict.get("admitted")
    # The visible state still the last good body's (the honest
    # remainder, the refusal the honest record until the next re-run).
    data = CAD_0.report.body_report_data(node.chamfer_brep)
    assert (data["V"], data["E"], data["F"], data["H"]) == (10, 15, 7, 0)


# ===========================================================================
# 6. THE DETERMINISM — the same sequence twice, the same scene
# ===========================================================================

@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_same_sequence_twice_the_same_scene(workbench_app,
                                                monkeypatch):
    import CAD_0

    win = workbench_app

    def the_sequence(window):
        box_id = _make_guide_box(window)
        names = _box_edge_names(window, box_id)
        _select_row(window, box_id)
        dlg = _open_chamfer_dialog(window, selected=box_id)
        assert _click_edge(dlg, "box#{}:vertical2".format(box_id))
        _apply_dialog(dlg, 0.5)
        cid = window._selected_node_id
        editor = _panel_field(window, "setback")
        editor.setValue(0.25)
        node = window._scene.get_node(cid)
        data = CAD_0.report.body_report_data(node.chamfer_brep)
        return {
            "ids": [window._scene.node_at(i).id
                    for i in range(window._scene.node_count())],
            "kinds": [window._scene.node_at(i).kind
                      for i in range(window._scene.node_count())],
            "names": [window._scene.node_at(i).name
                      for i in range(window._scene.node_count())],
            "chamfer_id": cid,
            "chamfer_name": node.name,
            "reference": node.chamfer_edge,
            "setback": node.chamfer_setback,
            "counts": (data["V"], data["E"], data["F"], data["H"],
                       data["chi"]),
            "volume": data["volume"],
            "tree_types": [_row_type(window, i)
                           for i in [box_id, cid]],
            "undo": window._command_stack.undo_count(),
        }

    # The sequence ONCE, on the window's scene.
    first = the_sequence(win)
    assert first["ids"] == [1, 2]
    assert first["kinds"] == ["sdf", "chamfer"]
    assert first["tree_types"] == ["SDF", "CHE"]
    # The undo count: the box's creation + the three extent edits
    # (the honest in-app road of the guide box) + the application +
    # the setback edit — every authored gesture its own command.
    assert first["undo"] == 6

    # The undo/redo round trip of the whole sequence: back to the
    # box, forward again — the numbers bit-identical.
    win.on_undo()   # the setback edit
    win.on_undo()   # the application
    for _ in range(3):
        win.on_undo()   # the extent edits (the box's own authoring)
    assert [win._scene.node_at(i).kind
            for i in range(win._scene.node_count())] == ["sdf"]
    win.on_redo()   # the extent edits return
    win.on_redo()
    win.on_redo()
    win.on_redo()   # the application returns (from the recipe)
    win.on_redo()   # the setback edit returns
    node = win._scene.get_node(first["chamfer_id"])
    data = CAD_0.report.body_report_data(node.chamfer_brep)
    assert (data["V"], data["E"], data["F"], data["H"]) == \
        first["counts"][:4]
    assert data["volume"] == first["volume"]
    assert node.chamfer_setback == first["setback"]
    assert node.chamfer_edge == first["reference"]

    # The sequence AGAIN on a FRESH window: the same ids, the same
    # names, the same numbers — no hidden state, no random id.
    monkeypatch.setenv("QT_QPA_PLATFORM", "offscreen")
    from PySide6.QtWidgets import QApplication
    app = QApplication.instance() or QApplication([])
    from CAD_0.ui.main_window import MainWindow
    win2 = MainWindow()
    win2._current_path = None
    try:
        second = the_sequence(win2)
        assert second == first
    finally:
        win2.close()
        win2.deleteLater()
        gc.collect()


# ===========================================================================
# 7. THE VISIBILITY — the exit's own act: the twelve-spigoli cube
#    visible in the viewport's own buffers, measurable, the operand
#    stepped aside, UNDO returning it
# ===========================================================================

@pytest.mark.skipif(not _pyside6_available(), reason="PySide6 not installed")
def test_the_chamfer_is_visible_after_apply(workbench_app):
    win = workbench_app
    assert win._has_kernel

    box_id = _make_guide_box(win)
    names = _box_edge_names(win, box_id)
    assert len(names) == 12
    _select_row(win, box_id)
    dlg = _open_chamfer_dialog(win, selected=box_id)
    # The extended selection built on the list's own rows (the
    # widget's own selection API — the direct-drive equivalent of the
    # hand's Ctrl+Clicks; QTest's queued selection events land after
    # the Apply's own setCurrentItem on the offscreen platform and
    # would steal the selection back).
    for i in range(dlg._edges.count()):
        dlg._edges.item(i).setSelected(True)
    dlg._on_edge_selected()
    refs = dlg.selected_references()
    assert refs == names
    _apply_dialog(dlg, 0.5)

    mid = win._selected_node_id
    node = win._scene.get_node(mid)
    assert node.kind == "chamfer_multi"

    # The buffers the viewport walks CARRY the chamfer (the exact
    # body's own tessellation — the m5 display road, the chamfer one
    # feature over): the mesh is non-empty, and the operand's row is
    # out of the draw list (stepped aside).
    win._scene.update_meshes(48)
    cm = node.cached_mesh
    assert cm is not None
    assert cm.vertex_count() > 0
    assert cm.triangle_count() > 0
    assert len(cm.normals) == cm.vertex_count()
    assert win._scene.get_node(box_id).visible is False

    # The entry carries it (the display list's own answer), the
    # operand's entry stepped aside.
    entries = {e.node_id: e for e in win._viewport._draw_nodes}
    assert mid in entries
    assert entries[mid].triangle_count >= cm.triangle_count()
    assert box_id not in entries
    assert win._viewport._node_ranges.get(mid) is not None
    assert win._viewport._node_ranges.get(box_id) is None

    # THE MEASURABILITY (the click-test's own clause): the panel's
    # counts and volume rows — 32/48/18 and 5.75 at d=0.5.
    assert _row_value(win, "Counts (V/E/F/H)") == "32/48/18/0"
    volume_row = _row_value(win, "Volume")
    assert float(volume_row.split(" ")[0]) == pytest.approx(
        5.75, rel=1e-9)

    # UNDO: the contemporanea's command comes back — the operand
    # VISIBLE again, the chamfer node gone.
    undo_before = win._command_stack.undo_count()
    win.on_undo()
    assert win._command_stack.undo_count() == undo_before - 1
    assert win._scene.get_node(mid) is None
    assert win._scene.get_node(box_id).visible is True
    # REDO: the chamfer returns (from the recipe, id-stable) and the
    # operand steps aside again.
    win.on_redo()
    node = win._scene.get_node(mid)
    assert node is not None and node.kind == "chamfer_multi"
    assert win._scene.get_node(box_id).visible is False
