#include "ProtocolManager.h"

#include "WiFiManager.h"
#include "../config/RobotConfig.h"
#include "../diagnostics/DiagnosticsManager.h"

ProtocolManager::ProtocolManager(RobotRuntime* r, WiFiManager* w)
    : runtime(r), wifi(w) {}

size_t ProtocolManager::finish(JsonDocument& doc, char* out, size_t outLen) {
    doc["protocol"] = Config::PROTOCOL_VERSION;
    size_t n = serializeJson(doc, out, outLen - 2);
    out[n++] = '\n';
    out[n] = '\0';
    return n;
}

size_t ProtocolManager::ack(const char* command, char* out, size_t outLen) {
    JsonDocument doc;
    doc["type"] = "ack";
    doc["command"] = command;
    doc["status"] = "ok";
    return finish(doc, out, outLen);
}

size_t ProtocolManager::error(const char* code, const char* command,
                              char* out, size_t outLen) {
    JsonDocument doc;
    doc["type"] = "error";
    doc["error"] = code;
    if (command && *command) doc["command"] = command;
    return finish(doc, out, outLen);
}

size_t ProtocolManager::buildRobotInfo(char* out, size_t outLen) {
    JsonDocument doc;
    doc["type"] = "robot_info";
    doc["robot_id"] = Config::ROBOT_ID;
    doc["firmware"] = Config::FIRMWARE_VERSION;
    doc["hostname"] = Config::MDNS_HOSTNAME;
    doc["mac"] = wifi ? wifi->mac() : String("");
    doc["ip"] = wifi ? wifi->ip() : String("0.0.0.0");
    doc["tcp_port"] = Config::TCP_PORT;
    doc["http_port"] = Config::HTTP_PORT;
    doc["animations"] = AnimLib::count();
    doc["emotions"] = (uint8_t)Emotion::_COUNT;
    doc["task_count"] = runtime->taskCount();

    RobotRuntime::Health h = runtime->health();
    JsonObject hw = doc["hardware"].to<JsonObject>();
    hw["display"] = h.display;
    hw["imu"] = h.imu;
    hw["touch"] = h.touch;
    hw["buzzer"] = h.buzzer;
    hw["imu_chip"] = runtime->imu()->chipName();
    return finish(doc, out, outLen);
}

size_t ProtocolManager::buildStatus(char* out, size_t outLen) {
    JsonDocument doc;
    doc["type"] = "status";
    doc["robot_id"] = Config::ROBOT_ID;
    doc["state"] = runtime->stateNameStr();
    doc["emotion"] = Emotions::name(runtime->animation()->getEmotion());
    doc["animation"] = runtime->animation()->currentName();
    doc["asleep"] = runtime->isAsleep();
    doc["task"] = runtime->taskIndex();
    doc["brightness"] = runtime->brightness();
    doc["wifi"] = wifi && wifi->connected();
    doc["ip"] = wifi ? wifi->ip() : String("0.0.0.0");
    doc["rssi"] = wifi ? wifi->rssi() : 0;
    doc["uptime"] = millis() / 1000;
    doc["free_heap"] = ESP.getFreeHeap();
    doc["min_free_heap"] = ESP.getMinFreeHeap();
    doc["fps"] = (int)(runtime->animation()->getFps() + 0.5f);
    doc["firmware"] = Config::FIRMWARE_VERSION;
    return finish(doc, out, outLen);
}

size_t ProtocolManager::buildImu(char* out, size_t outLen) {
    JsonDocument doc;
    doc["type"] = "imu";
    IMUManager::Reading r = runtime->imu()->reading();
    doc["available"] = runtime->imu()->ok();
    doc["chip"] = runtime->imu()->chipName();
    JsonObject a = doc["accel"].to<JsonObject>();
    a["x"] = roundf(r.ax * 100) / 100.0f;
    a["y"] = roundf(r.ay * 100) / 100.0f;
    a["z"] = roundf(r.az * 100) / 100.0f;
    doc["linear"] = roundf(r.linearMag * 100) / 100.0f;
    doc["total"] = roundf(r.totalMag * 100) / 100.0f;
    doc["tilt"] = runtime->imu()->tiltName();
    return finish(doc, out, outLen);
}

