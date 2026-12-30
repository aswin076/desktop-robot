#ifndef PROTOCOL_MANAGER_H
#define PROTOCOL_MANAGER_H

#include <Arduino.h>
#include <ArduinoJson.h>

#include "../robot/RobotRuntime.h"

class WiFiManager;

// Newline-delimited JSON, protocol version 1.
//
// Every command either does something and acks, or refuses with an explicit
// error. There are no handlers that quietly succeed while doing nothing --
// "animation" plays the named animation from the registry, it does not get
// collapsed into an emotion.
//
// Responses are written into a caller-supplied char buffer rather than
// returned as a String, to keep repeated command traffic from fragmenting the
// heap.
class ProtocolManager {
public:
    static constexpr size_t MAX_MESSAGE = 512;

    ProtocolManager(RobotRuntime* runtime, WiFiManager* wifi);

    // Returns true if `out` was filled with a response line (newline included).
    bool handleLine(const char* line, char* out, size_t outLen);

    size_t buildStatus(char* out, size_t outLen);
    size_t buildRobotInfo(char* out, size_t outLen);
    size_t buildEvent(const RobotEvent& ev, char* out, size_t outLen);
    size_t buildImu(char* out, size_t outLen);

private:
    RobotRuntime* runtime;
    WiFiManager*  wifi;

    size_t finish(JsonDocument& doc, char* out, size_t outLen);
    size_t ack(const char* command, char* out, size_t outLen);
    size_t error(const char* code, const char* command, char* out, size_t outLen);
};

#endif // PROTOCOL_MANAGER_H
