#pragma once

#include <cmath>
#include <charconv>
#include <cfloat>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <sstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>
#include "convexception.hpp"

class MqttValue {
    public:
        /**
         * Types of source for mqtt value
         * */
        typedef enum {
            INT = 0,
            DOUBLE = 1,
            BINARY = 2,
            INT64 = 3,
            UINT64 = 4,
            FLOAT64 = 5
        } SourceType;

        static constexpr int NO_PRECISION = -1;

        /**
         * A floating point value that turned out to be a whole number small
         * enough for an integer type. There is no invalid state: a value with a
         * fractional part, one outside both integer ranges, or one that does not
         * come from a floating point source yields an empty optional instead.
         *
         * isSigned() selects which accessor is valid; taking the other one is a
         * usage error, not a conversion failure, so it throws std::logic_error.
         */
        class IntegralValue {
            public:
                static IntegralValue fromInt64(int64_t pVal) {
                    IntegralValue ret;
                    ret.mSigned = pVal;
                    ret.mIsSigned = true;
                    return ret;
                }

                static IntegralValue fromUInt64(uint64_t pVal) {
                    IntegralValue ret;
                    ret.mUnsigned = pVal;
                    return ret;
                }

                bool isSigned() const { return mIsSigned; }

                int64_t asInt64() const {
                    if (!mIsSigned) {
                        throw std::logic_error("IntegralValue does not hold a signed value");
                    }
                    return mSigned;
                }

                uint64_t asUInt64() const {
                    if (mIsSigned) {
                        throw std::logic_error("IntegralValue does not hold an unsigned value");
                    }
                    return mUnsigned;
                }

                /** Decimal text of whichever value is held. */
                std::string toString() const {
                    return mIsSigned ? std::to_string(asInt64()) : std::to_string(asUInt64());
                }

            private:
                IntegralValue() {}

                bool mIsSigned = false;
                // only the field mIsSigned selects is ever written or read
                union {
                        uint64_t mUnsigned = 0;
                        int64_t mSigned;
                };
        };

        static MqttValue fromInt(int32_t val) {
            return MqttValue(val);
        }

        static MqttValue fromInt64(int64_t val) {
            return MqttValue(val);
        }

        // No matching constructor on purpose: uint64_t is size_t on LP64, so a
        // MqttValue(uint64_t) would make MqttValue(someSizeT) compile there and
        // stay ambiguous on 32-bit targets.
        static MqttValue fromUInt64(uint64_t pVal) {
            MqttValue ret;
            ret.setUInt64(pVal);
            return ret;
        }

        static MqttValue fromDouble(double val, int precision = NO_PRECISION) {
            return MqttValue(val, precision);
        }

        // long double is the widest exact carrier an expression engine can hand
        // over: on amd64/i386 its 64 bit mantissa holds every uint64 exactly,
        // on arm64 113 bits do. On 32-bit arm it is just double, so a converter
        // needing exact 64 bit integers must use fromUInt64/fromInt64 instead.
        static MqttValue fromLongDouble(long double pVal, int pPrecision = NO_PRECISION) {
            MqttValue ret;
            ret.setLongDouble(pVal, pPrecision);
            return ret;
        }

        static MqttValue fromBinary(const void* ptr, size_t size) {
            return MqttValue(ptr, size);
        }

        static MqttValue fromString(const std::string& pVal) {
            return MqttValue(pVal);
        }

        MqttValue() {
            setInt(0);
        }

        MqttValue(int32_t val) {
            setInt(val);
        }

        MqttValue(int64_t val) {
            setInt64(val);
        }

        MqttValue(double val, int precision = NO_PRECISION) {
            setDouble(val, precision);
        }

        MqttValue(const std::string& pVal) {
            setString(pVal.c_str());
        }

        MqttValue(const void* ptr, size_t size){
            mBinaryValue = std::shared_ptr<void>(malloc(size), free);
            memcpy(mBinaryValue.get(), ptr, size);
            mType = SourceType::BINARY;
            mBinarySize = size;
        }

        void setString(const char* val) {
            size_t len = strlen(val);
            mBinaryValue = std::shared_ptr<void>(malloc(len), free);
            memcpy(mBinaryValue.get(), val, len);
            mBinarySize = len;
            mType = SourceType::BINARY;
        }

