#include "deviceconnector.h"

#include <QLibrary>

#include "vdb/vdbtypes.h"

DeviceConnector::DeviceConnector(const VDB::DeviceType* type):
    deviceType(type), deviceCommonInfo(NULL), deviceCommunicator(NULL)
{
    plgFunction func = (plgFunction)QLibrary::resolve(deviceType->getConnectorName(), PLG_FUNCTION_NAME);
    if (func)
        deviceCommunicator = &func();

}

DeviceConnector::~DeviceConnector()
{
    disconnect();
}

bool DeviceConnector::connect(int specificSerial)
{
    if (!deviceCommunicator)
        return false;

    disconnect();
    if (!deviceCommunicator->connect())
        return false;

    deviceCommonInfo = new DosimeterInfo;
    if (deviceCommunicator->readInfo(*deviceCommonInfo))
    {
        if (specificSerial < 0 || deviceCommonInfo->serialNum == specificSerial)
            return true;
    }

    disconnect();
    return false;
}

void DeviceConnector::disconnect()
{
    if (isConnected())
    {
        if (deviceCommunicator)
            deviceCommunicator->disconnect();
        delete deviceCommonInfo;
        deviceCommonInfo = NULL;
    }
}
