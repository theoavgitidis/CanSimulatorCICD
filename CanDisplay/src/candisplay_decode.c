#include "candisplay/candisplay_decode.h"

#include <stddef.h>

static uint16_t read_u16(uint8_t low, uint8_t high) {
    return (uint16_t)((uint16_t)low | (uint16_t)((uint16_t)high << 8U));
}

CanDecodeStatus candisplay_decode_frame(const CanDisplayFrame* frame,
                                        CanDisplayTelemetryState* state) {
    CanDecodeStatus status = CANDEC_OK;

    if ((frame == NULL) || (state == NULL)) {
        status = CANDEC_BAD_ARGUMENT;
    } else if ((frame->id > 0x7FFU) || (frame->dlc > 8U)) {
        status = CANDEC_BAD_FRAME;
    } else {
        uint8_t required = 0U;
        switch (frame->id) {
        case 0x100U:
            required = 4U;
            break;
        case 0x101U:
        case 0x102U:
        case 0x700U:
            required = 3U;
            break;
        case 0x103U:
            required = 1U;
            break;
        default:
            status = CANDEC_UNKNOWN_ID;
            break;
        }
        if ((status == CANDEC_OK) && (frame->dlc < required)) {
            status = CANDEC_SHORT_PAYLOAD;
        }
        if (status == CANDEC_OK) {
            switch (frame->id) {
            case 0x100U:
                if ((frame->data[2] > 100U) || (frame->data[3] > 1U)) {
                    status = CANDEC_BAD_SIGNAL;
                } else {
                    state->speed_centi_kph = read_u16(frame->data[0], frame->data[1]);
                    state->throttle_percent = frame->data[2];
                    state->brake_active = (frame->data[3] == 1U);
                }
                break;
            case 0x101U: {
                uint16_t value = read_u16(frame->data[0], frame->data[1]);
                if (value > 16000U) {
                    status = CANDEC_BAD_SIGNAL;
                } else {
                    state->engine_rpm = value;
                    state->engine_temp_c = frame->data[2];
                }
                break;
            }
            case 0x102U:
                if (frame->data[0] > 100U) {
                    status = CANDEC_BAD_SIGNAL;
                } else {
                    state->fuel_percent = frame->data[0];
                    state->battery_centi_volts = read_u16(frame->data[1], frame->data[2]);
                }
                break;
            case 0x103U:
                if (frame->data[0] > 9U) {
                    status = CANDEC_BAD_SIGNAL;
                } else {
                    state->gear = (int8_t)((int16_t)frame->data[0] - 1);
                }
                break;
            case 0x700U:
                if (frame->data[0] > 1U) {
                    status = CANDEC_BAD_SIGNAL;
                } else {
                    state->fault_active = (frame->data[0] == 1U);
                    state->active_dtc = read_u16(frame->data[1], frame->data[2]);
                }
                break;
            default:
                /* All unsupported identifiers were rejected above. */
                break;
            }
        }
    }
    return status;
}
