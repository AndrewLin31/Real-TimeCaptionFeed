#include <iostream>
#include <fstream>
#include <unordered_map>
#include <algorithm>
#include <cctype>
#include <ctime>
#include "streamEventHandler.h"
#include "eventHelpers.h"
#include "../logging/logging.h"

#define MODULE "STREAM_EVENT_HANDLER"

std::string StreamEventHandler::processJsonLine(const std::string &jsonLine) {
    try {
        nlohmann::json j = nlohmann::json::parse(jsonLine);
        event ev = createEvent(j);
        
        auto lastEv = eventIdMap.find(ev.utterance_id);

        // Validate the event first
        if (!isValidEvent(ev)) {
            return "";
        }

        // Check if utterance is final-locked
        if (lastEv != eventIdMap.end() && lastEv->second.first.type == FINAL) {
            // Check if enough time has passed since the FINAL event (1 minute = 60 seconds)
            time_t currentTime = std::time(nullptr);
            time_t timeSinceFinal = currentTime - lastEv->second.second;
            
            if (timeSinceFinal < EVENT_TIMEOUT) {
                return "";  // Still within the event timeout period
            }
            // If 1 minute has passed, allow new events for this utterance.
        }

        // Check sequence ordering
        if (lastEv != eventIdMap.end() && ev.seq <= lastEv->second.first.seq) {
            return "";  // Ignore out-of-order or duplicate sequences
        }

        // Accept the event
        std::string outputLine = createOutputLine(ev);
        logMsg(MODULE, LogLevel::LOG_DEBUG, std::string("EMIT: ") + outputLine);
        
        // Store the event with current timestamp
        time_t currentTime = std::time(nullptr);
        eventIdMap[ev.utterance_id] = std::make_pair(ev, currentTime);
        
        return outputLine;

    } catch (const std::exception &ex) {
        logMsg(MODULE, LogLevel::LOG_ERROR, std::string("Failed to parse line as JSON: ") + jsonLine);
    }

    return "";
}

void StreamEventHandler::reset() {
    eventIdMap.clear();
}