        void setDouble(double val, int precision) {
            mValue.v_double = val;
            mType = SourceType::DOUBLE;
            mDoublePrecision = precision;
        }

        void setInt(int32_t val) {
            mValue.v_int = val;
            mType = SourceType::INT;
        }

        void setInt64(int64_t val) {
            mValue.v_int64 = val;
            mType = SourceType::INT64;
        }

        void setUInt64(uint64_t pVal) {
            mValue.v_uint64 = pVal;
            mType = SourceType::UINT64;
        }

        void setLongDouble(long double pVal, int pPrecision) {
            mValue.v_ldouble = pVal;
            mType = SourceType::FLOAT64;
            mDoublePrecision = pPrecision;
        }

        void setBinary(const void* ptr, size_t size) {
            mBinaryValue = std::shared_ptr<void>(malloc(size), free);
            memcpy(mBinaryValue.get(), ptr, size);
            mBinarySize = size;
            mType = SourceType::BINARY;
        }

        /**
         * The text of a scalar payload, as the number parsers below read it.
         * A C client may send its string terminator, or a buffer padded with
         * them, and a shell pipeline may append a line end, so trailing NUL
         * bytes and ASCII whitespace around the value are dropped. A NUL
         * followed by anything else is not a terminator: such a payload is
         * rejected rather than read up to the NUL.
         */
        static std::string scalarText(const std::string& pPayload) {
            static const std::string trailing(" \t\r\n\0", 5);
            const size_t last = pPayload.find_last_not_of(trailing);
            if (last == std::string::npos) {
                return std::string();
            }
            if (pPayload.find('\0') < last) {
                throw ConvException("Payload has data after a NUL byte");
            }
            const size_t first = pPayload.find_first_not_of(" \t\r\n");
            return pPayload.substr(first, last - first + 1);
        }

        std::string getString() const {
            switch (mType) {
            case SourceType::BINARY:
                return std::string(static_cast<const char*>(mBinaryValue.get()), mBinarySize);
            case SourceType::INT:
                return std::to_string(mValue.v_int);
            case SourceType::INT64:
                return std::to_string(mValue.v_int64);
            case SourceType::UINT64:
                return std::to_string(mValue.v_uint64);
            case SourceType::DOUBLE:
                return format(mValue.v_double);
            case SourceType::FLOAT64:
                return format(mValue.v_ldouble);
            }
            throw std::logic_error("Unhandled MqttValue source type " + std::to_string(mType));
        }

        double getDouble() const {
            switch (mType) {
            case SourceType::BINARY:
                return parseFloatingPoint<double>(scalarText(getString()), "double");
            case SourceType::INT:
                return mValue.v_int;
            case SourceType::INT64:
                return mValue.v_int64;
            case SourceType::UINT64:
                // every uint64 is within double's range, only precision is lost
                return static_cast<double>(mValue.v_uint64);
            case SourceType::DOUBLE:
                return mValue.v_double;
            case SourceType::FLOAT64:
                return longDoubleToDouble(mValue.v_ldouble);
            }
            throw std::logic_error("Unhandled MqttValue source type " + std::to_string(mType));
        }

        /**
         * The widest exact carrier this platform has. On amd64, i386 and arm64
         * a long double mantissa holds every uint64, so a value that getDouble()
         * would round survives here. On 32-bit arm a long double is just a
         * double, so a caller needing exact 64 bit integers there must use
         * getInt64()/getUInt64() instead.
         *
         * The BINARY arm parses with strtold rather than strtod, which is what
         * makes it exact: a command payload reaches a converter as text, so the
         * rounding getDouble() suffers happens in the parse, not in a cast.
         */
        long double getLongDouble() const {
            switch (mType) {
            case SourceType::BINARY:
                return parseFloatingPoint<long double>(scalarText(getString()), "long double");
            case SourceType::INT:
                return mValue.v_int;
            case SourceType::INT64:
                return mValue.v_int64;
            case SourceType::UINT64:
                return static_cast<long double>(mValue.v_uint64);
            case SourceType::DOUBLE:
                return mValue.v_double;
            case SourceType::FLOAT64:
                return mValue.v_ldouble;
            }
            throw std::logic_error("Unhandled MqttValue source type " + std::to_string(mType));
        }

