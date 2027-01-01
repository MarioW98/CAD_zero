# Architecture decision records

Architectural decisions are written, reviewed and recorded **before** the
code that implements them: an ADR-first culture, one decision per file,
named `NNNN-short-slug.md` under `docs/adr/`. Each file carries a Status
block, and that block — not this page — is the authority for its state.

**The states.** *Proposed* → *Accepted* → *Implemented*: a proposal is on
the table; an accepted decision binds the code; an implemented one is
bound and shipped. The flip to *Accepted* is the maintainer's own act — an
AI-draft stays *Proposed* until the human review has looked at it. A
decision is amended **in place**: the file keeps its history, the
amendment is dated inside it, and nothing is ever rewritten.

**The length.** From [ADR-0053](0053-the-short-ceremony.md) a new ADR is at
most 30 lines — context, decision, consequences. The longer ADRs before it
are the record of their time, not an inconsistency to repair.

## Index

Every ADR, grouped by the line of work it belongs to. Titles and states
are read from the files themselves.

### Foundations (0001–0020)

| ADR | Title | Status |
|-----|-------|--------|
| [ADR-0001](0001-use-cpp20.md) | Use C++20 for the core kernel | Accepted 2025-10-07 |
| [ADR-0002](0002-dual-kernel-native-sdf.md) | Dual-representation kernel with native SDF | Accepted 2025-10-07 |
| [ADR-0003](0003-third-party-policy.md) | Third-party policy — no CAD kernels | Accepted 2025-10-07 (amended 2026-10-25) |
| [ADR-0004](0004-tolerance-model.md) | Tolerance model | Accepted 2025-10-07 |
| [ADR-0005](0005-persistent-naming-early.md) | Persistent naming by genealogy + subshape tracing | Accepted 2025-10-07 (amended 2026-10-31 by ADR-0036) |
| [ADR-0006](0006-ui-primary-pyside6.md) | PySide6 as primary UI | Accepted 2025-10-07 |
| [ADR-0007](0007-native-format-versioning.md) | Native format versioning | Accepted 2025-10-07 |
| [ADR-0007a](0007a-binary-blob-container.md) | Binary blob container for the native format | Accepted 2026-10-13 |
| [ADR-0008](0008-simd-abstraction.md) | SIMD abstraction via xsimd | Accepted 2025-10-07 (amended 2026-11-14) |
| [ADR-0009](0009-threading-model.md) | Threading model — oneTBB + GIL guard | Accepted 2025-10-07 |
| [ADR-0010](0010-step-scope-mvp.md) | STEP MVP scope — AP203 edition 2 only | Accepted 2025-10-07 |
| [ADR-0011](0011-nanobind-vs-pybind11.md) | nanobind instead of pybind11 | Accepted 2025-10-07 |
| [ADR-0012](0012-non-manifold-topology.md) | Non-manifold B-Rep topology (radial-edge) | Accepted 2025-10-07 |
| [ADR-0013](0013-license-compatibility.md) | License compatibility with dependencies | Accepted 2025-10-07 |
| [ADR-0014](0014-floating-point-determinism.md) | Floating-point determinism across platforms | Accepted 2025-10-07 |
| [ADR-0015](0015-marching-cubes.md) | Marching Cubes for SDF mesh extraction | Accepted 2025-10-07 |
| [ADR-0016](0016-vertex-welding.md) | Vertex welding via canonical edge keys | Accepted 2025-10-07 |
| [ADR-0017](0017-viewport-architecture.md) | Viewport architecture — headless-first rendering | Accepted 2025-10-07 |
| [ADR-0018](0018-pyside6-ui-integration.md) | PySide6 UI integration | Accepted 2025-10-07 |
| [ADR-0019](0019-project-rename.md) | Project rename cadforge → CAD_0 | Accepted 2025-10-07 |
| [ADR-0020](0020-python-bindings-build.md) | Python bindings build configuration | Accepted 2025-10-07 |

### Phase D — the radial-edge B-Rep (0021–0025)

