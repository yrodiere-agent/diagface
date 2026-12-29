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

## Inspect and repeat

Read startup output from the install command. To capture logs during an interaction, run `pebble logs --emulator emery --vnc` in a second terminal and stop it with Ctrl-C when finished. Omit `--logs` for install-only runs. If a screenshot differs from the intended state, fix the discrepancy, rebuild, reinstall and inspect a fresh screenshot.

The emulator buttons are back, up, select and down. Use these commands for interactions beyond a single click:

```sh
pebble emu-button --emulator emery --vnc click back --duration 2000
pebble emu-button --emulator emery --vnc click down --repeat 5 --interval 100
pebble emu-button --emulator emery --vnc push up
pebble emu-button --emulator emery --vnc release
```

For secondary display checks, substitute the platform name in each emulator command. Chalk (Pebble Time Round) and gabbro (Pebble Round 2) cover round layouts. Aplite (Pebble Classic) and diorite (Pebble 2) cover smaller monochrome screens. Basalt is Pebble Time and flint is Pebble 2 Duo.

Use `pebble clean` for a fresh build and `pebble <subcommand> --help` for command options.
