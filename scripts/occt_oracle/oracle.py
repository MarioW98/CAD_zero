#!/usr/bin/env python3
"""scripts/occt_oracle/oracle.py — the OFFLINE oracle of the S11 corpus
baseline (ADR-0051).

WHAT IT IS. The tool that turns the real STEP parts of
tests/corpus/step/ into the NEUTRAL, VERSIONED dumps of
tests/corpus/oracle/ — the only input the harness
(tests/unit/corpus/test_s11_corpus_baseline.cpp) ever reads. OCCT is the
oracle; CAD_0 never sees a STEP file in S11 (the reader is step 4 of
the imposed frame).

HOW TO RUN — on the developer's own machine; nothing here is in the
build, in CTest or in CI, and OCCT is never linked, vendored or
imported by anything under core/ or bindings/:

    pip install cadquery-ocp          # OCCT 7.8.1 + its Python bindings (OCP)
    python3 scripts/occt_oracle/oracle.py \
        --manifest tests/corpus/MANIFEST.json --out tests/corpus/oracle
    python3 scripts/occt_oracle/oracle.py \
        --manifest tests/corpus/MANIFEST.json --out /tmp/regen --verify

`--verify` regenerates every dump into the given directory and compares
it BYTE FOR BYTE with the committed one: two regenerations on the same
machine, with the same OCCT, must produce identical files (exit 0 when
they do).

WHAT A DUMP CARRIES (dump_version 1, one JSON per part):

  * `occt_version`, `oracle_runtime`, `units_original`,
    `units_factor_to_mm`, `units` — the oracle's identity and the
    unit normalization: OCCT reads the file with its cascade unit set
    to MM, so every coordinate in the dump is in the kernel's own
    millimetre world whatever the file declares;
  * `surfaces` — the part's geometric surfaces deduplicated by their
    parameters, in a canonical order, typed in the kernel's
    vocabulary (plane: origin + normal; cylinder: origin + axis +
    radius; cone: origin + axis + ref_radius + tan_semi_angle;
    sphere: origin + radius + pole + azimuth; torus: origin + axis +
    major_radius + minor_radius); every other OCCT surface type is
    listed by its OCCT kind alone — not ingestible by the kernel;
  * `face_pairs` — every pair of DISTINCT surfaces that share an
    edge (the same surface twice — a split face — is not a surface
    pair and is only counted), with the shared edge's 3D curve as
    OCCT reads it: LINE / CIRCLE / ELLIPSE edges are stored by their
    EXACT parameters plus three witness points, and the harness
    evaluates them at 513 uniform parameter samples (the minimum the
    baseline demands is 512; the witness points pin the harness's
    evaluation against OCCT's); every other curve is stored as 513
    OCCT samples;
  * per curve: `edge_tolerance` (the edge's own declared tolerance),
    `on_surface_residual` (the maximum distance of the sampled curve
    from the two surfaces — the oracle's OWN accuracy, on the record:
    a PASS at the kernel's 1e-7 mm band is only meaningful when the
    oracle is finer than the band) and `bbox`.

WHY THE EDGE CURVE AND NOT AN OCCT-COMPUTED INTERSECTION: GeomAPI_IntSS
was measured on the corpus and LOSES real intersections (it returns no
curve for the cone/cylinder, cone/cone, cylinder/torus and
sphere/sphere pairs that demonstrably share an edge); the STEP edge
curve, instead,
is exact to ~1e-14 mm wherever the writing CAD system stored a conic
(the large majority of the corpus) and declares its own tolerance
(1e-5 mm) where it stored a B-spline. The residual field is the
discriminator.

DETERMINISM: the output is a pure function of (the file, OCCT's
version): fixed decimal quantization (1e-12 mm), surfaces sorted by
their parameters, face pairs sorted by (surface ids, curve kind,
witness points), numbers written by one formatter.
"""

from __future__ import annotations

import argparse
import hashlib
import importlib.metadata
import json
import math
import os
import re
import sys
from typing import Any