        /**
         * Integer getters, one per type a converter writes. Each rejects a
         * value that does not fit its type with ConvException, whatever the
         * source type: nothing is wrapped, clamped or cast unchecked. A
         * floating point value loses its fractional part before the check.
         *
         * A text payload is a decimal number, a hexadecimal one after 0x or an
         * octal one after 0o, with an optional sign in front. A leading zero
         * does not select a base: 010 is ten.
         */
        int16_t getInt16() const { return toInteger<int16_t>("int16"); }
        uint16_t getUInt16() const { return toInteger<uint16_t>("uint16"); }
        int32_t getInt32() const { return toInteger<int32_t>("int32"); }
        uint32_t getUInt32() const { return toInteger<uint32_t>("uint32"); }
        int64_t getInt64() const { return toInteger<int64_t>("int64"); }
        uint64_t getUInt64() const { return toInteger<uint64_t>("uint64"); }

        [[deprecated("use getInt32()")]] int32_t getInt() const { return getInt32(); }

        void* getBinaryPtr() const {
            switch(mType) {
                case SourceType::BINARY:
                    return mBinaryValue.get();
                default:
                    return (void*)&mValue;
            }
            return nullptr;
        }

        size_t getBinarySize() const {
            switch (mType) {
            case SourceType::BINARY:
                return mBinarySize;
            case SourceType::INT:
                return sizeof(int32_t);
            case SourceType::DOUBLE:
                return sizeof(double);
            case SourceType::INT64:
                return sizeof(int64_t);
            case SourceType::UINT64:
                return sizeof(uint64_t);
            case SourceType::FLOAT64:
                return sizeof(long double);
            }
            throw std::logic_error("Unhandled MqttValue source type " + std::to_string(mType));
        }

        /**
         * Reports a floating point value that has no fractional part and fits
         * an integer type, so that it can be rendered or serialized without
         * going through a double. pIsSigned selects which output holds it.
         * False for a fractional value, a value outside both ranges, or a
         * source type that is not floating point.
         */
        std::optional<IntegralValue> asIntegral() const {
            switch (mType) {
            case SourceType::DOUBLE:
                return toIntegral(mValue.v_double);
            case SourceType::FLOAT64:
                return toIntegral(mValue.v_ldouble);
            case SourceType::BINARY:
            case SourceType::INT:
            case SourceType::INT64:
            case SourceType::UINT64:
                return std::nullopt;
            }
            throw std::logic_error("Unhandled MqttValue source type " + std::to_string(mType));
        }

        SourceType getSourceType() const { return mType; }
        int getDoublePrecision() const { return mDoublePrecision; }

    private:
        /**
         * Value holders
         * */
        typedef union {
            int64_t v_int64;
            // NOLINTNEXTLINE(readability-identifier-naming) - matches its siblings
            uint64_t v_uint64;
            int32_t v_int;
            double v_double;
            // NOLINTNEXTLINE(readability-identifier-naming) - matches its siblings
            long double v_ldouble;
        } Variant;

        Variant mValue;
        std::shared_ptr<void> mBinaryValue;
        size_t mBinarySize = 0;
        int mDoublePrecision = MqttValue::NO_PRECISION;
        SourceType mType;

        /**
         * Renders a whole value without a fractional part, anything else with
         * mDoublePrecision digits (stream default when no precision is set).
         *
         * The integral shortcuts are range-checked: converting a floating point
         * value that does not fit the target integer type is undefined, and a
         * whole value can easily exceed int64 (std.float32 reading 1e20, say).
         * Bounds are powers of two because those are exact in every floating
         * point format - (T)UINT64_MAX rounds up to 2^64 on a 53 bit mantissa
         * and would let an out-of-range value through.
         *
         * https://stackoverflow.com/questions/33125779/format-double-value-in-c
         */
        template <typename T>
        std::string format(T pValue) const {
            T intpart;
            const bool isWhole = (std::modf(pValue, &intpart) == T(0));

            if (isWhole && mDoublePrecision == NO_PRECISION) {
                const std::optional<IntegralValue> integral = wholeToIntegral(intpart);
                if (integral.has_value()) {
                    return integral->toString();
                }
            }

            std::stringstream sstream;
            sstream.setf(std::ios::fixed);

            if (mDoublePrecision != NO_PRECISION) {
                sstream.precision(mDoublePrecision);
            } else if (isWhole) {
                // too large for the shortcuts above, but still has no fraction
                sstream.precision(0);
            }

            sstream << pValue;
            return sstream.str();
        }

