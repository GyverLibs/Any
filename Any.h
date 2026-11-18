#pragma once
#include <Arduino.h>

// [src -> dest]
// String -> Str / String
// FStr (null-terminated) -> Str / String
// CStr, Str (null-terminated) -> Str / String
// Bool -> Bool / Int / Uint
// Float -> Float / Int / Uint
// Int, Uint -> Bool / Float / Int / Uint
// Bin -> Bin

enum class AType : uint8_t {
    None,
    Bool,
    Int,
    Uint,
    Float,
    Str,
    CStr,
    String,
    FStr,
    Bin,
};

class Any {
   public:
    Any(Any&& other) : _p(other._p), _size(other._size), _type(other._type) {
        if (other._p == &other._l) {
            memcpy(&_l, &other._l, other._size + (other._type == AType::CStr));
            _p = &_l;
        } else {
            _cap = other._cap;
        }

        other._p = nullptr;
        other._cap = 0;
        other._size = 0;
        other._type = AType::None;
    }
    Any(const Any&) = delete;
    Any& operator=(Any&&) = delete;

    // MARK: ctr

    Any() {}
    Any(nullptr_t) {}
    Any(AType type, const void* p, uint16_t size = 0) : _p(p), _size(p ? size : 0), _type(p ? type : AType::None) {}

    template <typename T>
    static Any bin(T* p) { return bin(p, sizeof(T)); }
    static Any bin(void* p, uint16_t size) { return Any(AType::Bin, p, size); }

    Any(String* p) : _p(p), _type(p ? AType::String : AType::None) {}
    Any(const String& s) : Any(s.c_str(), s.length()) {}

    Any(const char* p) : Any(p, p ? strlen(p) : 0) {}
    Any(const char* p, uint16_t len) : Any(AType::CStr, p, len) {}  // len не считая \0

    Any(const __FlashStringHelper* p) : Any(AType::FStr, p, p ? strlen_P((PGM_P)p) : 0) {}
    Any(PGM_P p, uint16_t len, bool pgm) : Any(pgm ? AType::FStr : AType::CStr, p, len) {}  // len не считая \0

    template <size_t N>
    Any(char (&arr)[N]) : Any(arr, N, strnlen(arr, N)) {}
    Any(char* p, size_t cap, uint16_t len) : Any(AType::Str, p, len) { _cap = cap; }  // len не считая \0

    Any(bool* p) : Any(AType::Bool, p, sizeof(bool)) {}
    Any(signed char* p) : Any(AType::Int, p, sizeof(char)) {}
    Any(unsigned char* p) : Any(AType::Uint, p, sizeof(unsigned char)) {}
    Any(short* p) : Any(AType::Int, p, sizeof(short)) {}
    Any(unsigned short* p) : Any(AType::Uint, p, sizeof(unsigned short)) {}
    Any(int* p) : Any(AType::Int, p, sizeof(int)) {}
    Any(unsigned int* p) : Any(AType::Uint, p, sizeof(unsigned int)) {}
    Any(long* p) : Any(AType::Int, p, sizeof(long)) {}
    Any(unsigned long* p) : Any(AType::Uint, p, sizeof(unsigned long)) {}
    Any(long long* p) : Any(AType::Int, p, sizeof(long long)) {}
    Any(unsigned long long* p) : Any(AType::Uint, p, sizeof(unsigned long long)) {}
    Any(float* p) : Any(AType::Float, p, sizeof(float)) {}

    Any(bool v) : Any(&_b) { _b = v; }
    Any(char v) : Any(&_c, 1) { _us = uint8_t(v); }  // terminate
    Any(signed char v) : Any(&_sc) { _sc = v; }
    Any(unsigned char v) : Any(&_uc) { _uc = v; }
    Any(short v) : Any(&_s) { _s = v; }
    Any(unsigned short v) : Any(&_us) { _us = v; }
    Any(int v) : Any(&_i) { _i = v; }
    Any(unsigned int v) : Any(&_ui) { _ui = v; }
    Any(long v) : Any(&_l) { _l = v; }
    Any(unsigned long v) : Any(&_ul) { _ul = v; }
    Any(float v) : Any(&_f) { _f = v; }
    Any(double v) : Any(float(v)) {}

