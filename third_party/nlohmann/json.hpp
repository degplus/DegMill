#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <map>
#include <variant>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <type_traits>
#include <cctype>
#include <cmath>
#include <iomanip>
#include <initializer_list>
#include <cstdint>
#include <charconv>

namespace nlohmann {

class json {
public:
    enum class value_t {
        null,
        boolean,
        number_integer,
        number_unsigned,
        number_float,
        string,
        array,
        object,
        discarded
    };

    struct null_t {};

    using object_t = std::map<std::string, json>;
    using array_t = std::vector<json>;
    using string_t = std::string;
    using boolean_t = bool;
    using number_integer_t = int64_t;
    using number_unsigned_t = uint64_t;
    using number_float_t = double;

    using storage_t = std::variant<
        null_t,
        boolean_t,
        number_integer_t,
        number_unsigned_t,
        number_float_t,
        string_t,
        array_t,
        object_t
    >;

    storage_t m_value{null_t{}};
    value_t m_type{value_t::null};

public:
    json() : m_value(null_t{}), m_type(value_t::null) {}
    json(std::nullptr_t) : m_value(null_t{}), m_type(value_t::null) {}
    json(bool b) : m_value(b), m_type(value_t::boolean) {}
    json(int i) : m_value(static_cast<number_integer_t>(i)), m_type(value_t::number_integer) {}
    json(long i) : m_value(static_cast<number_integer_t>(i)), m_type(value_t::number_integer) {}
    json(long long i) : m_value(static_cast<number_integer_t>(i)), m_type(value_t::number_integer) {}
    json(unsigned int u) : m_value(static_cast<number_unsigned_t>(u)), m_type(value_t::number_unsigned) {}
    json(unsigned long u) : m_value(static_cast<number_unsigned_t>(u)), m_type(value_t::number_unsigned) {}
    json(unsigned long long u) : m_value(static_cast<number_unsigned_t>(u)), m_type(value_t::number_unsigned) {}
    json(float f) : m_value(static_cast<number_float_t>(f)), m_type(value_t::number_float) {}
    json(double d) : m_value(d), m_type(value_t::number_float) {}
    json(const char* s) : m_value(string_t(s ? s : "")), m_type(value_t::string) {}
    json(const std::string& s) : m_value(s), m_type(value_t::string) {}
    json(std::string_view s) : m_value(std::string(s)), m_type(value_t::string) {}

    json(const array_t& arr) : m_value(arr), m_type(value_t::array) {}
    json(array_t&& arr) : m_value(std::move(arr)), m_type(value_t::array) {}
    json(const object_t& obj) : m_value(obj), m_type(value_t::object) {}
    json(object_t&& obj) : m_value(std::move(obj)), m_type(value_t::object) {}

    // Initializer list support
    json(std::initializer_list<json> init) {
        bool is_obj = true;
        for (const auto& elem : init) {
            if (!elem.is_array() || elem.size() != 2 || !elem.at(0).is_string()) {
                is_obj = false;
                break;
            }
        }

        if (is_obj && init.size() > 0) {
            m_type = value_t::object;
            object_t obj;
            for (const auto& elem : init) {
                obj[elem.at(0).get<std::string>()] = elem.at(1);
            }
            m_value = std::move(obj);
        } else {
            m_type = value_t::array;
            array_t arr(init.begin(), init.end());
            m_value = std::move(arr);
        }
    }

    static json array() {
        json j;
        j.m_type = value_t::array;
        j.m_value = array_t{};
        return j;
    }

    static json object() {
        json j;
        j.m_type = value_t::object;
        j.m_value = object_t{};
        return j;
    }

    [[nodiscard]] value_t type() const noexcept { return m_type; }
    [[nodiscard]] bool is_null() const noexcept { return m_type == value_t::null; }
    [[nodiscard]] bool is_boolean() const noexcept { return m_type == value_t::boolean; }
    [[nodiscard]] bool is_number() const noexcept {
        return m_type == value_t::number_integer || m_type == value_t::number_unsigned || m_type == value_t::number_float;
    }
    [[nodiscard]] bool is_number_integer() const noexcept { return m_type == value_t::number_integer || m_type == value_t::number_unsigned; }
    [[nodiscard]] bool is_number_float() const noexcept { return m_type == value_t::number_float; }
    [[nodiscard]] bool is_string() const noexcept { return m_type == value_t::string; }
    [[nodiscard]] bool is_array() const noexcept { return m_type == value_t::array; }
    [[nodiscard]] bool is_object() const noexcept { return m_type == value_t::object; }

