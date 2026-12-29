---
name: pebble-verify
description: Build a Pebble C project and verify its behavior on the headless Pebble Time 2 emulator after app changes.
---

Build all targets declared in package.json. Exercise the changed behavior on Pebble Time 2 (emery). Check another size, shape or color mode when the change affects it and the emulator is available.

```sh
pebble build
pebble install --emulator emery --vnc --logs
# Stop the log stream with Ctrl-C after startup.
pebble screenshot --emulator emery --vnc --scale 6 --no-open /tmp/pebble-emery.png
```

Open the screenshot and compare it with the requested behavior or reference. For interactive apps, exercise the relevant action (for example, `pebble emu-button --emulator emery --vnc click select`), then capture and inspect the resulting state. For a watchface, observe the relevant display update. Keep screenshots outside the checkout unless requested as deliverables.

Use `--vnc` on every headless emulator command. Close live logs promptly, especially on physical hardware where streaming keeps Bluetooth active.
