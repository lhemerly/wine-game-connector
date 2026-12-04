# Wine Game Connector

A Linux command-line connector for Wine games running in Gamescope. Capture RGB frames and MP4 clips through PipeWire, send mouse clicks to a focused X11 window, and send keyboard and mouse actions with SASH.

## Install

Build with a C11 compiler, Make, Linux UAPI headers, libX11, and libXtst. The CLI uses Bash and GNU coreutils. For capture, install PipeWire, jq, GStreamer with `pipewiresrc`, and FFmpeg with libx264.

```sh
make
make install PREFIX="$HOME/.local"
```

For a system-wide install, run `sudo make install` after building.

## Use

Select the Gamescope display, window ID, exact window class, and matching PipeWire node. Use `xprop -root _NET_ACTIVE_WINDOW` and `xprop -id WINDOW WM_CLASS` on the target display.

```sh
wine-game-connector nodes
wine-game-connector check "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS"
wine-game-connector frame "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS" "$NODE_ID" frame.rgb
wine-game-connector record "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS" "$NODE_ID" 20 clip.mp4
wine-game-connector click "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS" 640 400 3
wine-game-connector sash < fixtures/asymmetric.sash
wine-game-connector play-sash "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS" < fixtures/asymmetric.sash
```

- **Capture:** 960 × 540 RGB24 frames or silent MP4 clips at 12 fps, up to 60 seconds.
- **Mouse:** left (1), middle (2), and right (3) clicks in native window pixels.
- **SASH:** six timed slices over 200 ms. Preview an action as CSV, or send it to a focused X11 window. Actions accept names from the target X11 keyboard map (such as `1`, `Tab`, `F5`, and `Shift_R`) or a native keycode as `code:NN`. They also carry three mouse buttons, relative movement, and vertical scrolling. Each action releases its held keys and buttons at the end.

Use a dedicated Gamescope session for the target window. The connector checks the focused window during input and capture.

Use space-separated keys in a slice for chords. A key name selects the physical key; add a modifier explicitly when needed. In CSV previews, extended keysyms use event type 3 and native keycodes use type 4. Existing event codes keep their original meaning.

## Development

Run `make check` with Python 3. The animated X11 fixture in `fixtures/moving-window.c` prints mouse press and release events for integration testing.
