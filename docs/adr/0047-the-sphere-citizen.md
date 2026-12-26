# ADR-0047 — The sphere becomes a format citizen — the UI consumer pays the last dash (K1 m11)

- Status: proposed (AI-draft — the human review stays the gate)
- Date: 2026-12-26
- Deciders: the maintainer (review pending); the agent drafts
- Base tree: `479a5bda` (the landed K1 m10, the cone)
- Bite: K1 m11 — the LAST census dash, the register's own assignment

## Context

The census (`docs/status/README.md`, "The family census — the seven
columns") after K1 m10 counts **41 PASS cells, 1 dash over 42 — the
sphere's serialization the whole remainder, its consumer's own morso
as ever (the register's own words stand)**. The register names the
consumer and the debt in the Sphere paragraph, serialization cell —
the sentence this ADR quotes ENTIRE, the audit's own finding:

> **DASH**: THE AUDIT'S FINDING — the exact sphere is a kernel writer
> that is NOT a format citizen: no recipe births it (the builder
> registry's "sphere" constructs the SDF body, the faceted world's
> own), no binding exposes it (the brep module ships make_box and
> make_prism, not make_sphere); the exact sphere's faces never ride
> the file. The debt: the recipe question its first format-bearing
> consumer will pay — named here, priced by that consumer, never
> hidden.

WHO the consumer is, the ADRs already registered — not an opinion,
two seats: ADR-0042 closes the ellipsoid's morso with *"Not this
morso, said: the UI exposure (the Create menu, the panel's parameter
editor) — the census's serialization column asks for the round-trip,
the named fields, the digests and the doors; the first UI consumer is
its own morso, registered here"* (docs/adr/0042-the-ellipsoid.md,
lines 391-394), and ADR-0046 repeats it in the Negative: *"The UI
exposure is not this morso (the Create menu and the panel await
their consumer, the ellipsoid's own registered seat)"*
(docs/adr/0046-the-cone.md, lines 336-337). This morso IS that
consumer: **the Create menu of the exact primitives** — the exact
sphere (`make_sphere`, factory.hpp:307; `kSphereNaming`,
naming.hpp:383) as a format citizen, the recipe in named fields, the
panel editing its radius, the golden carrying it in the file, the
bump opening the door.

Two roads clear the dash together (the register's own sentence names
both: "no recipe births it… no binding exposes it"):

1. THE RECIPE ROAD (kernel + format): a primitive node kind, the
   recipe in named fields, the loader's value class, the pass-2
   rebuild, the bump v0.10.0 → v0.11.0 with its whole rite.
2. THE BINDING + UI ROAD (the consumer): `brep.make_sphere` (the
   m10 pattern, brep_bindings.cpp:632), the Create menu voice, the
   panel's radius editor, ONE undo command per act.

**Scope, declared**: the exact CONE and ELLIPSOID do NOT enter the
Create menu in this morso. The seat ADR-0042:391-394 names is "the
Create menu, the panel's parameter editor" for the FIRST UI
consumer — the sphere IS that consumer (the census's dash is ONE,
the sphere's). Bringing the other two primitives' voices is the
SAME seat and could ride; the price (three create commands, three
panel routes, three TU sections) is paid here ONLY for the sphere —
the dash the census counts is the sphere's, 41 → 42, LA TAVOLA
PIENA. The cone's and ellipsoid's Create voices stay SAID, not
hidden: registered as the NEXT consumer's morso on the same seat
(the register's own clause, the desktop-app row), never silently
postponed.

**Adaptation, declared (the AI-draft rule, ADR-0045 D8.6's own
form)**: the house's program wants an independent human review and,
for UI acts, the maintainer's click-test as the authority. This
sandbox runs the suite py LIVE (PySide6 offscreen: the real
MainWindow, the widgets fired as the hand fires them); the
click-test is NOT executed and NOT simulated — declared PENDING,
the same form the chamfer's landing registered ("the UI suite on
the chamfer's own door… the hands of the maintainer the rite that
waits").

## Decision

### D1 — The node and the recipe: `NodeKind::Sphere` primitive, the tag collision solved WITH A NAME

The exact sphere enters the scene as its own PRIMITIVE NODE —
`NodeKind::Sphere`, the ellipsoid's own form two kinds over
(scene.hpp:258-267 the Cone's comment, the precedent):

- **The payload** is the RECIPE ALONE: `brep::SphereRecipe` (one
  field, `radius` — the sphere's own economy; the ellipsoid's two,
  the cone's two, the sphere ONE, the family's own shape) in NAMED
  FIELDS, never a raw struct image (the m4 padding lesson,
  standing since the fillet).
- **The value class** (finite, > 0 — the ADR-0029 family): validated
  LOUDLY at creation (`Scene::add_sphere_node`), at the restore
  (`Scene::restore_sphere_node`), at the radius edit
  (`Scene::set_sphere_radius` — the silent-edit road, the fillet's
  own contract: ONE scene mutation, the body re-materialized from
  the recipe, no SDF twin) and at the loader's own door. The
  message names the field and the bound ("the recipe's radius must
  be finite and > 0"), the ellipsoid's own words one family over.
  NOTE, declared: the cone and ellipsoid primitives carry NO
  restore and NO edit door (read on the tree: no
  `restore_cone_node`, no `set_cone_radius` — they never had a UI
  consumer); the sphere, AS the first format-bearing consumer,
  PAYS the triad whole (add + id-stable restore + silent edit) —
  new territory this bite opens on the restore_chamfer_node and
  set_fillet_radius stamps, registered here as the pattern the
  cone/ellipsoid voices will reuse when their own morso comes.
- **The body is DERIVED state**: `attach_sphere` — ONE definition
  for creation and the loader's pass 2 (the attach_cone pattern,
  scene.hpp:1222-1228), the node's own id the feature
  (`sph#<id>` — kSphereNaming's creator part), the body the exact
  sphere ALONE. Never serialized; re-materialized deterministically
  from the recipe at every load.
- **No SDF twin** (the fillet's own declaration, three kinds over).
  The dispatch `"sphere"` in the file's kind vocabulary — WAIT: the
  collision, named and solved below.

**THE TAG COLLISION, decided with a name** (the brief's own law:
"the via della casa is the tag nuovo, never the mute redefining of
'sphere' that would rewrite the v0.x files of the SDF bodies"):

- The BUILDER REGISTRY's `"sphere"` tag (builders.hpp:117-120)
  STAYS THE SDF WORLD'S OWN — it constructs `sdf::make_sphere`, the
  faceted world's body, and every v0.x file that carries
  `SceneNode::builder == "sphere"` + params rides the SDF road
  FOREVER (the additivity law: those bytes never change meaning —
  a mute redefinition would make every old file lie about what it
  contains).
- The EXACT sphere's node carries NO builder tag at all — the
  ellipsoid's and cone's own form: the kind IS the vocabulary
  (`"sphere"` in the file's `kind` field), the recipe the payload.
  The two worlds never meet in the file: an SDF node carries
  `builder`/`params`/`body`; a primitive node carries `kind` +
  the recipe field and the loader REFUSES the mix (the leftover
  doors, "the representations never mix" — the cone's own words,
  native.cpp:2399-2407).
- The UI distinguishes them BY SEAT, not by renaming the registry:
  the Create menu's registry section keeps "Sphere" (the SDF one,
  the tag "sphere"); the exact sphere enters as its own KIND
  voice — "Create Exact S&phere" — the sketch's own precedent (a
  node KIND, not a builder: main_window.py:281-285, its own entry
  after the separator). The census reads the writer through the
  binding (the make_box precedent), the menu reads the registry
  through the loop — the two stay one loop apart, never one
  redefinition.

### D2 — The bump: v0.10.0 → v0.11.0, the chain's eleventh step, THE RITE WHOLE (ADR-0042 D6 → ADR-0046 D6, the immediate precedent)

The rite is COMPLETE or it is not done (the hard rule):

1. **`kNativeVersion{0, 11, 0}`** (native.hpp:189) and the chain
   clause beside it grows the step: 0.10.0 → 0.11.0, the FIFTH
   capability bump — the sphere's era begins at 0.11.
2. **The migrator**: `kMigrator1011Registered` — a deliberate
   CONTENT no-op (the ellipsoid's own reason, named: the v0.10 era
   carried NO unpersisted sphere-recipe content — the exact sphere
   rode the file only as DERIVED state of fillet/chamfer flanks,
   never as a node — so a v0.10 file loses NOTHING at v0.11). No
   door before the step: the v0_10 golden WALKS the tenth step
   whole (its cone's recipe preserved verbatim), pinned by test.
   `migrator_count() == 10` (the test hook's own arithmetic,
   native.hpp:209-210).
3. **The anachronism gate** at the payload: a `"sphere"`-KIND node
   (the exact primitive's dispatch — the recipe field `sphere`)
   in a file declaring < 0.11 is refused BY NAME with both versions
   — the cone's own form (native.cpp:1836-1849), one kind over:
   "sphere nodes are the v0.11.0 payload (K1 m11, ADR-0047 D2)
   and no <version> writer ever emitted one: the file is not what
   its version claims". NOTE, named: the KIND string "sphere" is
   ALSO the SDF world's builder TAG — but the gate reads the
   `kind` field, never `builder`, and an SDF node's kind is "sdf":
   the two vocabularies never collide AT THE GATE (the D1
   discipline holds at every door).
4. **The NEWER door**: a file declaring 0.12.0 is refused by name
   (upgrade-only) — the probe moves to 0.12.0 (the m10 era pins
   0.11.0 as NEWER today; the bump carries every probe seat).
5. **The golden** `tests/golden/native_v0_11_0.CAD_0` — the v0.10
   document WHOLE (ids 1-16, every byte the no-op walk preserves)
   PLUS the exact sphere node id 17 (the guide case r = 1.4, the
   value chosen ON THE ROAD the house walks: a number whose closed
   forms the TU pins at 1e-12 — V = 4/3·π·r³ = 11.4940…,
   I_axis = 8/15·π·r⁵, the register's own cited numbers). The
   ONLY new file under tests/golden/ (the porcelain law).
6. **The vetrina, four seats in the same bite** (the version-gate
   C7 judges them; a bump that leaves one behind is RED): README's
   migration-chain sentence (… → v0.11.0, TEN registered no-op
   steps), README's Save sentence (v0.11.0), CONTRIBUTING's Format
   cell (v0.11.0), the register's format bullet (v0.11.0 + this
   ADR D2). The version-gate finds the seats by CONTENT, never by
   line number — "0.11.0" pinned forever.

### D3 — The UI door: Create → the exact sphere, the panel's radius, ONE undo per act

The G6 m6 stamp (the chamfer's own UI door), on the primitive's own
economy:

- **The Create voice**: "Create Exact S&phere" — the sketch's own
  precedent (a KIND voice after the registry's separator, never a
  builder-loop mutation), the action wired to `_create_exact_sphere`.
- **The create act**: ONE undo command, id-stable on the redo (the
  restore_sphere_node door — the ADR-0027 D2 law, the fillet's own
  pattern), the tree row "SPH" (the FIL/CHE vocabulary, the
  ellipsoid's own would-be label), the new node the selection (the
  panel shows the recipe's surface), the viewport refreshed
  (update_meshes' exact road — `brep::tessellate_body`, the
  ellipsoid's road, NEVER a special render).
- **The panel**: the radius EDITABLE (the authored parameter), the
  born names + the counts + the volume read-only (the fillet's own
  read-only fields, the ADR-0023 §1 convention's own names CITED:
  `sph#F:sphere` and `sph#F:seam` — the one spherical face, the
  meridian seam north→south; the poles' vertex names OUT of v1 by
  ADR-0036 D4's own queue — read from the body's own queries,
  never parsed), the volume from the report module (4/3·π·r³ at
  the current r — the register's own cited closed form, never
  re-derived in the UI).
- **The edit act**: `_push_sphere_radius_command` — the class-1
  SILENT edit (set_sphere_radius: the recipe's own field, ONE scene
  mutation, the body re-materialized, mesh_dirty), the value class
  refused in the status bar's words ("radius must be finite and >
  0, got <v> — the previous value stands" — the fillet's own
  message shape), the panel re-routing from the recipe after, ONE
  undo entry, UNDO/REDO bit-identical (the counts fixed for every
  in-band r — the topology never moves: 2V/1E/1F, χ = 2).
- **The scene round-trip**: `_rebuild_ui_from_scene` carries the
  sphere kind's row and params (the load's own re-hydration — the
  file IS the citizen; a loaded sphere edits exactly like a born
  one).

### D4 — The binding: `brep.make_sphere` (the m10 pattern, verbatim)

`brep_mod.def("make_sphere", …)` — the lambda promoting Vec3f →
Vec3d, `nb::arg("radius")` + `nb::arg("center")` default +
`nb::arg("feature")` default 0, the docstring of house (the census
reads the writer through the binding — the make_ellipsoid
precedent, brep_bindings.cpp:609-628). PLUS the scene surface the
UI road needs (the ellipsoid's own set, scene_bindings.cpp:1464):
`add_sphere_node(name, radius)`, `restore_sphere_node(id, name,
radius)`, `set_sphere_radius(id, radius)`, the `sphere_radius`
property on the node — each with the house docstring, the value
class in ValueError's own words.

### D5 — The price, counted BEFORE the code (the ADR-0041 D3 law)

The delta against the cone's bite (m10), the honest table:

| seat | cone (m10) | sphere (m11) | note |
|---|---|---|---|
| writer | 647-line TU + factory wall patch | NONE — `make_sphere` EXISTS (factory.hpp:307, G1 unit 2) | the sphere's writer is the OLDEST exact writer in the kernel |
| frame | pinned | NONE — pinned at G1 (the seam rectangle, the pole discipline) | the m3 flip consumed nothing here |
| chirality | counterproof TU | NONE — pinned (the ellipsoid rode it, m3) | — |
| mass | closed forms + oracle | NONE — `sphere_contrib` the m7 fast path, the register's 4/3·πR³ cited | the only NEW mass code: NONE |
| SSI rows | row 8 executed | NONE — rows 1-2 LANDED (the zoo's first cohort) | — |
| degenerates | band dispositions | NONE — pinned (the near-band corpus, ADR-0014) | — |
| serialization | recipe + bump + golden + doors | **THE DASH** — recipe + bump + golden + doors | THIS bite's whole substance |
| UI | not in scope (m10) | **THE CONSUMER'S DOOR** — Create + panel + ONE undo | the seat ADR-0042:391-394 names |
| binding | make_cone | make_sphere + the scene surface | the m10 pattern one family over |

The units this bite pays (counted before writing): io ~5 (version
+ migrator + write dispatch + loader branch + anachronism), scene
~4 (enum + fields + attach + add/restore/set), binding ~2 (brep +
scene), UI ~5 (voice + create command + panel + edit command +
rebuild), TU-kernel ~3 (the m11 file's serialization column +
test_native's golden TC + the era pins), TU-py ~2 (the UI suite +
era pins), docs ~4 (ADR + register ×3 + vetrina ×3). **Units
1-3 SMALLER than the cone's** (the writer, the mass, the SSI rows
pre-date the bite — the family's own history pays them): the
standing debts FALL by the whole dash (1 → 0), **THE RATIO FALLS**
(measured: 42/42 cells PASS, the table full — the register's
sentence below), the UI debt the SAME seat's next consumer (the
cone/ellipsoid voices) REGISTERED, never hidden.

**Two m10 latent defects the bite's own tests caught, cured in
the same act (declared, the house's own law: a caught defect is a
cured defect, its seat named):**

- THE PARSER'S PASS-2 GUARD (native.cpp, the `has_ops` loop): the
  cone was MISSING from the guard's recipe list — a file carrying a
  cone node and NOTHING else (no fillet, no operation) never
  re-materialized its body. Never red in CI because every golden
  carries other recipe nodes beside it; the sphere's file-only TC
  (a lone-citizen save/load) walked straight into it. The guard
  now reads `n.cone || n.sphere` too.
- THE NODE'S COPY SEMANTICS (scene.hpp, SceneNode's copy ctor and
  operator=): the cone's recipe and body were never copied — a
  copied ParsedDocument silently dropped them (the sphere beside
  it in the same defect's shadow). The lists now carry cone AND
  sphere (recipe + cloned body, the fillet's own clone_body road).

## Consequences

- The census table is FULL — 42/42 PASS, every family complete:
  the register's verdict sentence says it in the house's own words
  (the m11 clause), the "whole remainder" phrase dies with its dash.
- The Create menu gains its FIRST EXACT-PRIMITIVE voice; the
  cone/ellipsoid voices are the SAME seat's next morso (registered
  in the register's desktop-app row, the ellipsoid's own clause
  one family over).
- The format's eleventh step rides the chain: every v0.10 byte
  travels whole (the golden walk pinned), the anachronism gate
  names the lie, the NEWER door probes 0.12.
- The desktop app's row in the register gains the exact-sphere
  voice (the registry-driven sentence at :120 stays TRUE — the
  loop still reads the SDF registry; the KIND voice is the
  sketch's own precedent, never a loop mutation).
- The click-test stays PENDING (the AI-draft law): the suite py
  drives the real MainWindow offscreen — the maintainer's hands
  the rite that waits, never claimed, never simulated.

## Neutral, registered

- The exact cone's and ellipsoid's Create voices: NOT this morso
  (the seat is the sphere's — the census's dash is ONE; the
  voices stay SAID at D1's scope note and the register's
  desktop-app row, their price the sphere's own pattern one and
  two families over — the NEXT consumer's morso on the same
  registered seat).
- The curved chamfer tail: still a tail (ADR-0045's "ALTRA
  FAMIGLIA", the entry criterion untouched).
- The tessellator watertight, G3 free surfaces, Patterns: the
  register's own coda, the next prompt's candidates — not
  touched here.
