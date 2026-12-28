# ADR-0051 — The offline oracle: OCCT measures, CAD_0 reads dumps (the S11 baseline)

- **Status**: accepted (the imposed frame's step 3, the commitente's
  order; the human review stays the patch's gate — the baseline is
  REGISTERED, its numbers and its corpus await that review)
- **Date**: 2026-12-28
- **Step**: S11 — the frame's step 3: a real STEP corpus + OCCT as the
  offline oracle — the refusal rate on real pieces
- **Base**: 1a7ae94 (S10 correttivo, the suite at 1117/1117)

## Contesto

The 42/42 census and the whole synthetic suite measure the kernel
against fixtures the kernel's own authors wrote. The product question
stayed open: **on real pieces, which fraction of the adjacent surface
pairs does the table refuse today?** Nobody knew. The imposed frame
(2026-12-27) orders this step before any reader or writer exists:
measure first, decide after.

## Decision

**OCCT is the offline oracle — an instrument, never a dependency.**

- OCCT (LGPL-2.1 + exception) is used ONLY as a tool the developer
  runs on their own machine (`scripts/occt_oracle/oracle.py`, OCCT
  through its Python bindings, `pip install cadquery-ocp`). It is not
  linked, not vendored, not built, not installed in CI; no OCCT header
  or symbol exists anywhere under `core/` or `bindings/`; the CI runs
  without it. ADR-0003's whitelist is untouched: "no linkage, no
  vendoring" holds — an instrument that writes data files is neither.
- **The dumps are data.** The oracle writes one versioned JSON per
  part (`tests/corpus/oracle/`, `dump_version` 1): the surfaces typed
  in the kernel's vocabulary, every pair of distinct surfaces that
  shares an edge, the shared edge's 3D curve as OCCT reads it, the
  units normalized to the kernel's millimetre world, the oracle's own
  accuracy on the record (`occt_version`, `edge_tolerance`,
  `on_surface_residual`). Two regenerations on one machine with one
  OCCT produce identical bytes (`oracle.py --verify`).
- **CAD_0 reads no STEP file in S11.** The reader is step 4; the
  harness's only input is the dump.
- **The baseline measures, never repairs.** Every surface pair gets
  one trinary verdict — PASS within the kernel's 1e-7 mm band,
  REJECT by name (the non-kernel surface kinds, the public API's
  placement gaps, the table's walls with their registered owners), or
  FAIL (silence, beyond the band, a crash) — and the refusal map is
  the datum the human review will use to decide the priorities. Seeing
  a refusal and "fixing it" is out of scope here; a gap of the public
  API is recorded by name, never patched in `core/` (zero diff there).

The decisions the execution took, declared:

- **The oracle curve is the STEP edge's 3D curve**, not an
  OCCT-computed intersection: `GeomAPI_IntSS` was measured on the
  corpus and loses real intersections (no curve for cone×cylinder,
  cone×cone, cylinder×torus and sphere×sphere pairs that demonstrably
  share an edge). The edge curve is exact to ~1e-14 mm wherever the
  writing system stored a conic, and declares its own tolerance
  (1e-5 mm) where it stored a B-spline: the residual field is the
  discriminator.
- **Conic edges are stored by their exact parameters** plus three
  OCCT witness points; the harness evaluates them at 513 uniform
  parameter samples and checks its evaluation against the witnesses at
  1e-9 mm. Every other edge carries 513 OCCT samples. (A corpus of
  sampled conics alone would exceed 100 MB of JSON.)
- **The unit is the surface pair**, deduplicated by parameters: two
  faces on one surface (a split face) are not a surface pair.
- **The corpus** is the NIST MBE PMI test cases (public domain, US
  Government work, byte-identical to the NIST archive, every file's
  sha256 in the manifest): the parts whose dump fits 1 MB enter — 12
  parts, 4,956 surface pairs; the three above the budget are listed
  as deferred, regenerable on demand.
- **The surfaces are presented through their public classes** at the
  oracle's placement, the faces seam-only (the frame-budget refusals
  are an authoring property the dump does not carry — not measured),
  with the real axial extent authored as the cylinder faces' v-window
  (the table's line-pair entries read it, and a real face always has
  one).

## Conseguenze

- The baseline `tests/corpus/report/baseline_v1.md` is WRITTEN by the
  harness and READ by the TU: the suite asserts that the committed
  report is the one the current kernel produces (twice identically,
  ADR-0014), never that the rate is a given number. A kernel change
  that moves a verdict turns the TU red until a new baseline version
  is written — the rate is a product datum.
- The map, for the review to prioritize (v1, 4,956 pairs; the
  families below partition the 4,764 REJECTs — the report's rows are
  the authority): REJECT 96.13 % — the largest rows: 2,238
  cylinder×plane ⊥/∥ (owner: the exact subtract), 1,333 plane×plane
  (owner: the polygon booleans), 464 API placement gaps (316
  cylinders on oblique axes, 128 cones on axis Z, …), 394 toroidal
  rows (owner: the fillet unit), 98 cylinder×cylinder (the quartic
  classes, unequal radii, the axis-X placement), 92 cone pairs, 76
  non-kernel surfaces, 69 cylinder×sphere (the axis-X cylinder
  placement, which the table's reader does not visit — the corpus
  holds no non-coaxial pair); the table ANSWERS 192 pairs (3.87 %)
  and 181 of them PASS (140
  cylinder×sphere tangent circles, 26 plane×cone ⊥ axis, 13 oblique
  plane×cylinder splines, 2 plane×sphere); the 11 FAILs all sit on
  CTC-04's inexact B-spline edges (residual 2.5e-6–1.3e-5 mm, beyond
  the band): the oracle's noise, not the kernel's.
- The API's placement gaps are now numbers: a cylinder on an oblique
  axis, a cone on any axis but +Y, a torus off Y/Z. What to do about
  them is the review's decision, not this step's.
- The parts carry CRLF line endings, as the NIST archive wrote them:
  a patch that carries them must be applied with `git am --keep-cr`
  (or `am.keepcr`), because git strips the CRs from a patch body by
  default — the first landing lost them on all three CI columns, and
  the suite's sha256 check was the guard that said so. A patch may
  instead carry the parts as binary diffs, which no CR rule touches.
- NO-BUMP: the format untouched (v0.11.0); `core/` untouched;
  `pcurve.hpp` untouched (frozen).
