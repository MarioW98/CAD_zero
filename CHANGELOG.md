# Changelog

All notable changes to the **software axis** of CAD_0 are documented
here — one entry per tagged release, content frozen as published.
The **format axis** (the `.CAD_0` document format, today v0.7.0 — the
ellipsoid recipe rides named fields: the semiaxes as the exact-side
primitive's own node, ADR-0042 D6; the fillet recipe rode at v0.6.0,
ADR-0039 D6; the constraints rode at
v0.5.0, ADR-0040 D3.1)
has its own changelog: the [ADR-0007](docs/adr/0007-native-format-versioning.md)
series, where every bump has its ADR and its migrator. The two axes
are independent — see *The two version axes* in
[CONTRIBUTING.md](CONTRIBUTING.md).

Until Consegna B m2 (2026-11-01) the release notes lived under
`scripts/` — the tooling house, not the register's. They moved to
this file: the root `CHANGELOG.md` is the one register convention
universal enough to live at the root. The criterion is pinned in
CONTRIBUTING (*Where things live*).

## [Unreleased]

The imposed frame (2026-12-27 → 2026-12-29), one dated entry per step
with the numbers the register carries (ADR-0053: the CHANGELOG moves
with every step). The format is untouched throughout — NO-BUMP.

### S09 — 2026-12-27 — The spline vocabulary (ADR-0049)

- `bspline.hpp`: rational B-splines (de Boor on the homogeneous rows,
  the derivative by the hodograph), three fitting doors — interpolate,
  `fit_lsq` with the residual returned, `fit_to_tolerance` with the
  named refusal — and the error as a first-class `Tolerance`, measured
  on an independent 3× grid and printed in the TU.
- Measured: the quarter circle against `CircleCurve` (radial deviation
  ≤ 1e-12, measured 2.2e-16), the quarter ellipse against
  `EllipseCurve` (9.0e-16), the sinusoid interpolated at 24 samples
  under the parameter law (1.0e-05 ≤ 1e-3; the chord-length door's
  2.6e-02 is the lesson on record), a fit at T = 1e-6 (max 6.7e-08,
  64 controls), the parabola's LSQ residual ~9e-16.

### S10 — 2026-12-27 — The oblique plane × cylinder answered (ADR-0050)

- The exact section γ(θ) answered as a periodic cubic `BSpline3` at
  the declared error ε = 1e-7 mm (measured on the witness grid: F1
  9.097e-09, F2 2.478e-08, on 515 controls), with periodic `BSpline2`
  p-curves in both domains (the parameter is the domain coordinate);
  the provenance `approximated(ε)`, never laundered as exact.
- The binary acceptance: double membership 6.0e-14 / 6.4e-14 mm (F1),
  the independent 1024-point witness 5.118e-09 mm, the p-curves
  coherent within ~2e-13; `SsiResult::Kind::Spline` appended (= 8),
  the zoo digest 0x6d4ae0b321409188 unchanged; the suite 1117/1117 at
  landing.

### S11 — 2026-12-28 — The real corpus and the refusal-rate baseline (ADR-0051)

- Twelve NIST MBE PMI parts (public domain, byte-identical to the
  archive, sha256 per file in the manifest); OCCT 7.8.1 as the OFFLINE
  oracle — twelve versioned dumps, never linked, vendored, built or
  run in CI.
- **The baseline v1**: 12 parts, 4,956 surface pairs over 5,542 shared
  edges — PASS 181 (3.65 %), REJECT 4,764 (96.13 %), FAIL 11 (0.22 %);
  the table answers 192 pairs (3.87 %). The refusal map partitioned:
  2,238 cylinder×plane, 1,333 plane×plane, 464 API placement gaps, 394
  toroidal rows, 98 cylinder×cylinder, 92 cone pairs, 76 non-kernel
  surfaces, 69 cylinder×sphere. The 11 FAILs are CTC-04 edges the
  writing system stored as B-splines (the oracle's own residual,
  2.5e-6–1.3e-5 mm). `core/` untouched.

### S12 — 2026-12-29 — The STEP AP203 writer and reader (ADR-0052)

