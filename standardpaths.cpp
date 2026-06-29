#include "standardpaths.h"

#if QT_VERSION >= 0x050000
#  include <QStandardPaths>
#else
#  include <QDesktopServices>
#endif
#include <QDir>


StandardPaths::StandardPaths()
{

}

QString StandardPaths::dataLocation()
{
    QString dataPath;
#if QT_VERSION >= 0x050000
    dataPath = QStandardPaths::writableLocation(QStandardPaths::DataLocation);
#else
    dataPath = QDesktopServices::storageLocation(QDesktopServices::DataLocation);
#endif
    QDir dataDir;
    if (!dataDir.mkpath(dataPath))
        return QLatin1String("");
    dataPath.append(QDir::separator());
    return dataPath;
}
