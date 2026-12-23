# Kilnray Lab 01 · rendering studies

[Kilnray Engine](../../README.md) · [Run the studies](#run-the-studies) · [Recorded data](results/)

These experiments predate [Néctar](../nectar/README.md). They use a separate
[set of headers](include/kilnray/) from Lab 01 revision `ed80f37`. The top-level
library does not include the lab's glass shader, fibers or fluid solver.

## Four scenes, two renderers

Each pair shows **frame 12 of 24** (numbered from zero), at 540 × 540.
The numbers below are medians over all 24 poses, not the time for this frame.

| Scene | Blender Cycles 5.2.3 LTS | Kilnray Lab 01 |
| --- | :---: | :---: |
| [Coins](#coins) | ![Cycles glass discs](images/cycles-1.png) | ![Kilnray glass discs](images/kilnray-1.png) |
| [Mist](#mist-and-flow) | ![Cycles granular cloud](images/cycles-2.png) | ![Kilnray granular cloud](images/kilnray-2.png) |
| [Flow](#mist-and-flow) | ![Cycles moving point field](images/cycles-3.png) | ![Kilnray moving point field](images/kilnray-3.png) |
| [Ruby](#ruby-and-fibers) | ![Cycles raspberry](images/cycles-0.png) | ![Kilnray raspberry](images/kilnray-0.png) |

**Do not use these times to calculate a speedup.** The machines, thread counts,
lighting and rendering methods differed. Kilnray's clock includes input loading,
mesh acceleration where applicable and PPM output. Cycles timed rendering and
PNG output after import. For a same-machine experiment, see [Néctar](../nectar/README.md).

| Scene | Work per frame | Cycles (ms) | Kilnray (ms) |
| --- | --- | ---: | ---: |
| Coins | 32 samples per pixel, three color bands | 11,380.73 | 2,896.72 |
| Mist | 85,000 points | 561.49 | 36.83 |
| Flow | 85,000 points | 684.22 | 40.22 |
| Ruby | 10 samples per pixel | 3,623.00 | 1,719.08 |

[Kilnray measurements](results/kilnray.csv) use scene IDs 0–3: Ruby, Coins, Mist,
Flow. Add setup and render milliseconds **per row** before taking the median.
Cycles recorded seconds for [meshes](results/cycles-mesh.json) and
[particles](results/cycles-particles.json). Cycles used denoising for meshes only.

## Coins

The scene named `glass` in the [generator](scene.mjs) consists of three
coin-shaped glass discs. Their tilted rims split white highlights into colors.
[Kilnray](include/kilnray/dispersion.hpp) traces red, green and blue with refractive
indices of 1.486, 1.520 and 1.570. Cycles rendered three passes and combined one
channel from each. This approximates dispersion, not a continuous spectrum.

[Full-resolution strip-light study](images/glass.png) · 1080 × 1080, 24 samples
per pixel, separate from the timing series. The [optics test](optics_test.cpp)
checks Fresnel reflection, absorption through a slab, total internal reflection
and a ray that misses.

## Mist and Flow

Both start with 85,000 points. The [generator](scene.mjs) keeps point identities
fixed as the shape moves. Kilnray projects the points with depth-based shadows;
Cycles renders point geometry at 10 samples per pixel. These are procedural
motions, not the water simulation below.

## Ruby and fibers

Ruby in the table has no fiber layer. The separate [Velvet portrait](images/velvet.png)
adds geometric fibers. For a rigid turntable, [reusing their spatial index](fibres.hpp)
reduced mean time per 24-frame sequence from **62.70 s to 25.20 s**. The two runs
per method have identical PPM hashes at each frame. This does not cover deforming
fibers. [Frame hashes and timings](results/turn.json).

## Water impact

[Two drops collide](water.cpp) in a bounded tank. These are solver times, without
drawing. Each run spans 96 steps at 1/120 s of simulated time per step.
Peak excess is the largest positive density error left after correction.

| Particles | Constraint iterations | Wall response | Median ms/step | Peak excess |
| ---: | ---: | --- | ---: | ---: |
| [7,918](results/scale40.csv) | 3 | Clamp | 7.06 | 3.97% |
| [26,410](results/scale27.csv) | 3 | Clamp | 25.05 | 9.89% |
| [85,862](results/scale18.csv) | 3 | Clamp | 88.77 | 93.60% |
| [85,862](results/edge-12-bounce.csv) | 12 | Bounce | 298.35 | 3.79% |

At the highest density, reducing compression below 5% cost substantially more
than the 8.33 ms step budget. The last run changed both the wall response and
iteration count; it does not isolate either change.

## Additional checks

- **Depth:** [restricting work to projected sphere bounds](optimize.cpp) took
  0.826 ms versus 12.292 ms for a full scan. The test compares buffers on all
  84 frames; medians exclude [four warm-ups](results/optimized.csv).
- **Browser parity:** the experimental WebAssembly renderer matched native
  pixels for [14 views](results/parity.json) and [three exported PNGs](results/control.json).
  This test does not cover the interactive WebGL approximation.
- **GLB compression:** [meshopt](results/packed.json) reduced Ruby by 31.5%
  and Coins by 35.1%. These are file sizes, not render times.
- **Recipe and language tests:** [12 JSON recipes](results/batches.json) from
  three agents took 18–23 output tokens per line, excluding prompts and tools.
  [C++, Rust, JavaScript and Rattle](results/cross.json) were measured on
  isolated depth and field calculations, not full renders.

## Run the studies

From the repository root, use Python 3.9+ to recalculate the archived figures.
This reads the data only. It does not download software or start Blender.

```sh
python3 benchmarks/lab01/report.py
```

To render new Kilnray images on Linux, use GCC with C++20 and Node.js 24.
No npm packages are required. The water command also requires OpenMP.

```sh
sh benchmarks/lab01/run.sh check     # optics, fluid cache and depth tests
sh benchmarks/lab01/run.sh preview   # four 320 × 320 PPMs
sh benchmarks/lab01/run.sh sequence  # 96 frames at 540 × 540, three render workers
sh benchmarks/lab01/run.sh water     # 7,918 particles, 96 steps, four threads
```

Open `build/lab01/out/p1-0.ppm` for Coins. Filenames follow
`p<scene>-<frame>.ppm`. Preview and sequence reuse filenames; copy any outputs
you want to keep before switching modes. Allow 200 MB for the sequence.
The timing files in `build/lab01/` are local results, not replacements for
the archive. The Cycles, browser, compression and language runs are historical
records; the script reruns only the native Kilnray cases listed above.
