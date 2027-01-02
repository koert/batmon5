# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

batmon5 is a camper battery monitor. It is ESP-IDF firmware, written in C++, for the lcdwiki **ES3C28P** board: an ESP32-S3 N16R8 (16 MB quad flash, 8 MB octal PSRAM) with a 2.8" ILI9341V 240×320 SPI IPS display, FT6336G capacitive touch, ES8311 audio codec, microSD, a WS2812 LED and a battery ADC. Board reference: https://www.lcdwiki.com/2.8inch_ESP32-S3_Display (schematic: https://www.lcdwiki.com/res/ES3C28P/2.8inch_ESP32-S3_Display_Schematic.pdf).

## Environment

- The source lives in WSL Ubuntu (`~/project/camper/batmon5`), and the IDE runs on Windows and reaches it over `\\wsl.localhost\Ubuntu\...`. Run `idf.py` **inside WSL**, not from Windows/Git Bash. From the Windows side, use `wsl.exe -d Ubuntu -- bash <script>`; put multi-line commands in a script file, because Git Bash mangles `$vars` and paths passed inline.
- ESP-IDF **v6.1.1** was installed with EIM (`~/.local/bin/eim`) into `~/.espressif`. Activate it in every shell:
  `source ~/.espressif/tools/activate_idf_v6.1.1.sh`
- The board is connected over its built-in USB-Serial/JTAG and appears in WSL as `/dev/ttyACM0` after `usbipd attach --wsl --busid <id>` on Windows. If the port is missing, it has to be re-attached from Windows.
- `sudo` in WSL needs a password, so you can't run it non-interactively.

## Commands

```bash
idf.py build                              # build (output: build/batmon5.bin)
idf.py -p /dev/ttyACM0 flash monitor      # flash + serial monitor (Ctrl+] exits)
idf.py menuconfig                         # interactive config (writes sdkconfig)
idf.py add-dependency "<ns>/<component>"  # add a component-registry dependency to main/idf_component.yml
rm sdkconfig && idf.py reconfigure        # regenerate sdkconfig after editing sdkconfig.defaults
```

There are no tests or linter yet. A build without warnings is the bar.

C++ notes: ESP-IDF builds with exceptions and RTTI off, so don't use them. C++ rejects out-of-order and nested designated initializers (and ESP-IDF turns missing-field warnings into errors), so zero-initialize IDF config structs with `= {}` and assign fields, rather than using C-style `{ .a = ..., .b.c = ... }` or the components' `*_CONFIG()` macros.

## Configuration

