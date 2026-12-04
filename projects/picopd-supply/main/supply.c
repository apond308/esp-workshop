// SPDX-License-Identifier: MIT
#include "supply.h"

#include <string.h>
#include "esp_log.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "supply";

#define LOOP_MS 20
#define OCP_SAMPLES 3        // 3 x 20 ms over the limit = trip (plan: "about 50 ms")
#define SLOW_EVERY 12        // temperature / VREQ every 240 ms
#define AVS_REFRESH_US 1000000
#define LOG_EVERY_US 5000000
#define ZERO_MAX_MA 300      // ignore implausible "zero" readings above this

static SemaphoreHandle_t s_lock;
static supply_state_t s_pub;  // published copy, guarded by s_lock

static struct {
    bool set_pending;
    int idx;
    uint32_t mv, ma;
    bool out_pending;
    bool out_on;
    bool epr_pending;
    bool epr_on;
} s_cmd;  // guarded by s_lock

const char *supply_trip_name(trip_t t)
{
    static const char *names[] = {"none", "overcurrent (firmware)", "overtemperature (firmware)",
                                  "overcurrent (chip)", "overvoltage (chip)", "undervoltage (chip)",
                                  "overtemperature (chip)", "charger changed", "lost I2C"};
    return t < sizeof(names) / sizeof(names[0]) ? names[t] : "?";
}

const char *supply_mode_name(supply_mode_t m)
{
    static const char *names[] = {"none", "legacy", "fixed", "pps", "avs"};
    return m < sizeof(names) / sizeof(names[0]) ? names[m] : "?";
}

void supply_get(supply_state_t *out)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    *out = s_pub;
    xSemaphoreGive(s_lock);
}

esp_err_t supply_set(int idx, uint32_t mv, uint32_t limit_ma)
{
    if (idx < 1 || idx > AP_MAX_PDO || limit_ma < 100 || limit_ma > 5000) {
        return ESP_ERR_INVALID_ARG;
    }
    xSemaphoreTake(s_lock, portMAX_DELAY);
    const pdo_t *p = &s_pub.pdos[idx - 1];
    bool ok = p->kind != PDO_NONE && (p->kind == PDO_FIXED || (mv >= p->min_mv && mv <= p->max_mv)) &&
              (idx <= SUPPLY_FIRST_EPR_PDO - 1 || s_pub.epr_allowed);  // EPR (28 V+) only when unlocked
    if (ok) {
        s_cmd.set_pending = true;
        s_cmd.idx = idx;
        s_cmd.mv = p->kind == PDO_FIXED ? p->max_mv : mv;
        s_cmd.ma = limit_ma;
    }
    xSemaphoreGive(s_lock);
    return ok ? ESP_OK : ESP_ERR_INVALID_ARG;
}

esp_err_t supply_allow_epr(bool on)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_cmd.epr_pending = true;
    s_cmd.epr_on = on;
    xSemaphoreGive(s_lock);
    return ESP_OK;
}

esp_err_t supply_output(bool on)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
    s_cmd.out_pending = true;
    s_cmd.out_on = on;
    xSemaphoreGive(s_lock);
    return ESP_OK;
}

static supply_mode_t pick_mode(const supply_state_t *w)
{
    bool fixed = false, pps = false, avs = false;
    for (int i = 0; i < AP_MAX_PDO; i++) {
        if (i >= SUPPLY_FIRST_EPR_PDO - 1 && !w->epr_allowed) {
            break;  // locked EPR profiles don't count
        }
        fixed |= w->pdos[i].kind == PDO_FIXED;
        pps |= w->pdos[i].kind == PDO_PPS;
        avs |= w->pdos[i].kind == PDO_AVS;
    }
    if (pps) return MODE_PPS;
    if (avs) return MODE_AVS;
    if (fixed) return MODE_FIXED;
    if (w->opmode & AP_OP_LEGACY) return MODE_LEGACY;
    return MODE_NONE;
}

