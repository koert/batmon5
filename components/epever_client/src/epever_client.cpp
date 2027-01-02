#include "epever_client/epever_client.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "cJSON.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "sdkconfig.h"

namespace {

constexpr const char *TAG = "epever";
constexpr int64_t kReconnectIntervalUs = 5 * 1000 * 1000;
constexpr int kHttpTimeoutMs = 3000;
/* The history has one average per 5 minutes */
constexpr int64_t kHistoryIntervalUs = 5LL * 60 * 1000 * 1000;
constexpr int64_t kHistoryRetryUs = 10 * 1000 * 1000;
constexpr size_t kHistoryResponseSize = 3072;  // 288 values of at most 5 digits and a comma

float number(const cJSON *obj, const char *key)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    return cJSON_IsNumber(item) ? static_cast<float>(item->valuedouble) : 0.0f;
}

void copy_string(const cJSON *obj, const char *key, char *dest, size_t size)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(obj, key);
    std::snprintf(dest, size, "%s", cJSON_IsString(item) ? item->valuestring : "");
}

}  // namespace

bool EpeverClient::start(BaseType_t core)
{
    if (task_) return true;
    if (CONFIG_EPEVER_WIFI_SSID[0] == '\0') {
        ESP_LOGI(TAG, "No WiFi network configured: solar client off");
        return false;
    }
    mutex_ = xSemaphoreCreateMutex();
    if (!mutex_ || !initWifi()) return false;
    setLink(SolarStatus::Link::NoWifi);
    ESP_LOGI(TAG, "WiFi started; free internal RAM: %u bytes",
             unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    if (xTaskCreatePinnedToCore(taskEntry, "epever", 6144, this, 2, &task_, core) != pdPASS) {
        ESP_LOGE(TAG, "Failed to start the solar client task");
        task_ = nullptr;
        return false;
    }
    return true;
}

SolarStatus EpeverClient::getStatus() const
{
    if (!mutex_) return SolarStatus{};
    xSemaphoreTake(mutex_, portMAX_DELAY);
    SolarStatus copy = status_;
    xSemaphoreGive(mutex_);
    return copy;
}

void EpeverClient::setLink(SolarStatus::Link link)
{
    xSemaphoreTake(mutex_, portMAX_DELAY);
    status_.link = link;
    xSemaphoreGive(mutex_);
}

bool EpeverClient::initWifi()
{
    esp_err_t err = esp_netif_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_netif_init: %s", esp_err_to_name(err));
        return false;
    }
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {  // INVALID_STATE: already created
        ESP_LOGE(TAG, "esp_event_loop_create_default: %s", esp_err_to_name(err));
        return false;
    }
    esp_netif_create_default_wifi_sta();
    ESP_LOGI(TAG, "Free internal RAM before WiFi init: %u bytes (largest block %u)",
             unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
             unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL)));

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&init_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_init: %s", esp_err_to_name(err));
        return false;
    }
    esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, eventHandler,
                                        this, nullptr);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, eventHandler, this,
                                        nullptr);

    wifi_config_t cfg = {};
    std::strncpy(reinterpret_cast<char *>(cfg.sta.ssid), CONFIG_EPEVER_WIFI_SSID,
                 sizeof(cfg.sta.ssid));
    std::strncpy(reinterpret_cast<char *>(cfg.sta.password), CONFIG_EPEVER_WIFI_PASSWORD,
                 sizeof(cfg.sta.password));
    cfg.sta.threshold.authmode =
        CONFIG_EPEVER_WIFI_PASSWORD[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;

    // Settings live in sdkconfig; don't keep a second copy in NVS
    esp_wifi_set_storage(WIFI_STORAGE_RAM);
    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &cfg);
    err = esp_wifi_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "esp_wifi_start: %s", esp_err_to_name(err));
        return false;
    }
    return true;
}

void EpeverClient::eventHandler(void *arg, const char *base, int32_t id, void *data)
{
    auto *self = static_cast<EpeverClient *>(arg);
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        if (self->got_ip_) ESP_LOGW(TAG, "Disconnected from \"%s\"", CONFIG_EPEVER_WIFI_SSID);
        self->got_ip_ = false;
        self->connecting_ = false;  // the task retries after kReconnectIntervalUs
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const auto *event = static_cast<const ip_event_got_ip_t *>(data);
        ESP_LOGI(TAG, "Connected to \"%s\", IP " IPSTR, CONFIG_EPEVER_WIFI_SSID,
                 IP2STR(&event->ip_info.ip));
        self->got_ip_ = true;
        self->connecting_ = false;
    }
}

void EpeverClient::taskEntry(void *arg)
{
    static_cast<EpeverClient *>(arg)->run();
}

