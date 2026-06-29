#ifndef PM1914PLUGIN_H
#define PM1914PLUGIN_H

#include "../common/plugin.h"
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QString>

class PM1914Plugin : public AbstractPlugin
{
public:
    PM1914Plugin();
    ~PM1914Plugin();

    bool connect() override;
    void disconnect() override;
    bool isConnected() const ;

    bool readInfo(DosimeterInfo& info) override;

    bool isPolymaster() const override;
    QDateTime readTime() override;
    bool writeTime(const QDateTime&) override;
    void writeDateTimeAndAlarm() override;
    void readTimeCorrection() override;
    void writeTimeCorrection() override;
    bool readHistory(QList<DosimeterEvent>&, bool) override;
    bool clearHistory() override;
    bool readSettings(DeviceSettings&) override;
    bool writeSettings(const DeviceSettings&, bool) override;
    bool readAccumulatedED(double&) override;
    bool resetAccumulatedED() override;
	bool readDailyLog(QList<DailyLogEntry>&) override;
	bool readEmergencyLog(QList<EmergencyLogEntry>&) override;

private:
    bool tryPort(const QString& portName);
    bool parseDeviceInfo(const QByteArray& xml);

private:
    QSerialPort serial;
    QString connectedPort;
    QString serialNumber;
    QString firmwareVersion;
    bool connected;
};

extern PM1914Plugin pluginInstance;

extern "C" {
PLUGIN_EXPORT AbstractPlugin& getPlugin();
}

#endif // PM1914PLUGIN_H
