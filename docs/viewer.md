# Berry POP · interactive preview

Run these commands from the repository root after [setting up the example tools](setup.md).
The optional WebGL 2 viewer lets you inspect both Berry POP models.
It uses the same geometry generators but approximates the shading in real time.
**Use the CPU PNGs, not browser screenshots, to judge the offline renderer.**

```sh
pnpm --dir examples/berry-pop install --frozen-lockfile --ignore-scripts
make preview
python3 -m http.server 8000 --bind 127.0.0.1 --directory build/preview
```

Open [the local viewer](http://127.0.0.1:8000/) in a browser. Try
[original lighting on the raspberry](http://127.0.0.1:8000/?light=original#raspberry)
or [strawberry macro](http://127.0.0.1:8000/#macro). Stop the server with Ctrl+C.

![Interactive strawberry preview with fruit selector, HDR light and camera controls](viewer.png)

- Drag to rotate. Scroll or pinch to zoom around a point (50–500%).
- Pan with two fingers, Shift-drag or the Pan button. Double-click to reset.
- Focus the canvas for arrow keys, Shift+arrows, +/− and 0.
- Switch lighting without losing the camera pose. The HDR studio uses a
  procedural 256 × 128 environment, not a photograph.

## Reuse the viewer camera

The optional [camera controller](../viewer/camera.mjs) does not require the
C++ renderer. Call `attachCamera(canvas, draw, {width, height, panLimit})`
on a focusable canvas with `touch-action: none`. The draw callback receives
`(w, h, scale, x, y, yaw, pitch)`: CSS dimensions, scale, scene offsets and
angles in radians. The controller smooths motion during drag (36 ms) and
release (78 ms), honors reduced motion and stops scheduling frames at rest.
Call `update()` when lighting changes and `dispose()` on unmount.

[Viewer tests](testing.md#viewer) · [Back to Kilnray](../README.md)