    // MARK: func

    // валидность
    explicit operator bool() const {
        return _p && _type != AType::None;
    }

    // длина строк, размер int и bin
    uint16_t size() const {
        return (_type == AType::String) ? (_p ? ((String*)_p)->length() : 0) : _size;
    }

    // тип
    AType type() const {
        return _type;
    }

    // RAM-строка
    bool isStr() const {
        return _type == AType::String || _type == AType::Str || _type == AType::CStr;
    }

    // строка терминирована
    bool isTerminated() const {
        if (_type == AType::Str) return _size < _cap && ((const char*)_p)[_size] == 0;
        return _type == AType::String || _type == AType::CStr;
    }

    // число
    bool isInt() const {
        return _type == AType::Int || _type == AType::Uint;
    }

    // указатель на данные
    const void* data() const {
        return (_type == AType::String && _p) ? ((String*)_p)->c_str() : _p;
    }

    // MARK: convert

    // записать в
    bool writeTo(Any& dst) const {
        if (!_p || !dst._p) return false;
        switch (_type) {
            case AType::String:
                switch (dst._type) {
                    case AType::Str:
                        return strToStr(data(), size(), false, (char*)dst._p, dst._cap, dst._size);

                    case AType::String:
                        *(String*)dst._p = *(String*)_p;
                        return true;

                    default:
                        return false;
                }

            case AType::FStr:
                switch (dst._type) {
                    case AType::Str:
                        return strToStr(_p, _size, true, (char*)dst._p, dst._cap, dst._size);

                    case AType::String:
                        *(String*)dst._p = (const __FlashStringHelper*)_p;
                        return true;

                    default:
                        return false;
                }

            case AType::Str:
            case AType::CStr:
                switch (dst._type) {
                    case AType::Str:
                        return strToStr(_p, _size, false, (char*)dst._p, dst._cap, dst._size);

                    case AType::String: {
                        if (!isTerminated()) return false;
                        *(String*)dst._p = (const char*)_p;
                        return true;
                    }

                    default:
                        return false;
                }

            case AType::Bool:
                switch (dst._type) {
                    case AType::Bool:
                        *(bool*)dst._p = bool(*(bool*)_p);
                        return true;

                    case AType::Int:
                    case AType::Uint:
                        intToInt(_p, 1, false, (void*)dst._p, dst._size);
                        return true;

                    default:
                        return false;
                }

            case AType::Float:
                switch (dst._type) {
                    case AType::Float:
                        memcpy((void*)dst._p, _p, sizeof(float));
                        return true;

                    case AType::Int:
                    case AType::Uint: {
                        float f;
                        memcpy(&f, _p, sizeof(f));
                        int32_t v = int32_t(f);
                        intToInt(&v, sizeof(v), true, (void*)dst._p, dst._size);
                        return true;
                    }

                    default:
                        return false;
                }

            case AType::Int:
            case AType::Uint:
                switch (dst._type) {
                    case AType::Bool: {
                        bool v = false;
                        for (uint16_t i = 0; i < _size; i++) v |= ((uint8_t*)_p)[i];
                        *(bool*)dst._p = v;
                        return true;
                    }

                    case AType::Float: {
                        float f = (_type == AType::Int) ? float(toInt()) : float(toUint());
                        // float f = (_type == AType::Int) ? float(toInt64()) : float(toUint64());
                        memcpy((void*)dst._p, &f, sizeof(f));
                        return true;
                    }

                    case AType::Int:
                    case AType::Uint:
                        intToInt(_p, _size, _type == AType::Int, (void*)dst._p, dst._size);
                        return true;

                    default:
                        return false;
                }

            case AType::Bin:
                if (dst._type != AType::Bin || dst._size != _size) return false;
                memcpy((void*)dst._p, _p, _size);
                return true;

            default:
                return false;
        }
    }

