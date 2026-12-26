# ADR-0046: K1 m10 — the cone: the family crosses the census, the format takes its tenth step

## Status

**Accepted (2026-12-25) — the five-dash debt the register names longest.**
The census counts the cone **2 PASS, 5 dashes** over the seven
columns (writer, mass, SSI rows, degenerates, serialization — the
frame and chirality already green since the m3 flip rode the
family), and every dash carries a REGISTERED seat: the mass refusal
names the promise ("the cone closed form arrives with its own first
writer, registered, none designed today" — mass_properties.cpp),
the SSI row 8 mathematics is REGISTERED FOR THE RECORD (ADR-0033
D1.1: the ⊥ circle at constant slant, the through-apex ruling
pair, the oblique conics refused — the secant family) and declared
unreachable "by scope, not by secrecy — no writer exists", the
writer dash is the plain fact ("no face is born on a cone today"),
and the serialization dash has nothing to ride ("no writer, no
recipe"). This ADR is the act that pays all five in one bite — the
first family to complete the census table's traversal since the
ellipsoid (K1 m3), the row that moves the count 36 → 41 PASS.

Daughter of **ADR-0041** (the family protocol D2 and the seven
columns D1.1; the independent-oracle law D1.5); of **ADR-0033**
(D1.1 row 8 — the registered mathematics this entry makes
EXECUTABLE for the reachable pairs; D2 option (i) the wall, the
oblique conics refused by name, the criterion that admits them);
of **ADR-0032** (the frame rule, ∂u×∂v the outward);
of **ADR-0042** (the writer's pattern D1, the serialization rite
D6, the price-counted-before discipline D7 — this entry's own
template); of **ADR-0039** (D1.2 — the cone's chirality flip ALREADY
LANDED, riding the torus pair: u = −azimuth, the one-liner the
writer inherits); of **ADR-0007/0007a** (the version arithmetic at
the tenth step); and of the **register itself** (the Cone
paragraph's own seats, the chamfer's registered tail ADR-0045: the
curved-edge chamfer "ALTRA FAMIGLIA, la sede registrata" — NOT this
entry, the entry criterion "the first real consumer with a rim to
chamfer" untouched).

**Declared, up front (the adaptation the register demands):** this
is the AI-draft of the bite — the human review stays the gate,
pending, never simulated, never claimed.

## Context — the seat, and the math that already sits in the tree

The `ConeSurface` class is landed and verified pointwise
(analytic.hpp: the base circle radius r at y = 0, the apex at
y = h, u the azimuth with the m3 flip u = −azimuth, v the HEIGHT
coordinate — evaluate returns `origin + (r(1−v/h)cos u, v,
−r(1−v/h) sin u)`; the outward normal (cos u, r/h, −sin u)
normalized — the flip's own right-handed frame, ∂u×∂v =
r(1−v/h)·(cos u, r/h, −sin u), positive where the surface lives).
The translation table re-anchors it (subtract.hpp — re-anchoring
is not birth), the tessellator carries its window, the SSI reader
fills its record (`ConeRec` — payload-free, the registered
refusal's own shape), the family_name authority speaks "cone".
Everything is in place except the one act the dashes name: **NO
WRITER** — no face is born on a cone today.

What the writer's birth makes reachable, and what stays the wall:

1. **The solid cone body** — the wall patch plus the BASE DISC: the
   closed, watertight body a factory owes (the cylinder's own
   shape one family over: the rim pair plus the seam, the apex a
   DEGENERATE VERTEX like the sphere's poles — carries no
   co-edges).
2. **The mass closed forms** — classical, therefore
   independent-oracle-able (D1.5): V = πr²h/3, the centroid at
   h/4 above the base on the axis, I_axis = 3Vr²/10, and about
   the centroid's diameter I⊥ = πhr²(h²+4r²)/80 (verified by
   exact symbolic integration in the ADR's own derivation, the
   TU's oracle the second road).
3. **The SSI entry 8** — plane×cone ⊥ axis: the circle at
   constant slant; through-apex: the ruling pair; tangent: the
   double ruling; oblique: REFUSED (the secant family, the
   sinusoid's sibling). The registered record becomes the
   executable row for the pair the writer makes reachable, the
   refusal stays for the rest BY NAME.

## Decision

### D1. The writer — make_cone(base_radius, height, origin)

The factory function on the `make_cylinder` pattern — the cone is
the cylinder's own topology with the apex degeneracy replacing the
top rim:

```
vertices (3):  v_apex = (ox, oy+h, oz)
               v_rim1 = (ox+r, oy, oz)     (the seam-side rim, u=0)
               v_rim2 = (ox−r, oy, oz)     (the antipode, u=π)
edges (3):     e_rim1: v_rim1 → v_rim2  (the base arc, +Z half)
               e_rim2: v_rim2 → v_rim1  (the base arc, −Z half)
               e_seam: v_rim1 → v_apex  (the seam meridian at u=0)
faces (2):     F0 the wall (ConeSurface) — loop:
                 [e_rim1 rev, e_rim2 rev, e_seam fwd, e_seam rev]
               F1 the base (PlaneSurface, −Y) — loop:
                 [e_rim1 fwd, e_rim2 fwd]
χ = V−E+F−H = 3−3+2−0 = 2;  the co-edge census 2E = 6
```

The trimming (the G1 unit 2 contract, the cylinder's own walk):
the wall's region is the slit rectangle [0, 2π] × [0, h] in the
surface's (u, v) — u the flipped azimuth, v the HEIGHT; the CCW
boundary walk is bottom-east (v = 0: e_rim1 then e_rim2, the full
rim circle), right seam UP (u = 2π: e_seam reversed — rim1 to
apex on the LEFT edge of the walk), the top DEGENERATE (v = h:
the apex, no co-edge — the sphere's pole discipline), left seam
DOWN (u = 0: e_seam forward). Both seam p-curves are Line2 on the
rectangle's sides — [2π, 0] → [2π, h] and [0, h] → [0, 0] —
material on the left. The base disc's region is the disc in its
own plane domain: the rim circle walked CCW (seen from −Y, the
outward normal's side) as TWO π-sweep Arc2 on the cap's frame —
the cylinder's `add_cap_face` pattern verbatim, the frame table
((Z, −X) at −Y) putting v_rim1 at domain angle −π/2 and the
antipode at +π/2.

The names birthed in the same pass (ADR-0036 D1): FeatureKind
**`con`** (the grammar's three-letter token), `kConeNaming` — the
face roles {`cone`, `base`}, the edge roles {`rim1`, `rim2`,
`seam`} (the cylinder's own vocabulary read one family over: the
rim pair and the seam, the top pair gone with the apex). The
naming plane extends the single authority (kind_token's switch);
the family enum already speaks the family.

**The value class** (the ADR-0029 family, the ellipsoid's own
gate): base_radius and height finite and > 0 at the factory door —
a non-positive radius degenerates the base to a point, a
non-positive height collapses the apex onto the base; both
refused LOUDLY with the remedy, never a best-effort body.

### D2. The frame and the chirality — the rows already green

The flip landed with the torus pair (G2-u3 m3, ADR-0039 D1.2) and
the census carries the two green cells: the frame verified
pointwise off the apex (the 13×13 grid, test_analytic_surfaces),
the chirality pins on the m3 discriminators. This entry CONSUMES
both (the writer's seam p-curves assume the flipped u) and adds
the BODY-level pins the census's writer column demands: the
evaluate pins on the born body's own faces (the apex vertex at
(o, h, o) on the wall's surface; the rim vertices at v = 0, the
seam meridian at u = 0 through +X), and the discriminating
counterproof — the guard FAILS on the naive left-handed authoring
(the m3 pattern, on the born body now, not the bare class).

### D3. The mass family — the closed forms, the refusal reversed

**The kernels.** The wall's cross-product normal separates in the
cylinder's own world (linear in v and the trig powers of u): with
ρ(v) = r(1−v/h),

```
∂u×∂v = ρ(v) · (cos u,  r/h,  −sin u)
x·N    = ρ(v)·(h+r)·r/h  +  (the placement's ox cos u − oz sin u
                              terms, vanishing under the full turn)
```

— the wall's F0 over the full rectangle is the closed form
πr²(h+2oy)/2 + πr²h/2·… read exactly as the cylinder's own
algebra; the base disc contributes its plane's constant −oy·πr².
The FULL BODY's answer is the classical set:

```
V        = π r² h / 3
centroid = origin + (0, h/4, 0)
I_axis   = (3/10) V r²                    (about the axis, double)
I_⊥      = π h r² (h² + 4 r²) / 80        (about the centroid's
                                          diameter, x = z by symmetry)
```

— derived here by exact symbolic integration (the ADR's own
derivation, the slices' Cavalieri reads), verified against the
classical tables, therefore D1.5-qualified: **the refusal at
mass_properties.cpp REVERSES in this act** — the cone case joins
the dispatch as the closed forms (the `sphere_contrib` road: the
full-body fast path reading the surface's own parameters), the
message's promise kept ("arrives with its own first writer,
registered" — this entry IS the registration). The trimmed
cone patch (a boolean survivor's window) is NOT this entry: the
dispatch refuses the non-full window by name with the remedy (the
registered scope — the wall patch class arrives with its first
boolean consumer, the tapered-extrude feature decision the
refusal already names).

**THE INDEPENDENT ORACLE (D1.5, the m9/m3 pattern):** the TU
re-derives V, the centroid and the moments by its own
Cavalieri-slice quadrature — the test's own loops on
∫A(y)dy, ∫yA(y)dy, ∫y²A(y)dy with A(y) = πρ(y)² and the disc
moments per slice — ZERO code shared with the kernel's dispatch,
the agreement at the declared 2·10⁻⁶ relative (the slice rule's
O(h²) truncation declared with the grid), the closed forms
themselves the primary goldens at 1e-12 (they pre-date the
kernel; the double-typed body carries no float trimming).

### D4. The SSI row 8 — the registered mathematics, executable

The entry `plane×cone ⊥ axis` (either order) joins the typed
dispatch with the registered derivation (ADR-0033 D1.1 row 8):

- **The ⊥ plane at height y₀ ∈ (0, h)**: the circle at constant
  slant t = ρ(y₀) — `Circle2` on the plane's domain (the foot's
  coordinates), `Line2` v = y₀ on the cone's (the height
  coordinate IS the domain's v: the p-curve is the parameter line,
  the registration's own "t = const").
- **The through-apex plane** (y₀ = h): the ruling LINE PAIR — the
  two Line2 u = ±u₀ on the cone's domain, the space lines through
  the apex (the `LineCurve` vocabulary), `Line2` on the plane's.
- **The tangent band** (|y₀ − h| within tol): the double ruling —
  ONE line, the degenerate pair, the tie resolved by the
  canonical key (the m4 zoo's own discipline, never a shrunk
  pair).
- **Below the base / above the apex** (y₀ outside [0, h] beyond
  tol): Empty, the separate disposition.
- **The oblique plane**: REFUSED BY NAME — the cone-domain p-curve
  is t(θ) = d/(n·û(θ)), the secant family, the sinusoid's sibling;
  option (i) the wall, the pair named in the message. The
  coaxial cylinder pair and the cone×cone general pair stay the
  registered walls (the quartic class) — out-of-table by the
  criterion, said in the refusal.

The bands read the declared `tol` (the typed tolerances of the
consumers, the comparison form the plane×sphere entry pins —
cancellation-free, the m4 lesson); no private epsilon.

### D5. The degenerate dispositions — pinned at entry

| Pair | Disposition |
|---|---|
| plane×cone, ⊥ axis, y₀ ∈ (0, h) | **the circle** at slant ρ(y₀) — Circle2 + Line2 v=y₀ |
| — at the band edge y₀ = h ± tol | **the double ruling** (the tangent line through the apex, ONE line) |
| — at y₀ = 0 (the base plane) | **the base rim circle** (the coincidence with the base disc's boundary — reported as the circle at slant r, the same row's own degenerate) |
| — beyond [0−tol, h+tol] | **Empty** ("separate") |
| plane×cone, oblique | **THE WALL** — the secant family, the pair named |
| cylinder×cone (any) | **THE WALL** — the quartic class, registered |
| cone×cone | **THE WALL** — Bézout on the quadric pair, registered |
| cone × {sphere, ellipsoid, torus} | **THE WALL** — out on degree / the quartic class |

The near-band members (the zoo's citizens): y₀ at h−δ / h / h+δ
(δ a declared multiple of tol) — the tie resolved by the canonical
key; the apex the degenerate point every disposition names. All
pinned by test at entry — WHICH path answers, WHAT the message
says, the naive counterproofs red on the un-banded read (the
tangent band typed as the ruling PAIR is the double-count red;
the oblique section typed as a circle leaves the surface — the
discrimination).

### D6. The serialization row — the recipe, the tenth step

The exact cone rides the file as an exact-side PRIMITIVE NODE, the
ellipsoid's own form one kind over:

- **`NodeKind::Cone`**, the scene dispatch "cone", FeatureKind
  `con` in the naming plane.
- The payload is the RECIPE in NAMED FIELDS:
  **`base_radius`** and **`height`** — never a raw struct, never
  an address (the m4 padding lesson, standing). The value class
  at load: finite and > 0 for both (the ADR-0029 family, the
  loader's own door, the factory's gate one world over).
- The materialized exact body is DERIVED state, rebuilt by the
  same pass that materializes every recipe (`make_cone` from the
  named fields — the loader's pass 2, deterministically); the
  display mesh the exact body's own tessellation; no SDF twin
  (the fillet's own declaration, the ellipsoid's one kind over).
- **THE FORMAT MOVES: v0.9.0 → v0.10.0 (MINOR), the first
  two-digit minor** — a new node kind rides the document, the
  ellipsoid's m3 precedent rite whole: the NEWER door refuses a
  v0.11+ file BY NAME; the migrator **0.9.0 → 0.10.0** is a
  deliberate content no-op, the chain's NINTH step; the
  anachronism gate at the payload refuses a cone node in any
  file declaring < 0.10 (the hand-edited anachronism, the
  ellipsoid's own gate form); NO door before it — the v0.9 era
  had NO cones: a v0.9 file loses NOTHING at v0.10 (the v0.3→v0.4
  precedent, the additivity law, every byte of v0.9 travels
  whole).
- **The corpus moves**: `native_v0_10_0.CAD_0` NEW (the v0.9
  golden's own document whole, ids 1–15 — plus the cone node id
  16, the guide case r = 1.1, h = 2.3); the NINE frozen goldens
  stay and the v0_9 golden now WALKS the ninth step (its chamfer
  recipes preserved by the no-op migrator, pinned by test); not
  one frozen golden touched.
- **The vetrina in the SAME bite** (the version-gate's own law,
  S02): the README's migration-chain sentence and Save sentence,
  the CONTRIBUTING two-axes Format cell, the register's format
  bullet — all four speak v0.10.0 or the TU is RED. The first
  two-digit minor PINNED by the gate forever: the sentence
  builder reads kNativeVersion's own fields (std::to_string(10)
  is unambiguous by construction; the gate's pin is the point).

### D7. The price against the ellipsoid — counted BEFORE the code

ADR-0041 D3's conquest is "the same census closing for less and
less new code per family"; the ellipsoid (ADR-0042 D7) is the
baseline this entry is priced against, unit by unit, declared
here and measured at the landing:

| # | The ellipsoid paid | The cone pays | The delta |
|---|---|---|---|
| 1 | the writer: the class `EllipsoidSurface` NEW + `make_ellipsoid` + naming + enum + tessellate window + translate case + binding — the pattern inherited from the sphere | the writer ALONE: `make_cone` + `kConeNaming` + the FeatureKind token — the CLASS ALREADY EXISTS (analytic.hpp, the m3 flip landed), the tessellate window landed, the translate case landed, the family enum landed | **SMALLER** — the surface's whole perimeter already paid by G2-u3 m3; only the birth remains |
| 2 | the frame + chirality: born right-handed, the guard written fresh (the pointwise rule, the evaluate pins, the naive counterproof) | BOTH CELLS ALREADY PASS (the census's own record — the m3 flip and its pins) — this entry adds the BODY-level pins only (the born body's own evaluate checks) | **ABSENT, the reason named** (the pre-landing the register carries) |
| 3 | the mass: `ellipsoid_contrib` + the BForm consumption + the barrel window + the cavalieri cross-check — new contrib code | `cone_contrib` as CLOSED FORMS (the sphere_contrib road — the full body's own fast path), the oracle in the tests; NO window class (the trimmed patch is the refusal's registered scope), NO recurrence, NO BForm | **SMALLER** — closed forms where the ellipsoid paid machinery |
| 4 | the SSI: TWO typed entries + walls' dispatch + the degenerate dispositions — new table code, BIG (the pre-registration debt) | ONE typed entry (plane×cone ⊥) + the through-apex/tangent/empty dispositions + the oblique refusal BY NAME — the row-8 mathematics pre-registered by ADR-0033 (the derivation already on the record) | **SMALLER** — the registration this entry consumes |
| 5 | the serialization: the recipe + the format bump v0.6→v0.7 + the migrator + the doors + the golden + the scene node + the binding | the same rite one step over: the recipe + the bump v0.9→v0.10 + the ninth migrator + the anachronism + the golden + the scene node + the binding | **EQUAL** — the era's standing debt, the price every exact primitive pays once |
| 6 | the binding + the Create-menu exposure: the binding paid; the UI registered NOT-this-morso | the binding paid (the make_box precedent); the UI registered NOT-this-morso | **EQUAL** |

**The ratio, declared in advance:** the cone pays LESS than the
ellipsoid on units 1–4 (three of them because the class, the flip
and the row-8 mathematics PRE-DATE this entry — the register's own
record), EQUAL on the two standing debts (the serialization rite,
the binding/UI split). **The ratio FALLS** — the conquest's
direction — and the landing's row carries the measured numbers
(the TU's own line counts at the sites named), never an assertion.

## Consequences

**Positive.** The census's longest-named debt pays in one act: the
Cone row completes — 2 PASS, 5 dashes → 7 PASS, 0 dashes — and the
table's count moves 36 → 41 PASS over 42 (the sphere's
serialization dash the only one left, its own consumer's morso as
the register says). The mass machinery answers the cone in closed
forms — the refusal's own promise kept, the register's law ("no
sentence may claim what the CI does not verify") extended one
family over. The SSI table gains its first NEW entry since the
probe (row 8: registered → executable), the wall honest for the
oblique class. The format takes its tenth step — the first
two-digit minor, the additivity law holding (every v0.9 byte
travels whole), the gate pinning the vetrina's sentences the same
bite.

**Negative, said.** The trimmed cone patch (a boolean survivor's
window) is NOT this entry — the mass dispatch refuses it by name
with the remedy (the tapered-extrude feature decision the
refusal names; the wall-patch class arrives with its first real
consumer). The coaxial cylinder×cone and cone×cone pairs stay
walls (the quartic class, registered). The curved-edge chamfer
tail stays a tail (ADR-0045: "ALTRA FAMIGLIA" — this entry is NOT
the rim-chamfering consumer; the entry criterion is untouched).
The UI exposure is not this morso (the Create menu and the panel
await their consumer, the ellipsoid's own registered seat).

**Neutral, registered.** The sphere's serialization dash stands
(the register's own words: "the recipe question its first
format-bearing consumer will pay" — the cone does not pay
another family's debt). The cone's v-domain IS the height (the
class's own parametrization, landed) — the writer's p-curves ride
it verbatim; no re-parametrization, no second table.

## References

- ADR-0041 — D1.1 the seven columns; D1.5 the independent oracle;
  D2 the family protocol; D3 the conquest measured per family.
- ADR-0033 — D1.1 row 8 (the registered mathematics this entry
  consumes); the admission criterion; D2 option (i) the wall.
- ADR-0032 — the frame rule; the exact world's invariants.
- ADR-0042 — the writer's pattern; the serialization rite; the
  price-counted-before discipline (D7).
- ADR-0039 — D1.2 the cone's flip, landed with the torus pair.
- ADR-0036 — the naming plane, the birthed names.
- ADR-0029 — the typed value class (finite, > 0).
- ADR-0007/0007a — the version arithmetic; the migrator chain's
  ninth step.
- ADR-0045 — the chamfer's registered cone tail (NOT this entry,
  the boundary said in the open).
- The register — the Cone paragraph's five dashes (each with its
  seat); the mass refusal's promise; the SSI refusal's "by scope,
  not by secrecy"; the benchmark-verdicts bullet beside which the
  m9 clause landed.
