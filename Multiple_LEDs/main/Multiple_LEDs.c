#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

static const char *TAG = "LED_CONTROL";

static const gpio_num_t LED_PINS[] = { GPIO_NUM_2, GPIO_NUM_4, GPIO_NUM_5 };
static const size_t LED_COUNT = sizeof(LED_PINS)/sizeof(LED_PINS[0]);

#define BLINK_PERIOD 1000

void leds_init(void) {
    uint64_t mask = 0;
    for (size_t i = 0; i < LED_COUNT; ++i) {
        mask |= (1ULL << LED_PINS[i]);
    }

    gpio_config_t io_conf = {0};
    io_conf.pin_bit_mask = mask;
    io_conf.mode = GPIO_MODE_OUTPUT;
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    io_conf.intr_type = GPIO_INTR_DISABLE;

    ESP_ERROR_CHECK(gpio_config(&io_conf));

    for (size_t i = 0; i < LED_COUNT; ++i) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PINS[i], 0));
    }

    ESP_LOGI(TAG, "Initialized %d LEDs", (int)LED_COUNT);
}

void leds_set_all(int state) {
    for (size_t i = 0; i < LED_COUNT; ++i) {
        ESP_ERROR_CHECK(gpio_set_level(LED_PINS[i], state));
    }
    ESP_LOGI(TAG, "ALL LED %s", state ? "ON" : "OFF");
}

void leds_blink_task(void *pvParameters) {
    int state = 0;
    while (1) {
        state = !state;
        leds_set_all(state);
        vTaskDelay(pdMS_TO_TICKS(BLINK_PERIOD));
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "ESP32 Multi-LED Control Started");
    leds_init();
    xTaskCreate(leds_blink_task, "leds_blink_task", 2048, NULL, 5, NULL);
}
