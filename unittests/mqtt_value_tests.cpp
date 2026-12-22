#include "catch2/catch_all.hpp"
#include <cfloat>
#include <cmath>
#include <limits>

#include "libmodmqttconv/mqttvalue.hpp"


TEST_CASE("MqttValue::fromDouble should output") {
    SECTION("value without trailing zeroes if there is no fractional part") {
        MqttValue val(MqttValue::fromDouble(1.0));

        std::string strval(val.getString());
        REQUIRE("1" == strval);
    }

    SECTION("value with precision number of zeroes if there is no fractional part") {
        MqttValue val(MqttValue::fromDouble(1.0, 2));

        std::string strval(val.getString());
        REQUIRE("1.00" == strval);
    }

    SECTION("value with default std::precision if there is fractional part") {
        MqttValue val(MqttValue::fromDouble(1.1234));

        std::string strval(val.getString());
        REQUIRE("1.123400" == strval);
    }

    SECTION("value rounded down with forced precision if there is fractional part") {
        MqttValue val(MqttValue::fromDouble(1.1234, 2));

        std::string strval(val.getString());
        REQUIRE("1.12" == strval);
    }

    SECTION("value rouned up with forced precision if there is fractional part") {
        MqttValue val(MqttValue::fromDouble(1.1299, 2));

        std::string strval(val.getString());
        REQUIRE("1.13" == strval);
    }

    SECTION("whole value larger than int64 range without wrapping to a negative") {
        MqttValue val(MqttValue::fromDouble(1e20));

        std::string strval(val.getString());
        REQUIRE("100000000000000000000" == strval);
    }
}

TEST_CASE("MqttValue::setBinary should set") {
    SECTION("binary size to the number of copied bytes") {
        MqttValue val;
        val.setBinary("abc", 3);

        REQUIRE(3 == val.getBinarySize());
        REQUIRE("abc" == val.getString());
    }
}

TEST_CASE("MqttValue::fromString should parse") {
    SECTION("int value in decimal format") {
        MqttValue strval(MqttValue::fromString("10"));

        int intval = strval.getInt32();
        REQUIRE(10 == intval);
    }
    SECTION("int value in hex format") {
        MqttValue strval(MqttValue::fromString("0x10"));

        int intval = strval.getInt32();
        REQUIRE(16 == intval);
    }
    SECTION("int value in octal format") {
        MqttValue strval(MqttValue::fromString("0o10"));

        int intval = strval.getInt32();
        REQUIRE(8 == intval);
    }
    SECTION("int value with a leading zero as decimal") {
        MqttValue strval(MqttValue::fromString("010"));

        int intval = strval.getInt32();
        REQUIRE(10 == intval);
    }
}

TEST_CASE("MqttValue::fromUInt64 should") {
    SECTION("output a value that does not fit int64") {
        MqttValue val(MqttValue::fromUInt64(UINT64_MAX));

        REQUIRE("18446744073709551615" == val.getString());
        REQUIRE(UINT64_MAX == val.getUInt64());
        REQUIRE(MqttValue::SourceType::UINT64 == val.getSourceType());
    }

    SECTION("throw when read as int64 and the value does not fit") {
        MqttValue val(MqttValue::fromUInt64(static_cast<uint64_t>(INT64_MAX) + 1));

        REQUIRE_THROWS_AS(val.getInt64(), ConvException);
    }

    SECTION("read as int64 when the value fits") {
        MqttValue val(MqttValue::fromUInt64(static_cast<uint64_t>(INT64_MAX)));

        REQUIRE(INT64_MAX == val.getInt64());
    }
}