    [[nodiscard]] size_t size() const {
        if (is_array()) return std::get<array_t>(m_value).size();
        if (is_object()) return std::get<object_t>(m_value).size();
        if (is_null()) return 0;
        return 1;
    }

    [[nodiscard]] bool empty() const {
        if (is_array()) return std::get<array_t>(m_value).empty();
        if (is_object()) return std::get<object_t>(m_value).empty();
        if (is_null()) return true;
        return false;
    }

    void clear() {
        if (is_array()) std::get<array_t>(m_value).clear();
        else if (is_object()) std::get<object_t>(m_value).clear();
        else {
            m_type = value_t::null;
            m_value = null_t{};
        }
    }

    void push_back(const json& val) {
        if (is_null()) {
            m_type = value_t::array;
            m_value = array_t{};
        }
        if (!is_array()) throw std::runtime_error("push_back called on non-array JSON");
        std::get<array_t>(m_value).push_back(val);
    }

    void push_back(json&& val) {
        if (is_null()) {
            m_type = value_t::array;
            m_value = array_t{};
        }
        if (!is_array()) throw std::runtime_error("push_back called on non-array JSON");
        std::get<array_t>(m_value).push_back(std::move(val));
    }

    json& operator[](size_t index) {
        if (is_null()) {
            m_type = value_t::array;
            m_value = array_t{};
        }
        if (!is_array()) throw std::runtime_error("operator[] (size_t) called on non-array JSON");
        auto& arr = std::get<array_t>(m_value);
        if (index >= arr.size()) arr.resize(index + 1);
        return arr[index];
    }

    json& operator[](int index) {
        return (*this)[static_cast<size_t>(index)];
    }

    const json& operator[](size_t index) const {
        return at(index);
    }

    const json& operator[](int index) const {
        return at(static_cast<size_t>(index));
    }

    json& operator[](const std::string& key) {
        if (is_null()) {
            m_type = value_t::object;
            m_value = object_t{};
        }
        if (!is_object()) throw std::runtime_error("operator[] (string) called on non-object JSON");
        return std::get<object_t>(m_value)[key];
    }

    const json& operator[](const std::string& key) const {
        return at(key);
    }

    json& at(const std::string& key) {
        if (!is_object()) throw std::runtime_error("at(string) called on non-object JSON");
        return std::get<object_t>(m_value).at(key);
    }

    const json& at(const std::string& key) const {
        if (!is_object()) throw std::runtime_error("at(string) const called on non-object JSON");
        return std::get<object_t>(m_value).at(key);
    }

    json& at(size_t index) {
        if (!is_array()) throw std::runtime_error("at(size_t) called on non-array JSON");
        return std::get<array_t>(m_value).at(index);
    }

    const json& at(size_t index) const {
        if (!is_array()) throw std::runtime_error("at(size_t) const called on non-array JSON");
        return std::get<array_t>(m_value).at(index);
    }

    [[nodiscard]] bool contains(const std::string& key) const {
        if (!is_object()) return false;
        const auto& obj = std::get<object_t>(m_value);
        return obj.find(key) != obj.end();
    }

    template <typename T>
    auto value(const std::string& key, const T& default_value) const {
        if constexpr (std::is_same_v<T, const char*> || std::is_array_v<T>) {
            if (!is_object()) return std::string(default_value);
            const auto& obj = std::get<object_t>(m_value);
            auto it = obj.find(key);
            if (it == obj.end()) return std::string(default_value);
            return it->second.get<std::string>();
        } else {
            if (!is_object()) return default_value;
            const auto& obj = std::get<object_t>(m_value);
            auto it = obj.find(key);
            if (it == obj.end()) return default_value;
            return it->second.get<T>();
        }
    }

