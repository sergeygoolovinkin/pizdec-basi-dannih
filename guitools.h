#ifndef GUITOOLS_H
#define GUITOOLS_H

#include <QVariant>

#include "vdb/vdbtypes.h"

template <class T> class VPtr
{
    public:
        static T* asPtr(QVariant v) {return  (T*)v.value<void *>();}

        static QVariant asQVariant(T* ptr) {return qVariantFromValue((void *)ptr);}
};

/////////////////////////////////////////////////////////////////////////////////////////
class QWidget;
class QPixmap;

QWidget* createIconedCell(const QPixmap& icon);

/////////////////////////////////////////////////////////////////////////////////////////
enum Operation
{
    AddUser, EditUser, DelUser,
    AddGroup, EditGroup, DelGroup,
    ChangeProgramSettings,
    AssignDevice,
    ChangeDeviceSettings
};

bool operationPermitted(Operation operation, QWidget* parent);


/////////////////////////////////////////////////////////////////////////////////////////
QString eventName(VDB::EventType event);

#endif // GUITOOLS_H
