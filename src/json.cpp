// rah::json implementation. Serialization (quote/floating/dump) is copied from rAh_1's
// support/json.cpp so digests stay byte-identical; the parser is self-contained (no json-c).
#include "rah/json/json.hpp"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <openssl/evp.h>
#include <sstream>

namespace rah::json {
namespace {

// ---------------------------------------------------------------- parser
class Parser {
  public:
    Parser(const std::string& s, std::size_t max_depth) : s_(s), max_depth_(max_depth) {}

    Json run() {
        ws();
        Json r = value(0);
        ws();
        if (i_ != s_.size()) throw Error("INVALID_JSON_TRAILING");
        return r;
    }

  private:
    const std::string& s_;
    std::size_t i_ = 0;
    std::size_t max_depth_;

    [[noreturn]] static void fail() { throw Error("INVALID_JSON"); }
    bool eof() const { return i_ >= s_.size(); }
    char peek() const { return eof() ? '\0' : s_[i_]; }
    void ws() {
        while (!eof() && (s_[i_] == ' ' || s_[i_] == '\t' || s_[i_] == '\n' || s_[i_] == '\r')) ++i_;
    }
    void expect(char c) {
        if (peek() != c) fail();
        ++i_;
    }
    void literal(const char* word) {
        for (; *word; ++word) expect(*word);
    }

    Json value(std::size_t depth) {
        if (depth > max_depth_) throw Error("JSON_TOO_DEEP");
        switch (peek()) {
        case '{': return object(depth);
        case '[': return array(depth);
        case '"': return string();
        case 't': literal("true"); return true;
        case 'f': literal("false"); return false;
        case 'n': literal("null"); return nullptr;
        default:
            if (peek() == '-' || (peek() >= '0' && peek() <= '9')) return number();
            fail();
        }
    }

    Json object(std::size_t depth) {
        expect('{');
        Json::Object out;
        ws();
        if (peek() == '}') { ++i_; return out; }
        for (;;) {
            ws();
            if (peek() != '"') fail();
            std::string key = string();
            ws();
            expect(':');
            ws();
            out[std::move(key)] = value(depth + 1);  // duplicate keys: last wins
            ws();
            if (peek() == ',') { ++i_; continue; }
            expect('}');
            return out;
        }
    }

    Json array(std::size_t depth) {
        expect('[');
        Json::Array out;
        ws();
        if (peek() == ']') { ++i_; return out; }
        for (;;) {
            ws();
            out.push_back(value(depth + 1));
            ws();
            if (peek() == ',') { ++i_; continue; }
            expect(']');
            return out;
        }
    }

    unsigned hex4() {
        if (i_ + 4 > s_.size()) fail();
        unsigned n = 0;
        for (int k = 0; k < 4; ++k) {
            char c = s_[i_++];
            n <<= 4;
            if (c >= '0' && c <= '9') n |= unsigned(c - '0');
            else if (c >= 'a' && c <= 'f') n |= unsigned(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') n |= unsigned(c - 'A' + 10);
            else fail();
        }
        return n;
    }

    static void utf8(std::string& out, unsigned cp) {
        if (cp < 0x80) out += char(cp);
        else if (cp < 0x800) { out += char(0xC0 | (cp >> 6)); out += char(0x80 | (cp & 63)); }
        else if (cp < 0x10000) {
            out += char(0xE0 | (cp >> 12)); out += char(0x80 | ((cp >> 6) & 63)); out += char(0x80 | (cp & 63));
        } else {
            out += char(0xF0 | (cp >> 18)); out += char(0x80 | ((cp >> 12) & 63));
            out += char(0x80 | ((cp >> 6) & 63)); out += char(0x80 | (cp & 63));
        }
    }

    // Validates one raw UTF-8 sequence starting at i_ (strict: no overlongs, no surrogates).
    void raw_utf8(std::string& out) {
        unsigned char c = (unsigned char)s_[i_];
        int count;
        unsigned cp, min;
        if ((c & 0xE0) == 0xC0) { count = 1; cp = c & 31; min = 0x80; }
        else if ((c & 0xF0) == 0xE0) { count = 2; cp = c & 15; min = 0x800; }
        else if ((c & 0xF8) == 0xF0) { count = 3; cp = c & 7; min = 0x10000; }
        else throw Error("INVALID_UTF8");
        if (i_ + std::size_t(count) >= s_.size()) throw Error("INVALID_UTF8");
        for (int k = 1; k <= count; ++k) {
            unsigned char d = (unsigned char)s_[i_ + k];
            if ((d & 0xC0) != 0x80) throw Error("INVALID_UTF8");
            cp = (cp << 6) | (d & 63);
        }
        if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) throw Error("INVALID_UTF8");
        out.append(s_, i_, std::size_t(count) + 1);
        i_ += std::size_t(count) + 1;
    }

