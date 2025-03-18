#include "spanwright/json.hpp"

#include <cmath>

#include <catch2/catch_test_macros.hpp>

#include "spanwright/error.hpp"

using sw::json::Value;

TEST_CASE("an object keeps its keys in order") {
    Value v = Value::object();
    v.put("line", "Kettle Creek").put("ruling", 313.44).put("spans", 5).put("final", false);
    CHECK(v.str() ==
          "{\n  \"line\": \"Kettle Creek\",\n  \"ruling\": 313.44,\n  \"spans\": 5,\n"
          "  \"final\": false\n}\n");
    v.put("ruling", 300.0);
    CHECK(v.str().find("\"line\": \"Kettle Creek\",\n  \"ruling\": 300.0") != std::string::npos);
}

TEST_CASE("arrays and nesting") {
    Value sags = Value::array();
    sags.add(0.0).add(0.287).add(1.009);
    Value v = Value::object();
    v.put("sags", sags).put("empty", Value::array()).put("none", Value::object());
    CHECK(v.str() ==
          "{\n  \"sags\": [\n    0.0,\n    0.287,\n    1.009\n  ],\n  \"empty\": [],\n"
          "  \"none\": {}\n}\n");
}

TEST_CASE("what JSON cannot hold") {
    Value v = Value::array();
    v.add(std::nan("")).add(INFINITY).add(1e300);
    CHECK(v.str() == "[\n  null,\n  null,\n  1e+300\n]\n");
    CHECK(sw::json::quote("a \"b\"\n\\\x01") == "\"a \\\"b\\\"\\n\\\\\\u0001\"");
    CHECK_THROWS_AS(Value::array().put("k", 1), sw::InputError);
    CHECK_THROWS_AS(Value::object().add(1), sw::InputError);
}

TEST_CASE("a count is written as a count, a whole double with its point") {
    auto v = sw::json::Value::array();
    v.add(19).add(19.0).add(-3).add(0).add(27999.99999999).add(-1234567890.4);
    CHECK(v.str() == "[\n  19,\n  19.0,\n  -3,\n  0,\n  28000.0,\n  -1234567890.0\n]\n");
}

TEST_CASE("text is escaped as JSON wants") {
    auto v = sw::json::Value::array();
    v.add("tab\there")
        .add("two\nlines")
        .add("back\rup")
        .add("say \"so\" \\ there")
        .add(std::string("bell\x07"));
    CHECK(v.str() ==
          "[\n  \"tab\\there\",\n  \"two\\nlines\",\n  \"back\\rup\",\n"
          "  \"say \\\"so\\\" \\\\ there\",\n  \"bell\\u0007\"\n]\n");
}
