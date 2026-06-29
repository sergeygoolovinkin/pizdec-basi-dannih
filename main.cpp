#include "dosetrackerwindow.h"
#include <QApplication>

#include <QLibraryInfo>
#include <QLocale>
#include <QTranslator>
#include <QFile>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTextStream>
#include <QSqlError>
#include <QMessageBox>
#include <QDebug>

#include "vdb/vdbtypes.h"
#include "logindialog.h"
#include "tools/standardpaths.h"

#include <time.h> //todo: удалить

#define CURRENT_DB_VERSION 1




#ifdef _WIN32
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <QDir>
#include <QCoreApplication>
#endif



VDB::Error generateDBData()
{
    QSqlDatabase& db = VirtualDB().getDB();
    db.transaction();

    //создадим обычного пользователя
    QSqlQuery query;
    if (!query.exec(QLatin1String("INSERT INTO 'Users' ('firstname', 'surname', 'birthday', 'access') VALUES ('User', 'User', '1982-06-26', 1)")))
        return VDB::Error(VDB::SqlError, db.lastError().text());

    //добавим его в группу Пользователи
    int userId = query.lastInsertId().toInt();
    if (!query.exec(QString::fromLatin1("INSERT INTO 'Users2Groups' ('userId', 'groupId') VALUES (%1, 3)").arg(userId)))
        return VDB::Error(VDB::SqlError, db.lastError().text());

    //сгенерируем записи в таблицу с историей - прибор назначен, считана история, прибо откреплён
    query.prepare(QLatin1String("INSERT INTO 'Events' (dateTime, userId, deviceId, deviceSerial, eventType, "
                                "value, channel, comment) VALUES (:dateTime, :userId, :deviceId, :deviceSerial, "
                                ":eventType, :value, :channel, :comment)"));
    QDateTime dateTime = QDateTime::currentDateTime().addDays(-10);
    int deviceId = 1;
    int deviceSerial = 8009;

    //прикрепляем прибор
    query.bindValue(QLatin1String(":dateTime"), dateTime);
    query.bindValue(QLatin1String(":userId"), userId);
    query.bindValue(QLatin1String(":deviceId"), deviceId);
    query.bindValue(QLatin1String(":deviceSerial"), deviceSerial);
    query.bindValue(QLatin1String(":eventType"), VDB::DeviceAssigned);
    query.bindValue(QLatin1String(":value"), QVariant());
    query.bindValue(QLatin1String(":channel"), QVariant());
    query.bindValue(QLatin1String(":comment"), QVariant());
    if (!query.exec())
        return VDB::Error(VDB::SqlError, db.lastError().text());

    //несколько записей Дельта ЭД, МЭД
    for (int i = 0; i < 50000; ++i)
    {
        int secs = 10 + (qrand() % 300);
        dateTime = dateTime.addSecs(secs);
        query.bindValue(QLatin1String(":dateTime"), dateTime);
        query.bindValue(QLatin1String(":userId"), userId);
        query.bindValue(QLatin1String(":deviceId"), deviceId);
        query.bindValue(QLatin1String(":deviceSerial"), deviceSerial);
        query.bindValue(QLatin1String(":eventType"), i % 2 ? VDB::ValueED : VDB::ValueMED);
        double value = i % 2 ? (qrand() % 20 + 1) * 0.0001 : 0.1 + (qrand() % 50) * 0.0001;
        query.bindValue(QLatin1String(":value"), value);
        query.bindValue(QLatin1String(":channel"), VDB::Gamma);
        query.bindValue(QLatin1String(":comment"), QString::fromLatin1("%1").arg(i));
        if (!query.exec())
            return VDB::Error(VDB::SqlError, db.lastError().text());
    }

    //открепляем прибор
    dateTime = dateTime.addSecs(120);
    query.bindValue(QLatin1String(":dateTime"), dateTime);
    query.bindValue(QLatin1String(":userId"), userId);
    query.bindValue(QLatin1String(":deviceId"), deviceId);
    query.bindValue(QLatin1String(":deviceSerial"), deviceSerial);
    query.bindValue(QLatin1String(":eventType"), VDB::DeviceUnassigned);
    query.bindValue(QLatin1String(":value"), QVariant());
    query.bindValue(QLatin1String(":channel"), QVariant());
    query.bindValue(QLatin1String(":comment"), QVariant());
    if (!query.exec())
        return VDB::Error(VDB::SqlError, db.lastError().text());

    if (!db.commit())
        return VDB::Error(VDB::SqlError, db.lastError().text());

    return VDB::Error();
}

