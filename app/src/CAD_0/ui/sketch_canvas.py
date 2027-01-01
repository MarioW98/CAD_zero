"""CAD_0.ui.sketch_canvas — the 2D sketch canvas (ADR-0030 D5, unit 4).

The binding interaction specification, implemented. The governing
principle (D5's preamble, stated once and applied everywhere):

> Direct manipulation is the outer face; the recipe is the real
> object. Every graphical gesture is a write of parameters into the
> sketch node's recipe. No free geometric state exists that the
> document cannot rewrite.

The canvas shows exactly one of three things: (a) a rendering of
recipe parameters, (b) a transient preview of the gesture in
progress, (c) an acceptance glyph for a suggestion. There is no
fourth thing; a fourth thing is a bug. The grid, the background and
the in-canvas status bar are the pinned chrome of D5.3's aspect
table, not a fourth thing.

QPainter only — no GL (the draft's rendering decision stands). The
view is the world XY plane seen from +Z: +X right, +Y up. Pan and
zoom are transient view state, never document state; a reopened
sketch fits its content (D5.6).

THE WORKBENCH (ADR-0040 D4, G4 m3): the canvas carries the SOLVER
SESSION — the authored constraint list (session state; m4 owns the
serialization), LA BOLLETTA on the status line (the honest DoF
counter, recomputed at the COLD SITES only — every write route
funnels through ``_after_write``, the certificate's own economy:
zero cost at rest), and THE CLASSES IN WORDS (the last
solve/admission's answer, the register's own vocabulary). The
rectangle macro is the one new TOOL (D1's composition: four
segments + thirteen constraints in ONE act); the constraint
gestures arm a two-step pick (the selection-driven menu's better
half). The D5.1–D5.5 rules below are NOT touched, save D5.4 as
ADR-0055 (SK1 m1) amended it: the gesture's points SNAP — to the
recipe's notable points within the kernel's pixel radius, to an axis
within its angular band — and a point landing on an ENDPOINT authors
the coincidence (pre-admitted at the gesture). The kernel's pure
``infer_gesture`` decides; this canvas converts and applies. The H/V
snap stays a VALUE (the axes family is queued, ADR-0040 D1) and Shift
suppresses every snap.

Class validation (D5.5) calls the KERNEL's predicates through the
bindings — ``scene.sketch_entity_error`` — never a UI-side rulebook.
The definition state (D5.3) is ``scene.sketch_chain_closed`` — the
same chain_is_closed behind the extrude's closure precondition. The
picking/snapping measures (the exact per-entity formulas of D5.2)
live here: they measure CURVES, never the composed field ("the field
is not a measuring stick").
"""

from __future__ import annotations

import math
from typing import Optional

from PySide6.QtCore import QLineF, QPoint, QPointF, Qt, Signal
from PySide6.QtGui import QColor, QPainter, QPen
from PySide6.QtWidgets import QLineEdit, QWidget

# --- The pinned aspect table (D5.3) — normative, not a theme ------------

COLOR_BACKGROUND = QColor("#1E1E1E")     # flat
COLOR_OUTER_CLOSED = QColor("#FFFFFF")   # closed chain, outer role, 2px solid
COLOR_HOLE_CLOSED = QColor("#7E57C2")    # closed chain, hole role, 2px solid
COLOR_UNDER_DEFINED = QColor("#E8A33D")  # open chain: dash [6,3], wins over role
COLOR_SELECTED = QColor("#4FC1FF")       # 3px solid + 6x6 px square handles
COLOR_PREVIEW = QColor("#9AA0A6")        # dash [2,2], 1px
COLOR_GLYPH = QColor("#4FC1FF")          # 5px circle marker + the value as text
# The reference grid (ADR-0056): VIEW STATE only — drawn behind the
# entities, never in the recipe, never serialized, never a write. The
# step adapts to the zoom on the {1, 2, 5} ladder so a minor line never
# crowds the pixel floor; the grid's world (world-unit steps through the
# view's scale) is its OWN — never the pick radius (pixels) and never the
# solver's bands (mm), the three typed worlds of ADR-0035 D2.
COLOR_GRID_MINOR = QColor("#3A3F44")   # the minor lines (the old dot colour)
COLOR_GRID_MAJOR = QColor("#4A5057")   # every major (a clean decade)
COLOR_GRID_AXIS = QColor("#5F6B76")    # the origin's axes, the reference's own
GRID_MINOR_SPACING_MIN_PX = 10.0        # the legibility floor the step adapts to
GRID_MAJOR_EVERY = 10                   # minors between majors — clean decades
COLOR_REJECTION = QColor("#FF6E6E")      # canvas status bar, until next gesture

GESTURE_THRESHOLD_PX = 2.0    # what counts as degenerate (D5.5)
SELECT_THRESHOLD_PX = 10.0    # nearest-entity picking (D5.2)
# The snap's bands (the notable-point radius in PIXELS, the H/V band in
# RADIANS) live in the kernel — sketch_inference.hpp, ADR-0055 — and reach
# the canvas through the bindings (CAD_0.scene.kSnapPointPx and the
# SnapBands the inference takes): the display world's constants, never
# the solver's, and never a second copy here.

ARC_RENDER_SEGMENTS = 96      # polyline sampling for rendering only


# --- Pure geometry helpers (the D5.2 measuring stick) --------------------
#
# Exact per-entity formulas on the recipe's dict form (what
# scene.sketch_chains returns). They measure the CURVE — never the
# composed field.

def entity_endpoints(e: dict):
    """The (start, end) endpoints of a segment/arc; None for a circle
    (a circle is a closed loop with no endpoints to connect)."""
    if e["kind"] == "segment":
        return (tuple(e["a"]), tuple(e["b"]))
    if e["kind"] == "arc":
        a0 = e["start_angle"]
        a1 = a0 + e["sweep"]
        cx, cy = e["center"]
        r = e["radius"]
        return ((cx + r * math.cos(a0), cy + r * math.sin(a0)),
                (cx + r * math.cos(a1), cy + r * math.sin(a1)))
    return None


def point_segment_distance(p, a, b) -> float:
    """The exact point-segment distance (clamped projection)."""
    ax, ay = a
    bx, by = b
    px, py = p
    dx, dy = bx - ax, by - ay
    seg_sq = dx * dx + dy * dy
    if seg_sq <= 0.0:
        return math.hypot(px - ax, py - ay)
    t = ((px - ax) * dx + (py - ay) * dy) / seg_sq
    t = max(0.0, min(1.0, t))
    return math.hypot(px - (ax + t * dx), py - (ay + t * dy))


def point_arc_distance(p, center, radius, a0, sweep) -> float:
    """The exact CLAMPED arc distance: the radial distance when the
    point's angle lies in the span, else the distance to the nearer
    endpoint."""
    cx, cy = center
    px, py = p
    vx, vy = px - cx, py - cy
    d = math.hypot(vx, vy)
    if d <= 0.0:
        return radius  # the center: |0 - r|
    angle = math.atan2(vy, vx)
    rel = (angle - a0) % (2.0 * math.pi)
    if rel <= sweep:
        return abs(d - radius)
    # Clamp to the nearer endpoint of the span.
    span = ((rel, False), (2.0 * math.pi - rel, True))
    _, at_end = min(span)
    edge = a0 + sweep if at_end else a0
    ex = cx + radius * math.cos(edge)
    ey = cy + radius * math.sin(edge)
    return math.hypot(px - ex, py - ey)


def entity_curve_distance(e: dict, p) -> float:
    """Distance from p to the entity's CURVE, the exact per-entity
    formula (D5.2's picking rule — never the composed field)."""
    if e["kind"] == "segment":
        return point_segment_distance(p, tuple(e["a"]), tuple(e["b"]))
    if e["kind"] == "circle":
        cx, cy = e["center"]
        return abs(math.hypot(p[0] - cx, p[1] - cy) - e["radius"])
    return point_arc_distance(p, tuple(e["center"]), e["radius"],
                              e["start_angle"], e["sweep"])


def segment_length(e: dict) -> float:
    a, b = e["a"], e["b"]
    return math.hypot(b[0] - a[0], b[1] - a[1])


def arc_mid_angle(e: dict) -> float:
    return e["start_angle"] + 0.5 * e["sweep"]


def polar(center, radius, angle):
    return (center[0] + radius * math.cos(angle),
            center[1] + radius * math.sin(angle))


# --- The named-parameter tables (D5.1 — the names are the spec) ----------

ENTITY_PARAM_ORDER = {
    "segment": ["x0", "y0", "x1", "y1", "interior_left"],
    "circle": ["cx", "cy", "r", "hole"],
    "arc": ["cx", "cy", "r", "a0", "a1", "hole"],
}


def params_from_entity(e: dict) -> dict:
    """The recipe's entity as the named-parameter table the panel and
    the inline editor address (D5.1: the names, as serialized)."""
    if e["kind"] == "segment":
        return {"x0": float(e["a"][0]), "y0": float(e["a"][1]),
                "x1": float(e["b"][0]), "y1": float(e["b"][1]),
                "interior_left": bool(e["interior_left"])}
    if e["kind"] == "circle":
        return {"cx": float(e["center"][0]), "cy": float(e["center"][1]),
                "r": float(e["radius"]), "hole": bool(e["hole"])}
    a1 = e["start_angle"] + e["sweep"]
    return {"cx": float(e["center"][0]), "cy": float(e["center"][1]),
            "r": float(e["radius"]), "a0": float(e["start_angle"]),
            "a1": float(a1), "hole": bool(e["hole"])}


def entity_label(e: dict, chain: int, index: int) -> str:
    """A stable, human-readable name (the certificate's own format)."""
    kind = e["kind"]
    return "{}[chain {} #{}]".format(kind, chain, index)




def kernel_surface_message() -> str:
    """The startup probe (the click-test defect's root cause, named
    before ANY gesture): every kernel surface the pure-Python UI
    requires exists in the loaded extension? Empty when it does; the
    named diagnosis with the rebuild remedy when it does not — the
    condition the launcher's rsync route leaves behind (the UI refreshed
    over an extension that predates it)."""
    import CAD_0
    scene = CAD_0.scene
    missing = [name for name
               in ("SketchGesture", "infer_gesture", "SnapBands",
                   "notable_points", "notable_label", "snap_point",
                   "kSnapPointPx")
               if not hasattr(scene, name)]
    if not missing:
        return ""
    return ("the compiled _CAD_0 extension is older than this UI: "
            "{} missing — rebuild the extension (cmake --build "
            "<build-dir> with CAD_0_BUILD_PYTHON=ON) and restart "
            "before drawing on a sketch".format(", ".join(missing)))


def _kernel_entity_error(entity) -> str:
    """The kernel's per-entity class check (D5.5), via the bound
    module function — ONE opinion, called before every write."""
    import CAD_0
    return CAD_0.scene.sketch_entity_error(entity)


def _solve_status(name: str):
    """The solve status enum value by its own name (the register's
    vocabulary: solved / not_solvable / degenerate)."""
    import CAD_0
    return getattr(CAD_0.scene.SketchSolveStatus, name)


