# batmon5

Battery monitor for a camper, written in C++ on ESP-IDF and built on the lcdwiki **ES3C28P** board: an
ESP32-S3 with a 2.8" touchscreen.

> **Status:** the firmware reads up to two JK BMS units over Bluetooth and the
> solar charge controller over WiFi, and shows their data.

## Screens

All screens are 320×240 and touch-operated. Designs:
[docs/ui/overview.svg](docs/ui/overview.svg),
[docs/ui/battery-detail.html](docs/ui/battery-detail.html) and
[docs/ui/solar-detail.html](docs/ui/solar-detail.html) (open them in a browser).

| Screen | Shows | Navigation |
|--------|-------|------------|
| **Overview** | Battery SOC, power and voltage (average SOC and voltage, total power of all batteries), solar power and charger status | Tap the battery card: battery list. Tap the solar card: solar details |
| **Solar details** | Graph of the charging power over the last 24 hours with peak and energy; voltage, current and power of the panel, battery and load; SOC and temperatures (battery / controller) | Back: overview |
| **Battery list** | One card per BMS: name, connection, SOC, voltage, current, power, temperatures, cell voltage difference | Back: overview. Tap a card: battery details. Switch: monitoring on/off. Gear: BMS selection |
| **Battery details** | One battery: SOC, voltage, current, power, both temperatures, and the voltage of every cell (scroll for more) with the cell voltage difference | Back: battery list. ‹ ›: previous / next battery |
| **BMS selection** | Every JK BMS in range, with signal strength and status; check the ones to monitor (at most 2) | Refresh: scan again. Save: store the selection. Back: cancel |

Colours: green while charging, amber while discharging. The cell voltage
difference turns amber from 0.050 V and red from 0.100 V; the lowest cell then
takes the same colour.

**Screen timeout:** the screen turns off after 30 minutes without a touch
(`kScreenTimeoutMs` in [main/display.cpp](main/display.cpp)). Touch it anywhere to
turn it on again; that touch doesn't press anything. Monitoring continues while the
screen is off.

## Battery monitoring (JK BMS)

The JK BMS client ([components/jk_bms](components/jk_bms)) connects over
Bluetooth Low Energy (NimBLE) to up to two JK BMS units and reads their cell
info frames: voltage, current, SOC, temperatures and all cell voltages (the
cell count, up to 32, comes from the BMS).

- **Which BMS units:** the ones checked on the BMS selection screen, matched by
  Bluetooth address. The selection is saved in NVS and survives a reboot.
  Until a selection is saved, the client uses every BMS whose name starts with
  "Accu" (`CONFIG_JK_BMS_NAME_PREFIX`, set in `idf.py menuconfig`).
- A JK BMS accepts only one Bluetooth connection: close the JK BMS phone app
  (or other monitors) to let batmon5 connect.
- **On/off:** the switch on the battery list turns monitoring off, for example to
  use the JK BMS phone app: all BMS units are disconnected and the overview shows
  "Off". The state is saved in NVS and survives a reboot; the BMS selection is kept.
- A battery's values disappear ("--") five minutes after its last data.

## Solar (Epever)

The solar values come from the solar controller: a separate ESP32 that reads an
Epever charge controller (project `../epever`). It runs its own WiFi access point.
The epever client ([components/epever_client](components/epever_client)) joins that
access point and reads `GET http://192.168.4.1/api/status` every 2 seconds. WiFi and
Bluetooth share the radio.

- **WiFi settings:** `idf.py menuconfig` → *Solar controller (Epever)*: network name
  (default `Camper-Solar`), password, address and poll interval. Keep the password
  out of git: copy [sdkconfig.defaults.local.example](sdkconfig.defaults.local.example)
  to `sdkconfig.defaults.local` (git-ignored), enter `AP_SSID` and `AP_PASSWORD` from
  the solar controller's `include/secrets.h`, then run
  `rm sdkconfig && idf.py reconfigure`. An empty network name turns the client off.
- **Overview solar card:** the solar panel power and the charge state (`Boost`,
  `Float`, `Equalize`, or `Off` when not charging). A battery problem reported by
  the Epever replaces the charge state: `High V`, `Low V`, `LVD`, `Fault`,
  `Too hot` or `Too cold`.
- The large sun on that card gets brighter with the power: dark grey at 0 W or
  without data, full yellow at 300 W and more (`kSolarMaxW` in
  [main/ui_overview.cpp](main/ui_overview.cpp)).
- When there is no data, the power shows "--" and the status says why: `No WiFi`
  (not connected to the access point), `No reply` (connected, but the API doesn't
  answer) or `No data` (the solar controller gets no answer from the Epever, or
  its values are more than 15 seconds old).
- **Solar details graph:** read from `GET /api/history` when the screen opens and every
  5 minutes while it is open. It shows the charging power, after the controller's own
  losses, so slightly less than the panel power. Peak and energy cover the last 24 hours,
  not the calendar day. The solar controller keeps the history in memory: the graph
  starts empty after that controller restarts. The SOC on this screen is the Epever's
  own estimate and can differ from the BMS value on the overview.

## Hardware