    template <typename T>
    T get() const {
        if constexpr (std::is_same_v<T, bool>) {
            if (is_boolean()) return std::get<boolean_t>(m_value);
            if (is_number()) return std::get<number_integer_t>(m_value) != 0;
            throw std::runtime_error("Cannot convert JSON to bool");
        } else if constexpr (std::is_integral_v<T> && !std::is_same_v<T, bool>) {
            if (m_type == value_t::number_integer) return static_cast<T>(std::get<number_integer_t>(m_value));
            if (m_type == value_t::number_unsigned) return static_cast<T>(std::get<number_unsigned_t>(m_value));
            if (m_type == value_t::number_float) return static_cast<T>(std::get<number_float_t>(m_value));
            throw std::runtime_error("Cannot convert JSON to integer");
        } else if constexpr (std::is_floating_point_v<T>) {
            if (m_type == value_t::number_float) return static_cast<T>(std::get<number_float_t>(m_value));
            if (m_type == value_t::number_integer) return static_cast<T>(std::get<number_integer_t>(m_value));
            if (m_type == value_t::number_unsigned) return static_cast<T>(std::get<number_unsigned_t>(m_value));
            throw std::runtime_error("Cannot convert JSON to floating point");
        } else if constexpr (std::is_same_v<T, std::string>) {
            if (is_string()) return std::get<string_t>(m_value);
            throw std::runtime_error("Cannot convert JSON to string");
        } else if constexpr (std::is_same_v<T, json>) {
            return *this;
        } else {
            // Container support
            T res;
            if (is_array()) {
                const auto& arr = std::get<array_t>(m_value);
                for (const auto& item : arr) {
                    res.push_back(item.get<typename T::value_type>());
                }
                return res;
            }
            throw std::runtime_error("Unsupported type in json::get<T>()");
        }
    }

    // Iterators for array and object
    struct item_entry {
        std::string key_str;
        json& value_ref;
        const std::string& key() const { return key_str; }
        json& value() { return value_ref; }
    };

    struct const_item_entry {
        std::string key_str;
        const json& value_ref;
        const std::string& key() const { return key_str; }
        const json& value() const { return value_ref; }
    };

    struct items_proxy {
        json& j_ref;
        struct iterator {
            object_t::iterator it;
            bool operator!=(const iterator& other) const { return it != other.it; }
            iterator& operator++() { ++it; return *this; }
            item_entry operator*() { return item_entry{it->first, it->second}; }
        };
        iterator begin() { return iterator{std::get<object_t>(j_ref.m_value).begin()}; }
        iterator end() { return iterator{std::get<object_t>(j_ref.m_value).end()}; }
    };

    struct const_items_proxy {
        const json& j_ref;
        struct const_iterator {
            object_t::const_iterator it;
            bool operator!=(const const_iterator& other) const { return it != other.it; }
            const_iterator& operator++() { ++it; return *this; }
            const_item_entry operator*() const { return const_item_entry{it->first, it->second}; }
        };
        const_iterator begin() const { return const_iterator{std::get<object_t>(j_ref.m_value).begin()}; }
        const_iterator end() const { return const_iterator{std::get<object_t>(j_ref.m_value).end()}; }
    };

    items_proxy items() {
        if (!is_object()) throw std::runtime_error("items() called on non-object JSON");
        return items_proxy{*this};
    }

    const_items_proxy items() const {
        if (!is_object()) throw std::runtime_error("items() const called on non-object JSON");
        return const_items_proxy{*this};
    }

    // Array iteration
    auto begin() { return std::get<array_t>(m_value).begin(); }
    auto end() { return std::get<array_t>(m_value).end(); }
    auto begin() const { return std::get<array_t>(m_value).begin(); }
    auto end() const { return std::get<array_t>(m_value).end(); }

    // Parser
    static json parse(const std::string& str) {
        size_t idx = 0;
        skip_ws(str, idx);
        if (idx >= str.size()) return json();
        json result = parse_value(str, idx);
        skip_ws(str, idx);
        return result;
    }

    static json parse(std::string_view sv) {
        return parse(std::string(sv));
    }

    static json parse(const char* s) {
        return parse(std::string(s ? s : ""));
    }

    // Serializer
    [[nodiscard]] std::string dump(int indent = -1) const {
        std::ostringstream oss;
        dump_internal(oss, indent, 0);
        return oss.str();
    }

private:
    static void skip_ws(const std::string& s, size_t& idx) {
        while (idx < s.size() && (s[idx] == ' ' || s[idx] == '\t' || s[idx] == '\n' || s[idx] == '\r')) {
            idx++;
        }
    }

    static json parse_value(const std::string& s, size_t& idx) {
        skip_ws(s, idx);
        if (idx >= s.size()) throw std::runtime_error("Unexpected EOF parsing JSON");

        char c = s[idx];
        if (c == 'n') return parse_null(s, idx);
        if (c == 't' || c == 'f') return parse_bool(s, idx);
        if (c == '"') return parse_string(s, idx);
        if (c == '[') return parse_array(s, idx);
        if (c == '{') return parse_object(s, idx);
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number(s, idx);

        throw std::runtime_error(std::string("Unexpected character: ") + c);
    }