- The Part 21 grammar parsed in house (`core/io/step.hpp`,
  `step.cpp`; no new dependency, zero oracle code). The writer is
  canonical and deterministic — the AP203 PDM chain under
  `CONFIG_CONTROL_DESIGN`, ids by a stable pass, `std::to_chars`, LF,
  a fixed epoch stamp: two writes byte-identical on thirteen fixtures
  (the box: 6,891 bytes, sha256 `4359fde5…c542`), byte-identical across
  two processes too.
- The reader follows the file: the length and angle units of the
  solid's own context (six corpus parts are INCH), the edge's 3D curve
  as the authority, every surface or curve outside the kernel's
  vocabulary refused by name. Cross-check on the twelve parts against
  the committed dumps: 12/12, 5,537 of the 5,542 dump pairs within
  band, five named deltas on FTC-10 (the oracle's periodic conversion
  of closed B-spline edges, at most 0.0053 mm); 2,435 faces — 2,170
  placed, 265 refused by name (21 B-spline surfaces).
- `read(write(B)) = B` on the nine analytic classes (surfaces within
  1e-12 relative, conic edges within 1e-9 mm on a 513-point grid) and
  on the spline door; the adversarial inputs refused by name, zero
  crashes. The suite 1134/1134; the S11 baseline unchanged.

### S13 — 2026-12-29 — Per-subshape tolerances, the sketch in double, the short ceremony (ADR-0053)

- Vertex, Edge and Face carry a tolerance (the default is the S10
  band, 1e-7 mm); the band of a pair is the max of the two; the SSI
  fit and the wall's decisions read the pair's band. Measured: F1
  at the default answers S10's 515 controls at 9.097e-09 mm; one
  face at 1e-3 mm converges in 35 controls at 5.994e-04 mm; under
  the default every pinned number is unchanged — the S11 baseline
  included (12/4956/181/4764/11/192).
- The sketch recipe stores double and the solve's store-back is
  lossless. Measured: the residual on the stored recipe 1.505e-20
  (golden 1) and 1.328e-13 (golden 2), relative, against 1.183e-08
  for the same recipe quantized to float32 — the store before. The
  SDF fields, the construction certificate and the native file's
  float32 number class are the named exceptions; no format bump.
- ADR-0053: from this series on, a subject is at most 72 characters,
  a body at most 20 lines, an ADR at most 30 lines, and the
  CHANGELOG moves with every step. The suite 1143/1143.

### Tooling — 2026-12-30 — The Codespaces launcher door

- `scripts/start_codespaces.sh` on a fresh clone: `./scripts/…` refused
  (mode 100644); a PEP 668 Python (Ubuntu 23.04+/Debian 12+) killed the
  bare `pip` at websockify, before the build; without `libEGL.so.1` the
  app built and died at import. Fixed: executable bit, `pip` retried with
  `--user --break-system-packages`, the CI's GL trio in the apt step, the
  compiler pinned like the presets (g++-14 / clang++-19). Debian 13 verified.

### H2-u6 m7 — 2026-01-01 — The extrusion's rim and joint edges (ADR-0054)

- `naming.hpp`, `extrude.hpp`, `descent.cpp`: a contour chain's edges are
  named as the prism builds — `rimlo(i)` and `rimhi(i)` (entity i's curve at
  the lower and the greater lid), `joint(i)` (the vertical at entity i's end
  joint), the rows appended after `seam` (0) and `joint` (1), no index moved.
  A rectangle sketch extruded lists 12 edges in the Fillet dialog (was
  "0 edge(s) named"); the admission answers IN CLASS on all twelve at
  r = 0.1 / 0.05 / 0.3.
- Tests first: the new TU `test_h2_u6_m7_extrude_edge_names.cpp` (8 cases)
  failed 7/8 on the base, its Python twin 3/3. Measured on g++-14 14.2.0
  and clang 19.1.7: doctest 1151/1151 (1,612,903 assertions), pytest 325
  passed / 2 skipped, ctest 2/2 per column.
- Pins that moved, declared: the m3 `ring_edges` digest `0xc07812021d9f6c0c`
  → `0x5ff889d4b9b133a4`; the crossed tavola's eleven vanished tool-edge
  rows and the D5.4 counterproofs (C++ and Python) read the birth names
  where they read empty. `circle_edges`, every face digest and
  `tests/golden/` are untouched.

