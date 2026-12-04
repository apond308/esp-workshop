// SPDX-License-Identifier: MIT
// Home Assistant over MQTT: publishes discovery configs so the supply appears as a device with an output switch,
// voltage and current-limit controls, and live readings. Needs a broker (e.g. HA's Mosquitto add-on).
#include "mqtt_ha.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "mqtt_client.h"
#include "net.h"
#include "settings.h"
#include "supply.h"
#include "variant.h"

static const char *TAG = "mqtt";

#define DISCOVERY_PREFIX "homeassistant"
#define STATE_EVERY_MS 2000

static esp_mqtt_client_handle_t s_client;
static volatile bool s_connected;
static char s_id[24];      // "picopd_1a2b2c": node id and topic base
static char s_base[40];    // "picopd/picopd_1a2b2c"
static char s_avail[56];

static void topic(char *out, size_t len, const char *leaf)
{
    snprintf(out, len, "%s/%s", s_base, leaf);
}

// One discovery message. extra = more JSON members (starting with a comma) for this entity.
static void publish_config(const char *component, const char *obj, const char *name, const char *extra)
{
    const esp_app_desc_t *app = esp_app_get_description();
    char t[96], buf[900];
    snprintf(t, sizeof(t), DISCOVERY_PREFIX "/%s/%s/%s/config", component, s_id, obj);
    snprintf(buf, sizeof(buf),
             "{\"name\":\"%s\",\"unique_id\":\"%s_%s\","
             "\"availability_topic\":\"%s\",\"state_topic\":\"%s/state\"%s,"
             "\"device\":{\"identifiers\":[\"%s\"],\"name\":\"%s\",\"model\":\"%s\","
             "\"manufacturer\":\"DIY (open source)\",\"sw_version\":\"%s\",\"configuration_url\":\"http://%s/\"}}",
             name, s_id, obj, s_avail, s_base, extra, s_id, net_device_name(), VARIANT_NAME,
             app->version, net_ip());
    esp_mqtt_client_publish(s_client, t, buf, 0, 1, 1);
}

static void publish_discovery(void)
{
    char ext[300];
    snprintf(ext, sizeof(ext),
             ",\"command_topic\":\"%s/output/set\",\"value_template\":\"{{ value_json.output }}\",\"icon\":\"mdi:power\"",
             s_base);
    publish_config("switch", "output", "Output", ext);

    snprintf(ext, sizeof(ext),
             ",\"command_topic\":\"%s/voltage/set\",\"value_template\":\"{{ value_json.set_v }}\",\"min\":3.3,\"max\":30,"
             "\"step\":0.1,\"mode\":\"box\",\"unit_of_measurement\":\"V\",\"device_class\":\"voltage\"",
             s_base);
    publish_config("number", "set_voltage", "Set voltage", ext);

    snprintf(ext, sizeof(ext),
             ",\"command_topic\":\"%s/limit/set\",\"value_template\":\"{{ value_json.limit_a }}\",\"min\":0.1,\"max\":5,"
             "\"step\":0.05,\"mode\":\"box\",\"unit_of_measurement\":\"A\",\"device_class\":\"current\"",
             s_base);
    publish_config("number", "current_limit", "Current limit", ext);

    publish_config("sensor", "voltage", "Voltage",
                   ",\"value_template\":\"{{ value_json.v }}\",\"unit_of_measurement\":\"V\",\"device_class\":\"voltage\","
                   "\"state_class\":\"measurement\",\"suggested_display_precision\":2");
    publish_config("sensor", "current", "Current",
                   ",\"value_template\":\"{{ value_json.a }}\",\"unit_of_measurement\":\"A\",\"device_class\":\"current\","
                   "\"state_class\":\"measurement\",\"suggested_display_precision\":2");
    publish_config("sensor", "power", "Power",
                   ",\"value_template\":\"{{ value_json.w }}\",\"unit_of_measurement\":\"W\",\"device_class\":\"power\","
                   "\"state_class\":\"measurement\",\"suggested_display_precision\":1");
    publish_config("sensor", "temperature", "Board temperature",
                   ",\"value_template\":\"{{ value_json.t }}\",\"unit_of_measurement\":\"°C\","
                   "\"device_class\":\"temperature\",\"state_class\":\"measurement\",\"entity_category\":\"diagnostic\"");
    publish_config("sensor", "mode", "Charger mode", ",\"value_template\":\"{{ value_json.mode }}\",\"icon\":\"mdi:usb-c-port\"");
    publish_config("sensor", "trip", "Trip", ",\"value_template\":\"{{ value_json.trip }}\",\"icon\":\"mdi:alert\"");
    publish_config("sensor", "profiles", "Charger profiles",
                   ",\"value_template\":\"{{ value_json.profiles }}\",\"entity_category\":\"diagnostic\"");
}

