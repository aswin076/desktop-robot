// ===========================================================================
// Desktop Companion Robot -- XIAO ESP32-S3
//
// Boot order matters and is deliberate:
//   1. silence GPIO43   (it is U0TXD and idles HIGH into the buzzer)
//   2. serial
//   3. display + face   (so a boot face appears before the slow parts)
//   4. buzzer, touch, IMU
//   5. Wi-Fi, mDNS, TCP, web dashboard (non-blocking; failure not fatal)
//   6. startup animation, then IDLE
//
// The loop never blocks. Networking, sensors and rendering are all polled, so
// a missing access point or a stalled PC client cannot stop the robot from
// being a robot.
// ===========================================================================

#include <Arduino.h>

#include "audio/BuzzerManager.h"
#include "config/RobotConfig.h"
#include "diagnostics/DiagnosticsManager.h"
#include "diagnostics/HardwareTest.h"
#include "network/TCPServer.h"
#include "network/WebDashboard.h"
#include "network/WiFiManager.h"
#include "robot/RobotRuntime.h"

static RobotRuntime robot;
static WiFiManager  wifi;
static TcpServer    tcp(&robot, &wifi);
static WebDashboard dash(&robot, &wifi, &tcp);

static uint32_t lastMemLog = 0;

void setup() {
    // Before anything else: GPIO43 belongs to UART0 out of reset and idles
    // high, which drives the buzzer continuously.
    BuzzerManager::silenceEarly();

    DiagnosticsManager::init();
    LOG_INFO("BOOT", "----------------------------------------");
    LOG_INFO("BOOT", String("Desktop Companion Robot ") + Config::FIRMWARE_VERSION);
    LOG_INFO("BOOT", String("Robot ID: ") + Config::ROBOT_ID);

    randomSeed(esp_random());

    // Diagnostics mode, before the runtime claims any hardware. Entered from
    // config, or by holding BOTH touch pads through reset -- which means it is
    // reachable even if the robot is misbehaving too badly to use normally.
    if (Config::HARDWARE_TEST_MODE || HardwareTest::requestedByTouch()) {
        static HardwareTest diag;
        diag.run();     // does not return; reboot to leave
    }

    // Peripherals. Individual failures are reported and survived.
    robot.init();

    // Network last, and non-blocking: the robot is already usable by now.
    wifi.init();
    tcp.init();
    dash.init();

    wifi.setOnConnected([]() {
        LOG_INFO("BOOT", String("dashboard: http://") + Config::MDNS_HOSTNAME + ".local/");
    });

    // Robot-generated events are forwarded to the PC as they happen. The
    // observer runs inside push(), so it only queues bytes -- never blocks.
    robot.eventSystem()->setObserver([](const RobotEvent& ev) {
        tcp.broadcastEvent(ev);
    });

    LOG_INFO("BOOT", "boot complete");
    LOG_INFO("BOOT", "----------------------------------------");
}

void loop() {
    // Order is not important here; nothing waits on anything else.
    robot.update();
    wifi.update();
    tcp.update();
    // If the dashboard were to fail, everything above it has already run.
    dash.update();

    uint32_t now = millis();
    if (now - lastMemLog >= Config::MEMORY_LOG_INTERVAL_MS) {
        lastMemLog = now;
        LOG_DEBUG("BOOT", String("heap ") + ESP.getFreeHeap() +
                          " (min " + ESP.getMinFreeHeap() + ")" +
                          " wifi=" + wifi.statusName() +
                          " tcp=" + (tcp.clientConnected() ? "client" : "idle") +
                          " state=" + robot.stateNameStr() +
                          " fps=" + String(robot.animation()->getFps(), 0));
    }

    // Keeps the idle task fed so the watchdog stays happy.
    yield();
}
