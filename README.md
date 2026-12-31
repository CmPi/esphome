# ESPHome Configs and Components

This repository holds ESPHome configuration files built from layers: one
board, one app, optional profile, sensors and shared packages, plus keys and
a few custom C++ helpers. The YAML files are examples and templates.
Adapt them to your own hardware, network and needs before using them in
production.

## Getting started

1. Install ESPHome:

   ```bash
   pip install esphome
   # or use the docker/dashboard installer from esphome.io
   ```

2. Create `secrets.yaml` with your Wi-Fi credentials and other secrets
   (`wifi_ssid`, `wifi_password`, `webe_api`, `webe_usrm`, `webe_usrk`,
   `hotspot_ssid` / `hotspot_password` for portable devices, and
   `mqtt_broker`, `mqtt_username`, `mqtt_password` for the Trigboard).
   This file is not tracked.

3. Validate, compile or flash a device:

   ```bash
   esphome compile f81c8c.yaml
   esphome run f81c8c.yaml   # builds and flashes (interactive)
   ```

## Repository structure

A device file (`<mac>.yaml`, or `<prefix>-<mac>.yaml` such as
`cam-ba91ec.yaml`) describes one physical unit. It picks its layers, from
hardware to software, and adds what is specific to that unit (see
[Device file](#device-file)):

| Layer    | Folder      | How many    | Holds |
|----------|-------------|-------------|-------|
| board    | `board/`    | exactly one | Hardware: SoC, flash size, soldered parts and their pins (LED, SD card, I²C socket) |
| app      | `app/`      | exactly one | Application: what the device does (logger, camera, audio player, display…) |
| profile  | `profile/`  | zero or one | How the device lives: `portable.yaml` (may run offline, hotspot, DHCP) or none (fixed, mains powered, static IP) |
| sensors  | `sensors/`  | any         | One file per sensor. Each one feeds `cmd_on_sensor_value` and nothing else. |
| packages | `packages/` | any         | Shared plumbing: `core.yaml` (sensor pipeline), `i2c.yaml`, `sd.yaml`, `sync.yaml`, `webe.yaml`, status packages… |

Folder names follow the count: `board/`, `app/` and `profile/` are singular
because a device takes at most one of each; plural folders hold files a
device may take several of.

Sensor or package? A file goes in `sensors/` when it produces values for the
pipeline (it calls `cmd_on_sensor_value`) and owns no shared resource. A file
that sets up something others use (a bus, the SD card, Wi-Fi, a hook) goes in
`packages/`. Sensor files are named after the bus they need:
`i2c.scd4x.yaml` needs `packages/i2c.yaml`.

Other folders:

- `keys/` — helper YAML snippets for logging and scripts (not secrets).
- `fonts/` — BDF fonts used by display devices.
- `sounds/` — audio files (e.g. `startup.wav` for audio players).
- `src/` — custom C++ helpers (`met.cpp`, `sysinfo.cpp`, etc.), compiled
  when a YAML refers to them.
- `secrets.yaml` — local secrets, not tracked: add your own copy.

### Device file

The board and the app say what every unit of that kind has. The device file
adds what only this unit has:

- **Identity:** `device_sn` (short name, shown in Home Assistant),
  `device_lc` (last 6 hex digits of the MAC address), `host16` (last part
  of the static IP). Some apps also take `old_host16`, the last part of the
  IP the firmware has *now*, used as the OTA target while the IP is changed
  (Trigboard: keep it equal to `host16` otherwise).
- **Wiring:** pins of parts added to this unit and not on the board, e.g.
  `i2c_scl` / `i2c_sda` for an external sensor.
- **Settings:** app options that vary per unit, e.g. `cam_vertical_flip`
  for a camera mounted upside down.
- **Extra layers:** sensors and packages beyond those the app brings.
- **Own YAML, if needed:** a component used by this unit only can go below
  `packages:`. When a second unit needs it, move it to `sensors/` or
  `packages/`.

Two units of the same kind, same board and app:

```yaml
# f818b0.yaml — BLE presence only
substitutions:
  device_sn: "BLE"
  device_lc: "f818b0"
  host16: 150

packages:
  - !include board/ttgo-t8-v1.7.1.yaml   # exactly one board
  - !include app/logger.yaml             # exactly one app
  - !include sensors/ble.presence.yaml
```

```yaml
# f81c8c.yaml — same, plus an SCD40 wired on GPIO22/23
substitutions:
  device_sn: "BLE and CO2"
  device_lc: "f81c8c"
  host16: 151
  i2c_scl: GPIO22                        # wiring of this unit
  i2c_sda: GPIO23

packages:
  - !include board/ttgo-t8-v1.7.1.yaml
  - !include app/logger.yaml
  - !include packages/i2c.yaml           # bus needed by the sensor
  - !include sensors/i2c.scd4x.yaml
  - !include sensors/ble.presence.yaml
```

Keep the ESPConnect / esptool report (chip, MAC, flash, USB port, buttons)
as a comment at the end of the file.

Host names are built from `device_type` and `device_lc` and must stay within
15 characters.

### Boards

| File | Hardware |
|------|----------|
| `board/ttgo-t8-v1.7.1.yaml` | LilyGO TTGO T8 V1.7.1: ESP32-D0WDQ6, 16 MB flash, CP2102, microSD (SPI), LiPo charger, external antenna |
| `board/yd-esp32-23.yaml` | YD-ESP32-23: ESP32-S3, 16 MB flash, 8 MB PSRAM, native USB + FT232R, WS2812 RGB LED on GPIO48 |
| `board/esp32-cam.yaml` | Generic ESP32-CAM, I²C on GPIO26/27 |
| `board/sonoff-s20.yaml` | Sonoff S20 plug: ESP8266, 1 MB flash, relay GPIO12, button GPIO0, LED GPIO13 |
| `board/sonoff-pow.yaml` | Sonoff POW R1: as above, LED GPIO15, HLW8012 power chip (GPIO5/14/13) |
| `board/sonoff-th.yaml` | Sonoff TH: as S20, plus sensor jack (1-Wire on GPIO14) |
| `board/h801.yaml` | H801 LED strip controller: ESP8266, 1 MB flash, PWM outputs for red GPIO15, green GPIO13, blue GPIO12, warm white GPIO14, cold white GPIO4 |
| `board/trigboard_v7.yaml` | Trigboard V7: ESP8266 (ESP-12E), 4 MB flash, status LED on inverted GPIO0, wake input GPIO16, power-off (DONE) output GPIO15 |

### Apps

| File | Purpose |
|------|---------|
| `app/logger.yaml` | Sensors + SD card journal, keeps recording without Wi-Fi |
| `app/mini-cam.yaml` | ESP32-CAM camera: stream, snapshot, scheduled shots to Home Assistant |
| `app/ma2line.yaml` | Music Assistant to a speaker line input (Sendspin, I²S DAC) |
| `app/switch.yaml` | Relay switch: relay, button, status LED; hook `cmd_on_relay_off` |
| `app/switch.dual.yaml` | Two relays switches: relay, button, status LED; hook `cmd_on_relay_off` |
| `app/sonoff-mini.yaml` | Wi-Fi + OTA only, for two-stage updates of 1 MB ESP8266 boards |
| `app/rgb-ww-cw.yaml` | RGB + warm white + cold white lamp (see [Lamp](#lamp)) |
| `app/trigboard_v7.yaml` | Battery door/contact reporter: MQTT + HTTP report on each wake, then power-off (see [Trigboard V7](#trigboard-v7)) |

### Sensors

| File | Keys | Needs |
|------|------|-------|
| `sensors/i2c.scd4x.yaml` | `co2`, `temp`, `hygro` | `packages/i2c.yaml` |
| `sensors/i2c.gy30.yaml` | `lux` | `packages/i2c.yaml` |
| `sensors/ble.presence.yaml` | `iphone16`, `nokiax20`, `seginus1`, `scanwtch`, `seginus2` (1 = present, 0 = absent) | ESP32 BLE |
| `sensors/hlw8012.yaml` | `power`, `energy`, `volt`, `amp` | HLW8012 pins from the board |
| `sensors/one_wire.dallas.yaml` | `temp` | `one_wire_pin` from the board |

### Feature packages

| File | Adds | Needs |
|------|------|-------|
| `packages/relay.off-timer.yaml` | Auto-off countdown: buttons, `start_auto_off` / `cancel_auto_off` actions, "Remaining" | `app/switch.yaml` |
| `packages/relay.no-off-if-running.yaml` | "Too early switch-off protection": refuses a remote "off" while power > 10 W (`running_threshold_w`). The physical button always works. | `app/switch.yaml`, `sensors/hlw8012.yaml` |
| `packages/relay.auto-off-once-no-more-running.yaml` | "Auto-off when finished": once the appliance was seen running, turns the relay off after it stays at or below `running_threshold_w` for `finished_delay_s` (120 s) | `app/switch.yaml`, `sensors/hlw8012.yaml` |
| `packages/trigboard.2n7000.yaml` | `door_state` (`open` / `closed` / `unknown`): waits for the door to close after a contact wake, adds the Home Assistant sensor. Substitutions `state_pin` (required), `reed_sense` (`true`), `reed_duration` (120 s) | `app/trigboard_v7.yaml`, included after it |
| `packages/status.lamp.yaml` | Wi-Fi status shown in blue on the lamp itself, only if the lamp is off: `wifi_status_brightness` (0.5) | `app/rgb-ww-cw.yaml` (brings it) |

### Lamp

`app/rgb-ww-cw.yaml` with `board/h801.yaml`. A device file only needs the
identity substitutions and these two layers.

Home Assistant gets:

| Entity | Does |
|--------|------|
| `Light` | on/off, brightness, color, color temperature (2700 K to 6500 K), effects `Christmas` and `Alert` |
| `Mode` | select: `Warm white`, `Cold white`, `Red`, `Green`, `Blue`, `Christmas`, `Alert`; shows `Custom` for any other setting |
| `WhatsApp Notify`, `Signal Notify` | buttons: green or blue for 10 s, then back to the previous state |

- **White or color, not both** (`color_interlock`). Both white channels are
  fully on around the middle of the color temperature range.
- **Fades:** `cmd_turn_on` 5 s, `cmd_turn_off` 3 s, light card 3 s
  (`fade_on`, `fade_off`, `fade_default`; keep `fade_on_ms` equal to
  `fade_on`). The effects have their own, faster transitions.
- **Effects** keep running when a color is picked on the light card. Pick a
  color in `Mode`, set the effect to `None` or turn the light off.
- **Same script names as the switch:** `cmd_turn_on`, `cmd_turn_off` and
  their `_action_requested` forms; `cmd_on_relay_off` runs when the light
  turns off.
- **Wi-Fi status** (`status.lamp.yaml`): fast blue pulse while connecting
  after boot, slow blue pulse when Wi-Fi is lost, off once connected. The
  light state in Home Assistant is not changed.

### Trigboard V7

`app/trigboard_v7.yaml` with `board/trigboard_v7.yaml` (ESP-12E, 4 MB) and,
optionally, `packages/trigboard.2n7000.yaml`. Examples: `tb7-4b0f47.yaml`,
`tb7-4b417a.yaml`. Hardware: [TrigBoard](https://www.kevindarrah.com/wiki/index.php/TrigBoardStillOn).

**Power model.** The board is unpowered between events. A contact pulse or
the hourly TPL5111 timer powers it up; driving DONE (GPIO15) HIGH cuts the
power again. ESPHome `deep_sleep` is not used, `safe_mode` is disabled (a
short boot on every wake would look like a boot loop) and `reboot_timeout`
is `0s` everywhere.

**Wake sequence.**

1. `src/early_wake.h` reads the wake pin (GPIO16) before anything else:
   LOW = contact (external wake), HIGH = timer wake.
2. The battery is read with Wi-Fi still off.
3. It reports if the wake is a contact, or `heartbeat` is `1`, or the
   battery is below `battery_low_volts` (3.4 V). Otherwise it powers off.
4. `report`: Wi-Fi (15 s max), MQTT (4 s max), then an HTTP POST to
   `webe_api`. If Wi-Fi is not up the event is lost (no retry).
5. `cmd_power_off` pulses DONE. A 60 s watchdog (`cmd_awake_limit`) forces
   it if the network or server hangs.

The event is `trigger` (contact), else `low_battery`, else `heartbeat`.

**Payload** (MQTT and HTTP):

```json
{"app":"myHomLab","fm":"mhl-tb7-4b417a","cmd":"trigger","battery":3.95,
 "battery_low":false,"wifi":{"rssi":-60,"ip":"192.168.0.233","mac":"CC:50:E3:4B:41:7A"},
 "versions":{"app":"2.2026.352.0","board":"1.2026.349.0"}}
```

**MQTT topics** (prefix `trigboard/<host_name>/`):

| Topic | Retained | Content |
|-------|----------|---------|
| `event` | no | Payload above, once per report |
| `last` | yes | Last payload (Home Assistant sensors read it) |
| `door_state` | yes | `open`, `closed`, `unknown` (needs the 2N7000 package for `closed`) |
| `maintenance` | yes | `ON` while in maintenance mode, else `OFF` |
| `stay_awake` | yes | Publish `ON` to request maintenance on the next wake; the board resets it to `OFF` |

There is no birth/will message: the board is offline almost all the time.

**Door state** (`trigboard.2n7000.yaml`). A contact wake publishes `open`,
then waits up to `reed_duration` for `state_pin` to go LOW (door closed) and
publishes `closed`, or `unknown` on timeout. On a timer wake it only corrects
the retained value to `closed` if the pin is LOW. With `reed_sense: "false"`
the state after 5 s is always `unknown`. `state_pin` must be defined in the
device file in both cases.

**Maintenance mode** (OTA). Either publish `ON` to `stay_awake` before the
next wake, or hold the wake button during power-off. The board stays up for
`maintenance_time` (3 min) with Wi-Fi on, sends the Home Assistant discovery
messages (retained, so only sent here) and accepts an OTA update. Flashing
goes through `old_host16`: change `host16` and `old_host16` in two steps
when the IP changes.

Per-board settings: `battery_offset` (ADC calibration, volts), `heartbeat`,
`state_pin`, `host16` / `old_host16`.

### Two-stage updates (1 MB ESP8266)

When the full firmware no longer fits next to the running one for OTA, swap
`app/switch.yaml` for `app/sonoff-mini.yaml` in the device file,
leave out sensors and `relay.*` packages, flash, then swap back and flash
again. Same board, same host name and IP.

## Sensor pipeline

```
sensor on_value ─► cmd_on_sensor_value(key, value)        core.yaml
                     │ gate: per key, >= sensor_min_interval_s,
                     │ unchanged values only every sensor_heartbeat_s
                     ▼
                   cmd_on_sensor_publish(key, value)       extended by outputs
                     ├─► SD journal, always                sd.yaml
                     └─► live push, when online            webe.yaml
SD journal ─► batch upload when online, resumes after      sync.yaml
              a dropped connection
```

Rules:
- A sensor never talks to an output directly. It calls
  `cmd_on_sensor_value` with a short key (8 characters or fewer: `temp`,
  `co2`, `hygro`, `lux`).
- Outputs extend `cmd_on_sensor_publish`, never `cmd_on_sensor_value`.

Gate settings (substitutions in `core.yaml`):

| Substitution | Default | Meaning |
|--------------|---------|---------|
| `sensor_min_interval_s` | 60 | A key is never published more often than this |
| `sensor_heartbeat_s` | 900 | An unchanged value is re-published at most this often |
| `status_boot_grace_s` | 60 | After boot, `connecting` lasts at most this long |

Sensor call example:

```yaml
on_value:
  script.execute: { id: cmd_on_sensor_value, name: "co2", value: !lambda "return x;" }
```

The script parameter is `name` (ESPHome does not accept `key` as a
parameter name); this document calls it "key".

Binary sensors (e.g. BLE presence) send `1` / `0`. Because the gate may drop
a change that comes less than `sensor_min_interval_s` after the previous one,
they also re-send their current state every 60 s from an `interval`: a
dropped change goes out on the next pass, and unchanged states are still
limited to one every `sensor_heartbeat_s` by the gate.

## Online / offline

The SD journal is the device's own record. webe gets the same data twice:
- live, as each value is measured;
- later, in batches from the journal.

So the server stores the journal batches. It uses live values only as
"latest value", except for devices without an SD card, which only send live
values.

Typical outdoor use: boot on the phone hotspot so the clock gets set over
the internet (SNTP), then leave the device running. The clock keeps running
offline until the next reboot. `profile/portable.yaml` stops ESPHome from
rebooting the device after 15 min without Wi-Fi or Home Assistant.

If the device reboots with no network, the clock is unknown. Lines then go
to `log/Bnnnnn.CSV` with the boot number and seconds since boot.
- If the device goes online later in the same boot, the server works out
  their time.
- Otherwise the last timestamp of the previous boot gives a lower bound.
- A battery-backed real-time clock chip (PCF8563 / DS3231) removes this case
  completely.

## Hooks

Base packages define empty scripts that other packages extend with
`- id: !extend <hook>`. The status packages (`status.led`, `status.text`,
`status.ws2812`) only extend these hooks.

| Hook                        | Defined in          | Called when                    |
|-----------------------------|---------------------|--------------------------------|
| `cmd_on_esphome_boot`       | `esphome.dio.yaml`, `esphome.esp8266.yaml` | boot (priority -100) |
| `cmd_on_esphome_update`     | `esphome.dio.yaml`  | firmware version changed       |
| `cmd_on_wifi_connect`       | `wifi-mdns.yaml`    | Wi-Fi connected                |
| `cmd_on_wifi_disconnect`    | `wifi-mdns.yaml`    | Wi-Fi lost                     |
| `cmd_on_ota_begin` / `_end` | `api-ota.yaml`      | OTA update                     |
| `cmd_on_sensor_publish`     | `core.yaml`        | a sensor value passed the gate |
| `cmd_on_status`             | `core.yaml`        | device status changed (below)  |
| `cmd_on_relay_off`          | `app/switch.yaml`, `app/rgb-ww-cw.yaml` | relay or lamp turned off (any cause) |

A hook must be defined before it is extended: include `core.yaml` early.

To run something at boot, extend `cmd_on_esphome_boot`. Do not add another
`esphome: on_boot:` block.

## Device status

The status packages react to the device status, not to raw Wi-Fi events.
- `core.yaml` works out the status every second from Wi-Fi, the clock
  (`g_clock_ok`, set by SNTP in `sd.yaml`), the SD card (`g_journal_ok`) and
  the upload (`g_sync_busy`).
- It calls `cmd_on_status(state)` only when the status changes.
- OTA keeps its own events. After OTA, the status is refreshed.

| state        | meaning                                   | LED        | RGB          | screen                |
|--------------|-------------------------------------------|------------|--------------|-----------------------|
| `connecting` | no Wi-Fi yet since boot (first 60 s)      | fast blink | blue pulse   | connecting...         |
| `time_wait`  | online, SD present, clock not set yet     | fast blink | blue pulse   | WiFi OK, no clock yet |
| `online`     | online, clock set                         | off        | off          | online, ready         |
| `uploading`  | online, sending the SD backlog            | short tick | green pulse  | uploading SD log...   |
| `logging`    | offline, logging to SD with a valid clock | off        | off          | offline, logging SD   |
| `noclock`    | offline, logging to SD, clock never set   | rare flash | orange pulse | NO CLOCK! hotspot?    |
| `offline`    | offline, no SD: values are lost           | slow blink | red pulse    | WiFi disconnected     |

Devices without an SD card never show `time_wait`, `logging` or `noclock`.

The lamp and the Trigboard do not use `core.yaml`: `status.lamp.yaml` follows
the boot and Wi-Fi hooks directly, and the Trigboard uses `status.none.yaml`.

Outdoors: boot on the hotspot. When the LED stops blinking (screen:
"online, ready"), the clock is set and the device can be left alone.
Losing Wi-Fi afterwards is silent (`logging`).

## Networks (portable profile)

`profile/portable.yaml` makes these changes to `wifi-mdns.yaml` and
`api-ota.yaml`:
- **No automatic reboots:** `reboot_timeout: 0s` for both Wi-Fi and the
  Home Assistant API.
- **DHCP instead of the static IP:** a phone hotspot uses another subnet, so
  a 192.168.0.x address would give the device no route.
- **Scan before connecting:** `fast_connect` is off, so the device picks the
  best known network instead of going straight to the last one used.
- **Hotspot added:** the `hotspot_ssid` / `hotspot_password` secrets become
  a third network.

## SD card layout

```
BOOT.TXT          boot counter
SYNC.TXT          "<file> <bytes uploaded>" per file in log/
log/YYYYMMDD.CSV  journal, UTC day
log/Bnnnnn.CSV    journal, boot nnnnn before the clock was known
sent/             fully uploaded files
```

Line: `ts;boot;up;key;value`, e.g. `2026-12-07T19:30:00Z;3;5412;co2;412.00`

The SD card uses the SPI pins from the board file (`spi_sck`, `spi_mosi`,
`spi_miso`, `spi_cs`) and the `sd_spi_card` external component.

## webe `batch` command (server)

Request: `{app, cmd:"batch", fm, file, format, lines, token}`.
- Answer 200 only once the lines are stored. Anything else means the device
  sends them again.
- Be idempotent: deduplicate on `fm + boot + up + key`.

## Custom C++ components

- `src/` holds small C++ helpers for ESPHome. They are compiled with the
  firmware when a YAML refers to them.
- `packages/sd_journal.h` (namespace `sdj`) writes the SD journal.
- To change their behaviour, edit the `.cpp` / `.h` files and run
  `esphome compile <device>.yaml` again.

## Contributing

- New hardware: add a `board/` file. New behaviour: add an `app/` file.
  New measurement: add a `sensors/` file that only calls
  `cmd_on_sensor_value`.
- Versions: `app_version` is `<version>.<year>.<day of the year>`, with
  1 January as day 1 (in PHP: `date('z') + 1`). The Trigboard app and board
  files add a fourth part, the revision of the day:
  `<version>.<year>.<day>.<n>` (`app_version`, `board_cfg_version`).
- Never commit `secrets.yaml`: keep secrets local.
- Open an issue or submit a PR describing the device and your changes.

## License

See the `LICENSE` file in the repository root.
