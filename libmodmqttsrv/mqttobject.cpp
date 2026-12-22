#include <algorithm>
#include <iostream>

#include <rapidjson/stringbuffer.h>
#include <rapidjson/writer.h>

#include "mqttobject.hpp"
#include "config.hpp"

namespace modmqttd {

bool
MqttObjectRegisterValue::setValue(uint16_t val) {
    bool hadValue = mHasValue;
    mHasValue = true;
    if (mValue != val) {
        mValue = val;
        return true;
    }
    return !hadValue;
}


bool
MqttObjectDataNode::updateRegisterValues(const std::string& pNetworkName, const MsgRegisterValues& pSlaveData) {
    bool ret = false;
    if (!isScalar()) {
        for (MqttObjectDataNode& node: mNodes) {
            if (node.updateRegisterValues(pNetworkName, pSlaveData))
                ret = true;
        }
    } else {
        if (
            pSlaveData.mSlaveId == mIdent->mSlaveId && pSlaveData.mRegisterType == mIdent->mRegisterType && pNetworkName == mIdent->mNetworkName) {
            // check if our value is in pSlaveData range and update
            if (mIdent->mRegisterNumber >= pSlaveData.mRegister && mIdent->mRegisterNumber <= (pSlaveData.lastRegister())) {
                uint16_t idx = mIdent->mRegisterNumber - pSlaveData.mRegister;
                ret = mValue.setValue(pSlaveData.mRegisters.getValue(idx));
                mValue.setReadError(false);
            }
        }
    }
    return ret;
}


bool
MqttObjectDataNode::updateRegistersReadFailed(const std::string& pNetworkName, const ModbusMessageBase& pSlaveData) {
    bool ret = false;
    if (!isScalar()) {
        for (MqttObjectDataNode& node: mNodes) {
            if (node.updateRegistersReadFailed(pNetworkName, pSlaveData))
                ret = true;
        }
    } else {
        if (
            pSlaveData.mSlaveId == mIdent->mSlaveId && pSlaveData.mRegisterType == mIdent->mRegisterType && pNetworkName == mIdent->mNetworkName) {
            // check if our value is in pSlaveData range and update
            uint16_t idx = abs(mIdent->mRegisterNumber - pSlaveData.mRegister);
            if (idx < pSlaveData.mCount) {
                mValue.setReadError(true);
                ret = true;
            }
        }
    }
    return ret;
}


bool
MqttObjectDataNode::setModbusNetworkState(const std::string& pNetworkName, bool isUp) {
    bool ret = false;
    if (!isScalar()) {
        for (MqttObjectDataNode& node: mNodes) {
            if (node.setModbusNetworkState(pNetworkName, isUp))
                ret = true;
        }
    } else {
        if (pNetworkName == mIdent->mNetworkName) {
            if (mValue.isPolling() ^ isUp) {
                mValue.setReadError(!isUp);
                ret = true;
            }
        }
    }
    return ret;
}


bool
MqttObjectDataNode::isPolling() const {
    if (isScalar())
        return mValue.isPolling();
    else {
        for (auto it = mNodes.begin(); it != mNodes.end(); it++) {
            if (!it->isPolling()) {
                return false;
            }
        }
    }
    return true;
}


AvailableFlag
MqttObjectAvailability::getAvailableFlag() const {
    // no registers for availability
    // assume that state is available
    if (mNodes.size() == 0)
        return AvailableFlag::True;

    // if we do not have all data
    // then we do not know if state is available or not
    if (!hasAllValues() || !isPolling())
        return AvailableFlag::NotSet;

    // single raw value or MqttObjectDataNode with converter and child nodes
    // compared at 64 bits, so that a value a 32 bit converter can produce, such
    // as an uint32 above INT32_MAX, is not out of range here
    if (mNodes.front().getConvertedValue().getInt64() != mAvailableValue.getInt64()) {
        return AvailableFlag::False;
    }
    return AvailableFlag::True;
}


void
MqttObjectDataNode::setScalarNode(const MqttObjectRegisterIdent& ident) {
    mIdent.reset(new MqttObjectRegisterIdent(ident));
}


bool
MqttObjectDataNode::hasRegisterIn(const std::string& pNetworkName, const ModbusMessageBase& pRange) const {
    if (isScalar()) {
        assert(mIdent != nullptr);
        if (mIdent->mSlaveId != pRange.mSlaveId)
            return false;
        if (!pRange.overlaps(mIdent->asModbusAddressRange()))
            return false;
        if (mIdent->mNetworkName != pNetworkName)
            return false;
        return true;
    } else {
        for (std::vector<MqttObjectDataNode>::const_iterator it = mNodes.begin(); it != mNodes.end(); it++) {
            if (it->hasRegisterIn(pNetworkName, pRange))
                return true;
        }
    }
    return false;
}


bool
MqttObjectDataNode::hasAllValues() const {
    if (isScalar()) {
        assert(mIdent != nullptr);
        return mValue.hasValue();
    } else {
        for (std::vector<MqttObjectDataNode>::const_iterator it = mNodes.begin(); it != mNodes.end(); it++) {
            if (!it->hasAllValues())
                return false;
        }
    }
    return true;
}


MqttValue
MqttObjectDataNode::getConvertedValue() const {
    if (mConverter != nullptr) {
        ModbusRegisters data;
        if (isScalar()) {
            data.appendValue(getRawValue());
        } else {
            for (std::vector<MqttObjectDataNode>::const_iterator it = mNodes.begin(); it != mNodes.end(); it++) {
                data.appendValue(it->getRawValue());
            }
        }
        return mConverter->toMqtt(data);
    } else {
        return MqttValue(mValue.getRawValue());
    }
}


uint16_t
MqttObjectDataNode::getRawValue() const {
    assert(isScalar());
    return mValue.getRawValue();
}


void
MqttObjectDataNode::addChildDataNode(const MqttObjectDataNode& pNode, bool forceList) {
    mNodes.push_back(pNode);
    mNodes.forceListOutput(forceList || mNodes.size() > 1);
}


bool
MqttObjectState::hasRegisterIn(const std::string& pNetworkName, const ModbusMessageBase& pRange) const {
    for (std::vector<MqttObjectDataNode>::const_iterator it = mNodes.begin(); it != mNodes.end(); it++) {
        if (it->hasRegisterIn(pNetworkName, pRange))
            return true;
    }
    return false;
}


bool
MqttObjectState::updateRegisterValues(const std::string& pNetworkName, const MsgRegisterValues& pSlaveData) {
    bool ret = false;
    for (std::vector<MqttObjectDataNode>::iterator it = mNodes.begin(); it != mNodes.end(); it++) {
        if (it->updateRegisterValues(pNetworkName, pSlaveData))
            ret = true;
    }
    return ret;
}


bool
MqttObjectState::updateRegistersReadFailed(const std::string& pNetworkName, const ModbusMessageBase& pSlaveData) {
    bool ret = false;
    for (std::vector<MqttObjectDataNode>::iterator it = mNodes.begin(); it != mNodes.end(); it++) {
        if (it->updateRegistersReadFailed(pNetworkName, pSlaveData))
            ret = true;
    }
    return ret;
}


bool
MqttObjectState::setModbusNetworkState(const std::string& networkName, bool isUp) {
    bool ret = false;
    for (std::vector<MqttObjectDataNode>::iterator it = mNodes.begin(); it != mNodes.end(); it++) {
        if (it->setModbusNetworkState(networkName, isUp))
            ret = true;
    }
    return ret;
}


bool
MqttObjectState::hasAllValues() const {
    for (std::vector<MqttObjectDataNode>::const_iterator it = mNodes.begin(); it != mNodes.end(); it++) {
        if (!it->hasAllValues())
            return false;
    }
    return true;
}


bool
MqttObjectState::isPolling() const {
    for (std::vector<MqttObjectDataNode>::const_iterator it = mNodes.begin(); it != mNodes.end(); it++) {
        if (!it->isPolling())
            return false;
    }
    return true;
}


void
MqttObjectState::addDataNode(const MqttObjectDataNode& pNode, bool forceList) {
    mNodes.push_back(pNode);
    mNodes.forceListOutput(forceList || mNodes.size() > 1);
}


MqttObject::MqttObject(const std::string& pTopic)
    : mTopic(pTopic) {
    mStateTopic = mTopic + "/state";
    mAvailabilityTopic = mTopic + "/availability";
};


bool
MqttObject::hasRegisterIn(const std::string& pNetworkName, const ModbusMessageBase& pRange) const {
    return mState.hasRegisterIn(pNetworkName, pRange) || mAvailability.hasRegisterIn(pNetworkName, pRange);
}


void
MqttObject::updateRegisterValues(const std::string& pNetworkName, const MsgRegisterValues& pSlaveData) {
    bool stateChanged = mState.updateRegisterValues(pNetworkName, pSlaveData);
    bool availChanged = mAvailability.updateRegisterValues(pNetworkName, pSlaveData);
    if (stateChanged || availChanged || !mIsAvailable) {
        updateAvailablityFlag();
    }
}


void
MqttObject::updateRegistersReadFailed(const std::string& pNetworkName, const ModbusMessageBase& pSlaveData) {
    bool stateChanged = mState.updateRegistersReadFailed(pNetworkName, pSlaveData);
    bool availChanged = mAvailability.updateRegistersReadFailed(pNetworkName, pSlaveData);
    if (stateChanged || availChanged) {
        updateAvailablityFlag();
    }
}


bool
MqttObject::setModbusNetworkState(const std::string& networkName, bool isUp) {
    bool stateChanged = mState.setModbusNetworkState(networkName, isUp);
    bool availChanged = mAvailability.setModbusNetworkState(networkName, isUp);
    if (stateChanged || availChanged) {
        updateAvailablityFlag();
        return true;
    }
    return false;
}


void
MqttObject::updateAvailablityFlag() {
    // if we cannot read availability registers
    // then assume that state data is invalid
    if (!mAvailability.isPolling() || !mState.isPolling())
        mIsAvailable = AvailableFlag::False;
    else {
        // we are reading all needed registers, check if
        // all of them have value
        if (!mAvailability.hasAllValues() || !mState.hasAllValues()) {
            mIsAvailable = AvailableFlag::NotSet;
        } else {
            // we have all values, check avaiabilty registers
            mIsAvailable = mAvailability.getAvailableFlag();
        }
    }
}

bool
MqttObject::needStateRepublish(const std::chrono::steady_clock::time_point& pReadStartTime) const {
    if (getPublishMode() == PublishMode::ON_CHANGE)
        return false;
    else if (getPublishMode() == PublishMode::ONCE)
        return false;

    // EVERY_POLL
    // In this mode we cannot trigger publish
    // every time register data is received.
    // for composite topics register data
    // can come in many parts so wait for mEveryPollPeriod to
    // pass first.
    //
    // Both sides of the comparison are modbus read start times, which is what
    // ModbusScheduler times the next poll from, so consecutive reads are at
    // least mEveryPollPeriod apart by construction. Comparing publish wall
    // clock against the poll cadence instead would leave the two a fraction of
    // a millisecond apart and drop a republish whenever it fell short.
    //
    // Values that did not come from a read carry time_point::min(), so a write
    // confirmation never forces a republish on its own.
    if (mLastPublishedReadTime == NoReadTime) {
        return true;
    }

    return pReadStartTime >= mLastPublishedReadTime + mEveryPollPeriod;
}

void
MqttObject::setPublishMode(const PublishMode& pMode, std::chrono::milliseconds pEveryPollRefresh) {
    mPublishMode = pMode;
    mEveryPollPeriod = pEveryPollRefresh;
}


} // namespace