| ADR | Title | Status |
|-----|-------|--------|
| [ADR-0021](0021-brep-topology-data-structure.md) | B-Rep topology data structure | Accepted 2026-10-14 |
| [ADR-0022](0022-brep-topology-query-operators.md) | B-Rep topology query operators | Accepted 2026-10-14 |
| [ADR-0023](0023-analytic-seam-wires-and-boolean-intersect.md) | Analytic seam wires + boolean intersect on convex polyhedra | Accepted 2026-10-14 |
| [ADR-0024](0024-boolean-union-and-subtract.md) | Boolean union and subtract via Greiner-Hormann | Accepted 2026-10-14 |
| [ADR-0025](0025-proper-greiner-hormann.md) | Proper Greiner-Hormann with collinear edge handling | Accepted 2026-10-14 (v5 update 2026-10-15) |

### The bridge and the feature slices (0026–0030)

| ADR | Title | Status |
|-----|-------|--------|
| [ADR-0026](0026-sdf-brep-bridge.md) | SDF ↔ B-Rep bridge — Phase E, SDF → B-Rep extraction MVP | Implemented 2026-10-16 |
| [ADR-0027](0027-phase-f-boolean-feature-slice.md) | Phase F — boolean feature slice (CSG subtract in the feature tree) | Accepted 2026-10-18 |
| [ADR-0028](0028-sdf-bounds-smooth-blend-dilation.md) | SDF bounds contract includes smooth-blend dilation | Accepted 2026-10-19 |
| [ADR-0029](0029-twist-warp-contract.md) | The twist warp contract — bounds, Lipschitz, gradient, and construction-time validation | Implemented 2026-10-20 |
| [ADR-0030](0030-sketcher-mvp.md) | The sketcher MVP — parametric 2D profiles, extrude as a feature | Implemented 2026-10-24 |

### The exact kernel (0031–0037)

| ADR | Title | Status |
|-----|-------|--------|
| [ADR-0031](0031-exact-brep-kernel.md) | The exact B-Rep kernel — the great fork: build, adopt, or hybrid | Accepted 2026-10-25 |
| [ADR-0032](0032-g1-topology-and-exact-primitives.md) | G1 — topology and exact primitives | Implemented 2026-10-26 |
| [ADR-0033](0033-g2-exact-booleans-and-first-fillet.md) | G2 — the analytic SSI table, the exact booleans, and the first fillet | Accepted 2026-10-26 |
| [ADR-0034](0034-h1-arithmetic-boundary.md) | H1 — the arithmetic boundary of the exact kernel | Accepted 2026-10-29 |
| [ADR-0035](0035-h2-numerical-taxonomy.md) | H2 unit 3 — the numerical taxonomy: the three families, the derived bound, the p-curve frontier | Proposed 2026-10-30 |
| [ADR-0036](0036-persistent-naming-and-shape-history.md) | H2 unit 6 — persistent naming and the shape history: the derived name, the descent table, the resolution through mutation | Implemented 2026-11-01 |
| [ADR-0037](0037-the-coplanar-class.md) | H2 unit 5 — the coplanar class: the contact taxonomy in the plane, the band that decides, the derived capability and its bounds | Accepted 2026-11-02 |

### Extensions and the census (0038–0048)

| ADR | Title | Status |
|-----|-------|--------|
| [ADR-0038](0038-the-extended-booleans-act-two.md) | G2 unit 2 — the extended booleans, act two: the harvest, the blind and the crossed, the cap insertion derived | Accepted 2026-11-02 |
| [ADR-0039](0039-the-fillet.md) | G2 unit 3 — the fillet: the rolling ball, the flank, the name it answers to | Implemented 2026-11-08 |
| [ADR-0040](0040-the-sketch.md) | G4 unit 1 — the sketch: the root system, the constraint solver, the bands it declares | Accepted 2026-11-04 |
| [ADR-0041](0041-the-family-protocol.md) | K1 m1 — the family protocol: the census, the five metrics, and the conquest measured | Accepted 2026-11-07 |
| [ADR-0042](0042-the-ellipsoid.md) | K1 m3 — the ellipsoid: the first family to enter under the protocol | Accepted 2026-11-09 |
| [ADR-0043](0043-the-general-fillet-stage-1.md) | Il fillet generale — stadio 1: tutti gli angoli del cubo | Accepted 2026-11-14 |
| [ADR-0044](0044-the-topology-ownership.md) | The topology ownership — the body is a generation | Accepted 2026-11-16 |
| [ADR-0045](0045-the-chamfer-stage-1.md) | Il chamfer — stadio 1: il fianco piano e il miter sul cubo a dodici spigoli | Accepted 2026-11-18 |
| [ADR-0046](0046-the-cone.md) | K1 m10 — the cone: the family crosses the census, the format takes its tenth step | Accepted 2026-12-25 |
| [ADR-0047](0047-the-sphere-citizen.md) | The sphere becomes a format citizen — the UI consumer pays the last dash (K1 m11) | Proposed 2026-12-26 (AI-draft, the human review pending) |
| [ADR-0048](0048-the-exact-voices.md) | The seat completes: the cone's and the ellipsoid's Create voices, the exact world's whole door | Proposed 2026-12-26 (AI-draft, the human review pending) |

