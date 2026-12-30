#include "WebDashboard.h"

#include <string.h>

#include "TCPServer.h"
#include "WebDashboardPage.h"
#include "WiFiManager.h"
#include "../config/RobotConfig.h"
#include "../diagnostics/DiagnosticsManager.h"

namespace {
// Large enough for the full status object; sized once, on the stack, per
// request rather than being built with String concatenation.
constexpr size_t STATUS_BUF = 1024;

bool looksNumeric(const String& s) {
    if (!s.length()) return false;
    for (size_t i = 0; i < s.length(); i++) {
        if (!isdigit((unsigned char)s[i])) return false;
    }
    return true;
}
} // namespace

WebDashboard::WebDashboard(RobotRuntime* r, WiFiManager* w, TcpServer* t)
    : server(Config::HTTP_PORT), protocol(r, w), runtime(r), wifi(w), tcp(t),
      started(false), requests(0) {}

void WebDashboard::init() {
    routes();
    LOG_INFO("NETWORK", String("Web dashboard will serve on port ") + Config::HTTP_PORT);
}

void WebDashboard::routes() {
    server.on("/", HTTP_GET, [this]() { handleRoot(); });
    server.on("/status", HTTP_GET, [this]() { handleStatus(); });
    server.on("/api/cmd", HTTP_GET, [this]() { handleCommand(); });
    server.on("/api/catalog", HTTP_GET, [this]() { handleCatalog(); });
    server.onNotFound([this]() { handleNotFound(); });
}

void WebDashboard::handleRoot() {
    requests++;
    // Streamed straight out of flash; the page never occupies RAM as a String.
    server.sendHeader("Cache-Control", "no-store");
    server.send_P(200, "text/html", DASHBOARD_HTML);
}

size_t WebDashboard::buildStatusJson(char* out, size_t outLen) {
    JsonDocument doc;
    doc["robot_id"] = Config::ROBOT_ID;
    doc["state"] = runtime->stateNameStr();
    doc["emotion"] = Emotions::name(runtime->animation()->getEmotion());
    doc["animation"] = runtime->animation()->currentName();
    doc["asleep"] = runtime->isAsleep();
    doc["task"] = runtime->taskIndex();
    doc["task_count"] = runtime->taskCount();
    doc["brightness"] = runtime->brightness();

    doc["wifi"] = wifi && wifi->connected();
    doc["ip"] = wifi ? wifi->ip() : String("0.0.0.0");
    doc["rssi"] = wifi ? wifi->rssi() : 0;
    doc["tcp"] = tcp && tcp->clientConnected();

    doc["uptime"] = millis() / 1000;
    doc["free_heap"] = ESP.getFreeHeap();
    doc["min_free_heap"] = ESP.getMinFreeHeap();
    doc["fps"] = (int)(runtime->animation()->getFps() + 0.5f);
    doc["firmware"] = Config::FIRMWARE_VERSION;

    IMUManager::Reading r = runtime->imu()->reading();
    JsonObject imu = doc["imu"].to<JsonObject>();
    imu["available"] = runtime->imu()->ok();
    imu["chip"] = runtime->imu()->chipName();
    imu["x"] = roundf(r.ax * 100) / 100.0f;
    imu["y"] = roundf(r.ay * 100) / 100.0f;
    imu["z"] = roundf(r.az * 100) / 100.0f;
    imu["tilt"] = runtime->imu()->tiltName();

    JsonArray touch = doc["touch"].to<JsonArray>();
    for (uint8_t i = 0; i < 2; i++) {
        TouchManager::ChannelDebug d = runtime->touch()->debug(i);
        JsonObject o = touch.add<JsonObject>();
        o["pressed"] = d.pressed;
        o["dev"] = roundf(d.deviation * 1000) / 1000.0f;
        o["raw"] = d.raw;
    }

    return serializeJson(doc, out, outLen);
}

void WebDashboard::handleStatus() {
    requests++;
    char buf[STATUS_BUF];
    size_t n = buildStatusJson(buf, sizeof(buf));
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", n ? buf : "{}");
}

void WebDashboard::handleCommand() {
    requests++;

    String c = server.arg("c");
    String v = server.arg("v");

    if (!c.length()) {
        server.send(400, "application/json",
                    "{\"type\":\"error\",\"error\":\"missing_command\"}");
        return;
    }

    // Reuse the wire protocol rather than reimplementing dispatch. Buttons on
    // this page are literally the same code path as a PC client's JSON.
    char line[ProtocolManager::MAX_MESSAGE];
    if (v.length()) {
        // set_brightness expects a number, not a string; everything else takes
        // a name.
        if (looksNumeric(v)) {
            snprintf(line, sizeof(line),
                     "{\"type\":\"command\",\"command\":\"%s\",\"value\":%s}",
                     c.c_str(), v.c_str());
        } else {
            snprintf(line, sizeof(line),
                     "{\"type\":\"command\",\"command\":\"%s\",\"value\":\"%s\"}",
                     c.c_str(), v.c_str());
        }
    } else {
        snprintf(line, sizeof(line),
                 "{\"type\":\"command\",\"command\":\"%s\"}", c.c_str());
    }

    char out[ProtocolManager::MAX_MESSAGE];
    if (!protocol.handleLine(line, out, sizeof(out))) {
        server.send(200, "application/json", "{\"status\":\"ok\"}");
        return;
    }

    // handleLine terminates with a newline for the TCP framing; HTTP does not
    // need it.
    size_t len = strlen(out);
    if (len && out[len - 1] == '\n') out[len - 1] = '\0';

    bool isError = strstr(out, "\"type\":\"error\"") != nullptr;
    server.send(isError ? 400 : 200, "application/json", out);
}

void WebDashboard::handleCatalog() {
    requests++;

    // Built by hand: an 60-name array through ArduinoJson would need a far
    // larger document than this streams in.
    String body;
    body.reserve(1400);
    body = "{\"animations\":[";
    for (uint8_t i = 0; i < AnimLib::count(); i++) {
        if (i) body += ',';
        body += '"';
        body += AnimLib::name((AnimId)i);
        body += '"';
    }
    body += "],\"emotions\":[";
    for (uint8_t i = 0; i < (uint8_t)Emotion::_COUNT; i++) {
        if (i) body += ',';
        body += '"';
        body += Emotions::name((Emotion)i);
        body += '"';
    }
    body += "]}";

    server.sendHeader("Cache-Control", "max-age=3600");   // never changes at runtime
    server.send(200, "application/json", body);
}

void WebDashboard::handleNotFound() {
    requests++;
    server.send(404, "application/json", "{\"type\":\"error\",\"error\":\"not_found\"}");
}

void WebDashboard::update() {
    // Only listen once there is an IP, and drop the listener if the link goes
    // away, so the socket is never left half-bound across a reconnect.
    if (!wifi->connected()) {
        if (started) {
            server.stop();
            started = false;
            LOG_INFO("NETWORK", "web dashboard stopped (wifi lost)");
        }
        return;
    }

    if (!started) {
        server.begin();
        started = true;
        LOG_INFO("NETWORK", String("dashboard at http://") + wifi->ip() + "/  and  http://" +
                            Config::MDNS_HOSTNAME + ".local/");
    }

    // Returns immediately when no request is pending. This is the only place
    // the dashboard touches the robot loop.
    server.handleClient();
}