def _chains_value_identical(a, b) -> bool:
    """Two chains dumps value-identical (the m2's own discipline:
    FIELD-WISE, never raw bytes — every sketch payload struct carries
    tail padding the language leaves unspecified; the contract covers
    the VALUES the recipe serializes, and that is what is compared,
    field for field)."""
    if len(a) != len(b):
        return False
    for ca, cb in zip(a, b):
        if len(ca) != len(cb):
            return False
        for ea, eb in zip(ca, cb):
            if ea["kind"] != eb["kind"]:
                return False
            if ea["kind"] == "segment":
                if (ea["a"][0], ea["a"][1], ea["b"][0], ea["b"][1],
                        ea["interior_left"]) != \
                        (eb["a"][0], eb["a"][1], eb["b"][0], eb["b"][1],
                         eb["interior_left"]):
                    return False
            elif ea["kind"] == "circle":
                if (ea["center"][0], ea["center"][1], ea["radius"],
                        ea["hole"]) != \
                        (eb["center"][0], eb["center"][1], eb["radius"],
                         eb["hole"]):
                    return False
            else:
                if (ea["center"][0], ea["center"][1], ea["radius"],
                        ea["start_angle"], ea["sweep"], ea["hole"]) != \
                        (eb["center"][0], eb["center"][1], eb["radius"],
                         eb["start_angle"], eb["sweep"], eb["hole"]):
                    return False
    return True


def make_entity(kind: str, params: dict):
    """The named-parameter table -> the kernel entity, via the bound
    factories (the single construction route — the canvas, the panel
    and the main window all build entities through here). a1 is
    folded into the sweep: the recipe stores (a0, sweep), the panel
    and the gesture speak a0/a1."""
    import CAD_0
    scene = CAD_0.scene
    if kind == "segment":
        return scene.sketch_segment(
            (params["x0"], params["y0"]),
            (params["x1"], params["y1"]),
            params.get("interior_left", True))
    if kind == "circle":
        return scene.sketch_circle(
            (params["cx"], params["cy"]), params["r"],
            params.get("hole", False))
    a0 = params["a0"]
    sweep = (params["a1"] - a0) % (2.0 * math.pi)
    return scene.sketch_arc(
        (params["cx"], params["cy"]), params["r"],
        params.get("hole", False), a0, sweep)


