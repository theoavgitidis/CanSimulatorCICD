#include "candisplay/candisplay_decode.h"

#include <stdio.h>
#define CHECK(condition)                                                                           \
    do {                                                                                           \
        if (!(condition)) {                                                                        \
            (void)fprintf(stderr, "check failed at line %d: %s\n", __LINE__, #condition);          \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static bool same_state(const CanDisplayTelemetryState* a, const CanDisplayTelemetryState* b) {
    return (a->speed_centi_kph == b->speed_centi_kph) &&
           (a->throttle_percent == b->throttle_percent) && (a->brake_active == b->brake_active) &&
           (a->engine_rpm == b->engine_rpm) && (a->engine_temp_c == b->engine_temp_c) &&
           (a->fuel_percent == b->fuel_percent) &&
           (a->battery_centi_volts == b->battery_centi_volts) && (a->gear == b->gear) &&
           (a->fault_active == b->fault_active) && (a->active_dtc == b->active_dtc);
}

int main(void) {
    CanDisplayTelemetryState state = {0};
    CanDisplayTelemetryState before;
    CanDisplayFrame frame = {0x100U, 4U, {0x10U, 0x27U, 100U, 1U}};
    CHECK(candisplay_decode_frame(NULL, &state) == CANDEC_BAD_ARGUMENT);
    CHECK(candisplay_decode_frame(&frame, NULL) == CANDEC_BAD_ARGUMENT);
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_OK);
    CHECK(state.speed_centi_kph == 10000U && state.throttle_percent == 100U && state.brake_active);
    before = state;
    frame.data[2] = 101U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_BAD_SIGNAL);
    CHECK(same_state(&state, &before));
    frame.data[2] = 0U;
    frame.data[3] = 2U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_BAD_SIGNAL);
    frame.dlc = 3U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_SHORT_PAYLOAD);
    frame.dlc = 9U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_BAD_FRAME);
    frame.dlc = 0U;
    frame.id = 0x800U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_BAD_FRAME);
    frame.id = 0x111U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_UNKNOWN_ID);
    frame.id = 0x101U;
    frame.dlc = 3U;
    frame.data[0] = 0x80U;
    frame.data[1] = 0x3eU;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_OK && state.engine_rpm == 16000U);
    frame.data[0] = 0x81U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_BAD_SIGNAL);
    frame.id = 0x102U;
    frame.data[0] = 101U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_BAD_SIGNAL);
    frame.data[0] = 100U;
    frame.data[1] = 0xffU;
    frame.data[2] = 0xffU;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_OK &&
          state.battery_centi_volts == 65535U);
    frame.id = 0x103U;
    frame.dlc = 1U;
    frame.data[0] = 0U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_OK && state.gear == -1);
    frame.data[0] = 9U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_OK && state.gear == 8);
    frame.data[0] = 10U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_BAD_SIGNAL);
    frame.id = 0x700U;
    frame.dlc = 3U;
    frame.data[0] = 0U;
    frame.data[1] = 0xffU;
    frame.data[2] = 0xffU;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_OK && !state.fault_active &&
          state.active_dtc == 65535U);
    before = state;
    frame.data[0] = 2U;
    CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_BAD_SIGNAL);
    CHECK(same_state(&state, &before));
    {
        static const uint32_t ids[] = {0x100U, 0x101U, 0x102U, 0x103U, 0x700U};
        static const uint8_t minimum[] = {4U, 3U, 3U, 1U, 3U};
        size_t i;
        before = state;
        for (i = 0U; i < (sizeof ids / sizeof ids[0]); ++i) {
            frame.id = ids[i];
            frame.dlc = (uint8_t)(minimum[i] - 1U);
            CHECK(candisplay_decode_frame(&frame, &state) == CANDEC_SHORT_PAYLOAD);
            CHECK(same_state(&state, &before));
        }
    }
    return 0;
}
