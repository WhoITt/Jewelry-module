#pragma once
#include "dbmain.h"
#include "dbents.h"
#include "dbid.h"
#include "gepnt3d.h"
#include "gept2dar.h"
#include "gevec3d.h"
#include "gemat3d.h"
#include <dbxHeaders.h>
#include <vector>
#include <qhash.h>

struct RingProfile {
    int type;                
    QString name;
    QString description;
};

class RingProfileLibrary
{
    enum RingProfileType
    {
        kProfileHalfRound = 0,
        kProfileFlat = 1,
        kProfileComfort = 2,
        kProfileConcave = 3
    };
public:
    RingProfileLibrary();
    virtual ~RingProfileLibrary();
    double clampValue(double value, double minValue, double maxValue);
    void appendProfileArc(AcGePoint3dArray& profilePoints,
        const AcGePoint3d& center,
        double radius,
        double startAngle,
        double endAngle,
        int segments);
public:
    void ReturnProfileGeometry(int profiletype, double bandWidth, double thickness, AcGePoint3dArray& profilePoints);
    QString GetDescription(int);
    QString GetName(int);
    std::vector<RingProfile> m_profiles;
    std::vector<RingProfile> ReturnProfileList();
};

