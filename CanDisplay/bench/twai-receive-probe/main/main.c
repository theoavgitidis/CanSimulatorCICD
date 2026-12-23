#include <inttypes.h>
#include <stdbool.h>
#include <stdio.h>

#include "driver/twai.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void) {
    twai_general_config_t general =
        TWAI_GENERAL_CONFIG_DEFAULT(GPIO_NUM_4, GPIO_NUM_5, TWAI_MODE_NORMAL);
    const twai_timing_config_t timing = TWAI_TIMING_CONFIG_500KBITS();
    const twai_filter_config_t filter = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    bool status_reported = false;
    unsigned quiet_timeouts = 0;

    general.tx_queue_len = 0;

    ESP_ERROR_CHECK(twai_driver_install(&general, &timing, &filter));
    ESP_ERROR_CHECK(twai_start());
    printf("READY mode=normal bitrate=500000 tx=4 rx=5\n");

    for (;;) {
        twai_message_t message;
        esp_err_t result = twai_receive(&message, pdMS_TO_TICKS(1000));
        if (result == ESP_OK) {
            quiet_timeouts = 0;
            if (message.extd || message.rtr || message.data_length_code > 8 ||
                message.identifier > 0x7ff) {
                printf("SKIP extended=%u rtr=%u id=%" PRIX32 " dlc=%u\n", (unsigned)message.extd,
                       (unsigned)message.rtr, message.identifier,
                       (unsigned)message.data_length_code);
                continue;
            }
            static const char hex[] = "0123456789ABCDEF";
            char data[24];
            unsigned used = 0;
            for (unsigned i = 0; i < message.data_length_code; ++i) {
                if (i != 0) {
                    data[used++] = ' ';
                }
                data[used++] = hex[message.data[i] >> 4];
                data[used++] = hex[message.data[i] & 0x0f];
            }
            data[used] = '\0';
            printf("RX id=%03" PRIX32 " dlc=%u data=%s\n", message.identifier,
                   (unsigned)message.data_length_code, data);
        } else if (result == ESP_ERR_TIMEOUT) {
            twai_status_info_t status;
            esp_err_t status_result = twai_get_status_info(&status);
            if (status_result != ESP_OK || status.state != TWAI_STATE_RUNNING) {
                quiet_timeouts = 0;
                if (!status_reported) {
                    printf("STATUS error=%s state=%d\n", esp_err_to_name(status_result),
                           status_result == ESP_OK ? (int)status.state : -1);
                    status_reported = true;
                }
            } else {
                status_reported = false;
                if (++quiet_timeouts == 5) {
                    printf("READY mode=normal bitrate=500000 tx=4 rx=5\n");
                    quiet_timeouts = 0;
                }
            }
        } else {
            quiet_timeouts = 0;
            printf("ERROR receive=%s\n", esp_err_to_name(result));
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}
