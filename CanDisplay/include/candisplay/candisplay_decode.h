#ifndef CANDISPLAY_DECODE_H
#define CANDISPLAY_DECODE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[8];
} CanDisplayFrame;

typedef struct {
    uint16_t speed_centi_kph;
    uint8_t throttle_percent;
    bool brake_active;
    uint16_t engine_rpm;
    uint8_t engine_temp_c;
    uint8_t fuel_percent;
    uint16_t battery_centi_volts;
    int8_t gear;
    bool fault_active;
    uint16_t active_dtc;
} CanDisplayTelemetryState;

typedef enum {
    CANDEC_OK = 0,
    CANDEC_BAD_ARGUMENT,
    CANDEC_BAD_FRAME,
    CANDEC_UNKNOWN_ID,
    CANDEC_SHORT_PAYLOAD,
    CANDEC_BAD_SIGNAL
} CanDecodeStatus;

CanDecodeStatus candisplay_decode_frame(const CanDisplayFrame* frame,
                                        CanDisplayTelemetryState* state);

#ifdef __cplusplus
}
#endif
#endif
