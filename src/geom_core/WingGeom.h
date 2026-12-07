//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// WingGeom.h:
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSPWINGGEOM__INCLUDED_)
#define VSPWINGGEOM__INCLUDED_


#include "Geom.h"
#include "GeomInterface.h"
#include "StackGeom.h"
#include "XSec.h"
#include "XSecSurf.h"
#include "Airfoil.h"
#include "DrawObj.h"
#include "Parm.h"
#include "Vsp1DCurve.h"
#include "VspCurve.h"
#include "VspSurf.h"
#include <string>
#include <vector>

typedef eli::geom::curve::piecewise_general_creator< double, 3, surface_tolerance_type > piecewise_general_curve_creator_type;
typedef piecewise_general_curve_creator_type::joint_data joint_data_type;

double CalcTanSweepAt( double loc, double sweep, double baseloc, double aspect, double taper );

//==== Wing Driver Group ====//
class WingDriverGroup : public DriverGroup
{
public:

    WingDriverGroup();

    virtual void UpdateGroup( vector< string > parmIDs );
    virtual bool ValidDrivers( vector< int > choices );
};

class BlendWingSect : public XSec
{
public:
    BlendWingSect( XSecCurve *xsc );

    virtual void ValidateParms( bool first, bool last );

    Parm m_InLESweep;
    Parm m_InTESweep;
    Parm m_InLEDihedral;
    Parm m_InTEDihedral;
    Parm m_InLEStrength;
    Parm m_InTEStrength;

    Parm m_OutLESweep;
    Parm m_OutTESweep;
    Parm m_OutLEDihedral;
    Parm m_OutTEDihedral;
    Parm m_OutLEStrength;
    Parm m_OutTEStrength;

    IntParm m_InLEMode;
    IntParm m_OutLEMode;
    IntParm m_InTEMode;
    IntParm m_OutTEMode;
};

//==== Wing Section ====//
class WingSect : public BlendWingSect
{
public:

    WingSect( XSecCurve *xsc );

    virtual void ParmChanged( Parm* parm_ptr, int type );

    virtual void SetScale( double scale );
    virtual void Update();
    virtual void UpdateFromWing();
    virtual void CopyBasePos( XSec* xs );
    virtual vector< string > GetDriverParms();
    virtual void ForceChordVal( double val, bool root_chord_flag );
    virtual void ForceSpanRcTc( double span, double rc, double tc );
    virtual double GetTanSweepAt( double sweep, double loc  );

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    virtual void ReadV2File( xmlNodePtr &root );

    virtual void GetJoints( bool first, bool last,
                            joint_data_type &te_joint, const curve_point_type &te_point, const curve_point_type &te_in, const curve_point_type &te_out,
                            const double &te_in_str, const double &te_out_str,
                            joint_data_type &le_joint, const curve_point_type &le_point, const curve_point_type &le_in, const curve_point_type &le_out,
                            const double &le_in_str, const double &le_out_str );

    virtual void GetPoints( curve_point_type &te_point, curve_point_type &le_point );

    // Build the LE and TE tangent vectors that control the blend on one side of this
    // section.  'in' selects the parameters that control the blend inboard of this
    // section, otherwise the parameters controlling the blend outboard are used.
    virtual void GetBlendTangents( bool in, vec3d &te_tan, vec3d &le_tan );

    virtual void SetUnsetParms( int irib, const VspSurf &surf, const double &te_in_str, const double &te_out_str, const double &le_in_str, const double &le_out_str );

    WingDriverGroup m_DriverGroup;

    Parm m_Aspect;
    Parm m_Taper;
    Parm m_Area;
    Parm m_Span;
    Parm m_AvgChord;
    Parm m_TipChord;
    Parm m_RootChord;

    Parm m_RootCluster;
    Parm m_TipCluster;

    Parm m_Sweep;
    NotEqParm m_SweepLoc;
    Parm m_SecSweep;
    NotEqParm m_SecSweepLoc;

    Parm m_Twist;
    Parm m_TwistLoc;

    Parm m_Dihedral;
    BoolParm m_RotateMatchDiedralFlag;
    BoolParm m_TwistInXZPlaneFlag;

    Parm m_ProjectedSpan;

    double m_XDelta;
    double m_YDelta;
    double m_ZDelta;

    double m_XRotate;
    double m_YRotate;
    double m_ZRotate;
    double m_SectAxis;

    bool m_XYTwist;

    double m_XCenterRot;
    double m_YCenterRot;
    double m_ZCenterRot;

    double m_ThickScale;

    // Distances to the neighboring sections, cached by SetUnsetParms.  These scale the
    // strength parameters into the tangent vectors the blend actually uses.
    double m_TEInStr;
    double m_TEOutStr;
    double m_LEInStr;
    double m_LEOutStr;

protected:

    enum { V2_AR_TR_A = 0,
           V2_AR_TR_S = 1,
           V2_AR_TR_TC = 2,
           V2_AR_TR_RC = 3,
           V2_S_TC_RC = 4,
           V2_A_TC_RC = 5,
           V2_TR_S_A = 6
    };

};

//==== A Geom that is a wing ====//
// Implemented by WingGeom and by a Clone standing in for one.  The reference quantities, each at
// this Geom's own symmetry.
class WingRole : virtual public GeomInterface
{
public:
    // The behavior type this role belongs to; checked by Geom::CastTo.
    static int BehaviorType()   { return MS_WING_GEOM_TYPE; }

    virtual double GetWingTotalArea() const = 0;
    virtual double GetWingCurvedArea() const = 0;
    virtual double GetWingTotalSpan() const = 0;
    virtual double GetWingMAC() const = 0;
    virtual double GetWingTotalChord() const = 0;
};

