//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// XSecSurfGeom.h: A Geom whose surfaces are skinned through XSecSurfs placed in space.
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSPXSECSURFGEOM__INCLUDED_)
#define VSPXSECSURFGEOM__INCLUDED_

#include "Geom.h"
#include "ParmMgr.h"
#include "XSec.h"
#include "XSecSurf.h"
#include "APIDefines.h"
#include "Parm.h"
#include "Vec3d.h"
#include <algorithm>
#include <map>
#include <string>
#include <vector>

//==================================================================================================//
//==================================================================================================//
//==================================================================================================//
//==================================================================================================//

//==== XSecSurf Geom ====//
/*
    A Geom of any number of surfaces, each skinned through an XSecSurf of BareXSecs that are placed in space with
    SetLoc.  A custom component's script builds them, and a built in component's UpdateSurf.
*/
class XSecSurfGeom : public Geom
{
public:
    // A Parm's value by group and name, as a preset gives it.
    struct PresetValue
    {
        PresetValue( const string & group, const string & name, double val )
        {
            m_Group = group;
            m_Name = name;
            m_Val = val;
        }

        string m_Group;
        string m_Name;
        double m_Val;
    };

    XSecSurfGeom( Vehicle* vehicle_ptr );
    virtual ~XSecSurfGeom();

    virtual void ClearXSecSurfs();

    virtual int GetNumXSecSurfs() const                   { return ( int )m_XSecSurfVec.size(); }
    virtual XSecSurf* GetXSecSurf( int index );

    //==== Skin XSecs ====//
    virtual void SkinXSecSurf( bool closed_flag );
    virtual void CloneSurf( int index, Matrix4d & mat );
    virtual void TransformSurf( int index, Matrix4d & mat );

    //==== Set VSP Surf Type ====//
    // The type every surface is skinned and flagged as.
    virtual void SetVspSurfType( int type )               { m_VspSurfType = type; }
    virtual int GetVspSurfType( int surf_id ) const       { return m_VspSurfType; }
    virtual void SetVspSurfCfdType( int type )            { m_VspSurfCfdType = type; }

    //==== Offset XSecs For Conformal =====//
    virtual void OffsetXSecs( double off );

    // True for a Geom whose surface takes its shape from its parent's, so a move or a new parent rebuilds it.
    virtual bool ShapeFollowsParent() const                { return false; }
    virtual void SetDirtyFlags( Parm* parm_ptr );
    virtual void SetParentID( const string &id );

    // Rows across U of a component that sets them by part of its surface; any other takes Tess_U everywhere.
    virtual void GetUWTess( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen,
                            vector< double > &utess, vector< double > &vtess, const int & n_ref = 0 ) const;
    virtual void UpdateTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen,
                                  vector< vector< vec3d > > &pnts, vector< vector< vec3d > > &norms,
                                  vector< vector< vec3d > > &uw_pnts, const int & n_ref = 0 ) const;
    virtual void UpdateSplitTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess,
                                       vector< vector< vector< vec3d > > > &pnts,
                                       vector< vector< vector< vec3d > > > &norms ) const;

    // The ID of parms[i], or empty where there is none.
    template < class T >
    static string ParmIDAt( const vector< T* > & parms, int i )
    {
        if ( i < 0 || i >= ( int )parms.size() || !parms[i] )
        {
            return string();
        }
        return parms[i]->GetID();
    }

