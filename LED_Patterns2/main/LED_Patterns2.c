#include <stdio.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_random.h"

static const gpio_num_t LED_PINS[] = { GPIO_NUM_2, GPIO_NUM_4, GPIO_NUM_5 };
static const size_t LED_COUNT = sizeof(LED_PINS)/sizeof(LED_PINS[0]);

#define LED_ACTIVE_LOW 0
#define BREATH_PERIOD_MS 2000
#define FRAME_MS 10

typedef enum {
    MODE_KNIGHT_RIDER = 0,
    MODE_BINARY_COUNTER,
    MODE_RANDOM_BLINK,
} led_mode_t;

#define LED_MODE MODE_KNIGHT_RIDER
// #define LED_MODE MODE_BINARY_COUNTER
// #define LED_MODE MODE_RANDOM_BLINK

#define LEDC_TIMER_BIT LEDC_TIMER_13_BIT
#define LEDC_DUTY_MAX ((1 << 13) - 1)

static void pwm_init(void) {
    ledc_timer_config_t tc = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_BIT,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = 5000,
        .clk_cfg = LEDC_AUTO_CLK
    };
    ledc_timer_config(&tc);

    for (size_t i = 0; i < LED_COUNT; ++i) {
        ledc_channel_config_t cc = {
            .gpio_num = LED_PINS[i],
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = (ledc_channel_t)i,
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = LEDC_TIMER_0,
            .duty = 0,
            .hpoint = 0
        };
        ledc_channel_config(&cc);
    }
}

static inline uint32_t level_to_duty(float x01) {
    if (x01 < 0) x01 = 0;
    if (x01 > 1) x01 = 1;
    uint32_t duty = (uint32_t)(x01 * LEDC_DUTY_MAX + 0.5f);
#if LED_ACTIVE_LOW
    duty = LEDC_DUTY_MAX - duty;
#endif
    return duty;
}

static void leds_set_mask_breath(uint32_t mask, float phase01) {
    float b = 0.5f * (1.0f - cosf(phase01 * 2.0f * (float)M_PI));
    for (size_t i = 0; i < LED_COUNT; ++i) {
        float x = ((mask >> i) & 1) ? b : 0.0f;
        ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i, level_to_duty(x));
        ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i);
    }
}

static void leds_clear(void) {
    for (size_t i = 0; i < LED_COUNT; ++i) {
        ledc_set_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i, level_to_duty(0.0f));
        ledc_update_duty(LEDC_LOW_SPEED_MODE, (ledc_channel_t)i);
    }
}

static void breath_once(uint32_t mask) {
    const int steps = BREATH_PERIOD_MS / FRAME_MS;
    for (int k = 0; k < steps; ++k) {
        float phase = (float)k / (float)(steps - 1);
        leds_set_mask_breath(mask, phase);
        vTaskDelay(pdMS_TO_TICKS(FRAME_MS));
    }
}

static void pattern_knight_rider(void) {
    int pos = 0, dir = +1;
    while (1) {
        breath_once(1u << pos);
        pos += dir;
        if (pos == (int)LED_COUNT - 1) dir = -1;
        else if (pos == 0) dir = +1;
    }
}

static void pattern_binary_counter(void) {
    uint32_t value = 0, maxv = (1u << LED_COUNT);
    while (1) {
        breath_once(value);
        value = (value + 1) % maxv;
    }
}

static void pattern_random_blink(void) {
    while (1) {
        uint32_t r = esp_random();
        uint32_t mask = r & ((1u << LED_COUNT) - 1u);
        if (mask == 0) mask = (1u << (r % LED_COUNT));
        breath_once(mask);
    }
}

static void led_task(void *arg) {
    switch ((led_mode_t)(intptr_t)arg) {
        case MODE_KNIGHT_RIDER:  pattern_knight_rider();  break;
        case MODE_BINARY_COUNTER: pattern_binary_counter(); break;
        case MODE_RANDOM_BLINK:   pattern_random_blink();   break;
        default: break;
    }
    vTaskDelete(NULL);
}

void app_main(void) {
    pwm_init();
    leds_clear();
    xTaskCreate(led_task, "led_breathe", 3072, (void*)(intptr_t)LED_MODE, 5, NULL);
}
