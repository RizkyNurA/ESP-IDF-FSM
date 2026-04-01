#include <stdio.h>
#include "esp_log.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "esp_timer.h"

#define Pin_Button 22
#define Pin_LED 23

typedef enum {
    EDGE_NONE = 0,
    EDGE_RISING,
    EDGE_FALLING
} edge_t;

typedef enum {
    PRESS_NONE = 0,
    PRESS_SHORT,   // ~1 detik
    PRESS_LONG     // ~2 detik
} press_type_t;

typedef enum {
    BTN_IDLE = 0,     // tidak ditekan
    BTN_DEBOUNCE,     // lagi stabilisasi
    BTN_PRESSED,      // sedang ditekan
    BTN_HOLD,         // sudah lama ditekan
} btn_state_t;

typedef struct {
    btn_state_t state;
    int last_level;
    int64_t timestamp;
} button_t;

#define DEBOUNCE_TIME 20000      // 20 ms (microsecond)
#define SHORT_PRESS_TIME 1000000 // 1 detik
#define LONG_PRESS_TIME 5000000  // 2 detik

press_type_t button_update(button_t *btn, gpio_num_t pin)
{
    int level = gpio_get_level(pin);
    int64_t now = esp_timer_get_time();

    switch (btn->state)
    {
        case BTN_IDLE:
            if (level == 1) {
                btn->state = BTN_DEBOUNCE;
                btn->timestamp = now;
            }
            break;

        case BTN_DEBOUNCE:
            if ((now - btn->timestamp) > DEBOUNCE_TIME) {
                if (level == 1) {
                    btn->state = BTN_PRESSED;
                    btn->timestamp = now;
                } else {
                    btn->state = BTN_IDLE;
                }
            }
            break;

        case BTN_PRESSED:
            if (level == 0) {
                int64_t duration = now - btn->timestamp;

                btn->state = BTN_IDLE;

                if (duration >= LONG_PRESS_TIME)
                    return PRESS_LONG;
                else if (duration >= SHORT_PRESS_TIME)
                    return PRESS_SHORT;
            }
            else if ((now - btn->timestamp) >= LONG_PRESS_TIME) {
                btn->state = BTN_HOLD;
            }
            break;

        case BTN_HOLD:
            if (level == 0) {
                btn->state = BTN_IDLE;
                return PRESS_LONG;
            }
            break;
    }

    return PRESS_NONE;
}

press_type_t button_get_press_type(gpio_num_t pin)
{
    static int last_state = 0;
    static int64_t press_time = 0;

    int current_state = gpio_get_level(pin);

    // tombol ditekan (rising edge)
    if (last_state == 0 && current_state == 1) {
        press_time = esp_timer_get_time(); // microsecond
    }

    // tombol dilepas (falling edge)
    if (last_state == 1 && current_state == 0) {
        int64_t duration = esp_timer_get_time() - press_time;

        // konversi ke ms
        duration /= 1000;

        if (duration >= 2000) {
            last_state = current_state;
            return PRESS_LONG;
        } 
        else if (duration >= 1000) {
            last_state = current_state;
            return PRESS_SHORT;
        }
    }

    last_state = current_state;
    return PRESS_NONE;
}

edge_t gpio_detect_edge(gpio_num_t pin)
{
    static int last_state = -1;  // -1 = uninitialized
    int current_state = gpio_get_level(pin);

    if (last_state == -1) {
        last_state = current_state;
        return EDGE_NONE;
    }

    edge_t result = EDGE_NONE;

    if (last_state == 0 && current_state == 1) {
        result = EDGE_RISING;
    } 
    else if (last_state == 1 && current_state == 0) {
        result = EDGE_FALLING;
    } 
    else {
    }

    last_state = current_state;
    return result;
}

void GPIO_Initialation(){

    gpio_reset_pin(Pin_Button);
    gpio_set_direction(Pin_Button, GPIO_MODE_INPUT);
    gpio_set_pull_mode(Pin_Button, GPIO_PULLDOWN_ONLY);

    gpio_reset_pin(Pin_LED);
    gpio_set_direction(Pin_LED, GPIO_MODE_OUTPUT);
}

void app_main(void)
{
    GPIO_Initialation();

    button_t btn = { .state = BTN_IDLE };

    while (1)
    {
        press_type_t event = button_update(&btn, Pin_Button);

        if (event == PRESS_SHORT) {
            ESP_LOGI("BTN", "SHORT");
        }
        else if (event == PRESS_LONG) {
            ESP_LOGI("BTN", "LONG");
        }

        vTaskDelay(10 / portTICK_PERIOD_MS);
    }
}