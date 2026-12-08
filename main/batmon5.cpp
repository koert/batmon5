#include <cstring>
#include <optional>
#include <vector>

#include "esp_err.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "bms_settings.hpp"
#include "display.hpp"
#include "epever_client/epever_client.hpp"
#include "jk_bms/jk_bms_ble.hpp"
#include "ui_app.hpp"

namespace {

constexpr const char *TAG = "batmon5";
constexpr uint8_t kNumBatteries = JKBmsBle::kMaxBatteries;
constexpr TickType_t kUiUpdateInterval = pdMS_TO_TICKS(500);
/* The solar controller reads the Epever every 2 s: older values mean it stopped answering. */
constexpr int32_t kSolarStaleMs = 15000;

ui::App app;
JKBmsBle jk_bms;
EpeverClient epever;
BatteryData batteries[kNumBatteries];     // written by the BMS client
BatteryData ui_batteries[kNumBatteries];  // copy for the UI

void init_nvs()
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition was truncated or changed format: erasing it");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

/* Overview battery card: the average SOC and voltage and the total power of all batteries. */
void update_overview()
{
    float voltage = 0, soc = 0, power = 0;
    int count = 0;
    for (const BatteryData &bat : ui_batteries) {
        if (bat.hasData()) {
            voltage += bat.voltage;
            soc += bat.soc;
            power += bat.power;
            count++;
        }
    }
    if (!jk_bms.isMonitoringEnabled()) {
        app.overview().set_battery_off();
    } else if (count == 0) {
        app.overview().set_battery(std::nullopt, std::nullopt, std::nullopt);
    } else {
        app.overview().set_battery(static_cast<int>(soc / count + 0.5f), power, voltage / count);
    }
}

/* Short status text for the overview's solar card (it has room for about 8 characters). */
const char *solar_status_text(const SolarStatus &solar)
{
    static constexpr struct {
        const char *api;
        const char *text;
    } kBatteryStates[] = {
        {"Overvoltage", "High V"},
        {"Undervoltage", "Low V"},
        {"Low voltage disconnect", "LVD"},
        {"Fault", "Fault"},
        {"Over temperature", "Too hot"},
        {"Low temperature", "Too cold"},
    };
    for (const auto &state : kBatteryStates) {
        if (std::strcmp(solar.battery_state, state.api) == 0) return state.text;
    }
    if (std::strcmp(solar.charging, "Not charging") == 0) return "Off";
    return solar.charging[0] ? solar.charging : nullptr;  // "Float", "Boost", "Equalize"
}

/* Overview solar card: the PV power and the charge state. */
void update_solar()
{
    const SolarStatus solar = epever.getStatus();
    switch (solar.link) {
    case SolarStatus::Link::Off:
        app.overview().set_solar(std::nullopt, nullptr);
        break;
    case SolarStatus::Link::NoWifi:
        app.overview().set_solar(std::nullopt, "No WiFi");
        break;
    case SolarStatus::Link::NoReply:
        app.overview().set_solar(std::nullopt, "No reply");
        break;
    case SolarStatus::Link::Ok:
        if (solar.hasData() && solar.age_ms <= kSolarStaleMs) {
            app.overview().set_solar(solar.pv_w, solar_status_text(solar));
        } else {
            app.overview().set_solar(std::nullopt, "No data");  // Epever not answering
        }
        break;
    }
}

}  // namespace

extern "C" void app_main(void)
{
    init_nvs();  // BMS selection, and the RF calibration data of the BLE and WiFi radio
    ESP_ERROR_CHECK(display::init());

    ui::App::Callbacks callbacks;
    callbacks.monitored = [] { return jk_bms.getMonitoredDevices(); };
    callbacks.start_discovery = [] { jk_bms.requestDiscovery(); };
    callbacks.stop_discovery = [] { jk_bms.cancelDiscovery(); };
    callbacks.save_selection = [](const std::vector<BmsDeviceId> &selection) {
        bms_settings::save(selection);
        jk_bms.setSelection(selection);
    };
    callbacks.monitoring = [] { return jk_bms.isMonitoringEnabled(); };
    callbacks.can_monitor = [] { return jk_bms.hasMonitorTargets(); };
    callbacks.set_monitoring = [](bool enabled) {
        jk_bms.setMonitoringEnabled(enabled);
        bms_settings::save_monitoring(enabled);
    };
    jk_bms.setMonitoringEnabled(bms_settings::load_monitoring());
    app.create(std::move(callbacks));
    app.overview().set_water(65, 40);

    const std::optional<std::vector<BmsDeviceId>> selection = bms_settings::load();
    if (jk_bms.begin(batteries, kNumBatteries, selection ? &*selection : nullptr)) {
        jk_bms.startTask(0);
    } else {
        ESP_LOGE(TAG, "JK BMS client failed to start");
    }
    epever.start();
    ESP_LOGI(TAG, "started");

    for (;;) {
        jk_bms.copyBatteryData(ui_batteries, kNumBatteries);
        update_overview();
        update_solar();
        app.update(ui_batteries, kNumBatteries, jk_bms.getFoundDevices(), jk_bms.isScanning());
        vTaskDelay(kUiUpdateInterval);
    }
}
