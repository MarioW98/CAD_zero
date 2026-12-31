# ADR-0056 — The three worlds of pointing, and the grid as view state (SK2)

- **Status**: Proposed (AI-draft, 2026-01-01, the human review PENDING; base e4f5190)

## Context

The click-test found the sketcher's gestures dying silently, and the canvas's reference grid was a fixed 1-unit dot field with no toggle.

## Decision

**The three worlds, never one constant for two (ADR-0035 D2 at the UI's
own scale):** the pick/snap radius is in PIXELS (display, through the
view's scale — `kSnapPointPx`, ADR-0055); the grid's step is in WORLD
units (mm through the same scale, the `{1,2,5} x 10^k` ladder under a
10 px legibility floor); the solver's coincidence band is `ε_solve^lin`
(declared, untouched). The grid is VIEW STATE ONLY: `set_grid_visible`
on the canvas, a checkable toolbar action with Ctrl+G, drawn BEHIND
the entities in batches (one `drawLines` per class — the viewport's own
607.97 ms -> 11.16 ms law), never in the recipe, never serialized.

**The silent-death fix (the click-test defect):** a completing gesture
that dies — the stale-build route: the UI rsynced over an extension it
did not rebuild — is a REFUSAL BY NAME on the status channel (the
missing surface, the rebuild remedy, the recipe untouched), never an
exception swallowed by Qt's dispatch; the same condition is probed and
named AT STARTUP. The admission itself is never loosened.

## Consequences

- snap-to-grid is a FUTURE morso (a fourth question, its own band);
  registered here, not landed. The grid's configurability beyond the
  ladder stays queued with ADR-0030 D5.7's criteria.
