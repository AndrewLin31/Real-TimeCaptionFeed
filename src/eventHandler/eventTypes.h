#ifndef EVENTTYPES_H
#define EVENTTYPES_H

#include <string>

// Types of events.
enum eventType {
    NULLTYPE,
    PARTIAL,
    FINAL
};

// Holds data for a single event/ JSON object
struct event {
    std::string utterance_id;
    int seq;
    eventType type;
    std::string text;
};

#endif // EVENTTYPES_H
