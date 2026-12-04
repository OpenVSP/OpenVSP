//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// CustomGeom.h:
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////



#if !defined(VSPCONFORMALGEOM__INCLUDED_)
#define VSPCONFORMALGEOM__INCLUDED_


#include "Geom.h"
#include "XSecSurf.h"
#include "Parm.h"
#include "Vec3d.h"
#include "VspCurve.h"
#include "VspSurf.h"
#include <string>
#include <vector>

class ConformalSpine;

typedef piecewise_surface_type::piecewise_curve_type curve_type;


//==== Conformal Geom ====//
class ConformalGeom : public Geom
{
public:
    ConformalGeom( Vehicle* vehicle_ptr );
    virtual ~ConformalGeom();

    virtual void ApplyScale( double currentScale );

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    string GetConformalParent() const { return m_ConformalParentID; }
    virtual void GetDependencyIDs( vector< string > &ids );

    virtual void Update( bool fullupdate = true );

    // The shape is an inset built in the parent's frame, and the attachment carries no flip,
    // so the parent's flip is applied here.
    virtual Matrix4d GetFlipMat() const;
    virtual bool GetFlipReversesNormal() const;
    virtual int GetFlipFlag() const;

    // Its parent's flip, not one of its own.
    virtual bool FlipApplies() const
    {
        return false;
    }

    bool SetConformalParent ( const string &parent );

    BoolParm m_DetachFlag;
    BoolParm m_HingeConformalPositionFlag;

    Parm m_Offset;                  // Offset to Conformal Surface

    BoolParm m_OffsetEnds;

    IntParm m_UMinTrimTypeFlag;
    IntParm m_UMaxTrimTypeFlag;

    BoolParm m_UTrimFlag;

    // Cap the ends as the parent's before trimming, so a trim can fall in a cap, and cap the trimmed ends after.
    BoolParm m_CapBeforeTrimFlag;
    Parm m_UTrimMin;
    Parm m_UTrimMax;

    Parm m_LTrimMin;
    BoolParm m_L01Min;
    Parm m_L0LenTrimMin;

    Parm m_LTrimMax;
    BoolParm m_L01Max;
    Parm m_L0LenTrimMax;

    Parm m_EtaTrimMin;
    Parm m_EtaTrimMax;

    IntParm m_CapUMinTrimOption;
    IntParm m_CapUMaxTrimOption;

    Parm m_CapUMinTrimLength;
    Parm m_CapUMinTrimOffset;
    Parm m_CapUMinTrimStrength;
    BoolParm m_CapUMinTrimSweepFlag;

    Parm m_CapUMaxTrimLength;
    Parm m_CapUMaxTrimOffset;
    Parm m_CapUMaxTrimStrength;
    BoolParm m_CapUMaxTrimSweepFlag;

    BoolParm m_V1TrimFlag;
    Parm m_V1TrimBegin;
    Parm m_V1TrimEnd;

    BoolParm m_V2TrimFlag;
    Parm m_V2TrimBegin;
    Parm m_V2TrimEnd;

    BoolParm m_ChordTrimFlag;
    Parm m_ChordTrimMin;
    Parm m_ChordTrimMax;

    BoolParm m_Side1TrimFlag;
    Parm m_Side1Trim;

    BoolParm m_Side2TrimFlag;
    Parm m_Side2Trim;

    BoolParm m_Side3TrimFlag;
    Parm m_Side3Trim;

    BoolParm m_Side4TrimFlag;
    Parm m_Side4Trim;

    bool IsWingParent()                             { return m_WingParentFlag; }


protected:

    virtual void UpdateSurf();
    virtual void UpdatePreTess();
    virtual void UpdateCopyXFormParms();
    virtual void UpdateCopySurfParms();
    virtual void UpdateCopyTessParms();

    virtual void UpdateDrawObj();
    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );

    virtual void OffsetCurve( curve_type & crv, double offset );
    virtual void TranslateCurve( curve_type & crv, const vec3d & offset );
    virtual vec3d ComputeCenter( curve_type & crv );
    virtual void ReSkin( VspSurf & surf, vector< rib_data_type > & rib_vec );

    virtual bool CheckIfRibIsPoint( rib_data_type & rib );

    virtual void CenterRibCurves( VspSurf & surf, const VspSurf & ref_surf, double offset );
    virtual void OffsetEndRibs( VspSurf & surf, double offset );

    // Caps surf's ends with the caps the Conformal takes from its parent.
    void CapAsParent( VspSurf & surf );

    // Whether a cap of type cap_type carries the body on from its end: a round, point, cone, ogive or profile cap.
    // The conformal's cap is offset from the parent's, from the end where it is.
    static bool CapContinuesBody( int cap_type );

    // The length and radius, in length units, of the cap offset by off inside the parent's of type cap_type, len
    // long and of radius rad, on an end of half width hw: a cone's or ogive's on the same sphere less the offset,
    // or where the sphere is gone, to where its offset sides meet; a truncated cap's face moved back by the offset
    // and in across its side; any other's shorter by the offset.  back is how far the end moves back, to where the
    // offset body meets the offset cap: off tan( theta / 2 ) for a cap leaving the end at theta to the body, and
    // the length is from there.
    static void OffsetCap( int cap_type, bool trunc, double ang, double pexp, double hw, double len, double rad,
                           double off, double & len_off, double & rad_off, double & back );
    virtual void AdjustShape( VspSurf & surf, const VspSurf & ref_surf, double offset );

    // The curve of constant u offset along the spine from the start or end, moved further where the surface is
    // nearer the parent than offset when adjust is set.
    virtual double FindEndUOffsetCurve( VspSurf & surf, double offset, bool start_flag, curve_type & crv,
                                        bool adjust = true );
    virtual double AdjustForSurfaceDist( const VspSurf & surf, const ConformalSpine & spine, double u, double offset, bool backward_flag );

    virtual void TrimU( VspSurf & surf );
    virtual void TrimV( VspSurf & surf );

    virtual void SetWingTrimParms( VspSurf & surf );
    virtual void UpdateParms( VspSurf & surf );

    virtual void FindDists( const VspSurf & surf, piecewise_curve_type & curve, double u0, vector< double > & dist_vec );
    virtual double ComputeAvgOffset( VspSurf & surf, const VspSurf & ref_surf, double u );

    virtual double ComputeMaxOffsetError( VspSurf & surf, VspSurf &  ref_surf, double offset, int num_u, int num_w );


    bool m_WingParentFlag;

    // How far each end, min then max, moves back for a cap that carries the body on from it.
    double m_CapBack[2];

    // Whether the Conformal-of-a-Conformal refusal has already been reported for the parent
    // now in place.  UpdateSurf runs on every parameter change, and the message is worth
    // sending once rather than on each of them.
    bool m_ConformalParentReported;
    string m_ConformalParentID;

};



class ConformalSpine
{
public:

    ConformalSpine()
    {
        m_MaxDist = 0;
    }
    virtual ~ConformalSpine()            {};

    void Build( const VspSurf & surf );

    int GetNumSamps() const               { return m_DistVec.size(); }
    double GetMaxDist() const             { return m_MaxDist; }
    double FindUGivenDist( double d ) const;
    vec3d FindCenterGivenU( double u ) const;


    double FindUGivenLengthAlongSpine( double length ) const;
    double GetSpineLength() const;

protected:

    vector< double > m_UVec;
    vector< vec3d > m_CenterVec;
    vector< double > m_DistVec;

    double m_MaxDist;
};




#endif // !defined(VSPCONFORMALGEOM__INCLUDED_)
