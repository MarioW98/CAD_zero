# ADR-0055 — The gesture snaps and authors its own constraints (SK1 m1)

- **Status**: Proposed (AI-draft, 2026-01-01, the human review PENDING; base aa966c0)

## Context

A gesture wrote the pointer's raw values: the suggestions were offers behind Shift, and a chain's joints held by VALUE alone.

## Decision

`infer_gesture` (core/sdf/sketch_inference.hpp) is PURE: the typed
entities and the gesture give the entities, their chain, the admitted
constraints, the declined proposals and the words. The snap's reach is
the DISPLAY world's — 8 px to a notable point, a 2° band to an axis —
never the solver's ε (ADR-0035 D2). A point on an ENDPOINT authors the
coincidence, PRE-ADMITTED at the gesture; a redundant one is declined
with the admission's words. Centres, midpoints, quadrants and the H/V
band snap VALUES only — no vocabulary row (ADR-0040 D1); each is
declined and named. Ties follow the recipe's order.

## Consequences

- The canvas applies the answer in ONE undoable command, id-stable at
  the redo, and never contains the inference; Shift SUPPRESSES every
  snap (D5.4's Shift-accept inverted): a joint becomes a constraint
  the moment a gesture lands on it.
- SK1: m1 this, m2 the DoF colours, m3 the inline dimensions; then SK2
  trim/extend/split, SK3 the new constraint families, SK5 the sketch on
  a face; SK4 and SK6 unnamed yet. S13's double is pending review: the
  digests compare BUILD against BUILD (ADR-0035 D5); review PENDING.
