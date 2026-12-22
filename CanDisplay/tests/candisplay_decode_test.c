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

/* Each vector starts with distinct, nonzero state so every unrelated field is checked. */
static int test_contract_vectors(void) {
    static const CanDisplayTelemetryState initial = {321U, 17U,   true, 4321U, 88U,
                                                     23U,  1234U, -1,   true,  0x9876U};
    struct Vector {
        CanDisplayFrame frame;
        CanDisplayTelemetryState expected;
    };
    static const struct Vector vectors[] = {
        {{0x100U, 4U, {0x34U, 0x12U, 42U, 0U}},
         {0x1234U, 42U, false, 4321U, 88U, 23U, 1234U, -1, true, 0x9876U}},
        {{0x100U, 8U, {0U, 0U, 0U, 0U, 0xffU, 0xffU, 0xffU, 0xffU}},
         {0U, 0U, false, 4321U, 88U, 23U, 1234U, -1, true, 0x9876U}},
        {{0x100U, 8U, {0xffU, 0xffU, 100U, 1U, 0xffU, 0xffU, 0xffU, 0xffU}},
         {65535U, 100U, true, 4321U, 88U, 23U, 1234U, -1, true, 0x9876U}},
        {{0x101U, 3U, {0x34U, 0x12U, 77U}},
         {321U, 17U, true, 0x1234U, 77U, 23U, 1234U, -1, true, 0x9876U}},
        {{0x101U, 8U, {0U, 0U, 0U, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU}},
         {321U, 17U, true, 0U, 0U, 23U, 1234U, -1, true, 0x9876U}},
        {{0x101U, 8U, {0x80U, 0x3eU, 255U, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU}},
         {321U, 17U, true, 16000U, 255U, 23U, 1234U, -1, true, 0x9876U}},
        {{0x102U, 3U, {42U, 0x34U, 0x12U}},
         {321U, 17U, true, 4321U, 88U, 42U, 0x1234U, -1, true, 0x9876U}},
        {{0x102U, 8U, {0U, 0U, 0U, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU}},
         {321U, 17U, true, 4321U, 88U, 0U, 0U, -1, true, 0x9876U}},
        {{0x102U, 8U, {100U, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU}},
         {321U, 17U, true, 4321U, 88U, 100U, 65535U, -1, true, 0x9876U}},
        {{0x103U, 1U, {1U}}, {321U, 17U, true, 4321U, 88U, 23U, 1234U, 0, true, 0x9876U}},
        {{0x103U, 8U, {9U, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU}},
         {321U, 17U, true, 4321U, 88U, 23U, 1234U, 8, true, 0x9876U}},
        {{0x700U, 3U, {0U, 0x34U, 0x12U}},
         {321U, 17U, true, 4321U, 88U, 23U, 1234U, -1, false, 0x1234U}},
        {{0x700U, 8U, {1U, 0U, 0U, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU}},
         {321U, 17U, true, 4321U, 88U, 23U, 1234U, -1, true, 0U}},
        {{0x700U, 8U, {0U, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU}},
         {321U, 17U, true, 4321U, 88U, 23U, 1234U, -1, false, 65535U}},
    };
    size_t i;
    for (i = 0U; i < sizeof vectors / sizeof vectors[0]; ++i) {
        CanDisplayTelemetryState actual = initial;
        CHECK(candisplay_decode_frame(&vectors[i].frame, &actual) == CANDEC_OK);
        CHECK(same_state(&actual, &vectors[i].expected));
    }
    for (i = 0U; i <= 9U; ++i) {
        CanDisplayFrame frame = {0x103U, 1U, {0U}};
        CanDisplayTelemetryState actual = initial;
        CanDisplayTelemetryState expected = initial;
        frame.data[0] = (uint8_t)i;
        expected.gear = (int8_t)((int)i - 1);
        CHECK(candisplay_decode_frame(&frame, &actual) == CANDEC_OK);
        CHECK(same_state(&actual, &expected));
    }
    return 0;
}