// "5V 9V 15V 20V 3.3-21V PPS" from the charger's PDO list.
static void profiles_text(const supply_state_t *s, char *out, size_t len)
{
    size_t n = 0;
    out[0] = '\0';
    for (int i = 0; i < AP_MAX_PDO && n + 24 < len; i++) {
        const pdo_t *p = &s->pdos[i];
        if (p->kind == PDO_NONE) continue;
        if (p->kind == PDO_FIXED) {
            n += snprintf(out + n, len - n, "%s%.0fV", n ? " " : "", p->max_mv / 1000.0);
        } else {
            n += snprintf(out + n, len - n, "%s%.1f-%.0fV %s", n ? " " : "", p->min_mv / 1000.0, p->max_mv / 1000.0,
                          p->kind == PDO_PPS ? "PPS" : "AVS");
        }
    }
}

static void publish_state(void)
{
    supply_state_t s;
    supply_get(&s);
    char prof[120], t[64], buf[400];
    profiles_text(&s, prof, sizeof(prof));
    snprintf(buf, sizeof(buf),
             "{\"output\":\"%s\",\"v\":%.3f,\"a\":%.3f,\"w\":%.2f,\"t\":%d,\"set_v\":%.2f,\"limit_a\":%.2f,"
             "\"mode\":\"%s\",\"trip\":\"%s\",\"profiles\":\"%s\"}",
             s.output_on ? "ON" : "OFF", s.mv / 1000.0, s.ma / 1000.0, (s.mv / 1000.0) * (s.ma / 1000.0), s.temp_c,
             s.set_mv / 1000.0, s.limit_ma / 1000.0, supply_mode_name(s.mode), supply_trip_name(s.trip), prof);
    topic(t, sizeof(t), "state");
    esp_mqtt_client_publish(s_client, t, buf, 0, 0, 0);
}

// Picks the profile for a requested voltage: an adjustable (PPS/AVS) one that covers it, else a fixed one
// within 0.25 V. Returns the 1-based index, or 0 if the charger can't do it.
static int pdo_for_mv(const supply_state_t *s, uint32_t mv)
{
    int fixed = 0;
    for (int i = 0; i < AP_MAX_PDO; i++) {
        const pdo_t *p = &s->pdos[i];
        if (p->kind == PDO_NONE || (p->index >= SUPPLY_FIRST_EPR_PDO && !s->epr_allowed)) continue;
        if (p->kind != PDO_FIXED && mv >= p->min_mv && mv <= p->max_mv) return p->index;
        if (p->kind == PDO_FIXED && abs((int)p->max_mv - (int)mv) <= 250) fixed = p->index;
    }
    return fixed;
}

