/**
 * EpeverClient - reads the solar charge controller over WiFi
 *
 * The solar controller is a separate ESP32 (project ../epever) that reads an Epever
 * charge controller over Modbus and runs its own WiFi access point. This client joins
 * that access point as a station and polls its JSON API (GET /api/status, and GET /api/history
 * while the history is enabled).
 *
 * Settings: menuconfig "Solar controller (Epever)" (CONFIG_EPEVER_*).
 *
 * Threading: start() creates one task that connects WiFi and polls. getStatus() is
 * safe to call from any task, and so are setHistoryEnabled() and getHistory().
 */
#pragma once

#include <array>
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

/** The reply of GET /api/history: average charging power over the last 24 hours. */
struct SolarHistory {
    static constexpr size_t kMaxPoints = 288;     // 5-minute averages
    static constexpr uint16_t kNoData = 0xFFFF;   // in watts: no data for this average

    enum class State : uint8_t {
        Loading,  // not read yet
        Ok,
        Failed,   // the request failed, or the reply made no sense
    };

    State state = State::Loading;
    uint32_t version = 0;  // changes with every change of the other fields
    int bucket_sec = 0;    // length of each average
    int age_sec = 0;       // seconds since the newest (last) average started
    uint16_t count = 0;
    std::array<uint16_t, kMaxPoints> watts{};  // oldest first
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

    /** While enabled, the history is read at once (unless it is recent) and every 5 minutes. */
    void setHistoryEnabled(bool enabled);

    /** Copy the latest history to `history` if it changed since (its version differs). */
    void getHistory(SolarHistory &history) const;

private:
    static constexpr size_t kResponseSize = 1024;  // /api/status is about 300 bytes

    static void taskEntry(void *arg);
    static void eventHandler(void *arg, const char *base, int32_t id, void *data);
    void run();
    bool initWifi();
    static bool get(esp_http_client_handle_t http, const char *path, char *buf, size_t size,
                    size_t &len);
    bool poll(esp_http_client_handle_t http, SolarStatus &status);
    void updateHistory(esp_http_client_handle_t http);
    static bool parseHistory(const char *json, SolarHistory &history);
    static bool parse(const char *json, size_t len, SolarStatus &status);
    void setLink(SolarStatus::Link link);

    SemaphoreHandle_t mutex_ = nullptr;
    TaskHandle_t task_ = nullptr;
    SolarStatus status_;
    SolarHistory history_;
    std::atomic<bool> got_ip_{false};
    std::atomic<bool> connecting_{false};
    char response_[kResponseSize];

    std::atomic<bool> history_enabled_{false};
    /* Used by the task only */
    char *history_response_ = nullptr;   // in PSRAM, allocated at the first use
    int64_t history_read_us_ = 0;        // time of the last good reply, 0 = none
    int64_t history_attempt_us_ = 0;     // time of the last request, 0 = none
};
