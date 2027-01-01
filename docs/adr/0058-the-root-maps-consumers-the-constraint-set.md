# ADR-0058 — The root map's consumers: the constraint set (SK2 m1 click-test)

- **Status**: Proposed (AI-draft, 2027-01-01, the human review PENDING; base 96eb165)

## Context

ADR-0057 landed the split's map with the feature doors as its consumer. The maintainer's click-test found the constraint set half-covered: the operand remap ran in place over the node's list and a mid-list refusal left it half-shifted over entities that never split; the canvas's solver session was replaced at every split while the window's registered one stayed on the pre-split list; a pin's field operand on the divided entity refused as a whole.

## Decision

- **The constraint set is a consumer of the root map**, covered whole: an operand addressing a SHIFTED root moves +1 (every kind); a POINT operand of the divided root follows its endpoint (START stays on the first half, END moves to the born half); a pin's FIELD operand follows by its end the same way (the segment's table x0, y0 | x1, y1); a WHOLE-ENTITY operand of the divided root refuses — the reference is never guessed.
- **The remap is computed on a copy and written with the entities**: a refusal lands whole — the node's list never stays half-shifted. The refusal names the constraint by the solver's render, its authored position (#k of n) and the removal route as the workbench has it (the remove takes the LAST: the message counts what follows the culprit).
- **One solver session per node**: a structural edit that remaps operands re-reads the node's list INTO the registered session, never beside it — the canvas, the property panel and the DoF counter read one list.
- **The refusal channel carries the kernel's words**, never the exception's class name: RuntimeError and ValueError are the binding's refusal carriers (their text is the named error); any other class is named as an internal error.

## Consequences

- The whole-entity kinds (length, radius, parallel, perpendicular, tangent) still refuse on the divided root: a per-half follow would choose which half the constraint binds — a guess. Queued by name, no dates: the remove-by-position route (a refusal naming #k of n presumes it), the arc/circle split.
