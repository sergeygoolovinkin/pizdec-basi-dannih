#ifndef UNITCONVERTER_H
#define UNITCONVERTER_H

#include <QString>
#include "vdb/enums.h"

class UnitConverter
{
public:
    struct NormalizedValue
    {
        QString unitName;
        double value;
    };

public:
    UnitConverter();

    /*!
     * Доза будет храниться в БД в миллизивертах. В памяти программы доза будет храниться в единицах,
     * указанных в настройках программы (мР, мЗв, мРем).
     */
    static double to_mSv(double value);
    static double from_mSv(double value);

    //! Возвращает "нормализованное" значение (т. е. по возможности > 0)
    static NormalizedValue normalize(double value);

    //! Возвращает название единицы измерения (мЗв, мРем, мР)
    static QString toString();
    static QString toString(VDB::Measure measure);
};

#endif // UNITCONVERTER_H
