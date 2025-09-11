#include <stdio.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_random.h"

// ===== Config =====
#define LED1_GPIO      GPIO_NUM_2
#define LED2_GPIO      GPIO_NUM_4
#define LED3_GPIO      GPIO_NUM_5

#define BREATH_MS      900     // ระยะเวลาหายใจ 1 ครั้งต่อ mask (ms)
#define CYCLE_HOLD_MS  500     // หน่วงก่อนเปลี่ยนโหมด/ลูป (ms)
#define STEPS          64      // จำนวนสเต็ปต่อการหายใจ (มาก = ลื่นขึ้น)

// เลือกโหมด (เลือกอันเดียว):
//#define PATTERN_MODE_KNIGHT
//#define PATTERN_MODE_BINARY
//#define PATTERN_MODE_RANDOM
#define CYCLE_ALL            // วนครบทุกโหมด

static const char *TAG = "LED_BREATH_PATTERNS";

// ===== LED list =====
static const gpio_num_t LED_PINS[] = { LED1_GPIO, LED2_GPIO, LED3_GPIO };
static const size_t LED_COUNT = sizeof(LED_PINS) / sizeof(LED_PINS[0]);

// ===== LEDC settings =====
#define LEDC_MODE       LEDC_LOW_SPEED_MODE
#define LEDC_TIMER      LEDC_TIMER_0
#define LEDC_FREQ_HZ    5000
#define LEDC_RES        LEDC_TIMER_8_BIT     // duty: 0..255

// จัดช่องให้เท่ากับจำนวน LED (0..LED_COUNT-1)
static ledc_channel_t LEDC_CHS[8] = {
    LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2, LEDC_CHANNEL_3,
    LEDC_CHANNEL_4, LEDC_CHANNEL_5, LEDC_CHANNEL_6, LEDC_CHANNEL_7
};

// ================= Helpers =================
static inline void set_led_duty(size_t idx, uint32_t duty_0_255) {
    if (idx >= LED_COUNT) return;
    ledc_set_duty(LEDC_MODE, LEDC_CHS[idx], duty_0_255);
    ledc_update_duty(LEDC_MODE, LEDC_CHS[idx]);
}

static inline void show_mask_with_duty(uint32_t mask, uint32_t duty_0_255) {
    for (size_t i = 0; i < LED_COUNT; i++) {
        if ((mask >> i) & 0x1) set_led_duty(i, duty_0_255);
        else                   set_led_duty(i, 0);
    }
}

// โค้งหายใจ (0→1→0) แบบ cosine: y = 0.5*(1 - cos(2πx)), x∈[0,1]
static uint8_t breath_curve_step(uint32_t step, uint32_t total_steps) {
    float x = (float)step / (float)total_steps;             // 0..1
    float y = 0.5f * (1.0f - cosf(2.0f * (float)M_PI * x)); // 0..1
    int duty = (int)(y * 255.0f + 0.5f);
    if (duty < 0) duty = 0;
    if (duty > 255) duty = 255;
    return (uint8_t)duty;
}

// หายใจ 1 รอบสำหรับ mask ที่กำหนด (หน้าที่: ทำเอฟเฟกต์กับ “LED ที่ติดใน mask”)
static void breathe_once(uint32_t mask, uint32_t total_ms) {
    if (mask == 0) {
        // all-off แบบหายใจ (คง 0 ทั้งรอบ)
        show_mask_with_duty(0, 0);
        vTaskDelay(pdMS_TO_TICKS(total_ms));
        return;
    }

    uint32_t delay_per_step = total_ms / STEPS;
    if (delay_per_step == 0) delay_per_step = 1;

    for (uint32_t s = 0; s < STEPS; s++) {
        uint8_t duty = breath_curve_step(s, STEPS - 1);
        show_mask_with_duty(mask, duty);
        vTaskDelay(pdMS_TO_TICKS(delay_per_step));
    }
    // จบรอบ ปิดไฟเพื่อความชัด
    show_mask_with_duty(mask, 0);
}

