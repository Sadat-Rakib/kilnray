"""Recompute the six benchmark rows from a recorded run, without Blender."""

import csv
import json
import math
from pathlib import Path
import sys


def summarize(report):
    trials = report["trials"]
    order = [(r["engine"], r["take"]) for r in trials]
    if order != [(engine, i) for i, pair in enumerate(("PB", "BP", "PB")) for engine in pair]:
        raise ValueError("Expected three pairs in PB / BP / PB order")
    if len({r["hash"] for r in trials}) != 1 or not trials[0]["hash"]:
        raise ValueError("Geometry differs between takes")

    for code, name in (("B", "Blender Cycles"), ("P", "Kilnray")):
        runs = sorted((r for r in trials if r["engine"] == code), key=lambda r: r["total"])
        for run in runs:
            marks = [0, run["generated"], *run["assembly"], run["ready"], run["total"]]
            if len(marks) != 7 or not all(map(math.isfinite, marks)) or marks != sorted(marks):
                raise ValueError(f"Invalid timestamps for {name}, take {run['take']}")
            assembly = run["assembly"][-1] - run["generated"]
            render = run["total"] - run["ready"]
            yield dict(
                engine=name, run=run["take"] + 1, chosen=run is runs[1],
                model_and_setup_s=run["total"] - render - assembly,
                mesh_assembly_s=assembly, render_and_save_s=render, total_s=run["total"],
            )


if __name__ == "__main__":
    data = json.loads(Path(sys.argv[1]).read_text())
    rows = list(summarize(data))
    writer = csv.DictWriter(sys.stdout, fieldnames=rows[0], lineterminator="\n")
    writer.writeheader()
    writer.writerows(rows)