DUMP_VERSION = 1
SAMPLE_COUNT = 513  # 512 intervals — the baseline's ">= 512 points"
RESIDUAL_STRIDE = 16  # residual measured on every 16th sample (33 points)
QUANTUM_DECIMALS = 12  # coordinates quantized at 1e-12 mm
KERNEL_KINDS = ("plane", "cylinder", "cone", "sphere", "torus")
PARAMETRIC_CURVES = ("line", "circle", "ellipse")


def occt_version() -> tuple[str, str]:
    """(OCCT version, runtime description) from the installed package.

    OCP exposes no Standard_Version class; the distribution's own version
    is the record (cadquery-ocp 7.8.1.1.post1 -> OCCT 7.8.1)."""
    try:
        dist = importlib.metadata.version("cadquery-ocp")
    except importlib.metadata.PackageNotFoundError as exc:
        raise SystemExit(
            "oracle.py: the 'cadquery-ocp' distribution is not installed — "
            "this tool needs OCCT through its Python bindings: "
            "pip install cadquery-ocp"
        ) from exc
    return ".".join(dist.split(".")[:3]), f"cadquery-ocp {dist} (OCP)"


def q(x: float) -> float:
    """The fixed quantization every coordinate in a dump passes through."""
    v = round(float(x), QUANTUM_DECIMALS)
    return 0.0 if v == 0.0 else v  # no negative zero in the file


def q3(p) -> list[float]:
    return [q(p.X()), q(p.Y()), q(p.Z())]


def fmt_number(x: float) -> str:
    """One formatter for every number: integers without a trailing '.0',
    everything else through Python's shortest round-trip repr (which is
    a deterministic function of the double)."""
    if isinstance(x, bool):
        return "true" if x else "false"
    if isinstance(x, int):
        return str(x)
    if x == int(x) and abs(x) < 1e15:
        return str(int(x))
    return repr(float(x))


def dump_json(value: Any, indent: int = 0) -> str:
    """Deterministic writer: objects and structural arrays one item per
    line (diff-friendly); numeric arrays inline (the 513-sample blocks)."""

    def is_numeric_list(v: Any) -> bool:
        return isinstance(v, list) and (
            len(v) == 0 or all(isinstance(e, (int, float)) and not isinstance(e, bool) for e in v)
        )

    def is_numeric_table(v: Any) -> bool:
        return isinstance(v, list) and len(v) > 0 and all(is_numeric_list(e) for e in v)

    pad = " " * indent
    if isinstance(value, dict):
        if not value:
            return "{}"
        items = []
        for k, v in value.items():
            items.append(f'{pad}  "{k}": {dump_json(v, indent + 2)}')
        return "{\n" + ",\n".join(items) + f"\n{pad}}}"
    if isinstance(value, list):
        if is_numeric_table(value) or is_numeric_list(value):
            rows = [[e] for e in value] if is_numeric_list(value) else value
            return (
                "["
                + ", ".join(
                    (
                        "[" + ", ".join(fmt_number(e) for e in row) + "]"
                        if len(row) > 1 or isinstance(value[0], list)
                        else fmt_number(row[0])
                    )
                    for row in rows
                )
                + "]"
            )
        if not value:
            return "[]"
        items = [f"{pad}  {dump_json(v, indent + 2)}" for v in value]
        return "[\n" + ",\n".join(items) + f"\n{pad}]"
    if isinstance(value, bool):
        return "true" if value else "false"
    if value is None:
        return "null"
    if isinstance(value, str):
        return json.dumps(value, ensure_ascii=True)
    return fmt_number(value)


def read_length_unit(path: str) -> tuple[str, float]:
    """(declared length unit, factor to mm) from the file's own text."""
    with open(path, encoding="utf-8", errors="replace") as fh:
        text = fh.read()
    m = re.search(r"SI_UNIT\(\s*([A-Z.]*)\s*,\s*\.METRE\.\s*\)", text)
    if m:
        prefix = m.group(1).strip(".") if m.group(1) else ""
        factors = {
            "": 1000.0,
            "MILLI": 1.0,
            "CENTI": 10.0,
            "DECI": 100.0,
            "DECA": 10000.0,
            "HECTO": 100000.0,
            "KILO": 1000000.0,
            "MICRO": 1e-3,
        }
        if prefix in factors:
            return (f"{prefix + '.' if prefix else ''}METRE"), factors[prefix]
    m = re.search(r"CONVERSION_BASED_UNIT\(\s*'([A-Z]+)'", text)
    if m:
        named = {"INCH": 25.4, "FOOT": 304.8, "MIL": 0.0254}
        if m.group(1) in named:
            return m.group(1), named[m.group(1)]
        return m.group(1), float("nan")
    return "unknown", float("nan")


