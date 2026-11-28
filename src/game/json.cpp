#include "game/json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace ksp {
namespace json {
namespace {

void escapeString(const std::string& value, std::string* out) {
    out->push_back('"');
    for (const char rawChar : value) {
        const unsigned char byte = static_cast<unsigned char>(rawChar);
        switch (byte) {
            case '"':
                *out += "\\\"";
                break;
            case '\\':
                *out += "\\\\";
                break;
            case '\b':
                *out += "\\b";
                break;
            case '\t':
                *out += "\\t";
                break;
            case '\n':
                *out += "\\n";
                break;
            case '\f':
                *out += "\\f";
                break;
            case '\r':
                *out += "\\r";
                break;
            default:
                if (byte < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", byte);
                    *out += buffer;
                } else {
                    out->push_back(rawChar);
                }
                break;
        }
    }
    out->push_back('"');
}

bool encodeValue(const JsonValue& value, std::string* out, int depth) {
    if (depth > 256) {
        return false;
    }
    switch (value.type) {
        case JsonValue::Type::Null:
            *out += "null";
            return true;
        case JsonValue::Type::Boolean:
            *out += value.booleanValue ? "true" : "false";
            return true;
        case JsonValue::Type::Integer:
            *out += std::to_string(value.integerValue);
            return true;
        case JsonValue::Type::Number:
            if (!std::isfinite(value.numberValue)) {
                return false;
            }
            *out += formatNumber(value.numberValue);
            return true;
        case JsonValue::Type::String:
            escapeString(value.stringValue, out);
            return true;
        case JsonValue::Type::Array: {
            out->push_back('[');
            bool first = true;
            for (const JsonValue& item : value.arrayValue) {
                if (!first) {
                    out->push_back(',');
                }
                first = false;
                if (!encodeValue(item, out, depth + 1)) {
                    return false;
                }
            }
            out->push_back(']');
            return true;
        }
        case JsonValue::Type::Object: {
            out->push_back('{');
            bool first = true;
            for (const auto& entry : value.objectValue) {
                if (!first) {
                    out->push_back(',');
                }
                first = false;
                escapeString(entry.first, out);
                out->push_back(':');
                if (!encodeValue(entry.second, out, depth + 1)) {
                    return false;
                }
            }
            out->push_back('}');
            return true;
        }
    }
    return false;
}

// --- decoder ---------------------------------------------------------------

class Parser {
public:
    Parser(const std::string& text) : text_(text) {}

    bool parse(JsonValue* out, std::string* error) {
        skipWhitespace();
        if (!parseValue(out, 0, error)) {
            return false;
        }
        skipWhitespace();
        if (position_ != text_.size()) {
            return fail(error, "trailing content");
        }
        return true;
    }

private:
    bool fail(std::string* error, const std::string& message) {
        if (error) {
            *error = "invalid JSON at position " + std::to_string(position_) + ": " + message;
        }
        return false;
    }

    void skipWhitespace() {
        while (position_ < text_.size()) {
            const char ch = text_[position_];
            if (ch != ' ' && ch != '\t' && ch != '\n' && ch != '\r') {
                break;
            }
            ++position_;
        }
    }

    bool atEnd() const { return position_ >= text_.size(); }
    char peek() const { return text_[position_]; }

    bool parseValue(JsonValue* out, int depth, std::string* error) {
        if (depth > 256) {
            return fail(error, "nesting too deep");
        }
        skipWhitespace();
        if (atEnd()) {
            return fail(error, "unexpected token");
        }
        const char ch = peek();
        if (ch == '"') {
            std::string value;
            if (!parseString(&value, error)) {
                return false;
            }
            *out = makeString(value);
            return true;
        }
        if (ch == '[') {
            return parseArray(out, depth, error);
        }
        if (ch == '{') {
            return parseObject(out, depth, error);
        }
        if (text_.compare(position_, 4, "true") == 0) {
            position_ += 4;
            *out = makeBool(true);
            return true;
        }
        if (text_.compare(position_, 5, "false") == 0) {
            position_ += 5;
            *out = makeBool(false);
            return true;
        }
        if (ch == '-' || (ch >= '0' && ch <= '9')) {
            return parseNumber(out, error);
        }
        return fail(error, "unexpected token");
    }

    bool parseArray(JsonValue* out, int depth, std::string* error) {
        ++position_;  // '['
        JsonValue array = makeArray();
        skipWhitespace();
        if (!atEnd() && peek() == ']') {
            ++position_;
            *out = array;
            return true;
        }
        while (true) {
            JsonValue item;
            if (!parseValue(&item, depth + 1, error)) {
                return false;
            }
            array.arrayValue.push_back(item);
            skipWhitespace();
            if (atEnd()) {
                return fail(error, "expected ',' or ']'");
            }
            const char separator = peek();
            if (separator == ']') {
                ++position_;
                *out = array;
                return true;
            }
            if (separator != ',') {
                return fail(error, "expected ',' or ']'");
            }
            ++position_;
        }
    }

