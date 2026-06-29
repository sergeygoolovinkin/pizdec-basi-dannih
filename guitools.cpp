
#include "guitools.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QPixmap>
#include <QMessageBox>

QWidget* createIconedCell(const QPixmap& icon)
{
    // Создаём виджет, который будет содержать в себе картинку
    QWidget* pictureWidget = new QWidget();
    QLabel* pictureLabel = new QLabel();
    pictureLabel->setPixmap(icon);
    QHBoxLayout* layout = new QHBoxLayout(pictureWidget); // создаём слой с привязкой к виджету
    layout->addWidget(pictureLabel);            // Устанавливаем картинку в слой
    layout->setAlignment(Qt::AlignCenter);  // Отцентровываем
    layout->setContentsMargins(0,0,0,0);    // Устанавливаем нулевые отступы

    return pictureWidget;
}


bool operationPermitted(Operation operation, QWidget* parent)
{
    const SharedUser& loggedUser = VDB::DataBase::Instance().getLoggedUser();
    bool permitted = false;
    switch (operation)
    {
        case AddUser:
        case EditUser:
        case DelUser:
        case AddGroup:
        case EditGroup:
        case DelGroup:
            permitted = loggedUser->isAdministrator();
            break;
        case ChangeProgramSettings:
            permitted = loggedUser->isAdministrator() || loggedUser->getEffectiveRights().isProgramSettingsAllowed();
            break;
        case AssignDevice:
            permitted = loggedUser->isAdministrator() || loggedUser->getEffectiveRights().isDeviceAssignAllowed();
            break;
        case ChangeDeviceSettings:
            permitted = loggedUser->isAdministrator() || loggedUser->getEffectiveRights().isDeviceSettingsAllowed();
            break;
    }

    if (!permitted)
    {
        QMessageBox::critical(parent, QString::fromUtf8("Сообщение системы безопасности"),
                              QString::fromUtf8("У вас нет прав на выполнение операции"));
    }
    return permitted;
}

QString eventName(VDB::EventType event)
{
    switch (event)
    {
        case VDB::DeviceAssigned:
            return QString::fromUtf8("Назначен прибор");
        case VDB::DeviceUnassigned:
            return QString::fromUtf8("Откреплен прибор");
        case VDB::ValueED:
            return QString::fromUtf8("Накопленная ЭД");
        case VDB::ValueMED:
            return QString::fromUtf8("МЭД");
        case VDB::CurrentTime:
            return QString::fromUtf8("Текущее время");
        case VDB::OverloadByMED:
            return QString::fromUtf8("Перегрузка по МЭД");
        case VDB::OverloadByMEDRemoved:
            return QString::fromUtf8("Снятие перегрузки по МЭД");
        case VDB::ExceedThresholdMED1:
            return QString::fromUtf8("Превышение 1 порога по МЭД");
        case VDB::LowerThresholdMED1:
            return QString::fromUtf8("Снижение 1 порога по МЭД");
        case VDB::ExceedThresholdMED2:
            return QString::fromUtf8("Превышение 2 порога по МЭД");
        case VDB::LowerThresholdMED2:
            return QString::fromUtf8("Снижение 2 порога по МЭД");
        case VDB::ExceedThresholdED1:
            return QString::fromUtf8("Превышение 1 порога по ЭД");
        case VDB::ExceedThresholdED2:
            return QString::fromUtf8("Превышение 2 порога по ЭД");
        case VDB::ResetED:
            return QString::fromUtf8("Сброс ЭД");
        case VDB::ErrorInDevice:
            return QString::fromUtf8("Возникновение ошибки");
        case VDB::PartialDischarge:
            return QString::fromUtf8("Частичный разряд элемента питания");
        case VDB::ResetCPU:
            return QString::fromUtf8("Сброс процессора");
    }
    return QLatin1String("");
}