    static json parse_null(const std::string& s, size_t& idx) {
        if (s.substr(idx, 4) == "null") {
            idx += 4;
            return json(nullptr);
        }
        throw std::runtime_error("Invalid null token");
    }

    static json parse_bool(const std::string& s, size_t& idx) {
        if (s.substr(idx, 4) == "true") {
            idx += 4;
            return json(true);
        }
        if (s.substr(idx, 5) == "false") {
            idx += 5;
            return json(false);
        }
        throw std::runtime_error("Invalid boolean token");
    }

    static json parse_string(const std::string& s, size_t& idx) {
        idx++; // skip '"'
        std::string res;
        while (idx < s.size()) {
            char c = s[idx++];
            if (c == '"') return json(res);
            if (c == '\\') {
                if (idx >= s.size()) throw std::runtime_error("Unterminated escape sequence");
                char esc = s[idx++];
                switch (esc) {
                    case '"': res += '"'; break;
                    case '\\': res += '\\'; break;
                    case '/': res += '/'; break;
                    case 'b': res += '\b'; break;
                    case 'f': res += '\f'; break;
                    case 'n': res += '\n'; break;
                    case 'r': res += '\r'; break;
                    case 't': res += '\t'; break;
                    case 'u': {
                        if (idx + 4 > s.size()) throw std::runtime_error("Invalid unicode escape");
                        std::string hex_code = s.substr(idx, 4);
                        idx += 4;
                        unsigned int cp = 0;
                        std::stringstream ss;
                        ss << std::hex << hex_code;
                        ss >> cp;
                        if (cp < 0x80) {
                            res += static_cast<char>(cp);
                        } else if (cp < 0x800) {
                            res += static_cast<char>(0xC0 | (cp >> 6));
                            res += static_cast<char>(0x80 | (cp & 0x3F));
                        } else {
                            res += static_cast<char>(0xE0 | (cp >> 12));
                            res += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
                            res += static_cast<char>(0x80 | (cp & 0x3F));
                        }
                        break;
                    }
                    default: res += esc; break;
                }
            } else {
                res += c;
            }
        }
        throw std::runtime_error("Unterminated string");
    }

    static json parse_number(const std::string& s, size_t& idx) {
        size_t start = idx;
        bool is_float = false;
        if (s[idx] == '-') idx++;
        while (idx < s.size() && (s[idx] >= '0' && s[idx] <= '9')) idx++;
        if (idx < s.size() && s[idx] == '.') {
            is_float = true;
            idx++;
            while (idx < s.size() && (s[idx] >= '0' && s[idx] <= '9')) idx++;
        }
        if (idx < s.size() && (s[idx] == 'e' || s[idx] == 'E')) {
            is_float = true;
            idx++;
            if (idx < s.size() && (s[idx] == '+' || s[idx] == '-')) idx++;
            while (idx < s.size() && (s[idx] >= '0' && s[idx] <= '9')) idx++;
        }

        const char* pStart = s.data() + start;
        const char* pEnd = s.data() + idx;

        if (is_float) {
            double val = 0.0;
            auto [ptr, ec] = std::from_chars(pStart, pEnd, val);
            (void)ptr; (void)ec;
            return json(val);
        } else {
            int64_t val = 0;
            auto [ptr, ec] = std::from_chars(pStart, pEnd, val);
            (void)ptr; (void)ec;
            return json(val);
        }
    }

    static json parse_array(const std::string& s, size_t& idx) {
        idx++; // skip '['
        json arr = json::array();
        skip_ws(s, idx);
        if (idx < s.size() && s[idx] == ']') {
            idx++;
            return arr;
        }

        while (idx < s.size()) {
            arr.push_back(parse_value(s, idx));
            skip_ws(s, idx);
            if (idx >= s.size()) break;
            if (s[idx] == ',') {
                idx++;
                skip_ws(s, idx);
            } else if (s[idx] == ']') {
                idx++;
                return arr;
            } else {
                throw std::runtime_error("Expected ',' or ']' in array");
            }
        }
        throw std::runtime_error("Unterminated array");
    }

