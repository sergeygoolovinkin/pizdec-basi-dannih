#include "historyreader.h"

#include "tools/unitconverter.h"

namespace
{
    VDB::EventType devEventType2VDBEventType(DosimeterEventType evType)
    {
        switch (evType)
        {
            case ValueMED:
                return VDB::ValueMED;
            case ValueED:
                return VDB::ValueED;
            case OverloadByMED:
                return VDB::OverloadByMED;
            case OverloadRemoved:
                return VDB::OverloadByMEDRemoved;
            case ExceedMED1Threshold:
                return VDB::ExceedThresholdMED1;
            case ExceedMED2Threshold:
                return VDB::ExceedThresholdMED2;
            case LowerMED1Threshold:
                return VDB::LowerThresholdMED1;
            case LowerMED2Threshold:
                return VDB::LowerThresholdMED1;
            case ExceedED1Threshold:
                return VDB::ExceedThresholdED1;
            case ExceedED2Threshold:
                return VDB::ExceedThresholdED2;
            case ResetED:
                return VDB::ResetED;
            case Time:
                return VDB::CurrentTime;
            case ErrorInDevice:
                return VDB::ErrorInDevice;
            case PartialDischarge:
                return VDB::PartialDischarge;
            case ResetCPU:
                return VDB::ResetCPU;
            default:
                return VDB::NoEvent;
        }
    }

    VDB::Channel devChannel2VDBChannel(DoseChannel channel)
    {
        switch (channel)
        {
            case Alpha:
                return VDB::Alpha;
            case Beta:
                return VDB::Beta;
            case Gamma:
                return VDB::Gamma;
            case Neutron:
                return VDB::Neutron;
            default:
                return VDB::NoChannel;
        }
    }
}

////////////////////////////////////////////////////////////////////////
HistoryReader::HistoryReader(DeviceConnector& connector):
    device(connector), interrupted(false)
{
}

void HistoryReader::process()
{
    interrupted = false;
#if 0
    QTime time;
    time.start();
    long int cnt = 0;
    for(; !interrupted && time.elapsed() < 3000; )
    {
        emit inProgress(static_cast<int>(qLn(++cnt) / qLn(2)));
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
#endif
    QList<DosimeterEvent> devHistory;
    bool fromBeginning = true;
    int estimatedEventsCnt = 1000;
    int readedEventsCnt = 0;
    while (!interrupted)
    {
        bool fin = !device.getCommunicator()->readHistory(devHistory, fromBeginning);
        for (QList<DosimeterEvent>::const_iterator it = devHistory.constBegin();
             !interrupted && it != devHistory.constEnd(); ++it)
        {
            ++readedEventsCnt;
            if (readedEventsCnt >= 0.97 * estimatedEventsCnt)
                estimatedEventsCnt *= 1.6;
            emit inProgress(readedEventsCnt * 100 / estimatedEventsCnt);

            const DosimeterEvent& devEvent = *it;
            VDB::Event dbEvent;
            dbEvent.atTime = devEvent.time;
            dbEvent.channel = devChannel2VDBChannel(devEvent.channel);
            dbEvent.deviceSerial = device.getCachedInfo()->serialNum;
            dbEvent.deviceType = device.getDeviceType();
            dbEvent.eventType = devEventType2VDBEventType(devEvent.type);
            dbEvent.value = UnitConverter::from_mSv(devEvent.value);

            emit eventReaded(dbEvent);
        }
        if (fin)
            break;
        fromBeginning = false;
        devHistory.clear();
    };

    emit inProgress(100);
    emit finished();
}

void HistoryReader::stop()
{
    interrupted = true;
}