    // Записать в совместимый базовый тип:
    // Str/CStr -> Str/String, Int/Uint -> Int/Uint, остальные без преобразования
    bool writeToSame(Any& dst) const {
        if (!_p || !dst._p) return false;
        switch (_type) {
            case AType::Int:
            case AType::Uint:
                if (!dst.isInt()) return false;
                intToInt(_p, _size, _type == AType::Int, (void*)dst._p, dst._size);
                return true;

            case AType::Str:
            case AType::CStr:
                if (dst._type == AType::Str) {
                    return strToStr(_p, _size, false, (char*)dst._p, dst._cap, dst._size);
                }
                if (dst._type == AType::String) {
                    if (!isTerminated()) return false;
                    *(String*)dst._p = (const char*)_p;
                    return true;
                }
                return false;

            case AType::Bool:
            case AType::Float:
            case AType::Bin:
                if (_type != dst._type || _size != dst._size) return false;
                memcpy((void*)dst._p, _p, _size);
                return true;

            default:
                return false;
        }
    }
    bool writeToSame(Any&& dst) const {
        return writeToSame(dst);
    }

    // прочитать в совместимый базовый тип
    bool readFromSame(const Any& src) {
        return src.writeToSame(*this);
    }

    // прочитать из строки (в Str/String/Int/Uint/Float)
    bool readFromStr(const char* s) {
        if (!s || !_p) return false;

        switch (_type) {
            case AType::Int:
            case AType::Uint: {
                uint32_t v;
                bool neg = parseSign(s);
                if (!parseDec(s, v) || *s) return false;
                if (_type == AType::Uint && neg) return false;

                if (neg) v = 0u - v;

                intToIntN(&v, sizeof(v), neg, (void*)_p, _size);
                return true;
            }

            case AType::Float: {
                float v;
                if (!parseFloat(s, v)) return false;

                memcpy((void*)_p, &v, sizeof(v));
                return true;
            }

            case AType::Str:
                return strToStr(s, strlen(s), false, (char*)_p, _cap, _size);

            case AType::String:
                *(String*)_p = s;
                return true;

            default:
                return false;
        }
    }

    // прочитать из
    bool readFrom(const Any& src) {
        return src.writeTo(*this);
    }

    // MARK: export

    // напечатать в (целые до 32 бит)
    void printTo(Print& p) const {
        switch (_type) {
            case AType::Str:
            case AType::CStr:
            case AType::String:
                p.write((const char*)data(), size());
                break;

            case AType::FStr:
                p.print((const __FlashStringHelper*)_p);
                break;

            case AType::Bool:
                p.print(*(bool*)_p);
                break;

            case AType::Float:
                p.print(*(float*)_p);
                break;

            case AType::Bin:
                for (uint16_t i = 0; i < _size; i++) {
                    if (i) p.print(' ');
                    uint8_t v = ((uint8_t*)_p)[i];
                    if (v < 0x10) p.print('0');
                    p.print(v, HEX);
                }
                break;

            case AType::Int:
                p.print(toInt());
                break;

            case AType::Uint:
                p.print(toUint());
                break;

            default:
                break;
        }
    }

    // в String-строку (целые до 32 бит)
    String toString() const {
        switch (_type) {
            case AType::Str:
            case AType::CStr: return isTerminated() ? String((const char*)_p) : String();
            case AType::String: return *(String*)_p;
            case AType::FStr: return String((const __FlashStringHelper*)_p);
            case AType::Bool: return String(*(bool*)_p);
            case AType::Float: return String(*(float*)_p);
            case AType::Int: return String(toInt());
            case AType::Uint: return String(toUint());
            default: return String();
        }
    }

    // Получить нуль-терминированную RAM-строку.
    const char* c_str() const {
        switch (_type) {
            case AType::Str: return isTerminated() ? (const char*)_p : "";
            case AType::CStr: return (const char*)_p;
            case AType::String: return ((String*)_p)->c_str();
            default: return "";
        }
    }