- `sdkconfig.defaults` is the source of truth for project settings (flash size and mode, octal PSRAM, custom partitions, USB-JTAG console, LVGL fonts, LVGL's heap in PSRAM, NimBLE, WiFi buffer counts). The top-level `CMakeLists.txt` also loads `sdkconfig.defaults.local` if it exists: it's git-ignored and holds the solar controller's WiFi credentials (`CONFIG_EPEVER_WIFI_*`, template in `sdkconfig.defaults.local.example`). `sdkconfig` is generated and git-ignored. Put lasting changes in `sdkconfig.defaults`, not only in menuconfig.
- `partitions.csv`: two 4 MB OTA slots (`ota_0` and `ota_1`, for future OTA updates) plus a ~7.9 MB `storage` partition of type littlefs.
- Third-party components come from the ESP Component Registry through `main/idf_component.yml`. They are pinned in `dependencies.lock` and downloaded into `managed_components/` (git-ignored; never edit them there). Current versions: LVGL 9.6.0, esp_lvgl_port 2.9.1, esp_lcd_ili9341 2.1.0, esp_lcd_touch_ft5x06 1.1.1 (used for the FT6336). This is the LVGL **v9** API, and older APIs are deprecated in 9.6 (for example, use `lv_obj_set_clickable()` instead of `lv_obj_add_flag(..., LV_OBJ_FLAG_CLICKABLE)`).

## Architecture

- `main/board.hpp` holds every GPIO and panel quirk for the board as `constexpr` constants in namespace `board`. Add new hardware pins here, never inline. It also has the display tuning switches (`kLcdInvertColor`, `kLcdBgrOrder`, `kLcdLandscape`, `kLcdMirrorX/Y`). The touch controller uses the same rotation and mirror flags, so the display and touch always change together, plus the touch-only `kTouchFlipNativeX/Y` flips (the FT6336's native X axis runs opposite to the display's) and a two-point linear calibration per axis (`kTouchCalX/Y`, measured on the hardware; uncalibrated touch is squeezed toward the middle). `display.cpp` applies all of this in the touch driver's `process_coordinates` callback; the driver's own mirror/swap flags are off.
- `main/display.cpp` (`display::init()`) starts the backlight (GPIO, held off until init finishes), the ILI9341 on SPI2, the FT6336 on the new `i2c_master` driver (I2C0), and the `esp_lvgl_port` task, and registers touch as an LVGL input device. If touch fails to start, it only logs a warning. Screen timeout: an LVGL timer turns the backlight off after `kScreenTimeoutMs` (30 min) without a touch, and a wrapper around the port's touch read callback turns it on again and makes LVGL ignore that touch until it is released. Without touch there is no timeout.
- `main/batmon5.cpp`: `extern "C" app_main()` initializes NVS and the display, builds the UI (`ui::App`), starts the JK BMS client with the saved selection and the epever client, and every 500 ms passes the battery data to the overview and to `App::update()`, and the solar data to `App::update_solar()` (the local `update_solar()` maps the link state and the Epever charge/battery state to a short status text in `ui::SolarView`).
- `components/epever_client`: `EpeverClient` joins the solar controller's WiFi access point (an ESP32 running `../epever`, API in its README) as a station and polls `GET /api/status` (esp_http_client + `espressif/cjson`). Reconnects every 5 s while disconnected. `getStatus()` returns a `SolarStatus` snapshot and is safe from any task. While `setHistoryEnabled(true)` (the solar details screen is open) it also reads `GET /api/history` at once and every 5 minutes; `getHistory()` copies it when its version changed. That reply is parsed by hand, because cJSON would need ~20 KB of internal RAM for it. Settings: Kconfig menu "Solar controller (Epever)".
- `main/lvgl_mem.cpp`: LVGL's allocator (`CONFIG_LV_USE_CUSTOM_MALLOC`) puts LVGL's heap in PSRAM. Through plain `malloc()` the UI took ~110 KB of internal RAM and WiFi failed to start with `ESP_ERR_NO_MEM`. `main/CMakeLists.txt` forces it into the link with `-u lv_malloc_core`.
- `components/jk_bms`: JK BMS BLE client (`JKBmsBle`, esp-nimble-cpp), ported from batmon4. Up to `JKBmsBle::kMaxBatteries` (2) batteries; battery slot i = selected device i. It monitors the devices passed to `begin()`/`setSelection()` (matched by BLE address), or, when no selection was ever saved, the first devices named `CONFIG_JK_BMS_NAME_PREFIX` ("Accu"). Every JK BMS seen by a scan is listed by `getFoundDevices()`; `requestDiscovery()` starts a full scan. All public methods are safe to call from any task.
- `main/bms_settings.cpp`: loads/saves the BMS selection in NVS (namespace "bms", erased on every save) and the monitoring on/off state (namespace "monitor").
- UI (`main/ui_*.cpp`), designs in `docs/ui/`:
  - `ui_app.cpp`: `ui::App` owns all screens and the navigation: overview → (tap battery card) battery list → (tap card) battery details (< > pages through the batteries); the list's gear button opens the BMS selection, and its switch turns monitoring on/off. Overview → (tap solar card) solar details.
  - `ui_overview.cpp`: `ui::OverviewScreen`, built from `docs/ui/overview.svg` using absolute SVG coordinates (labels are placed by baseline). Update values with `set_battery()` and `set_solar()` (which also sets the brightness of the large sun, full at `kSolarMaxW` = 300 W). These take the LVGL lock themselves, and an empty `std::optional` (or a null status) shows "--".
  - `ui_battery.cpp` (battery list and details) and `ui_bms_select.cpp` (BMS selection) follow `docs/ui/battery-detail.html` and use LVGL flex layout. Their methods expect the LVGL lock to be held; `App` takes it.
  - `ui_solar.cpp`: `ui::SolarDetailScreen` follows `docs/ui/solar-detail.html`; flex layout, LVGL lock held by `App`. The 24-hour graph is drawn in a draw event, not with `lv_chart` (which switches to vertical bars when there are more points than pixels).
  - `ui_common.cpp`: palette, fonts and widget helpers shared by the flex screens.
- LVGL runs in the esp_lvgl_port task. **Any LVGL call made from another task must hold the lock: use the RAII guard `LvglLock` (`main/lvgl_lock.hpp`), which wraps `lvgl_port_lock(0)` / `lvgl_port_unlock()`.**

## Hardware constraints

- The LCD reset pin is tied to chip EN (`GPIO_NUM_NC`), so there's no separate panel reset.
- I2C0 (SDA 16, SCL 15) is shared by touch, the ES8311 codec and the external IIC connector. Reuse the existing bus handle instead of creating a second bus on the same pins.
- Internal RAM is the scarce resource: the display's DMA draw buffers, NimBLE and WiFi (static RX buffers, DMA) all need it. About 120 KB is free after WiFi starts. Large or numerous allocations belong in PSRAM.
- WiFi and BLE share the radio (software coexistence). WiFi stays in modem-sleep power save, which coexistence requires.
- GPIO 35–37 are used by the octal PSRAM. The free pins for sensors are IO2, IO3, IO14 and IO21 (expansion connector).
- The audio amplifier enable (IO1) is active-low.
- Flashing overwrites the factory demo firmware on the board.
