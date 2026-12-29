# ADR-0053 — The short ceremony: brief commits, short ADRs, a current CHANGELOG (S13)

- **Status**: proposed (S13, the frame's last step; the human review is the gate)
- **Date**: 2026-12-29
- **Step**: S13 — the imposed frame's step 5, the ceremony thinned
- **Base**: 6cf7ca6 (S12 landed, the suite at 1134/1134)

## Context

The imposed frame closes with S13: the spline vocabulary, the oblique
answer, the corpus baseline, the STEP door and this step. Its price was
the rite — ADRs up to 0052, commit messages of forty lines, a register
paragraph per step, a CHANGELOG left behind at v0.1.0-alpha.

## Decision

From the commits of S13 on: a commit subject is at most 72 characters
and its body at most 20 lines; an ADR is at most 30 lines (context,
decision, consequences); the CHANGELOG carries one dated entry per
step with the measured numbers, landing with the step's own series.

## Consequences

- The record before S13 is not rewritten: the rule binds the commits
  and the ADRs from S13 forward.
- The register keeps one paragraph per step; the numbers live in the
  CHANGELOG and in the TUs, not in the commit messages.
- This ADR and the series that carries it are the policy's own proof.