    static json parse_object(const std::string& s, size_t& idx) {
        idx++; // skip '{'
        json obj = json::object();
        skip_ws(s, idx);
        if (idx < s.size() && s[idx] == '}') {
            idx++;
            return obj;
        }

        while (idx < s.size()) {
            skip_ws(s, idx);
            if (idx >= s.size() || s[idx] != '"') throw std::runtime_error("Expected string key in object");
            std::string key = parse_string(s, idx).get<std::string>();
            skip_ws(s, idx);
            if (idx >= s.size() || s[idx] != ':') throw std::runtime_error("Expected ':' after key in object");
            idx++; // skip ':'
            skip_ws(s, idx);
            json val = parse_value(s, idx);
            obj[key] = std::move(val);

            skip_ws(s, idx);
            if (idx >= s.size()) break;
            if (s[idx] == ',') {
                idx++;
                skip_ws(s, idx);
            } else if (s[idx] == '}') {
                idx++;
                return obj;
            } else {
                throw std::runtime_error("Expected ',' or '}' in object");
            }
        }
        throw std::runtime_error("Unterminated object");
    }

    void dump_internal(std::ostream& os, int indent, int current_indent) const {
        const bool pretty = (indent >= 0);
        const std::string ind_str = pretty ? std::string(current_indent, ' ') : "";
        const std::string next_ind_str = pretty ? std::string(current_indent + indent, ' ') : "";

        switch (m_type) {
            case value_t::null:
                os << "null";
                break;
            case value_t::boolean:
                os << (std::get<boolean_t>(m_value) ? "true" : "false");
                break;
            case value_t::number_integer:
                os << std::get<number_integer_t>(m_value);
                break;
            case value_t::number_unsigned:
                os << std::get<number_unsigned_t>(m_value);
                break;
            case value_t::number_float: {
                double val = std::get<number_float_t>(m_value);
                if (std::isnan(val)) os << "null";
                else if (std::isinf(val)) os << (val > 0 ? "1e9999" : "-1e9999");
                else {
                    char buf[64];
                    auto [ptr, ec] = std::to_chars(buf, buf + sizeof(buf), val);
                    if (ec == std::errc()) {
                        std::string_view sv(buf, ptr - buf);
                        os << sv;
                        if (sv.find('.') == std::string_view::npos && sv.find('e') == std::string_view::npos && sv.find('E') == std::string_view::npos) {
                            os << ".0";
                        }
                    } else {
                        os << "0.0";
                    }
                }
                break;
            }
            case value_t::string: {
                os << '"';
                for (char c : std::get<string_t>(m_value)) {
                    switch (c) {
                        case '"': os << "\\\""; break;
                        case '\\': os << "\\\\"; break;
                        case '\b': os << "\\b"; break;
                        case '\f': os << "\\f"; break;
                        case '\n': os << "\\n"; break;
                        case '\r': os << "\\r"; break;
                        case '\t': os << "\\t"; break;
                        default:
                            if (static_cast<unsigned char>(c) < 0x20) {
                                char buf[8];
                                snprintf(buf, sizeof(buf), "\\u%04x", static_cast<unsigned char>(c));
                                os << buf;
                            } else {
                                os << c;
                            }
                            break;
                    }
                }
                os << '"';
                break;
            }
            case value_t::array: {
                const auto& arr = std::get<array_t>(m_value);
                if (arr.empty()) {
                    os << "[]";
                    break;
                }
                os << '[';
                if (pretty) os << '\n';
                for (size_t i = 0; i < arr.size(); ++i) {
                    if (pretty) os << next_ind_str;
                    arr[i].dump_internal(os, indent, current_indent + indent);
                    if (i + 1 < arr.size()) os << ',';
                    if (pretty) os << '\n';
                }
                if (pretty) os << ind_str;
                os << ']';
                break;
            }
            case value_t::object: {
                const auto& obj = std::get<object_t>(m_value);
                if (obj.empty()) {
                    os << "{}";
                    break;
                }
                os << '{';
                if (pretty) os << '\n';
                size_t i = 0;
                for (const auto& [k, v] : obj) {
                    if (pretty) os << next_ind_str;
                    os << '"' << k << "\":";
                    if (pretty) os << ' ';
                    v.dump_internal(os, indent, current_indent + indent);
                    if (i + 1 < obj.size()) os << ',';
                    if (pretty) os << '\n';
                    i++;
                }
                if (pretty) os << ind_str;
                os << '}';
                break;
            }
            default:
                os << "null";
                break;
        }
    }
};

} // namespace nlohmann
