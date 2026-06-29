#include "vdbtypes.h"

#include <QBuffer>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QVariant>
#include <QDir>
#include <QJsonDocument>
#include <QDebug>

#include "tools/unitconverter.h"
#include "tools/standardpaths.h"

#define CAN_USE_DEVICE 0x01
#define USER_IS_OPER   0x02
#define USER_IS_ADMIN  0x80

#define OPT_DEL_HISTORY     0x04
#define OPT_SYNCH_DATE      0x08
#define OPT_TURN_OFF_DEVICE 0x10
#define OPT_UNLINK_DEVICE   0x20

static const QString DAILY_LOG_SCHEMA = QLatin1String(
    "CREATE TABLE IF NOT EXISTS daily_log ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  timestamp TEXT NOT NULL,"
    "  user_id INTEGER NOT NULL,"
    "  device_type TEXT NOT NULL,"
    "  device_serial INTEGER NOT NULL,"
    "  avg_dose_rate REAL,"
    "  max_dose_rate REAL,"
    "  dose_maed_acc REAL,"
    "  dose_gamma_acc REAL,"
    "  dose_neutron_acc REAL,"
    "  thresholds TEXT"
    ");"
    "CREATE INDEX IF NOT EXISTS idx_daily_ts ON daily_log(timestamp);"
);

static const QString EMERGENCY_LOG_SCHEMA = QLatin1String(
    "CREATE TABLE IF NOT EXISTS emergency_log ("
    "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
    "  timestamp TEXT NOT NULL,"
    "  user_id INTEGER NOT NULL,"
    "  device_type TEXT NOT NULL,"
    "  device_serial INTEGER NOT NULL,"
    "  avg_dose_rate REAL,"
    "  max_dose_rate REAL,"
    "  dose_maed_acc REAL,"
    "  dose_gamma_acc REAL,"
    "  dose_neutron_acc REAL,"
    "  period_mode TEXT NOT NULL,"
    "  thresholds TEXT"
    ");"
    "CREATE INDEX IF NOT EXISTS idx_emer_ts ON emergency_log(timestamp);"
);


namespace
{
    bool addToHistory(VDB::Event event)
    {
        QSqlQuery query;
        query.prepare(QLatin1String("INSERT INTO 'Events' (dateTime, userId, deviceId, deviceSerial, eventType, "
                                    "value, channel, comment) VALUES (?, ?, ?, ?, ?, ?, ?, ?)"));
        switch (event.eventType)
        {
            case VDB::DeviceAssigned:
            case VDB::DeviceUnassigned:
            case VDB::ValueED:
            case VDB::ValueMED:
                query.addBindValue(event.atTime.isNull() ? QDateTime::currentDateTime() : event.atTime);
                query.addBindValue(event.user->getId());
                query.addBindValue(event.deviceType->getId());
                query.addBindValue(event.deviceSerial);
                query.addBindValue(event.eventType);
                if (VDB::DeviceUnassigned == event.eventType ||
                    VDB::DeviceAssigned == event.eventType)
                {
                    query.addBindValue(QVariant());
                    query.addBindValue(QVariant());
                }
                else
                {
                    query.addBindValue(event.value);
                    query.addBindValue(event.channel);
                }
                query.addBindValue(event.comment.isEmpty() ? QVariant() : event.comment);
                break;
            default:
                return false;
        }

        return query.exec();
    }

    VDB::Error checkUserData(const SharedUser& user, const VDB::UserData& userInfo)
    {
        if (userInfo.firstname.isEmpty() || userInfo.surname.isEmpty())
            return VDB::Error(VDB::UserDetails, QString::fromUtf8("Необходимо задать имя и фамилию"));

        if (userInfo.role != VDB::RoleUser && (userInfo.login.isEmpty() || userInfo.password.isEmpty()))
            return VDB::Error(VDB::UserDetails, QString::fromUtf8("Необходимо задать логин и пароль"));

        SharedUser usr;
        foreach(usr, VirtualDB().getUsers())
        {
            if (usr != user)
            {
                if (usr->getFirstname() == userInfo.firstname &&
                    usr->getMiddlename() == userInfo.middlename &&
                    usr->getSurname() == userInfo.surname &&
                    usr->getSex() == userInfo.sex &&
                    usr->getBirthday() == userInfo.birthday)
                {
                    return VDB::Error(VDB::UserDetails, QString::fromUtf8("Такой пользователь уже существует"));
                }
                if (!userInfo.login.isEmpty() && usr->getLogin() == userInfo.login)
                    return VDB::Error(VDB::UserDetails, QString::fromUtf8("Такой логин уже занят"));
            }
        }
        return VDB::Error();
    }

    SharedUser findUser(const QString& login, const QString& password)
    {
        if (!login.isEmpty() && !password.isEmpty())
        {
            SharedUser user;
            foreach (user, VirtualDB().getUsers())
            {
                if (user->getLogin() == login && user->getPassword() == password)
                    return user;
            }
        }
        return SharedUser();
    }
}

