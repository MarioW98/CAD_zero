# ADR-0049 — The spline vocabulary — BSpline2/BSpline3, eval and fitting at declared error, the imposed frame's gate (S09)

- **Status**: proposed (AI-draft — the human review stays the gate, the
  frame's own law: every step dies in the register as LANDED only after
  the maintainer has looked at the patch)
- **Date**: 2026-12-27
- **Step**: S09 — the imposed frame's step 1 (the vocabulary is the gate
  of steps 2-5)
- **Base**: `6074e9a` (main, 2026-12-26 — K1 m12)

## Context

The commitente's critique, accepted whole and turned into law: «stiamo
completando la nicchia analitica invece di affrontare i problemi e
progredire». The 42/42 census and the option-(i) wall are a milestone
INSIDE the analytic niche, not toward an NX/CGM-class product. The
imposed frame orders five steps, and the first is this one: the spline
vocabulary (BSpline2/BSpline3, eval and fitting at declared error) —
the gate of everything else.

Why the gate: every following step is blocked by the same wall. The
oblique plane×cylinder section is an ellipse in space and a sinusoid in
the cylinder's domain — «typed in neither domain» (ssi.hpp:23-25, the
both-domain criterion; ssi.cpp:1009-1013, the ellipsoid's own refusal;
subtract.hpp:18, the table's «REFUSED (G3's splines)» cell). The
general intersection curve is «a spline» and enters «only at G3 with
[its] own daughter ADR; the data model reserves the slot (the
`SurfaceGeometry` hierarchy is open) without implementing it»
(ADR-0031:598-604) — and ADR-0031:770-776 already wrote the strategy:
«parameter-domain arrangement via the 2D kernel machinery, Bezier-form
operations for stability, Bezier clipping for intersections, Layer-2
tolerance on every trimmed entity — Farouki 1991 on Bernstein-form
conditioning». Step 2 (option i → ii) needs the honest-approximated
p-curve citizen; step 4 (STEP AP203) is NURBS-dominated. Without a
non-analytic curve/surface vocabulary there is no language to write
the answer in.

The current vocabulary is analytic-only, header-only (A1/A2):
`LineCurve`, `CircleCurve`, `EllipseCurve` (curve.hpp:25,62,119) and
the 2D mirror `{Line2, Circle2, Arc2}` (pcurve.hpp:105,110,116). Every
«spline» mention in the code is refusal prose, six seats
(ssi.cpp:428,878,995,1157,1241,1254; subtract.hpp:18,351,2255;
extrude.hpp:412) — this ADR is the daughter the prose keeps naming.

**NO-BUMP, declared once, whole**: the vocabulary touches NO format
seat — no node kind, no recipe, no field. It lives in `core/brep` as
header + TU, exactly like the analytic curves. `kNativeVersion` stays
{0, 11, 0}; if the diff touches `native.hpp`/`native.cpp`/
`tests/golden/`, the morso is off the road.

**The tessellator's debit, declared**: the S08 watertight-tessellator
morso (ADR draft received, never landed — `origin/main` still at
`6074e9a`) is NOT consumed here. The imposed frame drops it below the
five steps; its four live seats stay registered. This morso touches
only `bspline.hpp`, its TU, the CMakeLists line, the ADR, the
register — no tessellate.cpp, no bridge seat.

## Decision

### D1 — The form: RATIONAL homogeneous B-splines (the price counted)

The vocabulary is **rational**: each control point carries a weight w >
0, evaluated homogeneously (projective control points, one division
at the end). The alternative (non-rational, w ≡ 1) was priced and
loses on the frame's own steps:

- **Conic-exactness**: the frame's step-2 poster child — the oblique
  plane×cylinder section — is an ELLIPSE in space and a SINUSOID in
  the cylinder's (u,v) domain. A non-rational spline reproduces a
  circle/ellipse only approximately (error decays with degree and
  knot count, never zero — a degree-p polynomial parametrization of a
  circle does not exist); the rational form reproduces conics
  EXACTLY at degree 2 (the quarter-arc: weights 1, √2/2, 1, Farouki
  Rajan 1988). STEP AP203 (step 4) is NURBS-dominated: a
  non-rational vocabulary would re-approximate every imported
  rational curve — error on top of error, the exact world's own
  value inverted.
- **The price paid, counted**: weights are one more array (n
  doubles), one division per evaluation, and the derivative formulas
  carry the weight quotient (D2). The homogeneous evaluation keeps
  the conditioning: the projective point is a B-spline in the SAME
  basis, divided once at the end — Farouki's own recommended form.
  Fitting with error declared (D3) fits the NON-rational case by
  default (w = 1, the LSQ system stays linear) and lifts to rational
  ONLY where conic exactness is demanded — the TU pins both.

**BSpline2** (the 2D domain citizen, the future option-(ii) p-curves)
and **BSpline3** (space, the future intersection curves and STEP
payloads) share ONE implementation: a single `BSplineT<Vec>` template
over the vector type, two thin aliases — the 2D/3D duplication the
analytic vocabulary already avoids (curve.hpp's classes differ only
in their formulas, not their contract).

### D2 — The eval: de Boor with the derivative by degree elevation, no fp-contract

- `evaluate(t)`: de Boor's algorithm on the homogeneous control
  points (w·P, w), the affine answer = projective/last-coordinate —
  ONE division. The knot span search is binary (the knot vector is
  non-decreasing by construction, validated once).
