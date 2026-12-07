//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//////////////////////////////////////////////////////////////////////
// SubSurface.h
// Alex Gary
//////////////////////////////////////////////////////////////////////

#ifndef SUBSURFACE_INCLUDED_
#define SUBSURFACE_INCLUDED_

#include "VspSurf.h"
#include "Vec2d.h"
#include "Vec3d.h"
#include "Parm.h"
#include "ParmContainer.h"
#include "DrawObj.h"
#include "ResultsMgr.h"
#include "APIDefines.h"
#include "XSecCurve.h"

class TMesh;
class TTri;
#include <string>
#include <unordered_map>
#include <vector>

// SubSurface Line Segment
class SSLineSeg
{
public:
    // SubSurface UW Line Type
    SSLineSeg();

    virtual void Update( Geom *geom, int indx );

    int m_TestType;

    virtual ~SSLineSeg();
    virtual bool Subtag( TTri* tri ) const;
    virtual bool Subtag( const vec3d & center ) const;
    virtual TMesh* CreateTMesh() const;
    virtual void AddToTMesh( TMesh* tmesh ) const;

    virtual void SetSP0( const vec3d & pnt )
    {
        m_SP0 = pnt;
    }
    virtual void SetSP1( const vec3d & pnt )
    {
        m_SP1 = pnt;
    }
    virtual void SetP0( const vec3d & pnt )
    {
        m_P0 = pnt;
    }
    virtual void SetP1( const vec3d & pnt )
    {
        m_P1 = pnt;
    }
    virtual vec3d GetP0() const
    {
        return m_P0;
    }
    virtual vec3d GetP1() const
    {
        return m_P1;
    }
    virtual vec3d GetSP0() const
    {
        return m_SP0;
    }
    virtual vec3d GetSP1() const
    {
        return m_SP1;
    }
    virtual void GetDOPts( const VspSurf* surf, const Geom* geom, vector < vec3d > &pts, int num_pnts ) const;
    virtual int CompNumDrawPnts( const VspSurf* surf, const Geom* geom ) const;
    virtual void Flip();

protected:
    vec3d m_SP0; // scaled uw points
    vec3d m_SP1;

    vec3d CompPnt( const VspSurf* surf, vec3d uw_pnt ) const;

private:
    vec3d m_P0; // none scaled uw points
    vec3d m_P1;
};

class SubSurface : public ParmContainer
{
public:
    SubSurface( const string& compID, int type );
    virtual ~SubSurface();
    virtual void ParmChanged( Parm* parm_ptr, int type );
    virtual int GetType()
    {
        return m_Type;
    }
    // Renaming is not a Parm change, so this marks the owning Geom dirty itself.
    virtual void SetName( const string& name, bool removeslashes = true );

    virtual string GetCompID()
    {
        return m_CompID;
    }

    // Which Geom's surface this subsurface lies on.  The mesher matches a subsurface to a surface
    // by comparing this against the Geom's own ID, so a subsurface handed from one Geom to another
    // has to be told.  Its parent container is its owner: the Geom, or the structure built on it.
    virtual void SetCompID( const string & id )
    {
        m_CompID = id;
    }
    virtual std::vector< std::vector< SSLineSeg > >& GetSplitSegs()
    {
        return m_SplitLVec;
    }
    virtual std::vector< SSLineSeg >& GetLVec()
    {
        return m_LVec;
    }
    virtual bool GetPolyFlag()
    {
        return m_PolyFlag;
    }
    virtual std::vector< std::vector< vec2d > > & GetPolyPntsVec()
    {
        return m_PolyPntsVec;
    }
    // Number each group of this subsurface's own Parms by how many of its Geom's subsurfaces, up to this one, have
    // Parms in that group, as counted in group_count.
    virtual void SetGroupDisplaySuffixes( unordered_map< string, int > & group_count );

    virtual void LoadDrawObjs( std::vector< DrawObj* >& draw_obj_vec );
    virtual void LoadPartialColoredDrawObjs( const string & ss_id, int surf_num, std::vector < DrawObj * > & draw_obj_vec, const vec3d &color );
    virtual void SetUpdateDraw( bool flag )
    {
        m_UpdateDrawFlag = flag;
    }

    virtual void SetLineColor( const vec3d & color )
    {
        m_LineColor = color;
    }

    static std::string GetTypeName( int type );

    virtual bool Subtag( TTri* tri ); // Method to subtag triangles from TMesh.
    virtual bool Subtag( const vec3d & center );
    virtual void ClampSegs();
    static void ReverseLSegChain( vector < SSLineSeg > & chain );
    static void ExtendLSegChain( const vector< SSLineSeg > &svec, int iseg, vector < bool > &usedseg, vector < SSLineSeg > & chain );
    static void BuildLSegChains( const vector< SSLineSeg > &svec, vector < vector < SSLineSeg > > & schainvec );

