#include "catch.hpp"
#include "eventHandler/streamEventHandler.h"
#include <sstream>

TEST_CASE("processJsonLine emits updates immediately and respects final-lock and seq policy", "[stream]") {
    StreamEventHandler h;
    std::stringstream out;

    // Process each line individually and collect outputs
    std::string result1 = h.processJsonLine("{\"utterance_id\":\"u1\",\"seq\":1,\"type\":\"partial\",\"text\":\"p1\"}");
    std::string result2 = h.processJsonLine("{\"utterance_id\":\"u1\",\"seq\":3,\"type\":\"partial\",\"text\":\"p3\"}");
    std::string result3 = h.processJsonLine("{\"utterance_id\":\"u1\",\"seq\":2,\"type\":\"partial\",\"text\":\"p2_late\"}");
    std::string result4 = h.processJsonLine("{\"utterance_id\":\"u1\",\"seq\":4,\"type\":\"final\",\"text\":\"final\"}");

    // Expected results: first and third should have output, second should be ignored (out of order), final should have output
    REQUIRE(result1.find("UPDATE u1 p1") != std::string::npos);
    REQUIRE(result2.find("UPDATE u1 p3") != std::string::npos);
    REQUIRE(result3.empty()); // seq 2 late should be ignored
    REQUIRE(result4.find("COMMIT u1 final") != std::string::npos);
}
