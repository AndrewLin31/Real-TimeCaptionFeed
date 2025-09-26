#include <iostream>
#include <string>
#include <algorithm>

enum class LogLevel { ERROR = 0, WARN = 1, INFO = 2, DEBUG = 3 };

// Inline used to prevent multiple definition warnings
inline LogLevel g_log_level = LogLevel::INFO;

inline LogLevel parseLogLevel(const std::string &s) {
    std::string lower = s;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
    if (lower == "error") return LogLevel::ERROR;
    if (lower == "warn" || lower == "warning") return LogLevel::WARN;
    if (lower == "info") return LogLevel::INFO;
    if (lower == "debug") return LogLevel::DEBUG;
    // default on unknown
    return LogLevel::INFO;
}

inline bool shouldLog(LogLevel want) {
    return static_cast<int>(want) <= static_cast<int>(g_log_level);
}

inline void logMsg(LogLevel lvl, const std::string &msg) {
    if (!shouldLog(lvl)) return;
    const char *tag = (lvl == LogLevel::ERROR) ? "Error: " :
                      (lvl == LogLevel::WARN)  ? "Warn:  " :
                      (lvl == LogLevel::INFO)  ? "Info:  " : "Debug: ";
    std::cerr << tag << msg << std::endl;
}
