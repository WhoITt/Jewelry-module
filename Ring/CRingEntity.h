#pragma once

#include "dbmain.h"
#include "dbents.h"
#include "dbid.h"
#include "gepnt3d.h"
#include "gept2dar.h"
#include "gevec3d.h"
#include "gemat3d.h"

#include "../Gems/CJewelryGemstone.h"

class RingProfileLibrary;

struct RingProfileData 
{
    int id;
    int type = 0;
    double angle = 0.0;
    double widthScale=2.8;  
    double thickScale=2.2;   

};

enum RingProfileType
{
    kProfileHalfRound = 0,
    kProfileFlat = 1,
    kProfileComfort = 2,
    kProfileConcave = 3
};

enum SettingType
{
    kSettingNone = 0,
    kSettingProng = 1,
    kSettingBezel = 2
};

typedef CJewelryGemstone::OutlineShape StoneShapeType;

struct GemData {
    AcDbSoftPointerId stoneId = nullptr;
    StoneShapeType stoneShapeType = CJewelryGemstone::kOutlineRound;
    double angle = 0.0;
    int attachtype = kSettingProng;
    int prongCount = 4;
    double stoneSeatRadius = 1.0;
    double stoneLength = 2.4;
    double stoneWidth = 2.4;
    double stoneHeight = 1.7;
    double prongRadius = 0.48;
    double prongHeight = 1.15;
    AcGePoint3d stoneCenter;
    double lastAppliedAngle=0.0;
    SettingType set=kSettingNone;
};

class CRingEntity : public NcDbEntity
{
public:
    ACRX_DECLARE_MEMBERS(CRingEntity);

    

public:
    CRingEntity();
    CRingEntity(
        const AcGePoint3d& center,
        double innerRadius,
        double bandWidth,
        double thickness);
    virtual ~CRingEntity();

public:
    Acad::ErrorStatus AddGem(GemData);
    std::vector<RingProfileData> ProfOfRing;
    std::vector<GemData> gems;
    const std::vector<RingProfileData>& getProfList() const;
    void getSurroundingProfiles(double angleRad,
        const RingProfileData*& profA,
        const RingProfileData*& profB,
        double& t) const;
    double getWidthAtAngle(double angleRad) const;
    double getThicknessAtAngle(double angleRad) const;
    Acad::ErrorStatus setStoneByAngle(double angleDeg,int);
    AcGePoint3d getGemPosition(double angleDeg) const;
    AcGePoint3d center() const
    {
        assertReadEnabled();
        return m_center;
    }
    //поменять тут, чтоб геттеры принималь индекс
    double innerRadius() const
    {
        assertReadEnabled();
        return m_innerRadius;
    }

    double bandWidth(int index) const
    {
        assertReadEnabled();
        return ProfOfRing[index].widthScale;
    }

    double thickness(int index) const
    {
        assertReadEnabled();
        return ProfOfRing[index].thickScale;
    }

    AcGePoint3d stoneCenter(int i) const
    {
        assertReadEnabled();
        return gems[i].stoneCenter;
    }

    double stoneSeatRadius(int i) const
    {
        assertReadEnabled();
        return gems[i].stoneSeatRadius;
    }

    int prongCount(int i) const
    {
        assertReadEnabled();
        return gems[i].prongCount;
    }

    double prongRadius(int i) const
    {
        assertReadEnabled();
        return gems[i].prongRadius;
    }

    double prongHeight(int i) const
    {
        assertReadEnabled();
        return gems[i].prongHeight;
    }

    double stoneLength(int i) const
    {
        assertReadEnabled();
        return gems[i].stoneLength;
    }

    double stoneWidth(int index) const
    {
        assertReadEnabled();
        return gems[index].stoneWidth;
    }

    double stoneHeight(int i) const
    {
        assertReadEnabled();
        return gems[i].stoneHeight;
    }

    StoneShapeType stoneShapeType(int i) const
    {
        assertReadEnabled();
        return gems[i].stoneShapeType;
    }

