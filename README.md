# DualSense Web 1.0

A standalone PS5 homebrew payload that measures DualSense stick drift and applies a
**circular deadzone inside the running game**, controlled from a web dashboard on your
PC or phone.

> **Generative AI disclosure**
>
> The code in this project was written with generative AI. See the
> [third-party notices](THIRD_PARTY_NOTICES.md) for code attribution and references.

![DualSense Web dashboard showing live stick readings and deadzone controls](docs/images/dashboard.png)

- Live view of both sticks and a resting-drift measurement that suggests a radius.
- Per-stick circular deadzone applied to the game process (no game patching on disk).
- Optional auto-apply to every game you open, with the panel closed.
- Dashboard, logs and PS5 notifications in English, Português, Español, Français and Deutsch.

> Tested on firmware **12.00** only. Other firmwares fall back to a generic profile
> and may or may not work. Use at your own risk.

## Requirements

- A PS5 able to run homebrew payloads, with an ELF loader listening (e.g. `elfldr` on port 9021).
- To build: the [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk) and Python 3.

## Usage

1. Send the payload to the ELF loader:
   ```
   curl --data-binary @dualsense-web.elf http://<PS5-IP>:9021/
   ```
2. Open `http://<PS5-IP>:3333/` in a browser on the same network.
3. Move both sticks until the dashboard shows the controller as connected.
4. Optional: click **Measure drift** with the sticks released to get a suggested radius.
5. Open a game, set the radii and click **Apply deadzone**. **Disable** restores the game.
6. Turn on **Apply automatically in every game** to have it applied ~3 s after each game starts.

The payload shows up as `dualsense-web.elf` in payload managers. Sending it again
replaces the running instance. It has to be sent again after every console reboot.

### Settings file

Settings are stored in `/data/antidrift/config.json` and read at startup:

```json
{ "auto": true, "left": 26, "right": 0, "lang": "en" }
```

`left`/`right` are radii from 0 to 127 (0 disables that stick), `lang` is one of
`en`, `pt`, `es`, `fr`, `de`. A session log is written to `/data/dualsense-web.log`.

## How it works

- **Reading the controller.** A background payload cannot open the pad
  (`scePadOpen` returns `ALREADY_OPENED`, SceShellUI owns it), so the dashboard reads
  the live `ScePadData` sample straight from SceShellUI's memory. The sample is found by
  scanning libScePad and locking onto the slot whose axes move while you move the sticks.
- **Applying the deadzone.** Each game has its own copy of libScePad. The payload finds
  the game process (`eboot.bin`), resolves the `scePadRead*` thunks by symbol, writes a
  small stub into a code cave of that libScePad and redirects the thunks to it. The stub
  calls the original reader and centers any stick inside the circle. Every write is read
  back and verified; **Disable** (or **Stop server** in the dashboard) restores the original bytes.
  Nothing is written to disk besides the settings file and the log.

## Firmware profiles

Everything that can be discovered at runtime is (functions by symbol, the live sample by
scanning, the cave by scanning). The remaining per-firmware assumptions — sample layout,
Ext record size, scan window and expected reader offsets — live in `src/fw_profiles.c`.
The dashboard's **Firmware** section can generate a technical report for the current
console, ending with a ready-made profile entry.

## Building

```
make PS5_PAYLOAD_SDK=/opt/ps5-payload-sdk
```

`src/dashboard.html` is embedded into the binary by `src/embed.py`. Log and notification
strings live in `src/gen_i18n.py`, which generates `src/i18n.h` and checks that every
translation uses the same format arguments; dashboard strings are in the `I18N`
object inside `src/dashboard.html`.

## Directional preview

Each stick can show a circular preview or a cone aimed in a chosen direction.
The existing radius slider sets the reach. Direction is clockwise from straight
up at 0°, and aperture is the full opening angle. **Save values** persists the
mode, direction, aperture and radius for each stick in `config.json`.

Cone mode is available in the dashboard preview. To apply the circular filter
in a game, select Circle for both sticks and save the settings.

## Source layout

The Makefile and project documentation are in the repository root. The C sources, headers, generators and dashboard are in `src/`.

| File | Purpose |
|---|---|
| `src/main.c` | Startup, single-instance handling, main loop |
| `src/app.c` | Application state: config, auto-apply, calibration, actions from the dashboard |
| `src/pad.c` | Locating and reading the live controller sample in SceShellUI |
| `src/calibration.c` | Resting-drift measurement and radius suggestion |
| `src/game_session.c` | Following the game process and preparing the hook |
| `src/ps5_deadzone.c` | Inline hook and deadzone stub in the game's libScePad |
| `src/ps5_platform.c` | PS5/SDK wrappers (process lookup, memory reads, notifications) |
| `src/fw_profiles.c/.h` | Per-firmware assumptions |
| `src/fw_report.c` | Firmware report shown in the dashboard |
| `src/config.c` | `config.json` load/save |
| `src/app_log.c` | Translated session log and notifications |
| `src/web.c` | Non-blocking HTTP server and JSON API |
| `src/dashboard.html` | Web dashboard |

## Credits

- [PS5 Payload SDK](https://github.com/ps5-payload-dev/sdk)
- `ScePadData` layout as used by the PS5 backend of [SDL](https://github.com/ps5-payload-dev/SDL)
- [driftcheck5](https://github.com/felipemelchior/driftcheck5) by felipemelchior: drift
  checking on PS5, consulted as a reference for reading the DualSense
- [ps5-dualsense-deadzone](https://github.com/Iziman127/ps5-dualsense-deadzone) by
  Iziman127. See the [third-party notices](THIRD_PARTY_NOTICES.md) for attribution
  of the related process, memory, and filter code.

## License

DualSense Web is licensed under the GNU General Public License, version 3 or
any later version (`GPL-3.0-or-later`). See [LICENSE](LICENSE).

When distributing an ELF, provide the corresponding source for that build,
including the Makefile and the scripts used to generate build inputs.
