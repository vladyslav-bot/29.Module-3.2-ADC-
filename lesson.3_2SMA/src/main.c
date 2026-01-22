#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/adc.h"
#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
 
#define ADC_CHANNEL      ADC_CHANNEL_3   // GPIO4
#define ADC_UNIT_USED     ADC_UNIT_1
#define LED_GPIO          GPIO_NUM_2

#define SMA_WINDOW_SIZE   10

#define LOW_THRESHOLD     1500   // LED ON
#define HIGH_THRESHOLD    2000   // LED OFF

static int sma_buffer[SMA_WINDOW_SIZE];
static int sma_index = 0;
static int sma_sum = 0;

int sma_filter(int new_value)
{
    sma_sum -= sma_buffer[sma_index];
    sma_buffer[sma_index] = new_value;
    sma_sum += new_value;

    sma_index = (sma_index + 1) % SMA_WINDOW_SIZE;

    return sma_sum / SMA_WINDOW_SIZE;
}

void app_main(void)
{
    // --- LED GPIO ---
    gpio_config_t io_conf = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT
    };
    gpio_config(&io_conf);
    gpio_set_level(LED_GPIO, 0);

    // --- ADC oneshot init ---
    adc_oneshot_unit_handle_t adc_handle;
    adc_oneshot_unit_init_cfg_t init_config = {
    .unit_id = ADC_UNIT_USED,
};
    adc_oneshot_new_unit(&init_config, &adc_handle);

    adc_oneshot_chan_cfg_t channel_config = {
        .atten = ADC_ATTEN_DB_11,      // до ~3.3V
        .bitwidth = ADC_BITWIDTH_12,
    };
    adc_oneshot_config_channel(adc_handle, ADC_CHANNEL, &channel_config);

    int adc_raw;
    int filtered_value;
    int led_state = 0;

    // Ініціалізація SMA
    for (int i = 0; i < SMA_WINDOW_SIZE; i++) {
        sma_buffer[i] = 0;
    }

    while (1) {
        adc_oneshot_read(adc_handle, ADC_CHANNEL, &adc_raw);
        filtered_value = sma_filter(adc_raw);

        // --- Гістерезис ---
        if (filtered_value < LOW_THRESHOLD && !led_state) {
            gpio_set_level(LED_GPIO, 1);
            led_state = 1;
        }
        else if (filtered_value > HIGH_THRESHOLD && led_state) {
            gpio_set_level(LED_GPIO, 0);
            led_state = 0;
        }

        printf("ADC: %d | SMA: %d | LED: %s\n",
               adc_raw,
               filtered_value,
               led_state ? "ON" : "OFF");

        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
