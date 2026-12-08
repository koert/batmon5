/*
 * LVGL heap in PSRAM (CONFIG_LV_USE_CUSTOM_MALLOC).
 *
 * LVGL makes many small allocations (objects, styles, labels). Through malloc() they all
 * landed in internal RAM, which WiFi and NimBLE need for their buffers. The display's DMA
 * draw buffers are allocated by esp_lvgl_port with heap_caps_malloc() and stay internal.
 */
#include "esp_heap_caps.h"
#include "lvgl.h"

namespace {
constexpr uint32_t kCaps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
}

extern "C" {

void lv_mem_init(void) {}

void lv_mem_deinit(void) {}

lv_mem_pool_t lv_mem_add_pool(void *, size_t)
{
    return nullptr;  // not supported
}

void lv_mem_remove_pool(lv_mem_pool_t) {}

void *lv_malloc_core(size_t size)
{
    return heap_caps_malloc_prefer(size, 2, kCaps, MALLOC_CAP_DEFAULT);
}

void *lv_realloc_core(void *p, size_t new_size)
{
    return heap_caps_realloc_prefer(p, new_size, 2, kCaps, MALLOC_CAP_DEFAULT);
}

void lv_free_core(void *p)
{
    heap_caps_free(p);
}

void lv_mem_monitor_core(lv_mem_monitor_t *mon_p)
{
    (void)mon_p;  // not supported
}

lv_result_t lv_mem_test_core(void)
{
    return LV_RESULT_OK;
}

}  // extern "C"
