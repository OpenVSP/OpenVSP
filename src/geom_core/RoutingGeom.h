//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// RoutingGeom.h:
// Rob McDonald
//
//////////////////////////////////////////////////////////////////////



#if !defined(VSPROUTINGGEOM__INCLUDED_)
#define VSPROUTINGGEOM__INCLUDED_


#include "Geom.h"
#include "GeomInterface.h"
#include "XSec.h"
#include "XSecSurf.h"
#include "DrawObj.h"
#include "Parm.h"
#include "ParmContainer.h"
#include "SimpleFeatureTess.h"
#include "TMesh.h"
#include "Vec3d.h"
#include <cstddef>
#include <string>
#include <vector>

class RoutingPoint : public ParmContainer
{
public:
    RoutingPoint();

    // Scale this point's dimensional Parms (length-mode L coordinate and absolute/relative XYZ
    // offsets) by currentScale.  Parametric coordinates (u, w, r01, ...) are dimensionless.
    virtual void Scale( double currentScale );

    void Update();
    vec3d GetPt();
    string GetParentID() const { return m_ParentID; };
    void SetParentID( const string &id );

    void SetPlaced( bool p ) { m_Placed = p; };
    bool IsPlaced() const { return m_Placed; };

    void UpdateParms();

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );
    virtual void ParmChanged( Parm* parm_ptr, int type );

    IntParm m_SurfIndx;

    IntParm m_CoordType;

    Parm m_U;
    Parm m_U0N;
    BoolParm m_U01Flag;
    Parm m_W;

    Parm m_R;
    BoolParm m_R01Flag;
    Parm m_R0N;
    Parm m_S;
    Parm m_T;

    Parm m_L;
    BoolParm m_L01Flag;
    Parm m_L0Len;
    Parm m_M;
    Parm m_N;

    Parm m_Eta;

    IntParm m_DeltaType;

    Parm m_DeltaX;
    Parm m_DeltaY;
    Parm m_DeltaZ;

    Parm m_DeltaXRel;
    Parm m_DeltaYRel;
    Parm m_DeltaZRel;

    Parm m_Radius;

    vec3d m_AttachOrigin;
    vector < vec3d > m_AttachAxis;

protected:
    string m_ParentID;
    vec3d m_Pt;

    bool m_Placed;

};

//==== A Geom whose shape is a route ====//
// Implemented by RoutingGeom.  A route is a curve through points on other Geoms, built in the
// Geom's own frame and placed by symmetry on output (drawing, bounding box, mass).  It is not
// exported.  A Clone borrows the unplaced route.
class RouteRole : virtual public GeomInterface
{
public:
    // The behavior type this role belongs to; checked by Geom::CastTo.
    static int BehaviorType()   { return ROUTING_GEOM_TYPE; }

    virtual ~RouteRole()  {}

    // The route in its own frame.
    virtual const vector < VspCurve > & GetMainRouteCurveVec() const = 0;

    // Its tessellation: the rounded curve, and the corner points it was threaded through.
    virtual const vector < SimpleFeatureTess > & GetMainRouteCurveTessVec() const = 0;
    virtual const vector < SimpleFeatureTess > & GetMainRouteTessVec() const = 0;

    // Mass per unit length along the route.
    virtual double GetRouteLinearDensity() const = 0;

    // How many corner points the route was threaded through.
    virtual int GetNumRoutePts() const = 0;

    // What the route weighs and where.  A line of mass, so it has no volume to hand back.
    vector < TetraMassProp* > ComputeMassProp() const;

    // Points on the route as this Geom places it.  index runs along the route, symm_index picks
    // the symmetric copy.
    vec3d GetRoutePtCoord( int index, int symm_index ) const;
    vector < vec3d > GetAllRoutePtCoord( int symm_index ) const;
    vector < vec3d > GetRouteCurve( int symm_index ) const;

protected:
    // The route's extent, placed.
    void BuildRouteBndBox( BndBox &bbox ) const;

    // The route drawn as line segments, placed.
    void BuildRouteLineDrawObj( DrawObj &dobj ) const;

    // The route placed, one entry per symmetric copy.
    vector < SimpleFeatureTess > m_RouteTessCurveVec;
    vector < SimpleFeatureTess > m_RouteTessVec;
};


//==== Routing Geom ====//
class RoutingGeom : public Geom, public RouteRole
{
public:
    RoutingGeom( Vehicle* vehicle_ptr );
    virtual ~RoutingGeom();

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    virtual void UpdateParents();

    // Number each point's group by its place, as they are added, removed and moved.
    void ReSuffixPoints();
    virtual void GetDependencyIDs( vector< string > &ids );

    virtual void ComputeCenter();

    virtual void ApplyScale( double currentScale );

    virtual void AddDefaultSources( double base_len = 1.0 );

    virtual void OffsetXSecs( double off );

    virtual const vector < VspCurve > & GetMainRouteCurveVec() const                 { return m_MainRouteCurveVec; }
    virtual const vector < SimpleFeatureTess > & GetMainRouteCurveTessVec() const    { return m_MainRouteCurveTessVec; }
    virtual const vector < SimpleFeatureTess > & GetMainRouteTessVec() const         { return m_MainRouteTessVec; }
    virtual double GetRouteLinearDensity() const                                    { return m_LinearDensity(); }
    virtual int GetNumRoutePts() const                                              { return m_RoutingPointVec.size(); }

    virtual int GetNumPt() const          { return m_RoutingPointVec.size(); };
    virtual RoutingPoint* AddPt();
    virtual RoutingPoint* InsertPt( int index );
    virtual void DelPt( int index );
    virtual void DelAllPt();

    virtual int MovePt( int index, int reorder_type );

    virtual RoutingPoint * GetPt( int index );
    virtual vector < RoutingPoint* > GetAllPt()      { return m_RoutingPointVec; };

    virtual string GetPtID( int index ) const;
    virtual vector < string > GetAllPtIds() const;

    void SetPlaced( int index, bool p );
    bool IsPlaced( int index ) const;

    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );

    int m_ActivePointIndex;
    bool m_Picking;

    Parm m_Length;
    Parm m_SymmLength;

    Parm m_LinearDensity;
    Parm m_Mass;
    Parm m_SymmMass;

protected:

    virtual void UpdateSurf();
    virtual void UpdateCopyXFormParms();
    virtual void DisableParms();

    virtual void UpdateSymmAttach();
    virtual void UpdateDrawObj();
    virtual void UpdateBBox();
    virtual void UpdateTessVec();
    virtual void UpdateXForm();

    vector < RoutingPoint* > m_RoutingPointVec;


    DrawObj m_RouteLineDO;

    DrawObj m_DynamicRouteDO;
    DrawObj m_ActivePointDO;
    vector < DrawObj > m_ActivePointAxisDrawObj_vec;

    std::size_t m_ParentHash;
    vector < string > m_ParentVec;

    vector < VspCurve > m_MainRouteCurveVec;

    vector <SimpleFeatureTess> m_MainRouteCurveTessVec;
    vector <SimpleFeatureTess> m_MainRouteTessVec;
};

#endif // !defined(VSPROUTINGGEOM__INCLUDED_)
