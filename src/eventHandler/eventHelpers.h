#ifndef EVENTHELPERS_H
#define EVENTHELPERS_H

#include <nlohmann/json.hpp>
#include <string>
#include "eventTypes.h"

// JSON object to event struct
// Input: nlohmann::json object
// Output: event struct
event createEvent(const nlohmann::json &j);

// Event struct to output line
// Input: event struct
// Output: formatted string
std::string createOutputLine(const event &event);

// Utility functions
// Validate event fields
bool isValidEvent(const event &event);

#endif // EVENTHELPERS_H
