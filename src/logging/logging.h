#ifndef LOGGING_H
#define LOGGING_H

#include <iostream>
#include <string>
#include <algorithm>

enum class LogLevel { LOG_ERROR = 0, LOG_WARN = 1, LOG_INFO = 2, LOG_DEBUG = 3 };

// Inline used to prevent multiple definition warnings
inline LogLevel g_log_level = LogLevel::LOG_INFO;

inline LogLevel parseLogLevel(const std::string &s) {
    std::string lower = s;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower == "error") return LogLevel::LOG_ERROR;
    if (lower == "warn" || lower == "warning") return LogLevel::LOG_WARN;
    if (lower == "info") return LogLevel::LOG_INFO;
    if (lower == "debug") return LogLevel::LOG_DEBUG;
    // default on unknown
    return LogLevel::LOG_INFO;
}

inline bool shouldLog(LogLevel want) {
    return static_cast<int>(want) <= static_cast<int>(g_log_level);
}

inline void logMsg(const char* module, LogLevel lvl, const std::string &msg) {
    if (!shouldLog(lvl)) return;
    const char *tag = (lvl == LogLevel::LOG_ERROR) ? "Error: " :
                      (lvl == LogLevel::LOG_WARN)  ? "Warn:  " :
                      (lvl == LogLevel::LOG_INFO)  ? "Info:  " : "Debug: ";
    std::cerr << "[" << module << "] " << tag << msg << std::endl;
}

#endif // LOGGING_H