def sha256_of(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


# ---------------------------------------------------------------------------
# The OCCT side — imported lazily so --help and the manifest checks work
# without OCCT installed.
# ---------------------------------------------------------------------------


def surface_record(ad, kind: str) -> dict[str, Any]:
    """The typed parameters of one surface, in the kernel's vocabulary."""
    if kind == "plane":
        pl = ad.Plane()
        return {"origin": q3(pl.Location()), "normal": q3(pl.Axis().Direction())}
    if kind == "cylinder":
        cy = ad.Cylinder()
        return {
            "origin": q3(cy.Location()),
            "axis": q3(cy.Axis().Direction()),
            "radius": q(cy.Radius()),
        }
    if kind == "cone":
        co = ad.Cone()
        return {
            "origin": q3(co.Location()),
            "axis": q3(co.Axis().Direction()),
            "ref_radius": q(co.RefRadius()),
            "tan_semi_angle": q(math.tan(co.SemiAngle())),
        }
    if kind == "sphere":
        sp = ad.Sphere()
        pos = sp.Position()
        return {
            "origin": q3(sp.Location()),
            "radius": q(sp.Radius()),
            "pole": q3(pos.Direction()),
            "azimuth": q3(pos.XDirection()),
        }
    if kind == "torus":
        to = ad.Torus()
        return {
            "origin": q3(to.Location()),
            "axis": q3(to.Axis().Direction()),
            "major_radius": q(to.MajorRadius()),
            "minor_radius": q(to.MinorRadius()),
        }
    raise AssertionError(kind)


def dump_part(step_path: str, part_id: str, occt: str, runtime: str) -> dict[str, Any]:
    from OCP.BRep import BRep_Tool
    from OCP.BRepAdaptor import BRepAdaptor_Curve, BRepAdaptor_Surface
    from OCP.GeomAbs import (
        GeomAbs_BezierSurface,
        GeomAbs_BSplineSurface,
        GeomAbs_Circle,
        GeomAbs_Cone,
        GeomAbs_Cylinder,
        GeomAbs_Ellipse,
        GeomAbs_Line,
        GeomAbs_OffsetSurface,
        GeomAbs_OtherSurface,
        GeomAbs_Plane,
        GeomAbs_Sphere,
        GeomAbs_SurfaceOfExtrusion,
        GeomAbs_SurfaceOfRevolution,
        GeomAbs_Torus,
    )
    from OCP.GeomAPI import GeomAPI_ProjectPointOnSurf
    from OCP.IFSelect import IFSelect_RetDone
    from OCP.Interface import Interface_Static
    from OCP.STEPControl import STEPControl_Reader
    from OCP.TopAbs import TopAbs_EDGE, TopAbs_FACE
    from OCP.TopExp import TopExp, TopExp_Explorer
    from OCP.TopoDS import TopoDS
    from OCP.TopTools import TopTools_IndexedDataMapOfShapeListOfShape

    type_names = {
        GeomAbs_Plane: "plane",
        GeomAbs_Cylinder: "cylinder",
        GeomAbs_Cone: "cone",
        GeomAbs_Sphere: "sphere",
        GeomAbs_Torus: "torus",
        GeomAbs_BezierSurface: "bezier_surface",
        GeomAbs_BSplineSurface: "bspline_surface",
        GeomAbs_SurfaceOfRevolution: "surface_of_revolution",
        GeomAbs_SurfaceOfExtrusion: "surface_of_extrusion",
        GeomAbs_OffsetSurface: "offset_surface",
        GeomAbs_OtherSurface: "other_surface",
    }
    curve_names = {GeomAbs_Line: "line", GeomAbs_Circle: "circle", GeomAbs_Ellipse: "ellipse"}
    from OCP.GeomAbs import (
        GeomAbs_BezierCurve,
        GeomAbs_BSplineCurve,
        GeomAbs_Hyperbola,
        GeomAbs_OffsetCurve,
        GeomAbs_OtherCurve,
        GeomAbs_Parabola,
    )

    curve_type_names = {
        GeomAbs_Line: "line",
        GeomAbs_Circle: "circle",
        GeomAbs_Ellipse: "ellipse",
        GeomAbs_BSplineCurve: "bspline_curve",
        GeomAbs_BezierCurve: "bezier_curve",
        GeomAbs_Hyperbola: "hyperbola",
        GeomAbs_Parabola: "parabola",
        GeomAbs_OffsetCurve: "offset_curve",
        GeomAbs_OtherCurve: "other_curve",
    }

    units_original, factor = read_length_unit(step_path)

    # The unit normalization: OCCT converts every length to the cascade
    # unit while reading — MM is the kernel's world.
    Interface_Static.SetCVal_s("xstep.cascade.unit", "MM")
    reader = STEPControl_Reader()
    status = reader.ReadFile(step_path)
    if status != IFSelect_RetDone:
        raise SystemExit(f"oracle.py: {step_path}: OCCT could not read it (status {status})")
    reader.TransferRoots()
    shape = reader.OneShape()

    counts = {
        "faces": 0,
        "edges": 0,
        "edges_shared_by_two_faces": 0,
        "edges_nonmanifold": 0,
        "edges_free": 0,
        "edges_degenerated": 0,
        "edges_without_curve": 0,
        "face_pairs_same_surface": 0,
        "surfaces_kernel_typed": 0,
        "surfaces_not_kernel_typed": 0,
    }

    # ---- surfaces: one record per geometric surface, deduplicated by its
    # parameters among the kernel-typed kinds; the other kinds are listed
    # per face in first-seen order (their parameters are not ingestible).
    face_surface: dict[int, int] = {}
    kernel_index: dict[tuple, int] = {}
    surfaces: list[dict[str, Any]] = []
    other_records: list[dict[str, Any]] = []

    def surface_id_for_face(face) -> int:
        ad = BRepAdaptor_Surface(face)
        kind = type_names.get(ad.GetType(), "other_surface")
        if kind in KERNEL_KINDS:
            rec = surface_record(ad, kind)
            key = (
                kind,
                *(v for f in rec for v in (rec[f] if isinstance(rec[f], list) else [rec[f]])),
            )
            if key not in kernel_index:
                kernel_index[key] = len(surfaces)
                surfaces.append({"kind": kind, "params": rec, "key": key})
            return kernel_index[key]
        other_records.append({"kind": kind})
        return -(len(other_records))  # negative: resolved after the sort

    explorer = TopExp_Explorer(shape, TopAbs_FACE)
    while explorer.More():
        face = TopoDS.Face_s(explorer.Current())
        counts["faces"] += 1
        face_surface[counts["faces"] - 1] = surface_id_for_face(face)
        explorer.Next()

    explorer = TopExp_Explorer(shape, TopAbs_EDGE)
    while explorer.More():
        counts["edges"] += 1
        explorer.Next()

    # The kernel-typed surfaces in canonical order (kind, then parameters);
    # the other kinds follow in first-seen order.
    order = sorted(range(len(surfaces)), key=lambda i: surfaces[i]["key"])
    remap = {old: new for new, old in enumerate(order)}
    final_surfaces: list[dict[str, Any]] = []
    for new, old in enumerate(order):
        s = surfaces[old]
        final_surfaces.append({"id": new, "kind": s["kind"], **s["params"]})
    counts["surfaces_kernel_typed"] = len(final_surfaces)
    other_offset = len(final_surfaces)
    for k, rec in enumerate(other_records):
        final_surfaces.append({"id": other_offset + k, "kind": rec["kind"]})
    counts["surfaces_not_kernel_typed"] = len(other_records)

    def resolve(sid: int) -> int:
        return remap[sid] if sid >= 0 else other_offset + (-sid - 1)

    # ---- the adjacency: edge -> its two faces, through the located shape.
    ancestors = TopTools_IndexedDataMapOfShapeListOfShape()
    TopExp.MapShapesAndAncestors_s(shape, TopAbs_EDGE, TopAbs_FACE, ancestors)
    face_by_index: dict[int, Any] = {}
    explorer = TopExp_Explorer(shape, TopAbs_FACE)
    idx = 0
    while explorer.More():
        face_by_index[idx] = TopoDS.Face_s(explorer.Current())
        explorer.Next()
        idx += 1

    face_pairs: list[dict[str, Any]] = []
    for i in range(1, ancestors.Extent() + 1):
        edge = TopoDS.Edge_s(ancestors.FindKey(i))
        lst = ancestors.FindFromIndex(i)
        faces: list[Any] = []
        while lst.Size() > 0:
            faces.append(TopoDS.Face_s(lst.First()))
            lst.RemoveFirst()
        if len(faces) <= 1:
            counts["edges_free"] += 1
            continue
        if len(faces) > 2:
            counts["edges_nonmanifold"] += 1
            continue
        counts["edges_shared_by_two_faces"] += 1
        if BRep_Tool.Degenerated_s(edge):
            counts["edges_degenerated"] += 1
            continue
        fa, fb = faces
        ia = next((k for k, f in face_by_index.items() if f.IsSame(fa)), None)
        ib = next((k for k, f in face_by_index.items() if f.IsSame(fb)), None)
        if ia is None or ib is None or ia == ib:
            continue
        sa, sb = resolve(face_surface[ia]), resolve(face_surface[ib])
        if sa == sb:
            counts["face_pairs_same_surface"] += 1
            continue
        curve = BRepAdaptor_Curve(edge)
        t0, t1 = curve.FirstParameter(), curve.LastParameter()
        if not (math.isfinite(t0) and math.isfinite(t1) and t1 > t0):
            counts["edges_without_curve"] += 1
            continue
        samples = [
            curve.Value(t0 + (t1 - t0) * k / (SAMPLE_COUNT - 1)) for k in range(SAMPLE_COUNT)
        ]
        kind = curve_names.get(curve.GetType(), "sampled")
        oracle_curve: dict[str, Any] = {
            "kind": kind,
            "curve_type": curve_type_names.get(curve.GetType(), "other_curve"),
            "range": [q(t0), q(t1)],
        }
        if kind == "line":
            ln = curve.Line()
            oracle_curve.update({"location": q3(ln.Location()), "direction": q3(ln.Direction())})
        elif kind == "circle":
            ci = curve.Circle()
            pos = ci.Position()
            oracle_curve.update(
                {
                    "location": q3(ci.Location()),
                    "axis": q3(pos.Direction()),
                    "x_dir": q3(pos.XDirection()),
                    "radius": q(ci.Radius()),
                }
            )
        elif kind == "ellipse":
            el = curve.Ellipse()
            pos = el.Position()
            oracle_curve.update(
                {
                    "location": q3(el.Location()),
                    "axis": q3(pos.Direction()),
                    "x_dir": q3(pos.XDirection()),
                    "major_radius": q(el.MajorRadius()),
                    "minor_radius": q(el.MinorRadius()),
                }
            )
        else:
            oracle_curve["samples"] = [[q(c) for c in (p.X(), p.Y(), p.Z())] for p in samples]
        # The three witness points pin the harness's conic evaluation
        # against OCCT's own (start, middle, end of the parameter range).
        oracle_curve["witness"] = [q3(samples[0]), q3(samples[SAMPLE_COUNT // 2]), q3(samples[-1])]

        # The oracle's own accuracy: the curve's distance from the two
        # surfaces, on the residual grid.
        surf_a = BRep_Tool.Surface_s(fa)
        surf_b = BRep_Tool.Surface_s(fb)
        residual = 0.0
        for k in range(0, SAMPLE_COUNT, RESIDUAL_STRIDE):
            p = samples[k]
            residual = max(
                residual,
                GeomAPI_ProjectPointOnSurf(p, surf_a).LowerDistance(),
                GeomAPI_ProjectPointOnSurf(p, surf_b).LowerDistance(),
            )
        xs = [p.X() for p in samples]
        ys = [p.Y() for p in samples]
        zs = [p.Z() for p in samples]
        bbox = [[q(min(xs)), q(min(ys)), q(min(zs))], [q(max(xs)), q(max(ys)), q(max(zs))]]
        edge_tol = BRep_Tool.Tolerance_s(edge)
        face_pairs.append(
            {
                "surface_a": min(sa, sb),
                "surface_b": max(sa, sb),
                "edge_tolerance": round(float(edge_tol), 12),
                "on_surface_residual": round(float(residual), 15),
                "oracle_curve": oracle_curve,
                "bbox": bbox,
            }
        )

    # The canonical order of the pairs: surfaces, curve kind, first witness.
    face_pairs.sort(
        key=lambda fp: (
            fp["surface_a"],
            fp["surface_b"],
            fp["oracle_curve"]["kind"],
            fp["oracle_curve"]["witness"][0],
            fp["oracle_curve"]["witness"][1],
            fp["oracle_curve"]["witness"][2],
        )
    )
    counts["surface_pairs"] = len(face_pairs)
    counts["curves_parametric"] = sum(
        1 for fp in face_pairs if fp["oracle_curve"]["kind"] in PARAMETRIC_CURVES
    )
    counts["curves_sampled"] = counts["surface_pairs"] - counts["curves_parametric"]

    return {
        "dump_version": DUMP_VERSION,
        "part_id": part_id,
        "occt_version": occt,
        "oracle_runtime": runtime,
        "units_original": units_original,
        "units_factor_to_mm": factor,
        "units": "mm",
        "quantum": 1e-12,
        "sample_count": SAMPLE_COUNT,
        "residual_sample_count": (SAMPLE_COUNT + RESIDUAL_STRIDE - 1) // RESIDUAL_STRIDE,
        "counts": counts,
        "surfaces": final_surfaces,
        "face_pairs": face_pairs,
    }


def main(argv: list[str]) -> int:
    ap = argparse.ArgumentParser(description="The S11 corpus oracle (OCCT, offline).")
    ap.add_argument("--manifest", required=True, help="tests/corpus/MANIFEST.json")
    ap.add_argument("--out", required=True, help="directory of the dumps (created if missing)")
    ap.add_argument(
        "--verify",
        action="store_true",
        help="regenerate into --out and compare byte for byte with the committed dumps",
    )
    args = ap.parse_args(argv)

    with open(args.manifest, encoding="utf-8") as fh:
        manifest = json.load(fh)
    corpus_dir = os.path.dirname(os.path.abspath(args.manifest))
    committed_dir = os.path.join(corpus_dir, "oracle")
    os.makedirs(args.out, exist_ok=True)
    occt, runtime = occt_version()
    failures = 0
    for part in manifest["parts"]:
        step_path = os.path.join(corpus_dir, part["step_file"])
        if args.verify:
            digest = sha256_of(step_path)
            if digest != part["sha256"]:
                print(
                    f"[oracle] {part['id']}: FAIL — sha256 of {part['step_file']} does not match the manifest"
                )
                failures += 1
                continue
        dump = dump_part(step_path, part["id"], occt, runtime)
        text = dump_json(dump) + "\n"
        out_path = os.path.join(args.out, part["dump_file"].split("/")[-1])
        with open(out_path, "w", encoding="utf-8", newline="\n") as fh:
            fh.write(text)
        if args.verify:
            ref_path = os.path.join(committed_dir, part["dump_file"].split("/")[-1])
            ref = open(ref_path, "rb").read() if os.path.exists(ref_path) else None
            ref_ok = ref is not None and ref == text.encode("utf-8")
            print(
                f"[oracle] {part['id']}: {'identical' if ref_ok else 'DIFFERENT from the committed dump'}"
            )
            failures += 0 if ref_ok else 1
        else:
            c = dump["counts"]
            print(
                f"[oracle] {part['id']}: {c['faces']} faces, {c['surface_pairs']} surface pairs "
                f"({c['curves_parametric']} conic, {c['curves_sampled']} sampled), "
                f"{len(text) / 1024:.0f} KB"
            )
    if args.verify:
        print(
            f"[oracle] {'PASS: every dump regenerated byte-identically' if failures == 0 else f'FAIL: {failures} dump(s) differ'}"
        )
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