class SketchCanvas(QWidget):
    """A VIEW of one sketch node (D5.6): nothing more, with exactly
    the privileges of nothing more. Writes go through the shared
    command stack (the single history — the canvas keeps no private
    one); every completed gesture, released drag and text edit is ONE
    entry; an aborted anything is zero entries."""

    # (chain, index) of the selected entity, or None.
    entity_selected = Signal(object)
    # Emitted after every committed write (the recipe changed).
    sketch_edited = Signal()

    TOOLS = ("select", "segment", "circle", "arc", "rectangle", "split")

    def __init__(self, scene, command_stack, node_id: int,
                 parent: Optional[QWidget] = None) -> None:
        super().__init__(parent)
        self._scene = scene
        self._stack = command_stack
        self._node_id = node_id
        self.setMinimumSize(320, 240)
        self.setMouseTracking(True)

        # Transient view state (never document state).
        self._scale = 60.0            # pixels per world unit
        self._center = (0.0, 0.0)     # world point at the widget centre

        # Interaction state.
        self._tool = "select"
        self._grid_visible = True     # the reference grid, ON by default
                                      # (view state only, ADR-0056 — never
                                      # serialized, never a write)
        self._gesture = None          # the in-progress creation gesture
        self._selected: Optional[tuple] = None   # (chain, index)
        self._drag = None             # the in-progress handle drag
        self._status_message = ""     # the pinned rejection channel
        self._inference_message = ""  # the last gesture's inference words (ADR-0055)
        self._inline_editor: Optional[QLineEdit] = None
        self._pan = None              # middle-button pan anchor

        # The workbench (G4 m3): the solver session (None until the
        # main window attaches the node's own — the lazy one below is
        # the standalone canvas's), and the armed two-step constraint
        # pick's transient state (an abort clears it, zero entries).
        self._session = None
        self._armed = None

        self._fit_content()
        self._ensure_session()

    # --- public surface (the view's contract) ---------------------------

    def node_id(self) -> int:
        return self._node_id

    def set_tool(self, tool: str) -> None:
        if tool not in self.TOOLS:
            return
        self._abort_any_interaction()
        self._tool = tool
        self.update()

    # --- the reference grid (ADR-0056: view state, never a write) -------

    def grid_visible(self) -> bool:
        """The grid's visibility — view state only: toggling it pushes no
        command, writes nothing, marks nothing dirty."""
        return self._grid_visible

    def set_grid_visible(self, visible: bool) -> None:
        """The toolbar's toggle lands here (the shortcut with it): a
        repaint, and nothing else — the recipe, the document and the
        undo stack are all untouched."""
        if self._grid_visible == bool(visible):
            return
        self._grid_visible = bool(visible)
        self.update()

    def grid_step(self) -> float:
        """The adaptive step: the smallest {1, 2, 5} x 10^k whose pixel
        spacing clears the legibility floor — a pure function of the
        view's scale (the same zoom always the same step, ADR-0014's
        trivial case). World units, the grid's own world."""
        if not (self._scale > 0.0) or not math.isfinite(self._scale):
            return 1.0  # a degenerate view invents no step
        raw = GRID_MINOR_SPACING_MIN_PX / self._scale
        if not (raw > 0.0) or not math.isfinite(raw):
            return 1.0
        decade = 10.0 ** math.floor(math.log10(raw))
        for mantissa in (1.0, 2.0, 5.0):
            step = mantissa * decade
            if step * self._scale >= GRID_MINOR_SPACING_MIN_PX:
                return step
        return 10.0 * decade

    def tool(self) -> str:
        return self._tool

    @property
    def status_message(self) -> str:
        """The pinned rejection channel (D5.5): the message persists
        until the next gesture begins. Asserted by the D6 smoke."""
        return self._status_message

    def inference_message(self) -> str:
        """The last creation gesture's inference, in words (ADR-0055):
        every value snap, every authored coincidence, every proposal
        DECLINED with its reason — visible until the next gesture.
        Empty after a gesture that inferred nothing."""
        return self._inference_message

    # --- the workbench's solver surface (ADR-0040 D4, G4 m3) --------

    def set_session(self, session) -> None:
        """The main window attaches the NODE'S OWN session (it survives
        the view's close/reopen — the constraints are the editing
        session's state until m4 serializes them)."""
        self._session = session
        self.update()

    def session(self):
        return self._session

    def _ensure_session(self):
        if self._session is None and self._scene is not None:
            from .sketch_workbench import SketchSolverSession
            self._session = SketchSolverSession(self._scene,
                                                self._node_id)
        return self._session

    def bill_text(self) -> str:
        """LA BOLLETTA — the honest DoF counter as the bill's own text
        (the cache recomputed at the cold sites only; the reading at
        rest costs nothing). The interface never computes a number:
        it QUOTES the graph's."""
        session = self._ensure_session()
        return session.bill_text() if session is not None else ""

    def feedback_text(self) -> str:
        """THE CLASSES IN WORDS — the last solve/admission's answer,
        the register's own vocabulary (solved with the free count,
        sketch_not_solvable with the residual and the culprit,
        sketch_over_constrained with the culprit, sketch_degenerate
        with the kernel's own message)."""
        session = self._ensure_session()
        return session.feedback_text() if session is not None else ""

    def selected_entity(self):
        return self._selected

    def entity_aspects(self) -> dict:
        """Per-entity aspect class, the PURE function of the recipe
        state the D5.3 table pins (asserted by the D6 smoke):

          under_defined — the entity's chain is open (the amber dash
                          wins over the role color);
          outer_closed  — closed chain, outer role (#FFFFFF solid);
          hole_closed   — closed chain, hole role (#7E57C2 solid).

        Selection is a view state, layered separately (the selected
        entity also renders with its handles), not an aspect class.
        """
        aspects = {}
        chains = self._scene.sketch_chains(self._node_id)
        for ci, chain in enumerate(chains):
            closed = self._scene.sketch_chain_closed(self._node_id, ci)
            for ei, e in enumerate(chain):
                if not closed:
                    cls = "under_defined"
                elif e["kind"] != "segment" and e.get("hole"):
                    cls = "hole_closed"
                else:
                    cls = "outer_closed"
                aspects[(ci, ei)] = cls
        return aspects

    def open_chain_gaps(self) -> list:
        """(chain, midpoint_world, distance) for every open joint of
        every open chain — the distance-to-closure the canvas shows
        (D5's amendment: the extrude demands closure, the canvas
        shows the distance to it)."""
        gaps = []
        chains = self._scene.sketch_chains(self._node_id)
        for ci, chain in enumerate(chains):
            if self._scene.sketch_chain_closed(self._node_id, ci):
                continue
            if not chain:
                continue
            n = len(chain)
            for i in range(n):
                a = chain[i]
                b = chain[(i + 1) % n]
                ea, eb = entity_endpoints(a), entity_endpoints(b)
                if ea is None or eb is None:
                    continue
                dist = math.hypot(eb[0][0] - ea[1][0], eb[0][1] - ea[1][1])
                if dist > 1e-5:
                    mid = (0.5 * (ea[1][0] + eb[0][0]),
                           0.5 * (ea[1][1] + eb[0][1]))
                    gaps.append((ci, mid, dist))
        return gaps

    def dimension_labels(self) -> dict:
        """The visible dimension labels: the RADIUS (editable) and the
        measured LENGTH (read-only — writing it needs a hidden anchor
        choice, D5.2's rule). {label_text: (world_pos, value)}."""
        labels = {}
        chains = self._scene.sketch_chains(self._node_id)
        for ci, chain in enumerate(chains):
            for ei, e in enumerate(chain):
                if e["kind"] == "segment":
                    a, b = tuple(e["a"]), tuple(e["b"])
                    mid = (0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1]))
                    labels["length = {:.6g}".format(segment_length(e))] = \
                        (mid, segment_length(e))
                else:
                    mid = polar(tuple(e["center"]), e["radius"],
                                arc_mid_angle(e) if e["kind"] == "arc"
                                else 0.0)
                    labels["r = {:.6g}".format(e["radius"])] = (mid, e["radius"])
        return labels

    def handles_for(self, e: dict) -> list:
        """(name, world_pos, role) per the D5.2 pinned table:

          segment: endpoint0 (x0,y0) / endpoint1 (x1,y1)
          circle:  center (cx,cy) / radius_point (cx+r, cy)
          arc:     center / radius_point (mid-angle) /
                   endpoint_a0 / endpoint_a1
        """
        out = []
        if e["kind"] == "segment":
            out.append(("endpoint0", tuple(e["a"]), "point"))
            out.append(("endpoint1", tuple(e["b"]), "point"))
        elif e["kind"] == "circle":
            out.append(("center", tuple(e["center"]), "point"))
            out.append(("radius_point",
                        (e["center"][0] + e["radius"], e["center"][1]),
                        "radius"))
        else:
            out.append(("center", tuple(e["center"]), "point"))
            out.append(("radius_point",
                        polar(tuple(e["center"]), e["radius"],
                              arc_mid_angle(e)), "radius"))
            a0, a1 = e["start_angle"], e["start_angle"] + e["sweep"]
            out.append(("endpoint_a0",
                        polar(tuple(e["center"]), e["radius"], a0), "angle"))
            out.append(("endpoint_a1",
                        polar(tuple(e["center"]), e["radius"], a1), "angle"))
        return out

    # --- coordinate transform --------------------------------------------

    def screen_to_world(self, sx: float, sy: float):
        return ((sx - 0.5 * self.width()) / self._scale + self._center[0],
                -(sy - 0.5 * self.height()) / self._scale + self._center[1])

    def world_to_screen(self, wx: float, wy: float):
        return ((wx - self._center[0]) * self._scale + 0.5 * self.width(),
                -(wy - self._center[1]) * self._scale + 0.5 * self.height())

    def px(self, world: float) -> float:
        """World length -> screen pixels at the current zoom."""
        return world * self._scale

    def world(self, pixels: float) -> float:
        """Screen pixels -> world length at the current zoom."""
        return pixels / self._scale

    def _fit_content(self) -> None:
        """A reopened/opened sketch fits its content (D5.6); an empty
        one opens on the origin at the default scale."""
        chains = self._scene.sketch_chains(self._node_id) \
            if self._scene is not None else []
        xs, ys = [], []
        for chain in chains:
            for e in chain:
                if e["kind"] == "segment":
                    xs += [e["a"][0], e["b"][0]]
                    ys += [e["a"][1], e["b"][1]]
                else:
                    c, r = e["center"], e["radius"]
                    xs += [c[0] - r, c[0] + r]
                    ys += [c[1] - r, c[1] + r]
                    if e["kind"] == "arc":
                        for pt in entity_endpoints(e):
                            xs.append(pt[0])
                            ys.append(pt[1])
        if not xs:
            self._center, self._scale = (0.0, 0.0), 60.0
            return
        w, h = max(self.width(), 320), max(self.height(), 240)
        span_x = max(max(xs) - min(xs), 1e-3)
        span_y = max(max(ys) - min(ys), 1e-3)
        self._center = (0.5 * (min(xs) + max(xs)), 0.5 * (min(ys) + max(ys)))
        self._scale = max(24.0, min(0.8 * w / span_x, 0.8 * h / span_y))

    # --- the recipe read surface -----------------------------------------

    def _chains(self) -> list:
        return self._scene.sketch_chains(self._node_id)

    def _entity(self, chain: int, index: int) -> Optional[dict]:
        chains = self._chains()
        if 0 <= chain < len(chains) and 0 <= index < len(chains[chain]):
            return chains[chain][index]
        return None

    def _entity_at(self, world_pos):
        """Nearest entity within the selection threshold, the exact
        per-entity formulas (D5.2). Returns (chain, index, dist)."""
        best = None
        for ci, chain in enumerate(self._chains()):
            for ei, e in enumerate(chain):
                d = entity_curve_distance(e, world_pos)
                if d <= self.world(SELECT_THRESHOLD_PX) and \
                        (best is None or d < best[2]):
                    best = (ci, ei, d)
        return best

    # --- the glyph's candidates (D5.4's glyph, ADR-0055's inference) ----
    #
    # The glyph previews WHAT THE INFERENCE WILL SNAP TO: the kernel's
    # notable points within the kernel's radius (a chain's joint may
    # carry several endpoints on one spot — the nearest entity's first,
    # the enumeration's fixed order), and the H/V VALUE the segment
    # would take within the kernel's angular band. The completing
    # event runs the inference itself (infer_gesture — the truth);
    # this is its cheap preview, never a second inference.

    def _kernel_notables(self):
        import CAD_0
        from .sketch_workbench import native_chains
        scene = CAD_0.scene
        chains = native_chains(self._scene, self._node_id)
        return scene, chains, scene.notable_points(chains)

    def _candidates_for_point(self, cursor_world, anchor_world,
                              kinds=("snap", "horizontal", "vertical")):
        """The glyph's candidate set for a completing point, nearest
        first. The anchor is the gesture's fixed point (None when the
        completion writes no point direction — the arc's final click:
        only the point snap applies there).
        Returns [(kind, screen_dist, value, text, structural_chain)].
        """
        out = []
        scene, chains, notables = self._kernel_notables()
        snap = scene.snap_point(notables, cursor_world[0], cursor_world[1],
                                self.world(1.0), scene.kSnapPointPx)
        if "snap" in kinds and snap.snapped:
            out.append(("snap", snap.distance_px,
                        (snap.target.x, snap.target.y),
                        scene.notable_label(chains, snap.target),
                        snap.target.entity.chain))
        if anchor_world is not None and \
                "horizontal" in kinds and "vertical" in kinds:
            bands = scene.SnapBands()
            band = bands.hv_angle_rad
            dx = cursor_world[0] - anchor_world[0]
            dy = cursor_world[1] - anchor_world[1]
            if not snap.snapped and 0.0 < band < math.pi / 4.0:
                tan_band = math.tan(band)
                if dx != 0.0 and dy != 0.0 and \
                        abs(dy) <= abs(dx) * tan_band:
                    out.append(("horizontal",
                                self.px(abs(dy)),
                                (cursor_world[0], anchor_world[1]),
                                "y = {:.6g}".format(anchor_world[1]), None))
                elif dy != 0.0 and dx != 0.0 and \
                        abs(dx) <= abs(dy) * tan_band:
                    out.append(("vertical", self.px(abs(dx)),
                                (anchor_world[0], cursor_world[1]),
                                "x = {:.6g}".format(anchor_world[0]), None))
        out.sort(key=lambda c: c[1])
        return out

    def _active_suggestion(self):
        """The glyph's candidate (the nearest within the kernel's
        radius/band), or None. Computed live during the gesture for
        rendering; the completing release/click runs the inference
        itself (ADR-0055) — this is the preview of its snap."""
        g = self._gesture
        if g is None:
            return None
        if g["kind"] == "segment":
            return self._candidates_for_point(g["cursor"], g["a"])
        if g["kind"] == "arc" and g["phase"] == "sweep":
            return self._candidates_for_point(
                g["cursor"], None, kinds=("snap",))
        return None

    # --- the rejection channel (D5.5) ------------------------------------

    def _reject(self, message: str) -> None:
        """A visible refusal: the message names the refused value, in
        the pinned channel, persisting until the next gesture."""
        self._status_message = message
        self._inference_message = ""
        self._gesture = None
        self._drag = None
        self.update()

    # --- event handlers ---------------------------------------------------

    def mousePressEvent(self, event) -> None:
        pos = event.position()
        if event.button() == Qt.RightButton:
            # Right-click aborts the interaction: no entity, no write,
            # no undo entry (D5.1). Not a context menu (D5.4).
            self._abort_any_interaction()
            return
        if event.button() == Qt.MiddleButton:
            self._pan = (pos.x(), pos.y(), self._center)
            return
        if event.button() != Qt.LeftButton:
            return
        world = self.screen_to_world(pos.x(), pos.y())

        # The armed constraint pick comes FIRST (the two-step gesture
        # owns the press while armed — D4's selection-driven menu's
        # arming half): a transient pick, no write until the second
        # click completes the operands.
        if self._armed is not None:
            self._armed_pick(world)
            return

        # A running inline editor commits on focus-out/return; a new
        # press cancels it (an aborted edit writes nothing).
        self._cancel_inline_editor()

        if self._tool in ("segment", "circle", "arc", "rectangle") and \
                self._gesture is None and self._drag is None:
            self._status_message = ""  # a new gesture clears the channel
            self._inference_message = ""
            if self._tool == "arc":
                self._gesture = {"kind": "arc", "phase": "radius",
                                 "center": world, "cursor": world}
            else:
                self._gesture = {"kind": self._tool, "a": world,
                                 "cursor": world}
            self.update()
            return

        # The arc's second phase: the click fixes a1.
        if self._tool == "arc" and self._gesture is not None and \
                self._gesture["kind"] == "arc" and \
                self._gesture["phase"] == "sweep":
            self._complete(self._complete_arc, world, event.modifiers())
            return

        # Select tool: press on a handle starts the drag (D5.2).
        if self._selected is not None:
            e = self._entity(*self._selected)
            if e is not None:
                for name, hw, role in self.handles_for(e):
                    hs = self.world_to_screen(*hw)
                    if math.hypot(hs[0] - pos.x(), hs[1] - pos.y()) <= 6.0:
                        self._status_message = ""
                        self._drag = {"handle": name, "role": role,
                                      "entity": self._selected,
                                      "start": world, "cursor": world}
                        self.update()
                        return
        # Press on an entity selects it (the release without a drag).
        hit = self._entity_at(world)
        if hit is not None:
            self._select((hit[0], hit[1]))
        else:
            self._select(None)
        self.update()

    def mouseMoveEvent(self, event) -> None:
        pos = event.position()
        if self._pan is not None:
            dx = pos.x() - self._pan[0]
            dy = pos.y() - self._pan[1]
            self._center = (self._pan[2][0] - self.world(dx),
                            self._pan[2][1] + self.world(dy))
            self.update()
            return
        world = self.screen_to_world(pos.x(), pos.y())
        if self._gesture is not None:
            self._gesture["cursor"] = world
            self.update()
            return
        if self._drag is not None:
            self._drag["cursor"] = world
            self.update()
            return
        self.update()  # hover: the glyph follows the cursor

    def mouseReleaseEvent(self, event) -> None:
        if event.button() == Qt.MiddleButton:
            self._pan = None
            return
        if event.button() != Qt.LeftButton:
            return
        pos = event.position()
        world = self.screen_to_world(pos.x(), pos.y())
        if self._tool == "split":
            # THE SPLIT GESTURE (SK2-m1): one click on an entity - the
            # release is the whole gesture (the press only selected).
            self._complete(self._complete_split, world)
            return
        if self._gesture is not None:
            if self._gesture["kind"] == "segment":
                self._complete(self._complete_segment, world,
                               event.modifiers())
            elif self._gesture["kind"] == "circle":
                self._complete(self._complete_circle, world)
            elif self._gesture["kind"] == "rectangle":
                self._complete(self._complete_rectangle, world)
            elif self._gesture["kind"] == "arc" and \
                    self._gesture["phase"] == "radius":
                self._finish_arc_radius(world)
            return
        if self._drag is not None:
            self._commit_drag(world)
            return
        # A bare click on the select tool already selected/deselected
        # at press time; nothing to do at release.

    def keyPressEvent(self, event) -> None:
        if event.key() == Qt.Key_Escape:
            # ESC aborts the interaction: parameters untouched, zero
            # undo entries (D5.1/D5.2). An abort is not an undo.
            self._abort_any_interaction()
            return
        super().keyPressEvent(event)

    def wheelEvent(self, event) -> None:
        # Transient zoom at the cursor (never document state).
        pos = event.position()
        before = self.screen_to_world(pos.x(), pos.y())
        factor = 1.25 if event.angleDelta().y() > 0 else 0.8
        self._scale = max(2.0, min(4000.0, self._scale * factor))
        after = self.screen_to_world(pos.x(), pos.y())
        self._center = (self._center[0] + before[0] - after[0],
                        self._center[1] + before[1] - after[1])
        self.update()

    def mouseDoubleClickEvent(self, event) -> None:
        """Double-click on a dimension = the text edit of the value
        (D5.2): an inline editor on an endpoint handle (the point's
        coordinates) or on the radius label (r). The measured LENGTH
        is read-only — its edit needs a hidden anchor choice."""
        if event.button() != Qt.LeftButton or self._selected is None:
            return
        pos = event.position()
        e = self._entity(*self._selected)
        if e is None:
            return
        # Handles first: the endpoint editor ("x, y").
        for name, hw, role in self.handles_for(e):
            if role != "point":
                continue
            hs = self.world_to_screen(*hw)
            if math.hypot(hs[0] - pos.x(), hs[1] - pos.y()) <= 8.0:
                params = params_from_entity(e)
                if name == "endpoint0":
                    initial = "{:.6g}, {:.6g}".format(params["x0"],
                                                      params["y0"])
                else:
                    initial = "{:.6g}, {:.6g}".format(params["x1"],
                                                      params["y1"])
                self._open_inline_editor(
                    QPoint(int(hs[0]) + 8, int(hs[1]) - 8), initial,
                    "point", name)
                return
        # Then the dimension labels: the radius is editable.
        for text, (wpos, value) in self.dimension_labels().items():
            if not text.startswith("r ="):
                continue
            ls = self.world_to_screen(*wpos)
            if math.hypot(ls[0] - pos.x(), ls[1] - pos.y()) <= 14.0:
                self._open_inline_editor(
                    QPoint(int(ls[0]) + 8, int(ls[1]) - 8),
                    "{:.6g}".format(value), "radius", None)
                return
        # The length label: read-only, said visibly.
        for text, (wpos, _value) in self.dimension_labels().items():
            if not text.startswith("length ="):
                continue
            ls = self.world_to_screen(*wpos)
            if math.hypot(ls[0] - pos.x(), ls[1] - pos.y()) <= 14.0:
                self._status_message = (
                    "length is a measured, read-only dimension: writing "
                    "it needs a hidden anchor choice (D5.2)")
                self.update()
                return

    # --- gesture completion (creation, D5.1; the inference, ADR-0055) ---
    #
    # Every creation gesture runs THE KERNEL'S INFERENCE — the pure
    # function of sketch_inference.hpp: the typed points become the
    # entities (snapped to the notable points within the pixel radius,
    # the segment's free end squared to the axis within the angular
    # band), the chain they join, the ADMITTED coincidences (pre-admitted
    # at the gesture: a redundant one never enters the recipe), the
    # declined proposals with their reasons and the words. The canvas
    # converts (the pointer -> the typed gesture) and applies (ONE
    # command); it never contains the inference. SHIFT at the completing
    # event SUPPRESSES the snaps: the pointer's raw values, no constraint
    # (D5.4's SHIFT-accept inverted — the snap is the default now).

    def _complete(self, run, *args) -> None:
        """THE GESTURE'S OWN REFUSAL FLOOR (the click-test defect): a
        completing handler that dies mid-flight — a kernel surface the
        loaded extension predates, any failure in the inference or the
        write — is a REFUSAL BY NAME on the pinned channel, never an
        exception swallowed by the Qt event dispatch (the silent death
        that left the preview following the cursor with nothing written).
        The message names the cause and the remedy; the recipe is
        untouched; the gesture ENDS."""
        try:
            run(*args)
        except Exception as exc:  # noqa: BLE001 — the channel's own floor
            self._reject(self._completion_refusal_words(exc))

    @staticmethod
    def _completion_refusal_words(exc) -> str:
        """The refusal's words: the kernel's own message for the
        binding's refusal carriers (the scene's doors speak as
        RuntimeError, the class refusals as ValueError — their text is
        already the house's NAMED error, the exception's class name is
        not: the click-test read "RuntimeError" where the split's own
        refusal stood); any OTHER exception is an internal error and
        keeps its type's name. The stale-build diagnosis when the
        kernel surface is missing (the launcher's rsync route: the
        pure-Python UI newer than the compiled extension it runs on),
        the remedy with it."""
        import CAD_0
        if isinstance(exc, (RuntimeError, ValueError)):
            text = str(exc)
        else:
            text = "{}: {}".format(type(exc).__name__, exc)
        if isinstance(exc, AttributeError):
            scene = CAD_0.scene
            missing = [name for name
                       in ("SketchGesture", "infer_gesture", "SnapBands",
                           "notable_points", "notable_label", "snap_point",
                           "kSnapPointPx")
                       if not hasattr(scene, name)]
            if missing:
                text = ("the loaded _CAD_0 extension predates the "
                        "kernel's inference surface ({} missing) — the "
                        "pure-Python UI is newer than the compiled build "
                        "it runs on. Remedy: rebuild the extension "
                        "(cmake --build <build-dir> with "
                        "CAD_0_BUILD_PYTHON=ON) and restart the app"
                        .format(", ".join(missing)))
        return ("gesture refused: " + text +
                " — nothing was written; the sketch is untouched")

    def _infer(self, kind: str, a, b, c=None, snaps_enabled=True):
        """The kernel's inference on the recipe as it stands: the typed
        gesture -> the entities, the chain, the admitted constraints,
        the declined proposals, the notes (or a refusal)."""
        import CAD_0
        from .sketch_workbench import native_chains
        scene = CAD_0.scene
        g = scene.SketchGesture()
        g.kind = kind
        g.ax, g.ay = float(a[0]), float(a[1])
        g.bx, g.by = float(b[0]), float(b[1])
        if c is not None:
            g.cx, g.cy = float(c[0]), float(c[1])
        session = self._ensure_session()
        return scene.infer_gesture(
            native_chains(self._scene, self._node_id),
            session.constraints(), g, self.world(1.0), scene.SnapBands(),
            snaps_enabled)

    @staticmethod
    def _inference_words(inf) -> str:
        """The inference in words: the notes (what moved where, what was
        authored), then every DECLINED proposal with its reason —
        nothing inferred is silent (ADR-0055)."""
        words = list(inf.notes)
        for proposal in inf.declined:
            words.append("{}: {}".format(proposal.what, proposal.reason))
        return "; ".join(words)

    def _complete_segment(self, world, modifiers) -> None:
        g = self._gesture
        a = g["a"]
        # The gesture threshold (2 px): a degenerate release refuses.
        if self.px(math.hypot(world[0] - a[0], world[1] - a[1])) < \
                GESTURE_THRESHOLD_PX:
            self._reject("segment refused: the release is within the "
                         "2 px gesture threshold of the press "
                         "(degenerate segment)")
            return
        snaps = not (modifiers & Qt.ShiftModifier)
        inf = self._infer("segment", a, world, snaps_enabled=snaps)
        if inf.refusal:
            self._reject(inf.refusal)
            return
        self._apply_inference(inf, "Sketch entity")

    def _complete_circle(self, world) -> None:
        g = self._gesture
        c = g["a"]
        r = math.hypot(world[0] - c[0], world[1] - c[1])
        if self.px(r) < GESTURE_THRESHOLD_PX:
            self._reject("circle refused: r = {:.6g} is within the 2 px "
                         "gesture threshold of the centre (r ~ 0)"
                         .format(r))
            return
        inf = self._infer("circle", c, world)
        if inf.refusal:
            self._reject(inf.refusal)
            return
        # New circles are OUTER by a declared, visible default (D5.1);
        # auto-classification by containment is the forbidden silent
        # write.
        self._apply_inference(inf, "Sketch entity")

    def _finish_arc_radius(self, world) -> None:
        g = self._gesture
        c = g["center"]
        r = math.hypot(world[0] - c[0], world[1] - c[1])
        if self.px(r) < GESTURE_THRESHOLD_PX:
            self._reject("arc refused: r = {:.6g} is within the 2 px "
                         "gesture threshold of the centre (r ~ 0)"
                         .format(r))
            return
        a0 = math.atan2(world[1] - c[1], world[0] - c[0])
        g["phase"] = "sweep"
        g["radius"] = r
        g["a0"] = a0
        g["rim"] = tuple(world)   # the raw phase-1 point (the inference's start)
        g["cursor"] = tuple(world)
        self.update()

    def _complete_arc(self, world, modifiers) -> None:
        g = self._gesture
        c = g["center"]
        snaps = not (modifiers & Qt.ShiftModifier)
        inf = self._infer("arc", c, g["rim"], world, snaps_enabled=snaps)
        if inf.refusal:
            self._reject(inf.refusal)
            return
        # Degenerate sweep (the 2 px gesture threshold, on the values
        # the inference wrote): a1 at a0 refuses.
        arc = inf.entities[0]
        cx, cy = arc.center
        start_pt = polar((cx, cy), arc.radius, arc.arc_start_angle)
        end_pt = polar((cx, cy), arc.radius,
                       arc.arc_start_angle + arc.arc_sweep)
        if math.hypot(end_pt[0] - start_pt[0],
                      end_pt[1] - start_pt[1]) < self.world(GESTURE_THRESHOLD_PX):
            self._reject("arc refused: the sweep is degenerate (a1 within "
                         "the 2 px gesture threshold of a0, or at >= 2*pi "
                         "minus that)")
            return
        self._apply_inference(inf, "Sketch entity")

    def _make_entity(self, kind: str, params: dict):
        return make_entity(kind, params)

    # --- the workbench's acts (ADR-0040 D4, G4 m3) -----------------------
    #
    # Every act below is ONE command on the shared stack: the execute
    # writes (through the same scene routes every other write uses),
    # the undo restores what the act moved — and when the act runs
    # the solve, the undo restores the WHOLE pre-act recipe (the
    # solve may move several entities, the golden 8's own lesson)
    # plus the constraint list; the redo re-executes from the
    # restored state, deterministically, bit-identically.

    def _constraint_command(self, factory, description: str) -> None:
        """The one-constraint act: the pre-admission on the current
        model (the honest record first — a refused candidate never
        enters the list), then the command whose execute admits for
        real (the same state, the same verdict) and whose undo
        removes what landed. The arming ends HERE either way: a
        completed constraint or a refusal both answer the gesture —
        the armed pick never outlives its own answer."""
        session = self._ensure_session()
        self._armed = None
        self._gesture = None
        candidate = factory()
        record = session.model().add_constraint(candidate)
        if not record.admitted:
            # sketch_over_constrained, at the admission: the record's
            # message IS the words (the class, the culprit, the bill,
            # the remedy — VERBATIM, never a paraphrase).
            session.report_refusal(record)
            self.update()
            return
        state = {"landed": False}

        def execute():
            rec = session.admit(candidate)
            state["landed"] = rec.admitted
            self._after_write()

        def undo():
            if state["landed"]:
                session.remove_at(session.constraint_count() - 1)
            self._after_write()

        if self._stack is not None:
            self._stack.push(execute, undo, description)
        else:
            execute()

    def arm_constraint(self, kind: str) -> None:
        """The selection-driven menu's arming half: the two-step pick
        for the pair constraints (coincidence/distance pick ENDPOINTS,
        parallel/perpendicular pick SEGMENTS, tangent picks a segment
        then a circle). The state is transient — ESC, right-click or
        a tool switch aborts it with zero entries (D5.1's rule)."""
        if kind not in ("coincidence", "parallel", "perpendicular",
                        "tangent", "distance"):
            return
        self._abort_any_interaction()
        self._tool = "select"
        self._armed = {"kind": kind, "first": None}
        self._status_message = ""
        self.update()

    def _armed_hint(self, message: str) -> None:
        self._status_message = message
        self.update()

    def _armed_pick(self, world) -> None:
        """One click of the armed pick: the first stores the operand,
        the second lands the constraint (ONE undo entry). A missed
        click repeats the hint — the arming persists, nothing
        written."""
        armed = self._armed
        kind = armed["kind"]
        session = self._ensure_session()
        import CAD_0
        scene = CAD_0.scene

        if kind in ("coincidence", "distance"):
            first_identity = None
            if armed["first"] is not None:
                f = armed["first"]
                first_identity = (f[0], f[1], f[2])
            pick = self._endpoint_ref_at(world, exclude=first_identity)
            if pick is None:
                self._armed_hint(
                    "{}: no endpoint within reach — click nearer an "
                    "endpoint (or ESC aborts)".format(kind))
                return
            chain, index, is_end, point = pick
            if armed["first"] is None:
                armed["first"] = pick
                self._armed_hint(
                    "{}: first endpoint at ({:.6g}, {:.6g}) — click "
                    "the second".format(kind, point[0], point[1]))
                self.update()
                return
            f_chain, f_index, f_end, f_point = armed["first"]
            if kind == "coincidence":
                self._constraint_command(
                    lambda: scene.constraint_coincidence(
                        scene.SketchPointRef(
                            scene.SketchEntityRef(f_chain, f_index), f_end),
                        scene.SketchPointRef(
                            scene.SketchEntityRef(chain, index), is_end)),
                    "Constraint coincidence")
            else:
                # The distance lands at the CURRENT measure (the same
                # rule the pin practices: the value the gesture writes
                # is the one the geometry has, visible; the edit
                # follows through the row).
                value = math.hypot(point[0] - f_point[0],
                                   point[1] - f_point[1])
                if value <= 0.0:
                    self._armed_hint(
                        "distance: the two endpoints coincide — |PQ| = 0 "
                        "is the coincidence's question (the right tool "
                        "for v = 0); the arming persists")
                    return
                self._constraint_command(
                    lambda: scene.constraint_distance(
                        scene.SketchPointRef(
                            scene.SketchEntityRef(f_chain, f_index), f_end),
                        scene.SketchPointRef(
                            scene.SketchEntityRef(chain, index), is_end),
                        value),
                    "Constraint distance")
            return

        # parallel / perpendicular / tangent: ENTITY picks (the 10 px
        # exact-formula rule, D5.2's own).
        hit = self._entity_at(world)
        if hit is None:
            self._armed_hint(
                "{}: no entity within the pick threshold — click "
                "nearer one (or ESC aborts)".format(kind))
            return
        chain, index, _dist = hit
        entity = self._entity(chain, index)
        if entity is None:
            return
        if kind == "tangent":
            if armed["first"] is None:
                if entity["kind"] != "segment":
                    self._armed_hint(
                        "tangent: the FIRST operand must be a segment "
                        "— click a segment (or ESC aborts)")
                    return
                armed["first"] = (chain, index)
                self._armed_hint(
                    "tangent: segment s{} — click the circle".format(
                        index))
                self.update()
                return
            f_chain, f_index = armed["first"]
            first = self._entity(f_chain, f_index)
            if first is None or first["kind"] != "segment":
                self._armed_hint(
                    "tangent: the first operand is no longer a "
                    "segment — restart the arming")
                self._armed = None
                return
            if entity["kind"] != "circle":
                self._armed_hint(
                    "tangent: the SECOND operand must be a circle "
                    "(v1's table: linea x cerchio) — click a circle")
                return
            chains = session.native_chains_now()
            bit = scene.derive_tangent_case_bit(
                chains, scene.SketchEntityRef(f_chain, f_index),
                scene.SketchEntityRef(chain, index))
            self._constraint_command(
                lambda: scene.constraint_tangent(
                    scene.SketchEntityRef(f_chain, f_index),
                    scene.SketchEntityRef(chain, index), bit),
                "Constraint tangent")
            return

        if entity["kind"] != "segment":
            self._armed_hint(
                "{}: the operands must be SEGMENTS — click a "
                "segment (or ESC aborts)".format(kind))
            return
        if armed["first"] is None:
            armed["first"] = (chain, index)
            self._armed_hint(
                "{}: segment s{} — click the second segment".format(
                    kind, index))
            self.update()
            return
        f_chain, f_index = armed["first"]
        factory = (scene.constraint_parallel if kind == "parallel"
                   else scene.constraint_perpendicular)
        self._constraint_command(
            lambda: factory(scene.SketchEntityRef(f_chain, f_index),
                            scene.SketchEntityRef(chain, index)),
            "Constraint " + kind)

    def _snap_radius_px(self) -> float:
        import CAD_0
        return float(CAD_0.scene.kSnapPointPx)

    def _endpoint_ref_at(self, world, exclude=None):
        """The nearest endpoint within the kernel's snap radius
        (CAD_0.scene.kSnapPointPx — the same reach the gesture's
        inference practices, ADR-0055): (chain, index, is_end, point).

        THE AMBIGUITY AT A SHARED POINT, answered honestly: at a
        chain's joint several endpoints sit at the SAME coordinates
        (the neighbours' copies) — a second click on the point the
        first pick already took means the OTHER endpoint there (the
        coincidence's own question), so the identical pick is passed
        over for the next candidate within reach. Deterministic: the
        candidates sort by (distance, authored order)."""
        candidates = []
        for ci, ei, is_end, pt in self._all_endpoint_refs():
            d_px = self.px(math.hypot(world[0] - pt[0],
                                      world[1] - pt[1]))
            if d_px <= self._snap_radius_px():
                candidates.append((d_px, len(candidates),
                                   ci, ei, is_end, pt))
        if not candidates:
            return None
        candidates.sort(key=lambda c: (c[0], c[1]))
        if exclude is not None:
            for c in candidates:
                identity = (c[2], c[3], c[4])
                if identity != exclude:
                    return (c[2], c[3], c[4], c[5])
        c = candidates[0]
        return (c[2], c[3], c[4], c[5])

    def _all_endpoint_refs(self):
        """(chain, index, is_end, point) for every endpoint — the
        armed coincidence/distance pick's material."""
        out = []
        for ci, chain in enumerate(self._chains()):
            for ei, e in enumerate(chain):
                ends = entity_endpoints(e)
                if ends is None:
                    continue
                out.append((ci, ei, False, ends[0]))
                out.append((ci, ei, True, ends[1]))
        return out

    def add_length_on_selected(self) -> None:
        """The length dimension on the SELECTED segment, at the
        CURRENT measure (the pin's own rule: the value the gesture
        writes is the one the geometry has — the values visible,
        D5.1)."""
        if self._selected is None:
            return
        chain, index = self._selected
        e = self._entity(chain, index)
        if e is None or e["kind"] != "segment":
            return
        value = segment_length(e)
        import CAD_0
        scene = CAD_0.scene
        self._constraint_command(
            lambda: scene.constraint_length(
                scene.SketchEntityRef(chain, index), value),
            "Constraint length")

    def add_radius_on_selected(self) -> None:
        """The radius dimension on the SELECTED circle/arc, at the
        current radius."""
        if self._selected is None:
            return
        chain, index = self._selected
        e = self._entity(chain, index)
        if e is None or e["kind"] not in ("circle", "arc"):
            return
        value = float(e["radius"])
        import CAD_0
        scene = CAD_0.scene
        self._constraint_command(
            lambda: scene.constraint_radius(
                scene.SketchEntityRef(chain, index), value),
            "Constraint radius")

    def pin_field(self, field_name: str) -> None:
        """IL PIN (D4, the DIMENSION family's fourth form): the atom
        x_i = v on the SELECTED entity's named field — the value the
        parameter has AT THE MOMENT OF THE GESTURE (never a rounded
        copy), one linear equation, differentiable everywhere, any v.
        The queued families (symmetry, axes, equations) do NOT land
        here: this gesture and nothing else is the under-constrained's
        road to FULL."""
        if self._selected is None:
            return
        chain, index = self._selected
        e = self._entity(chain, index)
        if e is None:
            return
        from .sketch_workbench import field_value
        import CAD_0
        scene = CAD_0.scene
        try:
            value = field_value(e, field_name)
        except KeyError:
            return
        field_index = self._field_index(chain, index, field_name)
        if field_index is None:
            return
        self._constraint_command(
            lambda: scene.constraint_pin(
                scene.SketchParamRef(
                    scene.SketchEntityRef(chain, index), field_index),
                value),
            "Pin " + field_name)

    def _field_index(self, chain: int, index: int, field_name: str):
        """The field's position in the recipe's own serialization
        order (the kernel's sketch_field_names — the list's index IS
        the pin's field index; the names are the kernel's, never a
        UI-side table)."""
        session = self._ensure_session()
        import CAD_0
        scene = CAD_0.scene
        names = scene.sketch_field_names(
            session.native_chains_now(),
            scene.SketchEntityRef(chain, index))
        names = [str(n) for n in names]
        if field_name not in names:
            return None
        return names.index(field_name)

    def pin_field_names(self):
        """The SELECTED entity's pinnable fields, the kernel's own
        names (the Pin menu's items — the selection-driven surface)."""
        if self._selected is None:
            return []
        chain, index = self._selected
        if self._entity(chain, index) is None:
            return []
        session = self._ensure_session()
        import CAD_0
        scene = CAD_0.scene
        return [str(n) for n in scene.sketch_field_names(
            session.native_chains_now(),
            scene.SketchEntityRef(chain, index))]

    def remove_last_constraint(self) -> None:
        """D3.3's remove, wired to the last authored constraint (the
        remedy the admissions name: 'remove it, or remove what it
        duplicates'). ONE undo entry; the counter refreshes — the
        cold site."""
        session = self._ensure_session()
        if session.constraint_count() == 0:
            return
        state = {}

        def execute():
            state["index"] = session.constraint_count() - 1
            state["constraint"] = session.constraint_at(state["index"])
            session.remove_at(state["index"])
            self._after_write()

        def undo():
            if state.get("constraint") is not None:
                session.reinsert(state["index"], state["constraint"])
            self._after_write()

        if self._stack is not None:
            self._stack.push(execute, undo, "Remove last constraint")
        else:
            execute()

    def revalue_constraint(self, index: int, value: float) -> None:
        """The dimension edit through the solve (the golden 8's own
        act, now a gesture): the re-value, the solve, the store-back
        — ONE undo entry whose restore is the WHOLE pre-act recipe
        plus the constraint list; the DAG pass re-materializes the
        dependents (the established propagation, now through the
        solve). The factory's value rule refuses an illegal value
        with the kernel's own remedy — the previous value stands."""
        session = self._ensure_session()
        constraint = session.constraint_at(index)
        if constraint is None:
            return
        try:
            self._solver_edit_command(
                lambda: session.revalue_at(index, value),
                "Revalue constraint {}".format(index))
        except (ValueError, RuntimeError) as exc:
            self._reject("revalue refused: {} — the previous value "
                         "stands".format(exc))
            return

    def solve_now(self) -> None:
        """IL SOLVE as an explicit act: the model's own answer, the
        classes in words; the store-back ONLY on solved (the two
        honest failures leave the recipe untouched — D2.2). An act
        that would change nothing pushes no command (nothing to
        undo)."""
        session = self._ensure_session()
        model, result, refused = session.solve()
        if refused or result.status != _solve_status("solved"):
            # The words carry the answer; the recipe stands.
            self.update()
            return
        before = self._chains()
        after = model.chains_dump()
        if _chains_value_identical(before, after):
            self.update()
            return
        self._solver_edit_command(lambda: None, "Solve constraints")

    def _recipe_snapshot(self):
        """The WHOLE recipe as kernel entities — the undo's restore
        material for every act that runs the solve (the solve may
        move several entities: the one undo entry captures the whole
        pre-act state, the golden 8's own discipline)."""
        from .sketch_workbench import entities_from_dicts
        return [entities_from_dicts(chain) for chain in self._chains()]

    def _restore_recipe(self, snapshot) -> None:
        for ci, chain_entities in enumerate(snapshot):
            for ei, e in enumerate(chain_entities):
                self._scene.sketch_set_entity(self._node_id, ci, ei, e)

    def _solver_edit_command(self, mutate, description: str) -> None:
        """The ONE-command discipline for every act that runs the
        solve (the entity edit, the re-value, the explicit solve):
        execute = mutate + solve + store-back; undo = restore the
        whole snapshot (the recipe AND the constraint list); redo
        re-executes from the restored state — deterministic,
        bit-identical (ADR-0014 on the solve). On the honest
        failures the recipe keeps the mutation (the user's authored
        act stands) and the words carry the class."""
        session = self._ensure_session()
        snap_entities = self._recipe_snapshot()
        snap_constraints = session.constraints()
        solved_flag = _solve_status("solved")

        def execute():
            mutate()
            model, result, refused = session.solve()
            if not refused and result.status == solved_flag:
                session.store_solved(model)
            self._after_write()

        def undo():
            self._restore_recipe(snap_entities)
            session.restore(snap_constraints)
            self._after_write()

        if self._stack is not None:
            self._stack.push(execute, undo, description)
        else:
            execute()

    # --- IL MACRO RETTANGOLO (D1's composition, the gesture) ---------

    def _complete_rectangle(self, world) -> None:
        """Press, drag, release at the opposite corner: 4 entities +
        13 constraints in ONE act (D1's own table: 4 coincidences +
        2 parallels + 1 perpendicular + 2 lengths at the gesture's
        values — the values visible, D5.1's rule), ONE undo entry,
        the bill reading 16 - 13 = 3 right after the gesture. The
        rectangle is NOT a fourth entity kind: it is four segments
        and four right angles, the composition. The two corners run
        the kernel's inference (ADR-0055): a corner on an existing
        endpoint adds its coincidence — admitted at the gesture, or
        declined and named; the macro's thirteen refuse the whole act
        or land together (the atomicity guard, unchanged)."""
        g = self._gesture
        a = g["a"]
        w = world[0] - a[0]
        h = world[1] - a[1]
        # The degenerate release: either side within the 2 px
        # threshold refuses (a rectangle with a zero side is a
        # segment, not a composition).
        if self.px(abs(w)) < GESTURE_THRESHOLD_PX or \
                self.px(abs(h)) < GESTURE_THRESHOLD_PX:
            self._reject("rectangle refused: the width {:.6g} or the "
                         "height {:.6g} is within the 2 px gesture "
                         "threshold (a degenerate side)".format(w, h))
            return
        inf = self._infer("rectangle", a, world)
        if inf.refusal:
            self._reject(inf.refusal)
            return
        self._apply_inference(inf, "Rectangle macro")

    # --- IL TAGLIO (SK2-m1, ADR-0057: the split + the root map) ------

    def _complete_split(self, world) -> None:
        """THE SPLIT GESTURE: one click on a chain entity divides it at
        the projected point — TWO consecutive segments, the chain's own
        validation never relaxed. The command carries the WHOLE act:
        the split (the kernel's own surface computes the halves, the
        bands, the emitted ROOT MAP — the identity entries for the
        roots before, the shifts for the roots after, the divided root
        deliberately uncovered), the rebuild that consumes the map
        (the downstream recipes' references resolve in the four
        classes: RENAMED follows and re-runs, AMBIGUOUS refuses with
        every candidate named), the constraint operands' shift. ONE
        undo entry restores the entities, the constraints and the
        downstream reference strings together; the redo re-executes
        the same split — deterministic, id-stable. Every refusal is
        NAMED on the pinned channel (the kernel's own words: the
        class, the band, the constraint that owns the divided whole)."""
        hit = self._entity_at(world)
        if hit is None:
            self._reject(
                "split refused: no entity within the pick radius of "
                "({:.6g}, {:.6g}) - the tool picks an entity's own "
                "curve. Remedy: click on the entity to "
                "divide.".format(world[0], world[1]))
            return
        chain, index = hit[0], hit[1]
        scene = self._scene
        node_id = self._node_id
        # THE UNDO MATERIAL, captured before anything moves: the whole
        # recipe, the authored constraint list (its operands shift with
        # the map), and every feature kind's reference strings (the
        # rebuild inside the command may rename them).
        snap_entities = self._recipe_snapshot()
        session = self._ensure_session()
        snap_constraints = session.constraints() if session else []
        snap_refs = _feature_reference_snapshot(scene)

        def execute():
            # The kernel's own surface: the halves, the bands, the map's
            # emission (declared to the scene, consumed by the rebuild
            # below, drained there — never serialized), and the
            # constraint operands' shift with the map — computed on a
            # copy, written with the entities (a refusal lands whole:
            # the node's list never stays half-shifted). A refusal
            # throws with the words; the refusal floor carries them.
            scene.sketch_split_entity(node_id, chain, index,
                                      world[0], world[1])
            # THE ONE SESSION re-reads the node (the constraint operands
            # moved with the map — the C++ side shifted the payload).
            # The same object the main window registered for this node:
            # its rows, its list and its DoF counter follow with it (a
            # fresh session hydrating here left the registered one on
            # the pre-split list — the click-test's "lost constraints").
            if session is not None:
                session.rehydrate()
            self._after_write()

        def undo():
            _restore_recipe_exact(scene, node_id, snap_entities)
            if session is not None:
                session.restore(snap_constraints)
            _feature_reference_restore(scene, snap_refs)
            self._after_write()

        if self._stack is not None:
            self._stack.push(execute, undo, "Split entity")
        else:
            execute()

    def _apply_inference(self, inf, description: str) -> None:
        """The completed gesture as ONE command on the shared stack
        (ADR-0055): the kernel's class check on every entity first
        (D5.5 — no second copy), then the write — the entities at the
        chain the inference chose, the ADMITTED constraints through the
        session's own admission (the same verdict, landed for real).
        The undo removes what landed, the constraints first (their
        operands still exist), then the entities; the redo re-executes
        from the restored state — the same chain, the same index, the
        same positions in the append-only list: id-stable. The
        inference's words stay on the canvas until the next gesture."""
        for entity in inf.entities:
            error = _kernel_entity_error(entity)
            if error:
                self._reject("gesture refused: " + error)
                return
        session = self._ensure_session()
        entities = list(inf.entities)
        constraints = list(inf.constraints)
        chain = int(inf.chain_target)
        state = {"chain": None, "base": 0, "landed": 0}

        def execute():
            target = chain
            if target > len(self._chains()):
                target = len(self._chains())
            chains = self._chains()
            state["base"] = len(chains[target]) if target < len(chains) else 0
            for entity in entities:
                self._scene.sketch_add_entity(self._node_id, target, entity)
            state["chain"] = target
            state["landed"] = 0
            for c in constraints:
                if session.admit(c).admitted:
                    state["landed"] += 1
            self._after_write()
            self._select((target, state["base"]))

        def undo():
            if state["chain"] is None:
                return
            for _i in range(state["landed"]):
                session.remove_at(session.constraint_count() - 1)
            for i in reversed(range(len(entities))):
                self._scene.sketch_remove_entity(
                    self._node_id, state["chain"], state["base"] + i)
            self._select(None)
            self._after_write()

        self._gesture = None
        self._inference_message = self._inference_words(inf)
        if self._stack is not None:
            self._stack.push(execute, undo, description)
        else:
            execute()

    # --- handle drag commit (editing, D5.2) --------------------------------

    def _commit_drag(self, world) -> None:
        d = self._drag
        chain, index = d["entity"]
        e = self._entity(chain, index)
        if e is None:
            self._drag = None
            return
        params = params_from_entity(e)
        handle, role = d["handle"], d["role"]
        if e["kind"] == "segment":
            if handle == "endpoint0":
                params["x0"], params["y0"] = world
            else:
                params["x1"], params["y1"] = world
        elif e["kind"] == "circle":
            if handle == "center":
                params["cx"], params["cy"] = world
            else:
                params["r"] = math.hypot(world[0] - params["cx"],
                                         world[1] - params["cy"])
        else:  # arc
            if handle == "center":
                params["cx"], params["cy"] = world
            elif handle == "radius_point":
                params["r"] = math.hypot(world[0] - params["cx"],
                                         world[1] - params["cy"])
            elif handle == "endpoint_a0":
                params["a0"] = math.atan2(world[1] - params["cy"],
                                          world[0] - params["cx"])
            else:  # endpoint_a1 — r held (the pinned table)
                params["a1"] = math.atan2(world[1] - params["cy"],
                                          world[0] - params["cx"])
        self._drag = None
        # The degenerate drags refuse visibly: the radius point onto
        # the centre (r ~ 0), the a1 endpoint onto a0.
        if "r" in params and self.px(params["r"]) < GESTURE_THRESHOLD_PX:
            self._reject("drag refused: the radius point landed within "
                         "the 2 px gesture threshold of the centre "
                         "(r ~ 0) — parameters untouched")
            return
        if e["kind"] == "arc":
            sweep = (params["a1"] - params["a0"]) % (2.0 * math.pi)
            sp = polar((params["cx"], params["cy"]), params["r"], params["a0"])
            ep = polar((params["cx"], params["cy"]), params["r"],
                       params["a0"] + sweep)
            if math.hypot(ep[0] - sp[0], ep[1] - sp[1]) < \
                    self.world(GESTURE_THRESHOLD_PX):
                self._reject("drag refused: the sweep is degenerate "
                             "(a1 at a0, or at 2*pi) — parameters "
                             "untouched")
                return
        self._push_entity_edit(chain, index, e, params,
                               "Drag " + handle)

    # --- the ONE write route (gesture, drag and text) ----------------------

    def _push_entity_edit(self, chain: int, index: int, old_entity: dict,
                          new_params: dict, description: str) -> None:
        """Every parameter write goes through here — the panel's text
        route and the canvas's gesture route are ONE route (D5.2:
        one truth, two affordances). The kernel's class check runs
        BEFORE the write; the edit is ONE undo entry.

        UNDER THE SOLVER (G4 m3, D4's fifth surface): when the
        session carries constraints, the same ONE command also runs
        the solve and stores the solved recipe back — the free
        parameter's edit, the solve that holds the constraints, the
        fields' update, the DAG pass, all one act (the golden 8's
        own chain). The undo restores the WHOLE pre-act recipe (the
        solve may move several entities, not just the edited one).
        With NO constraints the pre-solver path stands untouched
        (the additivity clause: the propagation world unchanged)."""
        kind = old_entity["kind"]
        new_entity = self._make_entity(kind, new_params)
        # The undo restores the OLD entity: captured as a kernel entity
        # (the readable dict form goes back through the same factory).
        old_ent = self._make_entity(kind, params_from_entity(old_entity))
        error = _kernel_entity_error(new_entity)
        if error:
            self._reject("edit refused: " + error)
            return

        session = self._ensure_session()
        if session is not None and session.constraint_count() > 0:
            def mutate():
                self._scene.sketch_set_entity(self._node_id, chain, index,
                                               new_entity)
            self._solver_edit_command(mutate, description)
            return

        def apply(entity):
            self._scene.sketch_set_entity(self._node_id, chain, index,
                                           entity)
            self._after_write()

        if self._stack is not None:
            self._stack.push(lambda: apply(new_entity),
                             lambda: apply(old_ent), description)
        else:
            apply(new_entity)

    def edit_selected_params(self, new_params: dict, description: str) -> None:
        """The MainWindow text route (property panel / inline editor):
        writes the selected entity's parameters through the same
        command path a released drag uses."""
        if self._selected is None:
            return
        chain, index = self._selected
        self.edit_entity_params(chain, index, new_params, description)

    def edit_entity_params(self, chain: int, index: int,
                           updates: dict, description: str) -> None:
        """Write an entity's named parameters through the ONE route
        (D5.2: gesture and text are one truth, two affordances). The
        kernel's class check runs BEFORE the write; the edit is ONE
        undo entry; a refusal leaves the previous value standing."""
        e = self._entity(chain, index)
        if e is None:
            return
        merged = params_from_entity(e)
        merged.update(updates)
        self._push_entity_edit(chain, index, e, merged, description)

    # --- the inline text editor (D5.2) -------------------------------------

    def _open_inline_editor(self, at: QPoint, initial: str, mode: str,
                            handle: Optional[str]) -> None:
        self._cancel_inline_editor()
        edit = QLineEdit(self)
        edit.setText(initial)
        edit.move(at)
        edit.resize(140, 24)
        edit.setFocus()
        edit.show()
        edit.returnPressed.connect(
            lambda: self._inline_edit_done(mode, handle, True))
        edit.editingFinished.connect(
            lambda: self._inline_edit_done(mode, handle, False))
        self._inline_editor = edit
        self._inline_mode = mode
        self._inline_handle = handle

    def _cancel_inline_editor(self) -> None:
        if self._inline_editor is not None:
            edit = self._inline_editor
            self._inline_editor = None
            self._inline_mode = None
            self._inline_handle = None
            edit.deleteLater()
            self.update()

    def _inline_edit_done(self, mode, handle, from_return: bool) -> None:
        edit = self._inline_editor
        if edit is None or self._inline_mode != mode or \
                self._inline_handle != handle:
            return
        text = edit.text().strip()
        if not from_return:
            # editingFinished also fires on focus-out: an edit that
            # was not committed by Return writes nothing (abort).
            self._cancel_inline_editor()
            return
        self._inline_editor = None
        self._inline_mode = None
        self._inline_handle = None
        edit.deleteLater()
        if self._selected is None:
            return
        chain, index = self._selected
        e = self._entity(chain, index)
        if e is None:
            return
        try:
            if mode == "point":
                parts = text.replace(",", " ").split()
                if len(parts) != 2:
                    raise ValueError
                x = float(parts[0])
                y = float(parts[1])
                if not (math.isfinite(x) and math.isfinite(y)):
                    raise ValueError
                if handle == "endpoint0":
                    self.edit_selected_params(
                        {"x0": x, "y0": y}, "Edit endpoint 0")
                else:
                    self.edit_selected_params(
                        {"x1": x, "y1": y}, "Edit endpoint 1")
            else:
                r = float(text)
                if not math.isfinite(r):
                    raise ValueError
                self.edit_selected_params({"r": r}, "Edit radius")
        except ValueError:
            # The field refuses: r <= 0, NaN, empty or malformed input
            # leaves the previous value standing (D5.5).
            self._reject("text edit refused: '{}' is not a finite "
                         "value the recipe can take — the previous "
                         "value stands".format(text))

    # --- selection -----------------------------------------------------------

    def _select(self, target) -> None:
        self._selected = target
        self.entity_selected.emit(target)
        self.update()

    def select_entity(self, chain: Optional[int], index: Optional[int]) -> None:
        """Programmatic selection (tests, main window)."""
        self._select((chain, index) if chain is not None else None)

    # --- shared helpers -------------------------------------------------------

    def _abort_any_interaction(self) -> None:
        """ESC / right-click / a tool switch: no entity, no write, no
        undo entry, the parameters untouched. An abort is not an
        undo. The armed constraint pick dies here too (an aborted
        arming wrote nothing)."""
        self._cancel_inline_editor()
        changed = self._gesture is not None or self._drag is not None or \
            self._pan is not None or self._armed is not None
        self._gesture = None
        self._drag = None
        self._pan = None
        self._armed = None
        if changed:
            self.update()

    def _after_write(self) -> None:
        """The post-write pass: LA BOLLETTA refreshes (THE COLD SITE —
        the one place the counter moves; a read at rest costs
        nothing), the DAG re-materializes every dependent (the
        established propagation), the view repaints, the main window
        refreshes its rows."""
        session = self._ensure_session()
        if session is not None:
            session.refresh_bill()
        result = self._scene.rebuild_operations()
        # THE RENAME'S OWN LOG (SK2-m1, ADR-0036 D2: "the log says
        # so, never silence"): a pass that followed a reference through
        # the split's declared map says it on the pinned channel - the
        # from/to names and the map itself, the words the user reads.
        if isinstance(result, dict) and result.get("renamed"):
            parts = []
            for notice in result["renamed"]:
                parts.append("{} -> {} (the map {})".format(
                    notice.get("from", ""), notice.get("to", ""),
                    notice.get("map", "")))
            self._status_message = (
                "the reference renamed: " + "; ".join(parts))
        self.update()
        self.sketch_edited.emit()

    # --- rendering ------------------------------------------------------------

    def paintEvent(self, _event) -> None:
        p = QPainter(self)
        p.fillRect(self.rect(), COLOR_BACKGROUND)
        self._draw_grid(p)
        aspects = self.entity_aspects()
        chains = self._chains()
        for ci, chain in enumerate(chains):
            for ei, e in enumerate(chain):
                self._draw_entity(p, e, aspects.get((ci, ei),
                                                    "outer_closed"),
                                  selected=self._selected == (ci, ei))
        self._draw_gaps(p)
        self._draw_dimension_labels(p)
        self._draw_preview(p)
        self._draw_glyph(p)
        self._draw_armed(p)
        self._draw_handles(p)
        self._draw_status(p)
        p.end()

    def _draw_grid(self, p) -> None:
        """The reference grid (ADR-0056), behind every entity: the
        adaptive minor/major lines and the origin's axes, in BATCHES —
        one draw call per class (drawLines with a QLineF list), never a
        call per line: the viewport's own measured lesson (607.97 ms ->
        11.16 ms per frame) is a house law, and the grid is the one
        surface that could quietly break it. Pure view state: nothing
        of it is in the recipe, nothing of it is written."""
        if not self._grid_visible:
            return
        step = self.grid_step()
        if not (step > 0.0) or not math.isfinite(step):
            return
        x0, y1 = self.screen_to_world(0, 0)
        x1, y0 = self.screen_to_world(self.width(), self.height())
        i0, i1 = math.ceil(x0 / step), math.floor(x1 / step)
        j0, j1 = math.ceil(y0 / step), math.floor(y1 / step)
        # The legibility guard, the old dot grid's own: a canvas so
        # degenerate it would ask for a world of lines draws none.
        if (i1 - i0) > 4000 or (j1 - j0) > 4000:
            return
        top = 0.0
        bottom = float(self.height())
        left = 0.0
        right = float(self.width())
        minors_v, majors_v = [], []
        for i in range(i0, i1 + 1):
            sx, _sy = self.world_to_screen(i * step, 0.0)
            line = QLineF(sx, top, sx, bottom)
            (majors_v if i % GRID_MAJOR_EVERY == 0
             else minors_v).append(line)
        minors_h, majors_h = [], []
        for j in range(j0, j1 + 1):
            _sx, sy = self.world_to_screen(0.0, j * step)
            line = QLineF(left, sy, right, sy)
            (majors_h if j % GRID_MAJOR_EVERY == 0
             else minors_h).append(line)
        # ONE draw call per class (the batch law above).
        p.setPen(QPen(COLOR_GRID_MINOR, 1))
        p.drawLines(minors_v + minors_h)
        p.setPen(QPen(COLOR_GRID_MAJOR, 1))
        p.drawLines(majors_v + majors_h)
        # The origin's axes — the reference the grid itself measures from.
        axes = []
        if i0 <= 0 <= i1:
            sx, _sy = self.world_to_screen(0.0, 0.0)
            axes.append(QLineF(sx, top, sx, bottom))
        if j0 <= 0 <= j1:
            _sx, sy = self.world_to_screen(0.0, 0.0)
            axes.append(QLineF(left, sy, right, sy))
        if axes:
            p.setPen(QPen(COLOR_GRID_AXIS, 1))
            p.drawLines(axes)

    def _pen(self, color: QColor, width: float, style=None):
        pen = QPen(color, int(width))
        if style == "dash":
            pen.setStyle(Qt.DashLine)
            pen.setDashPattern([2, 2])
        elif style == "amber_dash":
            pen.setStyle(Qt.CustomDashLine)
            pen.setDashPattern([6, 3])
        return pen

    def _draw_entity(self, p, e: dict, aspect: str,
                     selected: bool) -> None:
        if selected:
            pen = self._pen(COLOR_SELECTED, 3)
        elif aspect == "under_defined":
            pen = self._pen(COLOR_UNDER_DEFINED, 2, "amber_dash")
        elif aspect == "hole_closed":
            pen = self._pen(COLOR_HOLE_CLOSED, 2)
        else:
            pen = self._pen(COLOR_OUTER_CLOSED, 2)
        p.setPen(pen)
        self._stroke_entity(p, e)

    def _stroke_entity(self, p, e: dict) -> None:
        if e["kind"] == "segment":
            a = self.world_to_screen(*e["a"])
            b = self.world_to_screen(*e["b"])
            p.drawLine(QPoint(int(a[0]), int(a[1])),
                       QPoint(int(b[0]), int(b[1])))
        elif e["kind"] == "circle":
            c = self.world_to_screen(*e["center"])
            r = self.px(e["radius"])
            p.drawEllipse(QPointF(c[0], c[1]), r, r)
        else:
            a0, sweep = e["start_angle"], e["sweep"]
            steps = max(8, int(ARC_RENDER_SEGMENTS * sweep /
                               (2.0 * math.pi)))
            pts = [self.world_to_screen(*polar(e["center"], e["radius"],
                                               a0 + sweep * k / steps))
                   for k in range(steps + 1)]
            for k in range(steps):
                p.drawLine(QPoint(int(pts[k][0]), int(pts[k][1])),
                           QPoint(int(pts[k + 1][0]), int(pts[k + 1][1])))

    def _draw_preview(self, p) -> None:
        """Category (b): the transient gesture/drag preview — grey,
        dash [2,2], 1 px. It writes nothing; it is not in the recipe."""
        p.setPen(self._pen(COLOR_PREVIEW, 1, "dash"))
        g = self._gesture
        if g is not None:
            if g["kind"] == "segment":
                a = self.world_to_screen(*g["a"])
                b = self.world_to_screen(*g["cursor"])
                p.drawLine(QPoint(int(a[0]), int(a[1])),
                           QPoint(int(b[0]), int(b[1])))
            elif g["kind"] == "circle":
                c = self.world_to_screen(*g["a"])
                r = self.px(math.hypot(g["cursor"][0] - g["a"][0],
                                       g["cursor"][1] - g["a"][1]))
                p.drawEllipse(QPointF(c[0], c[1]), r, r)
            elif g["kind"] == "rectangle":
                # The composition's preview: the four dashed sides at
                # the gesture's own corners (the values visible — the
                # width and the height render beside them, D5.1).
                ax, ay = g["a"]
                cx, cy = g["cursor"]
                w, h = cx - ax, cy - ay
                if self.px(abs(w)) >= GESTURE_THRESHOLD_PX and \
                        self.px(abs(h)) >= GESTURE_THRESHOLD_PX:
                    pts = [(ax, ay), (ax + w, ay), (cx, cy), (ax, ay + h)]
                    if w * h < 0.0:
                        pts = [(ax, ay), (ax, ay + h), (cx, cy),
                               (ax + w, ay)]
                    s = [self.world_to_screen(*pt) for pt in pts]
                    for i in range(4):
                        j = (i + 1) % 4
                        p.drawLine(QPoint(int(s[i][0]), int(s[i][1])),
                                   QPoint(int(s[j][0]), int(s[j][1])))
                    mid = self.world_to_screen(0.5 * (ax + cx),
                                               0.5 * (ay + cy))
                    p.drawText(QPoint(int(mid[0]) + 6, int(mid[1]) - 6),
                               "{:.6g} x {:.6g}".format(abs(w), abs(h)))
            elif g["kind"] == "arc":
                c = self.world_to_screen(*g["center"])
                if g["phase"] == "radius":
                    a = self.world_to_screen(*g["cursor"])
                    p.drawLine(QPoint(int(c[0]), int(c[1])),
                               QPoint(int(a[0]), int(a[1])))
                else:
                    r = self.px(g["radius"])
                    p.drawEllipse(QPointF(c[0], c[1]), r, r)
                    sweep = (math.atan2(g["cursor"][1] - g["center"][1],
                                        g["cursor"][0] - g["center"][0])
                             - g["a0"]) % (2.0 * math.pi)
                    steps = max(8, int(ARC_RENDER_SEGMENTS * sweep /
                                       (2.0 * math.pi)))
                    pts = [self.world_to_screen(*polar(g["center"],
                                                       g["radius"],
                                                       g["a0"] + sweep * k
                                                       / steps))
                           for k in range(steps + 1)]
                    for k in range(steps):
                        p.drawLine(
                            QPoint(int(pts[k][0]), int(pts[k][1])),
                            QPoint(int(pts[k + 1][0]), int(pts[k + 1][1])))
        d = self._drag
        if d is not None:
            e = self._entity(*d["entity"])
            if e is not None:
                params = params_from_entity(e)
                handle = d["handle"]
                w = d["cursor"]
                if e["kind"] == "segment":
                    if handle == "endpoint0":
                        params["x0"], params["y0"] = w
                    else:
                        params["x1"], params["y1"] = w
                elif e["kind"] == "circle":
                    if handle == "center":
                        params["cx"], params["cy"] = w
                    else:
                        params["r"] = math.hypot(w[0] - params["cx"],
                                                 w[1] - params["cy"])
                else:
                    if handle == "center":
                        params["cx"], params["cy"] = w
                    elif handle == "radius_point":
                        params["r"] = math.hypot(w[0] - params["cx"],
                                                 w[1] - params["cy"])
                    elif handle == "endpoint_a0":
                        params["a0"] = math.atan2(w[1] - params["cy"],
                                                  w[0] - params["cx"])
                    else:
                        params["a1"] = math.atan2(w[1] - params["cy"],
                                                  w[0] - params["cx"])
                self._stroke_entity(p, self._make_entity(e["kind"], params))

    def _draw_glyph(self, p) -> None:
        """Category (c): the acceptance glyph — the nearest candidate
        as a 5 px marker plus THE VALUE IT WOULD WRITE as text (D5.4:
        seeing what you accept is the rule)."""
        cands = self._active_suggestion()
        if not cands:
            return
        _kind, _d, value, text, _structural = cands[0]
        s = self.world_to_screen(*value)
        pen = QPen(COLOR_GLYPH, 1)
        p.setPen(pen)
        p.drawEllipse(QPointF(s[0], s[1]), 5.0, 5.0)
        p.drawText(QPoint(int(s[0]) + 8, int(s[1]) - 8),
                   "\u2192 " + text)

    def _draw_armed(self, p) -> None:
        """The armed constraint pick's affordances: the candidate
        endpoints as 4 px dots (the coincidence/distance pick's
        targets — seeing what you pick is the glyph's own rule), the
        first stored pick as a filled marker."""
        armed = self._armed
        if armed is None:
            return
        if armed["kind"] in ("coincidence", "distance"):
            p.setPen(QPen(COLOR_GLYPH, 1))
            for _ci, _ei, _is_end, pt in self._all_endpoint_refs():
                s = self.world_to_screen(*pt)
                p.drawEllipse(QPointF(s[0], s[1]), 4.0, 4.0)
            first = armed["first"]
            if first is not None:
                p.setBrush(COLOR_GLYPH)
                s = self.world_to_screen(*(first[3]))
                p.drawEllipse(QPointF(s[0], s[1]), 5.0, 5.0)

    def _draw_handles(self, p) -> None:
        if self._selected is None:
            return
        e = self._entity(*self._selected)
        if e is None:
            return
        p.setPen(QPen(COLOR_SELECTED, 1))
        p.setBrush(COLOR_SELECTED)
        for _name, hw, _role in self.handles_for(e):
            s = self.world_to_screen(*hw)
            p.drawRect(int(s[0]) - 3, int(s[1]) - 3, 6, 6)

    def _draw_dimension_labels(self, p) -> None:
        p.setPen(QColor("#BDBDBD"))
        for text, (wpos, _value) in self.dimension_labels().items():
            s = self.world_to_screen(*wpos)
            p.drawText(QPoint(int(s[0]) + 6, int(s[1]) - 6), text)

    def _draw_gaps(self, p) -> None:
        """The distance to closure, on the entity that carries the
        gap (D5.3): the amber worklight, a measure not a judgment."""
        p.setPen(COLOR_UNDER_DEFINED)
        for _ci, mid, dist in self.open_chain_gaps():
            s = self.world_to_screen(*mid)
            p.drawText(QPoint(int(s[0]), int(s[1]) + 14),
                       "gap {:.4g}".format(dist))

    def _draw_status(self, p) -> None:
        """The in-canvas status bar (the pinned chrome, D5.3): the
        rejection channel (#FF6E6E, bottom-left, persisting until the
        next gesture), THE CLASSES IN WORDS (the last solve's answer,
        the register's own vocabulary, above the rejection), and LA
        BOLLETTA bottom-right — the honest DoF counter, the bill's
        own text, the under-constraint REPORTED, never hidden."""
        # The lines stack from the bottom up: the rejection channel,
        # the last gesture's inference (ADR-0055 — the snaps, the
        # authored coincidences, the declined proposals, visible), the
        # classes in words.
        bottom = 8
        lines = []
        if self._status_message:
            lines.append((self._status_message, COLOR_REJECTION))
        if self._inference_message:
            lines.append((self._inference_message, COLOR_GLYPH))
        words = self.feedback_text()
        if words:
            lines.append((words, QColor("#BDBDBD")))
        for text, color in lines:
            p.setPen(color)
            p.drawText(self.rect().adjusted(8, 0, -8, -bottom),
                       Qt.AlignBottom | Qt.AlignLeft | Qt.TextWordWrap,
                       text)
            bottom += 22
        bill = self.bill_text()
        if bill:
            p.setPen(QColor("#BDBDBD"))
            p.drawText(self.rect().adjusted(8, 0, -8, -8),
                       Qt.AlignBottom | Qt.AlignRight, bill)