TEST_CASE("MqttValue::getUInt64 should") {
    SECTION("parse a decimal string that does not fit int64") {
        MqttValue val(MqttValue::fromString("18446744073709551615"));

        REQUIRE(UINT64_MAX == val.getUInt64());
    }

    SECTION("reject a negative string instead of wrapping it") {
        MqttValue val(MqttValue::fromString("-1"));

        REQUIRE_THROWS_AS(val.getUInt64(), ConvException);
    }

    SECTION("reject a string that is not a number") {
        MqttValue val(MqttValue::fromString("nope"));

        REQUIRE_THROWS_AS(val.getUInt64(), ConvException);
    }

    SECTION("reject a negative int") {
        MqttValue val(MqttValue::fromInt(-1));

        REQUIRE_THROWS_AS(val.getUInt64(), ConvException);
    }

    SECTION("reject a double outside uint64 range") {
        MqttValue val(MqttValue::fromDouble(-1.0));

        REQUIRE_THROWS_AS(val.getUInt64(), ConvException);
    }
}

TEST_CASE("MqttValue::getLongDouble should") {
#if LDBL_MANT_DIG >= 64
    // 0xA1B2C3D4E5F61728, the four-register pattern the std and expr 64-bit
    // converters are checked against. It needs 64 mantissa bits, so it is the
    // value that separates strtold from strtod.
    const uint64_t exactValue = 11651590505119487784u;

    SECTION("parse a decimal string that a double cannot hold") {
        MqttValue val(MqttValue::fromString("11651590505119487784"));

        REQUIRE(exactValue == static_cast<uint64_t>(val.getLongDouble()));
    }

    SECTION("parse a decimal string that getDouble() rounds") {
        MqttValue val(MqttValue::fromString("11651590505119487784"));

        REQUIRE(exactValue != static_cast<uint64_t>(val.getDouble()));
    }

    SECTION("widen a uint64 that a double cannot hold") {
        MqttValue val(MqttValue::fromUInt64(UINT64_MAX));

        REQUIRE(UINT64_MAX == static_cast<uint64_t>(val.getLongDouble()));
    }
#endif

    SECTION("return a long double source unchanged") {
        const long double val = 1.2345678901234567890L;

        REQUIRE(val == MqttValue::fromLongDouble(val).getLongDouble());
    }

    SECTION("widen an int") {
        REQUIRE(-7.0L == MqttValue::fromInt(-7).getLongDouble());
    }

    SECTION("widen an int64") {
        REQUIRE(static_cast<long double>(INT64_MIN) == MqttValue::fromInt64(INT64_MIN).getLongDouble());
    }

    SECTION("widen a double") {
        REQUIRE(0.5L == MqttValue::fromDouble(0.5).getLongDouble());
    }

    SECTION("reject a string that is not a number") {
        MqttValue val(MqttValue::fromString("nope"));

        REQUIRE_THROWS_AS(val.getLongDouble(), ConvException);
    }

    SECTION("reject a string with trailing characters, as getDouble() does") {
        MqttValue val(MqttValue::fromString("1.5x"));

        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
        REQUIRE_THROWS_AS(val.getLongDouble(), ConvException);
    }
}

TEST_CASE("MqttValue::fromLongDouble should") {
    SECTION("render a whole value as an integer") {
        MqttValue val(MqttValue::fromLongDouble(1.0L));

        REQUIRE("1" == val.getString());
    }

    SECTION("render a fractional value with default precision") {
        MqttValue val(MqttValue::fromLongDouble(1.1234L));

        REQUIRE("1.123400" == val.getString());
    }

    SECTION("render a fractional value with forced precision") {
        MqttValue val(MqttValue::fromLongDouble(1.1299L, 2));

        REQUIRE("1.13" == val.getString());
    }

    SECTION("render the same text as a double holding the same value") {
        REQUIRE(MqttValue::fromDouble(1.0).getString() == MqttValue::fromLongDouble(1.0L).getString());
        REQUIRE(MqttValue::fromDouble(1.1234).getString() == MqttValue::fromLongDouble(1.1234L).getString());
        REQUIRE(MqttValue::fromDouble(-5.0).getString() == MqttValue::fromLongDouble(-5.0L).getString());
        REQUIRE(MqttValue::fromDouble(1e20).getString() == MqttValue::fromLongDouble(1e20L).getString());
    }

#if LDBL_MANT_DIG >= 64
    SECTION("keep every digit of a whole value above 2^53") {
        // exactly representable only because long double has a 64 bit mantissa
        MqttValue val(MqttValue::fromLongDouble(18446744073709551615.0L));

        REQUIRE("18446744073709551615" == val.getString());
    }
#endif
}

