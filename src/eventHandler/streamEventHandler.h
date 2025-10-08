#ifndef STREAMEVENTHANDLER_H
#define STREAMEVENTHANDLER_H

#include <nlohmann/json.hpp>
#include <vector>
#include <string>
#include <utility>
#include <ctime>
#include "eventTypes.h"

#define EVENT_TIMEOUT 60  // Timeout in seconds after FINAL event

class StreamEventHandler {
public:
    StreamEventHandler() = default;
    std::string processJsonLine(const std::string &jsonLine);
    
    // Reset all internal state (clear event map)
    void reset();

private:
    // Map from utterance_id to (last event, timestamp)
    std::unordered_map<std::string, std::pair<event, time_t>> eventIdMap;
};

#endif // STREAMEVENTHANDLER_H
