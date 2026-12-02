# DigitalDoorLight

English | [Deutsch](README.de.md)

A traffic light for your door: a LILYGO T-Display S3 AMOLED next to the door shows
green, yellow or red. You set it from your iPhone. Whoever stands at the door can tap
the display to ask whether they may come in, and you answer yes or no in the app.

## Status

Milestones 1 to 7 are done and tested on the device. Milestone 8, the battery as
backup, is built but switched off by default (see "Battery runtime"). App and display speak German and
English, more languages can be added (see "Languages").

- Hub and app: https://tuerampel-hub.chris-otto.workers.dev, test page at `/test`.
  Setup and operation: [hub/README.md](hub/README.md).
- Turning on push notifications: [hub/README.md](hub/README.md#notifications).
- Messages between display, hub and app: [docs/protocol.md](docs/protocol.md).

![All screens in English](docs/screens-en.png)

The image is rendered from the firmware code on a computer. From left: connecting,
free, please ask, do not disturb, request sent, come in, not now, no answer, update,
and do not disturb without a connection.

| No. | Goal | Status |
| --- | --- | --- |
| M1 | Display shows all states | done |
| M2 | Cloud hub is running | done |
| M3 | Display is connected to the hub | done |
| M4 | iPhone app controls the light | done |
| M5 | Requests while the app is open | done |
| M6 | Push notifications | done |
| M7 | Permanent operation at the door | done |
| M8 | Battery as backup | built, off until a battery is fitted |
| Extra | German and English in app and display | built, test pending |

## Hardware

- LILYGO T-Display S3 AMOLED, 1.91 inch, 240 x 536 pixels, touch version
- USB-C cable that carries data
- Optional, for M8: LiPo battery 3.7 V with a JST plug, 1.25 mm pitch, 2 pins. Check
  the polarity against the marking on the board before plugging it in, the plugs are
  not standardised. 1000 mAh or more.

## Flashing the firmware

1. Install [VS Code](https://code.visualstudio.com) and the "PlatformIO IDE" extension.
2. Clone this repository and open the `firmware` folder in VS Code, not the top folder.
3. In `firmware/include`, copy `secrets.example.h` to `secrets.h` and enter the Wi-Fi
   name, the Wi-Fi password and the display key. The key is the same as in the GitHub
   secret `HUB_DEVICE_KEY`. `secrets.h` never goes into the repository.
4. Connect the board with USB-C.
5. Click the "Upload" arrow in the PlatformIO bar at the bottom. The first run
   downloads compiler and libraries and takes a few minutes.

On the command line, `pio run -t upload` in the `firmware` folder does the same.

On first start the board stores Wi-Fi and display key from `secrets.h` in its flash.
After that it needs no cable: every change to `firmware/` on `main` is built by
GitHub, the hub offers it, and the display downloads it over Wi-Fi. Firmware built by
GitHub contains no secrets, the board uses the ones it stored.

A local build with uncommitted changes is named like `a1b2c3d4e5+lokal`. The board
does not replace such a firmware by itself until a clean version is flashed by cable.

## What the firmware does

- After start it shows "One moment, connecting to Wi-Fi", then "connecting to the
  hub". Once the hub answers, the display shows the current status.
- When the app or the test page changes the status, the display follows immediately.
- On yellow or red, a tap on the display sends a request. The BOOT button on the
  board works like a tap.
- During a request a 30 second countdown runs. "Cancel" at the bottom cancels it, a
  tap anywhere else does not.
- The answer shows as "Come in!" or "Not now", without an answer as "No answer".
  After 6 seconds or a tap the display returns to the status.
- Without a connection the icon at the top right shows a crossed-out Wi-Fi symbol and
  the field at the bottom says "Offline, please knock". It reconnects by itself: without
  Wi-Fi it logs on again every 20 seconds, after 3 minutes without the hub it rebuilds
  Wi-Fi, and after 10 minutes it restarts. A watchdog restarts the board if the firmware
  hangs for 90 seconds.
- Quiet hours: during the time set in the app, 10 pm to 7 am by default, the display
  stays dark. The first tap wakes it for 10 seconds, only the second one sends a
  request. It stays on during a request.
- Against burn-in the content moves by 4 pixels every 2 minutes.
- For running from a power bank, the board draws more current for 2 seconds every 7
  seconds so the power bank does not switch off. Invisible, also at night.
- Log: the board records restarts with their cause (power on, crash, brown-out,
  watchdog), Wi-Fi and hub drop-outs, updates and every 10 minutes a short report
  (uptime, Wi-Fi signal, free memory, pulses). The hub adds when the display connects
  and disconnects. The app shows the last 300 entries in Settings, "Log". Without a
  connection the board keeps up to 40 entries and sends them later.

  Does the power bank switch off? Then the log shows a gap: "Display getrennt", later
  "Start ... Grund: Strom eingeschaltet".
- When the hub offers a new firmware, the display downloads it as soon as no request
  is running and restarts. During the day it shows "Update" with progress, at night it
  stays dark. If the new firmware cannot reach the hub within 5 minutes, the board
  goes back to the old one. After three failures it skips that version.
- Display texts come in the language set in the app.
- Party mode (app, Settings): two dancing figures in changing colours replace the
  status, with a disco ball, streamers, balloons and falling confetti. Everyone may come in, so a tap sends no request, and the display stays on
  during quiet hours.
- On battery (USB unplugged, power cut) the display stays dark during the day too, a
  tap wakes it for 10 seconds. Wi-Fi saves power, the power bank pulse and updates
  pause. The app shows the charge level. Below 20 % the hub sends a push notification,
  once until the board is back on power or above 30 %. Back on USB, everything returns
  to normal and the battery charges.

### Battery runtime

With Wi-Fi on, the manufacturer gives 90 to over 230 mA. Power saving and the dark
display lower that, by how much only a measurement shows. As a rough estimate, a
1000 mAh battery lasts several hours up to about a day. The battery is a backup for
power cuts and moving the board, not a replacement for the power supply.

The board recognises USB by the voltage at GPIO4: with USB it should be about 5 V, on
battery at most 4.2 V. Without a battery attached this does not work: on a power bank
the board took itself for battery powered and went dark. Battery mode is therefore off
by default. To turn it on, add `-DTUERAMPEL_MIT_AKKU` to `build_flags` in
`firmware/platformio.ini` and commit it. Check the detection with the battery attached
first: the serial monitor shows the measured voltage in lines starting with "[strom]".

## Languages

App and display speak German and English.

- **App:** On first start it uses the device language, otherwise English. Change it in
  Settings, "App language". The choice applies per device, push notifications included.
- **Display:** Settings, "Display language". The hub passes it on to the display, the
  board remembers it.

**Adding a language to the app:** In `hub/public/sprachen`, copy `de.json`, for example
to `fr.json`, translate all texts and add the language to `index.json`. `{name}` are
placeholders and stay as they are. Keys ending in `_one` and `_other` are singular and
plural. `npm test` in the `hub` folder checks that nothing is missing.

**Adding a language to the display:** In `firmware/src/texts.cpp`, add a table like
`EN` and list it in `LANGUAGES`, then add the code to `DISPLAY_SPRACHEN` in
`hub/public/app.js`. The fonts contain only ASCII and German umlauts. Characters like
é or ñ need fonts regenerated with `firmware/tools/make_fonts.sh`.

## Troubleshooting

- **Upload does not find the board:** Hold the BOOT button, plug in the USB cable,
  release the button, upload again. Afterwards unplug and replug the board once.
- **Picture is upside down:** In `firmware/include/config.h`, change
  `DISPLAY_ROTATION` from 1 to 3 and flash again.
- **Display stays black:** Open the serial monitor in PlatformIO. If it says "Display
  nicht erkannt", the firmware did not recognise the board as the 1.91 inch touch model.
- **Too bright or too dark:** `DISPLAY_BRIGHTNESS` in the same file, 0 to 255.
- **Stuck at "connecting to Wi-Fi":** Check Wi-Fi name and password in `secrets.h`.
  The ESP32 only supports 2.4 GHz, not 5 GHz Wi-Fi.
- **Stuck at "connecting to the hub":** Usually the display key is wrong. The serial
  monitor then repeatedly shows "[hub] getrennt".
- **Build error "secrets.h fehlt":** See step 3 under "Flashing the firmware".
- **Power bank still switches off:** In `config.h`, lower `KEEPALIVE_INTERVAL_MS` or
  raise `KEEPALIVE_PULSE_MS`, at most 3000. Some power banks need more current than the
  board can draw without the display, then only a power supply helps.
- **Shows "Wi-Fi details missing":** The board never received a firmware with
  `secrets.h`. Flash once by cable.
- **New Wi-Fi or new key:** Update `secrets.h` and flash once by cable, the board then
  overwrites the stored values.
- **Battery level looks wrong:** The level comes from the voltage and drops under
  load. The serial monitor shows the measured voltage in lines starting with "[strom]".
  The curve is in `firmware/src/power.cpp`, the USB threshold `USB_DETECT_MV` in
  `config.h`.
- **Board keeps restarting or going offline:** Check Settings, "Log" in the app. The
  cause of each start is listed: "Strom eingeschaltet" means power was gone, for
  example a power bank switching off. "Unterspannung" means the supply is too weak.
- **Update does not arrive:** In the app, Settings, "Firmware" shows which version
  runs and which one the hub offers. The serial monitor shows lines starting with
  "[ota]".

## Repository layout

```
firmware/
  platformio.ini        Build configuration
  boards/               Board definition from the manufacturer
  include/config.h      Settings: rotation, brightness, hub, timeouts
  include/secrets.example.h  Template for Wi-Fi and display key
  include/lv_conf.h     LVGL configuration
  src/main.cpp          Start, BOOT button
  src/controller.cpp    Flow: status, request, answer, offline, night, update
  src/hub_client.cpp    Wi-Fi and WebSocket to the hub
  src/credentials.cpp   Wi-Fi and key in the board's flash
  src/ota.cpp           Update over Wi-Fi with fallback to the old firmware
  src/panel.cpp         Display on, off, brightness
  src/keepalive.cpp     Current pulse that keeps a power bank awake
  src/logbook.cpp       Log entries, sent to the hub
  src/party.cpp         Party screen: dancers, disco ball, streamers, balloons, confetti
  src/power.cpp         Power supply: USB or battery, charge level
  src/texts.cpp         Display texts per language
  src/ui.cpp, ui.h      The screens
  src/fonts/            Generated fonts and icons
  lib/LilyGo_AMOLED/    Display and touch driver from the manufacturer
  tools/make_fonts.sh   Regenerates the fonts
  tools/version.py      Sets the firmware version from git
hub/
  src/index.ts          Worker: routes, key check, test page
  src/door.ts           Durable Object: state, timeouts, distribution
  src/protocol.ts       Messages and their validation
  src/nacht.ts          Quiet hours: day or night, next change
  src/webpush.ts        Push notifications
  public/               The app: HTML, JavaScript, CSS, icons
  public/sprachen/      App texts per language
  test/                 Languages, push, quiet hours, flow test, post-deploy check
  README.md             Cloudflare setup (README.de.md in German)
.github/workflows/      Tests, firmware build, deploying the hub with the firmware
docs/protocol.md        Messages between display, hub and app (protocol.de.md in German)
docs/                   Images
```

The app lives in `hub/public`, the hub serves it. Code and code comments are in
German.

## Software used

| Part | License |
| --- | --- |
| [LVGL](https://github.com/lvgl/lvgl) 9.6.0 | MIT |
| [LilyGo-AMOLED-Series](https://github.com/Xinyuan-LilyGO/LilyGo-AMOLED-Series), copy in `firmware/lib` | MIT |
| [SensorLib](https://github.com/lewisxhe/SensorLib) 0.5.1 | MIT |
| [arduinoWebSockets](https://github.com/links2004/arduinoWebSockets) 2.7.2 | LGPL 2.1 |
| [ArduinoJson](https://github.com/bblanchon/ArduinoJson) 7.4.3 | MIT |
| Font [Space Grotesk](https://github.com/floriankarsten/space-grotesk) | SIL Open Font License 1.1 |
| Font [Inter](https://github.com/rsms/inter) | SIL Open Font License 1.1 |
| [Tabler Icons](https://github.com/tabler/tabler-icons) | MIT |
| [Wrangler](https://github.com/cloudflare/workers-sdk) 4.162.0, build only | MIT or Apache 2.0 |
| [http_ece](https://github.com/martinthomson/encrypted-content-encoding) 1.2.1, tests only | MIT |
