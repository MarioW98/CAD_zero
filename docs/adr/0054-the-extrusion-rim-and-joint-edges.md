# ADR-0054 — The extrusion's rim and joint edges: rimlo(i), rimhi(i), joint(i)

- **Status**: Proposed (AI-draft, revisione umana in attesa)
- **Date**: 2026-01-01
- **Base**: da0ce95 (main; doctest 1143/1143, pytest 321 passed)

## Context

A contour prism named its faces and circle seams only: its curves
and verticals read empty — the Fillet dialog said "0 edge(s) named".

## Decision

The extrude stamps the contour chain's edges as it builds: edge i
is `rimlo(i)` (entity i's curve at the lower lid, between `cap(lo)`
and `lat(i)`), n+i is `rimhi(i)` (the greater lid, `cap(hi)` and
`lat(i)`), 2n+i is `joint(i)` (the vertical at entity i's end
joint, `lat(i)` and `lat((i+1) % n)`). lo/hi follow the caps
whatever the direction; multi-chain bodies prefix the group as
`lat` does. The grammar's token `[a-z][a-z0-9]*` refuses
`rim_lo`/`rim_hi`: the roles read `rimlo`/`rimhi`, appended after
`seam` (0) and `joint` (1); the descent's rows carry the same names.

## Consequences

- The m3 ring edge digest moves once, declared (`0xc07812021d9f6c0c` →
  `0x5ff889d4b9b133a4`); `circle_edges`, face digests and goldens stand.
- No format change (ADR-0007): the fillet's reference is the name
  string, matched whole. The fillet's admission is reported, not changed.
