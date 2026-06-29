CREATE TABLE 'Users' (
'id' INTEGER NOT NULL  DEFAULT NULL PRIMARY KEY AUTOINCREMENT,
'firstname' TEXT NOT NULL ,
'middlename' TEXT DEFAULT NULL,
'surname' TEXT NOT NULL ,
'department' TEXT DEFAULT NULL,
'birthday' INTEGER NOT NULL ,
'sex' INTEGER NOT NULL  DEFAULT 1,
'photo' NONE DEFAULT NULL,
'access' INTEGER NOT NULL  DEFAULT 0,
'login' TEXT DEFAULT NULL,
'password' TEXT DEFAULT NULL,
'usageReason' TEXT DEFAULT NULL,
'comment' TEXT DEFAULT NULL,
'deviceId' INTEGER DEFAULT NULL REFERENCES 'DeviceType' ('id'),
'deviceSerial' INTEGER DEFAULT NULL,
'assignDate' INTEGER DEFAULT NULL
);

CREATE TABLE 'Groups' (
'id' INTEGER NOT NULL  PRIMARY KEY AUTOINCREMENT,
'name' TEXT NOT NULL ,
'description' TEXT DEFAULT NULL,
'access' INTEGER NOT NULL  DEFAULT 0
);

CREATE TABLE 'Users2Groups' (
'userId' INTEGER NOT NULL  REFERENCES 'Users' ('id'),
'groupId' INTEGER NOT NULL  REFERENCES 'Groups' ('id'),
PRIMARY KEY (userId, groupId)
);

CREATE TABLE 'DeviceType' (
'id' INTEGER NOT NULL  PRIMARY KEY AUTOINCREMENT,
'name' TEXT NOT NULL ,
'connector' TEXT NOT NULL
);

CREATE TABLE 'Options' (
'settings' INTEGER NOT NULL ,
'interval' INTEGER NOT NULL  DEFAULT 7,
'edColors' NONE NOT NULL  DEFAULT 0,
'medColors' NONE NOT NULL
);

CREATE TABLE 'Thresholds' (
'id' INTEGER NOT NULL  PRIMARY KEY AUTOINCREMENT,
'name' TEXT NOT NULL ,
'channel' INTEGER NOT NULL ,
'period' INTEGER NOT NULL  DEFAULT 7,
'value' REAL NOT NULL  DEFAULT 0.0001,
'isUser' INTEGER NOT NULL  DEFAULT 1
);

CREATE TABLE 'GroupThresholds' (
'groupId' INTEGER NOT NULL  REFERENCES 'Groups' ('id'),
'thresholdId' INTEGER NOT NULL  REFERENCES 'Threshold' ('id'),
PRIMARY KEY (groupId, thresholdId)
);

CREATE TABLE 'Events' (
'id' INTEGER NOT NULL  PRIMARY KEY AUTOINCREMENT,
'dateTime' INTEGER NOT NULL ,
'userId' INTEGER DEFAULT NULL REFERENCES 'Users' ('id'),
'deviceId' INTEGER NOT NULL  REFERENCES 'DeviceType' ('id'),
'deviceSerial' INTEGER NOT NULL ,
'eventType' INTEGER NOT NULL ,
'value' REAL DEFAULT NULL,
'channel' INTEGER DEFAULT NULL,
'comment' TEXT DEFAULT NULL
);

CREATE TABLE 'Service' (
'version' INTEGER NOT NULL  DEFAULT 1
);


INSERT INTO 'Options' ('settings', 'interval', 'edColors', 'medColors') VALUES (1, 7, X'01ffff88887575fafa000001ffff7373ffff8989000001fffffefe81811e1e0000', X'01ffff40400000f9f9000001ffff0000bfbf3030000001ffffc0c0404000000000');

INSERT INTO 'Service' ('version') VALUES (1);

INSERT INTO 'Groups' ('name', 'description', 'access') VALUES ('Администраторы', 'Начальная группа администраторов', 7);
INSERT INTO 'Groups' ('name', 'description', 'access') VALUES ('Операторы', 'Начальная группа операторов', 3);
INSERT INTO 'Groups' ('name', 'description', 'access') VALUES ('Пользователи', 'Начальная группа пользователей', 0);

INSERT INTO 'Users' ('firstname', 'surname', 'birthday', 'access', 'login', 'password', 'comment') VALUES ('Администратор', 'Administrator', '1982-06-26', 131, 'admin', 'admin', 'Главный администратор программы');
INSERT INTO 'Users2Groups' ('userId', 'groupId') VALUES (1, 1);

INSERT INTO 'DeviceType' ('name', 'connector') VALUES ('PМ1603', 'pm1603');
INSERT INTO 'DeviceType' ('name', 'connector') VALUES ('Д-16', 'd16');
INSERT INTO 'DeviceType' ('name', 'connector') VALUES ('PM1914', 'pm1914');
INSERT INTO 'DeviceType' ('name', 'connector') VALUES ('Д-16-04', 'd1604');
