# ADR-0048 — The seat completes: the cone's and the ellipsoid's Create voices, the exact world's whole door

- **Status**: proposed (AI-draft — the human review stays the gate, ADR-0045 D8.6's own law)
- **Date**: 2026-12-26
- **Morso**: K1 m12 — the seat ADR-0042:391-394 registered, completed at its second consumer
- **Base**: `029eb27` (main, 2026-12-26 — the m11 correttiva)

## Context

The census is TAVOLA PIENA (42/42, K1 m11 — the register:429). This
morso is NOT a dash: it is the completion of the seat the register
and ADR-0047 declare OPEN in THREE seats, all read at this tree:

1. **The register, the desktop-app row** (`docs/status/README.md:120-124`):
   «the cone's and ellipsoid's voices the SAME seat's next morso,
   registered».
2. **ADR-0047, Neutral, registered** (`docs/adr/0047-the-sphere-citizen.md:308-312`):
   «The exact cone's and ellipsoid's Create voices: NOT this morso
   (the seat is the sphere's — the census's dash is ONE; the voices
   stay SAID at D1's scope note and the register's desktop-app row,
   their price the sphere's own pattern one and two families over —
   the NEXT consumer's morso on the same registered seat).»
3. **ADR-0047, D1 scope note** (`:56-62`): «The cone's and
   ellipsoid's Create voices stay SAID, not hidden: registered as the
   NEXT consumer's morso on the same seat (the register's own
   clause, the desktop-app row), never silently postponed.»

The two primitives are ALREADY format citizens — `NodeKind::Cone`
rides the file since v0.10.0 (K1 m10), `NodeKind::Ellipsoid` since
v0.7.0 (K1 m3) — but neither was ever born from the UI door: the
Create menu carries the exact sphere's voice alone (K1 m11), the
scene surface pays cone/ellipsoid the create HALF only
(`add_cone_node` at scene.hpp:3608, `add_ellipsoid_node` at :3573 —
`restore_*`/`set_*` never paid: no UI consumer ever asked), the
binding exposes `add_ellipsoid_node` (scene_bindings.cpp:1485) but
not `add_cone_node`, and no node property reads the two recipes'
fields from Python (the panel's own door).

**Adaptation, declared** (ADR-0045 D8.6 / ADR-0047's own form): this
is an AI-drafted bite on a read-only brief — the rite below names
what ran locally and what rides the CI; the maintainer's click-test
(the hands on the two voices) stays PENDING, declared, never claimed,
in the form ADR-0047 imposed on the sphere.

## Decision

### D1 — The scene surface completes (the sphere's own trittico, two families over)

The sphere paid add/restore/set at scene.hpp:3646/3677 — the mold,
one and two families over. Both primitives gain the FULL trittico:

- `restore_cone_node(id, name, ConeRecipe)` / `restore_ellipsoid_node(id,
  name, EllipsoidRecipe)` — the id-stable re-creation (ADR-0027 D2's
  LIFO discipline: the command redo and the delete-undo's other
  half; the value class validated LOUDLY before anything is touched,
  the id-in-use refusal verbatim, the body materialized FIRST
  (attach_*), the node installed after).
- `set_cone_base_radius` / `set_cone_height` /
  `set_ellipsoid_equatorial_radius` / `set_ellipsoid_polar_semiaxis`
  — the class-1 SILENT edit (the set_sphere_radius pattern): ONE
  scene mutation, the recipe's own field, the body re-materialized
  by the same pass the loader walks (attach_*), the mesh marked
  dirty, the counts never move (the topology is the recipe's own
  constant), the value class the only door (refused LOUDLY, the
  previous body kept). Each setter touches ONE field and leaves the
  other at its authored value (the recipe is the source of truth,
  never a params-table echo).

The C++ surface's names follow the family's own: the recipe's fields
are `base_radius`+`height` (cone, ADR-0046 D1) and
`equatorial_radius`+`polar_semiaxis` (ellipsoid, ADR-0042 D6).

### D2 — The binding, ONE voice per name (the correttiva's own law)

The m11 correttiva (029eb27) taught the law at its own cost: the
sphere's scene surface was registered TWICE by a script's second
pass, and the release build paid the abort the debug survived. This
morso's binding additions are written ONCE each, and the TU counts
the voices by name (the correttiva's own regression shape):

- `add_cone_node` (the missing create voice), `restore_cone_node`,
  `set_cone_base_radius`, `set_cone_height`;
- `restore_ellipsoid_node`, `set_ellipsoid_equatorial_radius`,
  `set_ellipsoid_polar_semiaxis` (the create half already exists);
- the node properties the panel reads: `cone_base_radius`,
  `cone_height`, `cone_brep`, `ellipsoid_equatorial`,
  `ellipsoid_polar`, `ellipsoid_brep` (the `sphere_radius`/
  `sphere_brep` pattern — 0.0/None for the other kinds, the two
  vocabularies never meeting).

### D3 — The Create voices, the tree rows, the panel (the sphere's pattern ×2)

**The voices**: "Create Exact C&one" and "Create Exact &Ellipsoid"
join "Create Exact S&phere" after the sketch's KIND-voice precedent
(main_window.py:278-298's own block) — the SAME KIND voice, not a
builder-registry one (the cone/ellipsoid have NO builder tag: their
kinds are the vocabulary, ADR-0046 D1/ADR-0042 D6). The menu's order:
sphere (m11), then cone, then ellipsoid — the registry's own row
order (m10 cone, m3 ellipsoid is the LANDING order; the menu reads
the family's register row: the cone before the ellipsoid, the
sphere first as the seat's own opener).

**The defaults, read from the goldens** (never invented): the cone's
voice creates r = 1.1, h = 2.3 (the golden m10 corpus, the TU
test_k1_m10_cone.cpp:99's own pair, ADR-0046:276); the ellipsoid's
voice creates a = 0.75, c = 0.5 (the golden v0.7 guide case, the
native TU test_native.cpp:1729-1730's own pair). The sphere's own
1.4 (the v0.11 golden) stays.

**The rows**: CON and ELP join SPH on the tree's vocabulary
(kConeNaming's `con`, kEllipsoidNaming's `elp` — naming.hpp:399-427).
A loaded citizen is indistinguishable from a born one (the
round-trip's own proof, the file the same citizen).

**The panel**: `feat_cone` with `base_radius`+`height` EDITABLE
(the class-1 silent route → set_cone_*), `feat_ellipsoid` with
`equatorial`+`polar` EDITABLE; below them the read-only rows the
sphere's own discipline builds: the born names read STRUCTURALLY
from the queries (the shape_id's feature part IS the node's id —
never a name-string parse), the counts V/E/F/H and χ from the
report module, the volume the report module's own answer (the
cone V = πr²h/3, the ellipsoid V = 4/3·πa²c — the register's cited
closed forms, SPOKEN, never recomputed by the UI). The deferred
panel refresh (the sphere's own pattern) re-routes the read-only
rows on the next loop pass after the committing editor returns.

**The commands**: ONE undo per create (the id-stable restore on the
redo — ADR-0027 D2), ONE undo per silent edit; the triad
add/restore/set is the m11 pattern the two new voices reuse.

### D4 — The async ladder pays for the cone (the correttiva's lesson)

`_DERIVABLE_KINDS` (display_pipeline.py:131) today is
("sdf", "fillet", "ellipsoid", "sphere") — the cone is the LAST
exact kind missing. A kind missing there keeps the edit's mesh
STALE in the viewport (the m11 correttiva's own defect class, the
click-test's own). "cone" joins the tuple in this bite, and the TU
pins the whole list for both new voices.

### D5 — The price counted BEFORE the code (the delta against the sphere)

| Seat | The sphere paid (m11) | This morso pays (×2 families) |
|---|---|---|
| Scene C++ | add/restore/set (3 methods) | restore+set ×2 = 4 new methods (add exists) |
| Binding scene | 3 .def + 2 props | add_cone + 4 restore/set .def + 6 props |
| UI menu | 1 voice, 1 command, 1 row, 1 panel | ×2 (cone, ellipsoid) |
| display_pipeline | "sphere" in _DERIVABLE_KINDS | "cone" (ellipsoid already rides) |
| TU kernel | test_k1_m11_sphere.cpp (4 TC) | the restore/set TCs for cone+ellipsoid (the m11 TC3 mold) |
| TU py | test_ui_sphere_citizen.py (6 proofs) | test_ui_cone_ellipsoid_voices.py (the mold ×2) |
| Format | THE bump (v0.10→v0.11, golden, migrator) | **ZERO — no-bump: the kinds ride the file since v0.7/v0.10** |

**NO-BUMP, declared once, whole**: kNativeVersion stays {0, 11, 0}
(native.hpp:196); no migrator, no golden byte, no vetrina seat
touched. The census stays 42/42 — the columns are already PASS
(the cone's and ellipsoid's rows landed m10/m3); this morso adds
ZERO census cells, it completes the SEAT (the UI door). If the diff
touches native.hpp/native.cpp/tests/golden/, the morso is off the
road — declared at D5 and checked at the rite.

## Consequences

- The Create menu carries the whole exact world (sphere, cone,
  ellipsoid — the sketch's KIND-voice precedent, three rows).
- The scene surface is family-complete: every exact primitive kind
  has add/restore/set (the pattern the next primitive — the
  register's candidates, the curved chamfer tail included —
  reuses without new law).
- The panel edits both recipes' fields silently (ONE undo each);
  the report's numbers stay the report's own (the UI quotes, never
  recomputes).
- The rite: the local columns run in the sandbox (gcc release, the
  kernel suite, the py suite with PySide6 offscreen); the GL pair
  (perf1's context), clang-19 and the 3.10 floor ride the CI —
  declared, never claimed.
- The click-test (the maintainer's hands on the two voices, the
  panel's editors, the tree rows, the viewport's re-derivation)
  stays PENDING — the AI-draft law.

## Neutral, registered

- The curved chamfer tail: still a tail (ADR-0045's "ALTRA SEDE"
  clause stands; the cone now approaches the criterion "the first
  real consumer with a rim to round" — the register's own
  candidate, its price NOT paid here).
- The triaxial ellipsoid (no b knob): its row the family's next
  member, registered where ADR-0042 left it.
- The register's next candidates (the watertight tessellator, G3,
  Patterns): unchanged, the register decides.