- `derivative(t)`: the hodograph of the homogeneous spline, divided
  by the weight's own value — the derivative of the rational
  quotient carried exactly: for P(t) = A(t)/w(t) with A = Σ Ni·w·P,
  P' = (A'·w − A·w')/w². The hodograph is a spline of degree p−1
  with control points p·(w_{i+1}P_{i+1} − w_iP_i)/(u_{i+p+1} −
  u_{i+1}) — same basis machinery, no new algorithm.
- `tangent(t)`: the derivative, normalized (curve.hpp's own
  contract, tangent is unit).
- **Determinism**: the arithmetic follows ADR-0014 — no fused
  multiply-add (the build's `-ffp-contract=off` is the project's own
  flag), one evaluation order, the same t twice gives bit-identical
  doubles. The de Boor recursion's evaluation order is fixed in the
  code (loop bounds written as constants of the degree, not
  data-dependent), so the digest law (D4's TU) holds.

### D3 — The fitting: interpolation and LSQ, the error declared as Tolerance

Three doors, one error discipline (A4b: the tolerance is the NAME of
the error, `Tolerance` first-class — `kDefaultLinear` exists, and the
fitting takes its own explicit tolerance, ignoring it is a logic
error):

1. **`interpolate(points, degree)`** — global interpolation, the
   classical Piegl–Tiller recipe: chord-length parameterization of
   the samples, averaged Schoenberg knots, ONE linear solve for the
   control points (banded Gaussian elimination, no library — the
   basis' local support keeps the matrix banded, bandwidth p+1). The
   solve is deterministic (fixed pivoting: partial pivoting by
   magnitude, ties broken by index — the ADR-0014 law).
2. **`fit_lsq(points, params, degree, n_ctrl)`** — least squares on
   a FIXED parameter grid, the normal equations on the banded
   Gram matrix, solved with the same banded elimination. The
   residual (the fitting error) is RETURNED, never swallowed.
3. **`fit_to_tolerance(oracle, t0, t1, Tolerance)`** — the adaptive
   door: sample the oracle, interpolate, MEASURE max/mean/RMS error
   against the oracle on a dense independent grid, REFINE (knot
   insertion at the worst-error parameter, bisecting the span) until
  the measured error ≤ T, or REFUSE BY NAME when the refinement
   budget is exhausted: «fit_to_tolerance: the declared tolerance T
   was not met after N refinement passes (max error E > T) — the
   oracle is not spline-representable at this budget». The refusal
   is a recorded answer, not a missing one — the house's own law,
   never a silent wrong spline.

### D4 — The error and its measure: declared, measured, PRINTED

Every fit declares its tolerance; the TU MEASURES the error against
an independent oracle (the analytic curves themselves — A1:
`CircleCurve`, `EllipseCurve` as ground truth) on a grid the fit
never saw (3× the samples, offset), and PRINTS max/mean/RMS in the
log. The claim is «error ≤ T», the check is `≤` — verde o rosso,
niente «quasi» (the frame's binary law). The determinism digest: N
evaluations of the same parameter list → ONE FNV-1a digest of the
bit-patterns (the B4.5 mold), the same t list run twice → identical
digests.

### D5 — The price counted BEFORE (ADR-0041 D3)

| Seat | Units | Files |
|---|---|---|
| The vocabulary | 1 header: `BSplineT` template + `BSpline2`/`BSpline3` aliases, eval/de Boor, derivative/hodograph, tangent, degree, knots, weights, control points accessors, validation (weights > 0, non-decreasing knots, degree < n_ctrl), `interpolate`, `fit_lsq`, `fit_to_tolerance`, `sample` | `core/brep/include/CAD_0/brep/bspline.hpp` (new, header-only — curve.hpp's own style) |
| The TU | 1 file, 7 cases: S9.1 the degenerate degree-1 line (pinned endpoints), S9.2 the quarter-circle exact at degree 2 (weights 1, √2/2, 1 — the derivation written beside), S9.3 the ellipse exact, S9.4 the sinusoid interpolated (error ≤ T PRINTED max/mean/RMS), S9.5 LSQ with residual returned, S9.6 `fit_to_tolerance` green + the named refusal, S9.7 the determinism digest | `tests/unit/brep/test_s09_bspline.cpp` (new), `tests/CMakeLists.txt` (+1 line) |
| The ADR | this file | `docs/adr/0049-the-spline-vocabulary.md` |
| The register | the imposed-frame row: the five steps quoted, step 1 LANDED with binary ACs, the human review PENDING, the tessellator's debit declared | `docs/status/README.md` |
| The format | ZERO — no-bump | (nothing) |

## Consequences

- The kernel gains its first non-analytic vocabulary: curves in 2D
  and 3D, rational, eval'd stably (de Boor on the homogeneous
  controls), fit at DECLARED error with the named refusal. Step 2
  (option i → ii) has its language: the sinusoid in the cylinder's
  domain becomes writable as a BSpline2, the ellipse-in-space as a
  BSpline3.
- No consumer changes: the analytic world is untouched, the refusal
  prose stays true (those seats die in step 2, not here). The
  `SurfaceGeometry` slot stays reserved — spline SURFACES are step
  2+ (the curve is the language, the surface its consumption).
- The fitting's linear algebra is in-house (banded elimination), no
  new dependency (hard rule 8, ADR-0003's whitelist untouched);
  Farouki/Piegl–Tiller are literature, not linked code.
- The rite: local columns in the sandbox (gcc release, the kernel
  suite, the py suite with PySide6 offscreen); the GL pair, clang-19
  and the 3.10 floor ride the CI. The human review stays PENDING
  until the maintainer looks at the patch — declared, never claimed.