TEST_CASE("MqttValue::asIntegral should") {
    SECTION("report a whole positive value as unsigned") {
        const auto integral = MqttValue::fromDouble(42.0).asIntegral();

        REQUIRE(integral.has_value());
        REQUIRE(!integral->isSigned());
        REQUIRE(42 == integral->asUInt64());
    }

    SECTION("report a whole negative value as signed") {
        const auto integral = MqttValue::fromLongDouble(-42.0L).asIntegral();

        REQUIRE(integral.has_value());
        REQUIRE(integral->isSigned());
        REQUIRE(-42 == integral->asInt64());
    }

    SECTION("report a value above int64 range as unsigned") {
        const auto integral =
            MqttValue::fromLongDouble(static_cast<long double>(INT64_MAX) + 1.0L).asIntegral();

        REQUIRE(integral.has_value());
        REQUIRE(!integral->isSigned());
    }

    SECTION("report nothing for a fractional value") {
        REQUIRE(!MqttValue::fromDouble(1.5).asIntegral().has_value());
    }

    SECTION("report nothing for a whole value outside both integer ranges") {
        REQUIRE(!MqttValue::fromDouble(1e20).asIntegral().has_value());
        REQUIRE(!MqttValue::fromDouble(-1e20).asIntegral().has_value());
    }

    SECTION("report nothing for a source type that is not floating point") {
        REQUIRE(!MqttValue::fromUInt64(7).asIntegral().has_value());
        REQUIRE(!MqttValue::fromString("7").asIntegral().has_value());
    }
}

TEST_CASE("MqttValue::IntegralValue should refuse") {
    SECTION("a signed read of an unsigned value") {
        const MqttValue::IntegralValue integral = MqttValue::IntegralValue::fromUInt64(1);

        REQUIRE_THROWS_AS(integral.asInt64(), std::logic_error);
    }

    SECTION("an unsigned read of a signed value") {
        const MqttValue::IntegralValue integral = MqttValue::IntegralValue::fromInt64(-1);

        REQUIRE_THROWS_AS(integral.asUInt64(), std::logic_error);
    }
}

TEST_CASE("MqttValue narrowing accessors should reject") {
    SECTION("an int that does not fit, read from uint64") {
        MqttValue val(MqttValue::fromUInt64(static_cast<uint64_t>(INT32_MAX) + 1));

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
    }

    SECTION("an int that does not fit, read from a long double") {
        MqttValue val(MqttValue::fromLongDouble(1e30L));

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
    }

    SECTION("an int64 that does not fit, read from a long double") {
        MqttValue val(MqttValue::fromLongDouble(1e30L));

        REQUIRE_THROWS_AS(val.getInt64(), ConvException);
    }

#if LDBL_MAX_EXP > DBL_MAX_EXP
    SECTION("a double that does not fit, read from a long double") {
        const long double biggest = std::numeric_limits<long double>::max();
        const MqttValue val = MqttValue::fromLongDouble(biggest);

        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
    }
#endif

    SECTION("a not-a-number that cannot narrow to an int") {
        const long double nan = std::numeric_limits<long double>::quiet_NaN();
        const MqttValue val = MqttValue::fromLongDouble(nan);

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
    }

    SECTION("an int that does not fit, read from a double") {
        const MqttValue val = MqttValue::fromDouble(1e30);

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
    }

    SECTION("an int64 that does not fit, read from a double") {
        const MqttValue val = MqttValue::fromDouble(1e30);

        REQUIRE_THROWS_AS(val.getInt64(), ConvException);
    }

    SECTION("a not-a-number double that cannot narrow to an int") {
        const MqttValue val = MqttValue::fromDouble(std::numeric_limits<double>::quiet_NaN());

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
    }

    SECTION("a not-a-number double that cannot narrow to an int64") {
        const MqttValue val = MqttValue::fromDouble(std::numeric_limits<double>::quiet_NaN());

        REQUIRE_THROWS_AS(val.getInt64(), ConvException);
    }

    SECTION("an infinite double that cannot narrow to an int") {
        const MqttValue val = MqttValue::fromDouble(std::numeric_limits<double>::infinity());

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
    }

    SECTION("an infinite double that cannot narrow to an int64") {
        const MqttValue val = MqttValue::fromDouble(-std::numeric_limits<double>::infinity());

        REQUIRE_THROWS_AS(val.getInt64(), ConvException);
    }
}