        /**
         * Parses a whole string as a floating point number. strtod and strtold
         * already take the bare non-finite spellings (NaN, Infinity, inf, in
         * any case). A JSON encoder that will not write those bare tokens
         * quotes them instead ("NaN", "Infinity", "-Infinity"), so one pair of
         * surrounding double quotes is accepted as well, but only around a
         * non-finite value: a quoted finite number is still an error.
         */
        template <typename T>
        static T parseFloatingPoint(const std::string& pStrval, const char* pTypeName) {
            T ret;
            if (parseWholeFloatingPoint(pStrval, ret)) {
                return ret;
            }
            if (pStrval.size() > 2 && pStrval.front() == '"' && pStrval.back() == '"') {
                if (parseWholeFloatingPoint(pStrval.substr(1, pStrval.size() - 2), ret) && !std::isfinite(ret)) {
                    return ret;
                }
            }
            throw ConvException(std::string("Cannot convert ") + pStrval + " to " + pTypeName);
        }

        static bool parseWholeFloatingPoint(const std::string& pStrval, double& pOut) {
            char* endptr;
            pOut = std::strtod(pStrval.c_str(), &endptr);
            return endptr != nullptr && endptr != pStrval.c_str() && *endptr == '\0';
        }

        static bool parseWholeFloatingPoint(const std::string& pStrval, long double& pOut) {
            char* endptr;
            pOut = std::strtold(pStrval.c_str(), &endptr);
            return endptr != nullptr && endptr != pStrval.c_str() && *endptr == '\0';
        }

        template <typename T>
        T toInteger(const char* pTypeName) const {
            switch (mType) {
            case SourceType::BINARY:
                return parseInteger<T>(scalarText(getString()), pTypeName);
            case SourceType::INT:
                return narrow<T>(mValue.v_int, pTypeName);
            case SourceType::INT64:
                return narrow<T>(mValue.v_int64, pTypeName);
            case SourceType::UINT64:
                return narrow<T>(mValue.v_uint64, pTypeName);
            case SourceType::DOUBLE:
                return floatToInteger<T>(mValue.v_double, pTypeName);
            case SourceType::FLOAT64:
                return floatToInteger<T>(mValue.v_ldouble, pTypeName);
            }
            throw std::logic_error("Unhandled MqttValue source type " + std::to_string(mType));
        }

        /**
         * Parses a whole string as an integer of type T: decimal, hexadecimal
         * after 0x or octal after 0o, with an optional sign in front.
         *
         * Only the sign and the prefix are read here, because no library
         * function knows this syntax: strtol picking the base itself reads a
         * leading zero as octal and has no 0o. The digits go to
         * std::from_chars, which skips no whitespace, takes a minus only for a
         * signed type and reports a value that does not fit T.
         */
        template <typename T>
        static T parseInteger(const std::string& pStrval, const char* pTypeName) {
            size_t pos = 0;
            bool negative = false;
            if (!pStrval.empty() && (pStrval[0] == '-' || pStrval[0] == '+')) {
                negative = pStrval[0] == '-';
                pos = 1;
            }

            int base = 10;
            if (pStrval.size() >= pos + 2 && pStrval[pos] == '0') {
                const char prefix = pStrval[pos + 1];
                if (prefix == 'x' || prefix == 'X') {
                    base = 16;
                    pos += 2;
                } else if (prefix == 'o' || prefix == 'O') {
                    base = 8;
                    pos += 2;
                }
            }

            // from_chars would take a minus here as the sign, so that a second
            // one, or one after the prefix, has to be turned away first
            if (pos < pStrval.size() && pStrval[pos] == '-') {
                throw ConvException("Cannot convert " + pStrval + " to " + pTypeName);
            }

            const std::string digits = (negative ? "-" : "") + pStrval.substr(pos);
            const char* const last = digits.data() + digits.size();
            T ret{};
            const std::from_chars_result result = std::from_chars(digits.data(), last, ret, base);
            if (result.ec == std::errc::invalid_argument || result.ptr != last) {
                throw ConvException("Cannot convert " + pStrval + " to " + pTypeName);
            }
            if (result.ec == std::errc::result_out_of_range) {
                throw ConvException("Conversion failed, value " + pStrval + " out of " + pTypeName + " range");
            }
            return ret;
        }