    // получить как int (для числовых типов)
    int32_t toInt() const {
        switch (_type) {
            case AType::Int:
                switch (_size) {
                    case 1: return *(int8_t*)_p;
                    case 2: return *(int16_t*)_p;
                    case 4: return *(int32_t*)_p;
                    default: return 0;
                }

            case AType::Uint:
                switch (_size) {
                    case 1: return *(uint8_t*)_p;
                    case 2: return *(uint16_t*)_p;
                    case 4: return *(uint32_t*)_p;
                    default: return 0;
                }

            case AType::Bool: return *(bool*)_p;
            case AType::Float: return *(float*)_p;
            default: return 0;
        }
    }

    // получить как int64 (для числовых типов)
    int64_t toInt64() const {
        if (_size != 8) {
            if (_type == AType::Uint) return int64_t(toUint());
            if (_type == AType::Float) return int64_t(*(float*)_p);
            return toInt();
        }
        switch (_type) {
            case AType::Int: return _read<int64_t>();
            case AType::Uint: return _read<uint64_t>();
            default: return 0;
        }
    }

    // получить как uint (для числовых типов)
    uint32_t toUint() const {
        return toInt();
    }

    // получить как uint64 (для числовых типов)
    uint64_t toUint64() const {
        if (_size != 8) {
            if (_type == AType::Int) return uint64_t(toInt());
            if (_type == AType::Float) return uint64_t(*(float*)_p);
            return toUint();
        }
        if (_type == AType::Uint) return _read<uint64_t>();
        if (_type == AType::Int) return uint64_t(_read<int64_t>());
        return 0;
    }

    // получить как float (для числовых типов)
    float toFloat() const {
        switch (_type) {
            case AType::Float: return *(float*)_p;
            case AType::Uint: return float(toUint());
            default: return toInt();
        }
    }

    // MARK: utils
    static bool strToStr(const void* src, uint16_t size, bool pgm, char* dst, size_t cap, uint16_t& wrote) {
        wrote = 0;
        if (!dst || !cap || !src) return false;

        wrote = size < cap ? size : uint16_t(cap - 1);
        if (wrote) pgm ? memcpy_P(dst, src, wrote) : memcpy(dst, src, wrote);
        dst[wrote] = 0;
        return wrote == size;
    }

    static void intToInt(const void* src, uint8_t slen, bool is_signed, void* dst, uint8_t dlen) {
        bool neg = slen && is_signed && (((const uint8_t*)src)[slen - 1] & 0x80);
        intToIntN(src, slen, neg, dst, dlen);
    }

    static void intToIntN(const void* src, uint8_t slen, bool neg, void* dst, uint8_t dlen) {
        memset(dst, neg ? 0xFF : 0x00, dlen);
        memcpy(dst, src, slen < dlen ? slen : dlen);
    }

    static bool parseSign(const char*& s) {
        bool neg = *s == '-';
        if (neg || *s == '+') ++s;
        return neg;
    }

    static uint8_t parseDec(const char*& s, uint32_t& v) {
        uint8_t n = 0;
        v = 0;

        while (*s >= '0' && *s <= '9') {
            v = v * 10 + (*s++ - '0');
            if (n != 0xFF) ++n;
        }

        return n;
    }

    static bool parseFloat(const char* s, float& v) {
        uint32_t whole;
        bool neg = parseSign(s);
        bool digit = parseDec(s, whole);

        v = whole;

        if (*s == '.') {
            ++s;

            uint32_t frac;
            uint8_t n = parseDec(s, frac);

            if (n) {
                digit = true;

                float mul = 1.0f;
                while (n--) mul *= 0.1f;

                v += frac * mul;
            }
        }

        if (!digit || *s) return false;

        if (neg) v = -v;
        return true;
    }

    // MARK: private
   private:
    template <typename T>
    T _read() const {
        T v = T();
        if (_p) memcpy(&v, _p, sizeof(v));
        return v;
    }

    const void* _p = nullptr;
    union {
        size_t _cap = 0;
        bool _b;
        char _c;
        signed char _sc;
        unsigned char _uc;
        short _s;
        unsigned short _us;
        int _i;
        unsigned int _ui;
        long _l;
        unsigned long _ul;
        float _f;
    };
    uint16_t _size = 0;
    AType _type = AType::None;
};