TEST_CASE("MqttValue narrowing accessors should accept") {
    SECTION("a uint64 that fits an int") {
        REQUIRE(INT32_MAX == MqttValue::fromUInt64(INT32_MAX).getInt32());
    }

    SECTION("a long double that fits an int") {
        REQUIRE(-7 == MqttValue::fromLongDouble(-7.0L).getInt32());
    }

    SECTION("an infinity, which double can hold too") {
        const long double inf = std::numeric_limits<long double>::infinity();

        REQUIRE(std::isinf(MqttValue::fromLongDouble(inf).getDouble()));
    }
}

TEST_CASE("MqttValue floating point getters should parse") {
    SECTION("a bare NaN") {
        const MqttValue val = MqttValue::fromString("NaN");

        REQUIRE(std::isnan(val.getDouble()));
        REQUIRE(std::isnan(val.getLongDouble()));
    }

    SECTION("a bare -Infinity") {
        const MqttValue val = MqttValue::fromString("-Infinity");

        REQUIRE(val.getDouble() == -std::numeric_limits<double>::infinity());
        REQUIRE(val.getLongDouble() == -std::numeric_limits<long double>::infinity());
    }

    SECTION("a quoted NaN") {
        const MqttValue val = MqttValue::fromString("\"NaN\"");

        REQUIRE(std::isnan(val.getDouble()));
        REQUIRE(std::isnan(val.getLongDouble()));
    }

    SECTION("a quoted Infinity") {
        const MqttValue val = MqttValue::fromString("\"Infinity\"");

        REQUIRE(val.getDouble() == std::numeric_limits<double>::infinity());
        REQUIRE(val.getLongDouble() == std::numeric_limits<long double>::infinity());
    }

    SECTION("a quoted -Infinity") {
        const MqttValue val = MqttValue::fromString("\"-Infinity\"");

        REQUIRE(val.getDouble() == -std::numeric_limits<double>::infinity());
        REQUIRE(val.getLongDouble() == -std::numeric_limits<long double>::infinity());
    }
}

TEST_CASE("MqttValue floating point getters should reject") {
    SECTION("a quoted finite number") {
        const MqttValue val = MqttValue::fromString("\"1.5\"");

        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
        REQUIRE_THROWS_AS(val.getLongDouble(), ConvException);
    }

    SECTION("a null") {
        const MqttValue val = MqttValue::fromString("null");

        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
        REQUIRE_THROWS_AS(val.getLongDouble(), ConvException);
    }

    SECTION("a NaN with an unbalanced quote") {
        const MqttValue val = MqttValue::fromString("\"NaN");

        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
        REQUIRE_THROWS_AS(val.getLongDouble(), ConvException);
    }

    SECTION("a pair of quotes with nothing inside") {
        const MqttValue val = MqttValue::fromString("\"\"");

        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
        REQUIRE_THROWS_AS(val.getLongDouble(), ConvException);
    }
}

static MqttValue
payload(const std::string& pBytes) {
    return MqttValue::fromBinary(pBytes.data(), pBytes.size());
}