// ================= Init =================
static void led_init_pwm(void) {
    // ตั้ง Timer
    ledc_timer_config_t tcfg = {
        .speed_mode       = LEDC_MODE,
        .duty_resolution  = LEDC_RES,
        .timer_num        = LEDC_TIMER,
        .freq_hz          = LEDC_FREQ_HZ,
        .clk_cfg          = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&tcfg));

    // ตั้ง Channel ให้แต่ละขา
    for (size_t i = 0; i < LED_COUNT; i++) {
        ledc_channel_config_t c = {
            .gpio_num   = LED_PINS[i],
            .speed_mode = LEDC_MODE,
            .channel    = LEDC_CHS[i],
            .intr_type  = LEDC_INTR_DISABLE,
            .timer_sel  = LEDC_TIMER,
            .duty       = 0,
            .hpoint     = 0,
            .flags = { .output_invert = 0 },
        };
        ESP_ERROR_CHECK(ledc_channel_config(&c));
    }

    ESP_LOGI(TAG, "LEDC ready on GPIO %d, %d, %d (8-bit @ %d Hz)",
             LED1_GPIO, LED2_GPIO, LED3_GPIO, LEDC_FREQ_HZ);
}

// ================= Patterns (Breathing) =================

// 1) Knight Rider (วิ่งไป-กลับแบบหายใจทีละดวง)
static void pattern_knight_rider_breath(uint32_t breath_ms, uint32_t rounds) {
    ESP_LOGI(TAG, "Pattern: Knight Rider (breathing)");
    if (LED_COUNT == 0) return;

    for (uint32_t r = 0; r < rounds; r++) {
        // ไปขวา
        for (size_t i = 0; i < LED_COUNT; i++) {
            breathe_once(1u << i, breath_ms);
        }
        // กลับซ้าย (ไม่ซ้ำปลาย)
        if (LED_COUNT > 1) {
            for (int i = (int)LED_COUNT - 2; i >= 1; i--) {
                breathe_once(1u << i, breath_ms);
            }
        }
    }
}

// 2) Binary Counter (นับฐานสอง แต่แต่ละค่า “หายใจ 1 ครั้ง”)
static void pattern_binary_counter_breath(uint32_t breath_ms, uint32_t repeats) {
    ESP_LOGI(TAG, "Pattern: Binary Counter (breathing)");
    uint32_t max = 1u << LED_COUNT;  // 0..(2^N-1)
    for (uint32_t r = 0; r < repeats; r++) {
        for (uint32_t v = 0; v < max; v++) {
            // ให้ 0 แสดงเป็น all-off หายใจ (คือพักจังหวะ)
            breathe_once(v, breath_ms);
        }
    }
}

// 3) Random Blinking (สุ่ม mask แล้ว “หายใจ 1 ครั้ง”)
static void pattern_random_breath(uint32_t breath_ms, uint32_t steps) {
    ESP_LOGI(TAG, "Pattern: Random Blinking (breathing)");
    if (LED_COUNT == 0) return;
    uint32_t max_mask = (1u << LED_COUNT) - 1u; // 1..max_mask
    for (uint32_t s = 0; s < steps; s++) {
        uint32_t r = esp_random();
        uint32_t mask = r % (max_mask + 1u); // 0..max_mask
        if (mask == 0) mask = 1u << (r % LED_COUNT); // กัน all-off ถ้าต้องการเห็นแสง
        breathe_once(mask, breath_ms);
    }
}

// ================= Task =================
static void led_patterns_task(void *arg) {
    while (1) {
    #ifdef PATTERN_MODE_KNIGHT
        pattern_knight_rider_breath(BREATH_MS, 4);
        vTaskDelay(pdMS_TO_TICKS(CYCLE_HOLD_MS));
    #elif defined(PATTERN_MODE_BINARY)
        pattern_binary_counter_breath(BREATH_MS, 2);
        vTaskDelay(pdMS_TO_TICKS(CYCLE_HOLD_MS));
    #elif defined(PATTERN_MODE_RANDOM)
        pattern_random_breath(BREATH_MS, 12);
        vTaskDelay(pdMS_TO_TICKS(CYCLE_HOLD_MS));
    #elif defined(CYCLE_ALL)
        pattern_knight_rider_breath(BREATH_MS, 4);
        vTaskDelay(pdMS_TO_TICKS(CYCLE_HOLD_MS));
        pattern_binary_counter_breath(BREATH_MS, 2);
        vTaskDelay(pdMS_TO_TICKS(CYCLE_HOLD_MS));
        pattern_random_breath(BREATH_MS, 12);
        vTaskDelay(pdMS_TO_TICKS(CYCLE_HOLD_MS));
    #else
    #error "Select one: PATTERN_MODE_KNIGHT / PATTERN_MODE_BINARY / PATTERN_MODE_RANDOM / CYCLE_ALL"
    #endif
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "ESP32 LED Breathing Patterns Started");
    led_init_pwm();
    xTaskCreate(led_patterns_task, "led_patterns_task", 3072, NULL, 5, NULL);
}
