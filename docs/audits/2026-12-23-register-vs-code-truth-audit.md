# 2026-12-23 — The register-vs-code truth audit: the register's claims against the landed tree, the drift cells with their seats, the corrections this bite pays

**Provenance.** Ordered by the maintainer's program (S01, the
truth audit — adapted: the draft is the AI's, the independent
human review stays the gate, pending, never simulated), this
audit is the program's first act — an inventory, not a feature
(the K1 m2 / 2026-11-20 precedents). The tree audited:
**627f3730b5513dfcf2c8831f5af4132ca37a6420** (tip of `main`,
2026-12-17, the commit the register's G6 m6 segment landed on),
the CI's verdict on it riding the CI — the register's own law
quoted below. The local rite on the audited tree, both locally reproducible
columns: **GCC 14.2 (Debian 14.2.0-19) release (RelWithDebInfo,
cmake 4.5.1 + ninja — the sandbox carries no distro cmake; the
compiler is the CI's own series): build 166/166 targets, the
doctest suite 1089/1089 cases, 863,035/863,035 assertions GREEN;
GCC 14.2 debug + ASan/UBSan: build 166/166, ctest 2/2 members
green (the C++ suite 106.34 s, the Python bindings suite under
the preloaded sanitizer, 18.25 s — 124.60 s total), the doctest
count the same 1089/1089, 863,035/863,035; the Python bindings
suite 212 passed, 90 skipped — every skip the declared PySide6
absence (the UI files' own gate), the three GL-bound files
excluded as the CI's own Xvfb step; the three bench binaries run
with their deterministic verdicts green (m8 FNV 9b4cf2007b0bba70,
perf2 659bd58ac53ecb61, perf3 0x69db552465d5c888 — each equal to
its pin); `python3 -m compileall` green under 3.12.** The
corrections of §6 were re-compiled and the suite re-run green on
the corrected tree before the commit (the comment-word edit the
only code-tree touch, the counts unmoved). The clang-19 column,
the Xvfb GL pair (test_ui_navigation.py, test_ui_startup.py,
test_ui_insertion_display.py) and the Python 3.10 floor are the
CI's own: **not reproducible in this sandbox, declared** — they
ride the CI, as the 2026-11-20 audit's Provenance anticipated
for toolchains the local machine lacks. Every line below was
read from the tree or the register, the seat beside it.

## 1. The law, and the method

The register's head carries the law this audit serves
(docs/status/README.md:14-20): "Every push to `main` runs the
full matrix… What follows is what those runs verify, day after
day" — and the register's own precedent, the 2026-11-20 audit's
§6, demonstrated the failure mode: a vetrina sentence can stay
behind the code it describes (its case: the p-curve float32
context while the code was already double — the same defect
class the external audit that motivated S01 named). The method
here is that audit's method, unchanged: every claim read with
its seat; the claim without a seat, or with a dead seat, is a
finding; the finding with a docs remedy is corrected **in this
bite** (the brief's rule 6); the finding whose remedy is code
stays a declared debt, its seat named. The census's law governs
the census's cells (ADR-0041 D1.1, the register's census seat):
every PASS names an existing test that pins what the cell claims;
every dash is a debt with its seat — this audit verifies both
directions, mai silenzio in either.

## 2. The anchors re-confirmed — the thirteen facts, each with its seat

The brief's thirteen verified facts were re-confirmed on this
clone, line by line. None failed; each seat below was opened and
read:

| # | The fact, re-confirmed | The seat, read |
|---|---|---|
| A1 | The p-curve B-Rep vocabulary is double, the per-world static_asserts standing (Line2/Circle2/Arc2 all `Vec2d`/`double`, the sketch's types kept distinct) | `core/brep/include/CAD_0/brep/pcurve.hpp:281-291`; `kPi`/`kTwoPi` double at `:138-139` |
| A2 | SSI = option (i), the table is the wall: typed entries, `Kind::OutOfTable` the refusal record | `core/brep/include/CAD_0/brep/ssi.hpp:5` (the header's own law), `:185` (`OutOfTable  // THE WALL`) |
| A3 | The cone: no writer, no mass closed form ("the cone closed form arrives with its own first writer, registered, none designed today") | `core/brep/src/mass_properties.cpp:1346` |
| A4 | Booleans: convex polyhedra only | `core/brep/src/boolean.cpp:17` ("For convex polyhedra (ADR-0023 §2 constraint)") |
| A5 | The spline vocabulary absent — every wall's remedy ends "await G3's splines" | `core/brep/src/ssi.cpp:407,756,873,1035,1119,1132` |
| A6 | The sketch kernel still float (the authoring world's own) | `core/sdf/include/CAD_0/sdf/sketch_entities.hpp:61-136` (`SDFSample2D::value` float, `Vec2f` bounds, `SketchCircle::radius` float) |
| A7 | Shewchuk AUTHENTIC, vendored: `predicates.c.h` 174,628 bytes + the wrapper (`extern "C"`, the 1996 adaptive revision, `test_predicate_adaptive.cpp` named in the wrapper's contract) | `core/math/src/predicate.cpp:1-20`; `third_party/robust_predicates/` |
| A8 | xsimd real — the batch kernels' file is the PERF 3 audit's own closure narrative, the bit-identity law written at the top | `core/sdf/src/batch_kernels.cpp:1-30` |
| A9 | oneTBB off-by-default but real and compiling | `CMakeLists.txt:60-74` (the option's own comment block) |
| A10 | The native format at v0.9.0, the golden chain v0_1→v0_9 whole | `core/io/include/CAD_0/io/native.hpp:184` (`kNativeVersion{0, 9, 0}`), the migrator list at `:186-196`; `tests/golden/` (9 files); `tests/unit/io/test_native.cpp:251` (the v0_9 golden), `:557-559` (the version pin) |
| A11 | The census: ellipsoid the first complete row (7 PASS); the plane/cyl/torus degenerates PASS (cohort 2, 2026-11-17); the cone five dashes | `docs/status/README.md:292-671` (the census section), the table at `:327-334` |
| A12 | CI: subject-lint, python-3-10-floor, matrix [linux-gcc-debug ASan/UBSan, linux-gcc-release, linux-clang], the UI pair under Xvfb | `.github/workflows/ci-linux.yml:13` (subject-lint), `:48` (3.10 floor), `:76` (the preset matrix), `:195-201` (Xvfb step) |
| A13 | The subject checker's nine rules, the docstring the derivation | `scripts/check_commit_subject.py:2-60` |

The three gaps an external roadmap cited as open — Shewchuk stub,
xsimd hollow, TBB never compiled — are **STALE, confirmed closed
on this tree** (A7, A8, A9 above, each read at its seat). Not
reopened here: their closure is part of what the CI testifies.

## 3. The register's "What exists" — the claims mapped, the verdict

Each bullet of the register's claims section
(docs/status/README.md:22-160) was read against its named seats.
The verdict per bullet, the seats beside:

- **The SDF side** (:22-32): confirmed. The twist warp's
  ADR-0029 contract is the code's own comment
  (core/sdf/include/CAD_0/sdf/transforms.hpp:209-300 — bounds
  the axis-cylinder, lipschitz the σ(k, r) closed form, sample
  the full chain-rule gradient with the shear term); the
  transforms suite carries the twist contract cases
  (tests/unit/sdf/test_transforms.cpp — the ADR-0029 block at
  :114+). The xsimd claim is batch_kernels.cpp's own header
  (A8). oneTBB's posture is CMakeLists.txt:60-74's own words
  (A9).
- **The B-Rep side** (:34-60): confirmed. The ε_C coplanarity
  gate and the overlay are boolean.cpp's own sections
  (core/brep/src/boolean.cpp:1334-1408, the ADR-0037 D2/D3
  comments at the seats); the P4/P8/P11 goldens and the
  ratifications live in the boolean and crossed tests
  (tests/unit/brep/test_boolean.cpp,
  test_g2_unit2_m3_crossed.cpp); `CAD_0.brep.bool_union` is
  exposed (bindings/python/src/brep_bindings.cpp — the py suite
  test_h2_u5_m2_union_door.py its consumer).
- **The exact kernel — G1 complete** (:62-68): confirmed —
  ADR-0032's own Status ("Implemented (G1 complete, 2026-10-26)")
  and the six unit tests at their seats (test_g1_unit2_pcurves /
  unit3_extrude / unit4_subtract / unit5_mass / unit6_report /
  the data model in test_g1_data_model.cpp).
- **G2 under way, unit 1 of 6 landed** (:69-77): the sentence is
  **stale by arithmetic, not by testimony** — the G row it
  points to (:283) records G2 COMPLETE AND CLICK-TESTED
  (2026-11-08), G5 and G6 landed since. The claims themselves
  (the four typed entries, ssi_query, option (i)) are confirmed
  at ssi.hpp:5/:185 and test_g2_unit1_ssi_table.cpp. The bullet
  is the register speaking of its moment — the cronaca's own
  convention (the section's law at :628-632: "It is history — it
  speaks of its moment") — but it sits in the *claims* section,
  not the cronaca: a finding, §5 F3.
- **Persistent naming** (:79-83): confirmed — ADR-0036
  ("Implemented (H2-u6 complete, 2026-11-01)"), the four
  resolver tests at their seats (test_h2_u6_m2…m6).
- **The SDF → B-Rep bridge** (:84-113): confirmed — the winding
  number and the BVH hierarchy are ADR-0035 D2.4/D2.5's derived
  bands, the tests test_bridge.cpp and test_h2_u4_m2_bvh.cpp
  (the bound-conformance and classification-invariance cases
  read at :229-289), the ε_w hooks in
  core/bridge/include/CAD_0/bridge/detail/winding_test_hooks.hpp.
- **The desktop app** (:115-139): confirmed at the workbench
  seats — the fillet/chamfer dialogs and the report module are
  the app files (app/src/CAD_0/ui/fillet_dialog.py,
  chamfer_dialog.py, main_window.py), the py workbench suites
  their consumers (test_ui_fillet_workbench.py,
  test_ui_chamfer_workbench.py — both in the 90 PySide6-declared
  skips here, their green the CI's Xvfb/PySide6 column's own).
  The insertions' c_void_p road and the batched viewport are the
  2026-11-13 correttiva's, the register's own record (:120-139)
  and test_ui_insertion_display.py's file — the GL half rides
  the CI here, declared.
- **The native format bullet says v0.6.0** (:146): **STALE — the
  finding F1 below.** The code is at v0.9.0 (A10); the G row
  records the v0.7 (ellipsoid, K1 m3), v0.8 (G5 m5) and v0.9
  (G6 m5, 2026-11-19) bumps, each with its golden and its
  additivity law. The bullet's *laws* (recipes the source of
  truth, atomic save, the v0.4/v0.5 doors) are confirmed at
  native.hpp:184-200 — the version CELL alone is five minors
  behind.
- **The benchmark verdicts** (:160-204): confirmed — the three
  targets are in the default graph (CMakeLists.txt:56 the REAL
  option, tests/CMakeLists.txt:235 the guard), the deterministic
  verdicts ran green in this sandbox's rite (Provenance), the
  workflow's own step at ci-linux.yml:141-146.

## 4. The census — every PASS cell's test read, the dashes' seats confirmed

The census table (:327-334) counts **36 PASS / 6 dashes over 42
cells** — the count re-derived from the table itself (4 complete
rows of 7 = 28, plus sphere 6/7, cone 2/7 — 36 PASS; the sphere's
serialization + the cone's five = 6 dashes): **the register's
arithmetic is exact.** Each PASS cell's named test exists and
pins the cell's claim:

- **Plane/Cylinder/Torus/Ellipsoid rows** — the named tests all
  present: test_analytic_surfaces.cpp (the frame/chirality
  guards), test_g1_unit5_mass.cpp (the planar and cylindrical
  goldens), test_g2_unit1_ssi_table.cpp (the typed rows and the
  walls), test_g2_u3_m3_toroidal.cpp (the toroidal mass — the
  pinned numbers 0.046842996386064 / 6.775059758517764 read at
  the file's :25-26, :394-404), test_k1_m3_ellipsoid.cpp (the
  first complete row — V = 0.375π = 1.1780972450961724, I_z =
  0.2650718801466388, I_x = I_y = 0.1914408023281280 at 1e-12,
  read at :12-14, :484-504), test_k1_m4_zoo.cpp (cohort 1 — the
  fuzz digest 0x6d4ae0b321409188 pinned at :1673),
  test_k1_cohort2_consumer_zoo.cpp (cohort 2 — 584f94508c0d5a1c
  at :1601), test_native.cpp (the serialization goldens).
- **The sphere's degenerates PASS** — cohort 1's seven query
  pairs, the zoo suite's own cases; confirmed.
- **The sphere's serialization DASH** — confirmed at every seat
  the register names: the builder registry's "sphere" constructs
  the SDF body (core/scene/include/CAD_0/scene/builders.hpp:117-
  120 — `sdf::make_sphere`, the faceted world's own), the brep
  module ships make_box, make_prism, make_ellipsoid and NOT
  make_sphere (bindings/python/src/brep_bindings.cpp:501-612),
  so the exact sphere's faces never ride the file. The dash is
  honest — the debt stands, its consumer priced.
- **The cone's five dashes** — confirmed: no birth site exists
  (`ConeSurface` appears in core/brep/src/ only at ssi.cpp:203,
  the SSI visitor's registered record — re-anchoring and
  registration, never birth); the mass refusal names the closed
  form's absence (A3); the SSI row 8 mathematics registered and
  unreachable; nothing to serialize. The row is the
  discrimination the census was built to demonstrate.

The five K-metrics' pinned digests are the tests' own constants
— the zoo's 0x6d4ae0b321409188 (test_k1_m4_zoo.cpp:1673), the
cohort-2 hash 584f94508c0d5a1c
(test_k1_cohort2_consumer_zoo.cpp:1601), the survival ledger's
0x961ff463edcd8d63 (test_k1_m6_survival_ledger.cpp:1378), the
oracle suite's 0xfc55acb1e6b1ca14
(test_k1_m7_oracle_suite.cpp:1078) — each read at its line, each
green in this rite's 1089/1089. The chains metric's seat
(chain-5 the pinned baseline, N>5 the open axis) is
test_k1_m5_chain_gate.cpp:225's own TEST_CASE. The consumption
suite is where the register says (test_k1_closure_consumption.cpp).

## 5. The findings — said, not hidden, each with its seat and its remedy

**F1 — THE REGISTER'S OWN VERSION CELL (docs/status/README.md:146).**
The claims bullet opens "**The native format** `.CAD_0`
**v0.6.0**" while the code speaks 0.9.0
(core/io/include/CAD_0/io/native.hpp:184), the goldens walk to
native_v0_9_0.CAD_0 and the G row records all three later bumps.
Cause: the bullet was last touched at the v0.6 landing (ADR-0039
D6, the rebased one) and the subsequent bumps edited the G row,
the census and the ADRs — never this bullet. This is the
register falling behind the code *inside the register itself*,
the exact disease S01 exists to cure. Remedy: **docs, this bite**
— the cell corrected to v0.9.0 with the bump seats named, the
laws untouched.

**F2 — THE VETRINA'S THREE CELLS (README.md:18, :184;
CONTRIBUTING.md:85).** The README's migration chain quotes
"(v0.1.0 → v0.2.0 → v0.3.0 → v0.4.0)" (:18) and the Save line
says "(v0.4.0 —" (:184); CONTRIBUTING's two-axes table — the
document whose whole purpose is to be the single source of the
axes' speech — says the format axis "today" is v0.4.0 (:85).
The tree is at v0.9.0 (A10). Cause: the 2026-11-20 audit's §6
found these same cells (its items 2 and 3) and prescribed the
correction as **its own m5 bite — "their own bite, never
silent"** — and that bite never landed: `git log --since=2026-11-20
-- README.md CONTRIBUTING.md` is EMPTY. The precedent audit's
finding is re-confirmed verbatim, and its un-landed remedy is
itself a finding: an audit that prescribes a correction nobody
pays is how the register learned to drift. Remedy: **docs, this
bite** — all three cells corrected, the debt to the 2026-11-20
audit's m5 paid here with its provenance named.

**F3 — THE VETRINA'S STATUS BLOCK (README.md:12).** The three-line
status says the **fillet** "(G2 units 2–6)" and "the sketcher's
constraint solver" do **not** exist yet. The register and the
ADRs testify both landed: the fillet's exit PASSED 2026-11-08
(ADR-0039, "Implemented (G2-u3 complete, 2026-11-08)"; the
register's G row's own closure), the solver's whole arc LANDED
(ADR-0040 accepted; the register's own "not exists" section at
:254-259 records the arc closed — the vetrina contradicting the
register it links to on the same page). This too is the
2026-11-20 audit's §6 item 1, re-confirmed verbatim, its m5
remedy un-landed. Remedy: **docs, this bite** — the two stale
names removed from the "does not exist yet" sentence; the true
not-yet list (patterns, STEP, G3 free surfaces) untouched.

**F4 — THE CLAIMS BULLET'S ARITHMETIC (docs/status/README.md:69).**
"G2 under way… unit 1 of 6 landed" — the G row says G2 COMPLETE
(2026-11-08), G5 complete (2026-11-15), G6 complete (2026-12-15,
the tip's own commit). Every claim the bullet makes about unit 1
is true and seated; the sentence's frame is a month and two
campaigns behind. Cause: the claims section was written at the
G2 opening and the morsi that closed G2/G5/G6 edited the rows,
the ADRs and the census — the claims bullet kept its opening-day
frame. Remedy: **docs, this bite** — the frame corrected to the
rows' own verdict (the fillet and the extended booleans moved to
the "exists" side of the ledger, the truth the G row already
speaks), no claim added that a row does not testify.

**F5 — THE TEST COMMENT (tests/unit/brep/test_k1_closure_consumption.cpp:33).**
The serialization case's comment says "the recipe scene saved in
v0.7.0" while the code saves at the CURRENT version (0.9.0) and
the test is version-independent and green — the 2026-11-20
audit's §6 item 4, re-confirmed verbatim. Remedy: **docs-prose
inside a test file** — the comment alone; no test line, no
golden, no behavior touched (the brief's rule 1 honored: the
comment is prose, the correction is a one-word cell the suite
never reads).

**F6 — DECLARED, NOT CORRECTED (the debts whose remedy is not docs).**
The census's six dashes stand confirmed honest (§4) — the
sphere's serialization and the cone's five are registered debts
with seated consumers, not findings of this audit; the G row's
honest gaps (the delete-undo's non-re-run, the Phase F seat)
stand as registered. The claims bullet's "G2 under way" frame
(F4) and the CHANGELOG's "What's next" (CHANGELOG.md:97-101 —
still listing Phase D step (c+), Phase E, Phase F as next while
the register records D/E/F done at their rows) share a cause:
**no gate ties the vetrina's snapshot sentences to the
register's verdicts.** The CHANGELOG is the alpha's frozen
release note (its own header: the v0.1.0-alpha of 2026-10-15) —
left untouched here as history, its staleness recorded in this
finding rather than edited: the 2026-11-20 precedent's proposed
cheap gate (a test that reads kNativeVersion and refuses the
stale version sentence) remains the registered remedy, a code
bite, not this docs bite's.

**The count:** six findings — four corrected in this bite (F1,
F2, F3, F4, F5: all docs cells), one declared with its remedy
seated in code (F6's gate, beside the census's six registered
dashes the audit re-confirmed honest). No claim of the register
was found false at its seat; every false cell found was a
version or a frame — the drift class the external audit
demonstrated, caught here at five seats before it could age
further.

## 6. The corrections this bite pays — the diff, cell by cell

Docs-only, per the brief's contract: no source, no test line, no
golden. `git status --porcelain tests/golden/` stays empty; the
only test-file touch is F5's comment word. The cells:

1. `docs/status/README.md:146` — "v0.6.0" → "v0.9.0", the bullet's
   bump-provenance updated to name the v0.7 (ADR-0042 D6), v0.8
   (ADR-0043 D6.5) and v0.9 (ADR-0045 D7.2) seats the G row
   already records, the laws of the bullet untouched.
2. `README.md:18` — the migration chain completed:
   "(v0.1.0 → v0.2.0 → … → v0.9.0)" with the chain's full
   arithmetic, the two-axes sentence untouched.
3. `README.md:184` — "(v0.4.0 —" → "(v0.9.0 —".
4. `README.md:12` — the two stale not-yet names (the fillet, the
   solver) removed; the sentence's remaining not-yet list
   (patterns, STEP, G3) is the register's own.
5. `CONTRIBUTING.md:85` — the format axis's "today" cell:
   "v0.4.0" → "v0.9.0". The axis's spoken-by column already
   names the right sources (kNativeVersion, the ADR-0007 series,
   the migrator chain, the goldens) — the cell now agrees with
   them.
6. `docs/status/README.md:69` — the G2 bullet's frame: "under
   way, unit 1 of 6" → the completed verdict the G row
   testifies, the unit-1 claims kept verbatim as the landed
   record they are.
7. `tests/unit/brep/test_k1_closure_consumption.cpp:33` — the
   stale comment's "v0.7.0" read corrected to the
   current-version truth (the comment's prose, the test's
   behavior untouched — the suite green before and after, the
   1089/1089 of this rite the proof).

## 7. What this audit does NOT claim

The independent human review S01 gates on is **pending** — this
document is the AI-draft the brief declares, never the review
itself. The CI's verdict on the tip (its three columns, the
Xvfb pair, the 3.10 floor, the subject lint) is the CI's own
testimony — this audit's local rite reproduced the columns the
sandbox permits (Provenance) and declares the rest. No number in
this document was computed rather than read: every constant is
the tree's own, read at its seat; every count was re-derived
from the table or the suite output it cites. The next phase's
prompts (S04's corpus and differential oracle) will cite the
seats verified here; where this draft is wrong, the review's
verdict is the authority, and the correction lands as its own
bite — never silent, as the house requires.

---

*This audit claims nothing the tree does not testify. Every
finding above was read from the tree or the register with the
seat beside it; the locally reproducible rite columns ran green
on the audited commit before a word was written, and the cells
this bite corrects are the drift the register itself taught the
house to hunt.*