TEST_CASE("MqttValue number parsing should accept") {
    SECTION("a trailing line end") {
        REQUIRE(payload("7\n").getInt32() == 7);
        REQUIRE(payload("7\r\n").getInt64() == 7);
        REQUIRE(payload("7\n").getUInt64() == 7);
        REQUIRE(payload("1.5\r\n").getDouble() == 1.5);
        REQUIRE(payload("1.5\n").getLongDouble() == 1.5L);
    }

    SECTION("a trailing string terminator") {
        REQUIRE(payload(std::string("7\0", 2)).getInt32() == 7);
        REQUIRE(payload(std::string("7\0", 2)).getUInt64() == 7);
        REQUIRE(std::isnan(payload(std::string("NaN\0", 4)).getDouble()));
    }

    SECTION("a fixed size buffer padded with terminators") {
        REQUIRE(payload(std::string("7\0\0\0", 4)).getInt64() == 7);
    }

    SECTION("whitespace and a terminator around a quoted NaN") {
        REQUIRE(std::isnan(payload(std::string(" \"NaN\"\n\0", 9)).getDouble()));
        REQUIRE(std::isnan(payload(std::string(" \"NaN\"\n\0", 9)).getLongDouble()));
    }
}

TEST_CASE("MqttValue number parsing should reject") {
    SECTION("an empty payload") {
        const MqttValue val = payload("");

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
        REQUIRE_THROWS_AS(val.getInt64(), ConvException);
        REQUIRE_THROWS_AS(val.getUInt64(), ConvException);
        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
        REQUIRE_THROWS_AS(val.getLongDouble(), ConvException);
    }

    SECTION("a payload of whitespace and terminators only") {
        const MqttValue val = payload(std::string(" \r\n\0", 4));

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
    }

    SECTION("bytes after a string terminator") {
        const MqttValue val = payload(std::string("7\0junk", 6));

        REQUIRE_THROWS_AS(val.getInt32(), ConvException);
        REQUIRE_THROWS_AS(val.getInt64(), ConvException);
        REQUIRE_THROWS_AS(val.getUInt64(), ConvException);
        REQUIRE_THROWS_AS(val.getDouble(), ConvException);
        REQUIRE_THROWS_AS(val.getLongDouble(), ConvException);
    }
}

// static on the primary template is what keeps the specializations local to
// this file: a specialization cannot repeat the keyword
template <typename T>
static T
getInteger(const MqttValue& pValue);

template <>
int16_t
getInteger<int16_t>(const MqttValue& pValue) {
    return pValue.getInt16();
}

template <>
uint16_t
getInteger<uint16_t>(const MqttValue& pValue) {
    return pValue.getUInt16();
}

template <>
int32_t
getInteger<int32_t>(const MqttValue& pValue) {
    return pValue.getInt32();
}

template <>
uint32_t
getInteger<uint32_t>(const MqttValue& pValue) {
    return pValue.getUInt32();
}

static bool
fitsInt32(int64_t pValue) {
    return pValue >= INT32_MIN && pValue <= INT32_MAX;
}