protected:

    // A built in component builds its surfaces between these, in the same order each update.  A surface or cross
    // section already in the place a new one is asked for, and of the same type, is used again, so it keeps its ID
    // from one update to the next.  Those not used again are deleted at the end.
    void BeginXSecSurfs();
    void EndXSecSurfs();

    // The next surface, its pointer rather than its ID, of cross sections of type xsec_type.
    XSecSurf* NewXSecSurf( int xsec_type = vsp::XSEC_BARE );

    // The next cross section of the surface, of type type, put at loc, with no continuity to its neighbors and its
    // skinning conditions unset.
    BareXSec* AppendXSec( XSecSurf* xsec_surf, int type, const vec3d & loc );

    // The multiple Tess_W less one must be of, for rows around to land on every corner of every section: the
    // least common multiple of the sections' numbers of corners, those of a linear section its points, a box's
    // eight counting the middles of its sides, and an ellipse's four, the ends of its axes.  A component sets
    // m_TessMult to 1 before it builds its sections, names each section's corners with NeedTessW, and then gives
    // it to Tess_W.
    void NeedTessW( int n );

    // A linear section at x through the points ( ys[i], zs[i] ), closed back to the first, its points spaced
    // evenly in its parameter.
    void AddPolySection( XSecSurf* surf, double x, const vector< double > & ys, const vector< double > & zs );

    // A component that sets its own end caps takes every type, and leaves the Parms that describe them out of reach.
    void HideEndCaps();

    // The size a Rel and Abs pair of Parms makes: the ratio times upper where rel_flag is set, else the abs size,
    // which sets the ratio.
    static double RelAbs( Parm & abs_parm, Parm & ratio_parm, BoolParm & rel_flag, double upper );

    // Lengths closer than this, on a body of radius r, are equal.
    static double Tol( double r );

    // The height of the mold line of radius r above the axis, half_width to the side.
    static double Under( double r, double half_width );

    // The rolls about x of n members, in degrees clockwise looking forward from the top: those the Parms hold where
    // given is set, and otherwise evenly spaced, written to the Parms.
    static void SpaceRolls( bool given, int n, const vector< Parm* > & phi );

    // Each of the first nsurf surfaces, rolled to each of the n rolls after pre has placed it.  Each surface's
    // copies are made before it is itself moved, so each starts from the surface as built.
    void RollSurfs( int nsurf, int n, const vector< Parm* > & phi, const Matrix4d & pre );

    // The rows across U of each unit of the surface's U, a cap or a section, in order, from its first end: false
    // where the component takes Tess_U everywhere.
    virtual bool GetTessUVec( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess,
                              vector< int > &tessvec ) const    { return false; }

    // The values of this Geom's Parms in groups, but those named in skip.
    void GetPresetValues( const vector< string > & groups, const vector< string > & skip,
                          vector< PresetValue > & vals );

    // Sets each of this Geom's Parms named in vals; the names it does not have are passed over.
    void SetPresetValues( const vector< PresetValue > & vals );

    // Sizes parms to n.  Those past n are deleted.  Each one added is a Parm of type parm_type named name_k, k its
    // place counted from first, in group, with value val between lower and upper.  Answers the size before, the
    // index the new Parms start at.
    template < class T >
    int ResizeParms( vector< T* > & parms, int n, int parm_type, const string & name, double val, double lower,
                     double upper, const string & descript, int first = 1, const string & group = "Design" )
    {
        n = std::max( n, 0 );
        int old = ( int )parms.size();
        for ( int i = n; i < old; i++ )
        {
            delete parms[i];
        }
        if ( n < old )
        {
            parms.resize( n );
        }
        for ( int i = old; i < n; i++ )
        {
            T* p = dynamic_cast< T* >( ParmMgr.CreateParm( parm_type ) );
            if ( p )
            {
                p->Init( name + "_" + std::to_string( i + first ), group, this, val, lower, upper );
                p->SetDescript( descript );
            }
            parms.push_back( p );
        }
        return old;
    }

    // Deletes the Parms of parms.
    template < class T >
    static void DeleteParms( vector< T* > & parms )
    {
        for ( int i = 0; i < ( int )parms.size(); i++ )
        {
            delete parms[i];
        }
        parms.clear();
    }

    // The value of the Parm name of group in a Geom's XML node, or def where it has none.  A Geom whose Parms are
    // sized by a count reads the count first, so the Parms are there for the rest of the node to set.
    static double DesignValue( xmlNodePtr & node, const char* name, double def, const char* group = "Design" );

    // A cross section at loc that is a point, an ellipse w across and h high, a circle d across, or a rectangle w
    // across and h high with square corners.
    BareXSec* AppendPointXSec( XSecSurf* xsec_surf, const vec3d & loc );
    BareXSec* AppendEllipseXSec( XSecSurf* xsec_surf, const vec3d & loc, double w, double h );
    BareXSec* AppendCircleXSec( XSecSurf* xsec_surf, const vec3d & loc, double d );
    BareXSec* AppendRectXSec( XSecSurf* xsec_surf, const vec3d & loc, double w, double h );

    vector< XSecSurf* > m_XSecSurfVec;

    int m_TessMult;

    // Where NewXSecSurf and each surface's AppendXSec are up to.
    int m_NextSurf;
    map< XSecSurf*, int > m_NextXSec;

    // Moves where the next AppendXSec on xsec_surf goes to index, so a section appended already is made again
    // there, and answers where it was.
    int SetNextXSec( XSecSurf* xsec_surf, int index );

    // Deletes the surfaces from index on.
    void DeleteXSecSurfsFrom( int index );

    int m_VspSurfType;
    int m_VspSurfCfdType;

    virtual void UpdateFlags();

    bool m_ConformalFlag;
    double m_ConformalOffset;
    virtual void ApplyConformalOffset( double off );
};


#endif // !defined(VSPXSECSURFGEOM__INCLUDED_)