# --- THE SPLIT'S UNDO MATERIAL (SK2-m1, module-side helpers) -----------
#
# The downstream reference strings: every feature kind's recipe read
# whole (the split's rebuild may RENAME them - the map's follow - or
# clear them - the ambiguous kill); the snapshot is the undo's own
# record, the restore the command's act (the scene's one surface, never
# the file's format).

def _feature_reference_snapshot(scene) -> dict:
    """{node id: [reference strings]} for every fillet/chamfer node of
    the document (the single kinds one string, the multis one per
    entry) - the whole downstream surface, captured before a split."""
    snap = {}
    for i in range(scene.node_count()):
        n = scene.node_at(i)
        if n is None:
            continue
        if getattr(n, "fillet_edge", ""):
            snap[n.id] = [n.fillet_edge]
        elif getattr(n, "chamfer_edge", ""):
            snap[n.id] = [n.chamfer_edge]
        elif getattr(n, "fillet_multi_entries", None):
            snap[n.id] = [e[0] for e in n.fillet_multi_entries]
        elif getattr(n, "chamfer_multi_entries", None):
            snap[n.id] = [e[0] for e in n.chamfer_multi_entries]
    return snap


def _feature_reference_restore(scene, snap: dict) -> None:
    """The strings written back as the undo's own act (one surface, the
    four kinds share it). Nodes removed since the snapshot are skipped
    (their feature died elsewhere); the removal is not the split's."""
    for node_id, refs in snap.items():
        if scene.get_node(node_id) is None:
            continue
        scene.restore_feature_references(node_id, list(refs))


def _restore_recipe_exact(scene, node_id: int, snapshot) -> None:
    """The split's undo half for the entities: the snapshot written back
    EXACTLY - the entities in place, the EXTRAS removed (the born half
    at the split), so a count-changing edit restores one-to-one."""
    chains = scene.sketch_chains(node_id)
    for ci in range(len(chains), len(snapshot)):
        # A chain born after the snapshot cannot exist: the split never
        # opens one. The belt stays for a future count-growing edit.
        break
    for ci, chain_entities in enumerate(snapshot):
        current = scene.sketch_chains(node_id)
        while len(current[ci]) > len(chain_entities):
            scene.sketch_remove_entity(node_id, ci, len(current[ci]) - 1)
            current = scene.sketch_chains(node_id)
        for ei, e in enumerate(chain_entities):
            scene.sketch_set_entity(node_id, ci, ei, e)
