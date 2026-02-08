#pragma once

#include <string>
#include <map>
#include <vector>
#include <variant>
#include <stdexcept>
#include <cctype>

namespace zopen {

class JsonValue;
using JsonObject = std::map<std::string, JsonValue>;
using JsonArray = std::vector<JsonValue>;

class JsonValue {
public:
    using ValueType = std::variant<std::nullptr_t, bool, double, std::string, JsonArray, JsonObject>;

    JsonValue() : value_(nullptr) {}
    JsonValue(std::nullptr_t) : value_(nullptr) {}
    JsonValue(bool b) : value_(b) {}
    JsonValue(double d) : value_(d) {}
    JsonValue(const std::string& s) : value_(s) {}
    JsonValue(std::string&& s) : value_(std::move(s)) {}
    JsonValue(const char* s) : value_(std::string(s)) {}
    JsonValue(const JsonArray& arr) : value_(arr) {}
    JsonValue(JsonArray&& arr) : value_(std::move(arr)) {}
    JsonValue(const JsonObject& obj) : value_(obj) {}
    JsonValue(JsonObject&& obj) : value_(std::move(obj)) {}

    bool isNull() const { return std::holds_alternative<std::nullptr_t>(value_); }
    bool isBool() const { return std::holds_alternative<bool>(value_); }
    bool isNumber() const { return std::holds_alternative<double>(value_); }
    bool isString() const { return std::holds_alternative<std::string>(value_); }
    bool isArray() const { return std::holds_alternative<JsonArray>(value_); }
    bool isObject() const { return std::holds_alternative<JsonObject>(value_); }

    bool asBool() const { return std::get<bool>(value_); }
    double asNumber() const { return std::get<double>(value_); }
    const std::string& asString() const { return std::get<std::string>(value_); }
    const JsonArray& asArray() const { return std::get<JsonArray>(value_); }
    const JsonObject& asObject() const { return std::get<JsonObject>(value_); }
    JsonObject& asObject() { return std::get<JsonObject>(value_); }

    const JsonValue& operator[](const std::string& key) const {
        return std::get<JsonObject>(value_).at(key);
    }

    const JsonValue& operator[](size_t index) const {
        return std::get<JsonArray>(value_).at(index);
    }

    bool contains(const std::string& key) const {
        if (!isObject()) return false;
        const auto& obj = std::get<JsonObject>(value_);
        return obj.find(key) != obj.end();
    }

private:
    ValueType value_;
};

class JsonParser {
public:
    static JsonValue parse(const std::string& json) {
        JsonParser parser(json);
        return parser.parseValue();
    }

private:
    explicit JsonParser(const std::string& json) : json_(json), pos_(0) {}

    JsonValue parseValue() {
        skipWhitespace();
        if (pos_ >= json_.size()) {
            throw std::runtime_error("Unexpected end of JSON");
        }

        char c = json_[pos_];
        if (c == '{') return parseObject();
        if (c == '[') return parseArray();
        if (c == '"') return parseString();
        if (c == 't' || c == 'f') return parseBool();
        if (c == 'n') return parseNull();
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parseNumber();

        throw std::runtime_error("Unexpected character in JSON");
    }

    JsonValue parseObject() {
        JsonObject obj;
        expect('{');
        skipWhitespace();

        if (json_[pos_] == '}') {
            pos_++;
            return obj;
        }

        while (true) {
            skipWhitespace();
            std::string key = parseString().asString();
            skipWhitespace();
            expect(':');
            JsonValue value = parseValue();
            obj[key] = std::move(value);
            skipWhitespace();

            if (json_[pos_] == '}') {
                pos_++;
                break;
            }
            expect(',');
        }

        return obj;
    }

    JsonValue parseArray() {
        JsonArray arr;
        expect('[');
        skipWhitespace();

        if (json_[pos_] == ']') {
            pos_++;
            return arr;
        }

        while (true) {
            arr.push_back(parseValue());
            skipWhitespace();

            if (json_[pos_] == ']') {
                pos_++;
                break;
            }
            expect(',');
        }

        return arr;
    }

    JsonValue parseString() {
        expect('"');
        std::string result;

        while (pos_ < json_.size() && json_[pos_] != '"') {
            if (json_[pos_] == '\\') {
                pos_++;
                if (pos_ >= json_.size()) {
                    throw std::runtime_error("Unexpected end of string");
                }
                switch (json_[pos_]) {
                    case '"': result += '"'; break;
                    case '\\': result += '\\'; break;
                    case '/': result += '/'; break;
                    case 'b': result += '\b'; break;
                    case 'f': result += '\f'; break;
                    case 'n': result += '\n'; break;
                    case 'r': result += '\r'; break;
                    case 't': result += '\t'; break;
                    case 'u': {
                        if (pos_ + 4 >= json_.size()) {
                            throw std::runtime_error("Invalid unicode escape");
                        }
                        pos_++;
                        std::string hex = json_.substr(pos_, 4);
                        pos_ += 3;
                        int codepoint = std::stoi(hex, nullptr, 16);
                        if (codepoint < 0x80) {
                            result += static_cast<char>(codepoint);
                        } else if (codepoint < 0x800) {
                            result += static_cast<char>(0xC0 | (codepoint >> 6));
                            result += static_cast<char>(0x80 | (codepoint & 0x3F));
                        } else {
                            result += static_cast<char>(0xE0 | (codepoint >> 12));
                            result += static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F));
                            result += static_cast<char>(0x80 | (codepoint & 0x3F));
                        }
                        break;
                    }
                    default:
                        throw std::runtime_error("Invalid escape sequence");
                }
            } else {
                result += json_[pos_];
            }
            pos_++;
        }

        expect('"');
        return result;
    }

    JsonValue parseNumber() {
        size_t start = pos_;
        if (json_[pos_] == '-') pos_++;

        while (pos_ < json_.size() && std::isdigit(static_cast<unsigned char>(json_[pos_]))) {
            pos_++;
        }

        if (pos_ < json_.size() && json_[pos_] == '.') {
            pos_++;
            while (pos_ < json_.size() && std::isdigit(static_cast<unsigned char>(json_[pos_]))) {
                pos_++;
            }
        }

        if (pos_ < json_.size() && (json_[pos_] == 'e' || json_[pos_] == 'E')) {
            pos_++;
            if (pos_ < json_.size() && (json_[pos_] == '+' || json_[pos_] == '-')) {
                pos_++;
            }
            while (pos_ < json_.size() && std::isdigit(static_cast<unsigned char>(json_[pos_]))) {
                pos_++;
            }
        }

        return std::stod(json_.substr(start, pos_ - start));
    }

    JsonValue parseBool() {
        if (json_.substr(pos_, 4) == "true") {
            pos_ += 4;
            return true;
        }
        if (json_.substr(pos_, 5) == "false") {
            pos_ += 5;
            return false;
        }
        throw std::runtime_error("Invalid boolean value");
    }

    JsonValue parseNull() {
        if (json_.substr(pos_, 4) == "null") {
            pos_ += 4;
            return nullptr;
        }
        throw std::runtime_error("Invalid null value");
    }

    void skipWhitespace() {
        while (pos_ < json_.size() && std::isspace(static_cast<unsigned char>(json_[pos_]))) {
            pos_++;
        }
    }

    void expect(char c) {
        if (pos_ >= json_.size() || json_[pos_] != c) {
            throw std::runtime_error(std::string("Expected '") + c + "'");
        }
        pos_++;
    }

    const std::string& json_;
    size_t pos_;
};

} // namespace zopen