| Part      | Details                                                      |
|-----------|--------------------------------------------------------------|
| MCU       | ESP32-S3 N16R8: 16 MB quad flash, 8 MB octal PSRAM           |
| Display   | 2.8" ILI9341V IPS, 240×320, SPI (used as 320×240 landscape)  |
| Touch     | FT6336G capacitive, I2C                                      |
| Other     | ES8311 audio codec, microSD, WS2812 LED, battery ADC         |

- Board page: <https://www.lcdwiki.com/2.8inch_ESP32-S3_Display>
- Schematic: <https://www.lcdwiki.com/res/ES3C28P/2.8inch_ESP32-S3_Display_Schematic.pdf>

All pin assignments are in [main/board.hpp](main/board.hpp). The free GPIOs on the
expansion connector are IO2, IO3, IO14 and IO21.

## Building

Requirements: [ESP-IDF](https://docs.espressif.com/projects/esp-idf/) **v6.1.1**.
Third-party components (LVGL 9, esp_lvgl_port, ILI9341 and FT5x06 drivers,
esp-nimble-cpp) are downloaded automatically from the ESP Component Registry on the first
build.

```bash
source ~/.espressif/tools/activate_idf_v6.1.1.sh   # or your own IDF export script
idf.py build
idf.py -p /dev/ttyACM0 flash monitor               # Ctrl+] exits the monitor
```

The board connects through its built-in USB-Serial/JTAG port. On WSL, attach
it first from Windows with `usbipd attach --wsl --busid <id>`.

### Backing up the factory firmware

Flashing overwrites the demo firmware the board ships with. To save a copy
first:

```bash
esptool.py --chip esp32s3 -p /dev/ttyACM0 read_flash 0 0x1000000 firmware-backup/factory.bin
```

To restore it:

```bash
esptool.py --chip esp32s3 -p /dev/ttyACM0 write_flash 0 firmware-backup/factory.bin
```

`firmware-backup/` is git-ignored.

## Configuration

- [sdkconfig.defaults](sdkconfig.defaults) holds the project settings: flash
  and PSRAM, the partition table, the USB console, the LVGL fonts and memory
  (LVGL's heap is in PSRAM, see [main/lvgl_mem.cpp](main/lvgl_mem.cpp)),
  Bluetooth (NimBLE) and WiFi (small buffer counts). Internal RAM is tight: WiFi
  needs about 26 KB of it at startup.
  `sdkconfig` is generated from it. After changing the defaults, regenerate it
  with `rm sdkconfig && idf.py reconfigure`.
- [partitions.csv](partitions.csv) defines two 4 MB OTA app slots and a
  ~7.9 MB LittleFS `storage` partition.
- Display tuning flags in [main/board.hpp](main/board.hpp):
  `kLcdInvertColor`, `kLcdBgrOrder`, `kLcdLandscape`, `kLcdMirrorX` and
  `kLcdMirrorY`. On the overview screen, the SOC arc and battery power should
  be green and the small solar icon yellow.
- Touch uses the display's rotation and mirror settings plus two touch-only
  settings in `board.hpp`, both measured on this board:
  - `kTouchFlipNativeX`: the touch controller's vertical axis runs opposite to
    the display's;
  - `kTouchCalX` / `kTouchCalY`: a two-point calibration per axis. Without it
    touch is squeezed toward the middle of the screen. To recalibrate, log the
    touch points (`lv_indev_get_point()` on `LV_EVENT_PRESSED`), tap targets
    at known positions and enter the logged and the real coordinates.

## Project layout

```
main/
  batmon5.cpp             app_main(): NVS, display, UI, JK BMS and epever clients, update loop
  ui_app.cpp/.hpp         all screens and the navigation between them
  ui_overview.cpp/.hpp    overview screen (battery, solar)
  ui_battery.cpp/.hpp     battery list and battery details screens
  ui_solar.cpp/.hpp       solar details screen (24 h graph, live values)
  ui_bms_select.cpp/.hpp  BMS selection screen
  ui_common.cpp/.hpp      palette, fonts and widget helpers
  bms_settings.cpp/.hpp   BMS selection and monitoring on/off in NVS
  display.cpp/.hpp        backlight, ILI9341 (SPI2), FT6336 touch (I2C0), LVGL port, screen timeout
  lvgl_lock.hpp           RAII guard for the LVGL port lock
  lvgl_mem.cpp            LVGL allocator: LVGL's heap in PSRAM
  board.hpp               board pins, panel and touch settings
  idf_component.yml
components/jk_bms/        JK BMS Bluetooth client (esp-nimble-cpp)
components/epever_client/ solar controller WiFi client (REST API of ../epever)
docs/ui/                  screen designs (SVG, HTML)
docs/watertanks.md        how to connect water tank level senders (not used by the firmware)
partitions.csv
sdkconfig.defaults
sdkconfig.defaults.local  git-ignored: solar controller WiFi password (see the .example)
```

LVGL runs in its own task, started by esp_lvgl_port. Any LVGL call made from
another task has to hold the lock, using the `LvglLock` guard from
`main/lvgl_lock.hpp`.
