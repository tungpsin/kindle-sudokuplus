// Strict JSON codec.
//
// A port of sudokuplus.koplugin/sudokuplus/json.lua. The encoder mirrors the
// Lua one byte for byte: compact output, object keys sorted ascending, the
// same escape set and the same number formatting. The save file written by
// the KOReader plugin must stay readable (and vice versa), so any change here
// needs a matching change on the Lua side.

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace ksp {

struct JsonValue {
    enum class Type { Null, Boolean, Integer, Number, String, Array, Object };

    Type type = Type::Null;
    bool booleanValue = false;
    long long integerValue = 0;
    double numberValue = 0.0;
    std::string stringValue;
    std::vector<JsonValue> arrayValue;
    std::map<std::string, JsonValue> objectValue;
};

namespace json {

JsonValue makeNull();
JsonValue makeBool(bool value);
JsonValue makeInt(long long value);
JsonValue makeDouble(double value);
JsonValue makeString(std::string value);
JsonValue makeArray();
JsonValue makeObject();

void set(JsonValue* object, const std::string& key, JsonValue value);
const JsonValue* find(const JsonValue& object, const std::string& key);

bool isNumber(const JsonValue& value);

// Safe readers: they return false when the field is missing or has another
// type, so a broken document can never crash the reader.
bool readInt(const JsonValue& object, const char* name, long long* out);
bool readDouble(const JsonValue& object, const char* name, double* out);
bool readBool(const JsonValue& object, const char* name, bool* out);
bool readString(const JsonValue& object, const char* name, std::string* out);
bool asInt(const JsonValue& value, long long* out);
bool asDouble(const JsonValue& value, double* out);

// Serialises a value the same way json.lua does.
bool encode(const JsonValue& value, std::string* out);

// Parses a document. Returns false and fills `error` on malformed input.
bool decode(const std::string& text, JsonValue* out, std::string* error);

// Formats a number like Lua's tostring (%.14g), used by the encoder.
std::string formatNumber(double value);

}  // namespace json
}  // namespace ksp
