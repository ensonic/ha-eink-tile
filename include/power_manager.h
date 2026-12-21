#pragma once

#include <Arduino.h>

namespace PowerMgmt {

// Disable unused Bluetooth radio and clock CPU down to CPU_FREQ_IDLE_MHZ (80 MHz)
// to reduce idle heat while keeping the 80 MHz APB bus required by Wi-Fi & peripherals.
void init();

// Apply Wi-Fi TX power (WIFI_TX_POWER_LEVEL) and modem sleep policy:
// - WIFI_PS_NONE while SoftAP or high-perf OTA mode is active
// - WIFI_PS_MAX_MODEM during normal Station operation
void applyWifiPowerProfile(bool apActive);

// Reference-counted temporary boost to CPU_FREQ_OTA_MHZ (240 MHz) + WIFI_PS_NONE
// for TLS handshakes and firmware flashing.
void beginHighPerf(const char* reason);
void endHighPerf();

struct HighPerfGuard {
    explicit HighPerfGuard(const char* reason) { beginHighPerf(reason); }
    ~HighPerfGuard() { endHighPerf(); }
    HighPerfGuard(const HighPerfGuard&) = delete;
    HighPerfGuard& operator=(const HighPerfGuard&) = delete;
};

} // namespace PowerMgmt
