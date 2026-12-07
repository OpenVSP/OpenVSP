//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//////////////////////////////////////////////////////////////////////
// SCurve.h
// J.R Gloudemans
//////////////////////////////////////////////////////////////////////

#if !defined(SCURVE_SCURVE__INCLUDED_)
#define SCURVE_SCURVE__INCLUDED_

#include "Surf.h"
#include "SimpleMeshSettings.h"
#include "BezierCurve.h"

#include "Vec2d.h"
#include "Vec3d.h"

#include "MapSource.h"

#include <cassert>

#include <vector>
#include <list>
#include <cstddef>
using namespace std;

class ICurve;

// The split sources whose strengths the ends of every chain are measured against, in the order
// they are taken, with a tree over where they lie.  Each node of the tree holds the least and
// greatest strength below it, kept current as strengths fall.
struct SplitSourceSet
{
    explicit SplitSourceSet( const list< MapSource* > &src );

    // The least of t and str + grm1 * r over every source, r its distance from p.
    double LeastReach( const vec3d &p, double grm1, double t ) const;

    // The sources, in their order, that would change the target t0 at one of the two points p,
    // or be changed by it: those where str + grm1 * r falls below t0, or where tlo + grm1 * r
    // falls below str, tlo being the least the target can fall to.
    void Gather( const vec3d p[2], const double t0[2], const double tlo[2], double grm1, vector< size_t > &found ) const;

    // Takes up source k's current strength, or every source's.
    void Refresh( size_t k );
    void RefreshAll();

    vector< MapSource* > m_Src;

    // Every strength was finite when the set was made.  The tree's bounds need it.
    bool m_Finite;

private:

    struct Node
    {
        double m_Lo[3];
        double m_Hi[3];
        int m_Child;    // First of two children, or -1 for a leaf.
        int m_Parent;
        int m_Begin;
        int m_End;
        double m_Min;
        double m_Max;
    };

    void FillNode( int inode, int parent, int begin, int end );
    void SetBounds( int inode );
    double NearDist( int inode, const vec3d &p ) const;

    vector< Node > m_Node;
    vector< size_t > m_Order;  // Sources by leaf
    vector< int > m_Leaf;      // Leaf holding each source
};

//==== Parameter line of a surface a curve runs along ====//
// A patch border, or the seam where split and join put two pieces of a surface back together,
// is a line of constant u or w.  It is recorded where the curve is made.
class ParmLine
{
public:
    enum { NONE, U_CONST, W_CONST };

    ParmLine()
    {
        m_Kind = NONE;
        m_Val = 0.0;
    }
    ParmLine( int kind, double val )
    {
        m_Kind = kind;
        m_Val = val;
    }

    // A line of the patch between ( ua, wa ) and ( ub, wb ), or NONE where neither is held
    static ParmLine Between( double ua, double wa, double ub, double wb );

    bool IsLine() const
    {
        return m_Kind != NONE;
    }

    // uw with its constant parameter set to the line's
    vec3d OnLine( const vec3d &uw ) const;

    // The parameter that runs along the line
    double Along( const vec3d &uw ) const;

    int m_Kind;
    double m_Val;
};

//////////////////////////////////////////////////////////////////////
class SCurve
{
public:

    SCurve();
    SCurve( Surf* s );
    virtual ~SCurve();

    void SetSurf( Surf* s )
    {
        m_Surf = s;
    }
    Surf* GetSurf()
    {
        return m_Surf;
    }

    double GetTargetLen( SimpleGridDensity *grid_den, SCurve *BCurve, const vec3d &p, const vec3d &uw, const vec3d &uwB, int &reason );

    void BorderTesselate( );
    void BorderTesselate( int npt );
    void CheapTesselate( );
    void ProjectTessToSurf( SCurve* sca );

