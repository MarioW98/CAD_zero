# ADR-0052 — The STEP AP203 writer and reader: the kernel's own door (S12)

- **Status**: proposed (the imposed frame's step 4, the commitente's
  order; the human review is the patch's gate — the writer, the reader
  and the corpus cross-check are DRAFTED, never claimed landed)
- **Date**: 2026-12-29
- **Step**: S12 — the frame's step 4: the STEP AP203 writer/reader
- **Base**: 97e501a (S11 correttivo, the suite at 1121/1121)

## Contesto

S11 left the limit on the record: «CAD_0 reads no STEP file in S11: the
reader is step 4». The kernel could measure its refusal rate on the
real corpus only through the oracle's dumps. Step 4 opens the door the
frame ordered: the kernel ingests the pieces itself.

## Decision

**The Part 21 grammar is parsed in house, and nothing but the kernel's
vocabulary passes.**

- **One TU pair in `core/io/`** (`step.hpp` / `step.cpp`): a hand
  written tokenizer over the exchange structure (header and data
  sections, simple and complex entities, typed values, strings with
  doubled quotes, comments, CRLF and LF alike — the bytes are read,
  never normalized), the units chain, the geometry graph (solid →
  shell → faces → bounds → loops → oriented edges → edge curves →
  vertices), and the canonical writer. No new dependency (ADR-0003);
  zero oracle code anywhere in the build (ADR-0051).
- **The reader follows the file, never the oracle.** The length unit
  is the one the solid's own representation context declares (SI_UNIT
  with a prefix, or a CONVERSION_BASED_UNIT through its
  LENGTH_MEASURE_WITH_UNIT), the plane-angle unit likewise (the corpus
  writes its cones' semi-angles in DEGREE); every length is scaled to
  the kernel's millimetre world. The edge's 3D curve is the authority
  (ADR-0051's rule): TRIMMED_CURVE and SURFACE_CURVE / SEAM_CURVE hand
  down their basis curve and the p-curves are never read as truth.
- **The vocabulary, rigid.** Surfaces: the kernel's analytic classes
  only (plane, the cylinder's Y/Z/X placements, the cone narrowing
  along +Y, the sphere, the tori on Y/Z); every other surface entity is
  refused per face, by name. Curves: line, circle, ellipse and the
  B-spline (B_SPLINE_CURVE_WITH_KNOTS, with or without
  RATIONAL_B_SPLINE_CURVE); every other curve entity is refused per
  edge, by name. Assemblies (more than one solid), PMI, colours,
  validation properties and more than one length unit are out: the
  first and the last by a whole-file refusal, the rest among the
  ignored entities (counted). Nothing is silent.
- **A read body is topologically whole and p-curve-free.** The kernel's
  exact path authors p-curves in its own factories; the reader builds
  the vertices, the edges, the faces with their loops and orientations
  and one shell, and carries every edge's 3D curve in its record. A
  face whose surface the public classes cannot place (the API gaps S11
  mapped: cylinders on oblique axes, cones off +Y, tori off Y/Z) is a
  refusal by name, left out of the body; its edges stay.
- **The writer is canonical and deterministic (ADR-0014).** The PDM
  chain of AP203 (CONFIG_CONTROL_DESIGN), one closed shell, one
  MANIFOLD_SOLID_BREP; ids assigned in a stable pass (faces in shell
  order, loops in order, edges and vertices in first-encounter order —
  never a pointer's order), entities emitted in id order in the
  oracle's own spacing, every number through `std::to_chars` (the
  shortest round-trip form, always a real literal), LF line endings, a
  fixed epoch time stamp. The kernel's edges carry p-curves, not 3D
  curves: the writer derives each edge's curve from its first coedge's
  p-curve mapped through its face's surface (a line or a circle, the
  other coedge's derivation cross-checked against it) or takes it from
  the caller (`explicit_curves`: the spline vocabulary at the io level).

The decisions the execution took, declared:

- **The oracle splits some closed edges; the reader keeps the file's
  edge whole.** Its reader cuts an edge closed on itself (the same
  vertex at both ends, a full circle) into halves or quarters — a
  repair of the faces that carry no seam edge; on the corpus it does so
  for 48 of the 310 closed shared edges. The cross-check matches every
  dump pair to a reader edge (the pieces of a split edge to the one
  closed edge, their sweeps tiling its full turn) and counts a split
  edge twice in the family multiset — declared, by name, never a
  reader-side repair.
- **The oracle re-parametrizes closed B-spline edges; the reader keeps
  the file's curve.** It turns a closed B-spline edge into a PERIODIC
  curve, which is the file's curve only when the first `degree` poles
  repeat at its end. On `nist_ftc_10_asme1_rb` five dump pairs (the
  closing pieces of such edges) lie up to 0.0053 mm off the file's
  curve — beyond the oracle's own residual (0.0005 mm). These are the
  cross-check's five NAMED DELTAS over 5,542 pairs; the reader keeps
  the file's curve (the authority).
- **The corpus's inches.** Six of the twelve parts place their solid in
  an INCH context (`CONVERSION_BASED_UNIT('INCH', 2.54 × CENTI.METRE)`);
  the reader declares INCH, factor 25.4, and its inventory matches the
  dumps' millimetre coordinates. The dumps' `units_original` (and the
  manifest's) were read by a text regex — the first SI_UNIT in the
  file — and say MILLI.METRE for five of those parts and CENTI.METRE
  for `nist_ftc_07_asme1_rd`: a metadata defect of S11's record, named
  here; the dumps' coordinates were always millimetres (the oracle
  converts on read) and the dumps stay intact.
- **The faces of a shell-based surface model** that a representation
  carries are listed outside the body, by name (construction faces,
  never taken into the solid); a model no representation lists is an
  orphan, counted among the ignored — the oracle transfers the
  representations' items and nothing else.

## Conseguenze

- The kernel ingests the real pieces itself: the twelve NIST parts are
  read byte for byte, 2,435 faces of which 2,170 are placed into the
  bodies and 265 refused by name (the API placement gaps S11 mapped,
  plus the 21 B-spline surfaces), the surface inventories coincide with
  the dumps on all twelve parts, and 5,537 of the 5,542 dump pairs lie
  within band (the five named deltas above).
- The roundtrip holds on all nine analytic classes (the factory bodies
  plus two synthetic single-face rings for the classes no factory
  authors alone) and on the spline door (a rational quadratic, a
  periodic cubic): surfaces within 1e-12 relative, conic edges within
  1e-9 mm on a 513-point grid, the splines exactly.
- A read body cannot be re-written without the caller's curves: the
  writer derives 3D curves from p-curves the reader does not author.
  That door (the p-curves of a read body) is not S12's.
- `core/` changes are confined to `core/io/` (the new pair and its
  CMake registration linking `CAD_0_brep`); `ssi.cpp`, `bspline.hpp`,
  `analytic.hpp` and `pcurve.hpp` are untouched; the S11 baseline
  numbers do not move.
