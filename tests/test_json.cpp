#include "rah/json/json.hpp"
#include <cstdio>
#include <cstdlib>
using rah::json::Json;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
static std::string err(const std::string& s) {
    try { Json::parse(s); } catch (const rah::json::Error& e) { return e.what(); }
    return "";
}
int main() {
    Json j = Json::parse("{\"b\":[1,2.5,true,null],\"a\":\"h\\u00e9\\ud83d\\ude00\",\"n\":-0.0001,\"big\":1e16,\"x\":1,\"x\":2}");
    CHECK(j.dump() == "{\"a\":\"h\\u00e9\\ud83d\\ude00\",\"b\":[1,2.5,true,null],\"big\":1e+16,\"n\":-0.0001,\"x\":2}");
    CHECK(Json::parse(j.dump()) == j);
    CHECK(Json(100.0).dump() == "100.0");
    CHECK(Json(0.1).dump() == "0.1");
    CHECK(Json(1e-5).dump() == "1e-05");
    CHECK(Json(123456789012345678.0).dump() == "1.2345678901234568e+17");
    CHECK(err("[1,]") == "INVALID_JSON");
    CHECK(err("{} x") == "INVALID_JSON_TRAILING");
    CHECK(err("99999999999999999999") == "JSON_INT_OVERFLOW");
    CHECK(err("1e999") == "NONFINITE_JSON");
    CHECK(err("\"\xC0\xAF\"") == "INVALID_UTF8");
    CHECK(err("NaN") == "INVALID_JSON");
    CHECK(err("01") == "INVALID_JSON_TRAILING");
    CHECK(err(std::string(600, '[') + std::string(600, ']')) == "JSON_TOO_DEEP");
    CHECK(Json::parse("[[[1]]]", 3).size() == 1);
    CHECK(j.at("x").integer() == 2);
    bool threw = false;
    try { j.at("missing"); } catch (const std::out_of_range&) { threw = true; }
    CHECK(threw);
    CHECK(rah::json::sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Json::parse("[]").truth() == false && Json::parse("\"a\"").truth());
    Json k; k["q"].push(1); CHECK(k.dump() == R"({"q":[1]})");
    if (fails == 0) std::puts("all json tests passed");
    return fails ? EXIT_FAILURE : EXIT_SUCCESS;
}