    // This border's points moved to where othercurve's lie, each found along the border from
    // this curve's own point of the same index.  The two must have been tessellated with the
    // same number of points.
    void ProjectBorderTess( SCurve* othercurve );
    void InterpDistTable( double idouble, double &t, double &u, double &s, double &dsdi, int &reason );
    void BuildDistTableGeom();
    void BuildDistTableGeomB( SCurve* BCurve );
    void BuildDistTable( SimpleGridDensity* grid_den, SCurve* BCurve, SplitSourceSet & splitSources );
    void CleanupDistTable();
    void LimitTarget( SimpleGridDensity* grid_den );
    void TessEndPts();
    bool NewtonFind( double starget, double &s, double &ireal, double &t, double &dsdi, double &u, int &reason );
    bool BisectFind( double starget, double &s, double &ireal, double &t, double &dsdi, double &u, int &reason, int direction );
    void TessIntegrate( int direction, vector< double > &stess );
    void STessToUTess();
    void STessToUTess( const vector< double > &stess, vector< double > &utess );
    void TessIntegrateAndSmooth();
    void DoubleTess();
    void UWTess();
    void SpreadDensity( SCurve* BCurve );
    void SpreadDensityA();
    void SpreadDensityB( SCurve* BCurve );
    void CalcDensity( SimpleGridDensity* grid_den, SCurve* BCurve, SplitSourceSet & splitSources );
    void ApplyESAtUW( const vec3d &uw, const vec3d &p, double t, int reason );
    void Tesselate();

    void InterpolateLinear( const vector<vec3d> &pnts_to_interpolate );
    void PromoteTo( int deg );

    double Length( int num_segs );

    void GetBorderCurve( Bezier_curve & crv ) const;

    vector< double > GetUTessPnts()
    {
        return m_UTess;
    }
    void Tesselate( const vector< double > & u_tess );

    vector< vec3d > GetUWTessPnts()
    {
        return m_UWTess;
    }

    void SetICurve( ICurve* iptr )
    {
        m_ICurve = iptr;
    }
    ICurve* GetICurve()
    {
        return m_ICurve;
    }

    Bezier_curve GetUWCrv() const;

    // The UW curve at parameter t, and the parameters its segments start and end at, as the
    // Bezier_curve GetUWCrv returns has them
    vec3d UWCompPnt( double t ) const;
    void GetUWParms( vector< double > &parms ) const;

    void SetUWCrv( const Bezier_curve &crv )
    {
        m_UWCrv = crv;
        vector< vec3d >().swap( m_UWPolyline );
        CleanupDistTable();
    }

    void FlipDir();

    void SetParmLine( const ParmLine &line )
    {
        m_ParmLine = line;
    }
    const ParmLine & GetParmLine() const
    {
        return m_ParmLine;
    }

    // void Draw();

    vec3d CompPntUW( double u );

    void TessAdapt( const Surf& srf, double tol, int Nlimit );

protected:

    Surf* m_Surf;               // Surface
    ICurve* m_ICurve;           // ICurve


    Bezier_curve m_UWCrv;       // UW Curve

    // The UW curve when InterpolateLinear made it: the corners of the same piecewise linear
    // curve, at a fraction of the memory.  m_UWCrv is left empty while this is in use.
    vector< vec3d > m_UWPolyline;

    vec3d UWPolylinePnt( double t ) const;
    vec3d UWCompPnt01( double u ) const;
    vec3d UWFirstPnt() const;
    vec3d UWLastPnt() const;
    int UWNumSections() const;

    // The parameter line of m_Surf the curve lies on, where it is one
    ParmLine m_ParmLine;

    vector< double > m_UTess;   // Tess Curve Pnts in U Space
    vector< vec3d > m_UWTess;   // Tess Curve Pnts in UW Space
    vector< double > m_STess;    // Tess Curve Pnts in arc-length

    int num_segs;
    vector< double > u_vec;
    vector< double > dist_vec;
    vector< double > target_vec;
    vector< double > reason_vec;

    // Where each entry of the table sits, in the surface's parameters and in space.  The
    // curve does not move while density is spread along it, so these are worked out once and
    // the passes after the first recompute only the targets.  CleanupDistTable drops them.
    vector< vec3d > m_TableUW;
    vector< vec3d > m_TablePnt;

    // The same for the curve on the other side of the intersection, which the spreading
    // walks in step with this one.  Held here because it is this curve's table, and rebuilt
    // if a different partner is ever handed in.
    SCurve* m_TableBCurve = nullptr;
    vector< vec3d > m_TableUWB;
    vector< vec3d > m_TablePntB;
};


#endif
