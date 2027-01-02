#pragma once

#include <array>
#include <cstdint>
#include <functional>

#include "lvgl.h"

#include "epever_client/epever_client.hpp"
#include "ui_common.hpp"

namespace ui {

/** What the solar screens show, next to the raw values in SolarStatus. */
struct SolarView {
    bool live = false;             // the values in SolarStatus are current
    bool fault = false;            // the status text is a battery fault
    const char *status = nullptr;  // "Boost", "Off", "Too cold", "No WiFi", ...; null = "--"
};

/**
 * Solar details (docs/ui/solar-detail.html): charging power of the last 24 hours and the
 * live values of the solar controller.
 * Methods must be called with the LVGL lock held.
 */
class SolarDetailScreen {
public:
    void create(std::function<void()> on_back);
    lv_obj_t *screen() const { return screen_; }

    void update(const SolarStatus &solar, const SolarView &view, const SolarHistory &history);

private:
    /* Voltage, current and power of one row of the table */
    struct PowerRow {
        ValueUnit voltage, current, power;
    };

    void create_graph(lv_obj_t *parent);
    void create_power_row(lv_obj_t *parent, const char *label, PowerRow &row);
    static void show_power_row(PowerRow &row, bool live, float v, float a, float w);
    void show_history(const SolarHistory &history, bool linked);
    void draw_plot(lv_layer_t *layer);

    std::function<void()> on_back_;
    lv_obj_t *screen_ = nullptr;
    lv_obj_t *dot_ = nullptr;
    lv_obj_t *status_ = nullptr;

    ValueUnit peak_, energy_;
    lv_obj_t *plot_ = nullptr;                // draws the grid and the line itself
    lv_obj_t *message_ = nullptr;             // "No data" in the plot
    std::array<lv_obj_t *, 3> y_labels_{};    // maximum, half, 0

    PowerRow panel_, battery_, load_;
    ValueUnit soc_, temp_;

    /* The plotted data, kept here because drawing happens later */
    std::array<uint16_t, SolarHistory::kMaxPoints> watts_{};
    lv_point_precise_t *points_ = nullptr;    // watts_ in screen coordinates, in LVGL's heap
    int count_ = 0;
    int max_w_ = 100;
    uint32_t shown_version_ = 0;
    bool shown_linked_ = false;
};

}  // namespace ui
