#include <catch2/catch_all.hpp>
#include "log_capture.hpp"
#include "mockedserver.hpp"
#include "yaml_utils.hpp"


TEST_CASE("Write single register") {

TestConfig config(R"(
modbus:
  networks:
    - name: tcptest
      address: localhost
      port: 501
      slaves:
        - address: 1
          delay_before_command: 50ms
mqtt:
  client_id: mqtt_test
  broker:
    host: localhost
  objects:
    - topic: test_switch
      commands:
        - name: set
          register: tcptest.1.2
          register_type: holding
      state:
        register: tcptest.1.2
        register_type: holding
)");

SECTION ("holding type") {
    MockedModMqttServerThread server(config.toString());
    server.setModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::HOLDING, 0);
    server.start();

    server.waitForPublish("test_switch/availability");
    REQUIRE(server.mqttValue("test_switch/availability") == "1");
    server.waitForPublish("test_switch/state");

    server.publish("test_switch/set", "32");

    server.waitForPublish("test_switch/state");
    REQUIRE(server.mqttValue("test_switch/state") == "32");

    server.stop();
    REQUIRE(server.getMockedModbusContext("tcptest").getIssuedWriteCall(1,0).mWriteMode == modmqttd::ModbusWriteMode::AUTO);
}

SECTION ("coil type") {
    MockedModMqttServerThread server(config.toString());
    server.setModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::COIL, 0);
    server.start();

    server.waitForPublish("test_switch/availability");
    REQUIRE(server.mqttValue("test_switch/availability") == "1");
    server.waitForPublish("test_switch/state");

    server.publish("test_switch/set", "1");

    server.waitForPublish("test_switch/state");
    REQUIRE(server.mqttValue("test_switch/state") == "1");

    server.stop();
}

SECTION ("with invalid coil value should not crash server") {
    MockedModMqttServerThread server(config.toString());
    server.setModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::COIL, 0);
    server.start();


    server.waitForPublish("test_switch/availability");
    REQUIRE(server.mqttValue("test_switch/availability") == "1");
    server.waitForPublish("test_switch/state");

    server.publish("test_switch/set", "hello, world!");
    server.publish("test_switch/set", "1");
    server.waitForPublish("test_switch/state");
    REQUIRE(server.mqttValue("test_switch/state") == "1");

    server.stop();
}

SECTION ("with force_multiple_registers on command level should set WriteMode to FORCE_MULTIPLE_REGISTERS") {
    config.mYAML["mqtt"]["objects"][0]["commands"][0]["write_mode"] = "force_multiple_registers";
    MockedModMqttServerThread server(config.toString());
    server.setModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::COIL, 0);
    server.start();

    server.waitForPublish("test_switch/state");
    server.publish("test_switch/set", "1");
    server.waitForPublish("test_switch/state");

    server.stop();

    REQUIRE(server.getMockedModbusContext("tcptest").getIssuedWriteCall(1,0).mWriteMode == modmqttd::ModbusWriteMode::FORCE_MULTIPLE_REGISTERS);
}


SECTION ("with force_multiple_registers on slave level should set WriteMode to FORCE_MULTIPLE_REGISTERS") {
    config.mYAML["modbus"]["networks"][0]["slaves"][0]["write_mode"] = "force_multiple_registers";
    MockedModMqttServerThread server(config.toString());
    server.setModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::COIL, 0);
    server.start();

    server.waitForPublish("test_switch/state");
    server.publish("test_switch/set", "1");
    server.waitForPublish("test_switch/state");

    server.stop();

    REQUIRE(server.getMockedModbusContext("tcptest").getIssuedWriteCall(1,0).mWriteMode == modmqttd::ModbusWriteMode::FORCE_MULTIPLE_REGISTERS);
}


} //CASE


TEST_CASE ("Command topic") {

TestConfig config(R"(
modbus:
  networks:
    - name: tcptest
      address: localhost
      port: 501
mqtt:
  client_id: mqtt_test
  broker:
    host: localhost
  objects:
    - topic: some/subpath/test_switch
      commands:
        - name: set
          register: tcptest.1.2
          register_type: holding
      state:
        register: tcptest.1.2
        register_type: holding
)");

SECTION("with subpath should map to valid object") {
    MockedModMqttServerThread server(config.toString());
    server.setModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::HOLDING, 0);
    server.start();

    server.waitForPublish("some/subpath/test_switch/availability");
    REQUIRE(server.mqttValue("some/subpath/test_switch/availability") == "1");
    server.waitForPublish("some/subpath/test_switch/state");

    server.publish("some/subpath/test_switch/set", "32");

    server.waitForPublish("some/subpath/test_switch/state");
    REQUIRE(server.mqttValue("some/subpath/test_switch/state") == "32");

    server.stop();
}

SECTION("with path in command name should map to valid object") {
    config.mYAML["mqtt"]["objects"][0]["commands"][0]["name"] = "command/set";

    MockedModMqttServerThread server(config.toString());
    server.setModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::HOLDING, 0);
    server.start();

    server.waitForPublish("some/subpath/test_switch/availability");
    REQUIRE(server.mqttValue("some/subpath/test_switch/availability") == "1");
    server.waitForPublish("some/subpath/test_switch/state");

    server.publish("some/subpath/test_switch/command/set", "32");

    server.waitForPublish("some/subpath/test_switch/state");
    REQUIRE(server.mqttValue("some/subpath/test_switch/state") == "32");

    server.stop();
}


}


