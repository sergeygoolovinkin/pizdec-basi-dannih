#ifndef DEVICECONNECTOR_H
#define DEVICECONNECTOR_H

#include "plugin.h"

namespace VDB {
class DeviceType;
}

class DeviceConnector
{
public:
    DeviceConnector(const VDB::DeviceType* type);
    ~DeviceConnector();

    bool connect(int specificSerial = -1);
    void disconnect();
    bool isConnected() const {return NULL != deviceCommonInfo;}

    const VDB::DeviceType* getDeviceType() const {return deviceType;}
    DosimeterInfo* getCachedInfo() const {return deviceCommonInfo;}
    AbstractPlugin* getCommunicator() const {return deviceCommunicator;}

private:
    const VDB::DeviceType* deviceType;
    DosimeterInfo* deviceCommonInfo;
    AbstractPlugin* deviceCommunicator;

private:
    Q_DISABLE_COPY(DeviceConnector)
};

#endif // DEVICECONNECTOR_H
