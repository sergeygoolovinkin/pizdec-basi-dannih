#ifndef VDBTYPES_H
#define VDBTYPES_H

#include <QDate>
#include <QList>
#include <QPixmap>
#include <QString>
#include <QSqlDatabase>

#include <QSharedPointer>
#include <QMetaType>

#include "enums.h"
#include "plugin.h"

namespace VDB
{
    class User;
    class Group;
    class Device;
    class Threshold;
}

typedef QSharedPointer<VDB::User> SharedUser;
typedef QSharedPointer<VDB::Group> SharedGroup;
typedef QSharedPointer<VDB::Device> SharedDevice;
typedef QSharedPointer<VDB::Threshold> SharedThreshold;



namespace VDB
{

#define INVALID_ID -1 //todo: 0?
#define INVALID_SERIAL -1

#define DEVICE_ASSIGN_BIT 0x01
#define DEVICE_SETTINGS_BIT 0x02
#define PROGRAM_SETTINGS_BIT 0x04

/******************************************************************************/
class Error
{
public:
    Error(ErrorType type = AllOK, const QString& message = QLatin1String(""));

    ErrorType getType() const {return type;}
    const QString& getMessage() const {return message;}

private:
    ErrorType type;
    QString message;
};

/******************************************************************************/
class AccessRights
{
public:
    explicit AccessRights(int r = 0): rights(r) {}
    AccessRights(bool devAssign, bool devSettings, bool programSettings);

    bool isDeviceAssignAllowed() const {return rights & DEVICE_ASSIGN_BIT;}
    bool isDeviceSettingsAllowed() const {return rights & DEVICE_SETTINGS_BIT;}
    bool isProgramSettingsAllowed() const {return rights & PROGRAM_SETTINGS_BIT;}

    int getRawRights() const {return rights;}

private:
    int rights;
};

/******************************************************************************/
class DBObject
{
public:
    int getId() const {return id;}

protected:
    DBObject(int identifier): id(identifier) {}

private:
    int id;
};

/******************************************************************************/
struct UserData
{
    UserData(Role r = RoleUser, Sex s = Male);

    QString firstname;
    QString middlename;
    QString surname;
    QString department;
    QString comment;
    QString login;
    QString password; //todo: хранить SHA1-хеш?
    Role role;
    Sex sex;
    QPixmap photo;
    QDate birthday;
    bool deviceAllowed;
    QString reason;

    QList<SharedGroup> groupsBelogsTo;
    SharedDevice linkedDevice;
};

class User: public DBObject
{
public:
    const QString& getFirstname() const {return data.firstname;}
    const QString& getMiddlename() const {return data.middlename;}
    const QString& getSurname() const {return data.surname;}
    const QString& getDepartment() const {return data.department;}
    const QString& getComment() const {return data.comment;}
    const QString& getLogin() const {return data.login;}
    const QString& getPassword() const {return data.password;}

    QString getFullName() const;

    Role getRole() const  {return data.role;}
    bool isAdministrator() const {return RoleAdmin == data.role;}
    bool isOperator() const {return RoleOper == data.role || isAdministrator();}
    bool isUser() const {return RoleUser == data.role;}

    Sex getSex() const {return data.sex;}
    const QPixmap& getPhoto() const {return data.photo;}
    const QDate& getBirthday() const {return data.birthday;}
    bool deviceAllowed() const {return data.deviceAllowed;}
    const QString& getUsageReason() const {return data.reason;}

    AccessRights getEffectiveRights();

    const QList<SharedGroup>& getGroups() const {return data.groupsBelogsTo;}
    const SharedDevice& getLinkedDevice() const {return data.linkedDevice;}

private:
    friend class DataBase;

    explicit User(int id, Role role = RoleUser, Sex sex = Male);

    void setFirstname(const QString& newFirstname) {data.firstname = newFirstname;}
    void setMiddlename(const QString& newMiddlename) {data.middlename = newMiddlename;}
    void setSurname(const QString& newSurname) {data.surname = newSurname;}
    void setDepartment(const QString& newDepartment) {data.department = newDepartment;}
    void setComment(const QString& newComment) {data.comment = newComment;}
    void setLogin(const QString& newLogin) {data.login = newLogin;}
    void setPassword(const QString& newPassword) {data.password = newPassword;}
    void setRole(Role newRole) {data.role = newRole;}
    void setSex(Sex newSex) {data.sex = newSex;}
    void setPhoto(const QPixmap& photo) {data.photo = photo;}
    void setBirthday(const QDate& birthday) {data.birthday = birthday;}
    void setDeviceAllowed(bool allowed) {data.deviceAllowed = allowed;}
    void setUsageReason(const QString& newReason) {data.reason = newReason;}
    void linkDevice(const SharedDevice& newDevice) {data.linkedDevice = newDevice;}

private:
    UserData data;
};


/******************************************************************************/
struct GroupData
{
    QString name;
    QString description;
    AccessRights access;
    QList<SharedUser> users;
};

class Group: public DBObject
{
public:
    const QString& getName() const {return data.name;}
    const QString& getDescription() const {return data.description;}
    const AccessRights& getRights() const {return data.access;}

