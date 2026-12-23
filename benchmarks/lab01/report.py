"""Recalculate Lab 01 results from the archived captures, without rendering."""
import csv
import json
from math import isfinite
from pathlib import Path
from statistics import mean, median

ROOT = Path(__file__).resolve().parent / "results"


def read(file):
    return json.loads((ROOT / file).read_text())


def records(file):
    with (ROOT / file).open(newline="") as stream:
        return list(csv.DictReader(stream))


def require(condition, source):
    if not condition:
        raise ValueError(f"Inconsistent Lab 01 records: {source}")


def motion():
    rows = records("kilnray.csv")
    require(len(rows) == 96, "kilnray.csv")
    mesh = read("cycles-mesh.json")
    points = read("cycles-particles.json")
    require(mesh["effectiveSpp"] == {"0": 10, "1": 32}, "mesh samples")
    print("Median milliseconds per frame | Kilnray | Cycles")
    for i, name in enumerate(["Ruby", "Glass", "Mist", "Flow"]):
        capture = mesh if i < 2 else points
        cycles = capture["times"][str(i)]
        native = [r for r in rows if r["scene"] == str(i)]
        require(capture["width"] == 540 and len(cycles) == capture["frames"] == 24, name)
        require([int(r["frame"]) for r in native] == list(range(24)), name)
        totals = []
        for row in native:
            setup, render = float(row["setup_ms"]), float(row["render_ms"])
            require(0 <= setup and render > 0 and isfinite(setup + render), name)
            totals.append(setup + render)
        require(all(isfinite(t) and t > 0 for t in cycles), name)
        print(f"{name:30} {median(totals):9.2f} {1000 * median(cycles):9.2f}")


def water():
    print("Particles | median ms/step | peak excess density")
    for file in ["scale40", "scale27", "scale18", "edge-12-bounce"]:
        rows = records(file + ".csv")
        require([int(r["step"]) for r in rows] == list(range(96)), file)
        require(len({r["count"] for r in rows}) == 1, file)
        cost = median(float(r["ms"]) for r in rows)
        peak = max(float(r["peakAfter"]) for r in rows)
        print(f"{rows[0]['count']:>9} {cost:16.2f} {peak:20.2%}  {file}")


def controls():
    kernels = read("cross.json")
    for task in ("depth", "field"):
        for language, data in kernels[task].items():
            samples = [ms for run in data["runs"] for ms in run]
            require(len(samples) == 80 and median(samples) == data["median"], task)
            print(f"{task} {language}: {median(samples):.2f} ms")
    items = read("batches.json")["items"]
    require(len(items) == 12 and all(r["hash"] for r in items), "recipe outputs")
    tokens = [r["tokens"] for r in items]
    print(f"12 recipes: {min(tokens)} to {max(tokens)} tokens per line")
    turns = read("turn.json")
    require(sorted(r["mode"] for r in turns) == ["rebuild"] * 2 + ["turn"] * 2, "turn modes")
    for run in turns:
        require([f["frame"] for f in run["frames"]] == list(range(24)), "turn order")
    for frames in zip(*(run["frames"] for run in turns)):
        require(len({f["sha256"] for f in frames}) == 1, "turn output")
    for mode in ["rebuild", "turn"]:
        cost = mean(r["ms"] for r in turns if r["mode"] == mode)
        print(f"Fibers: {mode} {cost / 1000:.2f} s")
    with (ROOT / "optimized.csv").open() as stream:
        pairs = list(csv.reader(stream))
    require(len(pairs) == 84, "depth")
    for column in (1, 2):
        print(f"Depth: {median(float(r[column]) for r in pairs[4:]):.3f} ms")
    for model in read("packed.json"):
        print(f"GLB {model['id']}: {1 - model['compressed'] / model['original']:.1%} smaller")
    views = [r for r in read("parity.json")["runs"] if r["group"] == "view"]
    exports = read("control.json")["downloads"]
    require(len(views) == 14 and all(r["webHash"] == r["nativeHash"] for r in views), "views")
    require(len(exports) == 3 and all(r["webHash"] == r["linuxHash"] for r in exports), "PNGs")
    print("Matching pixels: 14 browser views, 3 PNG exports")


if __name__ == "__main__":
    motion()
    water()
    controls()