    bool parseObject(JsonValue* out, int depth, std::string* error) {
        ++position_;  // '{'
        JsonValue object = makeObject();
        skipWhitespace();
        if (!atEnd() && peek() == '}') {
            ++position_;
            *out = object;
            return true;
        }
        while (true) {
            skipWhitespace();
            if (atEnd() || peek() != '"') {
                return fail(error, "expected string key");
            }
            std::string key;
            if (!parseString(&key, error)) {
                return false;
            }
            skipWhitespace();
            if (atEnd() || peek() != ':') {
                return fail(error, "expected ':'");
            }
            ++position_;
            JsonValue value;
            if (!parseValue(&value, depth + 1, error)) {
                return false;
            }
            object.objectValue[key] = value;
            skipWhitespace();
            if (atEnd()) {
                return fail(error, "expected ',' or '}'");
            }
            const char separator = peek();
            if (separator == '}') {
                ++position_;
                *out = object;
                return true;
            }
            if (separator != ',') {
                return fail(error, "expected ',' or '}'");
            }
            ++position_;
        }
    }

    bool parseString(std::string* out, std::string* error) {
        ++position_;  // opening quote
        std::string result;
        while (!atEnd()) {
            const char ch = text_[position_];
            if (ch == '"') {
                ++position_;
                *out = result;
                return true;
            }
            if (ch == '\\') {
                ++position_;
                if (atEnd()) {
                    return fail(error, "unterminated string");
                }
                const char escaped = text_[position_];
                switch (escaped) {
                    case '"':
                        result.push_back('"');
                        break;
                    case '\\':
                        result.push_back('\\');
                        break;
                    case '/':
                        result.push_back('/');
                        break;
                    case 'b':
                        result.push_back('\b');
                        break;
                    case 'f':
                        result.push_back('\f');
                        break;
                    case 'n':
                        result.push_back('\n');
                        break;
                    case 'r':
                        result.push_back('\r');
                        break;
                    case 't':
                        result.push_back('\t');
                        break;
                    case 'u': {
                        ++position_;  // skip 'u'
                        uint32_t codepoint = 0;
                        if (!parseHex(&codepoint, error)) {
                            return false;
                        }
                        if (codepoint >= 0xD800 && codepoint <= 0xDBFF) {
                            if (text_.compare(position_ + 1, 2, "\\u") != 0) {
                                return fail(error, "high surrogate must be followed by a low surrogate");
                            }
                            position_ += 3;  // point at the first low surrogate digit
                            uint32_t low = 0;
                            if (!parseHex(&low, error)) {
                                return false;
                            }
                            if (low < 0xDC00 || low > 0xDFFF) {
                                return fail(error, "invalid unicode surrogate pair");
                            }
                            codepoint = 0x10000 + ((codepoint - 0xD800) * 0x400) + (low - 0xDC00);
                        } else if (codepoint >= 0xDC00 && codepoint <= 0xDFFF) {
                            return fail(error, "low surrogate without a high surrogate");
                        }
                        appendUtf8(&result, codepoint);
                        break;
                    }
                    default:
                        return fail(error, "invalid escape sequence");
                }
                ++position_;
                continue;
            }
            if (static_cast<unsigned char>(ch) < 0x20) {
                return fail(error, "unescaped control character");
            }
            result.push_back(ch);
            ++position_;
        }
        return fail(error, "unterminated string");
    }

    // Reads the four hex digits of a \u escape (position_ points at the first
    // digit) and leaves position_ on the last one.
    bool parseHex(uint32_t* out, std::string* error) {
        if (position_ + 4 > text_.size()) {
            return fail(error, "invalid unicode escape");
        }
        uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            const char ch = text_[position_ + static_cast<size_t>(i)];
            value <<= 4;
            if (ch >= '0' && ch <= '9') {
                value |= static_cast<uint32_t>(ch - '0');
            } else if (ch >= 'a' && ch <= 'f') {
                value |= static_cast<uint32_t>(ch - 'a' + 10);
            } else if (ch >= 'A' && ch <= 'F') {
                value |= static_cast<uint32_t>(ch - 'A' + 10);
            } else {
                return fail(error, "invalid unicode escape");
            }
        }
        position_ += 3;
        *out = value;
        return true;
    }

    static void appendUtf8(std::string* out, uint32_t codepoint) {
        if (codepoint <= 0x7F) {
            out->push_back(static_cast<char>(codepoint));
        } else if (codepoint <= 0x7FF) {
            out->push_back(static_cast<char>(0xC0 | (codepoint >> 6)));
            out->push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        } else if (codepoint <= 0xFFFF) {
            out->push_back(static_cast<char>(0xE0 | (codepoint >> 12)));
            out->push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
            out->push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        } else {
            out->push_back(static_cast<char>(0xF0 | (codepoint >> 18)));
            out->push_back(static_cast<char>(0x80 | ((codepoint >> 12) & 0x3F)));
            out->push_back(static_cast<char>(0x80 | ((codepoint >> 6) & 0x3F)));
            out->push_back(static_cast<char>(0x80 | (codepoint & 0x3F)));
        }
    }

