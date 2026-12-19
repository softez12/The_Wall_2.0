#pragma once
#include <string>
#include <vector>
#include <map>
#include <variant>
#include <sstream>
#include <stdexcept>

class Json {
public:
    using Value = std::variant<std::nullptr_t, bool, double, std::string, std::vector<Json>, std::map<std::string, Json>>;
    Value v;

    Json() : v(nullptr) {}
    Json(std::nullptr_t) : v(nullptr) {}
    Json(bool b) : v(b) {}
    Json(double d) : v(d) {}
    Json(const std::string& s) : v(s) {}
    Json(const char* s) : v(std::string(s)) {}
    Json(const std::vector<Json>& a) : v(a) {}
    Json(const std::map<std::string, Json>& o) : v(o) {}

    bool isNull() const { return std::holds_alternative<std::nullptr_t>(v); }
    bool isBool() const { return std::holds_alternative<bool>(v); }
    bool isNumber() const { return std::holds_alternative<double>(v); }
    bool isString() const { return std::holds_alternative<std::string>(v); }
    bool isArray() const { return std::holds_alternative<std::vector<Json>>(v); }
    bool isObject() const { return std::holds_alternative<std::map<std::string, Json>>(v); }

    bool asBool() const { return std::get<bool>(v); }
    double asNumber() const { return std::get<double>(v); }
    std::string asString() const { return std::get<std::string>(v); }
    const std::vector<Json>& asArray() const { return std::get<std::vector<Json>>(v); }
    const std::map<std::string, Json>& asObject() const { return std::get<std::map<std::string, Json>>(v); }

    Json& operator[](const std::string& key) {
        if (!isObject()) v = std::map<std::string, Json>{};
        return std::get<std::map<std::string, Json>>(v)[key];
    }
    const Json& operator[](const std::string& key) const {
        static Json empty;
        if (!isObject()) return empty;
        auto& m = std::get<std::map<std::string, Json>>(v);
        auto it = m.find(key);
        return it == m.end() ? empty : it->second;
    }
    Json& operator[](size_t idx) {
        return std::get<std::vector<Json>>(v)[idx];
    }

    static Json parse(const std::string& s) {
        size_t pos = 0;
        return parseValue(s, pos);
    }

private:
    static void skipWS(const std::string& s, size_t& p) {
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t' || s[p] == '\n' || s[p] == '\r')) p++;
    }
    static Json parseValue(const std::string& s, size_t& p) {
        skipWS(s, p);
        if (p >= s.size()) return Json(nullptr);
        char c = s[p];
        if (c == '{') return parseObject(s, p);
        if (c == '[') return parseArray(s, p);
        if (c == '"') return Json(parseString(s, p));
        if (c == 't' && s.compare(p, 4, "true") == 0) { p += 4; return Json(true); }
        if (c == 'f' && s.compare(p, 5, "false") == 0) { p += 5; return Json(false); }
        if (c == 'n' && s.compare(p, 4, "null") == 0) { p += 4; return Json(nullptr); }
        return parseNumber(s, p);
    }
    static std::string parseString(const std::string& s, size_t& p) {
        p++; // skip "
        std::string out;
        while (p < s.size() && s[p] != '"') {
            if (s[p] == '\\' && p + 1 < s.size()) {
                p++;
                switch (s[p]) {
                    case 'n': out += '\n'; break;
                    case 't': out += '\t'; break;
                    case 'r': out += '\r'; break;
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    default: out += s[p]; break;
                }
            } else out += s[p];
            p++;
        }
        p++; // skip "
        return out;
    }
    static Json parseNumber(const std::string& s, size_t& p) {
        size_t start = p;
        while (p < s.size() && (isdigit(s[p]) || s[p] == '-' || s[p] == '+' || s[p] == '.' || s[p] == 'e' || s[p] == 'E')) p++;
        return Json(std::stod(s.substr(start, p - start)));
    }
    static Json parseObject(const std::string& s, size_t& p) {
        p++; // {
        std::map<std::string, Json> obj;
        skipWS(s, p);
        if (s[p] == '}') { p++; return Json(obj); }
        while (p < s.size()) {
            skipWS(s, p);
            std::string key = parseString(s, p);
            skipWS(s, p);
            p++; // :
            Json val = parseValue(s, p);
            obj[key] = val;
            skipWS(s, p);
            if (s[p] == ',') { p++; continue; }
            if (s[p] == '}') { p++; break; }
        }
        return Json(obj);
    }
    static Json parseArray(const std::string& s, size_t& p) {
        p++; // [
        std::vector<Json> arr;
        skipWS(s, p);
        if (s[p] == ']') { p++; return Json(arr); }
        while (p < s.size()) {
            arr.push_back(parseValue(s, p));
            skipWS(s, p);
            if (s[p] == ',') { p++; continue; }
            if (s[p] == ']') { p++; break; }
        }
        return Json(arr);
    }
};