namespace VDB
{

void DataBase::addDailyLogEntries(const QList<DailyLogEntry>& entries,
                                  int userId, const QString& deviceTypeName,
                                  int deviceSerial)
{
    qDebug() << "=== addDailyLogEntries: entered ===";
    qDebug() << "entries count:" << entries.size();
    qDebug() << "userId:" << userId;
    qDebug() << "deviceTypeName:" << deviceTypeName;
    qDebug() << "deviceSerial:" << deviceSerial;

    if (entries.isEmpty()) {
        qDebug() << "entries is empty, returning";
        return;
    }

    // Проверяем, существует ли таблица, и создаём её при необходимости (в основной БД)
    QSqlQuery check(database);
    if (!check.exec("SELECT name FROM sqlite_master WHERE type='table' AND name='daily_log'")) {
        qWarning() << "Failed to check daily_log table existence:" << check.lastError().text();
    } else if (!check.next()) {
        qDebug() << "daily_log table does not exist, creating...";
        // Создаём таблицу прямо в основной БД (без префикса daily.)
        QString createTable =
            "CREATE TABLE daily_log ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  timestamp TEXT NOT NULL,"
            "  user_id INTEGER NOT NULL,"
            "  device_type TEXT NOT NULL,"
            "  device_serial INTEGER NOT NULL,"
            "  avg_dose_rate REAL,"
            "  max_dose_rate REAL,"
            "  dose_maed_acc REAL,"
            "  dose_gamma_acc REAL,"
            "  dose_neutron_acc REAL,"
            "  thresholds TEXT"
            ")";
        if (!check.exec(createTable)) {
            qWarning() << "Failed to create daily_log table:" << check.lastError().text();
            return;
        }
        // Создаём индекс
        check.exec("CREATE INDEX IF NOT EXISTS idx_daily_ts ON daily_log(timestamp)");
        qDebug() << "daily_log table created in main database.";
    }

    // Проверяем первую запись
    const DailyLogEntry& first = entries.first();
    qDebug() << "First entry timestamp:" << first.timestamp;
    qDebug() << "First entry avgDoseRate:" << first.avgDoseRate;
    qDebug() << "First entry maxDoseRate:" << first.maxDoseRate;
    qDebug() << "First entry doseMAED:" << first.doseMAED;
    qDebug() << "First entry doseGamma:" << first.doseGamma;
    qDebug() << "First entry doseNeutron:" << first.doseNeutron;
    qDebug() << "First entry thresholds:" << first.thresholds;

    QSqlQuery q(database);
    q.prepare("INSERT INTO daily_log (timestamp, user_id, device_type, device_serial, "
              "avg_dose_rate, max_dose_rate, dose_maed_acc, dose_gamma_acc, dose_neutron_acc, thresholds) "
              "VALUES (?,?,?,?,?,?,?,?,?,?)");

    for (int i = 0; i < entries.size(); ++i) {
        qDebug() << "Processing entry" << i;
        const DailyLogEntry& e = entries.at(i);

        q.addBindValue(e.timestamp.toString(Qt::ISODate));
        q.addBindValue(userId);
        q.addBindValue(deviceTypeName);
        q.addBindValue(deviceSerial);
        q.addBindValue(e.avgDoseRate);
        q.addBindValue(e.maxDoseRate);
        q.addBindValue(e.doseMAED);
        q.addBindValue(e.doseGamma);
        q.addBindValue(e.doseNeutron);

        QString thresholdsJson = QString(QJsonDocument(e.thresholds).toJson(QJsonDocument::Compact));
        if (thresholdsJson.isEmpty()) thresholdsJson = "[]";
        q.addBindValue(thresholdsJson);

        qDebug() << "Bound values:" << q.boundValues();

        if (!q.exec()) {
            qCritical() << "Insert daily log FAILED at entry" << i;
            qCritical() << "Error:" << q.lastError().text();
            qCritical() << "Query:" << q.lastQuery();
            // Не прерываем выполнение, но логируем ошибку
        } else {
            qDebug() << "Insert daily log SUCCESS for entry" << i;
        }
    }
    qDebug() << "=== addDailyLogEntries FINISHED ===";
}

void DataBase::addEmergencyLogEntries(const QList<EmergencyLogEntry>& entries,
                                      int userId, const QString& deviceTypeName,
                                      int deviceSerial)
{
    qDebug() << "=== addEmergencyLogEntries: entered ===";
    qDebug() << "entries count:" << entries.size();
    qDebug() << "userId:" << userId;
    qDebug() << "deviceTypeName:" << deviceTypeName;
    qDebug() << "deviceSerial:" << deviceSerial;

    if (entries.isEmpty()) {
        qDebug() << "entries is empty, returning";
        return;
    }

    // Проверяем существование таблицы и создаём при необходимости
    QSqlQuery check(database);
    if (!check.exec("SELECT name FROM sqlite_master WHERE type='table' AND name='emergency_log'")) {
        qWarning() << "Failed to check emergency_log table existence:" << check.lastError().text();
    } else if (!check.next()) {
        qDebug() << "emergency_log table does not exist, creating...";
        QString createTable =
            "CREATE TABLE emergency_log ("
            "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
            "  timestamp TEXT NOT NULL,"
            "  user_id INTEGER NOT NULL,"
            "  device_type TEXT NOT NULL,"
            "  device_serial INTEGER NOT NULL,"
            "  avg_dose_rate REAL,"
            "  max_dose_rate REAL,"
            "  dose_maed_acc REAL,"
            "  dose_gamma_acc REAL,"
            "  dose_neutron_acc REAL,"
            "  period_mode TEXT NOT NULL,"
            "  thresholds TEXT"
            ")";
        if (!check.exec(createTable)) {
            qWarning() << "Failed to create emergency_log table:" << check.lastError().text();
            return;
        }
        check.exec("CREATE INDEX IF NOT EXISTS idx_emer_ts ON emergency_log(timestamp)");
        qDebug() << "emergency_log table created in main database.";
    }

    const EmergencyLogEntry& first = entries.first();
    qDebug() << "First entry timestamp:" << first.timestamp;
    qDebug() << "First entry avgDoseRate:" << first.avgDoseRate;
    qDebug() << "First entry maxDoseRate:" << first.maxDoseRate;
    qDebug() << "First entry doseMAED:" << first.doseMAED;
    qDebug() << "First entry doseGamma:" << first.doseGamma;
    qDebug() << "First entry doseNeutron:" << first.doseNeutron;
    qDebug() << "First entry periodMode:" << first.periodMode;
    qDebug() << "First entry thresholds:" << first.thresholds;

    QSqlQuery q(database);
    q.prepare("INSERT INTO emergency_log (timestamp, user_id, device_type, device_serial, "
              "avg_dose_rate, max_dose_rate, dose_maed_acc, dose_gamma_acc, dose_neutron_acc, period_mode, thresholds) "
              "VALUES (?,?,?,?,?,?,?,?,?,?,?)");

    for (int i = 0; i < entries.size(); ++i) {
        qDebug() << "Processing emergency entry" << i;
        const EmergencyLogEntry& e = entries.at(i);

        q.addBindValue(e.timestamp.toString(Qt::ISODate));
        q.addBindValue(userId);
        q.addBindValue(deviceTypeName);
        q.addBindValue(deviceSerial);
        q.addBindValue(e.avgDoseRate);
        q.addBindValue(e.maxDoseRate);
        q.addBindValue(e.doseMAED);
        q.addBindValue(e.doseGamma);
        q.addBindValue(e.doseNeutron);
        q.addBindValue(e.periodMode);
        QString thresholdsJson = QString(QJsonDocument(e.thresholds).toJson(QJsonDocument::Compact));
        if (thresholdsJson.isEmpty()) thresholdsJson = "[]";
        q.addBindValue(thresholdsJson);

        qDebug() << "Bound values:" << q.boundValues();

        if (!q.exec()) {
            qCritical() << "Insert emergency log FAILED at entry" << i;
            qCritical() << "Error:" << q.lastError().text();
            qCritical() << "Query:" << q.lastQuery();
        } else {
            qDebug() << "Insert emergency log SUCCESS for entry" << i;
        }
    }
    qDebug() << "=== addEmergencyLogEntries FINISHED ===";
}

Error::Error(ErrorType type, const QString& message)
{
    this->type = type;
    this->message = message;
}

/**********************************************************************************************/
AccessRights::AccessRights(bool devAssign, bool devSettings, bool programSettings):
    rights(0)
{
    if (devAssign)
        rights |= DEVICE_ASSIGN_BIT;
    if (devSettings)
        rights |= DEVICE_SETTINGS_BIT;
    if (programSettings)
        rights |= PROGRAM_SETTINGS_BIT;
}

/**********************************************************************************************/
UserData::UserData(Role r, Sex s):
    role(r), sex(s), birthday(QDate::currentDate()), deviceAllowed(false), linkedDevice(NULL)
{
}


/*********************************************************************************************/
User::User(int id, Role role, Sex sex):
    DBObject(id), data(role, sex)
{
}

QString User::getFullName() const
{
    QString fullname = getSurname() + " " + getFirstname();
    if (!getMiddlename().isEmpty())
        fullname.append(" " + getMiddlename());
    return fullname;
}

AccessRights User::getEffectiveRights()
{
    int rights = 0;
    SharedGroup group;
    foreach (group, getGroups())
    {
        rights |= group->getRights().getRawRights();
    }
    return AccessRights(rights);
}



/*********************************************************************************************/
Group::Group(int id): DBObject(id)
{
}

void Group::delThreshold(const SharedThreshold& threshold)
{
    thresholds.removeOne(threshold);
}

void Group::addThreshold(const SharedThreshold& threshold)
{
    if (!thresholds.contains(threshold))
        thresholds.append(threshold);
}

/*********************************************************************************************/
DeviceType::DeviceType(int id, const QString& name, const QString& dllName): DBObject(id)
{
    this->name = name;
    this->connectorName = dllName;
}

Device::Device(const DeviceType *type, int serial, const QDateTime& assignDate)
{
    this->type = type;
    this->serial = serial;
    this->assignDate = assignDate;
}

/*********************************************************************************************/
QString OptionsData::channelToString(Channel channel)
{
    switch (channel)
    {
        case Alpha:
            return QString::fromUtf8("Альфа");
            break;
        case Beta:
            return QString::fromUtf8("Бета");
            break;
        case Gamma:
            return QString::fromUtf8("Гамма");
            break;
        case Neutron:
            return QString::fromUtf8("Нейтронный");
            break;
        default:
            break;
    }
    return QLatin1String("");
}

OptionsData::OptionsData():
    clearHistory(false), synchDateTime(false), turnOffDevice(false), unlinkDevice(false),
    interval(7), unit(mSv)
{
    edColors[Alpha] = QColor(136, 117, 250);
    edColors[Beta] = QColor(115, 255, 137);
    edColors[Gamma] = QColor(254, 129, 30);
    edColors[Neutron] = QColor(0, 0, 0);

    medColors[Alpha] = QColor(64, 0, 249);
    medColors[Beta] = QColor(0, 191, 48);
    medColors[Gamma] = QColor(192, 64, 0);
    medColors[Neutron] = QColor(0, 0, 0);
}

const QColor& Options::getMEDcolor(Channel channel) const
{
    int index = channel;
    if (index < 0 || index >= AllChannels)
        index = 0;
    return data.medColors[index];
}

const QColor& Options::getEDcolor(Channel channel) const
{
    int index = channel;
    if (index < 0 || index >= AllChannels)
        index = 0;
    return data.edColors[index];
}

void Options::setMEDcolor(Channel channel, const QColor& color)
{
    if (channel >= Alpha && channel < AllChannels)
        data.medColors[channel] = color;
}

void Options::setEDcolor(Channel channel, const QColor& color)
{
    if (channel >= Alpha && channel < AllChannels)
        data.edColors[channel] = color;
}

/*********************************************************************************************/
ThresholdData::ThresholdData(bool isUser):
    isUserThreshold(isUser), channel(Gamma), threshold(0.0001), period(1)
{
}

Threshold::Threshold(int id, bool isUser, const QString& name): DBObject(id), data(isUser)
{
    data.name = name;
}

void Threshold::delGroup(const SharedGroup& group)
{
    data.groups.removeOne(group);
}

/*********************************************************************************************/
Event::Event():
    user(SharedUser(NULL)), deviceType(NULL), deviceSerial(INVALID_SERIAL),
     eventType(NoEvent), value(0.0), channel(NoChannel)
{

}

/*********************************************************************************************/
DataBase* DataBase::vdb = NULL;

DataBase& DataBase::Instance()
{
    if (!vdb)
        vdb = new DataBase();
    return *vdb;
}

DataBase::DataBase()
{
    database = QSqlDatabase::addDatabase(QLatin1String("QSQLITE"));
    QString dbPath = StandardPaths::dataLocation().append(QLatin1String("doserdr22.db"));
    database.setDatabaseName(dbPath);
    if (database.open()) {
        reloadDatabase();
        attachJournals();
    }
}

DataBase::DataBase(const QString& dbPath, const QString& connectionName)
{
    database = QSqlDatabase::addDatabase(QLatin1String("QSQLITE"), connectionName);
    database.setDatabaseName(dbPath);
    if (database.open()) {
        reloadDatabase();
        attachJournals();
    }
}

DataBase::~DataBase()
{
    clear();
}


void DataBase::clear()
{
    allUsers.clear();
    allGroups.clear();
    qDeleteAll(allSupportedDevices);
    allSupportedDevices.clear();
    loggedUser.clear();
}

//void DataBase::attachJournals()
//{
 //   QString dataPath = StandardPaths::dataLocation();
   // QDir dataDir(dataPath);
   // QString dailyPath = dataDir.filePath("daily_log.db");
   // QString emerPath  = dataDir.filePath("emergency_log.db");
//
 //   QSqlQuery q(database);
  //  bool ok = true;
//
  //  if (!q.exec(QString("ATTACH DATABASE '%1' AS daily").arg(dailyPath))) {
    //    qWarning() << "Cannot attach daily_log.db:" << q.lastError().text();
     //   ok = false;
  //  } else {
   //     const auto commands = DAILY_LOG_SCHEMA.split(';', QString::SkipEmptyParts);
    //    for (const auto& cmd : commands) {
     //       if (!q.exec(cmd.trimmed())) {
      //          qWarning() << "Failed to create daily_log table:" << q.lastError().text();
       //         ok = false;
        //    }
        //}
    //}
//
  //  if (!q.exec(QString("ATTACH DATABASE '%1' AS emer").arg(emerPath))) {
    //    qWarning() << "Cannot attach emergency_log.db:" << q.lastError().text();
      //  ok = false;
    //} else {
      //  const auto commands = EMERGENCY_LOG_SCHEMA.split(';', QString::SkipEmptyParts);
        //for (const auto& cmd : commands) {
         //   if (!q.exec(cmd.trimmed())) {
          //      qWarning() << "Failed to create emergency_log table:" << q.lastError().text();
           //     ok = false;
          //  }
       // }
    //}
//
  //  if (!ok) {
    //    qWarning() << "Journals attachment finished with errors";
    //}
//}

//void DataBase::attachJournals()
//{
//    QString dataPath = StandardPaths::dataLocation();
//    QDir dataDir(dataPath);

//    // Убедимся, что папка существует
//    if (!dataDir.exists()) {
//        if (!dataDir.mkpath(".")) {
//            qCritical() << "Cannot create data directory:" << dataPath;
//            return;
//        }
//    }

//    QString dailyPath = dataDir.filePath("daily_log.db");
//    QString emerPath  = dataDir.filePath("emergency_log.db");

//    QSqlQuery q(database);
//    bool ok = true;

//    // Пытаемся присоединить daily
//    QString attachDaily = QString("ATTACH DATABASE \"%1\" AS daily").arg(QDir::toNativeSeparators(dailyPath));
//    if (!q.exec(attachDaily)) {
//        qWarning() << "ATTACH daily failed:" << q.lastError().text();
//        ok = false;
//    } else {
//        // Создаём таблицу в присоединённой БД
//        const auto commands = DAILY_LOG_SCHEMA.split(';', QString::SkipEmptyParts);
//        for (const auto& cmd : commands) {
//            if (!q.exec(cmd.trimmed())) {
//                qWarning() << "Failed to create daily_log table:" << q.lastError().text();
//                ok = false;
//                break; // если одна команда не удалась, нет смысла продолжать
//            } else {
//                qDebug() << "Schema command executed:" << cmd;
//            }
//        }
//    }

//    // Если daily не присоединён, не пытаемся делать emer (иначе та же ошибка)
//    if (ok) {
//        QString attachEmer = QString("ATTACH DATABASE \"%1\" AS emer").arg(QDir::toNativeSeparators(emerPath));
//        if (!q.exec(attachEmer)) {
//            qWarning() << "ATTACH emer failed:" << q.lastError().text();
//            ok = false;
//        } else {
//            const auto commands = EMERGENCY_LOG_SCHEMA.split(';', QString::SkipEmptyParts);
//            for (const auto& cmd : commands) {
//                if (!q.exec(cmd.trimmed())) {
//                    qWarning() << "Failed to create emergency_log table:" << q.lastError().text();
//                    ok = false;
//                    break;
//                }
//            }
//        }
//    }

//    if (!ok) {
//        qWarning() << "Journals attachment finished with errors";
//    } else {
//        qDebug() << "Journals attached and tables created successfully.";
//    }
//}

void DataBase::attachJournals()
{
    // Отключаем ATTACH – создаём таблицы прямо в основной БД
    QSqlQuery q(database);
    bool ok = true;

    // Создаём таблицу суточного журнала
    QString createDaily =
        "CREATE TABLE IF NOT EXISTS daily_log ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  timestamp TEXT NOT NULL,"
        "  user_id INTEGER NOT NULL,"
        "  device_type TEXT NOT NULL,"
        "  device_serial INTEGER NOT NULL,"
        "  avg_dose_rate REAL,"
        "  max_dose_rate REAL,"
        "  dose_maed_acc REAL,"
        "  dose_gamma_acc REAL,"
        "  dose_neutron_acc REAL,"
        "  thresholds TEXT"
        ")";
    if (!q.exec(createDaily)) {
        qWarning() << "Failed to create daily_log table:" << q.lastError().text();
        ok = false;
    } else {
        // Индекс
        q.exec("CREATE INDEX IF NOT EXISTS idx_daily_ts ON daily_log(timestamp)");
    }

    // Создаём таблицу аварийного журнала
    QString createEmer =
        "CREATE TABLE IF NOT EXISTS emergency_log ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "  timestamp TEXT NOT NULL,"
        "  user_id INTEGER NOT NULL,"
        "  device_type TEXT NOT NULL,"
        "  device_serial INTEGER NOT NULL,"
        "  avg_dose_rate REAL,"
        "  max_dose_rate REAL,"
        "  dose_maed_acc REAL,"
        "  dose_gamma_acc REAL,"
        "  dose_neutron_acc REAL,"
        "  period_mode TEXT NOT NULL,"
        "  thresholds TEXT"
        ")";
    if (!q.exec(createEmer)) {
        qWarning() << "Failed to create emergency_log table:" << q.lastError().text();
        ok = false;
    } else {
        q.exec("CREATE INDEX IF NOT EXISTS idx_emer_ts ON emergency_log(timestamp)");
    }

    if (!ok) {
        qWarning() << "Journals creation finished with errors";
    } else {
        qDebug() << "Journals tables created successfully in main database.";
    }
}

void DataBase::reloadDatabase()
{
    clear();
    readOptions();

    readSupportedDevices();
    QHash<int, DeviceType*> sortedDeviceTypess;
    DeviceType* devType;
    foreach(devType, allSupportedDevices)
        sortedDeviceTypess[devType->getId()] = devType;

    readUsers(sortedDeviceTypess);

    readGroups();
    QHash<int, SharedGroup> sortedGroups;
    SharedGroup group;
    foreach(group, allGroups)
        sortedGroups[group->getId()] = group;

    linkUsers2Groups(sortedGroups);
    readThresholds();
    linkThresholds2Groups(sortedGroups);
}

void DataBase::readOptions()
{
    QSqlQuery query(QLatin1String("SELECT settings, interval, edColors, medColors FROM 'Options'"));
    //QSqlRecord record = query.record();

    if (query.next())
    {
        int settings = query.value(0).toInt();
        options.setUnit(static_cast<Measure>(settings & 0x03));
        options.setClearHistory(settings & OPT_DEL_HISTORY);
        options.setSynchDateTime(settings & OPT_SYNCH_DATE);
        options.setTurnOffDevice(settings & OPT_TURN_OFF_DEVICE);
        options.setUnlinkDevice(settings & OPT_UNLINK_DEVICE);

        options.setInterval(query.value(1).toUInt());

        QDataStream streamEd(query.value(2).toByteArray());
        QDataStream streamMed(query.value(3).toByteArray());
        for (int i = 0; i < AllChannels; ++i)
        {
            QColor color;
            streamEd >> color;
            options.setEDcolor(static_cast<Channel>(i), color);
            streamMed >> color;
            options.setMEDcolor(static_cast<Channel>(i), color);
        }
    }
}

void DataBase::readGroups()
{
    QSqlQuery query(QLatin1String("SELECT * FROM 'Groups'"));
    QSqlRecord record = query.record();
    int idCol = record.indexOf(QLatin1String("id")); // индекс поля id
    int nameCol = record.indexOf(QLatin1String("name"));
    int descrCol = record.indexOf(QLatin1String("description"));
    int accessCol = record.indexOf(QLatin1String("access"));

    while (query.next())
    {
        SharedGroup group(new Group(query.value(idCol).toInt()));
        group->setName(query.value(nameCol).toString());
        group->setDescription(query.value(descrCol).toString());
        group->setRights(AccessRights(query.value(accessCol).toInt()));
        allGroups.append(group);
    }
}

void DataBase::readUsers(const QHash<int, DeviceType*>& sortedDeviceTypess)
{
    QSqlQuery query(QLatin1String("SELECT * FROM 'Users'"));
    QSqlRecord record = query.record();
    int idCol = record.indexOf(QLatin1String("id")); // индекс поля id
    int firstnameCol = record.indexOf(QLatin1String("firstname"));
    int middlenameCol = record.indexOf(QLatin1String("middlename"));
    int surnameCol = record.indexOf(QLatin1String("surname"));
    int departmentCol = record.indexOf(QLatin1String("department"));
    int birthdayCol = record.indexOf(QLatin1String("birthday"));
    int sexCol = record.indexOf(QLatin1String("sex"));
    int photoCol = record.indexOf(QLatin1String("photo"));
    int accessCol = record.indexOf(QLatin1String("access"));
    int loginCol = record.indexOf(QLatin1String("login"));
    int passwordCol = record.indexOf(QLatin1String("password"));
    int usageCol = record.indexOf(QLatin1String("usageReason"));
    int commentCol = record.indexOf(QLatin1String("comment"));
    int deviceIdCol = record.indexOf(QLatin1String("deviceId"));
    int deviceSerialCol = record.indexOf(QLatin1String("deviceSerial"));
    int assignDateCol = record.indexOf(QLatin1String("assignDate"));

    while (query.next())
    {
        int accessBits = query.value(accessCol).toInt();
        Role role = RoleUser;
        if (USER_IS_ADMIN & accessBits)
            role = RoleAdmin;
        else if (USER_IS_OPER & accessBits)
            role = RoleOper;

        SharedUser user(new User(query.value(idCol).toInt(), role,
                                 static_cast<Sex>(query.value(sexCol).toInt())));
        if (accessBits & CAN_USE_DEVICE)
            user->setDeviceAllowed(true);
        user->setFirstname(query.value(firstnameCol).toString());
        if (!query.value(middlenameCol).isNull())
            user->setMiddlename(query.value(middlenameCol).toString());
        user->setSurname(query.value(surnameCol).toString());
        if (!query.value(departmentCol).isNull())
            user->setDepartment(query.value(departmentCol).toString());
        user->setBirthday(query.value(birthdayCol).toDate());
        if (!query.value(photoCol).isNull())
        {
            QPixmap picture;
            picture.loadFromData(query.value(photoCol).toByteArray());
            user->setPhoto(picture);
        }
        if (!query.value(loginCol).isNull())
            user->setLogin(query.value(loginCol).toString());
        if (!query.value(passwordCol).isNull())
            user->setPassword(query.value(passwordCol).toString());
        if (!query.value(usageCol).isNull())
            user->setUsageReason(query.value(usageCol).toString());
        if (!query.value(commentCol).isNull())
            user->setComment(query.value(commentCol).toString());
        if (!query.value(deviceIdCol).isNull() && !query.value(deviceSerialCol).isNull())
        {
            int deviceId = query.value(deviceIdCol).toInt();
            int serial = query.value(deviceSerialCol).toInt();
            QDateTime time = query.value(assignDateCol).toDateTime();
            if (sortedDeviceTypess.contains(deviceId))
                user->linkDevice(SharedDevice(new Device(sortedDeviceTypess.value(deviceId), serial, time)));
        }

        allUsers.append(user);
    }
}

void DataBase::readThresholds()
{
    QSqlQuery query(QLatin1String("SELECT * FROM 'Thresholds'"));
    QSqlRecord record = query.record();
    int idCol = record.indexOf(QLatin1String("id")); // индекс поля id
    int nameCol = record.indexOf(QLatin1String("name"));
    int isUserCol = record.indexOf(QLatin1String("isUser"));
    int channelCol = record.indexOf(QLatin1String("channel"));
    int periodCol = record.indexOf(QLatin1String("period"));
    int valueCol = record.indexOf(QLatin1String("value"));

    while (query.next())
    {
        SharedThreshold threshold(new Threshold(query.value(idCol).toInt(),
                                                query.value(isUserCol).toInt() != 0,
                                                query.value(nameCol).toString()));
        threshold->setChannel(static_cast<Channel>(query.value(channelCol).toInt()));
        threshold->setPeriod(query.value(periodCol).toInt());
        threshold->setThreshold(UnitConverter::from_mSv(query.value(valueCol).toDouble()));

        allThresholds.append(threshold);
    }
}

void DataBase::linkUsers2Groups(const QHash<int, SharedGroup>& sortedGroups)
{
    QHash<int, SharedUser> sortedUsers;

    SharedUser user;
    foreach(user, allUsers)
        sortedUsers[user->getId()] = user;

    QSqlQuery query(QLatin1String("SELECT * FROM 'Users2Groups'"));
    QSqlRecord record = query.record();
    int userIdCol = record.indexOf(QLatin1String("userId"));
    int groupIdCol = record.indexOf(QLatin1String("groupId"));
    while (query.next())
    {
        int userId = query.value(userIdCol).toInt();
        int groupId = query.value(groupIdCol).toInt();
        if (sortedUsers.contains(userId) && sortedGroups.contains(groupId))
            addUserToGroup(sortedUsers.value(userId), sortedGroups.value(groupId));
    }
}

void DataBase::linkThresholds2Groups(const QHash<int, SharedGroup> &sortedGroups)
{
    SharedThreshold threshold;
    foreach(threshold, allThresholds)
    {
        if (!threshold->isUser())
        {
            QList<SharedGroup> groups;

            QSqlQuery query(QString::fromLatin1("SELECT groupId FROM 'GroupThresholds' WHERE thresholdId = %1").arg(threshold->getId()));
            while (query.next())
            {
                int groupId = query.value(0).toInt();
                if (sortedGroups.contains(groupId))
                    groups.append(sortedGroups.value(groupId));
            }

            if (!groups.isEmpty())
            {
                threshold->setGroups(groups);
                SharedGroup group;
                foreach(group, groups)
                    group->addThreshold(threshold);
            }
        }
    }
}

void DataBase::readSupportedDevices()
{
    QSqlQuery query(QLatin1String("SELECT * FROM 'DeviceType'"));
    QSqlRecord record = query.record();
    int idCol = record.indexOf(QLatin1String("id"));
    int nameCol = record.indexOf(QLatin1String("name"));
    int connectorCol = record.indexOf(QLatin1String("connector"));
    while (query.next())
    {
        DeviceType* devType = new DeviceType(query.value(idCol).toInt(),
                                             query.value(nameCol).toString(),
                                             query.value(connectorCol).toString());
        allSupportedDevices.append(devType);
    }
}


double DataBase::getUserDoseLevel(quint16 days, SharedUser user)
{
    QSqlQuery query;
    if (user)
    {
        //доза для конкретного пользователя
        query.prepare(QLatin1String("SELECT SUM(value) FROM 'Events' WHERE userId = ? AND "
                                    "dateTime >= ? AND dateTime < ? AND eventType = ?"));
        query.addBindValue(user->getId());
    }
    else
    {
        //общая пользовательская доза - это нужно?
        query.prepare(QLatin1String("SELECT SUM(value) FROM 'Events' WHERE "
                                    "dateTime >= ? AND dateTime < ? AND eventType = ?"));
    }
    QDate endDate = QDate::currentDate().addDays(1);
    QDate startDate = endDate.addDays(-(days + 1));
    query.addBindValue(startDate);
    query.addBindValue(endDate);
    query.addBindValue(ValueMED);

    if (!query.exec())
        return 0.0; //todo: сообщить об ошибке?
    if (query.next())
        return UnitConverter::from_mSv(query.value(0).toDouble());
    return 0.0;
}

double DataBase::getGroupDoseLevel(quint16 days, const SharedGroup& group)
{
    /*double groupDose = 0;
    SharedUser user;
    foreach(user, group->getUsers())
        groupDose += getUserDoseLevel(days, user);
    return groupDose;*/

    if (group->getUsers().isEmpty())
        return 0;
    QString queryStr = QLatin1String("SELECT SUM(value) FROM 'Events' WHERE dateTime >= ? AND dateTime < ? AND eventType = ? AND (");
    SharedUser user;
    bool firstTime = true;
    foreach(user, group->getUsers())
    {
        queryStr.append(QLatin1String(firstTime ? "userId = ?" : " OR userId = ?"));
        firstTime = false;
    }
    queryStr.append(')');

    QSqlQuery query;
    query.prepare(queryStr);
    QDate endDate = QDate::currentDate().addDays(1);
    QDate startDate = endDate.addDays(-(days + 1));
    query.addBindValue(startDate);
    query.addBindValue(endDate);
    query.addBindValue(ValueMED);
    foreach(user, group->getUsers())
        query.addBindValue(user->getId());
    if (!query.exec())
        return 0.0; //todo: сообщить об ошибке?
    if (query.next())
        return UnitConverter::from_mSv(query.value(0).toDouble());
    return 0.0;
}

void DataBase::getDeviceAssignmentHistory(QList<Event>& history, const QDate& start, const QDate& end, const DeviceType* deviceType /*= NULL - all devices*/)
{
    QString queryStr = deviceType ?
                         QLatin1String("SELECT dateTime, userId, deviceId, deviceSerial, eventType, comment "
                                       "FROM 'Events' WHERE (eventType = ? OR eventType = ?) AND "
                                       "(dateTime >= ? AND dateTime < ?) AND deviceId = ? ORDER BY id DESC") :
                         QLatin1String("SELECT dateTime, userId, deviceId, deviceSerial, eventType, comment "
                                       "FROM 'Events' WHERE (eventType = ? OR eventType = ?) AND "
                                       "(dateTime >= ? AND dateTime < ?) ORDER BY id DESC");
    QSqlQuery query;
    query.prepare(queryStr);
    query.addBindValue(DeviceAssigned);
    query.addBindValue(DeviceUnassigned);
    query.addBindValue(start);
    query.addBindValue(end.addDays(1));
    if (deviceType)
        query.addBindValue(deviceType->getId());
    if (query.exec())
    {
        QSqlRecord record = query.record();
        int dateTimeCol = record.indexOf(QLatin1String("dateTime"));
        int devIdCol = record.indexOf(QLatin1String("deviceId"));
        int userIdCol = record.indexOf(QLatin1String("userId"));
        int devSerialCol = record.indexOf(QLatin1String("deviceSerial"));
        int eventTypeCol = record.indexOf(QLatin1String("eventType"));
        int commentCol = record.indexOf(QLatin1String("comment"));

        while (query.next())
        {
            Event event;
            event.atTime = query.value(dateTimeCol).toDateTime();

            if (deviceType)
                event.deviceType = deviceType;
            else
            {
                int deviceTypeId = query.value(devIdCol).toInt();
                const DeviceType* devType;
                foreach (devType, allSupportedDevices)
                {
                    if (devType->getId() == deviceTypeId)
                    {
                        event.deviceType = devType;
                        break;
                    }
                }
            }

            if (!query.value(userIdCol).isNull())
            {
                int userId = query.value(userIdCol).toInt();
                SharedUser user;
                foreach(user, allUsers)
                {
                    if (user->getId() == userId)
                    {
                        event.user = user;
                        break;
                    }
                }
            }

            event.deviceSerial = query.value(devSerialCol).toInt();
            event.eventType = static_cast<EventType>(query.value(eventTypeCol).toInt());
            if (!query.value(commentCol).isNull())
                event.comment = query.value(commentCol).toString();

            history.append(event);
        }
    }
}

void DataBase::getUserHistory(QList<Event>& history, const QDate& start, const QDate& end, const SharedUser& user)
{
    QSqlQuery query;
    query.prepare(QLatin1String("SELECT * FROM 'Events' WHERE userId = ? AND (dateTime >= ? AND dateTime < ?)"
                                "ORDER BY id DESC"));
    query.addBindValue(user->getId());
    query.addBindValue(start);
    query.addBindValue(end.addDays(1));
    if (query.exec())
    {
        QSqlRecord record = query.record();
        int dateTimeCol = record.indexOf(QLatin1String("dateTime"));
        int devIdCol = record.indexOf(QLatin1String("deviceId"));
        int devSerialCol = record.indexOf(QLatin1String("deviceSerial"));
        int eventTypeCol = record.indexOf(QLatin1String("eventType"));
        int valueCol = record.indexOf(QLatin1String("value"));
        int channelCol = record.indexOf(QLatin1String("channel"));
        int commentCol = record.indexOf(QLatin1String("comment"));

        while (query.next())
        {
            Event event;
            event.atTime = query.value(dateTimeCol).toDateTime();
            event.user = user;

            int deviceTypeId = query.value(devIdCol).toInt();
            const DeviceType* devType;
            foreach (devType, allSupportedDevices)
            {
                if (devType->getId() == deviceTypeId)
                {
                    event.deviceType = devType;
                    break;
                }
            }
            event.deviceSerial = query.value(devSerialCol).toInt();
            event.eventType = static_cast<EventType>(query.value(eventTypeCol).toInt());
            if (!query.value(valueCol).isNull())
                event.value = UnitConverter::from_mSv(query.value(valueCol).toDouble());
            if (!query.value(channelCol).isNull())
                event.channel = static_cast<Channel>(query.value(channelCol).toInt());
            if (!query.value(commentCol).isNull())
                event.comment = query.value(commentCol).toString();

            history.append(event);
        }
    }
}

void DataBase::setHistoryFromDevice(const QList<Event>& history)
{
    if (history.isEmpty())
        return;

    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();
    bool ok = true;

    QSqlQuery query;
    query.prepare(QLatin1String("INSERT INTO 'Events' (dateTime, userId, deviceId, deviceSerial, eventType, value, channel, comment) "
                                "VALUES (:dateTime, :userId, :deviceId, :deviceSerial, :eventType, :value, :channel, :comment)"));

    for (QList<Event>::const_iterator it = history.constBegin(); ok && it != history.constEnd(); ++it)
    {
        const Event& event = *it;

        query.bindValue(QLatin1String(":dateTime"), event.atTime);
        query.bindValue(QLatin1String(":userId"), event.user->getId());
        query.bindValue(QLatin1String(":deviceId"), event.deviceType->getId());
        query.bindValue(QLatin1String(":deviceSerial"), event.deviceSerial);
        query.bindValue(QLatin1String(":eventType"), event.eventType);
        query.bindValue(QLatin1String(":value"), event.value);
        query.bindValue(QLatin1String(":channel"), event.channel);
        query.bindValue(QLatin1String(":comment"), event.comment);

        ok = query.exec();
    }

    if (ok)
    {
        if (inTransaction)
            ok = db.commit();
        if (ok)
            emit historyAdded();
    }
    else
    {
        //todo: сообщить об ошибке?
        //QSqlError err = query.lastError();
        if (inTransaction)
            db.rollback();
    }
}

bool DataBase::login(const QString& login, const QString& password)
{
    loggedUser = findUser(login, password);
    return !loggedUser.isNull();
}

bool DataBase::checkAdminCredentials(const QString& login, const QString& password)
{
    SharedUser user = findUser(login, password);
    return user && user->isAdministrator();
}

void DataBase::changeOptions(const OptionsData& newOptions)
{
    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    query.prepare(QLatin1String("UPDATE 'Options' SET settings = ?, interval = ?, edColors = ?, medColors = ?"));

    int settings = 0;
    if (newOptions.clearHistory)
        settings |= OPT_DEL_HISTORY;
    if (newOptions.synchDateTime)
        settings |= OPT_SYNCH_DATE;
    if (newOptions.turnOffDevice)
        settings |= OPT_TURN_OFF_DEVICE;
    if (newOptions.unlinkDevice)
        settings |= OPT_UNLINK_DEVICE;
    settings |= newOptions.unit;
    query.addBindValue(settings);

    query.addBindValue(newOptions.interval);

    QByteArray ed, med;
    QDataStream streamEd(&ed, QIODevice::WriteOnly), streamMed(&med, QIODevice::WriteOnly);
    for (int i = 0; i < AllChannels; ++i)
    {
        streamEd << newOptions.edColors[i];
        streamMed << newOptions.medColors[i];
    }

    query.addBindValue(ed, QSql::In | QSql::Binary);
    query.addBindValue(med, QSql::In | QSql::Binary);

    if (query.exec())
    {
        bool ok = true;
        if (inTransaction)
            ok = db.commit();
        if (ok)
        {
            options.setClearHistory(newOptions.clearHistory);
            options.setSynchDateTime(newOptions.synchDateTime);
            options.setTurnOffDevice(newOptions.turnOffDevice);
            options.setUnlinkDevice(newOptions.unlinkDevice);
            options.setInterval(newOptions.interval);
            Measure oldUnit = options.getUnit();
            options.setUnit(newOptions.unit);
            options.setEDcolor(Alpha, newOptions.edColors[Alpha]);
            options.setEDcolor(Beta, newOptions.edColors[Beta]);
            options.setEDcolor(Gamma, newOptions.edColors[Gamma]);
            options.setEDcolor(Neutron, newOptions.edColors[Neutron]);
            options.setMEDcolor(Alpha, newOptions.medColors[Alpha]);
            options.setMEDcolor(Beta, newOptions.medColors[Beta]);
            options.setMEDcolor(Gamma, newOptions.medColors[Gamma]);
            options.setMEDcolor(Neutron, newOptions.medColors[Neutron]);

            emit optionsChanged();
            if (options.getUnit() != oldUnit)
            {
                SharedThreshold threshold;
                foreach(threshold, allThresholds)
                    threshold->setThreshold(UnitConverter::from_mSv(UnitConverter::to_mSv(threshold->getThreshold()))); //todo: можно и оптимальнее
                emit thresholdsUpdated();
            }
        }
    }
    else
    {
        //todo: сообщить об ошибке?
        //QSqlError err = query.lastError();
        if (inTransaction)
            db.rollback();
    }
}

void DataBase::updateThresholds(const QList<DBAction>& actions,
                                const QList<ThresholdData*>& data,
                                const QList<SharedThreshold>& thresholds)
{
    if (!actions.isEmpty() && actions.size() == data.size() && data.size() == thresholds.size())
    {
        QHash<int, int> insertedThresholdsId;

        QSqlDatabase& db = getDB();
        bool inTransaction = db.transaction();

        QSqlQuery query;

        bool ok = true;

        for (int i = 0; ok && i < actions.size(); ++i)
        {
            if (Delete == actions[i])
            {
                SharedThreshold threshold = thresholds[i];
                query.clear();
                ok = query.exec(QString::fromLatin1("DELETE FROM 'Thresholds' WHERE id = %1").arg(threshold->getId()));
                if (ok && !threshold->isUser())
                {
                    query.clear();
                    ok = query.exec(QString::fromLatin1("DELETE FROM 'GroupThresholds' WHERE thresholdId = %1").arg(threshold->getId()));
                }
            }
            else if (Insert == actions[i])
            {
                query.clear();
                query.prepare(QLatin1String("INSERT INTO 'Thresholds' (name, channel, period, value, isUser) VALUES (?, ?, ?, ?, ?)"));
                query.addBindValue(data[i]->name);
                query.addBindValue(data[i]->channel);
                query.addBindValue(data[i]->period);
                query.addBindValue(UnitConverter::to_mSv(data[i]->threshold));
                query.addBindValue(data[i]->isUserThreshold ? 1 : 0);
                ok = query.exec();
                if (ok)
                {
                    insertedThresholdsId[i] = query.lastInsertId().toInt();
                    if (!data[i]->isUserThreshold)
                    {
                        SharedGroup group;
                        foreach(group, data[i]->groups)
                        {
                            query.clear();
                            ok = query.exec(QString::fromLatin1("INSERT INTO 'GroupThresholds' (thresholdId, groupId) VALUES (%1, %2)").arg(insertedThresholdsId[i]).arg(group->getId()));
                            if (!ok)
                                break;
                        }
                    }
                }
            }
            else if (Update == actions[i])
            {
                SharedThreshold threshold = thresholds[i];
                query.clear();
                query.prepare(QString::fromLatin1("UPDATE 'Thresholds' SET name = ?, channel = ?, period = ?, value = ? WHERE id = %1").arg(threshold->getId()));
                query.addBindValue(data[i]->name);
                query.addBindValue(data[i]->channel);
                query.addBindValue(data[i]->period);
                query.addBindValue(UnitConverter::to_mSv(data[i]->threshold));
                ok = query.exec();
                if (ok && !threshold->isUser())
                {
                    query.clear();
                    ok = query.exec(QString::fromLatin1("DELETE FROM 'GroupThresholds' WHERE thresholdId = %1").arg(threshold->getId()));
                    if (ok)
                    {
                        SharedGroup group;
                        foreach(group, data[i]->groups)
                        {
                            query.clear();
                            ok = query.exec(QString::fromLatin1("INSERT INTO 'GroupThresholds' (thresholdId, groupId) VALUES (%1, %2)").arg(threshold->getId()).arg(group->getId()));
                            if (!ok)
                                break;
                        }
                    }
                }
            }
        }

        if (ok && inTransaction)
            ok = db.commit();

        if (ok)
        {
            for (int i = 0; i < actions.size(); ++i)
            {
                if (Delete == actions[i])
                {
                    allThresholds.removeOne(thresholds[i]);
                    SharedGroup group;
                    foreach(group, thresholds[i]->getGroups())
                        group->delThreshold(thresholds[i]);
                }
                else if (Insert == actions[i])
                {
                    SharedThreshold threshold(new Threshold(insertedThresholdsId.value(i), data[i]->isUserThreshold,
                                                            data[i]->name));
                    threshold->setChannel(data[i]->channel);
                    threshold->setThreshold(data[i]->threshold);
                    threshold->setPeriod(data[i]->period);
                    threshold->setGroups(data[i]->groups);
                    allThresholds.append(threshold);
                    if (!data[i]->isUserThreshold)
                    {
                        SharedGroup group;
                        foreach(group, threshold->getGroups())
                            group->addThreshold(threshold);
                    }
                }
                else if (Update == actions[i])
                {
                    SharedThreshold threshold = thresholds[i];
                    threshold->setName(data[i]->name);
                    threshold->setChannel(data[i]->channel);
                    threshold->setThreshold(data[i]->threshold);
                    threshold->setPeriod(data[i]->period);
                    if (!threshold->isUser())
                    {
                        SharedGroup group;
                        foreach(group, threshold->getGroups())
                            group->delThreshold(threshold);
                        threshold->setGroups(data[i]->groups);
                        foreach(group, threshold->getGroups())
                            group->addThreshold(threshold);
                    }
                }
            }

            emit thresholdsUpdated();
        }
        else
        {
            if (inTransaction)
                db.rollback();
        }
    }
}

Error DataBase::addUser(const UserData& userInfo)
{
    Error ret = checkUserData(SharedUser(NULL), userInfo);
    if (AllOK != ret.getType())
        return ret;

    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    query.prepare(QLatin1String("INSERT INTO 'Users' (firstname, middlename, surname, department, birthday, sex, photo, access, login, password, usageReason, comment)"
                                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)"));

    query.addBindValue(userInfo.firstname);
    query.addBindValue(userInfo.middlename.isEmpty() ? QVariant() : userInfo.middlename);
    query.addBindValue(userInfo.surname);
    query.addBindValue(userInfo.department.isEmpty() ? QVariant() : userInfo.department);
    query.addBindValue(userInfo.birthday);
    query.addBindValue(static_cast<int>(userInfo.sex));

    if (userInfo.photo.isNull())
        query.addBindValue(QVariant());
    else
    {
        QByteArray bArray;
        QBuffer buffer(&bArray);
        buffer.open(QIODevice::WriteOnly);
        if (userInfo.photo.save(&buffer, "PNG"))
            query.addBindValue(bArray);
        else
        {
            //todo: inform
            query.addBindValue(QVariant());
        }
    }

    int accessBits = RoleOper == userInfo.role ? USER_IS_OPER : 0;
    if (userInfo.deviceAllowed)
        accessBits |= CAN_USE_DEVICE;
    query.addBindValue(accessBits);

    if (RoleOper == userInfo.role)
    {
        query.addBindValue(userInfo.login);
        query.addBindValue(userInfo.password);
    }
    else
    {
        query.addBindValue(QVariant());
        query.addBindValue(QVariant());
    }
    query.addBindValue(userInfo.reason.isEmpty() ? QVariant() : userInfo.reason);
    query.addBindValue(userInfo.comment.isEmpty() ? QVariant() : userInfo.comment);

    bool ok = query.exec();
    int userId = ok ? query.lastInsertId().toInt() : INVALID_ID;

    if (ok)
    {
        SharedGroup group;
        foreach(group, userInfo.groupsBelogsTo)
        {
            query.clear();
            ok = query.exec(QString::fromLatin1("INSERT INTO 'Users2Groups' (userId, groupId) VALUES (%1, %2)").arg(userId).arg(group->getId()));
            if (!ok)
                break;
        }

        if (ok && inTransaction)
            ok = db.commit();
    }

    if (ok)
    {
        SharedUser user = SharedUser(new User(userId, userInfo.role, userInfo.sex));
        user->setFirstname(userInfo.firstname);
        user->setMiddlename(userInfo.middlename);
        user->setSurname(userInfo.surname);
        user->setDepartment(userInfo.department);
        user->setComment(userInfo.comment);
        user->setLogin(user->isUser() ? QString() : userInfo.login);
        user->setPassword(user->isUser() ? QString() : userInfo.password);
        user->setPhoto(userInfo.photo);
        user->setBirthday(userInfo.birthday);
        user->setDeviceAllowed(userInfo.deviceAllowed);
        user->setUsageReason(userInfo.reason);
        moveUserToGroups(user, userInfo.groupsBelogsTo);
        allUsers.append(user);

        emit userAdded(user);
    }
    else
    {
        ret = Error(SqlError, db.lastError().text());
        if (inTransaction)
            db.rollback();
    }

    return ret;
}

void DataBase::assignDeviceToUser(const SharedUser& user, const DeviceType* device, int serial, const QDateTime& assignmentTime, const QString& comment)
{
    if (!user->getLinkedDevice().isNull())
        return; //todo: error

    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    query.prepare(QString::fromLatin1("UPDATE 'Users' SET deviceId = %1, deviceSerial = %2, assignDate = ? WHERE id = %3").
                  arg(device->getId()).arg(serial).arg(user->getId()));
    QDateTime when = assignmentTime.isNull() ? QDateTime::currentDateTime() : assignmentTime;
    query.addBindValue(when);
    bool ok = query.exec();
    if (ok)
    {
        Event event;
        event.atTime = when;
        event.eventType = DeviceAssigned;
        event.user = user;
        event.deviceType = device;
        event.deviceSerial = serial;
        event.comment = comment;
        ok = addToHistory(event);
        if (ok && inTransaction)
            ok = db.commit();
    }

    if (ok)
    {
        user->linkDevice(SharedDevice(new Device(device, serial, when)));
        emit userUpdated(user);
        emit historyAdded();
    }
    else
    {
        QSqlError err = db.lastError();
        if (inTransaction)
            db.rollback();
    }
}

void DataBase::unassignDeviceFromUser(const SharedUser& user)
{
    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    query.prepare(QString::fromLatin1("UPDATE 'Users' SET deviceId = ?, deviceSerial = ?, assignDate = ? WHERE id = %1").arg(user->getId()));
    query.addBindValue(QVariant());
    query.addBindValue(QVariant());
    query.addBindValue(QVariant());
    bool ok = query.exec();
    if (ok)
    {
        Event event;
        event.eventType = DeviceUnassigned;
        event.user = user;
        event.deviceType = user->getLinkedDevice()->getType();
        event.deviceSerial = user->getLinkedDevice()->getSerial();
        ok = addToHistory(event);
        if (ok && inTransaction)
            ok = db.commit();
    }

    if (ok)
    {
        user->linkDevice(SharedDevice(NULL));
        emit userUpdated(user);
        emit historyAdded();
    }
    else
    {
        if (inTransaction)
            db.rollback();
    }
}

Error DataBase::updateUser(const SharedUser& user, const UserData& userInfo)
{
    Error ret = checkUserData(user, userInfo);
    if (AllOK != ret.getType())
        return ret;

    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    const char* queryStr = userInfo.photo.isNull() ?

                "UPDATE 'Users' SET firstname = ?, middlename = ?, surname = ?, department = ?,"
                "birthday = ?, sex = ?, access = ?, login = ?, password = ?, usageReason = ?, comment = ? "
                "WHERE id = %1" :

                "UPDATE 'Users' SET firstname = ?, middlename = ?, surname = ?, department = ?, birthday = ?, "
                "sex = ?, photo = ?, access = ?, login = ?, password = ?, usageReason = ?, comment = ? "
                "WHERE id = %1";

    query.prepare(QString::fromLatin1(queryStr).arg(user->getId()));

    query.addBindValue(userInfo.firstname);
    query.addBindValue(userInfo.middlename.isEmpty() ? QVariant() : userInfo.middlename);
    query.addBindValue(userInfo.surname);
    query.addBindValue(userInfo.department.isEmpty() ? QVariant() : userInfo.department);
    query.addBindValue(userInfo.birthday);
    query.addBindValue(static_cast<int>(userInfo.sex));

    if (!userInfo.photo.isNull())
    {
        QByteArray bArray;
        QBuffer buffer(&bArray);
        buffer.open(QIODevice::WriteOnly);
        if (userInfo.photo.save(&buffer, "PNG"))
            query.addBindValue(bArray);
        else
        {
            //todo: inform
            query.addBindValue(QVariant());
        }
    }

    int accessBits = RoleUser == userInfo.role ? 0 : USER_IS_OPER;
    if (user->isAdministrator())
        accessBits |= USER_IS_ADMIN;
    if (userInfo.deviceAllowed)
        accessBits |= CAN_USE_DEVICE;
    query.addBindValue(accessBits);

    if (RoleUser == userInfo.role)
    {
        query.addBindValue(QVariant());
        query.addBindValue(QVariant());
    }
    else
    {
        query.addBindValue(userInfo.login);
        query.addBindValue(userInfo.password);
    }
    query.addBindValue(userInfo.reason.isEmpty() ? QVariant() : userInfo.reason);
    query.addBindValue(userInfo.comment.isEmpty() ? QVariant() : userInfo.comment);

    bool ok = query.exec();
    if (ok)
    {
        query.clear();
        ok = query.exec(QString::fromLatin1("DELETE FROM 'Users2Groups' WHERE userId = %1").arg(user->getId()));

        if (ok)
        {
            SharedGroup group;
            foreach(group, userInfo.groupsBelogsTo)
            {
                query.clear();
                ok = query.exec(QString::fromLatin1("INSERT INTO 'Users2Groups' (userId, groupId) VALUES (%1, %2)").arg(user->getId()).arg(group->getId()));
                if (!ok)
                    break;
            }
            if (ok && inTransaction)
                ok = db.commit();
        }
    }

    if (ok)
    {
        user->setFirstname(userInfo.firstname);
        user->setMiddlename(userInfo.middlename);
        user->setSurname(userInfo.surname);
        user->setDepartment(userInfo.department);
        user->setComment(userInfo.comment);
        user->setSex(userInfo.sex);
        user->setRole(userInfo.role);
        user->setLogin(user->isUser() ? QString() : userInfo.login);
        user->setPassword(user->isUser() ? QString() : userInfo.password);
        if (!userInfo.photo.isNull())
            user->setPhoto(userInfo.photo);
        user->setBirthday(userInfo.birthday);
        user->setDeviceAllowed(userInfo.deviceAllowed);
        user->setUsageReason(userInfo.reason);
        moveUserToGroups(user, userInfo.groupsBelogsTo);

        emit userUpdated(user);
    }
    else
    {
        ret = Error(SqlError, db.lastError().text());
        if (inTransaction)
            db.rollback();
    }

    return ret;
}

Error DataBase::delUser(const SharedUser& user)
{
    //проверим, что у пользователя нет истории
    QSqlQuery query;
    if (!query.exec(QString::fromLatin1("SELECT userId FROM 'Events' WHERE userId = %1 LIMIT 1").arg(user->getId())))
        return Error(SqlError, query.lastError().text());
    if (query.next())
        return Error(UserDetails,
                     QString::fromUtf8("Невозможно удалить пользователя %1 %2 %3. Пользователь имеет историю.").arg(
                         user->getSurname(), user->getFirstname(), user->getMiddlename()));

    Error ret;

    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    bool ok = query.exec(QString::fromLatin1("DELETE FROM 'Users' WHERE id = %1").arg(user->getId()));
    if (ok)
    {
        query.clear();
        ok = query.exec(QString::fromLatin1("DELETE FROM 'Users2Groups' WHERE userId = %1").arg(user->getId()));
        if (ok && inTransaction)
            ok = db.commit();
    }

    if (ok)
    {
        if (allUsers.removeOne(user))
        {
            QList<SharedGroup> emptyList;
            moveUserToGroups(user, emptyList);
            emit userDeleted(user);
        }
    }
    else
    {
        ret = Error(SqlError, db.lastError().text());
        if (inTransaction)
            db.rollback();
    }

    return ret;
}

void DataBase::addGroup(const GroupData& data)
{
    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    query.prepare(QLatin1String("INSERT INTO 'Groups' (name, description, access) VALUES (?, ?, ?)"));

    query.addBindValue(data.name);
    query.addBindValue(data.description);
    query.addBindValue(data.access.getRawRights());

    if (query.exec())
    {
        bool ok = true;
        if (inTransaction)
            ok = db.commit();
        if (ok)
        {
            SharedGroup group(new Group(query.lastInsertId().toInt()));
            group->setName(data.name);
            group->setDescription(data.description);
            group->setRights(data.access);
            allGroups.append(group);

            emit groupAdded(group);
        }
    }
    else
    {
        if (inTransaction)
            db.rollback();
    }
}

void DataBase::editGroupParam(const SharedGroup& group, const GroupData& data)
{
    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    query.prepare(QLatin1String("UPDATE 'Groups' SET name = ?, description = ?, access = ? WHERE id = ?"));

    query.addBindValue(data.name);
    query.addBindValue(data.description);
    query.addBindValue(data.access.getRawRights());
    query.addBindValue(group->getId());

    if (query.exec())
    {
        bool ok = true;
        if (inTransaction)
            ok = db.commit();
        if (ok)
        {
            group->setName(data.name);
            group->setDescription(data.description);
            group->setRights(data.access);

            emit groupUpdated(group);
        }
    }
    else
    {
        if (inTransaction)
            db.rollback();
    }
}

void DataBase::delGroup(const SharedGroup& groupToDelete, const SharedGroup& groupMoveUsersTo)
{
    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    bool ok = query.exec(QString::fromLatin1("DELETE FROM 'Groups' WHERE id = %1").arg(groupToDelete->getId()));
    if (ok)
    {
        query.clear();
        ok = query.exec(QString::fromLatin1("DELETE FROM 'Users2Groups' WHERE groupId = %1").arg(groupToDelete->getId()));
        if (ok)
        {
            SharedUser user;
            foreach(user, groupToDelete->getUsers())
            {
                if (user->getGroups().size() == 1 && user->getGroups().contains(groupToDelete))
                {
                    query.clear();
                    ok = query.exec(QString::fromLatin1("INSERT INTO 'Users2Groups' (userId, groupId) VALUES (%1, %2)").arg(user->getId()).arg(groupMoveUsersTo->getId()));
                    if (!ok)
                        break;
                }
            }
            if (ok)
            {
                SharedThreshold threshold;
                foreach (threshold, groupToDelete->getThresholds())
                {
                    query.clear();
                    ok = query.exec(QString::fromLatin1("DELETE FROM 'GroupThresholds' WHERE groupId = %1").arg(groupToDelete->getId()));
                    if (!ok)
                        break;
                }
            }

            if (ok && inTransaction)
                ok = db.commit();
        }
    }

    if (ok)
    {
        if (allGroups.removeOne(groupToDelete))
        {
            SharedUser user;
            foreach(user, groupToDelete->getUsers())
            {
                delUserFromGroup(user, groupToDelete);
                if (user->getGroups().size() == 0)
                    addUserToGroup(user, groupMoveUsersTo);
            }

            SharedThreshold threshold;
            foreach (threshold, groupToDelete->getThresholds()) {
                threshold->delGroup(groupToDelete);
            }

            emit groupDeleted(groupToDelete);
        }
    }
    else
    {
        QSqlError err = db.lastError();
        if (inTransaction)
            db.rollback();
    }
}

void DataBase::setDeviceUsage(const SharedGroup& group, bool enable, const QString& reason)
{
    QSqlDatabase& db = getDB();
    bool inTransaction = db.transaction();

    QSqlQuery query;
    query.prepare(enable ? QString::fromLatin1("UPDATE 'Users' SET access = access | %1 WHERE id = :id").arg(CAN_USE_DEVICE) :
                           QString::fromLatin1("UPDATE 'Users' SET access = access & %1, usageReason = :reason WHERE id = :id").arg(~CAN_USE_DEVICE));
    bool ok = true;
    SharedUser user;
    foreach(user, group->getUsers())
    {
        query.bindValue(QLatin1String(":id"), user->getId());
        if (!enable)
            query.bindValue(QLatin1String(":reason"), reason);
        ok = query.exec();
        if (!ok)
            break;
    }

    if (ok && inTransaction)
        ok = db.commit();

    if (ok)
    {
        foreach(user, group->getUsers())
        {
            user->setDeviceAllowed(enable);
            if (!enable)
                user->setUsageReason(reason);
            emit userUpdated(user);
        }
    }
    else
    {
        if (inTransaction)
            db.rollback();
    }
}



void DataBase::addUserToGroup(const SharedUser& user, const SharedGroup& group)
{
    if (!user->data.groupsBelogsTo.contains(group))
        user->data.groupsBelogsTo.append(group);
    if (!group->data.users.contains(user))
        group->data.users.append(user);
}

void DataBase::delUserFromGroup(const SharedUser& user, const SharedGroup& group)
{
    group->data.users.removeOne(user);
    user->data.groupsBelogsTo.removeOne(group);
}

void DataBase::moveUserToGroups(const SharedUser& user, const QList<SharedGroup>& newGroups)
{
    //todo: более оптимально, не нужно удалять из групп, в которые снова попадёт
    SharedGroup group;
    foreach (group, user->data.groupsBelogsTo) {
        group->data.users.removeOne(user);
    }
    foreach (group, newGroups) {
        if (!group->data.users.contains(user))
            group->data.users.append(user);
    }
    user->data.groupsBelogsTo = newGroups;
}

}