    virtual void Update();
    virtual void UpdateOrientation();
    virtual void UpdatePolygonPnts();
    virtual std::vector< TMesh* > CreateTMeshVec( const vector < double > &uvec, const vector < double > &vvec ) const; // Method to create a TMeshVector
    virtual void UpdateDrawObjs(); // Method to create lines to draw
    virtual void PrepareSplitVec();

    // Scale this sub-surface's dimensional Parms by currentScale.  Most sub-surface types are
    // defined in (non-dimensional) parametric u/w space and need nothing; the base is a no-op.
    virtual void Scale( double currentScale ) {}

    // Save, Load
    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    int m_Tag;
    IntParm m_TestType;
    IntParm m_MainSurfIndx;
    IntParm m_IncludeType; // Flag indicates whether or not to include wetted area of subsurf in parasite drag calcs

    // Parasite Drag Parms
    IntParm m_FFBodyEqnType;
    IntParm m_FFWingEqnType;
    Parm m_PercLam;
    Parm m_FFUser;
    Parm m_Q;
    Parm m_Roughness;
    Parm m_TeTwRatio;
    Parm m_TawTwRatio;

    IntParm m_IncludedElements; // Deprecated
    BoolParm m_CreateBeamElements;
    IntParm m_KeepDelShellElements;
    BoolParm m_DrawFeaPartFlag;
    IntParm m_FeaPropertyIndex;
    IntParm m_CapFeaPropertyIndex;
    IntParm m_FeaOrientationType;

    string m_FeaPropertyID;
    string m_CapFeaPropertyID;

    std::vector < vec3d > m_FeaOrientationVec;

protected:
    string m_CompID; // Component ID used to match Subsurface to a specific geom
    int m_Type; // Type of SubSurface
    std::vector< DrawObj > m_SubSurfHighlightDO;
    bool m_UpdateDrawFlag;
    DrawObj m_SubSurfDO;
    vector<SSLineSeg> m_LVec; // Line Segment Vector
    vector< vector<SSLineSeg> > m_SplitLVec; // Split Line Vector
    vec3d m_LineColor; // Line Color Displayed when drawn on screen

    //std::vector< vec2d > m_PolyPnts;
    std::vector< std::vector< vec2d > > m_PolyPntsVec;
    bool m_PolyPntsReadyFlag;
    bool m_FirstSplit;
    bool m_PolyFlag; // Flag to indicate if the SubSurface is a Polygon ( this affects how it is treated in CFDMesh )

    virtual int CompNumDrawPnts( Geom* geom )
    {
        return -1;
    }
};

class SSLine : public SubSurface
{
    // Const U or Const W Line which really just creates an SSLineSeg
    // but with more user friendly parameters
public:

    SSLine( const string& compID, int type = vsp::SS_LINE );
    virtual ~SSLine();

    IntParm m_ConstType; // Either constant u or constant w line
    Parm m_ConstVal; // Either the const u value or const w value of line
    BoolParm m_Val01; // Value is on 01 basis
    Parm m_ConstVal0N; // Value on 0N basis

    virtual bool Subtag( TTri* tri );
    virtual bool Subtag( const vec3d & center );

    virtual void Update();

protected:
    virtual int CompNumDrawPnts( Geom* geom );

};

class SSRectangle : public SubSurface
{
public:
    SSRectangle( const string& compID, int type = vsp::SS_RECTANGLE );
    virtual ~SSRectangle();

    Parm m_CenterU; // U location of square center
    Parm m_CenterW; // W location of square center
    Parm m_ULength; // Length of U dimension
    Parm m_WLength; // Length of W dimension
    Parm m_Theta; // Rotation Angle

    virtual void Update();
};

class SSEllipse : public SubSurface
{
public:
    SSEllipse( const string& compID, int type = vsp::SS_ELLIPSE );
    virtual ~SSEllipse();

    Parm m_CenterU; // U location of ellipse center
    Parm m_CenterW; // W location of ellipse center
    Parm m_ULength; // length of axis along u
    Parm m_WLength; // length of axis along w
    Parm m_Theta; // Rotation Angle
    IntParm m_Tess; // Number of line segments to break shape into

    virtual void Update();

};

class SSXSecCurve : public SubSurface
{
public:
    // The curve starts as a curve_type, an XSEC_CRV_TYPE
    SSXSecCurve( const string& compID, int type = vsp::SS_XSEC_CURVE, int curve_type = vsp::XS_CIRCLE );
    virtual ~SSXSecCurve();

    virtual void Update();

    virtual void SetXSecCurveType( int type );