void EpeverClient::run()
{
    char url[96];
    std::snprintf(url, sizeof(url), "http://%s/api/status", CONFIG_EPEVER_HOST);
    esp_http_client_config_t http_cfg = {};
    http_cfg.url = url;
    http_cfg.timeout_ms = kHttpTimeoutMs;
    esp_http_client_handle_t http = esp_http_client_init(&http_cfg);

    /* Retry at a slow pace: connecting means scanning, which takes radio time from BLE. */
    int64_t last_attempt_us = -kReconnectIntervalUs;
    SolarStatus status;
    bool answering = false;  // for logging changes only
    for (;;) {
        if (!got_ip_) {
            answering = false;
            setLink(SolarStatus::Link::NoWifi);
            const int64_t now = esp_timer_get_time();
            if (!connecting_ && now - last_attempt_us >= kReconnectIntervalUs) {
                last_attempt_us = now;
                connecting_ = true;
                if (esp_wifi_connect() != ESP_OK) connecting_ = false;
            }
            vTaskDelay(pdMS_TO_TICKS(500));
            continue;
        }

        if (http && poll(http, status)) {
            if (!answering) {
                ESP_LOGI(TAG, "Solar controller answers: PV %.0f W, %s, Epever %s",
                         status.pv_w, status.charging, status.valid ? "OK" : "not answering");
                answering = true;
            }
            status.link = SolarStatus::Link::Ok;
            xSemaphoreTake(mutex_, portMAX_DELAY);
            status_ = status;
            xSemaphoreGive(mutex_);
            updateHistory(http);
        } else {
            if (answering) ESP_LOGW(TAG, "No reply from http://%s", CONFIG_EPEVER_HOST);
            answering = false;
            setLink(got_ip_ ? SolarStatus::Link::NoReply : SolarStatus::Link::NoWifi);
        }
        /* setHistoryEnabled() ends the wait */
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(CONFIG_EPEVER_POLL_INTERVAL_MS));
    }
}

bool EpeverClient::get(esp_http_client_handle_t http, const char *path, char *buf, size_t size,
                       size_t &len)
{
    char url[96];
    std::snprintf(url, sizeof(url), "http://%s%s", CONFIG_EPEVER_HOST, path);
    esp_err_t err = esp_http_client_set_url(http, url);
    if (err == ESP_OK) err = esp_http_client_open(http, 0);
    if (err != ESP_OK) {
        ESP_LOGD(TAG, "HTTP open: %s", esp_err_to_name(err));
        return false;
    }
    bool ok = false;
    const int64_t content_length = esp_http_client_fetch_headers(http);
    const int code = esp_http_client_get_status_code(http);
    if (content_length < 0 || code != 200) {
        ESP_LOGW(TAG, "GET %s: HTTP %d", path, code);
    } else {
        len = 0;
        int n = 0;
        while (len < size - 1 && (n = esp_http_client_read(http, buf + len, size - 1 - len)) > 0) {
            len += n;
        }
        buf[len] = '\0';
        ok = n >= 0 && len > 0;
        if (!ok) ESP_LOGW(TAG, "GET %s: incomplete reply (%u bytes)", path, unsigned(len));
    }
    esp_http_client_close(http);
    return ok;
}

bool EpeverClient::poll(esp_http_client_handle_t http, SolarStatus &status)
{
    size_t len = 0;
    if (!get(http, "/api/status", response_, kResponseSize, len)) return false;
    if (!parse(response_, len, status)) {
        ESP_LOGW(TAG, "GET /api/status: bad reply (%u bytes)", unsigned(len));
        return false;
    }
    return true;
}

void EpeverClient::setHistoryEnabled(bool enabled)
{
    if (!mutex_) return;  // the client is off
    history_enabled_ = enabled;
    if (enabled && task_) xTaskNotifyGive(task_);  // don't wait for the next poll
}

void EpeverClient::getHistory(SolarHistory &history) const
{
    if (!mutex_) return;
    xSemaphoreTake(mutex_, portMAX_DELAY);
    if (history.version != history_.version) history = history_;
    xSemaphoreGive(mutex_);
}