// int64_t holds one step past either edge of these four types, so the edges
// and the steps are computed. The 64 bit getters are spelled out below.
TEMPLATE_TEST_CASE("MqttValue integer getter up to 32 bits should", "", int16_t, uint16_t, int32_t, uint32_t) {
    const int64_t min = std::numeric_limits<TestType>::min();
    const int64_t max = std::numeric_limits<TestType>::max();

    SECTION("read both edges of its range from text and reject one step past them") {
        REQUIRE(getInteger<TestType>(payload(std::to_string(min))) == min);
        REQUIRE(getInteger<TestType>(payload(std::to_string(max))) == max);
        REQUIRE_THROWS_AS(getInteger<TestType>(payload(std::to_string(min - 1))), ConvException);
        REQUIRE_THROWS_AS(getInteger<TestType>(payload(std::to_string(max + 1))), ConvException);
    }

    SECTION("read both edges of its range from an int and reject one step past them") {
        for (const int64_t inside: {min, max}) {
            if (fitsInt32(inside)) {
                REQUIRE(getInteger<TestType>(MqttValue::fromInt(static_cast<int32_t>(inside))) == inside);
            }
        }
        for (const int64_t outside: {min - 1, max + 1}) {
            if (fitsInt32(outside)) {
                REQUIRE_THROWS_AS(getInteger<TestType>(MqttValue::fromInt(static_cast<int32_t>(outside))), ConvException);
            }
        }
    }

    SECTION("read both edges of its range from an int64 and reject one step past them") {
        REQUIRE(getInteger<TestType>(MqttValue::fromInt64(min)) == min);
        REQUIRE(getInteger<TestType>(MqttValue::fromInt64(max)) == max);
        REQUIRE_THROWS_AS(getInteger<TestType>(MqttValue::fromInt64(min - 1)), ConvException);
        REQUIRE_THROWS_AS(getInteger<TestType>(MqttValue::fromInt64(max + 1)), ConvException);
    }

    SECTION("read the upper edge of its range from an uint64 and reject one step past it") {
        REQUIRE(getInteger<TestType>(MqttValue::fromUInt64(0)) == 0);
        REQUIRE(getInteger<TestType>(MqttValue::fromUInt64(static_cast<uint64_t>(max))) == max);
        REQUIRE_THROWS_AS(getInteger<TestType>(MqttValue::fromUInt64(static_cast<uint64_t>(max) + 1)), ConvException);
    }

    SECTION("read both edges of its range from a double and reject one step past them") {
        REQUIRE(getInteger<TestType>(MqttValue::fromDouble(static_cast<double>(min))) == min);
        REQUIRE(getInteger<TestType>(MqttValue::fromDouble(static_cast<double>(max))) == max);
        REQUIRE_THROWS_AS(getInteger<TestType>(MqttValue::fromDouble(static_cast<double>(min - 1))), ConvException);
        REQUIRE_THROWS_AS(getInteger<TestType>(MqttValue::fromDouble(static_cast<double>(max + 1))), ConvException);
    }

    SECTION("read both edges of its range from a long double and reject one step past them") {
        REQUIRE(getInteger<TestType>(MqttValue::fromLongDouble(static_cast<long double>(min))) == min);
        REQUIRE(getInteger<TestType>(MqttValue::fromLongDouble(static_cast<long double>(max))) == max);
        REQUIRE_THROWS_AS(getInteger<TestType>(MqttValue::fromLongDouble(static_cast<long double>(min - 1))), ConvException);
        REQUIRE_THROWS_AS(getInteger<TestType>(MqttValue::fromLongDouble(static_cast<long double>(max + 1))), ConvException);
    }

    SECTION("drop the fractional part of a double before the range check") {
        REQUIRE(getInteger<TestType>(MqttValue::fromDouble(static_cast<double>(max) + 0.5)) == max);
        REQUIRE(getInteger<TestType>(MqttValue::fromDouble(static_cast<double>(min) - 0.5)) == min);
    }

    SECTION("reject text past 32 and 64 bits") {
        REQUIRE_THROWS_AS(getInteger<TestType>(payload("4294967297")), ConvException);
        REQUIRE_THROWS_AS(getInteger<TestType>(payload("-4294967295")), ConvException);
        REQUIRE_THROWS_AS(getInteger<TestType>(payload("99999999999999999999")), ConvException);
        REQUIRE_THROWS_AS(getInteger<TestType>(payload("-99999999999999999999")), ConvException);
    }
}