TEST_CASE ("Write multiple registers with default converter") {
TestConfig config(R"(
modmqttd:
  converter_search_path:
    - build/stdconv
  converter_plugins:
    - stdconv.so
modbus:
  networks:
    - name: tcptest
      address: localhost
      port: 501
mqtt:
  client_id: mqtt_test
  broker:
    host: localhost
  objects:
    - topic: test_switch
      commands:
        - name: set
          register: tcptest.1.2
          register_type: holding
          count: 2
      state:
        register: tcptest.1.2
        register_type: holding
        count: 2
        converter: std.int32()
)");


    MockedModMqttServerThread server(config.toString());
    server.setModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::HOLDING, 0);
    server.setModbusRegisterValue("tcptest", 1, 3, modmqttd::RegisterType::HOLDING, 0);
    server.start();

    server.waitForPublish("test_switch/availability");
    REQUIRE(server.mqttValue("test_switch/availability") == "1");
    server.waitForPublish("test_switch/state");
    REQUIRE(server.mqttValue("test_switch/state") == "0");

    server.publish("test_switch/set", "[2,1]");

    server.waitForPublish("test_switch/state");
    REQUIRE(server.mqttValue("test_switch/state") == "131073");
    REQUIRE(server.mModbusFactory->getMockedModbusContext("tcptest").getIssuedWriteCallsCount(1) == 1);

    server.stop();
}

/**
 * A rejected command is only visible in the log: nothing is written and nothing
 * is published. The handler runs inside server.publish(), so the log line is
 * there as soon as that returns. A write to the sentinel register on the same
 * slave then proves that nothing was queued for the rejected one.
 */
TEST_CASE("A command payload outside the register range should") {

    TestConfig config(R"(
modmqttd:
  converter_search_path:
    - build/stdconv
  converter_plugins:
    - stdconv.so
modbus:
  networks:
    - name: tcptest
      address: localhost
      port: 501
mqtt:
  client_id: mqtt_test
  broker:
    host: localhost
  objects:
    - topic: setpoint
      commands:
        - name: set
          register: tcptest.1.2
          register_type: holding
        - name: set_uint16
          register: tcptest.1.3
          register_type: holding
          converter: std.uint16()
        - name: set_pair
          register: tcptest.1.4
          register_type: holding
          count: 2
        - name: sentinel
          register: tcptest.1.10
          register_type: holding
)");

    // created before the server and destroyed after it: the logger's sink list
    // must not change while the server threads are logging
    LogCapture logs;
    MockedModMqttServerThread server(config.toString());
    for (int reg = 2; reg <= 5; reg++) {
        server.setModbusRegisterValue("tcptest", 1, reg, modmqttd::RegisterType::HOLDING, 7);
    }
    server.setModbusRegisterValue("tcptest", 1, 10, modmqttd::RegisterType::HOLDING, 0);
    server.start();
    server.waitForSubscription("setpoint/set");
    server.waitForSubscription("setpoint/set_uint16");
    server.waitForSubscription("setpoint/set_pair");
    server.waitForSubscription("setpoint/sentinel");

    SECTION("be rejected by a command without a converter") {
        // 2^32 + 1, which is 1 when wrapped to 32 bits
        server.publish("setpoint/set", "4294967297");
        REQUIRE(logs.contains("Converter error for setpoint/set"));

        server.publish("setpoint/sentinel", "9");
        server.waitForModbusValue("tcptest", 1, 10, modmqttd::RegisterType::HOLDING, 9);

        REQUIRE(server.getModbusRegisterValue("tcptest", 1, 2, modmqttd::RegisterType::HOLDING) == 7);
    }

    SECTION("be rejected by a command with an integer converter") {
        server.publish("setpoint/set_uint16", "4294967297");
        REQUIRE(logs.contains("Converter error for setpoint/set_uint16"));

        server.publish("setpoint/sentinel", "9");
        server.waitForModbusValue("tcptest", 1, 10, modmqttd::RegisterType::HOLDING, 9);

        REQUIRE(server.getModbusRegisterValue("tcptest", 1, 3, modmqttd::RegisterType::HOLDING) == 7);
    }

    SECTION("be rejected as an element of a list written without a converter") {
        const std::string list = GENERATE("[4294967297,1]", "[1,65536]", "[-1,1]", "[1.5,1]", R"(["a",1])", "[null,1]");
        CAPTURE(list);

        server.publish("setpoint/set_pair", list);
        REQUIRE(logs.contains("Converter error for setpoint/set_pair"));

        server.publish("setpoint/sentinel", "9");
        server.waitForModbusValue("tcptest", 1, 10, modmqttd::RegisterType::HOLDING, 9);

        REQUIRE(server.getModbusRegisterValue("tcptest", 1, 4, modmqttd::RegisterType::HOLDING) == 7);
        REQUIRE(server.getModbusRegisterValue("tcptest", 1, 5, modmqttd::RegisterType::HOLDING) == 7);
    }

    server.stop();
}
