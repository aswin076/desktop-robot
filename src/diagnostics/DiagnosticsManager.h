#ifndef DIAGNOSTICS_MANAGER_H
#define DIAGNOSTICS_MANAGER_H

#include <Arduino.h>
#include "../config/RobotConfig.h"

class DiagnosticsManager {
public:
    static void init() {
        Serial.begin(115200);
        // Wait a little bit for serial to connect (optional, don't block too long)
        delay(100); 
        log(Config::LogLevel::INFO, "BOOT", "Diagnostics initialized");
    }

    static void log(Config::LogLevel level, const char* tag, const char* message) {
        if (level < Config::CURRENT_LOG_LEVEL) return;
        
        const char* levelStr = "";
        switch (level) {
            case Config::LogLevel::TRACE: levelStr = "TRACE"; break;
            case Config::LogLevel::DEBUG: levelStr = "DEBUG"; break;
            case Config::LogLevel::INFO:  levelStr = "INFO"; break;
            case Config::LogLevel::WARN:  levelStr = "WARN"; break;
            case Config::LogLevel::ERROR: levelStr = "ERROR"; break;
            case Config::LogLevel::NONE:  return;
        }

        Serial.printf("[%s][%s] %s\n", levelStr, tag, message);
    }

    static void log(Config::LogLevel level, const char* tag, const String& message) {
        log(level, tag, message.c_str());
    }

    static void printMemoryStats() {
        if (Config::CURRENT_LOG_LEVEL <= Config::LogLevel::DEBUG) {
            Serial.printf("[DEBUG][MEM] Free heap: %u, Min free heap: %u\n", ESP.getFreeHeap(), ESP.getMinFreeHeap());
        }
    }
};

// Helper macros for easy logging
#define LOG_TRACE(tag, msg) DiagnosticsManager::log(Config::LogLevel::TRACE, tag, msg)
#define LOG_DEBUG(tag, msg) DiagnosticsManager::log(Config::LogLevel::DEBUG, tag, msg)
#define LOG_INFO(tag,  msg) DiagnosticsManager::log(Config::LogLevel::INFO, tag, msg)
#define LOG_WARN(tag,  msg) DiagnosticsManager::log(Config::LogLevel::WARN, tag, msg)
#define LOG_ERROR(tag, msg) DiagnosticsManager::log(Config::LogLevel::ERROR, tag, msg)

#endif // DIAGNOSTICS_MANAGER_H