TEST_CASE("MqttValue::getInt64 should") {
    const double twoTo63 = std::ldexp(1.0, 63);
    const long double longTwoTo63 = std::ldexp(1.0L, 63);

    SECTION("read both edges of its range from text and reject one step past them") {
        REQUIRE(payload("9223372036854775807").getInt64() == INT64_MAX);
        REQUIRE(payload("-9223372036854775808").getInt64() == INT64_MIN);
        REQUIRE_THROWS_AS(payload("9223372036854775808").getInt64(), ConvException);
        REQUIRE_THROWS_AS(payload("-9223372036854775809").getInt64(), ConvException);
    }

    SECTION("reject text past 64 bits") {
        REQUIRE_THROWS_AS(payload("99999999999999999999").getInt64(), ConvException);
        REQUIRE_THROWS_AS(payload("-99999999999999999999").getInt64(), ConvException);
    }

    SECTION("read both edges of an int and of an int64") {
        REQUIRE(MqttValue::fromInt(INT32_MIN).getInt64() == INT32_MIN);
        REQUIRE(MqttValue::fromInt(INT32_MAX).getInt64() == INT32_MAX);
        REQUIRE(MqttValue::fromInt64(INT64_MIN).getInt64() == INT64_MIN);
        REQUIRE(MqttValue::fromInt64(INT64_MAX).getInt64() == INT64_MAX);
    }

    SECTION("read the lower edge of its range from a double and reject one step past either edge") {
        REQUIRE(MqttValue::fromDouble(-twoTo63).getInt64() == INT64_MIN);
        REQUIRE_THROWS_AS(MqttValue::fromDouble(std::nextafter(-twoTo63, -HUGE_VAL)).getInt64(), ConvException);
        REQUIRE_THROWS_AS(MqttValue::fromDouble(twoTo63).getInt64(), ConvException);
    }

    SECTION("read the lower edge of its range from a long double and reject one step past either edge") {
        // A quad precision long double steps by a fraction here, which the
        // getter drops; floor takes it to the first whole number past the edge.
        const long double below = std::floor(std::nextafter(-longTwoTo63, -HUGE_VALL));

        REQUIRE(MqttValue::fromLongDouble(-longTwoTo63).getInt64() == INT64_MIN);
        REQUIRE(below < -longTwoTo63);
        REQUIRE_THROWS_AS(MqttValue::fromLongDouble(below).getInt64(), ConvException);
        REQUIRE_THROWS_AS(MqttValue::fromLongDouble(longTwoTo63).getInt64(), ConvException);
    }
}

TEST_CASE("MqttValue::getUInt64 should also") {
    const double twoTo64 = std::ldexp(1.0, 64);
    const long double longTwoTo64 = std::ldexp(1.0L, 64);

    SECTION("read both edges of its range from text and reject one step past them") {
        REQUIRE(payload("0").getUInt64() == 0);
        REQUIRE(payload("18446744073709551615").getUInt64() == UINT64_MAX);
        REQUIRE_THROWS_AS(payload("-1").getUInt64(), ConvException);
        REQUIRE_THROWS_AS(payload("18446744073709551616").getUInt64(), ConvException);
    }

    SECTION("read an int and an int64 that are not negative and reject one step below zero") {
        REQUIRE(MqttValue::fromInt(0).getUInt64() == 0);
        REQUIRE(MqttValue::fromInt(INT32_MAX).getUInt64() == INT32_MAX);
        REQUIRE(MqttValue::fromInt64(INT64_MAX).getUInt64() == static_cast<uint64_t>(INT64_MAX));
        REQUIRE_THROWS_AS(MqttValue::fromInt(-1).getUInt64(), ConvException);
        REQUIRE_THROWS_AS(MqttValue::fromInt64(-1).getUInt64(), ConvException);
        REQUIRE_THROWS_AS(MqttValue::fromInt64(INT64_MIN).getUInt64(), ConvException);
    }

    SECTION("read the largest double below its upper edge and reject one step past either edge") {
        const double largest = std::nextafter(twoTo64, 0.0);

        REQUIRE(MqttValue::fromDouble(0.0).getUInt64() == 0);
        REQUIRE(MqttValue::fromDouble(largest).getUInt64() == static_cast<uint64_t>(largest));
        REQUIRE_THROWS_AS(MqttValue::fromDouble(-1.0).getUInt64(), ConvException);
        REQUIRE_THROWS_AS(MqttValue::fromDouble(twoTo64).getUInt64(), ConvException);
    }

    SECTION("read the largest long double below its upper edge and reject one step past either edge") {
        const long double largest = std::nextafter(longTwoTo64, 0.0L);

        REQUIRE(MqttValue::fromLongDouble(largest).getUInt64() == static_cast<uint64_t>(largest));
        REQUIRE_THROWS_AS(MqttValue::fromLongDouble(-1.0L).getUInt64(), ConvException);
        REQUIRE_THROWS_AS(MqttValue::fromLongDouble(longTwoTo64).getUInt64(), ConvException);
    }
}

