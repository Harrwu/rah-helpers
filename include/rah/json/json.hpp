// rah::json - owning JSON value with deterministic, Python-compatible canonical serialization.
// Extracted from rAh rAh_1 (ana::opportunity::Json). dump() output is byte-identical to the
// original, so digests computed with either version match.
//
// dump() == Python json.dumps(x, sort_keys=True, separators=(",", ":"), ensure_ascii=True).
#pragma once
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace rah::json {

// Thrown for every parse, type and serialization error; what() is a stable code such as "INVALID_JSON".
struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};

// Value ownership: no shared mutable JSON trees across worker threads.
class Json {
  public:
    using Array = std::vector<Json>;
    using Object = std::map<std::string, Json>;
    using Value = std::variant<std::nullptr_t, bool, std::int64_t, double, std::string, Array, Object>;
    Value value = nullptr;

    Json() = default;
    Json(std::nullptr_t) : value(nullptr) {}
    Json(bool x) : value(x) {}
    Json(int x) : value(std::int64_t(x)) {}
    Json(long x) : value(std::int64_t(x)) {}
    Json(long long x) : value(std::int64_t(x)) {}
    Json(unsigned x) : value(std::int64_t(x)) {}
    Json(unsigned long x) : value(checked(x)) {}       // also std::size_t
    Json(unsigned long long x) : value(checked(x)) {}
    Json(float x) : value(double(x)) {}
    Json(double x) : value(x) {}
    Json(const char* x) : value(std::string(x)) {}
    Json(std::string x) : value(std::move(x)) {}
    Json(Array x) : value(std::move(x)) {}
    Json(Object x) : value(std::move(x)) {}

    static Json object(std::initializer_list<std::pair<const std::string, Json>> x = {}) { return Object(x); }
    static Json array(std::initializer_list<Json> x = {}) { return Array(x); }

    // Strict RFC 8259 parser (no comments, trailing commas or NaN; UTF-8 validated; duplicate keys:
    // last wins). Integers outside int64 throw JSON_INT_OVERFLOW instead of being silently clamped.
    static Json parse(const std::string& text, std::size_t max_depth = 512);
    std::string dump() const;

    bool null() const { return std::holds_alternative<std::nullptr_t>(value); }
    bool is_object() const { return std::holds_alternative<Object>(value); }
    bool is_array() const { return std::holds_alternative<Array>(value); }
    bool is_string() const { return std::holds_alternative<std::string>(value); }
    bool is_bool() const { return std::holds_alternative<bool>(value); }
    bool is_int() const { return std::holds_alternative<std::int64_t>(value); }
    bool is_double() const { return std::holds_alternative<double>(value); }
    bool is_number() const { return is_int() || is_double(); }

    std::string str(std::string fallback = "") const { return is_string() ? std::get<std::string>(value) : fallback; }
    double num(double fallback = 0) const;
    std::int64_t integer(std::int64_t fallback = 0) const { return is_int() ? std::get<std::int64_t>(value) : fallback; }
    bool boolean(bool fallback = false) const { return is_bool() ? std::get<bool>(value) : fallback; }
    bool truth() const;  // Python truthiness

    const Object& object_items() const&;
    const Array& array_items() const&;
    Object object_items() && { return is_object() ? std::get<Object>(std::move(value)) : Object{}; }
    Array array_items() && { return is_array() ? std::get<Array>(std::move(value)) : Array{}; }

    Json get(const std::string& key, Json fallback = nullptr) const;
    bool has(const std::string& key) const;
    Json& operator[](const std::string& key);   // turns null into an object
    const Json& at(const std::string& key) const&;  // throws std::out_of_range
    Json at(const std::string& key) &&;
    void push(Json x);                           // turns null into an array
    void erase(const std::string& key);
    std::size_t size() const;
    bool operator==(const Json&) const = default;

  private:
    template <class U> static std::int64_t checked(U x) {
        if (x > static_cast<U>(INT64_MAX)) throw Error("JSON_INT_OVERFLOW");
        return static_cast<std::int64_t>(x);
    }
};

std::string sha256(const std::string& bytes);                 // lowercase hex
inline std::string digest(const Json& j) { return sha256(j.dump()); }
std::string read_file(const std::string& path);
void write_file(const std::string& path, const std::string& bytes);
// Writes to path.tmp, flushes, then renames over path: readers never see a half-written file.
void write_file_atomic(const std::string& path, const std::string& bytes);
inline bool positive(const Json& x) { return x.is_number() && std::isfinite(x.num()) && x.num() > 0; }

}  // namespace rah::json