static void output_off(supply_state_t *w, trip_t why)
{
    esp_err_t err = ap_set_output(false);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "could not switch the output off: %s", esp_err_to_name(err));
    }
    if (w->output_on || why != TRIP_NONE) {
        ESP_LOGW(TAG, "output OFF%s%s", why ? ", tripped: " : "", why ? supply_trip_name(why) : "");
    }
    w->output_on = false;
    if (why != TRIP_NONE) {
        w->trip = why;
    }
}

// Operating current to ask the charger for. PPS: the limit itself (the charger enforces it).
// Fixed/AVS: the PDO's maximum, since the charger won't limit and our trip does the job.
static uint32_t request_ma(const pdo_t *p, uint32_t limit_ma)
{
    return p->kind == PDO_PPS ? limit_ma : p->max_ma;
}

static esp_err_t send_request(supply_state_t *w)
{
    if (w->sel_index < 1) {
        return ESP_OK;  // legacy charger: nothing to request
    }
    const pdo_t *p = &w->pdos[w->sel_index - 1];
    esp_err_t err = ap_request(p, w->set_mv, request_ma(p, w->limit_ma));
    if (err == ESP_OK) {
        // Chip OCP trips at 110 % of OCPTHR after 30 ms, so aim OCPTHR at limit / 1.1.
        uint32_t thr = (w->limit_ma * 10 / 11) / 50;
        err = ap_write_u8(AP_REG_OCPTHR, thr < 1 ? 1 : (thr > 255 ? 255 : thr));
    }
    return err;
}

static void reload_pdos(supply_state_t *w)
{
    if (ap_read_pdos(w->pdos, &w->npdo) != ESP_OK) {
        return;
    }
    ap_read_u8(AP_REG_OPMODE, &w->opmode);
    ap_read_u8(AP_REG_PDCONFIG, &w->pdconfig);  // bit 0 EPR_MODE_EN, bit 1 PPS_AVS_EN (power-on 0x03)
    w->mode = pick_mode(w);
    ESP_LOGI(TAG, "charger: mode %s, %d PDO(s), opmode 0x%02x", supply_mode_name(w->mode), w->npdo, w->opmode);
    for (int i = 0; i < AP_MAX_PDO; i++) {
        const pdo_t *p = &w->pdos[i];
        if (p->kind == PDO_FIXED) {
            ESP_LOGI(TAG, "  PDO%d fixed %" PRIu32 " mV, %" PRIu32 " mA", p->index, p->max_mv, p->max_ma);
        } else if (p->kind != PDO_NONE) {
            ESP_LOGI(TAG, "  PDO%d %s %" PRIu32 "-%" PRIu32 " mV, %" PRIu32 " mA", p->index, ap_kind_name(p->kind),
                     p->min_mv, p->max_mv, p->max_ma);
        }
    }
    // The chip negotiates PDO1 (5 V) by itself on plug-in; start our selection there.
    w->sel_index = w->pdos[0].kind == PDO_FIXED ? 1 : 0;
    w->set_mv = w->sel_index ? w->pdos[0].max_mv : 5000;
}

