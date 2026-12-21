#pragma once

#include "libmodmqttconv/converter.hpp"
#include "libmodmqttconv/convtools.hpp"

#include "argtools.hpp"

/**
 * Four binary-coded decimal digits in one register: 0x1234 is 1234. A register
 * with a digit above 9 is not BCD and fails to convert, and so does a value
 * outside 0-9999 on the way back.
 */
class BCD16Converter : public DataConverter {
    public:
        virtual int getExpectedRegisterCount() const { return 1; }

        virtual MqttValue toMqtt(const ModbusRegisters& pData) const {
            requireExpectedRegisterCount(pData.getCount(), "16-bit BCD");

            const uint16_t bcd = ConverterTools::setByteOrder(pData.getValue(0), mSwapBytes);
            return MqttValue::fromInt(ConverterTools::decodeBCD(bcd));
        }

        virtual ModbusRegisters toModbus(const MqttValue& pValue, int pRegisterCount) const {
            requireExpectedRegisterCount(pRegisterCount, "16-bit BCD");

            const uint16_t bcd = ConverterTools::encodeBCD(pValue.getUInt16());
            return ModbusRegisters(ConverterTools::setByteOrder(bcd, mSwapBytes));
        }

        virtual ConverterArgs getArgs() const {
            ConverterArgs ret;
            ret.add(ConverterArg::sSwapBytesArgName, ConverterArgType::BOOL, false);
            return ret;
        }

        virtual void setArgValues(const ConverterArgValues& pArgs) {
            mSwapBytes = RegisterOrderArgTools::getSwapBytes(pArgs);
        }

        virtual ~BCD16Converter() {}

    private:
        bool mSwapBytes = false;
};
