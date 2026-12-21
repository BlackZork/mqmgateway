#include <catch2/catch_all.hpp>

#include <string>

#include "libmodmqttconv/converterplugin.hpp"
#include "libmodmqttconv/convexception.hpp"

#include "plugin_utils.hpp"
#include "testnumbers.hpp"

TEST_CASE("std bcd16 converter") {
    PluginLoader loader("../stdconv/stdconv.so");

    std::shared_ptr<DataConverter> conv(loader.getConverter("bcd16"));
    ConverterArgValues args(conv->getArgs());

    SECTION("should read") {
        SECTION("four BCD digits from a single register") {
            conv->setArgValues(args);
            MqttValue output = conv->toMqtt(ModbusRegisters(TestNumbers::BCD::AB_as_bcd));

            REQUIRE(output.getInt() == TestNumbers::BCD::AB);
        }

        SECTION("four BCD digits from a byte swapped register") {
            args.setArgValue(ConverterArg::sSwapBytesArgName, "true");
            conv->setArgValues(args);
            MqttValue output = conv->toMqtt(ModbusRegisters(TestNumbers::BCD::BA_as_bcd));

            REQUIRE(output.getInt() == TestNumbers::BCD::AB);
        }

        SECTION("both edges of the BCD range") {
            conv->setArgValues(args);

            REQUIRE(conv->toMqtt(ModbusRegisters(0x0000)).getInt() == 0);
            REQUIRE(conv->toMqtt(ModbusRegisters(TestNumbers::BCD::MAX_as_bcd)).getInt() == TestNumbers::BCD::MAX);
        }
    }

    SECTION("should not read") {
        SECTION("a register that is not BCD") {
            conv->setArgValues(args);

            REQUIRE_THROWS_AS(conv->toMqtt(ModbusRegisters(TestNumbers::BCD::INVALID_BCD)), ConvException);
        }

        SECTION("a byte swapped register that is not BCD") {
            args.setArgValue(ConverterArg::sSwapBytesArgName, "true");
            conv->setArgValues(args);

            REQUIRE_THROWS_AS(conv->toMqtt(ModbusRegisters(TestNumbers::BCD::INVALID_BCD)), ConvException);
        }

        SECTION("any register count other than one") {
            conv->setArgValues(args);

            REQUIRE_THROWS_AS(conv->toMqtt(ModbusRegisters({TestNumbers::BCD::AB_as_bcd, TestNumbers::BCD::AB_as_bcd})), ConvException);
        }
    }

    SECTION("should write") {
        MqttValue input = MqttValue::fromInt(TestNumbers::BCD::AB);

        SECTION("a value as four BCD digits") {
            conv->setArgValues(args);
            ModbusRegisters output = conv->toModbus(input, 1);

            REQUIRE(output.values() == std::vector<uint16_t>({TestNumbers::BCD::AB_as_bcd}));
        }

        SECTION("a value as four BCD digits byte swapped") {
            args.setArgValue(ConverterArg::sSwapBytesArgName, "true");
            conv->setArgValues(args);
            ModbusRegisters output = conv->toModbus(input, 1);

            REQUIRE(output.values() == std::vector<uint16_t>({TestNumbers::BCD::BA_as_bcd}));
        }

        // a command payload arrives as text
        SECTION("a text payload") {
            const std::string payload = std::to_string(TestNumbers::BCD::AB);
            conv->setArgValues(args);
            ModbusRegisters output = conv->toModbus(MqttValue::fromBinary(payload.c_str(), payload.size()), 1);

            REQUIRE(output.values() == std::vector<uint16_t>({TestNumbers::BCD::AB_as_bcd}));
        }
    }

    SECTION("should not write") {
        SECTION("a value above 9999") {
            conv->setArgValues(args);

            REQUIRE_THROWS_AS(conv->toModbus(MqttValue::fromInt(TestNumbers::BCD::TOO_LARGE_INT), 1), ConvException);
        }

        SECTION("a negative value") {
            conv->setArgValues(args);

            REQUIRE_THROWS_AS(conv->toModbus(MqttValue::fromInt(TestNumbers::BCD::NEGATIVE_INT), 1), ConvException);
        }

        SECTION("to any register count other than one") {
            conv->setArgValues(args);

            REQUIRE_THROWS_AS(conv->toModbus(MqttValue::fromInt(TestNumbers::BCD::AB), 2), ConvException);
        }
    }
}