        /**
         * Range-checked narrowing of one integer type to another. Each side of
         * a comparison is widened to 64 bits of its own signedness, so that a
         * negative value is never compared as a huge unsigned one.
         */
        template <typename T, typename S>
        static T narrow(S pValue, const char* pTypeName) {
            bool fits;
            if constexpr (std::is_signed<S>::value) {
                if (pValue < 0) {
                    fits = static_cast<int64_t>(pValue) >= static_cast<int64_t>(std::numeric_limits<T>::min());
                } else {
                    fits = static_cast<uint64_t>(pValue) <= static_cast<uint64_t>(std::numeric_limits<T>::max());
                }
            } else {
                fits = static_cast<uint64_t>(pValue) <= static_cast<uint64_t>(std::numeric_limits<T>::max());
            }
            if (!fits) {
                throw ConvException("Conversion failed, value " + std::to_string(pValue) + " out of " + pTypeName + " range");
            }
            return static_cast<T>(pValue);
        }

        /**
         * Splits a whole floating point value into the widest integer type that
         * holds it exactly. Bounds are powers of two because those are exact in
         * every floating point format - (T)UINT64_MAX rounds up to 2^64 on a 53
         * bit mantissa and would let an out-of-range value through, and an
         * out-of-range float to integer conversion is undefined.
         */
        template <typename T>
        static std::optional<IntegralValue> toIntegral(T pValue) {
            T intpart;
            // a fractional value is ordinary data here, not a usage error
            if (std::modf(pValue, &intpart) != T(0)) {
                return std::nullopt;
            }
            return wholeToIntegral(intpart);
        }

        /**
         * Range half of toIntegral, for callers that already know the value has
         * no fractional part and have the whole part at hand. The sign decides
         * the target type, so only one bound needs testing in either branch.
         */
        template <typename T>
        static std::optional<IntegralValue> wholeToIntegral(T pIntpart) {
            if (pIntpart < T(0)) {
                if (pIntpart >= -std::ldexp(T(1), 63)) {
                    return IntegralValue::fromInt64(static_cast<int64_t>(pIntpart));
                }
            } else if (pIntpart < std::ldexp(T(1), 64)) {
                return IntegralValue::fromUInt64(static_cast<uint64_t>(pIntpart));
            }
            return std::nullopt;
        }

        /**
         * Range-checked narrowing of a floating point value, fractional part
         * dropped. Converting one that does not fit the target integer type is
         * undefined, so this throws instead. Bounds are powers of two because
         * those are exact in every floating point format, and the !(a >= b)
         * spelling also rejects NaN, which compares false against everything.
         */
        template <typename T, typename F>
        static T floatToInteger(F pValue, const char* pTypeName) {
            const int bits = std::numeric_limits<T>::digits;
            const F low = std::numeric_limits<T>::is_signed ? -std::ldexp(F(1), bits) : F(0);
            const F whole = std::trunc(pValue);
            if (!(whole >= low) || !(whole < std::ldexp(F(1), bits))) {
                throw ConvException("Conversion failed, value " + plainText(pValue) + " out of " + pTypeName + " range");
            }
            return static_cast<T>(whole);
        }

        /**
         * long double reaches ~1.2e4932 where double stops at ~1.8e308, so the
         * narrowing overflows for values a FLOAT64 can legitimately hold.
         * Infinities and NaN pass through, they exist in double too.
         */
        static double longDoubleToDouble(long double pValue) {
            if (std::isfinite(pValue) && (pValue > static_cast<long double>(DBL_MAX) || pValue < -static_cast<long double>(DBL_MAX))) {
                throw ConvException("Conversion failed, value " + plainText(pValue) + " out of double range");
            }
            return static_cast<double>(pValue);
        }

        template <typename T>
        static std::string plainText(T pValue) {
            std::stringstream sstream;
            sstream << pValue;
            return sstream.str();
        }
};
