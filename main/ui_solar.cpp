/*
 * Solar detail screen, from docs/ui/solar-detail.html (320x240).
 *
 * The graph is drawn in a draw event instead of with lv_chart: with more points than pixels
 * lv_chart switches to vertical min/max bars, and it has no area fill.
 */
#include "ui_solar.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>

namespace ui {
namespace {

using Buf = std::array<char, 24>;

/* Graph area in the card, in the coordinates of the design's 288x74 SVG */
constexpr int32_t kGraphW = 288;
constexpr int32_t kGraphH = 74;
constexpr int32_t kPlotX0 = 32;
constexpr int32_t kPlotX1 = 284;
constexpr int32_t kPlotY0 = 9;
constexpr int32_t kPlotY1 = 57;
constexpr int32_t kPlotW = kPlotX1 - kPlotX0;
constexpr int32_t kPlotH = kPlotY1 - kPlotY0;
constexpr int32_t kLineW = 2;
/* The plot object is a little larger than the plot, so that the line isn't clipped at the edges */
constexpr int32_t kPlotMargin = kLineW;

constexpr int32_t kLabelColW = 66;
constexpr int32_t kValueColW = 74;

int32_t baseline_to_top(int32_t baseline)
{
    return baseline - (font::kSmall->line_height - font::kSmall->base_line);
}

/* Axis maximum: the peak rounded up to 100, 200, 300, 400, 600, 800, 1200, ... */
int nice_max(int peak)
{
    for (int step = 100;; step *= 2) {
        for (int m = 1; m <= 4; m++) {
            if (peak <= m * step) return m * step;
        }
    }
}

/* A number with the given decimals, without "-0.0"; "--" without live data. */
void show_number(ValueUnit &v, bool live, float value, int decimals)
{
    if (!live) {
        v.set("--", color::kLabel);
        return;
    }
    const float half_step = decimals == 0 ? 0.5f : decimals == 1 ? 0.05f : 0.005f;
    if (std::fabs(value) < half_step) value = 0.0f;
    Buf buf;
    std::snprintf(buf.data(), buf.size(), "%.*f", decimals, static_cast<double>(value));
    v.set(buf.data());
}

lv_obj_t *graph_label_create(lv_obj_t *parent, const char *text, int32_t x, int32_t baseline,
                             int32_t w, lv_text_align_t align)
{
    lv_obj_t *label = text_create(parent, text, font::kSmall, color::kLabel);
    lv_obj_set_pos(label, x, baseline_to_top(baseline));
    lv_obj_set_width(label, w);
    lv_obj_set_style_text_align(label, align, 0);
    return label;
}

lv_obj_t *table_row_create(lv_obj_t *parent, const char *label)
{
    lv_obj_t *row = box_create(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_size(row, LV_PCT(100), 19);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_width(text_create(row, label, font::kSmall, color::kLabel), kLabelColW);
    return row;
}

}  // namespace

void SolarDetailScreen::create(std::function<void()> on_back)
{
    on_back_ = std::move(on_back);
    screen_ = screen_create();

    /* Header: back, title, link dot and status */
    lv_obj_t *hdr = header_create(screen_);
    icon_button_create(
        hdr, LV_SYMBOL_LEFT, 40,
        [](lv_event_t *e) {
            auto *self = static_cast<SolarDetailScreen *>(lv_event_get_user_data(e));
            if (self->on_back_) self->on_back_();
        },
        this);
    title_create(hdr, "SOLAR");
    dot_ = dot_create(hdr, color::kOffline);
    lv_obj_set_style_margin_left(dot_, 8, 0);
    status_ = text_create(hdr, "--", font::kSmall, color::kLabel);
    lv_obj_set_style_margin_left(status_, 6, 0);

    /* Body: graph card above the table card */
    lv_obj_t *body = box_create(screen_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(body, LV_PCT(100));
    lv_obj_set_flex_grow(body, 1);
    lv_obj_set_style_pad_hor(body, 6, 0);
    lv_obj_set_style_pad_row(body, 6, 0);

    lv_obj_t *graph = card_create(body);
    lv_obj_set_size(graph, LV_PCT(100), 104);
    lv_obj_set_style_pad_ver(graph, 6, 0);
    create_graph(graph);

    lv_obj_t *table = card_create(body);
    lv_obj_set_size(table, LV_PCT(100), 84);
    lv_obj_set_style_pad_ver(table, 4, 0);
    create_power_row(table, "Panel", panel_);
    create_power_row(table, "Battery", battery_);
    create_power_row(table, "Load", load_);

    lv_obj_t *last = table_row_create(table, "SOC");
    soc_.create(last, "%");
    lv_obj_set_flex_grow(soc_.obj(), 1);
    lv_obj_t *temp_label = text_create(last, "Temp", font::kSmall, color::kLabel);
    lv_obj_set_style_margin_right(temp_label, 8, 0);
    temp_.create(last, "°C");
}

void SolarDetailScreen::create_graph(lv_obj_t *parent)
{
    lv_obj_t *summary = box_create(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_size(summary, LV_PCT(100), 18);
    lv_obj_set_flex_align(summary, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                          LV_FLEX_ALIGN_CENTER);
    title_create(summary, "24 H");
    lv_obj_t *peak_box = box_create(summary, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(peak_box, 4, 0);
    text_create(peak_box, "Peak", font::kSmall, color::kLabel);
    peak_.create(peak_box, "W");
    energy_.create(summary, "Wh");

    lv_obj_t *graph = lv_obj_create(parent);
    lv_obj_remove_style_all(graph);
    lv_obj_set_size(graph, kGraphW, kGraphH);
    lv_obj_set_clickable(graph, false);
    lv_obj_set_scrollable(graph, false);

    for (size_t i = 0; i < y_labels_.size(); i++) {
        const int32_t y = kPlotY0 + static_cast<int32_t>(i) * kPlotH / 2;
        y_labels_[i] = graph_label_create(graph, "", 0, y + 5, kPlotX0 - 5, LV_TEXT_ALIGN_RIGHT);
    }
    /* The controller has no clock: times are relative to now */
    constexpr int32_t kBaseline = 73;
    constexpr int32_t kW = 50;
    graph_label_create(graph, "-24h", kPlotX0, kBaseline, kW, LV_TEXT_ALIGN_LEFT);
    graph_label_create(graph, "-18h", kPlotX0 + kPlotW / 4 - kW / 2, kBaseline, kW,
                       LV_TEXT_ALIGN_CENTER);
    graph_label_create(graph, "-12h", kPlotX0 + kPlotW / 2 - kW / 2, kBaseline, kW,
                       LV_TEXT_ALIGN_CENTER);
    graph_label_create(graph, "-6h", kPlotX0 + kPlotW * 3 / 4 - kW / 2, kBaseline, kW,
                       LV_TEXT_ALIGN_CENTER);
    graph_label_create(graph, "now", kGraphW - kW, kBaseline, kW, LV_TEXT_ALIGN_RIGHT);

    points_ = static_cast<lv_point_precise_t *>(
        lv_malloc(SolarHistory::kMaxPoints * sizeof(lv_point_precise_t)));
    LV_ASSERT_MALLOC(points_);

    plot_ = lv_obj_create(graph);
    lv_obj_remove_style_all(plot_);
    lv_obj_set_pos(plot_, kPlotX0 - kPlotMargin, kPlotY0 - kPlotMargin);
    lv_obj_set_size(plot_, kPlotW + 2 * kPlotMargin, kPlotH + 2 * kPlotMargin);
    lv_obj_set_clickable(plot_, false);
    lv_obj_set_scrollable(plot_, false);
    lv_obj_add_event_cb(
        plot_,
        [](lv_event_t *e) {
            auto *self = static_cast<SolarDetailScreen *>(lv_event_get_user_data(e));
            self->draw_plot(lv_event_get_layer(e));
        },
        LV_EVENT_DRAW_MAIN, this);

    message_ = graph_label_create(graph, "No data", kPlotX0, 26, kPlotW, LV_TEXT_ALIGN_CENTER);
}

void SolarDetailScreen::create_power_row(lv_obj_t *parent, const char *label, PowerRow &row)
{
    lv_obj_t *obj = table_row_create(parent, label);
    row.voltage.create(obj, "V");
    row.current.create(obj, "A");
    row.power.create(obj, "W");
    for (const ValueUnit *v : {&row.voltage, &row.current, &row.power}) {
        lv_obj_set_width(v->obj(), kValueColW);
        lv_obj_set_flex_align(v->obj(), LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    }
}

void SolarDetailScreen::show_power_row(PowerRow &row, bool live, float v, float a, float w)
{
    show_number(row.voltage, live, v, 2);
    show_number(row.current, live, a, 1);
    show_number(row.power, live, w, 0);
}

void SolarDetailScreen::update(const SolarStatus &solar, const SolarView &view,
                               const SolarHistory &history)
{
    lv_obj_set_style_bg_color(dot_, lv_color_hex(!view.live   ? color::kOffline
                                                 : view.fault ? color::kWarn
                                                              : color::kOk), 0);
    lv_label_set_text(status_, view.status ? view.status : "--");
    set_text_color(status_, view.fault ? color::kWarn : color::kLabel);

    show_power_row(panel_, view.live, solar.pv_v, solar.pv_a, solar.pv_w);
    show_power_row(battery_, view.live, solar.battery_v, solar.battery_a, solar.battery_w);
    show_power_row(load_, view.live, solar.load_v, solar.load_a, solar.load_w);
    show_number(soc_, view.live, static_cast<float>(solar.battery_soc), 0);
    if (view.live) {
        Buf buf;
        std::snprintf(buf.data(), buf.size(), "%.1f / %.1f", static_cast<double>(solar.battery_temp),
                      static_cast<double>(solar.device_temp));
        temp_.set(buf.data());
    } else {
        temp_.set("--", color::kLabel);
    }

    /* The history doesn't need live values: the solar controller keeps it while the Epever is
     * silent. Without a link its relative times would be wrong, so it isn't shown then. */
    const bool linked = solar.link == SolarStatus::Link::Ok;
    if (history.version != shown_version_ || linked != shown_linked_) {
        shown_version_ = history.version;
        shown_linked_ = linked;
        show_history(history, linked);
    }
}

void SolarDetailScreen::show_history(const SolarHistory &history, bool linked)
{
    const bool usable = linked && history.state == SolarHistory::State::Ok;
    count_ = usable ? std::min<int>(history.count, watts_.size()) : 0;
    std::copy_n(history.watts.begin(), count_, watts_.begin());

    int peak = -1;  // -1: no known values
    float watt_seconds = 0;
    for (int i = 0; i < count_; i++) {
        if (watts_[i] == SolarHistory::kNoData) continue;
        peak = std::max<int>(peak, watts_[i]);
        /* The newest average is still being filled */
        const int seconds = i == count_ - 1 ? std::min(history.age_sec, history.bucket_sec)
                                            : history.bucket_sec;
        watt_seconds += static_cast<float>(watts_[i]) * static_cast<float>(seconds);
    }
    const bool known = peak >= 0;
    max_w_ = nice_max(std::max(peak, 0));

    show_number(peak_, known, static_cast<float>(peak), 0);
    const float wh = watt_seconds / 3600.0f;
    const bool kilo = std::lround(wh) >= 1000;
    energy_.set_unit(kilo ? "kWh" : "Wh");
    show_number(energy_, known, kilo ? wh / 1000.0f : wh, kilo ? 2 : 0);

    for (size_t i = 0; i < y_labels_.size(); i++) {
        Buf buf;
        std::snprintf(buf.data(), buf.size(), "%d", max_w_ * (2 - static_cast<int>(i)) / 2);
        lv_label_set_text(y_labels_[i], known ? buf.data() : "");
    }
    lv_label_set_text(message_, linked && history.state == SolarHistory::State::Loading
                                    ? "Loading..." : "No data");
    lv_obj_set_hidden(message_, known);
    lv_obj_invalidate(plot_);
}

void SolarDetailScreen::draw_plot(lv_layer_t *layer)
{
    lv_area_t area;
    lv_obj_get_coords(plot_, &area);
    const int32_t x0 = area.x1 + kPlotMargin;
    const int32_t y0 = area.y1 + kPlotMargin;
    const int32_t bottom = y0 + kPlotH;

    lv_draw_fill_dsc_t fill;
    lv_draw_fill_dsc_init(&fill);

    /* Grid: maximum, half, 0 */
    fill.color = lv_color_hex(color::kTrack);
    for (int i = 0; i <= 2; i++) {
        const int32_t y = y0 + i * kPlotH / 2;
        const lv_area_t line = {x0, y, x0 + kPlotW - 1, y};
        lv_draw_fill(layer, &fill, &line);
    }
    if (count_ < 2) return;

    /* Area below the line, one pixel column at a time; a gap where there is no data */
    fill.color = lv_color_hex(color::kSolar);
    int32_t last_x = -1;
    for (int i = 0; i < count_; i++) {
        lv_point_precise_t &p = points_[i];
        if (watts_[i] == SolarHistory::kNoData) {
            p.x = LV_DRAW_LINE_POINT_NONE;
            p.y = LV_DRAW_LINE_POINT_NONE;
            continue;
        }
        const int32_t x = x0 + i * (kPlotW - 1) / (count_ - 1);
        const int32_t y = bottom - (watts_[i] * kPlotH + max_w_ / 2) / max_w_;
        p.x = x;
        p.y = y;
        const bool lone = (i == 0 || watts_[i - 1] == SolarHistory::kNoData) &&
                          (i == count_ - 1 || watts_[i + 1] == SolarHistory::kNoData);
        if (lone) {  // no neighbour to draw a line to
            fill.opa = LV_OPA_COVER;
            const lv_area_t dot = {x - 1, y - 1, x, y};
            lv_draw_fill(layer, &fill, &dot);
        }
        if (x != last_x && y < bottom) {
            fill.opa = LV_OPA_10;
            const lv_area_t column = {x, y, x, bottom - 1};
            lv_draw_fill(layer, &fill, &column);
        }
        last_x = x;
    }

    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.points = points_;
    line.point_cnt = count_;
    line.color = lv_color_hex(color::kSolar);
    line.width = kLineW;
    line.round_start = 1;
    line.round_end = 1;
    lv_draw_line(layer, &line);
}

}  // namespace ui
