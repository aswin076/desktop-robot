#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <ESPmDNS.h>
#include <WiFi.h>
#include <functional>

// Non-blocking Wi-Fi with automatic retry and mDNS.
//
// Nothing here ever blocks or busy-waits: the robot must keep breathing,
// blinking and responding to touch whether or not the network exists. There is
// no WiFi.waitForConnectResult() anywhere, and a missing access point is a
// normal operating condition, not an error state.
class WiFiManager {
public:
    enum class Status : uint8_t { IDLE, CONNECTING, CONNECTED, RETRY_WAIT };

    using Callback = std::function<void()>;

    WiFiManager();

    void init();
    void update();

    bool connected() const { return state == Status::CONNECTED; }
    Status status() const { return state; }
    const char* statusName() const;

    String ip() const;
    String mac() const;
    int32_t rssi() const;
    bool mdnsRunning() const { return mdnsUp; }

    uint32_t reconnectCount() const { return reconnects; }

    void setOnConnected(Callback cb) { onConnected = cb; }
    void setOnDisconnected(Callback cb) { onDisconnected = cb; }

private:
    Status   state;
    uint32_t attemptStartedMs;
    uint32_t retryStartedMs;
    uint32_t reconnects;
    bool     mdnsUp;
    bool     announced;

    Callback onConnected;
    Callback onDisconnected;

    void beginAttempt();
    void startMdns();
    void stopMdns();
};

#endif // WIFI_MANAGER_H