### The imposed frame (0049–0053)

| ADR | Title | Status |
|-----|-------|--------|
| [ADR-0049](0049-the-spline-vocabulary.md) | The spline vocabulary — BSpline2/BSpline3, eval and fitting at declared error, the imposed frame's gate (S09) | Proposed 2026-12-27 (AI-draft, the human review pending) |
| [ADR-0050](0050-intersections-approximated.md) | Intersections: from analytic refusal to declared-error approximation (i → ii) | Accepted 2026-12-27 (the human review of the patch pending) |
| [ADR-0051](0051-the-offline-oracle.md) | The offline oracle: OCCT measures, CAD_0 reads dumps (the S11 baseline) | Accepted 2026-12-28 (the human review of the patch pending) |
| [ADR-0052](0052-the-step-writer-reader.md) | The STEP AP203 writer and reader: the kernel's own door (S12) | Proposed 2026-12-29 (AI-draft, drafted in S12, the human review pending) |
| [ADR-0053](0053-the-short-ceremony.md) | The short ceremony: brief commits, short ADRs, a current CHANGELOG (S13) | Proposed 2026-12-29 (AI-draft, the human review pending) |

### The extrusion's edges (0054)

| ADR | Title | Status |
|-----|-------|--------|
| [ADR-0054](0054-the-extrusion-rim-and-joint-edges.md) | The extrusion's rim and joint edges: rimlo(i), rimhi(i), joint(i) | Proposed 2026-01-01 (AI-draft, the human review pending) |

### The sketcher's usability (0055–0058)

| ADR | Title | Status |
|-----|-------|--------|
| [ADR-0055](0055-the-gesture-inference.md) | The gesture snaps and authors its own constraints (SK1 m1) | Proposed 2026-01-01 (AI-draft, the human review pending) |
| [ADR-0056](0056-the-three-worlds-and-the-grid.md) | The three worlds of pointing, and the grid as view state (SK2) | Proposed 2026-01-01 (AI-draft, the human review pending) |
| [ADR-0057](0057-the-split-gesture-and-the-root-map.md) | The split gesture and the root map it owes (SK2 m1) | Proposed 2027-01-01 (AI-draft, the human review pending) |
| [ADR-0058](0058-the-root-maps-consumers-the-constraint-set.md) | The root map's consumers: the constraint set (SK2 m1 click-test) | Proposed 2027-01-01 (AI-draft, the human review pending) |

## Reading order

For whoever arrives new, the shortest path through the decisions:

1. [ADR-0002](0002-dual-kernel-native-sdf.md) — SDF is a native peer of B-Rep.
2. [ADR-0003](0003-third-party-policy.md) — no third-party CAD kernel; the license whitelist.
3. [ADR-0031](0031-exact-brep-kernel.md) — the exact kernel, built in house.
4. [ADR-0033](0033-g2-exact-booleans-and-first-fillet.md) — the analytic SSI table; the table is the wall.
5. [ADR-0036](0036-persistent-naming-and-shape-history.md) — names derived from genealogy, never from geometry.
6. [ADR-0041](0041-the-family-protocol.md) — progress counted by families correctly supported.
7. [ADR-0049](0049-the-spline-vocabulary.md) → [ADR-0052](0052-the-step-writer-reader.md) — the imposed frame: splines, the oblique intersection, the real corpus, the STEP door.

