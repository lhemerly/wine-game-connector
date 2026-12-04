# Wine Game Connector

A Linux command-line connector for Wine games running in Gamescope. Capture RGB frames and MP4 clips through PipeWire, send mouse clicks to a focused X11 window, and decode SASH actions into CSV event schedules.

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
```

- **Capture:** 960 × 540 RGB24 frames or silent MP4 clips at 12 fps, up to 60 seconds.
- **Mouse:** left (1), middle (2), and right (3) clicks in native window pixels.
- **SASH:** one 200 ms action decoded into six timed slices, printed as CSV.

Use a dedicated Gamescope session for the target window. The connector checks X11 focus before clicking and during capture.

## Development

Run `make check` with Python 3. The animated X11 fixture in `fixtures/moving-window.c` prints mouse press and release events for integration testing.