    const QList<SharedUser>& getUsers() const {return data.users;}
    const QList<SharedThreshold>& getThresholds() const {return thresholds;}

private:
    friend class DataBase;

    explicit Group(int id);

    void setName(const QString& newName) {data.name = newName;}
    void setDescription(const QString& newDescription) {data.description = newDescription;}
    void setRights(const AccessRights& newRights) {data.access = newRights;}

    void addThreshold(const SharedThreshold& threshold);
    void delThreshold(const SharedThreshold& threshold);

private:
    GroupData data;
    QList<SharedThreshold> thresholds;
};

/******************************************************************************/
class DeviceType: public DBObject
{
public:
    const QString& getName() const {return name;}
    const QString& getConnectorName() const {return connectorName;}

private:
    friend class DataBase;

    DeviceType(int id, const QString& name, const QString& connectorName = QLatin1String(""));

private:
    QString name;
    QString connectorName;
};

/******************************************************************************/
class Device
{
public:
    Device(const DeviceType* type, int serial, const QDateTime& assignDate);

    const DeviceType* getType() const {return type;}
    int getSerial() const {return serial;}
    const QDateTime& getDate() const {return assignDate;}

private:
    const DeviceType* type;
    int serial;
    QDateTime assignDate;
};

/*****************************************************************************/
struct OptionsData
{
    static QString channelToString(Channel channel);

    OptionsData();

    bool clearHistory;
    bool synchDateTime;
    bool turnOffDevice;
    bool unlinkDevice;

    quint16 interval;
    Measure unit;

    QColor medColors[AllChannels];
    QColor edColors[AllChannels];
};

class Options
{
public:
    bool clearHistory() const {return data.clearHistory;}
    bool synchDateTime() const {return data.synchDateTime;}
    bool turnOffDevice() const {return data.turnOffDevice;}
    bool unlinkDevice() const {return data.unlinkDevice;}

    quint16 getInterval() const {return data.interval;}
    Measure getUnit() const {return data.unit;}

    const QColor& getMEDcolor(Channel channel) const;
    const QColor& getEDcolor(Channel channel) const;

private:
    friend class DataBase;

    void setClearHistory(bool value) {data.clearHistory = value;}
    void setSynchDateTime(bool value) {data.synchDateTime = value;}
    void setTurnOffDevice(bool value) {data.turnOffDevice = value;}
    void setUnlinkDevice(bool value) {data.unlinkDevice = value;}

    void setInterval(quint16 value) {data.interval = value;}
    void setUnit(Measure value) {data.unit = value;}

    void setMEDcolor(Channel channel, const QColor& color);
    void setEDcolor(Channel channel, const QColor& color);

private:
    OptionsData data;
};

/*****************************************************************************/
struct ThresholdData
{
    bool isUserThreshold;
    QString name;
    Channel channel;
    double threshold;
    quint16 period;
    QList<SharedGroup> groups;

    ThresholdData(bool isUser);
};

class Threshold: public DBObject
{
public:
    bool isUser() const {return data.isUserThreshold;}
    const QString& getName() const {return data.name;}
    Channel getChannel() const {return data.channel;}
    double getThreshold() const {return data.threshold;}
    quint16 getPeriod() const {return data.period;}
    const QList<SharedGroup>& getGroups() const {return data.groups;}

private:
    friend class DataBase;

    Threshold(int id, bool isUser, const QString& name);

    void setName(const QString& name) {data.name = name;}
    void setChannel(Channel channel) {data.channel = channel;}
    void setThreshold(double threshold) {data.threshold = threshold;}
    void setPeriod(quint16 period) {data.period = period;}
    void setGroups(const QList<SharedGroup>& groups) {if (!isUser()) data.groups = groups;}
    void delGroup(const SharedGroup& group);

private:
    ThresholdData data;
};

/*****************************************************************************/
struct Event
{
    SharedUser user;
    QDateTime atTime;
    const DeviceType* deviceType;
    int deviceSerial;
    EventType eventType;
    double value;
    Channel channel;
    QString comment;

