#ifndef _JSON_PARSER_H_
#define _JSON_PARSER_H_

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class JsonValue
{
    using ObjectFields = std::unordered_map<std::string, JsonValue>;
    std::shared_ptr<const ObjectFields> objVal;

public:
    enum Type
    {
        Null,
        Bool,
        Number,
        String,
        Array,
        Object
    };

    Type type;
    bool boolVal;
    double numVal;
    std::string strVal;
    std::vector<JsonValue> arrVal;

    JsonValue() : type(Null), boolVal(false), numVal(0.0) {}
    explicit JsonValue(bool b) : type(Bool), boolVal(b), numVal(0.0) {}
    explicit JsonValue(double n) : type(Number), boolVal(false), numVal(n) {}
    explicit JsonValue(std::string s) : type(String), boolVal(false), numVal(0.0), strVal(std::move(s)) {}
    explicit JsonValue(std::vector<JsonValue> a) : type(Array), boolVal(false), numVal(0.0), arrVal(std::move(a)) {}
    explicit JsonValue(ObjectFields o);

    bool asBool() const
    {
        if (type != Bool)
            throw std::runtime_error("JSON: expected boolean");
        return boolVal;
    }

    double asDouble() const
    {
        if (type != Number)
            throw std::runtime_error("JSON: expected number");
        return numVal;
    }

    int asInt() const
    {
        return static_cast<int>(asDouble());
    }

    const std::string &asString() const
    {
        if (type != String)
            throw std::runtime_error("JSON: expected string");
        return strVal;
    }

    const std::vector<JsonValue> &asArray() const
    {
        if (type != Array)
            throw std::runtime_error("JSON: expected array");
        return arrVal;
    }

    const JsonValue &operator[](const std::string &key) const;

    const JsonValue &operator[](size_t index) const
    {
        if (type != Array || index >= arrVal.size())
            throw std::runtime_error("JSON: array index out of range");
        return arrVal[index];
    }

    bool hasKey(const std::string &key) const;
};

inline JsonValue::JsonValue(ObjectFields o)
    : objVal(std::make_shared<ObjectFields>(std::move(o))), type(Object), boolVal(false), numVal(0.0) {}

inline const JsonValue &JsonValue::operator[](const std::string &key) const
{
    if (type != Object)
        throw std::runtime_error("JSON: expected object for key '" + key + "'");
    auto it = objVal->find(key);
    if (it == objVal->end())
        throw std::runtime_error("JSON: missing key '" + key + "'");
    return it->second;
}

inline bool JsonValue::hasKey(const std::string &key) const
{
    return type == Object && objVal->find(key) != objVal->end();
}

class JsonParser
{
private:
    const char *data;
    size_t len;
    size_t pos;

    void skipWhitespace()
    {
        while (pos < len)
        {
            char c = data[pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
                pos++;
            else
                break;
        }
    }

    char peek()
    {
        skipWhitespace();
        if (pos >= len)
            throw std::runtime_error("JSON: unexpected end of input");
        return data[pos];
    }

    std::string parseString()
    {
        if (pos >= len || data[pos] != '"')
            throw std::runtime_error("JSON: expected '\"'");
        pos++;

        std::string result;
        while (pos < len)
        {
            char c = data[pos++];
            if (c == '"')
                return result;
            if (c == '\\')
            {
                if (pos >= len)
                    throw std::runtime_error("JSON: unterminated escape sequence");
                char esc = data[pos++];
                switch (esc)
                {
                case '"':  result.push_back('"'); break;
                case '\\': result.push_back('\\'); break;
                case '/':  result.push_back('/'); break;
                case 'b':  result.push_back('\b'); break;
                case 'f':  result.push_back('\f'); break;
                case 'n':  result.push_back('\n'); break;
                case 'r':  result.push_back('\r'); break;
                case 't':  result.push_back('\t'); break;
                default:   result.push_back(esc); break;
                }
            }
            else
            {
                result.push_back(c);
            }
        }
        throw std::runtime_error("JSON: unterminated string");
    }

    double parseNumber()
    {
        const char *start = data + pos;
        char *end = nullptr;
        double val = std::strtod(start, &end);
        if (end == start)
            throw std::runtime_error("JSON: invalid number");
        pos = static_cast<size_t>(end - data);
        return val;
    }

    JsonValue parseArray()
    {
        pos++; // skip '['
        std::vector<JsonValue> arr;
        if (peek() == ']')
        {
            pos++;
            return JsonValue(std::move(arr));
        }

        while (true)
        {
            arr.push_back(parseValue());
            char next = peek();
            if (next == ',')
            {
                pos++;
            }
            else if (next == ']')
            {
                pos++;
                break;
            }
            else
            {
                throw std::runtime_error("JSON: expected ',' or ']' in array");
            }
        }
        return JsonValue(std::move(arr));
    }

    JsonValue parseObject()
    {
        pos++; // skip '{'
        std::unordered_map<std::string, JsonValue> obj;
        if (peek() == '}')
        {
            pos++;
            return JsonValue(std::move(obj));
        }

        while (true)
        {
            skipWhitespace();
            std::string key = parseString();
            if (peek() != ':')
                throw std::runtime_error("JSON: expected ':' after key");
            pos++;
            JsonValue val = parseValue();
            obj.emplace(std::move(key), std::move(val));

            char next = peek();
            if (next == ',')
            {
                pos++;
            }
            else if (next == '}')
            {
                pos++;
                break;
            }
            else
            {
                throw std::runtime_error("JSON: expected ',' or '}' in object");
            }
        }
        return JsonValue(std::move(obj));
    }

    JsonValue parseValue()
    {
        char c = peek();
        if (c == '{')
            return parseObject();
        if (c == '[')
            return parseArray();
        if (c == '"')
            return JsonValue(parseString());
        if (c == 't' && pos + 4 <= len && std::string(data + pos, 4) == "true")
        {
            pos += 4;
            return JsonValue(true);
        }
        if (c == 'f' && pos + 5 <= len && std::string(data + pos, 5) == "false")
        {
            pos += 5;
            return JsonValue(false);
        }
        if (c == 'n' && pos + 4 <= len && std::string(data + pos, 4) == "null")
        {
            pos += 4;
            return JsonValue();
        }
        if (c == '-' || (c >= '0' && c <= '9'))
            return JsonValue(parseNumber());

        throw std::runtime_error(std::string("JSON: unexpected character '") + c + "'");
    }

public:
    static JsonValue parseFile(const char *filePath)
    {
        std::ifstream fin(filePath, std::ios::in | std::ios::binary);
        if (!fin.is_open())
            throw std::runtime_error(std::string("JSON: cannot open file: ") + filePath);

        fin.seekg(0, std::ios::end);
        std::streamoff size = fin.tellg();
        fin.seekg(0, std::ios::beg);

        std::string content;
        if (size > 0)
        {
            content.resize(static_cast<size_t>(size));
            fin.read(&content[0], size);
        }

        JsonParser parser;
        parser.data = content.c_str();
        parser.len = content.size();
        parser.pos = 0;
        return parser.parseValue();
    }
};

#endif
