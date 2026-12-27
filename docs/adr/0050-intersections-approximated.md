# ADR-0050 — Intersections: from analytic refusal to declared-error approximation (i → ii)

- **Status**: accepted (the imposed frame's step 2, the commitente's
  order; the human review stays the patch's gate)
- **Date**: 2026-12-27
- **Step**: S10 — the frame's step 2: the first concrete consumer of
  the spline vocabulary (ADR-0049)
- **Base**: 6976ed2 (S09, the vocabulary LANDED)

## Contesto

The analytic vocabulary cannot represent the section ellipse of the
oblique plane×cylinder case exactly: in the cylinder's own (u,v)
domain the p-curve is the SINUSOID v(θ) — typed in neither {Line2,
Circle2, Arc2} (the both-domain criterion, ADR-0033 D1.1; the table's
own header says it: «the oblique plane×cylinder is its G1 instance»).
The options on the record since ADR-0033's acceptance:

- **(i)** refuse the non-exactly-representable cases by name — the
  wall, the accepted boundary since 2026-10-26;
- **(ii)** solve them with spline approximation at DECLARED error
  within the geometric tolerance, using BSpline2/BSpline3 — the
  registered priced candidate with its entry criterion: «a real case
  demanded by an author body».

The criterion FIRED: the imposed frame (2026-12-27) orders the
consumption — ADR-0049's vocabulary is landed and reviewed, and the
oblique plane×cylinder is the frame's own poster child. S09 was the
gate of everything; this is the first consumer.

The S09 lesson is already on the record and is LAW here: the p-curve's
parameter is the DOMAIN COORDINATE (`interpolate_at`, never the
chord-length door, which re-parameters — the 2.6e-02 that taught it).

## Decision

**i → ii.** The SSI table's plane×cylinder entry stops refusing the
oblique class and ANSWERS it:

- the EXACT section γ(θ) is DERIVED in closed form (the frame is the
  CYLINDER's own: γ(θ) = o + R·(cos θ·u₁ + sin θ·u₂) + v(θ)·d̂ with
  v(θ) = −((o−p₀)·n + R·cos θ·(u₁·n) + R·sin θ·(u₂·n))/(d̂·n), the
  oblique condition 0 < |d̂·n| < 1);
- the 3D curve is a PERIODIC cubic BSpline3 fitted to γ on the
  uniform θ grid, doubling the control count from 8 until the
  INDEPENDENT witness grid (3× the samples, half-step offset)
  measures ε ≤ 1e-7 mm, cap 512 — the cap hit is a LOUD failure by
  name, never a silent almost;
- the p-curves are PERIODIC cubic BSpline2s in BOTH domains, same
  method, same witness: the cylinder's (u = θ, v = v(θ)) and the
  plane's own (u,v) frame — the S09 parameter law, the domain
  coordinate is the parameter;
- the answer rides the SAME `SsiResult` the solved entries already
  return: `SsiCurve::Kind::Spline` (a new kind of the SAME type —
  no new result type), the p-curves beside the typed ones in
  `SsiDomainAnswer`, the declared ε IN the answer next to the
  measured witness number, and the provenance honest:
  `approximated(ε)` — never laundered as exact.

The EXACT dispositions of the pair stay UNTOUCHED and first in the
dispatch: ⊥ axis = the circle (the subtract's own landed entry
answers it elsewhere; the table's route stays), ∥ axis = the line
pair (the boolean's class — the table's general dispatch for it
arrives with the booleans, unit 2's step, unchanged). Only the
OBLIQUE class moves from wall to answer.

The subtract's own `Kind::Oblique` (its G1 authoring gate) is NOT
this ADR's consumer: the boolean's fragment-classification machinery
is the NEXT unit's work. This morso changes its COMMENT (the
"REFUSED (G3's splines)" cell is now false) and nothing else.

## Conseguenze

- No geometrically well-posed case of this pair remains refused for
  lack of exact representation: the oblique section answers, with
  its error declared and measured.
- Every approximated result declares its measured maximum error
  (ε ≤ 1e-7 mm, the witness grid's own number, printed in the test
  log); the provenance carries it — the honesty chain intact.
- The refusal-rate baseline (step 3's corpus) measures THIS
  behavior: the oblique class answered, the quartic classes still
  the wall.
- The tolerance: 1e-7 mm — the prompt's 1e-7 m scaled to the
  kernel's own millimetre world (the house's `kDefaultLinear` =
  1e-6 mm stays the DECISION tolerance of the bands; the FIT's
  declared error is one order tighter, 1e-7 mm, and the test
  asserts both).
- The periodic door is a NEW seat in the vocabulary (the S09 doors
  are open-curve doors): `interpolate_periodic` (uniform knots,
  the wrap control point) and `fit_periodic_to_tolerance` (8 → …
  → 512, the cap a loud failure) — the closed-curve law the
  ellipse demands, the same ADR-0014 determinism.
- NO-BUMP: the format untouched (v0.11.0); `pcurve.hpp` untouched
  (frozen — the spline p-curves live in the SSI answer, not in
  the authored-loop vocabulary).