    void CopyXSecCurve();
    void PasteXSecCurve();

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    virtual EditCurveXSec* ConvertToEdit();

    XSecCurve* GetXSecCurve()       { return m_XSCurve; }

    // Numbered as a subsurface is, and its curve with it.
    virtual void SetGroupDisplaySuffix( int num );
    virtual void SetGroupDisplaySuffixes( unordered_map< string, int > & group_count );

    virtual void Scale( double currentScale );

    Parm m_CenterU;
    Parm m_CenterW;

    IntParm m_Tess; // Number of line segments to break shape into

protected:
    virtual void ChangeID( const string &id );

    // The curve's groups carry the prefix SS_, so they are told apart from those of the Geom's cross sections,
    // and the number of this subsurface's SS_XsecCurve group.
    void NumberCurve();

    XSecCurve *m_XSCurve;

};

class SSIntersect : public SSXSecCurve
{
public:
    SSIntersect( const string& compID, int type = vsp::SS_INTERSECT );
    virtual ~SSIntersect();

    virtual void Intersect();

    // An earlier way of making an intersection subsurface, working from the Bezier surfaces rather
    // than from a discrete mesh.  It worked; the discrete path was taken instead.  Kept for
    // reference.  Restoring it also means restoring vsp::LimitedIntersectSurfaces, which was only
    // ever in the API so that geom_core could reach it, and which has since been taken back out.
    // virtual void IntersectBezier();

    virtual void SetFromUWChain( vector < vec3d > uwchain );

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    string m_IntersectID;

    Parm m_NCurves;
    Parm m_ICurve;

};

class SSControlSurf : public SubSurface
{
public:
    SSControlSurf( const string& compID, int type = vsp::SS_CONTROL );
    virtual ~SSControlSurf();
    virtual void Update();
    virtual void UpdateDrawObjs();
    virtual void LoadDrawObjs( std::vector< DrawObj* >& draw_obj_vec );
    virtual void PrepareSplitVec();
    virtual void Scale( double currentScale );

    // A control surface needs a wing-like surface: a Wing, a Prop, or a Clone of one.
    static bool IsValidParent( Geom* geom );

    IntParm m_Tess; // Number of line segments to break shape into

    Parm m_UStart; // U Starting location for control surface
    Parm m_UEnd;   // U End location for control surface

    BoolParm m_EtaFlag;
    Parm m_EtaStart;
    Parm m_EtaEnd;

    Parm m_StartLenFrac; // Percent chord that the control surface should occupy
    Parm m_EndLenFrac; // Percent chord that the control surface should occupy
    Parm m_StartLength; // Dimensional distance for control surface
    Parm m_EndLength; // Dimensional distance for control surface

    Parm m_StartAngle;
    Parm m_EndAngle;

    BoolParm m_StartAngleFlag;
    BoolParm m_EndAngleFlag;
    BoolParm m_SameAngleFlag;

    IntParm m_AbsRelFlag; // Flag to identify whether fractional or absolute should be used.
    BoolParm m_ConstFlag; // Flag to identify if start/end parameters are equal.
    BoolParm m_LEFlag; // Flag to indicate leading/trailing edge control surface.
    IntParm m_SurfType; // Defines if the control surface is on the upper/lower or both surfaces of the wing
    virtual void UpdatePolygonPnts();

    vector < vec3d > m_UWStart;
    vector < vec3d > m_UWEnd;

protected:

    vector < vec3d > m_UWStart01;
    vector < vec3d > m_UWEnd01;
    DrawObj m_HingeDO;
    DrawObj m_ArrowDO;

    int m_SepIndex;

    static void RefVec( vector < vec3d > &pt_vec, int nref );

};

class SSLineArray : public SubSurface
{
    // Array of Const U or Const W Lines used to define beam elements for FeaMesh
    public:

    SSLineArray( const string& compID, int type = vsp::SS_LINE_ARRAY );
    virtual ~SSLineArray();

    virtual void Update();

    virtual void CalcNumLines();

    virtual SSLine* AddSSLine( double location, int ind );

    virtual int GetNumLines()
    {
        return m_NumLines;
    }

    IntParm m_ConstType;
    BoolParm m_PositiveDirectionFlag;
    Parm m_Spacing; // Spacing (U or W) between each constant line
    Parm m_StartLocation;
    Parm m_EndLocation;

    protected:
    virtual int CompNumDrawPnts( Geom* geom ); // Remove?

    int m_NumLines;
};

class SSFiniteLine : public SubSurface
{
public:

    SSFiniteLine( const string& compID, int type = vsp::SS_FINITE_LINE );
    virtual ~SSFiniteLine();

    Parm m_UStart;
    Parm m_UEnd;
    Parm m_WStart;
    Parm m_WEnd;

    virtual void Update();

protected:

};


#endif
