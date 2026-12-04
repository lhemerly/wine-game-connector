# Wine Game Connector

A local command-line utility for game UI testing under Wine and Gamescope on Linux. Use it to obtain screenshots or a short clip and issue an explicit, one-off mouse click to a verified X11 window. It does not run a model, launch Battle.net, enter credentials, or queue matches.

## Build and install

Build dependencies: a C11 compiler, Make, libX11, libXtst, and Linux UAPI headers. Python 3 is used only for the test suite. Capture additionally needs PipeWire (`pw-dump`), jq, FFmpeg with libx264, and GStreamer with `pipewiresrc`, `videoconvert`, `videoscale`, and `videorate`. The command uses Bash and GNU coreutils.

```sh
make check
make install PREFIX="$HOME/.local"   # On the current user's PATH
# For all users, first review the Makefile, then:
sudo make install                   # Defaults to /usr/local/bin
```

## Run

Use a dedicated Gamescope session that contains only the intended test application. Determine the target display, focused window ID and exact class (for example with `xprop -root _NET_ACTIVE_WINDOW` and `xprop -id WINDOW WM_CLASS` on that display). If multiple Gamescope capture sources exist, verify that your chosen node is from the same session as the target display; the connector cannot infer this mapping.

```sh
wine-game-connector nodes
wine-game-connector check "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS"
wine-game-connector frame "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS" "$NODE_ID" frame.rgb
wine-game-connector record "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS" "$NODE_ID" 20 clip.mp4
wine-game-connector click "$DISPLAY_ID" "$WINDOW_ID" "$WINDOW_CLASS" 640 400 3
wine-game-connector sash < fixtures/asymmetric.sash
```

`frame` produces packed RGB24, 960×540. `record` writes a silent MP4 at 12 fps, up to 60 seconds. Neither overwrites its output path. Click coordinates are **native window pixels**, not coordinates from the scaled capture. Buttons 1, 2, and 3 are left, middle, and right. Input requires the exact focused X11 window and checks that the point is unobstructed. X11 checks cannot see compositor-wide focus; use an isolated Gamescope session. The recorder checks focus periodically and discards the output if it observes a change. Do not film sign-in or private content.

`sash` decodes one action into a CSV event schedule and is dry-run only. It handles a limited key vocabulary and six input slices over 200 ms. No global input, `/dev/uinput`, privileged service, kernel changes, or continuous keyboard dispatcher are included. This is a utility for local or permitted testing, not an autonomous gameplay loop.

The underlying Gamescope capture and XTest clicks were originally exercised on a Battle.net to Heroes of the Storm bot-only run. That recording does not establish model or native Wayland input compatibility.

For an isolated diagnostic target, compile `fixtures/moving-window.c` with
`cc -O2 fixtures/moving-window.c -o moving-window -lX11`, then run
`gamescope -w 960 -h 540 -b -- ./moving-window`. It prints its display and
window ID, animates a rectangle, and prints button presses and releases. The
window class is `ConnectorFixture`. Use the new PipeWire ID reported by
`wine-game-connector nodes`.
