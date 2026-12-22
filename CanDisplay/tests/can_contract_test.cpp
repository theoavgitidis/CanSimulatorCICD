#include "candisplay/can_decoder.hpp"
#include "candisplay/candisplay_decode.h"
#include "cansim/can_encoder.hpp"
#include "cansim/can_signal_map.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <exception>
#include <iostream>

namespace {

bool matches(const CanDisplayTelemetryState& actual, const CanDisplayTelemetryState& expected) {
    return actual.speed_centi_kph == expected.speed_centi_kph &&
           actual.throttle_percent == expected.throttle_percent &&
           actual.brake_active == expected.brake_active &&
           actual.engine_rpm == expected.engine_rpm &&
           actual.engine_temp_c == expected.engine_temp_c &&
           actual.fuel_percent == expected.fuel_percent &&
           actual.battery_centi_volts == expected.battery_centi_volts &&
           actual.gear == expected.gear && actual.fault_active == expected.fault_active &&
           actual.active_dtc == expected.active_dtc;
}

bool matches(const candisplay::TelemetryState& actual, const CanDisplayTelemetryState& expected) {
    return std::abs(actual.speed_kph - static_cast<double>(expected.speed_centi_kph) * 0.01) <
               0.000001 &&
           actual.throttle_percent == expected.throttle_percent &&
           actual.brake_active == expected.brake_active &&
           actual.engine_rpm == expected.engine_rpm &&
           actual.engine_temp_c == expected.engine_temp_c &&
           actual.fuel_percent == expected.fuel_percent &&
           std::abs(actual.battery_voltage -
                    static_cast<double>(expected.battery_centi_volts) * 0.01) < 0.000001 &&
           actual.gear == expected.gear && actual.fault_active == expected.fault_active &&
           actual.active_dtc == expected.active_dtc;
}

bool checkSet(const cansim::SignalMapCanEncoder& encoder, const cansim::VehicleState& input,
              const CanDisplayTelemetryState& expected, CanDisplayTelemetryState& c_state,
              candisplay::TelemetryState& cpp_state, const char* scenario, bool check_wire) {
    constexpr std::array<std::uint32_t, 5> ids{0x100U, 0x101U, 0x102U, 0x103U, 0x700U};
    constexpr std::array<std::array<std::uint8_t, 8>, 5> wire{{
        {0x35U, 0x12U, 43U, 1U, 0U, 0U, 0U, 0U},
        {0x45U, 0x23U, 78U, 0U, 0U, 0U, 0U, 0U},
        {62U, 0x1eU, 0x07U, 0U, 0U, 0U, 0U, 0U},
        {5U, 0U, 0U, 0U, 0U, 0U, 0U, 0U},
        {1U, 0x56U, 0x34U, 0U, 0U, 0U, 0U, 0U},
    }};
    std::array<bool, 5> seen{};
    const auto frames = encoder.encodeAll(input);
    if (frames.size() != ids.size()) {
        std::cerr << scenario << ": expected exactly five frames\n";
        return false;
    }
    for (const auto& frame : frames) {
        const auto it = std::find(ids.begin(), ids.end(), frame.id);
        if (it == ids.end()) {
            std::cerr << scenario << ": unexpected CAN ID 0x" << std::hex << frame.id << std::dec
                      << '\n';
            return false;
        }
        const auto index = static_cast<std::size_t>(it - ids.begin());
        if (seen[index] || frame.dlc != 8U || (check_wire && frame.data != wire[index])) {
            std::cerr << scenario << ": duplicate ID, invalid DLC, or unexpected wire bytes for 0x"
                      << std::hex << frame.id << std::dec << '\n';
            return false;
        }
        seen[index] = true;
        CanDisplayFrame c_frame{};
        c_frame.id = frame.id;
        c_frame.dlc = frame.dlc;
        std::copy(frame.data.begin(), frame.data.end(), c_frame.data);
        const candisplay::CanFrameView cpp_frame{frame.id, frame.dlc, frame.data};
        if (candisplay_decode_frame(&c_frame, &c_state) != CANDEC_OK ||
            !candisplay::decodeCanFrame(cpp_frame, cpp_state)) {
            std::cerr << scenario << ": decoder rejected CAN ID 0x" << std::hex << frame.id
                      << std::dec << '\n';
            return false;
        }
    }
    if (!matches(c_state, expected) || !matches(cpp_state, expected)) {
        std::cerr << scenario << ": decoded state differs from expected contract values\n";
        return false;
    }
    return true;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Expected signal map path\n";
        return 1;
    }
    try {
        const cansim::SignalMapCanEncoder encoder{cansim::loadCanSignalMap(argv[1])};
        const cansim::VehicleState representative{46.606, 42.6,   true, 0x2345, 77.6,
                                                  61.6,   18.216, 4,    0x3456};
        const CanDisplayTelemetryState representative_expected{4661U, 43U, true, 0x2345U, 78U, 62U,
                                                               1822U, 4,   true, 0x3456U};
        const cansim::VehicleState minimum{0.0, 0.0, false, 0, 0.0, 0.0, 0.0, -1, 0};
        const CanDisplayTelemetryState minimum_expected{0U, 0U, false, 0U,    0U,
                                                        0U, 0U, -1,    false, 0U};
        const cansim::VehicleState maximum{655.35, 100.0,  true, 16000, 255.0,
                                           100.0,  655.35, 8,    65535};
        const CanDisplayTelemetryState maximum_expected{65535U, 100U,   true, 16000U, 255U,
                                                        100U,   65535U, 8,    true,   65535U};
        CanDisplayTelemetryState c_state{};
        candisplay::TelemetryState cpp_state{};
        if (!checkSet(encoder, representative, representative_expected, c_state, cpp_state,
                      "representative", true) ||
            !checkSet(encoder, minimum, minimum_expected, c_state, cpp_state, "minimum", false) ||
            !checkSet(encoder, maximum, maximum_expected, c_state, cpp_state, "maximum", false) ||
            !checkSet(encoder, minimum, minimum_expected, c_state, cpp_state, "minimum repeat",
                      false)) {
            return 1;
        }
    } catch (const std::exception& error) {
        std::cerr << "Contract test failed: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
