#include "WiFiManager.h"

#include "../config/RobotConfig.h"
#include "../diagnostics/DiagnosticsManager.h"

WiFiManager::WiFiManager()
    : state(Status::IDLE), attemptStartedMs(0), retryStartedMs(0),
      reconnects(0), mdnsUp(false), announced(false) {}

const char* WiFiManager::statusName() const {
    switch (state) {
        case Status::CONNECTING: return "connecting";
        case Status::CONNECTED:  return "connected";
        case Status::RETRY_WAIT: return "retrying";
        case Status::IDLE:
        default:                 return "idle";
    }
}

String WiFiManager::ip() const {
    return connected() ? WiFi.localIP().toString() : String("0.0.0.0");
}

String WiFiManager::mac() const { return WiFi.macAddress(); }

int32_t WiFiManager::rssi() const { return connected() ? WiFi.RSSI() : 0; }

void WiFiManager::init() {
    WiFi.persistent(false);        // don't wear out flash re-storing credentials
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(false);  // retry timing is handled here, explicitly
    WiFi.setSleep(true);           // modem sleep; the robot is not latency critical
    beginAttempt();
}

void WiFiManager::beginAttempt() {
    LOG_INFO("WIFI", String("connecting to \"") + Config::WIFI_SSID + "\"...");
    WiFi.disconnect(false, true);
    WiFi.begin(Config::WIFI_SSID, Config::WIFI_PASSWORD);
    attemptStartedMs = millis();
    state = Status::CONNECTING;
}

void WiFiManager::startMdns() {
    if (mdnsUp) return;
    if (!MDNS.begin(Config::MDNS_HOSTNAME)) {
        LOG_ERROR("WIFI", "mDNS responder failed to start");
        return;
    }
    mdnsUp = true;

    // Advertise both the control port and the dashboard, tagged with the robot
    // ID so a PC client can pick the right robot when several are present.
    MDNS.addService("desktop-robot", "tcp", Config::TCP_PORT);
    MDNS.addServiceTxt("desktop-robot", "tcp", "robot_id", Config::ROBOT_ID);
    MDNS.addServiceTxt("desktop-robot", "tcp", "version", Config::FIRMWARE_VERSION);
    MDNS.addServiceTxt("desktop-robot", "tcp", "protocol", String(Config::PROTOCOL_VERSION));
    MDNS.addService("http", "tcp", Config::HTTP_PORT);

    LOG_INFO("WIFI", String("mDNS: http://") + Config::MDNS_HOSTNAME + ".local/");
}

void WiFiManager::stopMdns() {
    if (!mdnsUp) return;
    MDNS.end();
    mdnsUp = false;
}

void WiFiManager::update() {
    bool linkUp = (WiFi.status() == WL_CONNECTED);
    uint32_t now = millis();

    switch (state) {
        case Status::CONNECTING:
            if (linkUp) {
                state = Status::CONNECTED;
                if (announced) reconnects++;
                announced = true;
                LOG_INFO("WIFI", String("connected, IP ") + WiFi.localIP().toString() +
                                 " (RSSI " + WiFi.RSSI() + " dBm)");
                startMdns();
                if (onConnected) onConnected();
            } else if (now - attemptStartedMs > Config::WIFI_CONNECT_TIMEOUT_MS) {
                LOG_WARN("WIFI", "connect timed out; the robot keeps working offline");
                WiFi.disconnect(false, false);
                state = Status::RETRY_WAIT;
                retryStartedMs = now;
            }
            break;

        case Status::CONNECTED:
            if (!linkUp) {
                LOG_WARN("WIFI", "link lost");
                stopMdns();
                state = Status::RETRY_WAIT;
                retryStartedMs = now;
                if (onDisconnected) onDisconnected();
            }
            break;

        case Status::RETRY_WAIT:
            // Retry on a timer rather than hammering the radio, so a missing
            // access point costs almost nothing.
            if (now - retryStartedMs > Config::WIFI_RETRY_INTERVAL_MS) beginAttempt();
            break;

        case Status::IDLE:
        default:
            break;
    }
}