size_t ProtocolManager::buildEvent(const RobotEvent& ev, char* out, size_t outLen) {
    JsonDocument doc;
    doc["type"] = "event";
    doc["event"] = eventName(ev.type);
    doc["state"] = runtime->stateNameStr();
    if (ev.floatPayload != 0.0f) doc["value"] = roundf(ev.floatPayload * 100) / 100.0f;
    if (ev.intPayload != 0) doc["duration_ms"] = ev.intPayload;
    doc["uptime"] = millis() / 1000;
    return finish(doc, out, outLen);
}

bool ProtocolManager::handleLine(const char* line, char* out, size_t outLen) {
    JsonDocument doc;
    DeserializationError err = deserializeJson(doc, line);
    if (err) {
        LOG_WARN("NETWORK", String("bad JSON: ") + err.c_str());
        error("invalid_json", nullptr, out, outLen);
        return true;
    }

    // Version gate. A missing field is treated as v1 so simple clients work.
    if (doc["protocol"].is<int>() && doc["protocol"].as<int>() != Config::PROTOCOL_VERSION) {
        error("unsupported_protocol", nullptr, out, outLen);
        return true;
    }

    const char* type = doc["type"] | "";
    const char* cmd = doc["command"] | "";
    const char* value = doc["value"] | "";

    // Events from the PC are folded onto the same dispatch as commands, so
    // {"type":"event","event":"notification"} and
    // {"type":"command","command":"notification"} behave identically.
    if (strcmp(type, "event") == 0) {
        cmd = doc["event"] | "";
    } else if (strcmp(type, "heartbeat") == 0) {
        JsonDocument res;
        res["type"] = "heartbeat_ack";
        finish(res, out, outLen);
        return true;
    } else if (strcmp(type, "command") != 0) {
        error("unsupported_type", type, out, outLen);
        return true;
    }

    if (!*cmd) {
        error("missing_command", nullptr, out, outLen);
        return true;
    }

    // ---- handshake / query ------------------------------------------------
    if (strcmp(cmd, "hello") == 0)          { buildRobotInfo(out, outLen); return true; }
    if (strcmp(cmd, "get_robot_info") == 0) { buildRobotInfo(out, outLen); return true; }
    if (strcmp(cmd, "get_status") == 0)     { buildStatus(out, outLen); return true; }
    if (strcmp(cmd, "get_imu") == 0)        { buildImu(out, outLen); return true; }
    if (strcmp(cmd, "ping") == 0)           { return ack("ping", out, outLen) > 0; }

    // ---- expression -------------------------------------------------------
    if (strcmp(cmd, "face") == 0) {
        if (!runtime->requestEmotion(value)) {
            error("unknown_emotion", cmd, out, outLen);
            return true;
        }
        return ack(cmd, out, outLen) > 0;
    }

    if (strcmp(cmd, "animation") == 0) {
        // Plays the animation actually named, from the registry.
        if (!runtime->requestAnimation(value)) {
            error("unknown_animation", cmd, out, outLen);
            return true;
        }
        return ack(cmd, out, outLen) > 0;
    }

    if (strcmp(cmd, "sound") == 0) {
        if (!runtime->requestSound(value)) {
            error("unknown_sound", cmd, out, outLen);
            return true;
        }
        return ack(cmd, out, outLen) > 0;
    }

    // ---- power ------------------------------------------------------------
    if (strcmp(cmd, "sleep") == 0) { runtime->requestSleep(); return ack(cmd, out, outLen) > 0; }
    if (strcmp(cmd, "wake") == 0)  { runtime->requestWake();  return ack(cmd, out, outLen) > 0; }

    // ---- display ----------------------------------------------------------
    if (strcmp(cmd, "set_brightness") == 0) {
        if (!doc["value"].is<int>()) {
            error("invalid_value", cmd, out, outLen);
            return true;
        }
        int v = doc["value"].as<int>();
        if (v < 0 || v > 255) {
            error("value_out_of_range", cmd, out, outLen);
            return true;
        }
        runtime->setBrightness((uint8_t)v);
        return ack(cmd, out, outLen) > 0;
    }

    // ---- behaviour --------------------------------------------------------
    if (strcmp(cmd, "notification") == 0) { runtime->requestNotification(); return ack(cmd, out, outLen) > 0; }
    if (strcmp(cmd, "next_task") == 0)    { runtime->requestNextTask();     return ack(cmd, out, outLen) > 0; }
    if (strcmp(cmd, "task_action") == 0)  { runtime->requestTaskAction();   return ack(cmd, out, outLen) > 0; }

    error("unsupported_command", cmd, out, outLen);
    return true;
}
