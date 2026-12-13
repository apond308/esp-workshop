#include "board.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "esp_lcd_panel_st7789.h"
#include "esp_log.h"
#include "led_strip.h"

static const char *TAG = "board";
static led_strip_handle_t s_strip;

static void out_pin(int pin, int level)
{
    gpio_config_t c = {.pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT};
    ESP_ERROR_CHECK(gpio_config(&c));
    gpio_set_level(pin, level);
}

esp_err_t board_init(i2c_master_bus_handle_t *i2c_out)
{
    out_pin(PIN_TFT_PWR, 1);        // display + I2C sensor power
    out_pin(PIN_NEOPIXEL_PWR, 1);   // NeoPixel power
    out_pin(PIN_RED_LED, 0);

    gpio_config_t b = {.pin_bit_mask = 1ULL << PIN_BUTTON, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    ESP_ERROR_CHECK(gpio_config(&b));

    // Backlight: PWM on GPIO45, starts off until the first frame is drawn.
    ledc_timer_config_t lt = {.speed_mode = LEDC_LOW_SPEED_MODE, .duty_resolution = LEDC_TIMER_10_BIT,
                              .timer_num = LEDC_TIMER_0, .freq_hz = 5000, .clk_cfg = LEDC_AUTO_CLK};
    ESP_ERROR_CHECK(ledc_timer_config(&lt));
    ledc_channel_config_t lc = {.gpio_num = PIN_TFT_BL, .speed_mode = LEDC_LOW_SPEED_MODE, .channel = LEDC_CHANNEL_0,
                                .timer_sel = LEDC_TIMER_0, .duty = 0, .hpoint = 0};
    ESP_ERROR_CHECK(ledc_channel_config(&lc));

    led_strip_config_t sc = {.strip_gpio_num = PIN_NEOPIXEL, .max_leds = 1, .led_model = LED_MODEL_WS2812,
                             .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB};
    led_strip_rmt_config_t rc = {.clk_src = RMT_CLK_SRC_DEFAULT, .resolution_hz = 10 * 1000 * 1000};
    ESP_ERROR_CHECK(led_strip_new_rmt_device(&sc, &rc, &s_strip));
    led_strip_clear(s_strip);

    i2c_master_bus_config_t ic = {.i2c_port = I2C_NUM_0, .sda_io_num = PIN_I2C_SDA, .scl_io_num = PIN_I2C_SCL,
                                  .clk_source = I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt = 7,
                                  .flags.enable_internal_pullup = true};
    ESP_ERROR_CHECK(i2c_new_master_bus(&ic, i2c_out));
    ESP_LOGI(TAG, "rails on, LEDs + I2C ready");
    return ESP_OK;
}

esp_err_t board_display_init(esp_lcd_panel_io_handle_t *io, esp_lcd_panel_handle_t *panel)
{
    spi_bus_config_t bus = {.sclk_io_num = PIN_TFT_SCK, .mosi_io_num = PIN_TFT_MOSI, .miso_io_num = -1,
                            .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = LCD_W * 40 * 2};
    ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
    esp_lcd_panel_io_spi_config_t ioc = {.dc_gpio_num = PIN_TFT_DC, .cs_gpio_num = PIN_TFT_CS, .pclk_hz = 40 * 1000 * 1000,
                                         .lcd_cmd_bits = 8, .lcd_param_bits = 8, .spi_mode = 0, .trans_queue_depth = 10};
    ESP_ERROR_CHECK(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &ioc, io));
    esp_lcd_panel_dev_config_t pc = {.reset_gpio_num = PIN_TFT_RST, .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
                                     .bits_per_pixel = 16};
    ESP_ERROR_CHECK(esp_lcd_new_panel_st7789(*io, &pc, panel));
    ESP_ERROR_CHECK(esp_lcd_panel_reset(*panel));
    ESP_ERROR_CHECK(esp_lcd_panel_init(*panel));
    // The esp_lcd ST7789 init leaves the panel's voltage/gamma at defaults, which turns near-black into blue on this IPS
    // glass. Send the usual Adafruit / TFT_eSPI ST7789 135x240 settings (the seller's firmware uses these).
    static const struct { uint8_t cmd; uint8_t n; uint8_t d[14]; } tune[] = {
        {0xB7, 1, {0x75}},
        {0xBB, 1, {0x28}},
        {0xC3, 1, {0x1F}},
        {0xE0, 14, {0xD0, 0x08, 0x11, 0x08, 0x0C, 0x15, 0x39, 0x33, 0x50, 0x36, 0x13, 0x14, 0x29, 0x2D}},
        {0xE1, 14, {0xD0, 0x08, 0x10, 0x08, 0x06, 0x06, 0x39, 0x44, 0x51, 0x0B, 0x16, 0x14, 0x2F, 0x31}},
    };
    for (size_t i = 0; i < sizeof(tune) / sizeof(tune[0]); i++)
        ESP_ERROR_CHECK(esp_lcd_panel_io_tx_param(*io, tune[i].cmd, tune[i].d, tune[i].n));
    ESP_ERROR_CHECK(esp_lcd_panel_invert_color(*panel, true));      // IPS ST7789 panels need inversion
    ESP_ERROR_CHECK(esp_lcd_panel_swap_xy(*panel, true));           // landscape, USB on the right-hand end
    ESP_ERROR_CHECK(esp_lcd_panel_mirror(*panel, false, true));
    ESP_ERROR_CHECK(esp_lcd_panel_set_gap(*panel, 40, 53));         // 135x240 glass inside a 240x320 controller RAM
    ESP_ERROR_CHECK(esp_lcd_panel_disp_on_off(*panel, true));
    return ESP_OK;
}

void board_backlight(int percent)
{
    if (percent < 0) percent = 0;
    if (percent > 100) percent = 100;
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 1023 * percent / 100);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

void board_neopixel_hsv(uint16_t hue, uint8_t sat, uint8_t val)
{
    led_strip_set_pixel_hsv(s_strip, 0, hue % 360, sat, val);
    led_strip_refresh(s_strip);
}

void board_neopixel_rgb(uint8_t r, uint8_t g, uint8_t b)
{
    led_strip_set_pixel(s_strip, 0, r, g, b);
    led_strip_refresh(s_strip);
}

void board_red_led(bool on) { gpio_set_level(PIN_RED_LED, on); }
bool board_button_pressed(void) { return gpio_get_level(PIN_BUTTON) == 0; }