    std::string string() {
        expect('"');
        std::string out;
        for (;;) {
            if (eof()) fail();
            unsigned char c = (unsigned char)s_[i_];
            if (c == '"') { ++i_; return out; }
            if (c < 0x20) fail();
            if (c >= 0x80) { raw_utf8(out); continue; }
            ++i_;
            if (c != '\\') { out += char(c); continue; }
            if (eof()) fail();
            char e = s_[i_++];
            switch (e) {
            case '"': out += '"'; break;
            case '\\': out += '\\'; break;
            case '/': out += '/'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'u': {
                unsigned cp = hex4();
                if (cp >= 0xD800 && cp <= 0xDBFF) {
                    if (i_ + 2 > s_.size() || s_[i_] != '\\' || s_[i_ + 1] != 'u') throw Error("INVALID_UTF8");
                    i_ += 2;
                    unsigned lo = hex4();
                    if (lo < 0xDC00 || lo > 0xDFFF) throw Error("INVALID_UTF8");
                    cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                    throw Error("INVALID_UTF8");
                }
                utf8(out, cp);
                break;
            }
            default: fail();
            }
        }
    }

    Json number() {
        const std::size_t start = i_;
        bool is_float = false;
        if (peek() == '-') ++i_;
        if (peek() == '0') ++i_;
        else if (peek() >= '1' && peek() <= '9') { while (peek() >= '0' && peek() <= '9') ++i_; }
        else fail();
        if (peek() == '.') {
            is_float = true;
            ++i_;
            if (!(peek() >= '0' && peek() <= '9')) fail();
            while (peek() >= '0' && peek() <= '9') ++i_;
        }
        if (peek() == 'e' || peek() == 'E') {
            is_float = true;
            ++i_;
            if (peek() == '+' || peek() == '-') ++i_;
            if (!(peek() >= '0' && peek() <= '9')) fail();
            while (peek() >= '0' && peek() <= '9') ++i_;
        }
        const char* b = s_.data() + start;
        const char* e = s_.data() + i_;
        if (!is_float) {
            std::int64_t v = 0;
            auto r = std::from_chars(b, e, v);
            if (r.ec == std::errc::result_out_of_range) throw Error("JSON_INT_OVERFLOW");
            if (r.ec != std::errc() || r.ptr != e) fail();
            return v;
        }
        double d = 0;
        auto r = std::from_chars(b, e, d);
        if (r.ec == std::errc::result_out_of_range || (r.ec == std::errc() && !std::isfinite(d)))
            throw Error("NONFINITE_JSON");
        if (r.ec != std::errc() || r.ptr != e) fail();
        return d;
    }
};

// ---------------------------------------------------------- serialization
std::string quote(const std::string& s) {
    std::string r = "\"";
    const char* hex = "0123456789abcdef";
    auto unicode = [&](unsigned n) {
        r += "\\u";
        for (int k = 12; k >= 0; k -= 4) r += hex[(n >> k) & 15];
    };
    for (std::size_t i = 0; i < s.size(); i++) {
        unsigned c = (unsigned char)s[i];
        if (c == '"' || c == '\\') { r += '\\'; r += char(c); }
        else if (c == '\n') r += "\\n";
        else if (c == '\r') r += "\\r";
        else if (c == '\t') r += "\\t";
        else if (c == '\b') r += "\\b";
        else if (c == '\f') r += "\\f";
        else if (c < 32) unicode(c);
        else if (c < 128) r += char(c);
        else {
            unsigned n = c;
            int count = 0;
            if ((c & 224) == 192) { n = c & 31; count = 1; }
            else if ((c & 240) == 224) { n = c & 15; count = 2; }
            else if ((c & 248) == 240) { n = c & 7; count = 3; }
            else throw Error("INVALID_UTF8");
            for (int j = 0; j < count; j++) {
                if (++i >= s.size() || ((unsigned char)s[i] & 192) != 128) throw Error("INVALID_UTF8");
                n = (n << 6) | ((unsigned char)s[i] & 63);
            }
            if (n <= 65535) unicode(n);
            else {
                n -= 65536;
                unicode(0xd800 + (n >> 10));
                unicode(0xdc00 + (n & 1023));
            }
        }
    }
    return r + '"';
}

std::string floating(double x) {
    if (!std::isfinite(x)) throw Error("NONFINITE_JSON");
    char b[80];
    auto result = std::to_chars(b, b + 80, x, std::chars_format::general);
    std::string s(b, result.ptr);
    // Python repr uses fixed format for exponent [-4,15], shortest otherwise.
    auto e = s.find('e');
    if (e != std::string::npos) {
        int exponent = std::stoi(s.substr(e + 1));
        if (exponent >= -4 && exponent < 16) {
            bool neg = s[0] == '-';
            std::string digits = s.substr(neg ? 1 : 0, e - (neg ? 1 : 0));
            auto dot = digits.find('.');
            int before = dot == std::string::npos ? int(digits.size()) : int(dot);
            if (dot != std::string::npos) digits.erase(dot, 1);
            int p = before + exponent;
            if (p <= 0) s = (neg ? "-" : "") + std::string("0.") + std::string(-p, '0') + digits;
            else if (p >= (int)digits.size()) s = (neg ? "-" : "") + digits + std::string(p - digits.size(), '0') + ".0";
            else s = (neg ? "-" : "") + digits.substr(0, p) + "." + digits.substr(p);
        }
    }
    if (s.find_first_of(".e") == std::string::npos) s += ".0";
    return s;
}

}  // namespace

Json Json::parse(const std::string& text, std::size_t max_depth) { return Parser(text, max_depth).run(); }

double Json::num(double fallback) const {
    if (auto p = std::get_if<double>(&value)) return *p;
    if (auto p = std::get_if<std::int64_t>(&value)) return double(*p);
    return fallback;
}

bool Json::truth() const {
    if (null()) return false;
    if (is_bool()) return boolean();
    if (is_number()) return num() != 0;
    return size() != 0;
}

const Json::Object& Json::object_items() const& {
    static const Object empty;
    return is_object() ? std::get<Object>(value) : empty;
}

const Json::Array& Json::array_items() const& {
    static const Array empty;
    return is_array() ? std::get<Array>(value) : empty;
}

Json Json::get(const std::string& k, Json fallback) const {
    auto& v = object_items();
    auto i = v.find(k);
    return i == v.end() ? fallback : i->second;
}

bool Json::has(const std::string& k) const { return object_items().contains(k); }

Json& Json::operator[](const std::string& k) {
    if (null()) value = Object{};
    if (!is_object()) throw Error("JSON_NOT_OBJECT");
    return std::get<Object>(value)[k];
}

const Json& Json::at(const std::string& k) const& {
    auto& v = object_items();
    auto i = v.find(k);
    if (i == v.end()) throw std::out_of_range("JSON_KEY_MISSING: " + k);
    return i->second;
}

Json Json::at(const std::string& k) && {
    if (!is_object()) throw std::out_of_range("JSON_KEY_MISSING: " + k);
    auto& v = std::get<Object>(value);
    auto i = v.find(k);
    if (i == v.end()) throw std::out_of_range("JSON_KEY_MISSING: " + k);
    return std::move(i->second);
}

void Json::push(Json x) {
    if (null()) value = Array{};
    if (!is_array()) throw Error("JSON_NOT_ARRAY");
    std::get<Array>(value).push_back(std::move(x));
}

void Json::erase(const std::string& k) {
    if (is_object()) std::get<Object>(value).erase(k);
}

std::size_t Json::size() const {
    if (is_array()) return array_items().size();
    if (is_object()) return object_items().size();
    if (is_string()) return std::get<std::string>(value).size();
    return 0;
}

std::string Json::dump() const {
    if (null()) return "null";
    if (is_bool()) return boolean() ? "true" : "false";
    if (auto p = std::get_if<std::int64_t>(&value)) return std::to_string(*p);
    if (auto p = std::get_if<double>(&value)) return floating(*p);
    if (is_string()) return quote(std::get<std::string>(value));
    std::string out = is_array() ? "[" : "{";
    bool first = true;
    if (is_array()) {
        for (auto& j : array_items()) {
            if (!first) out += ',';
            first = false;
            out += j.dump();
        }
    } else {
        for (auto& [k, j] : object_items()) {
            if (!first) out += ',';
            first = false;
            out += quote(k) + ":" + j.dump();
        }
    }
    return out + (is_array() ? "]" : "}");
}

std::string sha256(const std::string& s) {
    unsigned char out[EVP_MAX_MD_SIZE];
    unsigned n = 0;
    EVP_Digest(s.data(), s.size(), out, &n, EVP_sha256(), nullptr);
    std::ostringstream r;
    for (unsigned i = 0; i < n; i++) r << std::hex << std::setw(2) << std::setfill('0') << (int)out[i];
    return r.str();
}

std::string read_file(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    if (!f) throw Error("FILE_UNAVAILABLE: " + p);
    return {std::istreambuf_iterator<char>(f), {}};
}

void write_file(const std::string& p, const std::string& s) {
    std::ofstream f(p, std::ios::binary);
    if (!f || !(f << s) || !f.flush()) throw Error("FILE_WRITE_FAILED: " + p);
}

void write_file_atomic(const std::string& p, const std::string& s) {
    const std::string tmp = p + ".tmp";
    write_file(tmp, s);
    if (std::rename(tmp.c_str(), p.c_str()) != 0) {
        std::remove(tmp.c_str());
        throw Error("FILE_RENAME_FAILED: " + p);
    }
}

}  // namespace rah::json