static void handle_command(const char *leaf, const char *val)
{
    supply_state_t s;
    supply_get(&s);
    if (strcmp(leaf, "output/set") == 0) {
        supply_output(strcmp(val, "ON") == 0);
    } else if (strcmp(leaf, "voltage/set") == 0) {
        uint32_t mv = (uint32_t)(atof(val) * 1000 + 0.5);
        int idx = pdo_for_mv(&s, mv);
        if (idx == 0 || supply_set(idx, mv, s.limit_ma) != ESP_OK) {
            ESP_LOGW(TAG, "mqtt: charger can't do %" PRIu32 " mV (profiles: see the Charger profiles sensor)", mv);
        }
    } else if (strcmp(leaf, "limit/set") == 0) {
        uint32_t ma = (uint32_t)(atof(val) * 1000 + 0.5);
        if (s.sel_index == 0 || supply_set(s.sel_index, s.set_mv, ma) != ESP_OK) {
            ESP_LOGW(TAG, "mqtt: current limit %" PRIu32 " mA refused", ma);
        }
    }
    publish_state();
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    esp_mqtt_event_handle_t e = data;
    char t[64];
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "mqtt: connected, publishing Home Assistant discovery");
        s_connected = true;
        esp_mqtt_client_publish(s_client, s_avail, "online", 0, 1, 1);
        publish_discovery();
        topic(t, sizeof(t), "+/set");
        esp_mqtt_client_subscribe(s_client, t, 1);
        esp_mqtt_client_subscribe(s_client, DISCOVERY_PREFIX "/status", 1);
        publish_state();
        break;
    case MQTT_EVENT_DISCONNECTED:
        s_connected = false;
        ESP_LOGW(TAG, "mqtt: disconnected, will retry");
        break;
    case MQTT_EVENT_DATA: {
        char tp[96], val[32];
        if (e->topic_len >= (int)sizeof(tp) || e->data_len >= (int)sizeof(val)) break;
        memcpy(tp, e->topic, e->topic_len);
        tp[e->topic_len] = '\0';
        memcpy(val, e->data, e->data_len);
        val[e->data_len] = '\0';
        size_t bl = strlen(s_base);
        if (strcmp(tp, DISCOVERY_PREFIX "/status") == 0) {
            if (strcmp(val, "online") == 0) publish_discovery();  // HA restarted
        } else if (strncmp(tp, s_base, bl) == 0 && tp[bl] == '/') {
            handle_command(tp + bl + 1, val);
        }
        break;
    }
    default:
        break;
    }
}

static void state_task(void *arg)
{
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(STATE_EVERY_MS));
        if (s_connected) publish_state();
    }
}

void mqtt_ha_start(void)
{
    const settings_t *st = settings_get();
    if (st->mqtt_url[0] == '\0') {
        ESP_LOGI(TAG, "mqtt: no broker set, Home Assistant integration off");
        return;
    }
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(s_id, sizeof(s_id), CONFIG_SUPPLY_HOSTNAME "_%02x%02x%02x", mac[3], mac[4], mac[5]);
    snprintf(s_base, sizeof(s_base), CONFIG_SUPPLY_HOSTNAME "/%s", s_id);
    snprintf(s_avail, sizeof(s_avail), "%s/status", s_base);

    esp_mqtt_client_config_t cfg = {
        .broker.address.uri = st->mqtt_url,
        .credentials.username = st->mqtt_user[0] ? st->mqtt_user : NULL,
        .credentials.authentication.password = st->mqtt_pass[0] ? st->mqtt_pass : NULL,
        .credentials.client_id = s_id,
        .session.last_will = {.topic = s_avail, .msg = "offline", .qos = 1, .retain = 1},
        .buffer.size = 1024,
    };
    s_client = esp_mqtt_client_init(&cfg);
    if (s_client == NULL) {
        ESP_LOGE(TAG, "mqtt: bad broker settings");
        return;
    }
    esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, on_event, NULL);
    esp_mqtt_client_start(s_client);
    xTaskCreate(state_task, "mqtt_state", 3072, NULL, 3, NULL);
    ESP_LOGI(TAG, "mqtt: connecting to %s as %s", st->mqtt_url, s_id);
}
