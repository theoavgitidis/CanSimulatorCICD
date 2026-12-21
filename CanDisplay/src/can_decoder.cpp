#include "candisplay/can_decoder.hpp"
#include "candisplay/candisplay_decode.h"

#include <algorithm>

namespace candisplay {

bool decodeCanFrame(const CanFrameView& frame, TelemetryState& state) {
    CanDisplayFrame input{};
    input.id = frame.id;
    input.dlc = frame.dlc;
    std::copy(frame.data.begin(), frame.data.end(), input.data);
    CanDisplayTelemetryState decoded{};
    if (candisplay_decode_frame(&input, &decoded) != CANDEC_OK) {
        return false;
    }
    switch (frame.id) {
    case 0x100:
        state.speed_kph = static_cast<double>(decoded.speed_centi_kph) * 0.01;
        state.throttle_percent = decoded.throttle_percent;
        state.brake_active = decoded.brake_active;
        break;
    case 0x101:
        state.engine_rpm = decoded.engine_rpm;
        state.engine_temp_c = decoded.engine_temp_c;
        break;
    case 0x102:
        state.fuel_percent = decoded.fuel_percent;
        state.battery_voltage = static_cast<double>(decoded.battery_centi_volts) * 0.01;
        break;
    case 0x103:
        state.gear = decoded.gear;
        break;
    case 0x700:
        state.fault_active = decoded.fault_active;
        state.active_dtc = decoded.active_dtc;
        break;
    default:
        return false;
    }
    return true;
}

} // namespace candisplay
