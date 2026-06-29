#ifndef SETTINGSRW_H
#define SETTINGSRW_H

#include <QObject>

class AbstractPlugin;
struct DeviceSettings;

class SettingsRW : public QObject
{
    Q_OBJECT
public:
    SettingsRW(AbstractPlugin& plg, DeviceSettings& sett, bool read);

public slots:
    void process();

signals:
    void finished(bool);

private:
    AbstractPlugin& device;
    DeviceSettings& settings;
    bool forReading;
};

#endif // SETTINGSRW_H