VDB::Error initDB(bool forceCreate = false)
{
    QSqlDatabase& db = VirtualDB().getDB();
    bool ok = db.isOpen();
    if (!ok)
        return VDB::Error(VDB::UnknownError,
                          QString::fromUtf8("Ошибка открытия базы данных (%1)").arg(db.lastError().text()));

    QStringList tables = db.tables();
    if (tables.isEmpty())
        forceCreate = true; //это значит, что БД не существовала, поэтому нужно по-тихому её создать

    if (!forceCreate)
    {
        if (!tables.contains(QLatin1String("Service")))
            return VDB::Error(VDB::UnknownError, QString::fromUtf8("Структура базы данных неверна"));
        QSqlQuery query(QLatin1String("SELECT version FROM 'Service'"));
        if (!query.next())
            return VDB::Error(VDB::UnknownError, QString::fromUtf8("Структура базы данных неверна"));
        int version = query.value(0).toInt();
        if (CURRENT_DB_VERSION != version)
            return VDB::Error(VDB::UnknownError, QString::fromUtf8("Неподдерживаемая версия базы данных"));
    }

    if (forceCreate)
    {
        //загружаем скрипт создания БД из ресурсов
        QFile script(QLatin1String(":/text/resources/data/create_db.sql"));
        if (!script.open(QIODevice::ReadOnly | QIODevice::Text))
            return VDB::Error(VDB::InternalError, QString::fromUtf8("Не удалось зачитать скрипт создания базы данных"));

        QSqlQuery query;
        //удаляем все таблицы (если есть)
        QString table;
        foreach(table, tables)
            query.exec(QString::fromLatin1("DROP TABLE IF EXISTS %1").arg(table));

        //создаём таблицы и заполняем их данными
        QTextStream in(&script);
        QString queryStr;
        QString line = in.readLine();
        while (!line.isNull() || !queryStr.isEmpty())
        {
            if (line.isEmpty() || (!queryStr.isEmpty() && queryStr.at(queryStr.length() - 1) == ';'))
            {
                if (!queryStr.isEmpty())
                {
                    if (!query.exec(queryStr))
                    {
                        QSqlError err = query.lastError();
                        return VDB::Error(VDB::SqlError, err.text());
                    }
                    queryStr.clear();
                    if (!line.isEmpty())
                        continue;
                }
            }
            else
               queryStr.append(line);
            line = in.readLine();
        }
        //todo: перенести сюда из create_db.sql запись текущей версии БД

        VirtualDB().reloadDatabase();
    }

    return VDB::Error();
}

bool login()
{
    LoginDialog dlg;
    return QDialog::Accepted == dlg.exec();

}

int main(int argc, char *argv[])
{
    qRegisterMetaType<SharedUser>("SharedUser");
    qRegisterMetaType<SharedGroup>("SharedGroup");
    qRegisterMetaType<SharedDevice>("SharedDevice");
    qRegisterMetaType<SharedThreshold>("SharedThreshold");
    qRegisterMetaType<VDB::Event>("VDB::Event");
    qRegisterMetaType<VDB::Channel>("VDB::Channel");

    qsrand(time(NULL)); //todo: удалить
#ifdef _WIN32
    const auto mydlls =
        QDir(QCoreApplication::applicationDirPath()).filePath("mydlls").toStdWString();
    SetDllDirectoryW(mydlls.c_str());
#endif

    QApplication a(argc, argv);
    qDebug() << "Database path:" << StandardPaths::dataLocation() + "doserdr22.db";
    QString locale = QLatin1String("ru"); //QLocale::system().name();
    QTranslator qtTranslator;
    if (qtTranslator.load("qt_" + locale, QLibraryInfo::location(QLibraryInfo::TranslationsPath)))
        a.installTranslator(&qtTranslator);
    else if (qtTranslator.load("qt_" + locale))
        a.installTranslator(&qtTranslator);

    QApplication::setApplicationName(QLatin1String("DoseReader"));
    QApplication::setOrganizationName(QLatin1String("LRM"));

    if (2 == argc && 0 == strcmp(argv[1], "-gendb"))
    {
        VDB::Error error = initDB(true);
        if (VDB::AllOK != error.getType())
        {
            qWarning() << error.getMessage();
            return -1;
        }
        error = generateDBData();
        if (VDB::AllOK != error.getType())
        {
            qWarning() << error.getMessage();
            return -1;
        }
        return 0;
    }

    VDB::Error error = initDB();
    if (error.getType() != VDB::AllOK)
    {
        if (QMessageBox::No == QMessageBox::warning(NULL, QString::fromUtf8("Ошибка"),
                                                    QString::fromUtf8("При соединении с базой произошла ошибка.\nПодробности: \"%1\".\n"
                                                                      "Попытаться пересоздать базу данных? ВНИМАНИЕ! Это уничтожит все данные!").arg(error.getMessage()),
                                                    QMessageBox::Yes, QMessageBox::No))
            return -1;
        error = initDB(true);
        if (error.getType() != VDB::AllOK)
        {
            QMessageBox::critical(NULL, QString::fromUtf8("Ошибка"),
                                  QString::fromUtf8("Не удалось создать БД.\nПодробности: \"%1\".\nДальнейшая работа программы невозможна").arg(error.getMessage()),
                                  QMessageBox::Ok);
                return -1;
        }
    }
    if (!login())
        return -2;

    DoseTrackerWindow w;
    w.show();

    return a.exec();
}
