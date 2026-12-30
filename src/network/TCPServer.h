#ifndef TCP_SERVER_H
#define TCP_SERVER_H

#include <Arduino.h>
#include <WiFi.h>

#include "ProtocolManager.h"
#include "WiFiManager.h"

// Newline-delimited JSON over TCP, one PC client at a time.
//
// Everything here is incremental and non-blocking: only bytes already in the
// socket buffer are consumed each pass, so a client that sends half a message
// and stalls costs the robot nothing. The robot never waits on the network.
class TcpServer {
public:
    TcpServer(RobotRuntime* runtime, WiFiManager* wifi);

    void init();
    void update();

    bool clientConnected() const { return hasClient; }
    uint32_t connectionCount() const { return connections; }
    String clientAddress() const;

    // Pushes a robot-generated event to the PC. Safe to call with no client.
    void broadcastEvent(const RobotEvent& ev);

private:
    WiFiServer      server;
    WiFiClient      client;
    ProtocolManager protocol;
    RobotRuntime*   runtime;
    WiFiManager*    wifi;

    bool     hasClient;
    bool     started;
    uint32_t connections;
    uint32_t lastActivityMs;

    // Incremental line assembly. Fixed buffer: a hostile or buggy client must
    // not be able to grow the robot's heap.
    char     line[ProtocolManager::MAX_MESSAGE];
    uint16_t lineLen;
    bool     discardingOversize;

    void acceptClient();
    void dropClient(const char* why);
    void pump();
    void handleCompleteLine();
    void sendRaw(const char* data, size_t len);
};

#endif // TCP_SERVER_H