### SK1 m1 — 2026-01-01 — The gesture snaps and authors its own constraints (ADR-0055)

- `core/sdf/sketch_inference.hpp`: `infer_gesture`, a PURE function —
  the typed gesture snaps to the recipe's notable points within 8 px and
  to an axis within 2° (the display world's bands, never the solver's); a
  point landing on an ENDPOINT authors its coincidence, pre-admitted at
  the gesture — a redundant proposal declined with the admission's words,
  a centre/midpoint/quadrant a VALUE snap declined by name. The canvas
  applies it in ONE undoable command, id-stable at the redo; Shift
  suppresses every snap (D5.4's Shift-accept inverted). The H/V snap is
  a value: the vocabulary owns no axes row (ADR-0040 D1).
- Tests first: `test_sk1_m1_inference.cpp` (13 cases, 237 assertions —
  the naive float-equality snap and the add-everything inference captured
  RED); the pytest twin through the scene (6: entity + constraints, ONE
  undo, redo id-stable, the recipe byte-identical to a re-drawn gesture).
- Measured on g++-14 14.2.0, gcc debug ASan/UBSan and clang 19.1.7:
  doctest 1164/1164 (1,613,140 assertions) per column, ctest 2/2 per
  column, zero sanitizer reports; pytest 331 passed / 2 skipped (release
  and clang; the debug member PASS). NO-BUMP; the S11 baseline untouched.

### SK2 — 2026-01-01 — The gesture commits; the silent refusal dies; the grid (ADR-0056)

- The maintainer's click-test found the sketcher's gestures dying
  silently (the preview lived, no entity, no refusal). Cause accertata:
  the launcher refreshes the pure-Python UI over a compiled extension it
  did not rebuild — the completing handler died on the missing inference
  surface and Qt swallowed the exception. A regression class of SK1-m1
  (the first pure-UI change coupled to new compiled surfaces),
  reproduced headless on the launcher's own assembly.
- The cure (ADR-0056): every completing gesture runs inside a refusal
  floor that NAMES the cause and the remedy on the pinned channel (the
  stale build included — verified on the launcher's assembly: the
  startup probe names it at the door, the release is refused with the
  rebuild remedy, the recipe untouched); the reference grid lands as
  VIEW STATE (toolbar toggle + Ctrl+G, adaptive {1,2,5} step, majors,
  origin axes, batched behind the entities, never serialized). The
  admission is never loosened; snap-to-grid registered as a future
  morso.
- Tests first: test_ui_sketch_gesture_commit.py (5: per-tool commit,
  the stale-surface refusal RED on the base with the exact symptom, the
  startup probe, undo/redo id-stable, the recipe bit-identical) and
  test_ui_sketch_grid.py (5: the ladder, the toggle, view-state-only —
  save/load byte-identical, no dirty flag, no undo entry — no
  interference, the batch law). Measured on g++-14 14.2.0, gcc debug
  ASan/UBSan and clang 19.1.7: doctest 1164/1164 per column, ctest 2/2
  per column; pytest 341 passed / 2 skipped (release and clang).
  NO-BUMP; the S11 baseline untouched.

### SK2 m1 — 2027-01-01 — The split gesture and the root map it owes (ADR-0057)

- THE FIRST EDIT PATH THAT SHIFTS REFERENCED ROOTS (ADR-0036 D4's
  amendment landing its first real case): a click on a SEGMENT divides
  it at the picked point's own projection, and the edit path EMITS THE
  ROOT MAP — the whole disposition (the roots before the divided one
  declared unmoved, the ones after shift +1, the divided root
  deliberately uncovered: the halves are two, the descent decides).
  The map is derived state: consumed by the next rebuild pass's
  feature doors (the GATE ahead of the naive name match — the
  positional id after a shift names a different entity, 0036 D5.4's
  trap) and drained there, never serialized.
- `reference_renamed` gains its FIRST AUTHORED INSTANCE (0036 D3.2's
  registered boundary redeemed): the recipe's string follows the map
  (ext#3:rimhi(2) -> ext#3:rimhi(3), the map rendered on the notice
  the log carries); the ambiguous kill CLEARS the string (the doors'
  own dead state — persistent across passes and the file); the
  constraint operands shift with the same map, a whole-entity
  constraint on the divided root refuses the split by name. One undo
  entry per gesture, redo id-stable, the recipe bit-identical over an
  N=10 cycle.
- The probed walls, declared (the reading wins over the brief's
  assumption): the arc/circle split is queued behind the certificate's
  coincident-circle wall; a fillet/chamfer whose operand the split
  re-materializes refuses at the box-family signature (an n-entity
  prism matches the k = n−4 state and demands as many cylindrical
  flanks) — visible, the last good body kept, NEVER relaxed.
- Tests first: tests/unit/scene/test_sk2_m1_split.cpp (4 cases: the
  pure function's words as the golden, the surface + the closure
  HARD, the guide case with the D5.4 pair and the absence proof, the
  determinism N=10 + the map never serialized);
  bindings/python/tests/test_sk2_m1_split.py (7) and
  test_ui_sk2_m1_split.py (3: the gesture, the undo/redo cycle, the
  named refusals on the channel). Measured on g++-14 14.2.0, gcc debug
  ASan/UBSan and clang 19.1.7: doctest 1168/1168 per column, ctest
  2/2 per column; pytest 360 passed / 6 skipped on each of the release
  and clang columns (the six: the frame-time row that the CI runner
  never measures + the GL pair's skips, the environment's own — the
  CI's Xvfb step is their judging column). NO-BUMP; tests/golden and
  core/io untouched.

### SK2 m1 click-test A — 2027-01-01 — Feature → Fillet answers, never silence

- THE MAINTAINER'S CLICK-TEST, SINTOMO A: "Feature → Fillet, cliccato,
  non fa nulla — nessuna dialog, nessun messaggio" after the protocol's
  chain → extrude → subtract. PRE-EXISTING, not a regression of SK2 m1
  (the handler and the dialog last changed before b87fd3e; the 11
  lines SK2 m1 touched in main_window.py are the tool table and a
  docstring). Accertata cause: the command ran inside a Qt slot with
  NO refusal floor — an exception in the import, in the dialog's
  construction (the kernel's operand query over every node) or in the
  modal loop is printed to stderr and swallowed by the slot; a scene
  with nothing the fillet consumes opened an EMPTY list. The
  maintainer's own trigger did not reproduce in this sandbox (the
  dialog opened in every scene state built through the real UI flow
  and the scene API — declared, not claimed).
- THE MORSO: the command opens the dialog or SAYS why it did not — the
  cause and the remedy on the status channel (the status bar + the
  message box the window's own refusals use): no operand with an
  exact side (remedy: create a Box or extrude a closed sketch); an
  internal exception named by type and text, its traceback on the
  terminal; the kernel missing, with the remedy. The dialog's own
  quiet answers speak too: an operand whose exact side names no edge,
  a selection that is not an operand, an Apply death of any class
  (quoted by type). No admission widened.
- Tests first: bindings/python/tests/test_ui_fillet_click_test.py (6:
  the internal exception, the operand-less scene, the operand without
  named edges, the non-operand selection, an Apply death of any
  class, the out-of-class hand-drawn chain — the extrude's certificate
  refusal visible and Fillet saying why). Red on 96eb165: 5 failed
  (the exception left on_fillet, the empty dialog opened, two mute
  statuses, the IndexError left _on_apply). NO-BUMP.

### SK2 m1 click-test B — 2027-01-01 — The split carries the constraints that address its roots (ADR-0058)

- THE MAINTAINER'S CLICK-TEST, SINTOMO B: "dopo un po' di lavoro con
  Split compare un RuntimeError, impossibile usare split perché si
  sono persi i constraint". THE REAL TEXT, reproduced on the canvas's
  channel (first sighted in a seeded pseudo-random session, seed 1
  step 12; then deterministic in the test below, on the base): "gesture
  refused: RuntimeError:
  Scene::sketch_split_entity: the constraint ('parallel/perpendicular'
  on chain 2 entity 3) addresses the DIVIDED entity as a whole - the
  split kills the whole it constrains ... Remedy: remove the
  constraint first, or split another entity." A REGRESSION OF SK2 m1
  (96eb165). Accertata cause, twofold: (1) the operand remap ran IN
  PLACE over the node's constraint list and the whole-entity refusal
  threw mid-list — the constraints before the culprit stayed SHIFTED
  over entities that never split (after a refused split of the
  rectangle macro's side, its first corner coincidence read s1.end =
  s2.start on four entities: an operand out of range, a constraint the
  solver drops from its count — the "lost" constraints); (2) the split
  command set the canvas's session to None and let a fresh one
  hydrate, while the session the main window registers for the node
  (the property panel's rows, the sketch node's list, the DoF counter)
  stayed on the pre-split list — two lists for one node, from the
  first split on, through undo and redo.
- THE MORSI (the constraint set declared a consumer of the root map,
  ADR-0058): the remap is computed on a COPY and written with the
  entities — a refusal lands whole, the list never half-shifted; the
  refusal NAMES the constraint (the solver's render "the parallel on
  (s0 ∥ s2)", its position "#5 of 9", the removal route as the
  workbench has it: "4 constraint(s) follow it, and Constraints →
  Remove last constraint takes the list's LAST — remove those
  first"); a pin's FIELD operand follows its end (x0, y0 stay on the
  first half; x1, y1 move to the born half — the pin addresses a
  point, never the whole); ONE session per node re-reads the node's
  list at every split and undo; the canvas's channel carries the
  kernel's words without the exception's class name. The whole-entity
  kinds still refuse on the divided root — never relaxed, no solver
  admission nor entity-set certificate nor fillet class widened.
- Tests first: bindings/python/tests/test_sk2_m1_click_test_split.py
  (7: the refused split whole at three culprit positions, the named
  refusal and the route, the kinds by name, every operand on a shifted
  root, the pin's field, a chain of three splits) and
  test_ui_sk2_m1_click_test_split.py (3: the macro rectangle's
  refusal by name with node, session and DoF standing; one session per
  node through two splits and N=6 undo/redo cycles, recipe bytes
  identical at every revisit; a refused split between two landed ones,
  N=4 cycles). Red on 96eb165: 5 failed / 2 passed and 3 failed → 10
  passed; tests/unit/scene/test_sk2_m1_split.cpp gains the copy
  discipline and the pin's field. Measured on g++-14 14.2.0 (release
  and debug ASan/UBSan) and clang 19.1.7: doctest 1168/1168 per
  column, ctest 2/2 per column; pytest 376 passed / 6 skipped on each
  of the release and clang columns (the six: the frame-time row +
  the GL pair, the environment's own; the debug column's instrumented
  extension does not ride Python — its judging is the C++ suite). The
  build's warnings are the pre-existing ones (nanobind's headers, the
  binding sources: 167 debug, 34 clang; none in the files of this
  series). NO-BUMP; tests/golden and core/io untouched.

## [v0.1.0-alpha] — 2026-10-15

First tagged release of CAD_0 — a dual-representation CAD kernel (native SDF + B-Rep) in C++20 and Python, with no third-party CAD kernel dependency.

## Scope of this alpha

Phases A → D (steps a, b, c) complete. This release is a developer preview: the SDF kernel, marching-cubes mesh extraction, native `.CAD_0` project format (v0.2.0), STL/OBJ/3MF I/O, the PySide6 desktop app with viewport picking, and the B-Rep topology kernel with radial-edge structure, query operators, seam-wired analytic surfaces, and boolean intersect on convex polyhedra are all working and tested.

**What is NOT in this release:**
- `bool_union` and `bool_subtract` (declared, throw `std::runtime_error` — require polygon arrangement, deferred to Phase D step (c+)).
- Boolean on non-convex polyhedra or curved surfaces (deferred).
- STEP import/export (ADR-0010 — Phase H).
- Persistent naming for subshape genealogy (ADR-0005 — Phase F).
- SDF ↔ B-Rep bridge (Phase E).
- Python bindings for the B-Rep topology layer (added once the C++ surface is stable).

## Highlights

### SDF kernel (Phases A, B)
- **Native SDF** — primitives (sphere/box/cylinder/torus via unified builder registry), CSG booleans, smooth blends, transforms, batched SIMD evaluation (xsimd, multi-threaded).
- **Marching cubes** (ADR-0015) with vertex welding (ADR-0016).
- **Native `.CAD_0` format v0.2.0** (ADR-0007/0007a) — JSON feature tree + binary blob container, atomic save (tmp + fsync + rename), transactional load, migrator chain (0.1.0 → 0.2.0), bit-exact round-trip.
- **STL/OBJ import** (welded, first-class mesh nodes) + **STL/OBJ/3MF export**.

### Desktop app (Phase C+)
- **PySide6 app** — in-window menubar, maximized startup, GL viewport (orbit/pan/zoom), feature tree, parametric property panel, undo/redo (CommandStack: create/delete/edit), viewport picking with amber 3D highlight (depth LEQUAL), mesh-node picking via AABB.
- **Determinism contract** (ADR-0014): `-ffp-contract=off`, bit-identical round-trip tests, byte-identical golden files.
- **Headless-first testing** (ADR-0017): the full UI suite runs under Xvfb in CI.
- **Toolchain contract**: warning audits reproduce only against gcc 11.4 / clang 14, the CI compilers.

### B-Rep kernel (Phase D, steps a–c)
- **ADR-0021 — topology data structure**: radial-edge entity set (Vertex/Edge/CoEdge/Loop/Face/Shell/Solid/BRepBody), per-body ID scheme, non-owning radial-edge ownership, `link_radial_edges()` post-pass, Euler invariant (χ = V − E + F = 2), loop closure check.
- **ADR-0022 — query operators**: `faces_around_edge`, `edges_around_vertex`, `faces_around_vertex`, `opposite_coedge`, `is_closed_manifold`, `wireframe_edges`, `vertex_valence`. Plus `make_tetrahedron` as the second canonical closed-solid case. Factories now produce consistently oriented shells (every edge has opposite coedge orientations).
- **ADR-0023 — seam wires + boolean intersect**: `make_sphere` (2V/1E/1F, seam edge used twice by the single face) and `make_cylinder` (4V/5E/3F, seam edge on the lateral face) are now genuine closed manifolds. `bool_intersect` on convex polyhedra via Sutherland-Hodgman clipping with deterministic grid-snapped vertex welding (1e-6 resolution, integer keys, order-independent).

## CI matrix (all green on `main`)

- GCC 11 debug with AddressSanitizer (C++ only — ASan extension module can't be imported by a plain `python3`)
- GCC 11 release
- Clang 14

`fail-fast` is off: one red job never hides the others. The matrix is the diagnosis tool.

## Known limitations

- `bool_union` / `bool_subtract` throw `std::runtime_error` (Phase D step (c+)).
- Torus B-Rep factory not yet implemented (requires two seam wires — deferred).
- Surface-surface intersection curves not implemented (deferred to a later step).
- Software GL only in Codespaces (`LIBGL_ALWAYS_SOFTWARE=1`); hardware GL works locally.
- GIF demo not yet embedded in README — the `scripts/record_demo.py` recorder is included in this release; the GIF itself lands with the first Codespaces run.

## Architecture decisions recorded (ADR corpus)

ADR-0001 through ADR-0023 in `docs/adr/`. See README for the full table.

## How to try it

Open in GitHub Codespaces and run `bash scripts/start_codespaces.sh`. Or build locally — see README.

```bash
git clone https://github.com/MarioW98/CAD_zero.git
cd CAD_zero
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release
```

## How to record the demo GIF

```bash
# After starting the Codespace app (bash scripts/start_codespaces.sh),
# in a separate terminal:
python3 scripts/record_demo.py
# Produces docs/media/demo.gif (30–60s, ≤5 MB)
```

## What's next

- **Phase D step (c+)** — `bool_union` / `bool_subtract` via polygon arrangement.
- **Phase E** — SDF ↔ B-Rep bridge (SDF CSG results converted to B-Rep topology).
- **Phase F** — modeling: feature history, sketcher, persistent naming (ADR-0005).
- **Phase H** — STEP AP203 MVP (ADR-0010).
