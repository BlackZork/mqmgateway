#pragma once

#include <cmath>
#include "libmodmqttconv/converter.hpp"
#include "libmodmqttconv/convtools.hpp"
#include "argtools.hpp"

class Int16Converter : public DataConverter {
    public:
        virtual int getExpectedRegisterCount() const { return 1; }

        virtual ConverterArgs getArgs() const {
            ConverterArgs ret;
            ret.add(ConverterArg::sSwapBytesArgName, ConverterArgType::BOOL, false);
            return ret;
        }

        virtual void setArgValues(const ConverterArgValues& args) {
            mSwapBytes = RegisterOrderArgTools::getSwapBytes(args);
        };

        virtual MqttValue toMqtt(const ModbusRegisters& data) const {
            uint16_t val = data.getValue(0);
            val = ConverterTools::setByteOrder(val, mSwapBytes);
            return MqttValue::fromInt((int16_t)val);
        }

        virtual ModbusRegisters toModbus(const MqttValue& value, int registerCount) const {
            ModbusRegisters ret;
            const uint16_t val = ConverterTools::setByteOrder(value.getInt16(), mSwapBytes);
            for (int i = 0; i < registerCount; i++) {
                ret.appendValue(val);
            }
            return ret;
        }
    private:
        bool mSwapBytes;
};

class UInt16Converter : public DataConverter {
    public:
        virtual int getExpectedRegisterCount() const { return 1; }

        virtual ConverterArgs getArgs() const {
            ConverterArgs ret;
            ret.add(ConverterArg::sSwapBytesArgName, ConverterArgType::BOOL, false);
            return ret;
        }

        virtual void setArgValues(const ConverterArgValues& args) {
            mSwapBytes = RegisterOrderArgTools::getSwapBytes(args);
        };

        virtual MqttValue toMqtt(const ModbusRegisters& data) const {
            uint16_t val = data.getValue(0);
            val = ConverterTools::setByteOrder(val, mSwapBytes);
            return MqttValue::fromInt(val);
        }

        virtual ModbusRegisters toModbus(const MqttValue& value, int registerCount) const {
            ModbusRegisters ret;
            const uint16_t val = ConverterTools::setByteOrder(value.getUInt16(), mSwapBytes);
            for (int i = 0; i < registerCount; i++) {
                ret.appendValue(val);
            }
            return ret;
        }
    private:
        bool mSwapBytes;
};

