#include "pm1914plugin.h"
#include <QDomDocument>
#include <QDebug>
#include <QThread>
#include <QElapsedTimer>

PM1914Plugin::PM1914Plugin() : connected(false) {}

PM1914Plugin::~PM1914Plugin()
{
    disconnect();
}

void logHex(const QByteArray& data, const QString& label = QString())
{
    QString hex;
    for (int i = 0; i < data.size(); ++i)
    {
        hex += QString("%1 ").arg(static_cast<unsigned char>(data[i]), 2, 16, QLatin1Char('0')).toUpper();
        if ((i + 1) % 16 == 0)
            hex += "\n";
    }
    qDebug() << label << "\n" << hex.trimmed();
}

bool PM1914Plugin::connect()
{
    if (connected)
        return true;

    const auto ports = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo& port : ports)
    {
        if (tryPort(port.portName()))
        {
            connected = true;
            return true;
        }
    }

    connected = false;
    return false;
}

bool PM1914Plugin::tryPort(const QString& portName)
{
    QSerialPort tempSerial;
    tempSerial.setPortName(portName);
    tempSerial.setBaudRate(QSerialPort::Baud9600);
    tempSerial.setDataBits(QSerialPort::Data8);
    tempSerial.setParity(QSerialPort::NoParity);
    tempSerial.setStopBits(QSerialPort::OneStop);
    tempSerial.setFlowControl(QSerialPort::NoFlowControl);

    if (!tempSerial.open(QIODevice::ReadWrite)) {
        qDebug() << "[PM1914] Не удалось открыть порт:" << portName;
        return false;
    }

    QByteArray request = "<Request device=\"PM1914\">Get device info</Request>";
    tempSerial.write(request);
    tempSerial.flush();
    qDebug() << "[PM1914] Отправляем:" << request;

    if (!tempSerial.waitForReadyRead(1000)) {
        qDebug() << "[PM1914] Нет ответа за 1 секунду.";
        return false;
    }

    QByteArray response = tempSerial.readAll();
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 1000) {
        if (tempSerial.waitForReadyRead(100))
            response += tempSerial.readAll();
    }

    if (!parseDeviceInfo(response)) {
        qDebug() << "[PM1914] Ответ не прошёл XML-парсинг.";
        return false;
    }

    connectedPort = portName;
    return true;
}

bool PM1914Plugin::parseDeviceInfo(const QByteArray& xml)
{
    QDomDocument doc;
    if (!doc.setContent(xml))
        return false;

    QDomElement root = doc.documentElement();
    if (root.tagName() != "Response" || root.attribute("device") != "PM1914")
        return false;

    QDomNode serialNode = root.elementsByTagName("Serial").item(0);
    QDomNode versionNode = root.elementsByTagName("Version").item(0);

    if (serialNode.isNull() || versionNode.isNull())
        return false;

    serialNumber = serialNode.toElement().text().trimmed();
    firmwareVersion = versionNode.toElement().text().trimmed();

    return true;
}

void PM1914Plugin::disconnect()
{
    connectedPort.clear();
    connected = false;
}

bool PM1914Plugin::isConnected() const
{
    return connected;
}

bool PM1914Plugin::readInfo(DosimeterInfo& info)
{
    if (!connected)
        return false;

    info.name = "PM1914";
    info.serialNum = serialNumber.toUInt();

    QStringList verParts = firmwareVersion.split('.');
    info.firmwareMod = verParts.isEmpty() ? 0 : verParts.last().toUInt();

    if (serialNumber.length() == 8) {
        int year = serialNumber.left(4).toInt();
        int month = serialNumber.mid(4, 2).toInt();
        int day = serialNumber.mid(6, 2).toInt();
        info.creation = QDateTime(QDate(year, month, day));
    } else {
        info.creation = QDateTime();
    }

    return true;
}

extern "C" AbstractPlugin& getPlugin()
{
    return pluginInstance;
}

PM1914Plugin pluginInstance;

bool PM1914Plugin::isPolymaster() const {
    return false;
}

QDateTime PM1914Plugin::readTime() {
    return QDateTime();
}

bool PM1914Plugin::writeTime(const QDateTime&) {
    return false;
}

void PM1914Plugin::writeDateTimeAndAlarm() {}

void PM1914Plugin::readTimeCorrection() {}

void PM1914Plugin::writeTimeCorrection() {}