## Decision roadmap

Which decisions carry which phase of the roadmap.

| Phase | Decisions |
|-------|-----------|
| A — core math, geometry, tolerance model | [0001](0001-use-cpp20.md), [0004](0004-tolerance-model.md), [0008](0008-simd-abstraction.md), [0013](0013-license-compatibility.md), [0014](0014-floating-point-determinism.md) |
| B — SDF kernel, marching cubes, vertex welding | [0002](0002-dual-kernel-native-sdf.md), [0015](0015-marching-cubes.md), [0016](0016-vertex-welding.md) |
| C / C+ — viewport, desktop app, native format, bindings | [0006](0006-ui-primary-pyside6.md), [0007](0007-native-format-versioning.md), [0007a](0007a-binary-blob-container.md), [0009](0009-threading-model.md), [0011](0011-nanobind-vs-pybind11.md), [0017](0017-viewport-architecture.md), [0018](0018-pyside6-ui-integration.md), [0019](0019-project-rename.md), [0020](0020-python-bindings-build.md) |
| D — radial-edge B-Rep topology, queries, convex booleans | [0012](0012-non-manifold-topology.md), [0021](0021-brep-topology-data-structure.md)–[0025](0025-proper-greiner-hormann.md), [0037](0037-the-coplanar-class.md) |
| E — SDF → B-Rep bridge | [0026](0026-sdf-brep-bridge.md); the inverse's sign: [0035](0035-h2-numerical-taxonomy.md) |
| F — modeling: boolean feature slice, sketcher, constraint solver, [0055](0055-the-gesture-inference.md), [0056](0056-the-three-worlds-and-the-grid.md) | [0027](0027-phase-f-boolean-feature-slice.md), [0028](0028-sdf-bounds-smooth-blend-dilation.md), [0029](0029-twist-warp-contract.md), [0030](0030-sketcher-mvp.md), [0040](0040-the-sketch.md) |
| G1 — topology and exact primitives | [0031](0031-exact-brep-kernel.md), [0032](0032-g1-topology-and-exact-primitives.md) |
| G2 — exact booleans, fillet and chamfer with their extensions | [0033](0033-g2-exact-booleans-and-first-fillet.md), [0038](0038-the-extended-booleans-act-two.md), [0039](0039-the-fillet.md), [0043](0043-the-general-fillet-stage-1.md), [0045](0045-the-chamfer-stage-1.md) |
| H1 / H2 — the arithmetic boundary and the numerical taxonomy | [0034](0034-h1-arithmetic-boundary.md), [0035](0035-h2-numerical-taxonomy.md), [0036](0036-persistent-naming-and-shape-history.md), [0037](0037-the-coplanar-class.md), [0054](0054-the-extrusion-rim-and-joint-edges.md) |
| K — the census: families correctly supported | [0041](0041-the-family-protocol.md), [0042](0042-the-ellipsoid.md), [0046](0046-the-cone.md), [0047](0047-the-sphere-citizen.md), [0048](0048-the-exact-voices.md) |
| T — the topology ownership | [0044](0044-the-topology-ownership.md) |
| S09–S13 — the imposed frame | [0049](0049-the-spline-vocabulary.md), [0050](0050-intersections-approximated.md), [0051](0051-the-offline-oracle.md), [0052](0052-the-step-writer-reader.md), [0053](0053-the-short-ceremony.md) |
| H — STEP | [0010](0010-step-scope-mvp.md), [0052](0052-the-step-writer-reader.md) |
| G3 — free surfaces | the slot [0031](0031-exact-brep-kernel.md) reserved; no ADR yet |

The early naming record [0005](0005-persistent-naming-early.md), amended by
[0036](0036-persistent-naming-and-shape-history.md), belongs to the G line
above. **This page indexes decisions; it does not track progress.** The
live state of every phase — what is landed, what is drafted, what awaits
the human review — lives in the register: [docs/status/README.md](../status/README.md).