    Event();
};

/*****************************************************************************/
class DataBase: public QObject
{
    Q_OBJECT

public:
    static DataBase& Instance();

    DataBase(const QString& path, const QString& connectionName);
    ~DataBase();

    QSqlDatabase& getDB() {return database;}

    const QList<SharedUser>& getUsers() const {return allUsers;}
    const QList<SharedGroup>& getGroups() const {return allGroups;}
    const QList<DeviceType*>& getSupportedDevices() const {return allSupportedDevices;}
    const QList<SharedThreshold>& getThresholds() const {return allThresholds;}

    const SharedUser& getLoggedUser() const {return loggedUser;}
    const Options& getOptions() const {return options;}

    double getUserDoseLevel(quint16 days, SharedUser user = SharedUser(NULL));
    double getGroupDoseLevel(quint16 days, const SharedGroup& group);

    //history
    void getDeviceAssignmentHistory(QList<Event>& history, const QDate& start, const QDate& end, const DeviceType* deviceType = NULL /*all devices*/);
    void getUserHistory(QList<Event>& history, const QDate& start, const QDate& end, const SharedUser& user);
    void setHistoryFromDevice(const QList<Event>& history);
    void addDailyLogEntries(const QList<DailyLogEntry>& entries, int userId,
                            const QString& deviceTypeName, int deviceSerial);
    void addEmergencyLogEntries(const QList<EmergencyLogEntry>& entries, int userId,
                                const QString& deviceTypeName, int deviceSerial);

    Error addUser(const UserData& userInfo);
    Error updateUser(const SharedUser& user, const UserData& userInfo);
    Error delUser(const SharedUser& user);

    void addGroup(const GroupData& data);
    void editGroupParam(const SharedGroup& group, const GroupData& data);
    void delGroup(const SharedGroup& groupToDelete, const SharedGroup& groupMoveUsersTo);

    void setDeviceUsage(const SharedGroup& group, bool enable, const QString& reason);

    void changeOptions(const OptionsData& newOptions);

    void updateThresholds(const QList<DBAction>& actions,
                          const QList<ThresholdData*>& data,
                          const QList<SharedThreshold>& thresholds);

    void assignDeviceToUser(const SharedUser& user, const DeviceType* device, int serial,
                            const QDateTime& assignmentTime, const QString& comment);
    void unassignDeviceFromUser(const SharedUser& user);

    bool login(const QString& login, const QString& password);
    bool checkAdminCredentials(const QString& login, const QString& password);

    void reloadDatabase();
    void attachJournals();

signals:
    void userAdded(const SharedUser& user);
    void userUpdated(const SharedUser& user);
    void userDeleted(const SharedUser& user);

    void groupAdded(const SharedGroup& group);
    void groupUpdated(const SharedGroup& group);
    void groupDeleted(const SharedGroup& group);

    void optionsChanged();

    void thresholdsUpdated();

    void historyAdded();

private:
    DataBase();
    static DataBase* vdb;

private:
    QList<SharedUser> allUsers;
    QList<SharedGroup> allGroups;
    QList<DeviceType*> allSupportedDevices;
    QList<SharedThreshold> allThresholds;

    SharedUser loggedUser;
    Options options;

    QSqlDatabase database;

private:
    void clear();

    void readOptions();
    void readUsers(const QHash<int, DeviceType *> &sortedDeviceTypess);
    void readGroups();
    void readThresholds();
    void readSupportedDevices();
    void linkUsers2Groups(const QHash<int, SharedGroup>& sortedGroups);
    void linkThresholds2Groups(const QHash<int, SharedGroup>& sortedGroups);

    void addUserToGroup(const SharedUser& user, const SharedGroup& group);
    void delUserFromGroup(const SharedUser& user, const SharedGroup& group);
    void moveUserToGroups(const SharedUser& user, const QList<SharedGroup>& newGroups);
};


}

Q_DECLARE_METATYPE(SharedUser);
Q_DECLARE_METATYPE(SharedGroup);
Q_DECLARE_METATYPE(SharedDevice);
Q_DECLARE_METATYPE(SharedThreshold);

#define VirtualDB() VDB::DataBase::Instance()

#endif // VDBTYPES_H