    AcDbObjectId linkedStoneId(int i) const
    {
        assertReadEnabled();
        return gems[i].stoneId;
    }

public:
    //Acad::ErrorStatus setUpdatedProfList(std::vector<RingProfileData>);
    Acad::ErrorStatus AddExtraProfile( int type, double angle, double ws, double ts);
    Acad::ErrorStatus setCenter(const AcGePoint3d& center);
    Acad::ErrorStatus setInnerRadius(double radius);
    Acad::ErrorStatus setBandWidth(int index, double width);
    Acad::ErrorStatus setThickness(int index, double thickness);
    Acad::ErrorStatus setRingProfileLibruary(RingProfileLibrary& lib);
    Acad::ErrorStatus setStoneCenter(const AcGePoint3d& center,int);
    Acad::ErrorStatus setStoneSeatRadius(double radius, int index);
    //Acad::ErrorStatus setHasStone(bool value);
    Acad::ErrorStatus setSettingType(SettingType type,int);
    Acad::ErrorStatus setProngCount(int count,int index);
    Acad::ErrorStatus setProngRadius(double radius,int index);
    Acad::ErrorStatus setProngHeight(double height,int);
    Acad::ErrorStatus setStoneDimensions(double length, double width, double height,int);
    Acad::ErrorStatus setStoneShapeType(StoneShapeType type,int);
    Acad::ErrorStatus setLinkedStoneId(const AcDbObjectId& id,int);
    //Acad::ErrorStatus clearLinkedStoneId();

public:
    static void resampleByRays(const AcGePoint3dArray& src, int n, std::vector<AcGePoint2d>& out);
    void buildRingGeometry(
         AcGePoint3dArray& vertices,
        AcArray<Adesk::Int32>& faceList) const;

public:
    virtual Adesk::Boolean subWorldDraw(AcGiWorldDraw* pWd) override;
    virtual Acad::ErrorStatus subTransformBy(const AcGeMatrix3d& xform) override;
    virtual Acad::ErrorStatus subGetGeomExtents(AcDbExtents& extents) const override;

    virtual Acad::ErrorStatus subGetGripPoints(
        AcGePoint3dArray& gripPoints,
        AcDbIntArray& osnapModes,
        AcDbIntArray& geomIds) const override;

    virtual Acad::ErrorStatus subMoveGripPointsAt(
        const AcDbIntArray& indices,
        const AcGeVector3d& offset) override;

public:
    virtual Acad::ErrorStatus dwgInFields(AcDbDwgFiler* pFiler) override;
    virtual Acad::ErrorStatus dwgOutFields(AcDbDwgFiler* pFiler) const override;
    virtual Acad::ErrorStatus dxfInFields(AcDbDxfFiler* pFiler) override;
    virtual Acad::ErrorStatus dxfOutFields(AcDbDxfFiler* pFiler) const override;

private:
    static Adesk::UInt32 kCurrentVersionNumber;
    static const int kRingSegmentCount = 64;
    static const int kProngSegmentCount = 10;

private:
    AcGePoint3d sweepProfilePoint(double sweepRadius, double localX, double localZ, double angleRad) const;
    void appendQuad(
        AcArray<Adesk::Int32>& faceList,
        Adesk::Int32 a,
        Adesk::Int32 b,
        Adesk::Int32 c,
        Adesk::Int32 d) const;
    void buildProfileContour(AcGePoint3dArray& profilePoints, int) const;
    void appendProngsGeometry(
        AcGePoint3dArray& vertices,
        AcArray<Adesk::Int32>& faceList,int) const;
    void appendBezelGeometry(
        AcGePoint3dArray& vertices,
        AcArray<Adesk::Int32>& faceList,int) const;
    void appendProngCylinder(
        const AcGePoint3d& baseCenter,
        AcGePoint3dArray& vertices,
        AcArray<Adesk::Int32>& faceList,int) const;
    void updateSeatCenterFromCurrentRing(double,int);
    void transformLinkedStone(const AcGeMatrix3d& xform,int);
    void syncLinkedStoneToSeat(int);

private:
    AcGePoint3d m_center;
    double m_innerRadius;
    RingProfileLibrary* lib;
    //AcGePoint3d m_stoneCenter;
    //double m_stoneSeatRadius;
    //bool m_hasStone;
    //SettingType m_settingType;
    //int m_prongCount;
   
    //double m_stoneLength;
    //double m_stoneWidth;
    //double m_stoneHeight;
   
    //
    int m_railStoneCount;
   
     

 
    AcArray<AcDbSoftPointerId> m_linkedRailStoneIds;
};
