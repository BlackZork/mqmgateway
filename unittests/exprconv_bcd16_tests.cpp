#include <catch2/catch_all.hpp>
#include "libmodmqttconv/converterplugin.hpp"
#include "libmodmqttsrv/config.hpp"
#include "libmodmqttsrv/dll_import.hpp"

#include "testnumbers.hpp"
#include "plugin_utils.hpp"

#ifdef HAVE_EXPRTK

TEST_CASE("exprtk should read bcd") {
    PluginLoader loader("../exprconv/exprconv.so");

    std::shared_ptr<DataConverter> conv(loader.getConverter("evaluate"));
    ConverterArgValues args(conv->getArgs());


    SECTION("from single register") {
        args.setArgValue("expression", "bcd16(R0)");
        const ModbusRegisters input(TestNumbers::BCD::AB_as_bcd);

        conv->setArgValues(args);
        MqttValue output = conv->toMqtt(input);

        REQUIRE(output.getInt32() == TestNumbers::BCD::AB);
    }

    SECTION("from single register byte swapped") {
        args.setArgValue("expression", "bcd16bs(R0)");
        const ModbusRegisters input(TestNumbers::BCD::BA_as_bcd);

        conv->setArgValues(args);
        MqttValue output = conv->toMqtt(input);

        REQUIRE(output.getInt32() == TestNumbers::BCD::AB);
    }

    SECTION("unless the register is not BCD") {
        args.setArgValue("expression", "bcd16(R0)");
        const ModbusRegisters input(TestNumbers::BCD::INVALID_BCD);

        conv->setArgValues(args);

        REQUIRE_THROWS_AS(conv->toMqtt(input), ConvException);
    }

    SECTION("unless the byte swapped register is not BCD") {
        args.setArgValue("expression", "bcd16bs(R0)");
        const ModbusRegisters input(TestNumbers::BCD::INVALID_BCD);

        conv->setArgValues(args);

        REQUIRE_THROWS_AS(conv->toMqtt(input), ConvException);
    }
}

TEST_CASE("exprtk should write bcd") {
    PluginLoader loader("../exprconv/exprconv.so");

    std::shared_ptr<DataConverter> conv(loader.getConverter("evaluate"));

    MqttValue input = MqttValue::fromInt(TestNumbers::BCD::AB);

    ConverterArgValues args(conv->getArgs());

    SECTION("to single register in AB format") {

        args.setArgValue("expression", "M0");
        args.setArgValue("write_as", "bcd16");

        conv->setArgValues(args);
        const ModbusRegisters converted = conv->toModbus(input, 1);
        const ModbusRegisters expected({TestNumbers::BCD::AB_as_bcd});

        REQUIRE(converted.values() == expected.values());
    }


    SECTION("to single register in BA format") {

        args.setArgValue("expression", "M0");
        args.setArgValue("write_as", "bcd16bs");

        conv->setArgValues(args);
        const ModbusRegisters converted = conv->toModbus(input, 1);
        const ModbusRegisters expected({TestNumbers::BCD::BA_as_bcd});

        REQUIRE(converted.values() == expected.values());
    }

    SECTION("unless value is out-of-range") {

        input = MqttValue::fromInt(TestNumbers::BCD::TOO_LARGE_INT);

        args.setArgValue("expression", "M0");
        args.setArgValue("write_as", "bcd16");

        conv->setArgValues(args);

        REQUIRE_THROWS_AS(conv->toModbus(input, 1), ConvException);
    }

    SECTION("unless value is negative") {

        input = MqttValue::fromInt(TestNumbers::BCD::NEGATIVE_INT);

        args.setArgValue("expression", "M0");
        args.setArgValue("write_as", "bcd16");

        conv->setArgValues(args);

        REQUIRE_THROWS_AS(conv->toModbus(input, 1), ConvException);
    }
}

#endif