bool PM1914Plugin::readHistory(QList<DosimeterEvent>& history, bool first)
{

    static bool wasRead = false;
    if (!first && wasRead)
        return false;

    wasRead = false;

    QSerialPort tempSerial;
    tempSerial.setPortName(connectedPort);
    tempSerial.setBaudRate(QSerialPort::Baud9600);
    tempSerial.setDataBits(QSerialPort::Data8);
    tempSerial.setParity(QSerialPort::NoParity);
    tempSerial.setStopBits(QSerialPort::OneStop);
    tempSerial.setFlowControl(QSerialPort::NoFlowControl);

    if (!tempSerial.open(QIODevice::ReadWrite)) {
        qDebug() << "[PM1914] Не удалось открыть порт для истории:" << connectedPort;
        return false;
    }

    QByteArray request = "<Request device=\"PM1914\">Get daily report</Request>";
    qDebug() << "[PM1914] Отправляем (история):" << request;
    if (!tempSerial.write(request) || !tempSerial.waitForBytesWritten(1000)) {
        qDebug() << "[PM1914] Не удалось отправить запрос";
        return false;
    }

    QByteArray response;
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 2000) {
        if (tempSerial.waitForReadyRead(100))
            response += tempSerial.readAll();
    }

    tempSerial.close();
    qDebug() << "[PM1914] Получен ответ истории (" << response.size() << " байт):";
    qDebug() << QString::fromUtf8(response);

    QDomDocument doc;
    if (!doc.setContent(response)) {
        qDebug() << "[PM1914] Ошибка XML";
        return false;
    }

    QDomElement root = doc.documentElement();
    if (root.tagName() != "Response")
        return false;

    QDomNodeList days = root.elementsByTagName("Day");
    for (int i = 0; i < days.count(); ++i)
    {
        QDomElement day = days.at(i).toElement();

        QDateTime dateTime = QDateTime::fromString(day.firstChildElement("Date").text(), Qt::ISODate);
        double dose = day.firstChildElement("Dose").text().toDouble();
        double med = day.firstChildElement("AverageDoseRate").text().toDouble();

        DosimeterEvent evED;
        evED.type = ValueED;
        evED.channel = Gamma;
        evED.time = dateTime;
        evED.value = dose;
        history.append(evED);

        // MED-событие
        DosimeterEvent evMED;
        evMED.type = ValueMED;
        evMED.channel = Gamma;
        evMED.time = dateTime;
        evMED.value = med;
        history.append(evMED);
    }

    qDebug() << "[PM1914] Прочитано записей:" << history.size();

    wasRead = true;
    return true; // первый вызов возвращает true
}

bool PM1914Plugin::clearHistory() {
    return false;
}

bool PM1914Plugin::readSettings(DeviceSettings&) {
    return false;
}

bool PM1914Plugin::writeSettings(const DeviceSettings&, bool) {
    return false;
}

bool PM1914Plugin::readAccumulatedED(double&) {
    return false;
}

// ----- Суточный журнал (daily log) -----
bool PM1914Plugin::readDailyLog(QList<DailyLogEntry>& log)
{
    log.clear();
    if (!connected)
        return false;

    QSerialPort tempSerial;
    tempSerial.setPortName(connectedPort);
    tempSerial.setBaudRate(QSerialPort::Baud9600);
    tempSerial.setDataBits(QSerialPort::Data8);
    tempSerial.setParity(QSerialPort::NoParity);
    tempSerial.setStopBits(QSerialPort::OneStop);
    tempSerial.setFlowControl(QSerialPort::NoFlowControl);

    if (!tempSerial.open(QIODevice::ReadWrite)) {
        qDebug() << "[PM1914] Не удалось открыть порт для суточного журнала";
        return false;
    }

    QByteArray request = "<Request device=\"PM1914\">Get daily report</Request>";
    qDebug() << "[PM1914] Запрос суточного журнала:" << request;
    if (!tempSerial.write(request) || !tempSerial.waitForBytesWritten(1000)) {
        qDebug() << "[PM1914] Не удалось отправить запрос суточного журнала";
        tempSerial.close();
        return false;
    }

    QByteArray response;
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < 2000) {
        if (tempSerial.waitForReadyRead(100))
            response += tempSerial.readAll();
    }
    tempSerial.close();
    qDebug() << "[PM1914] Ответ суточного журнала (" << response.size() << " байт):";
    qDebug() << QString::fromUtf8(response);

    QDomDocument doc;
    if (!doc.setContent(response)) {
        qDebug() << "[PM1914] Ошибка XML в суточном журнале";
        return false;
    }

    QDomElement root = doc.documentElement();
    if (root.tagName() != "Response")
        return false;

    QDomNodeList days = root.elementsByTagName("Day");
    for (int i = 0; i < days.count(); ++i) {
        QDomElement day = days.at(i).toElement();

        DailyLogEntry entry;
        entry.timestamp = QDateTime::fromString(
            day.firstChildElement("Date").text(), Qt::ISODate);
        entry.doseMAED = day.firstChildElement("Dose").text().toDouble();
        entry.avgDoseRate = day.firstChildElement("AverageDoseRate").text().toDouble();

        // Остальные поля (maxDoseRate, doseGamma, doseNeutron) останутся 0
        log.append(entry);
    }

    qDebug() << "[PM1914] Прочитано записей суточного журнала:" << log.size();
    return !log.isEmpty();
}

// ----- Аварийный журнал (заглушка) -----
bool PM1914Plugin::readEmergencyLog(QList<EmergencyLogEntry>& log)
{
    Q_UNUSED(log);
    return false;
}

bool PM1914Plugin::resetAccumulatedED() {
    return false;
}
