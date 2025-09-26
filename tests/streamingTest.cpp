#include "catch.hpp"
#include "eventHandler/eventHandler.h"
#include <sstream>

TEST_CASE("processStream emits updates immediately and respects final-lock and seq policy", "[stream]") {
    EventHandler h;
    std::stringstream in;
    std::stringstream out;

    // seq 1 partial, seq 3 partial (skips seq2), seq 2 late (should be ignored), final
    in << "{\"utterance_id\":\"u1\",\"seq\":1,\"type\":\"partial\",\"text\":\"p1\"}\n";
    in << "{\"utterance_id\":\"u1\",\"seq\":3,\"type\":\"partial\",\"text\":\"p3\"}\n";
    in << "{\"utterance_id\":\"u1\",\"seq\":2,\"type\":\"partial\",\"text\":\"p2_late\"}\n";
    in << "{\"utterance_id\":\"u1\",\"seq\":4,\"type\":\"final\",\"text\":\"final\"}\n";

    h.processStream(in, out);
    std::string outStr = out.str();

    // Expected emitted lines: UPDATE u1 p1, UPDATE u1 p3, COMMIT u1 final
    REQUIRE(outStr.find("UPDATE u1 p1") != std::string::npos);
    REQUIRE(outStr.find("UPDATE u1 p3") != std::string::npos);
    REQUIRE(outStr.find("COMMIT u1 final") != std::string::npos);
    // Ensure late seq 2 didn't appear
    REQUIRE(outStr.find("p2_late") == std::string::npos);
}
