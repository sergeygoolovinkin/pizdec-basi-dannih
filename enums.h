#ifndef ENUMS_H
#define ENUMS_H

namespace VDB
{
    enum ErrorType
    {
        UnknownError = -1,
        AllOK = 0,
        InternalError,
        UserDetails,
        SqlError
    };

    enum Sex {Male = 1, Female};
    enum Role {RoleAdmin = 1, RoleOper, RoleUser};
    enum Measure {mR = 0, mSv, mRem};
    enum Channel {NoChannel = -1, Alpha = 0, Beta, Gamma, Neutron, AllChannels};

    enum EventType
    {
        NoEvent = 0,
        DeviceAssigned = 100,
        DeviceUnassigned,
        ValueED = 200,
        ValueMED = 300,
        CurrentTime = 350,
        OverloadByMED = 400,
        OverloadByMEDRemoved,
        ExceedThresholdMED1 = 500,
        LowerThresholdMED1,
        ExceedThresholdMED2 = 600,
        LowerThresholdMED2,
        ExceedThresholdED1 = 700,
        ExceedThresholdED2,
        ResetED = 800,
        ErrorInDevice = 900,
        PartialDischarge = 930,
        ResetCPU = 960
    };

    enum DBAction {Insert, Delete, Update};
}

#endif // ENUMS_H
