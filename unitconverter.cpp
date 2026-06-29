#include "unitconverter.h"
#include "vdb/vdbtypes.h"


namespace
{
    QString measureToString(VDB::Measure measure)
    {
        switch (measure)
        {
            case VDB::mSv:
                return QString::fromUtf8("Зв");
                break;
            case VDB::mR:
                return QString::fromUtf8("Р");
                break;
            case VDB::mRem:
                return QString::fromUtf8("Рем");
                break;
        }
        return QLatin1String("");
    }
}


/////////////////////////////////////////////////////////////////////////////////
UnitConverter::UnitConverter()
{

}

double UnitConverter::to_mSv(double value)
{
    VDB::Measure unit = VirtualDB().getOptions().getUnit();
    if (VDB::mSv == unit)
        return value;
    else
        return value / 100.0;
}

double UnitConverter::from_mSv(double value)
{
    VDB::Measure unit = VirtualDB().getOptions().getUnit();
    if (VDB::mSv == unit)
        return value;
    else
        return value * 100.0;
}

UnitConverter::NormalizedValue UnitConverter::normalize(double value)
{
    NormalizedValue norm;
    norm.unitName = measureToString(VirtualDB().getOptions().getUnit());
    if (norm.unitName.isEmpty())
        norm.value = value;
    else
    {
        if (value >= 1000.0)
            norm.value = value / 1000.0;
        else if (value < 1)
        {
            norm.value = value * 1000.0;
            norm.unitName.prepend(QString::fromUtf8("мк"));
        }
        else
        {
            norm.value = value;
            norm.unitName.prepend(QString::fromUtf8("м"));
        }
    }
    return norm;
}

QString UnitConverter::toString()
{
    return toString(VirtualDB().getOptions().getUnit());
}

QString UnitConverter::toString(VDB::Measure measure)
{
    QString unitName = measureToString(measure);
    if (!unitName.isEmpty())
        unitName.prepend(QString::fromUtf8("м"));
    return unitName;
}
