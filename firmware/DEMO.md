# Demo firmware (fw-demo-1)

A standalone build for showing the panel without the service or Home Assistant. It is
flashed over the air on top of the normal firmware and goes back the same way. The
partition table, Wi-Fi settings and NVS are left as they are.

## Buttons

| Button | Action |
|---|---|
| 1–7 | Invert the tile and keep it. Button 2 also switches the board LED. With the service connected the press goes to it too, so the real lights follow |
| 1, long | Auto demo: tiles 1–7 invert one by one every 2 s. Any button stops it |
| 8 | Full refresh (black, white, the frame) |
| 8, twice | The other built-in frame, partial refresh |
| 8, long | Diagnostics, 30 s or until a button |
| 1 + 8, 3 s | Back to the normal firmware: button 8 says yes, any other cancels |

The panel is refreshed in full only at start and on button 8, so after a long auto demo
press 8 to clear the ghosting.

The clock comes from NTP. Without Wi-Fi it starts at 2026-12-15 10:00.

## Build and flash

Run in `firmware/`. `include/secrets.h` is the same as for the normal firmware.

```bash
pio run -e demo
```

Through the service (`TABLO_API_TOKEN` and `TABLO_SERVICE` from the environment or
`service/.env`):

```bash
pio run -e demo-service -t upload
```

Straight to the board, with `TABLO_OTA_PASSWORD` set (espota prints the password in its
output):

```bash
pio run -e demo-ota -t upload --upload-port <board-ip>
```

`pio run -e demo -t upload` flashes over USB, but prefer the air: a USB flash writes the
first slot and resets the boot record, so it may overwrite the normal firmware, buttons
1 + 8 may have nothing to return to, and there is no trial start.

## Back to the normal firmware

1. **Buttons 1 + 8 for 3 s**, no network needed. The panel names the version in the other
   slot, checks the image and restarts into it. Do not hold button 1 at power-on: that is
   the flashing mode.
2. **Over the air**, as usual: `pio run -e service -t upload` (or `-e ota`). To send a
   saved image instead of a new build:
   `python3 tools/ota_service.py <path-to-image.bin>`.

Buttons 1 + 8 start the very image that ran before the demo. Way 2 with a new build
gives whatever the sources build now.

Tiles start off whatever the real lights are doing: with the service connected, a tile
can show the opposite of its light.

An update taken by the demo writes over the normal firmware in the other slot. If it
breaks off, buttons 1 + 8 have nothing to return to and say so; use way 2.

## If the demo does not start

After an update the bootloader starts the demo on trial. The demo confirms itself once
Wi-Fi is connected, or after 60 s of running without it. A restart before that brings the
previous firmware back. Right after the first flash the diagnostics should say
"Rollback: passed the trial at this start". If they say "no trial", do not count on this
safety net.

A demo that hangs without restarting needs a power cycle. If it has already confirmed
itself and misbehaves, use one of the two ways above, or flash over USB (hold button 1,
power up).

## Built-in frames

`src/demo/frames/*.bin` are drawn by the service's renderer from made-up data. The tile
icons follow the panel's current buttons (`ICONS` in the script). To redraw them:

```bash
cd ../service && uv run python ../firmware/tools/gen_demo_frames.py
```

PNG previews are written to `firmware/.pio/demo/`.

## Check before showing it

- Normal firmware → demo over the air, diagnostics show "passed the trial".
- Every button, and the double press of 8.
- Press 2 (LED on), then 3 (its tile must respond), then 2 (LED off); let the auto demo
  run past tile 3.
- With the service stopped, everything above still works.
- 1 + 8 → the normal firmware starts, Wi-Fi and the service link are back.
- Demo again → back with a normal over-the-air update.
- An hour on USB with no restart (uptime in the diagnostics).