//==== Wing Geom ====//
class WingGeom : public GeomXSec, public WingRole
{
public:

    WingGeom( Vehicle* vehicle_ptr );
    virtual ~WingGeom();

    virtual void Update( bool fullupdate = true );

    virtual void ComputeCenter();

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    virtual int NumXSec()                                { return m_XSecSurf.NumXSec(); }

    virtual int GetNumXSecSurfs() const                       { return 1; }
    virtual XSecSurf* GetXSecSurf( int index )            { return &m_XSecSurf; }


    bool IsClosed() const;

    virtual void ApplyScale( double currentScale );
    virtual void AddDefaultSources( double base_len = 1.0 );
    virtual double ComputeMAC()                           { return m_MAC(); }
    virtual double GetWingTotalArea() const               { return m_TotalArea(); }
    virtual double GetWingCurvedArea() const              { return m_CurvedArea(); }
    virtual double GetWingTotalSpan() const               { return m_TotalSpan(); }
    virtual double GetWingMAC() const                     { return m_MAC(); }
    virtual double GetWingTotalChord() const              { return m_TotalChord(); }

    // Section 0 only holds the root airfoil, so sections are edited from 1 on.  A section can
    // be inserted after the last.  The Wing's own Parm says which section the GUI is editing.
    virtual int FirstEditableXSec()                       { return 1; }
    virtual int LastInsertAfterXSec()                     { return m_XSecSurf.NumXSec() - 1; }
    virtual IntParm & ActiveSectParm()                    { return m_ActiveWingSection; }

    virtual WingSect* GetWingSect( int index );
    virtual void SplitWingSect( int index );

    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );

    virtual void ReadV2File( xmlNodePtr &root );
    virtual void OffsetXSecs( double off );

    virtual void ChangeRC( Parm * p, WingSect * sect );

    virtual double UtoEta( const double &u, bool ignoreCap = false );
    virtual double EtatoU( const double &eta, bool ignoreCap = false );

    //==== Planform Parms ====//
    Parm m_TotalSpan;
    Parm m_TotalProjSpan;
    Parm m_TotalChord;
    Parm m_TotalArea;
    Parm m_TotalAR;
    Parm m_MAC;
    Parm m_CurvedArea;


    Parm m_LECluster;
    Parm m_TECluster;

    Parm m_SmallPanelW;
    Parm m_MaxGrowth;

    BoolParm m_RelativeDihedralFlag;
    BoolParm m_RelativeTwistFlag;
    BoolParm m_RotateAllAirfoilMatchDiedralFlag;
    BoolParm m_CorrectAirfoilThicknessFlag;
    BoolParm m_TwistAllInXZPlaneFlag;

    IntParm m_ActiveWingSection;
    BoolParm m_ShowBlendingFlag;

    enum { V2_NACA_4_SERIES = 1,
           V2_BICONVEX = 2,
           V2_WEDGE = 3,
           V2_AIRFOIL_FILE = 4,
           V2_NACA_6_SERIES = 5
    };


protected:

    virtual void ChangeID( const string &id );
    virtual void UpdateSurf();
    virtual void GetUWTess( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen, vector< double > &utess, vector< double > &vtess, const int & n_ref = 0 ) const;
    virtual void UpdateTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen, vector< vector< vec3d > > &pnts, vector< vector< vec3d > > &norms, vector< vector< vec3d > > &uw_pnts, const int & n_ref = 0  ) const;
    virtual void UpdateSplitTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, vector< vector< vector< vec3d > > > &pnts, vector< vector< vector< vec3d > > > &norms ) const;
    virtual bool TessCapPatches() const
    {
        return true;
    }
    virtual void UpdatePreTess();
    virtual void UpdateHighlightDrawObj();

    // Build the bounding box spanning the section inboard of index.
    void UpdateSectBBoxDrawObj( const Matrix4d &relTrans, int index );

    // Build lines showing the blend tangents at the LE and TE of wing section index.
    void UpdateBlendDrawObj( const Matrix4d &relTrans, int index );
    // Set the chords next to the section at index to its own.
    virtual void MatchWingSections( int index );

    virtual void InitInsertedXSec( int index );
    virtual void XSecChanged( int index );

    virtual void CalculateMeshMetrics();

    virtual double ComputeTotalSpan();
    virtual double UpdateEta();
    virtual void UpdateMAC( const piecewise_curve_type &cle, const piecewise_curve_type &cte, const double &end_span );
    virtual double ComputeTotalProjSpan();
    virtual double ComputeTotalChord();
    virtual double ComputeTotalArea();
    virtual void UpdateTotalParameters();
    virtual void UpdateTotalSpan();
    virtual void UpdateTotalProjSpan();
    virtual void UpdateTotalChord();
    virtual void UpdateTotalArea();

    virtual void SetTempActiveXSec();

    virtual vector< WingSect* > GetWingSectVec();

    virtual double GetSumDihedral( int sect_id );

    vector<int> m_TessUVec;
    vector<int> m_UMergeVec;

    vector < double > m_RootClusterVec;
    vector < double > m_TipClusterVec;

    bool m_Closed;

    VspSurf m_FoilSurf;

    Vsp1DCurve m_TtoEta;
    Vsp1DCurve m_EtatoT;

    DrawObj m_SectBBoxDrawObj;      // Bounding box over the active section.
    // Blend tangent vectors at the active section.  The inboard ones are kept apart so they
    // can be drawn dashed -- the stipple is a property of the draw object.
    DrawObj m_BlendDrawObj;
    DrawObj m_BlendInboardDrawObj;
    DrawObj m_BlendArrowDrawObj;    // Arrowheads capping the blend tangent vectors.

};
#endif // !defined(VSPWINGGEOM__INCLUDED_)
