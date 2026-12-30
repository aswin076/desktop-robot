#include "TCPServer.h"

#include <string.h>

#include "../config/RobotConfig.h"
#include "../diagnostics/DiagnosticsManager.h"

TcpServer::TcpServer(RobotRuntime* r, WiFiManager* w)
    : server(Config::TCP_PORT), protocol(r, w), runtime(r), wifi(w),
      hasClient(false), started(false), connections(0), lastActivityMs(0),
      lineLen(0), discardingOversize(false) {
    line[0] = '\0';
}

void TcpServer::init() {
    // Deliberately not started here: begin() only makes sense once there is an
    // IP. update() starts it when the link comes up.
    LOG_INFO("NETWORK", String("TCP server will listen on port ") + Config::TCP_PORT);
}

String TcpServer::clientAddress() const {
    if (!hasClient) return String("none");
    return const_cast<WiFiClient&>(client).remoteIP().toString();
}

void TcpServer::sendRaw(const char* data, size_t len) {
    if (!hasClient || !client.connected()) return;
    client.write((const uint8_t*)data, len);
}

void TcpServer::acceptClient() {
    WiFiClient incoming = server.available();
    if (!incoming) return;

    if (hasClient && client.connected()) {
        // One PC at a time. Say why rather than dropping the socket silently.
        const char* busy =
            "{\"protocol\":1,\"type\":\"error\",\"error\":\"server_busy\"}\n";
        incoming.write((const uint8_t*)busy, strlen(busy));
        incoming.stop();
        LOG_WARN("NETWORK", "rejected second client (already connected)");
        return;
    }

    client = incoming;
    client.setNoDelay(true);      // small control messages should not be Nagle-delayed
    hasClient = true;
    connections++;
    lastActivityMs = millis();
    lineLen = 0;
    discardingOversize = false;

    LOG_INFO("NETWORK", String("client connected from ") + client.remoteIP().toString());

    // Greet with identity so a client needs no configuration to know what it
    // just reached.
    char out[ProtocolManager::MAX_MESSAGE];
    size_t n = protocol.buildRobotInfo(out, sizeof(out));
    sendRaw(out, n);

    runtime->eventSystem()->push(EventType::NET_CLIENT_CONNECTED,
                                 EventPriority::PRIO_MEDIUM);
}

void TcpServer::dropClient(const char* why) {
    if (!hasClient) return;
    LOG_INFO("NETWORK", String("client disconnected (") + why + ")");
    client.stop();
    hasClient = false;
    lineLen = 0;
    discardingOversize = false;
    runtime->eventSystem()->push(EventType::NET_CLIENT_DISCONNECTED,
                                 EventPriority::PRIO_MEDIUM);
}

void TcpServer::handleCompleteLine() {
    line[lineLen] = '\0';

    // Ignore blank keep-alive lines rather than answering them with an error.
    if (lineLen == 0) return;

    char out[ProtocolManager::MAX_MESSAGE];
    if (protocol.handleLine(line, out, sizeof(out))) {
        sendRaw(out, strlen(out));
    }
}

void TcpServer::pump() {
    // Only drain what has already arrived; never wait for more.
    int avail = client.available();
    while (avail-- > 0) {
        int c = client.read();
        if (c < 0) break;
        lastActivityMs = millis();

        if (c == '\r') continue;

        if (c == '\n') {
            if (discardingOversize) {
                // Resynchronise: the rest of that oversize line is gone, but
                // the connection stays usable.
                discardingOversize = false;
                lineLen = 0;
                const char* err =
                    "{\"protocol\":1,\"type\":\"error\",\"error\":\"message_too_long\"}\n";
                sendRaw(err, strlen(err));
                continue;
            }
            handleCompleteLine();
            lineLen = 0;
            continue;
        }

        if (discardingOversize) continue;

        if (lineLen >= sizeof(line) - 1) {
            LOG_WARN("NETWORK", "oversize message; discarding until newline");
            discardingOversize = true;
            lineLen = 0;
            continue;
        }

        line[lineLen++] = (char)c;
    }
}

void TcpServer::update() {
    if (!wifi->connected()) {
        if (started) {
            // No point listening without an IP; tear down and rebuild on
            // reconnect so the listening socket is never left half-bound.
            dropClient("wifi lost");
            server.end();
            started = false;
        }
        return;
    }

    if (!started) {
        server.begin();
        server.setNoDelay(true);
        started = true;
        LOG_INFO("NETWORK", String("TCP listening on ") + wifi->ip() + ":" + Config::TCP_PORT);
    }

    acceptClient();

    if (!hasClient) return;

    if (!client.connected()) {
        dropClient("closed by peer");
        return;
    }

    pump();

    if (millis() - lastActivityMs > Config::TCP_IDLE_TIMEOUT_MS) {
        dropClient("idle timeout");
    }
}

void TcpServer::broadcastEvent(const RobotEvent& ev) {
    if (!hasClient || !client.connected()) return;

    // Client connect/disconnect are how this channel reports itself; echoing
    // them back down the same channel is noise.
    if (ev.type == EventType::NET_CLIENT_CONNECTED ||
        ev.type == EventType::NET_CLIENT_DISCONNECTED) return;

    char out[ProtocolManager::MAX_MESSAGE];
    size_t n = protocol.buildEvent(ev, out, sizeof(out));
    sendRaw(out, n);
}
