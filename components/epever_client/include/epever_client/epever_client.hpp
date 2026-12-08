/**
 * EpeverClient - reads the solar charge controller over WiFi
 *
 * The solar controller is a separate ESP32 (project ../epever) that reads an Epever
 * charge controller over Modbus and runs its own WiFi access point. This client joins
 * that access point as a station and polls its JSON API (GET /api/status).
 *
 * Settings: menuconfig "Solar controller (Epever)" (CONFIG_EPEVER_*).
 *
 * Threading: start() creates one task that connects WiFi and polls. getStatus() is
 * safe to call from any task.
 */
#pragma once

#include <atomic>
#include <cstdint>

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_http_client.h"

/** The values of GET /api/status, plus the state of the link to the solar controller. */
struct SolarStatus {
    enum class Link : uint8_t {
        Off,      // not started, or no SSID configured
        NoWifi,   // not connected to the solar controller's access point
        NoReply,  // connected, but the last HTTP request failed
        Ok,       // the last HTTP request succeeded
    };

    Link link = Link::Off;
    /* From the solar controller; only meaningful when link == Ok. */
    bool valid = false;   // the controller's last Modbus poll succeeded
    int error = 0;        // Modbus result of its last failed poll
    int32_t age_ms = -1;  // ms since its last successful poll, -1 before the first

    float pv_v = 0, pv_a = 0, pv_w = 0;
    float battery_v = 0, battery_a = 0, battery_w = 0;
    int battery_soc = 0;
    float battery_temp = 0;
    char battery_state[24] = "";  // "Normal", "Overvoltage", ..., "Low voltage disconnect"
    char charging[16] = "";       // "Not charging", "Float", "Boost" or "Equalize"
    float load_v = 0, load_a = 0, load_w = 0;
    float device_temp = 0;

    /** True if the values are current: request succeeded and the controller answered it. */
    bool hasData() const { return link == Link::Ok && valid && age_ms >= 0; }
};

class EpeverClient {
public:
    EpeverClient() = default;
    EpeverClient(const EpeverClient &) = delete;
    EpeverClient &operator=(const EpeverClient &) = delete;

    /**
     * Start WiFi (station mode) and the polling task. Needs NVS to be initialized.
     * @return false if no SSID is configured or WiFi failed to start
     */
    bool start(BaseType_t core = tskNO_AFFINITY);

    /** A copy of the latest status. */
    SolarStatus getStatus() const;

private:
    static constexpr size_t kResponseSize = 1024;  // /api/status is about 300 bytes

    static void taskEntry(void *arg);
    static void eventHandler(void *arg, const char *base, int32_t id, void *data);
    void run();
    bool initWifi();
    bool poll(esp_http_client_handle_t http, SolarStatus &status);
    static bool parse(const char *json, size_t len, SolarStatus &status);
    void setLink(SolarStatus::Link link);

    SemaphoreHandle_t mutex_ = nullptr;
    TaskHandle_t task_ = nullptr;
    SolarStatus status_;
    std::atomic<bool> got_ip_{false};
    std::atomic<bool> connecting_{false};
    char response_[kResponseSize];
};