/* Read the history if it is time to. Called after a successful poll. */
void EpeverClient::updateHistory(esp_http_client_handle_t http)
{
    if (!history_enabled_) return;
    const int64_t now = esp_timer_get_time();
    const bool have = history_read_us_ != 0;
    if (have && now - history_read_us_ < kHistoryIntervalUs) return;
    if (history_attempt_us_ != 0 && now - history_attempt_us_ < kHistoryRetryUs) return;
    history_attempt_us_ = now;

    /* Not older than one missed refresh: the times in it are relative to when it was read. */
    const bool stale = have && now - history_read_us_ >= 2 * kHistoryIntervalUs;
    if (stale) {
        history_read_us_ = 0;
        xSemaphoreTake(mutex_, portMAX_DELAY);
        history_.state = SolarHistory::State::Loading;
        history_.version++;
        xSemaphoreGive(mutex_);
    }

    if (!history_response_) {
        history_response_ = static_cast<char *>(
            heap_caps_malloc_prefer(kHistoryResponseSize, 2, MALLOC_CAP_SPIRAM, MALLOC_CAP_DEFAULT));
        if (!history_response_) return;
    }
    size_t len = 0;
    bool ok = get(http, "/api/history", history_response_, kHistoryResponseSize, len);
    /* Parsed in place under the lock: it takes well under a millisecond, and a second
     * SolarHistory would not fit comfortably on the stack. */
    xSemaphoreTake(mutex_, portMAX_DELAY);
    if (ok) {
        ok = parseHistory(history_response_, history_);
        if (ok) {
            history_.state = SolarHistory::State::Ok;
            history_read_us_ = now;
        } else {
            history_read_us_ = 0;  // history_ may be half overwritten
        }
        history_.version++;
    }
    if (!ok && history_read_us_ == 0 && history_.state != SolarHistory::State::Failed) {
        history_.state = SolarHistory::State::Failed;
        history_.version++;
    }
    xSemaphoreGive(mutex_);
    if (!ok) ESP_LOGW(TAG, "GET /api/history failed (%u bytes)", unsigned(len));
}

/*
 * {"bucketSec":300,"ageSec":112,"watts":[null,0,14,...]}
 *
 * Read by hand: cJSON would make 288 small allocations, about 20 KB, in internal RAM.
 */
bool EpeverClient::parseHistory(const char *json, SolarHistory &history)
{
    auto find = [json](const char *key) -> const char * {
        const char *p = std::strstr(json, key);
        return p ? p + std::strlen(key) : nullptr;
    };
    const char *bucket = find("\"bucketSec\":");
    const char *age = find("\"ageSec\":");
    const char *p = find("\"watts\":[");
    if (!bucket || !age || !p) return false;
    history.bucket_sec = static_cast<int>(std::strtol(bucket, nullptr, 10));
    history.age_sec = std::max(0, static_cast<int>(std::strtol(age, nullptr, 10)));

    size_t count = 0;
    for (;;) {
        if (count == history.watts.size()) return false;
        if (std::strncmp(p, "null", 4) == 0) {
            history.watts[count++] = SolarHistory::kNoData;
            p += 4;
        } else {
            char *end = nullptr;
            const float w = std::strtof(p, &end);
            if (end == p) return false;
            history.watts[count++] =
                static_cast<uint16_t>(std::clamp(w, 0.0f, 65534.0f) + 0.5f);
            p = end;
        }
        if (*p == ']') break;
        if (*p++ != ',') return false;  // also the end of a truncated reply
    }
    history.count = static_cast<uint16_t>(count);
    /* The graph's time axis is fixed at 24 hours */
    return history.bucket_sec > 0 && static_cast<int>(count) * history.bucket_sec == 24 * 3600;
}

bool EpeverClient::parse(const char *json, size_t len, SolarStatus &status)
{
    cJSON *root = cJSON_ParseWithLength(json, len);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return false;
    }
    status.valid = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(root, "valid"));
    status.error = static_cast<int>(number(root, "error"));
    const cJSON *age = cJSON_GetObjectItemCaseSensitive(root, "ageMs");
    status.age_ms = cJSON_IsNumber(age) ? static_cast<int32_t>(age->valuedouble) : -1;

    const cJSON *pv = cJSON_GetObjectItemCaseSensitive(root, "pv");
    status.pv_v = number(pv, "v");
    status.pv_a = number(pv, "a");
    status.pv_w = number(pv, "w");

    const cJSON *bat = cJSON_GetObjectItemCaseSensitive(root, "battery");
    status.battery_v = number(bat, "v");
    status.battery_a = number(bat, "a");
    status.battery_w = number(bat, "w");
    status.battery_soc = static_cast<int>(number(bat, "soc"));
    status.battery_temp = number(bat, "temp");
    copy_string(bat, "state", status.battery_state, sizeof(status.battery_state));
    copy_string(bat, "charging", status.charging, sizeof(status.charging));

    const cJSON *load = cJSON_GetObjectItemCaseSensitive(root, "load");
    status.load_v = number(load, "v");
    status.load_a = number(load, "a");
    status.load_w = number(load, "w");
    status.device_temp = number(root, "deviceTemp");

    cJSON_Delete(root);
    return true;
}