static int test_rejections(void) {
    static const CanDisplayTelemetryState initial = {321U, 17U,   true, 4321U, 88U,
                                                     23U,  1234U, -1,   true,  0x9876U};
    static const struct {
        CanDisplayFrame frame;
        CanDecodeStatus status;
    } cases[] = {
        {{0x100U, 4U, {0U, 0U, 101U, 0U}}, CANDEC_BAD_SIGNAL},
        {{0x100U, 4U, {0U, 0U, 0U, 2U}}, CANDEC_BAD_SIGNAL},
        {{0x101U, 3U, {0x81U, 0x3eU, 0U}}, CANDEC_BAD_SIGNAL},
        {{0x102U, 3U, {101U, 0U, 0U}}, CANDEC_BAD_SIGNAL},
        {{0x103U, 1U, {10U}}, CANDEC_BAD_SIGNAL},
        {{0x700U, 3U, {2U, 0U, 0U}}, CANDEC_BAD_SIGNAL},
        {{0U, 8U, {0U}}, CANDEC_UNKNOWN_ID},
        {{0x7ffU, 0U, {0U}}, CANDEC_UNKNOWN_ID},
        {{0x800U, 8U, {0U}}, CANDEC_BAD_FRAME},
        {{UINT32_MAX, 8U, {0U}}, CANDEC_BAD_FRAME},
        {{0x100U, 9U, {0U}}, CANDEC_BAD_FRAME},
        {{0x111U, 9U, {0U}}, CANDEC_BAD_FRAME},
        {{0x800U, 9U, {0U}}, CANDEC_BAD_FRAME},
    };
    static const uint32_t ids[] = {0x100U, 0x101U, 0x102U, 0x103U, 0x700U};
    static const uint8_t minimum[] = {4U, 3U, 3U, 1U, 3U};
    CanDisplayTelemetryState actual = initial;
    size_t i;
    CHECK(candisplay_decode_frame(NULL, &actual) == CANDEC_BAD_ARGUMENT);
    CHECK(same_state(&actual, &initial));
    CHECK(candisplay_decode_frame(NULL, NULL) == CANDEC_BAD_ARGUMENT);
    for (i = 0U; i < sizeof cases / sizeof cases[0]; ++i) {
        actual = initial;
        CHECK(candisplay_decode_frame(&cases[i].frame, &actual) == cases[i].status);
        CHECK(same_state(&actual, &initial));
        CHECK(candisplay_decode_frame(&cases[i].frame, NULL) == CANDEC_BAD_ARGUMENT);
    }
    for (i = 0U; i < sizeof ids / sizeof ids[0]; ++i) {
        uint8_t length;
        for (length = 0U; length < minimum[i]; ++length) {
            CanDisplayFrame frame = {0U, 0U, {0xffU, 0xffU, 0xffU, 0xffU}};
            frame.id = ids[i];
            frame.dlc = length;
            actual = initial;
            CHECK(candisplay_decode_frame(&frame, &actual) == CANDEC_SHORT_PAYLOAD);
            CHECK(same_state(&actual, &initial));
        }
    }
    return 0;
}
static int test_accumulated_sequence(void) {
    static const CanDisplayFrame frames[] = {
        {0x100U, 8U, {0x10U, 0x27U, 0x32U, 0U}}, {0x101U, 8U, {0xb8U, 0x0bU, 0x5aU}},
        {0x102U, 8U, {0x4bU, 0xecU, 0x04U}},     {0x103U, 8U, {0x04U}},
        {0x700U, 8U, {1U, 0x20U, 0x04U}},
    };
    CanDisplayTelemetryState actual = {0};
    CanDisplayTelemetryState expected = {10000U, 50U,   false, 3000U, 90U,
                                         75U,    1260U, 3,     true,  0x0420U};
    CanDisplayFrame motion = frames[0];
    CanDisplayFrame diagnostics = frames[4];
    size_t i;
    for (i = 0U; i < sizeof frames / sizeof frames[0]; ++i) {
        CHECK(candisplay_decode_frame(&frames[i], &actual) == CANDEC_OK);
    }
    CHECK(same_state(&actual, &expected));
    motion.data[3] = 1U;
    expected.brake_active = true;
    CHECK(candisplay_decode_frame(&motion, &actual) == CANDEC_OK);
    CHECK(same_state(&actual, &expected));
    diagnostics.data[0] = 0U;
    expected.fault_active = false;
    CHECK(candisplay_decode_frame(&diagnostics, &actual) == CANDEC_OK);
    CHECK(same_state(&actual, &expected));
    motion.data[3] = 0U;
    expected.brake_active = false;
    CHECK(candisplay_decode_frame(&motion, &actual) == CANDEC_OK);
    CHECK(same_state(&actual, &expected));
    diagnostics.data[0] = 1U;
    expected.fault_active = true;
    CHECK(candisplay_decode_frame(&diagnostics, &actual) == CANDEC_OK);
    CHECK(same_state(&actual, &expected));
    return 0;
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
    CHECK(test_accumulated_sequence() == 0);
    CHECK(test_contract_vectors() == 0);
    CHECK(test_rejections() == 0);
    return 0;
}