static void supply_task(void *arg)
{
    supply_state_t w;
    supply_get(&w);
    ESP_ERROR_CHECK(esp_task_wdt_add(NULL));  // a hung loop reboots the chip, and boot forces the output off

    int over = 0;
    uint32_t zero_x16 = 0;  // current offset x16 (exponential average over ~16 samples)
    bool zero_init = false;
    uint32_t tick = 0;
    int64_t last_avs = 0, last_log = 0;
    bool need_pdos = true;

    while (true) {
        esp_task_wdt_reset();
        int64_t now = esp_timer_get_time();
        tick++;

        uint8_t st = 0;
        esp_err_t err = ap_read_u8(AP_REG_STATUS, &st);  // read-clear register
        if (err != ESP_OK) {
            w.i2c_errors++;
            if (w.chip_ok || w.i2c_errors == 1) {
                ESP_LOGW(TAG, "AP33772S not answering (%s)", esp_err_to_name(err));
            }
            w.chip_ok = false;
            need_pdos = true;
            if (w.output_on) {
                output_off(&w, TRIP_I2C);
            }
        } else {
            if (!w.chip_ok) {
                ESP_LOGI(TAG, "AP33772S found at 0x%02x", AP_ADDR);
            }
            w.chip_ok = true;

            if ((st & AP_ST_NEWPDO) || need_pdos) {
                need_pdos = false;
                if (w.output_on) {
                    output_off(&w, TRIP_CHARGER);
                }
                reload_pdos(&w);
            }
            if (st & AP_ST_FAULTS) {
                ESP_LOGW(TAG, "chip status 0x%02x", st);
                if (w.output_on) {
                    trip_t t = (st & AP_ST_OCP) ? TRIP_CHIP_OCP
                             : (st & AP_ST_OVP) ? TRIP_CHIP_OVP
                             : (st & AP_ST_OTP) ? TRIP_CHIP_OTP
                                                : TRIP_CHIP_UVP;
                    output_off(&w, t);
                }
            }

            if (ap_read_vi(&w.mv, &w.ma_raw) != ESP_OK) {
                w.i2c_errors++;
            }
            // The CURRENT register reads ~120 mA (5 LSB) with nothing connected, at any input voltage: a fixed
            // offset. Learn it while the output is off (nothing can flow then) and subtract it.
            if (!w.output_on && w.ma_raw <= ZERO_MAX_MA) {
                zero_x16 = zero_init ? zero_x16 + w.ma_raw - zero_x16 / 16 : w.ma_raw * 16;
                zero_init = true;
                w.zero_ma = zero_x16 / 16;
            }
            w.ma = w.ma_raw > w.zero_ma ? w.ma_raw - w.zero_ma : 0;
            if (w.output_on && w.ma > w.limit_ma) {
                if (++over >= OCP_SAMPLES) {
                    ESP_LOGW(TAG, "%" PRIu32 " mA > limit %" PRIu32 " mA", w.ma, w.limit_ma);
                    output_off(&w, TRIP_SW_OCP);
                    over = 0;
                }
            } else {
                over = 0;
            }

            if (tick % SLOW_EVERY == 0) {
                ap_meas_t m;
                if (ap_read_slow(&m) == ESP_OK) {
                    w.temp_c = m.temp_c;
                    w.vreq_mv = m.vreq_mv;
                    w.ireq_ma = m.ireq_ma;
                }
                if (ap_read_u8(AP_REG_OPMODE, &w.opmode) == ESP_OK) {
                    // The legacy (non-PD) flag can appear after boot, without a NEWPDO event.
                    supply_mode_t m = pick_mode(&w);
                    if (m != w.mode) {
                        ESP_LOGI(TAG, "mode %s -> %s (opmode 0x%02x)", supply_mode_name(w.mode), supply_mode_name(m),
                                 w.opmode);
                        w.mode = m;
                    }
                }
                if (w.output_on && w.temp_c >= SUPPLY_TRIP_TEMP_C) {
                    output_off(&w, TRIP_SW_OTP);
                }
            }

            // AVS sources drop back to 5 V if the sink stops re-requesting.
            if (w.output_on && w.sel_index > 0 && w.pdos[w.sel_index - 1].kind == PDO_AVS &&
                now - last_avs > AVS_REFRESH_US) {
                send_request(&w);
                last_avs = now;
            }
        }

        // Commands from the web page.
        xSemaphoreTake(s_lock, portMAX_DELAY);
        typeof(s_cmd) cmd = s_cmd;
        s_cmd.set_pending = s_cmd.out_pending = s_cmd.epr_pending = false;
        xSemaphoreGive(s_lock);

        if (cmd.epr_pending && cmd.epr_on != w.epr_allowed) {
            w.epr_allowed = cmd.epr_on;
            ESP_LOGI(TAG, "28 V (EPR) profiles %s", w.epr_allowed ? "unlocked" : "locked");
            if (!w.epr_allowed && w.sel_index >= SUPPLY_FIRST_EPR_PDO) {
                // Locking while an EPR profile is selected: drop to 5 V with the output off.
                output_off(&w, TRIP_NONE);
                w.sel_index = w.pdos[0].kind == PDO_FIXED ? 1 : 0;
                w.set_mv = w.sel_index ? w.pdos[0].max_mv : 5000;
                send_request(&w);
            }
            w.mode = pick_mode(&w);
        }
        if (cmd.set_pending && w.chip_ok) {
            const pdo_t *p = &w.pdos[cmd.idx - 1];
            if (w.output_on && p->kind == PDO_FIXED && cmd.idx != w.sel_index) {
                output_off(&w, TRIP_NONE);  // a fixed step change drops the output while renegotiating
            }
            w.sel_index = cmd.idx;
            w.set_mv = cmd.mv;
            w.limit_ma = cmd.ma;
            err = send_request(&w);
            ESP_LOGI(TAG, "set PDO%d %" PRIu32 " mV, limit %" PRIu32 " mA: %s", cmd.idx, cmd.mv, cmd.ma,
                     esp_err_to_name(err));
            last_avs = now;
        }
        if (cmd.out_pending) {
            if (!cmd.out_on) {
                output_off(&w, TRIP_NONE);
            } else if (!w.chip_ok || w.mode == MODE_NONE) {
                ESP_LOGW(TAG, "output ON refused: no charger / no chip");
            } else {
                w.trip = TRIP_NONE;
                over = 0;
                send_request(&w);  // also clears a latched chip FAULT state (datasheet: load a new RDO)
                vTaskDelay(pdMS_TO_TICKS(150));
                err = ap_set_output(true);
                w.output_on = err == ESP_OK;
                ESP_LOGI(TAG, "output ON at %" PRIu32 " mV, limit %" PRIu32 " mA: %s", w.set_mv, w.limit_ma,
                         esp_err_to_name(err));
                last_avs = esp_timer_get_time();
            }
        }

        if (now - last_log > LOG_EVERY_US) {
            last_log = now;
            ESP_LOGI(TAG, "meas: chip %s, mode %s, out %s, %" PRIu32 " mV %" PRIu32 " mA %d C, vreq %" PRIu32
                          " mV, trip %s, i2c errors %" PRIu32,
                     w.chip_ok ? "ok" : "MISSING", supply_mode_name(w.mode), w.output_on ? "ON" : "off", w.mv,
                     w.ma, w.temp_c, w.vreq_mv, supply_trip_name(w.trip), w.i2c_errors);
        }

        xSemaphoreTake(s_lock, portMAX_DELAY);
        s_pub = w;
        xSemaphoreGive(s_lock);

        vTaskDelay(pdMS_TO_TICKS(LOOP_MS));
    }
}

esp_err_t supply_start(i2c_master_bus_handle_t bus)
{
    s_lock = xSemaphoreCreateMutex();
    memset(&s_pub, 0, sizeof(s_pub));
    s_pub.limit_ma = SUPPLY_DEFAULT_LIMIT_MA;
    ESP_ERROR_CHECK(ap_init(bus));

    // First thing after boot: make sure the output is off (the chip turns it on by itself at 5 V on plug-in,
    // and keeps whatever state it had across an ESP32 reboot).
    esp_err_t err = ESP_FAIL;
    for (int i = 0; i < 3 && err != ESP_OK; i++) {
        err = ap_set_output(false);
    }
    ESP_LOGI(TAG, "boot: output forced off: %s", err == ESP_OK ? "ok" : esp_err_to_name(err));

    BaseType_t ok = xTaskCreate(supply_task, "supply", 4096, NULL, 15, NULL);
    return ok == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}
