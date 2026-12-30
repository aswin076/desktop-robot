// ===========================================================================
// STAGE 5 VERIFICATION BUILD -- state machine, priorities, sleep/wake.
//
//   pio run -e statetest -t upload -t monitor
//
// The full RobotRuntime with real hardware, but network events simulated over
// serial (Wi-Fi/TCP is Stage 6). Built with -D FAST_TIMEOUTS so the sleep path
// takes seconds instead of minutes:
//
//   drowsy after 18 s idle, sleep after 30 s idle, panel off 15 s into sleep.
//
// Serial commands:
//   sleep         simulate {"command":"sleep"} from the PC
//   wake          simulate {"command":"wake"}
//   notify        simulate a notification event
//   next | action simulate the task commands
//   face <name>   set an emotion
//   anim <name>   play a named animation
//   bright <0-255>
//   error         force the error path
//   state         print current state and health
// ===========================================================================

#include <Arduino.h>

#include "../../src/config/RobotConfig.h"
#include "../../src/diagnostics/DiagnosticsManager.h"
#include "../../src/robot/RobotRuntime.h"

static RobotRuntime gRobot;
static String   gLine;
static uint32_t gLastReport = 0;
static RobotState gLastState = RobotState::BOOT;

static void printState() {
    RobotRuntime::Health h = gRobot.health();
    Serial.printf("state=%s prev=%s emotion=%s anim=%s task=%u/%u bright=%u\n",
                  gRobot.stateNameStr(), stateName(gRobot.previous()),
                  Emotions::name(gRobot.animation()->getEmotion()),
                  gRobot.animation()->currentName(),
                  gRobot.taskIndex(), gRobot.taskCount(), gRobot.brightness());
    Serial.printf("health: display=%d imu=%d touch=%d buzzer=%d  heap=%lu fps=%.1f\n",
                  h.display, h.imu, h.touch, h.buzzer,
                  (unsigned long)ESP.getFreeHeap(), gRobot.animation()->getFps());
}

static void handleLine(String s) {
    s.trim();
    if (!s.length()) return;

    String arg;
    int sp = s.indexOf(' ');
    if (sp > 0) { arg = s.substring(sp + 1); arg.trim(); s = s.substring(0, sp); }

    if      (s.equalsIgnoreCase("sleep"))  gRobot.requestSleep();
    else if (s.equalsIgnoreCase("wake"))   gRobot.requestWake();
    else if (s.equalsIgnoreCase("notify")) gRobot.requestNotification();
    else if (s.equalsIgnoreCase("next"))   gRobot.requestNextTask();
    else if (s.equalsIgnoreCase("action")) gRobot.requestTaskAction();
    else if (s.equalsIgnoreCase("error"))  gRobot.reportError("manual test");
    else if (s.equalsIgnoreCase("state"))  printState();
    else if (s.equalsIgnoreCase("bright")) gRobot.setBrightness((uint8_t)arg.toInt());
    else if (s.equalsIgnoreCase("face")) {
        Serial.printf(gRobot.requestEmotion(arg.c_str()) ? "ok\n" : "unknown emotion\n");
    } else if (s.equalsIgnoreCase("anim")) {
        Serial.printf(gRobot.requestAnimation(arg.c_str()) ? "ok\n" : "unknown animation\n");
    } else {
        Serial.println(F("sleep|wake|notify|next|action|face X|anim X|bright N|error|state"));
    }
}

void setup() {
    DiagnosticsManager::init();
    Serial.println();
    Serial.println(F("=== STAGE 5: STATE MACHINE ==="));
    Serial.println(F("FAST_TIMEOUTS: drowsy 18s, sleep 30s, panel off +15s"));
    Serial.println(F("hands off the touch pads during calibration..."));

    randomSeed(esp_random());
    gRobot.init();

    Serial.println(F("Ready. Commands: sleep|wake|notify|next|action|face X|anim X|state"));
}

void loop() {
    while (Serial.available()) {
        char c = (char)Serial.read();
        if (c == '\n') { handleLine(gLine); gLine = ""; }
        else if (c != '\r' && gLine.length() < 48) gLine += c;
    }

    gRobot.update();

    // Announce transitions so the sequencing is visible without guessing.
    if (gRobot.state() != gLastState) {
        gLastState = gRobot.state();
        Serial.printf("  >> %s  (rest target implied by prev=%s)\n",
                      stateName(gLastState), stateName(gRobot.previous()));
    }

    uint32_t now = millis();
    if (now - gLastReport >= 10000) {
        gLastReport = now;
        printState();
    }
}