TEST_CASE("MqttValue integer text should be read") {
    SECTION("as hexadecimal after 0x") {
        REQUIRE(payload("0x10").getInt32() == 16);
        REQUIRE(payload("0X1f").getInt64() == 31);
        REQUIRE(payload("0xffff").getUInt16() == UINT16_MAX);
        REQUIRE(payload("0xFFFFFFFF").getUInt32() == UINT32_MAX);
        REQUIRE(payload("0xFFFFFFFFFFFFFFFF").getUInt64() == UINT64_MAX);
    }

    SECTION("as octal after 0o") {
        REQUIRE(payload("0o10").getInt32() == 8);
        REQUIRE(payload("0O17").getInt64() == 15);
        REQUIRE(payload("0o177777").getUInt16() == UINT16_MAX);
    }

    SECTION("as decimal when it only has leading zeroes") {
        REQUIRE(payload("010").getInt16() == 10);
        REQUIRE(payload("010").getInt32() == 10);
        REQUIRE(payload("010").getInt64() == 10);
        REQUIRE(payload("0010").getUInt64() == 10);
    }

    SECTION("with a sign in front of the digits or of the prefix") {
        REQUIRE(payload("+7").getInt32() == 7);
        REQUIRE(payload("+7").getUInt64() == 7);
        REQUIRE(payload("-0x10").getInt32() == -16);
        REQUIRE(payload("-0x8000").getInt16() == INT16_MIN);
        REQUIRE(payload("-0").getInt16() == 0);
    }
}

TEST_CASE("MqttValue integer text should be rejected") {
    SECTION("when it does not fit the type in the base it is written in") {
        REQUIRE_THROWS_AS(payload("0x10000").getUInt16(), ConvException);
        REQUIRE_THROWS_AS(payload("0x80000000").getInt32(), ConvException);
        REQUIRE_THROWS_AS(payload("0x10000000000000000").getUInt64(), ConvException);
    }

    SECTION("when it has a minus sign and the type is unsigned") {
        REQUIRE_THROWS_AS(payload("-0").getUInt16(), ConvException);
        REQUIRE_THROWS_AS(payload("-1").getUInt32(), ConvException);
        REQUIRE_THROWS_AS(payload("-0x1").getUInt64(), ConvException);
    }

    SECTION("when it is not a whole number in one of the three bases") {
        const std::string malformed = GENERATE("0x", "0o", "0x0x1", "0o8", "0b1", "--1", "+-1", "0x-1", "-", "+", "1 2", "1.5", "1e3", "12abc");
        CAPTURE(malformed);

        REQUIRE_THROWS_AS(payload(malformed).getInt16(), ConvException);
        REQUIRE_THROWS_AS(payload(malformed).getUInt16(), ConvException);
        REQUIRE_THROWS_AS(payload(malformed).getInt32(), ConvException);
        REQUIRE_THROWS_AS(payload(malformed).getUInt32(), ConvException);
        REQUIRE_THROWS_AS(payload(malformed).getInt64(), ConvException);
        REQUIRE_THROWS_AS(payload(malformed).getUInt64(), ConvException);
    }
}
