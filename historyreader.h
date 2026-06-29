#ifndef HISTORYREADER_H
#define HISTORYREADER_H

#include "vdb/vdbtypes.h"
#include "deviceconnector.h"

class HistoryReader: public QObject
{
    Q_OBJECT

public:
    HistoryReader(DeviceConnector& connector);

public slots:
    void process();
    void stop();

signals:
    void finished();
    void inProgress(int percent);
    void eventReaded(const VDB::Event&);

private:
    DeviceConnector& device;
    bool interrupted;
};


#endif // HISTORYREADER_H
