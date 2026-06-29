#include "settingsrw.h"

#include "tools/deviceconnector.h"


SettingsRW::SettingsRW(AbstractPlugin& plg, DeviceSettings& sett, bool read):
    device(plg), settings(sett), forReading(read)
{

}

void SettingsRW::process()
{
    bool ret = true;
    if (forReading)
        ret = device.readSettings(settings);
    else
    {
        ret = device.writeSettings(settings, true);
        ret &= device.readSettings(settings); //считываем из устройства, что реально в него записалось
    }

    emit finished(ret);
}
