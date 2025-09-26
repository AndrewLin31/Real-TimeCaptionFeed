#include <nlohmann/json.hpp>
#include <vector>
#include <string>
#include "eventTypes.h"

class EventHandler {
public:
    EventHandler() = default;

    // Read JSON lines from a file and return events
    std::vector<event> readEventsJson(const std::string &path) const;

    // Filter and write events to a text file
    void writeEventsToTxt(const std::string &path, const std::vector<event> &events) const;
    // Write normalized output to an arbitrary stream (useful for stdout or tests)
    void writeEventsToStream(std::ostream &os, const std::vector<event> &events) const;
    // Process a streaming NDJSON input and emit normalized lines immediately to the provided output stream
    // This implements an online policy useful for real-time usage (stdin -> stdout)
    void processStream(std::istream &in, std::ostream &out) const;

private:
    static bool isValidEvent(const event &event);
    static void cleanEvents(std::vector<event> &events);
    static event createEvent(const nlohmann::json &j);
};
