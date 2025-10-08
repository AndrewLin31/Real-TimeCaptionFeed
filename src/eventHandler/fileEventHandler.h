#ifndef FILEEVENTHANDLER_H
#define FILEEVENTHANDLER_H

#include <string>
#include <vector>
#include <unordered_map>
#include "eventTypes.h"

class FileEventHandler{
public:
    FileEventHandler() = default;

    // Read events from a file
    void readEventsFromFile(const std::string &path);
    // Write events to a file
    void writeEventsToFile(const std::string &path);
    
    // Reset all internal state (clear events and maps)
    void reset();

private:
    std::vector<event> rawEvents;
    std::vector<event> cleanEvents;
    std::unordered_map<std::string, event> eventIdMap;

    // Remove duplicates, out-of-order, and invalid events from rawEvents
    void processEvents();

    std::vector<event> getRawEvents() const { return rawEvents; }
    void addRawEvent(const event &ev) { rawEvents.push_back(ev); }
     
    std::vector<event> getCleanEvents() const { return cleanEvents; }
    void addCleanEvent(const event &ev) { cleanEvents.push_back(ev); }
};

#endif // FILEEVENTHANDLER_H
