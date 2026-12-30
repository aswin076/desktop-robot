#ifndef WEB_DASHBOARD_H
#define WEB_DASHBOARD_H

#include <Arduino.h>
#include <WebServer.h>

#include "ProtocolManager.h"

class WiFiManager;
class TcpServer;

// Local-network development dashboard on http://desktop-robot.local/
//
// Two rules from the spec shape this class:
//   * the robot must work perfectly with the dashboard dead, so nothing here
//     is on the behaviour path -- it only reads state and injects commands;
//   * it must not block the robot loop, so handleClient() is polled and every
//     handler returns immediately.
//
// Dashboard buttons are translated into ordinary protocol JSON and pushed
// through ProtocolManager, exactly as if a PC client had sent them. There is no
// second command implementation to drift out of sync.
class WebDashboard {
public:
    WebDashboard(RobotRuntime* runtime, WiFiManager* wifi, TcpServer* tcp);

    void init();
    void update();

    bool running() const { return started; }
    uint32_t requestCount() const { return requests; }

private:
    WebServer       server;
    ProtocolManager protocol;
    RobotRuntime*   runtime;
    WiFiManager*    wifi;
    TcpServer*      tcp;

    bool     started;
    uint32_t requests;

    void routes();
    void handleRoot();
    void handleStatus();
    void handleCommand();
    void handleCatalog();
    void handleNotFound();

    size_t buildStatusJson(char* out, size_t outLen);
};

#endif // WEB_DASHBOARD_H