    bool parseNumber(JsonValue* out, std::string* error) {
        const size_t start = position_;
        if (!atEnd() && peek() == '-') {
            ++position_;
        }
        const size_t digitStart = position_;
        size_t digits = 0;
        while (!atEnd() && peek() >= '0' && peek() <= '9') {
            ++position_;
            ++digits;
        }
        if (digits == 0) {
            return fail(error, "invalid number");
        }
        if (digits > 1 && text_[digitStart] == '0') {
            return fail(error, "invalid number");
        }
        bool isInteger = true;
        if (!atEnd() && peek() == '.') {
            isInteger = false;
            ++position_;
            size_t fraction = 0;
            while (!atEnd() && peek() >= '0' && peek() <= '9') {
                ++position_;
                ++fraction;
            }
            if (fraction == 0) {
                return fail(error, "invalid number");
            }
        }
        if (!atEnd() && (peek() == 'e' || peek() == 'E')) {
            isInteger = false;
            ++position_;
            if (!atEnd() && (peek() == '+' || peek() == '-')) {
                ++position_;
            }
            size_t exponent = 0;
            while (!atEnd() && peek() >= '0' && peek() <= '9') {
                ++position_;
                ++exponent;
            }
            if (exponent == 0) {
                return fail(error, "invalid number");
            }
        }
        const std::string literal = text_.substr(start, position_ - start);
        if (isInteger) {
            errno = 0;
            char* end = nullptr;
            const long long parsed = std::strtoll(literal.c_str(), &end, 10);
            if (errno == 0 && end != nullptr && *end == '\0') {
                *out = makeInt(parsed);
                return true;
            }
        }
        const double parsed = std::strtod(literal.c_str(), nullptr);
        if (!std::isfinite(parsed)) {
            return fail(error, "number is out of range");
        }
        *out = makeDouble(parsed);
        return true;
    }

    const std::string& text_;
    size_t position_ = 0;
};

}  // namespace

JsonValue makeNull() { return JsonValue(); }

JsonValue makeBool(bool value) {
    JsonValue result;
    result.type = JsonValue::Type::Boolean;
    result.booleanValue = value;
    return result;
}

JsonValue makeInt(long long value) {
    JsonValue result;
    result.type = JsonValue::Type::Integer;
    result.integerValue = value;
    return result;
}

JsonValue makeDouble(double value) {
    JsonValue result;
    result.type = JsonValue::Type::Number;
    result.numberValue = value;
    return result;
}

JsonValue makeString(std::string value) {
    JsonValue result;
    result.type = JsonValue::Type::String;
    result.stringValue = std::move(value);
    return result;
}

JsonValue makeArray() {
    JsonValue result;
    result.type = JsonValue::Type::Array;
    return result;
}

JsonValue makeObject() {
    JsonValue result;
    result.type = JsonValue::Type::Object;
    return result;
}

void set(JsonValue* object, const std::string& key, JsonValue value) {
    object->objectValue[key] = std::move(value);
}

const JsonValue* find(const JsonValue& object, const std::string& key) {
    if (object.type != JsonValue::Type::Object) {
        return nullptr;
    }
    const auto it = object.objectValue.find(key);
    if (it == object.objectValue.end()) {
        return nullptr;
    }
    return &it->second;
}

bool readInt(const JsonValue& object, const char* name, long long* out) {
    const JsonValue* value = find(object, name);
    return value != nullptr && asInt(*value, out);
}

bool readDouble(const JsonValue& object, const char* name, double* out) {
    const JsonValue* value = find(object, name);
    return value != nullptr && asDouble(*value, out);
}

bool readBool(const JsonValue& object, const char* name, bool* out) {
    const JsonValue* value = find(object, name);
    if (value == nullptr || value->type != JsonValue::Type::Boolean) {
        return false;
    }
    *out = value->booleanValue;
    return true;
}

bool readString(const JsonValue& object, const char* name, std::string* out) {
    const JsonValue* value = find(object, name);
    if (value == nullptr || value->type != JsonValue::Type::String) {
        return false;
    }
    *out = value->stringValue;
    return true;
}

bool isNumber(const JsonValue& value) {
    return value.type == JsonValue::Type::Integer || value.type == JsonValue::Type::Number;
}

bool asInt(const JsonValue& value, long long* out) {
    if (value.type == JsonValue::Type::Integer) {
        *out = value.integerValue;
        return true;
    }
    if (value.type == JsonValue::Type::Number) {
        const double number = value.numberValue;
        if (!std::isfinite(number) || number != std::floor(number)) {
            return false;
        }
        *out = static_cast<long long>(number);
        return true;
    }
    return false;
}

bool asDouble(const JsonValue& value, double* out) {
    if (value.type == JsonValue::Type::Integer) {
        *out = static_cast<double>(value.integerValue);
        return true;
    }
    if (value.type == JsonValue::Type::Number) {
        *out = value.numberValue;
        return true;
    }
    return false;
}

std::string formatNumber(double value) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%.14g", value);
    return buffer;
}

bool encode(const JsonValue& value, std::string* out) {
    out->clear();
    return encodeValue(value, out, 0);
}

bool decode(const std::string& text, JsonValue* out, std::string* error) {
    Parser parser(text);
    return parser.parse(out, error);
}

}  // namespace json
}  // namespace ksp
