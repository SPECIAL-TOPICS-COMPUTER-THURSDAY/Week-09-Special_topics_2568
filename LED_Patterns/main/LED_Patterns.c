#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_random.h"

static const gpio_num_t LED_PINS[] = { GPIO_NUM_2, GPIO_NUM_4, GPIO_NUM_5 };
static const size_t LED_COUNT = sizeof(LED_PINS)/sizeof(LED_PINS[0]);

#define TICK_MS 120
#define LED_ACTIVE_LOW 0

typedef enum {
    MODE_KNIGHT_RIDER = 0,
    MODE_BINARY_COUNTER,
    MODE_RANDOM_BLINK,
} led_mode_t;

#define LED_MODE MODE_KNIGHT_RIDER
// #define LED_MODE MODE_BINARY_COUNTER
// #define LED_MODE MODE_RANDOM_BLINK


static inline int to_level(int logical_on) {
    return LED_ACTIVE_LOW ? !logical_on : logical_on;
}

static void leds_init(void) {
    uint64_t mask = 0;
    for (size_t i = 0; i < LED_COUNT; ++i) mask |= (1ULL << LED_PINS[i]);
    gpio_config_t io = {0};
    io.pin_bit_mask = mask;
    io.mode = GPIO_MODE_OUTPUT;
    gpio_config(&io);
    for (size_t i = 0; i < LED_COUNT; ++i) gpio_set_level(LED_PINS[i], to_level(0));
}

static void leds_show_mask(uint32_t mask) {
    for (size_t i = 0; i < LED_COUNT; ++i) {
        int on = (mask >> i) & 0x1;
        gpio_set_level(LED_PINS[i], to_level(on));
    }
}

static void leds_all(int on) {
    for (size_t i = 0; i < LED_COUNT; ++i)
        gpio_set_level(LED_PINS[i], to_level(on));
}

static void pattern_knight_rider(void) {
    int dir = +1;
    int pos = 0;
    while (1) {
        uint32_t mask = (1u << pos);
        leds_show_mask(mask);
        vTaskDelay(pdMS_TO_TICKS(TICK_MS));
        pos += dir;
        if (pos == (int)LED_COUNT - 1) dir = -1;
        else if (pos == 0) dir = +1;
    }
}

static void pattern_binary_counter(void) {
    uint32_t value = 0;
    const uint32_t maxv = (1u << LED_COUNT);
    while (1) {
        leds_show_mask(value);
        vTaskDelay(pdMS_TO_TICKS(TICK_MS));
        value = (value + 1) % maxv;
    }
}

static void pattern_random_blink(void) {
    while (1) {
        uint32_t r = esp_random();
        uint32_t mask = r & ((1u << LED_COUNT) - 1u);
        if (mask == 0) mask = (1u << (r % LED_COUNT));
        leds_show_mask(mask);
        vTaskDelay(pdMS_TO_TICKS(TICK_MS));
    }
}

static void led_pattern_task(void *arg) {
    led_mode_t mode = (led_mode_t)(intptr_t)arg;
    switch (mode) {
        case MODE_KNIGHT_RIDER:  pattern_knight_rider();  break;
        case MODE_BINARY_COUNTER: pattern_binary_counter(); break;
        case MODE_RANDOM_BLINK:   pattern_random_blink();   break;
        default: leds_all(0); break;
    }
    vTaskDelete(NULL);
}

void app_main(void) {
    leds_init();
    xTaskCreate(led_pattern_task, "led_pattern", 2048, (void*)(intptr_t)LED_MODE, 5, NULL);
}
