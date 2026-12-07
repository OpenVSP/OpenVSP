//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
//// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// ProjectionMgr.cpp: Projection Mgr Singleton.
//
//////////////////////////////////////////////////////////////////////

#include <cfloat>
#include <cmath>
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <list>

#include "ProjectionMgr.h"
#include "Vehicle.h"
#include "MeshGeom.h"
#include "MeshTagBuilder.h"
#include "ModeMgr.h"
#include "MessageMgr.h"
#include "IDMgr.h"
#include "PGMesh.h"

#include "triangle.h"
#include "triangle_api.h"

#include "delabella.h"

#include "StlHelper.h"
#include "Geom.h"
#include "VehicleMgr.h"
#include "APIDefines.h"
#include "Parm.h"
#include "VspSurf.h"
#include "XmlUtil.h"

//==== Constructor ====//
ProjectionMgrSingleton::ProjectionMgrSingleton()
{
    m_TargetSetIndex = DEFAULT_SET;
    m_BoundarySetIndex = DEFAULT_SET;

    m_TargetGeomID = string();
    m_BoundaryGeomID = string();
    m_DirectionGeomID = string();

    Init();
}

void ProjectionMgrSingleton::Init()
{
}

void ProjectionMgrSingleton::Wype()
{
}

void ProjectionMgrSingleton::Renew()
{
    Wype();
    Init();

    m_TargetSetIndex = DEFAULT_SET;
    m_BoundarySetIndex = DEFAULT_SET;

    m_ModeID = string();
    m_TargetGeomID = string();
    m_BoundaryGeomID = string();
    m_DirectionGeomID = string();
}

xmlNodePtr ProjectionMgrSingleton::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr projnode = xmlNewChild( node, nullptr, BAD_CAST"ProjectionMgr", nullptr );

    if ( projnode )
    {
        XmlUtil::AddIntNode( projnode, "TargetSetIndex", m_TargetSetIndex );
        XmlUtil::AddIntNode( projnode, "BoundarySetIndex", m_BoundarySetIndex );
        XmlUtil::AddStringNode( projnode, "ModeID", m_ModeID );
        XmlUtil::AddStringNode( projnode, "TargetGeomID", m_TargetGeomID );
        XmlUtil::AddStringNode( projnode, "BoundaryGeomID", m_BoundaryGeomID );
        XmlUtil::AddStringNode( projnode, "DirectionGeomID", m_DirectionGeomID );
    }

    return projnode;
}

xmlNodePtr ProjectionMgrSingleton::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr projnode = XmlUtil::GetNode( node, "ProjectionMgr", 0 );

    if ( projnode )
    {
        m_TargetSetIndex = XmlUtil::FindInt( projnode, "TargetSetIndex", m_TargetSetIndex );
        m_BoundarySetIndex = XmlUtil::FindInt( projnode, "BoundarySetIndex", m_BoundarySetIndex );
        m_ModeID = IDMgr.RemapRefID( XmlUtil::FindString( projnode, "ModeID", m_ModeID ) );
        m_TargetGeomID = IDMgr.RemapRefID( XmlUtil::FindString( projnode, "TargetGeomID", m_TargetGeomID ) );
        m_BoundaryGeomID = IDMgr.RemapRefID( XmlUtil::FindString( projnode, "BoundaryGeomID", m_BoundaryGeomID ) );
        m_DirectionGeomID = IDMgr.RemapRefID( XmlUtil::FindString( projnode, "DirectionGeomID", m_DirectionGeomID ) );
    }

    return projnode;
}

void ProjectionMgrSingleton::LoadDrawObjs( vector< DrawObj* > & draw_obj_vec )
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        assert( false );
        return;
    }

}

void ProjectionMgrSingleton::SetGeomIDs( const string &tid, const string &bid, const string &did )
{
    m_TargetGeomID = tid;
    m_BoundaryGeomID = bid;
    m_DirectionGeomID = did;
}

vec3d ProjectionMgrSingleton::GetDirection( int dirtype, const string &dirid )
{
    vec3d dir;

    switch ( dirtype )
    {
        case vsp::X_PROJ:
            dir = vec3d( 1.0, 0.0, 0.0 );
            break;
        case vsp::Y_PROJ:
            dir = vec3d( 0.0, 1.0, 0.0 );
            break;
        case vsp::Z_PROJ:
            dir = vec3d( 0.0, 0.0, 1.0 );
            break;
        case vsp::GEOM_PROJ:
            Vehicle *veh = VehicleMgr.GetVehicle();
            if ( veh )
            {
                Geom* g = veh->FindGeom( dirid );
                if ( g )
                {
                    const VspSurf *s = g->GetSurfPtr(0);
                    if ( s )
                    {
                        dir = vec3d( 0, 0, 0 ) - s->CompNorm01( 0, 0 );
                    }
                }
            }
            break;
    }
    return dir;
}

// Report a missing direction Geom or a direction of zero length, which would project to no area.
bool ProjectionMgrSingleton::CheckDirection( int dirtype, const string &dirid, const vec3d &dir )
{
    MessageData errMsgData;
    errMsgData.m_String = "Error";

    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( dirtype == vsp::GEOM_PROJ && ( !veh || !veh->FindGeom( dirid ) ) )
    {
        errMsgData.m_IntVec.push_back( vsp::VSP_INVALID_GEOM_ID );
        errMsgData.m_StringVec.push_back( "Error:  No projection direction Geom '" + dirid + "'." );
    }
    else if ( dir.mag() <= DBL_EPSILON )
    {
        errMsgData.m_IntVec.push_back( vsp::VSP_INVALID_INPUT_VAL );
        if ( dirtype == vsp::GEOM_PROJ )
        {
            errMsgData.m_StringVec.push_back( "Error:  Projection direction Geom '" + dirid + "' has no normal at u = 0, w = 0 of its first surface." );
        }
        else
        {
            errMsgData.m_StringVec.push_back( "Error:  Projection direction has zero length." );
        }
    }
    else
    {
        return true;
    }

    MessageMgr::getInstance().SendAll( errMsgData );
    return false;
}

void ProjectionMgrSingleton::UpdateDirection()
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    vec3d dir = GetDirection( veh->m_DirectionType(), m_DirectionGeomID );

    switch ( veh->m_DirectionType() )
    {
        case vsp::X_PROJ:
        case vsp::Y_PROJ:
        case vsp::Z_PROJ:
        case vsp::GEOM_PROJ:
            veh->m_XComp = dir.x();
            veh->m_YComp = dir.y();
            veh->m_ZComp = dir.z();
            break;
    }
}

vec3d ProjectionMgrSingleton::GetDirection()
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    vec3d v = vec3d( veh->m_XComp(), veh->m_YComp(), veh->m_ZComp() );
    v.normalize();
    return v;
}

Results* ProjectionMgrSingleton::Project( )
{
    Vehicle *veh = VehicleMgr.GetVehicle();

    int ttype = veh->m_TargetType();
    int tset = m_TargetSetIndex;

    bool thullflag = veh->m_TargetHullFlag();
    bool bhullflag = veh->m_BoundaryHullFlag();
    bool diskSegmentBreakdown = veh->m_DiskSegmentBreakdownFlag();

    if ( ttype == vsp::MODE_TARGET )
    {
        Mode *m = ModeMgr.GetMode( m_ModeID );
        if ( m )
        {
            m->ApplySettings();
            tset = m->m_NormalSet();
        }
    }

    // After the Mode, which can move the direction Geom.
    UpdateDirection();
    vec3d dir = GetDirection();

    if ( !CheckDirection( veh->m_DirectionType(), m_DirectionGeomID, dir ) )
    {
        return nullptr;
    }

    switch ( veh->m_BoundaryType() )
    {
        case vsp::NO_BOUNDARY:
            if ( ttype == vsp::SET_TARGET || ttype == vsp::MODE_TARGET )
            {
                return Project( tset, thullflag, dir);
            }
            else
            {
                return Project( m_TargetGeomID, thullflag, dir);
            }
            break;
        case vsp::SET_BOUNDARY:
            if ( ttype == vsp::SET_TARGET || ttype == vsp::MODE_TARGET )
            {
                return Project( tset, thullflag, m_BoundarySetIndex, bhullflag, dir, diskSegmentBreakdown );
            }
            else
            {
                return Project( m_TargetGeomID, thullflag, m_BoundarySetIndex, bhullflag, dir, diskSegmentBreakdown );
            }
            break;
        case vsp::GEOM_BOUNDARY:
            if ( ttype == vsp::SET_TARGET || ttype == vsp::MODE_TARGET )
            {
                return Project( tset, thullflag, m_BoundaryGeomID, bhullflag, dir, diskSegmentBreakdown );
            }
            else
            {
                return Project( m_TargetGeomID, thullflag, m_BoundaryGeomID, bhullflag, dir, diskSegmentBreakdown );
            }
            break;
    }

    return nullptr;
}

inline double SphericalArea( const vector < vec3d > & azel )
{
    size_t cnt = azel.size();
    if ( cnt < 3 ) return 0.0;
    double a = 0.0;

    for ( size_t i = 0; i < cnt - 1; i++ )
    {
        // Order appears flipped to change direction of integration to fix sign of result.
        const double & az_2 = azel[i].y();
        const double & az_1 = azel[i + 1].y();
        const double & el_2 = azel[i].z();
        const double & el_1 = azel[i + 1].z();

        // Area of the trapezoid between the equator and a segment in az,el spherical coordinates.
        // https://en.wikipedia.org/wiki/Spherical_trigonometry#From_latitude_and_longitude
        const double E_4 = 2.0 * atan( tan( 0.5 * ( az_2 - az_1 ) ) * sin( 0.5 * ( el_2 + el_1 ) ) / cos( 0.5 * ( el_2 - el_1 ) ) );
        a += E_4;
    }
    return a;
}

constexpr double SCALERAD = 1.0e15 / M_PI;

void ProjectionMgrSingleton::PointOcclusionPath( TMesh* &target_tm, const vec3d & cen, TMesh *fov,
                                                 Matrix4d & centranslatemat, Clipper2Lib::Paths64 & solution )
{
    // Mirror X so az 0 looks forward, along -X, and positive azimuth turns toward +Y, as discrete
    // directions do.  A sign change is exact, where a rotation would round.
    centranslatemat.scalex( -1.0 );

    centranslatemat.translatev( -cen );

    target_tm->Transform( centranslatemat );

    target_tm = OctantSplitMesh( target_tm );

    Clipper2Lib::Paths64 targetvec;
    MeshToSphericalPathsVec( target_tm, targetvec );

    delete target_tm;
    target_tm = nullptr;

    // Dump( targetvec, "before.m" );

    if ( fov )
    {
        fov->Transform( centranslatemat );

        fov = OctantSplitMesh( fov );

        Clipper2Lib::Paths64 fovvec;
        MeshToSphericalPathsVec( fov, fovvec );

        delete fov;
        fov = nullptr;

        Clipper2Lib::Paths64 sphdomain;
        SphericalDomainPath( sphdomain );

        Clipper2Lib::Clipper64 clpr;
        clpr.PreserveCollinear( false );
        clpr.AddSubject( sphdomain );
        clpr.AddClip( fovvec );

        Clipper2Lib::Paths64 sol;
        if ( !clpr.Execute( Clipper2Lib::ClipType::Difference, Clipper2Lib::FillRule::NonZero, sol ) )
        {
            printf( "Clipper error\n" );
        }

        targetvec.insert( targetvec.end(), sol.begin(), sol.end() );
    }

    Union( targetvec, solution );
}

string ProjectionMgrSingleton::VisibilityPost( Clipper2Lib::Paths64 &solution,
                                               const Matrix4d &clipper2sphericalmat, Matrix4d &centranslatemat,
                                               const double r, const vec3d &cen,
                                               vector< TMesh* > & result_tmv, bool poly_visible )
{
    // Calculate 'inverse sphere' -- draw polygon around visible region instead of occluded region.
    if ( poly_visible )
    {
        Clipper2Lib::Paths64 sphdomain;
        SphericalDomainPath( sphdomain );

        Clipper2Lib::Clipper64 clpr;
        clpr.PreserveCollinear( false );
        clpr.AddSubject( sphdomain );
        clpr.AddClip( solution );

        Clipper2Lib::Paths64 sol;
        if ( !clpr.Execute( Clipper2Lib::ClipType::Difference, Clipper2Lib::FillRule::NonZero, sol ) )
        {
            printf( "Clipper error\n" );
        }
        solution = sol;
    }

    ClosePaths( solution );

    // Remove small polygons.
    // In some circumstances, near zero-area slivers can be created.  This filters them out.
    // If the slivers remain, Triangle will crash when trying to triangulate the domain.
    Clipper2Lib::Paths64 clean;
    for ( int i = 0; i < solution.size(); i++ )
    {
        // This 'area' is calculated in scaled azimuth/elevation space and then un-scaled.
        // The full domain has an area of 2 pi^2 ~= 19.7 when un-scaled.
        // Typical slivers are observed with an area of 10-16 or smaller.
        double area = Clipper2Lib::Area( solution[i] ) / ( SCALERAD * SCALERAD );
        if ( std::abs( area ) > 1.0e-10 )
        {
            clean.push_back( solution[i] );
        }
    }
    solution = clean;

    // Calculate elevation bounds of visibility domain at zero azimuth
    vector < double > fwdbounds;
    for ( int i = 0; i < solution.size(); i++ )
    {
        for ( int j = 0; j < solution[i].size() - 1; j++ )
        {
            if ( solution[i][j].x == 0 )
            {
                fwdbounds.push_back( solution[i][j].y / SCALERAD * 180.0 / M_PI );
            }
            else if (  solution[i][j+1].x != 0 && sgn( solution[i][j].x ) != sgn( solution[i][j + 1].x ) )
            {
                double f = ( 0.0 - solution[i][j].x ) / ( solution[i][j+1].x - solution[i][j].x );
                double y = solution[i][j].y + f * ( solution[i][j+1].y - solution[i][j].y );
                fwdbounds.push_back( y / SCALERAD * 180.0 / M_PI );
            }
        }
    }

    // Find first forward visibility bound below the horizon.
    double overnose = -90.0;
    for ( int i = 0; i < fwdbounds.size(); i++ )
    {
        if ( fwdbounds[i] < 0.0 )
        {
            overnose = std::max( overnose, fwdbounds[i] );
        }
    }



    vector < vector < vec3d > > solutionPolyVec3d;
    vector < vector < vec3d > > solutionPolyVecSpherical;
    vector < double > oct_area;
    vector < string > oct_label;

   // if ( solution.size() > 0 )
    {
        // Calculate per-octant area fractions.
        for ( int ioct = 0; ioct < 8; ioct++ )
        {
            Clipper2Lib::Paths64 sphdomain;
            string label;
            OctantDomainPath( ioct, sphdomain, label );

            Clipper2Lib::Clipper64 clpr;
            clpr.PreserveCollinear( false );
            clpr.AddSubject( sphdomain );
            clpr.AddClip( solution );

            Clipper2Lib::Paths64 sol;
            if ( !clpr.Execute( Clipper2Lib::ClipType::Intersection, Clipper2Lib::FillRule::NonZero, sol ) )
            {
                printf( "Clipper error\n" );
            }
            ClosePaths( sol );

            vector < vector < vec3d > > solPolyVec3d;

            PathsToPolyVec( sol, solPolyVec3d, 1, 2 ); // put az, el results in 1, 2 components of vec3d
            TransformPolyVec( solPolyVec3d, clipper2sphericalmat );

            double asum = 0;
            for ( int i = 0; i < solPolyVec3d.size(); i++ )
            {
                double area = SphericalArea( solPolyVec3d[i] );
                asum += area;
            }

            oct_area.push_back( 2.0 * asum / M_PI ); // Area fraction.
            oct_label.push_back( label );
        }

        vector < bool > isHole;
        MarkHoles( solution, isHole );

        PathsToPolyVec( solution, solutionPolyVec3d, 1, 2 ); // put az, el results in 1, 2 components of vec3d

        RefinePolyVec( solutionPolyVec3d );

        TransformPolyVec( solutionPolyVec3d, clipper2sphericalmat );

        // Put y,z coordinates into 2d vec
        vector < vector < vec2d > > solutionPolyVec2d;
        Poly3dToPoly2d( solutionPolyVec3d, solutionPolyVec2d );

        // Copy spherical polyvec
        solutionPolyVecSpherical = solutionPolyVec3d;

        Matrix4d spherical2degmat;
        spherical2degmat.scaley( 180.0 / M_PI );
        spherical2degmat.scalez( 180.0 / M_PI );

        TransformPolyVec( solutionPolyVecSpherical, spherical2degmat );

        // Dump( solutionPolyVecSpherical, "tri.m" );

        result_tmv = Triangulate( solutionPolyVec2d, solutionPolyVec3d, isHole, true, r );

        MeshToCartesian( result_tmv );

        PolyVecToCartesian( solutionPolyVec3d );

        centranslatemat.affineInverse();
        TransformMeshVec( result_tmv, centranslatemat );

        // The mirror turns each triangle over; turn it back.
        for ( int i = 0; i < ( int ) result_tmv.size(); i++ )
        {
            for ( int j = 0; j < ( int ) result_tmv[ i ]->m_TVec.size(); j++ )
            {
                TTri *t = result_tmv[ i ]->m_TVec[ j ];
                std::swap( t->m_N0, t->m_N1 );
            }
        }

        TransformPolyVec( solutionPolyVec3d, centranslatemat );
    }

    int npt = 0;
    for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
    {
        npt += 2 * solutionPolyVec3d[i].size();
    }

    vector < vec3d > pts;
    pts.reserve( npt );
    for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
    {
        for ( int j = 0; j < solutionPolyVec3d[i].size() - 1; j++ )
        {
            pts.push_back( solutionPolyVec3d[i][j] );
            pts.push_back( solutionPolyVec3d[i][j + 1] );
        }
    }

    //==== Create Results ====//
    Results* res = ResultsMgr.CreateResults( "Point_Visibility", "Visibility from a point." );
    if ( res )
    {
        res->Add( new NameValData( "Center", cen, "Visibility center point." ) );
        res->Add( new NameValData( "Pts", pts, "Visibility domain boundary in cartesian coordinates." ) );
        res->Add( new NameValData( "Poly_Visible", poly_visible, "Flag for domain boundary to contain visible region (true) instead of occluded region (false)." ) );

        res->Add( new NameValData( "Octant_Area_Frac", oct_area, "Fraction of solid angle enclosed in domain boundary in each octant." ) );
        res->Add( new NameValData( "Octant_Labels", oct_label, "Labels for octants (Up/Down, Fore/Aft, Left/Right)." ) );

        res->Add( new NameValData( "Fwd_Bounds", fwdbounds, "Forward elevation bounds of visibility domain (degrees)." ) );
        res->Add( new NameValData( "Over_Nose", overnose, "Elevation of first forward visibility domain boundary down from the horizon (degrees)." ) );

        res->Add( new NameValData( "Result", overnose, "Point visibility result" ) );

        for ( int i = 0; i < solutionPolyVecSpherical.size(); i++ )
        {
            res->Add( new NameValData( "Vis_Boundary", solutionPolyVecSpherical[i], "Visibility domain boundary in spherical coordinates (r, az, el)." ) );
        }
    }

    return res->GetID();
}

string ProjectionMgrSingleton::PointVisibility( vector < TMesh* > &targetTMeshVec, const vector < vec3d > & cen_vec,
                                                vector < TMesh* > &fov_vec, vector < TMesh* > & result_tmv,
                                                bool poly_visible, const vector < string > & cutout_vec )
{
    bool intSubsFlag = !cutout_vec.empty();
    MeshTagTable table;
    CSGMesh( targetTMeshVec, table, intSubsFlag, cutout_vec );

    for ( int i = 0; i < ( int )targetTMeshVec.size(); i++ )
    {
        targetTMeshVec[i]->SetIgnoreSubSurface();
    }
    FlattenTMeshVec( targetTMeshVec );

    TMesh *target_tm = MergeTMeshVec( targetTMeshVec );

    BndBox bb;
    target_tm->UpdateBBox( bb );
    for ( int i = 0; i < cen_vec.size(); i++ )
    {
        bb.Update( cen_vec[ i ] ); // Make sure cen is in BBox
    }
    const double r = std::max( 1.0, bb.DiagDist() );

    Matrix4d clipper2sphericalmat;
    clipper2sphericalmat.translatef( r, 0, 0 );
    clipper2sphericalmat.scaley( 1.0 / SCALERAD );
    clipper2sphericalmat.scalez( 1.0 / SCALERAD );

    vec3d master_cen;
    if ( cen_vec.size() == 1 )
    {
        master_cen = cen_vec[ 0 ];
    }
    else
    {
        master_cen = bb.GetCenter();
    }

    Matrix4d mastercentranslatemat;
    mastercentranslatemat.scalex( -1.0 ); // As in PointOcclusionPath.
    mastercentranslatemat.translatev( -master_cen );

    vector < Clipper2Lib::Paths64 > pthsvec( cen_vec.size() );
    for ( int i = 0; i < cen_vec.size(); i++ )
    {
        TMesh *tm = new TMesh();
        tm->CopyFlatten( target_tm );

        // A field of view takes the target's model length.
        if ( fov_vec[ i ] )
        {
            fov_vec[ i ]->m_ModelLen = target_tm->m_ModelLen;
        }

        Matrix4d centranslatemat;
        PointOcclusionPath( tm, cen_vec[ i ], fov_vec[ i ], centranslatemat, pthsvec[ i ] );
    }
    delete target_tm;

    Clipper2Lib::Paths64 solution;
    Intersect( pthsvec, solution );

    return VisibilityPost( solution, clipper2sphericalmat, mastercentranslatemat, r, master_cen, result_tmv, poly_visible );
}

Results* ProjectionMgrSingleton::Project( int tset, bool thullflag, const vec3d & dir )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    vector < TMesh* > targetTMeshVec = veh->CreateTMeshVec( tset );

    if ( thullflag )
    {
        TMesh *tm = MakeConvexHull( targetTMeshVec );
        DeleteTMeshVec( targetTMeshVec );
        targetTMeshVec.push_back( tm );
    }

    Results* res = Project( targetTMeshVec, dir );
    DeleteTMeshVec( targetTMeshVec );
    return res;
}

Results* ProjectionMgrSingleton::Project( int tset, bool thullflag, int bset, bool bhullflag, const vec3d & dir, bool diskSegmentBreakdown )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    vector < TMesh* > targetTMeshVec = veh->CreateTMeshVec( tset );
    vector < TMesh* > boundaryTMeshVec = veh->CreateTMeshVec( bset );

    if ( thullflag )
    {
        TMesh *tm = MakeConvexHull( targetTMeshVec );
        DeleteTMeshVec( targetTMeshVec );
        targetTMeshVec.push_back( tm );
    }

    if ( bhullflag )
    {
        TMesh *tm = MakeConvexHull( boundaryTMeshVec );
        DeleteTMeshVec( boundaryTMeshVec );
        boundaryTMeshVec.push_back( tm );
    }

    Results* res = Project( targetTMeshVec, boundaryTMeshVec, dir, diskSegmentBreakdown );

    DeleteTMeshVec( targetTMeshVec );
    DeleteTMeshVec( boundaryTMeshVec );
    return res;
}

Results* ProjectionMgrSingleton::Project( int tset, bool thullflag, const string &bgeom, bool bhullflag, const vec3d & dir, bool diskSegmentBreakdown )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    vector < TMesh* > targetTMeshVec = veh->CreateTMeshVec( tset );
    vector < TMesh* > boundaryTMeshVec = veh->CreateTMeshVec( bgeom );

    if ( thullflag )
    {
        TMesh *tm = MakeConvexHull( targetTMeshVec );
        DeleteTMeshVec( targetTMeshVec );
        targetTMeshVec.push_back( tm );
    }

    if ( bhullflag )
    {
        TMesh *tm = MakeConvexHull( boundaryTMeshVec );
        DeleteTMeshVec( boundaryTMeshVec );
        boundaryTMeshVec.push_back( tm );
    }

    Results* res = Project( targetTMeshVec, boundaryTMeshVec, dir, diskSegmentBreakdown );

    DeleteTMeshVec( targetTMeshVec );
    DeleteTMeshVec( boundaryTMeshVec );
    return res;
}

Results* ProjectionMgrSingleton::Project( const string &tgeom, bool thullflag, const vec3d & dir )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    vector < TMesh* > targetTMeshVec = veh->CreateTMeshVec( tgeom );

    if ( thullflag )
    {
        TMesh *tm = MakeConvexHull( targetTMeshVec );
        DeleteTMeshVec( targetTMeshVec );
        targetTMeshVec.push_back( tm );
    }

    Results* res = Project( targetTMeshVec, dir );
    DeleteTMeshVec( targetTMeshVec );
    return res;
}

Results* ProjectionMgrSingleton::Project( const string &tgeom, bool thullflag, int bset, bool bhullflag, const vec3d & dir, bool diskSegmentBreakdown )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    vector < TMesh* > targetTMeshVec = veh->CreateTMeshVec( tgeom );
    vector < TMesh* > boundaryTMeshVec = veh->CreateTMeshVec( bset );

    if ( thullflag )
    {
        TMesh *tm = MakeConvexHull( targetTMeshVec );
        DeleteTMeshVec( targetTMeshVec );
        targetTMeshVec.push_back( tm );
    }

    if ( bhullflag )
    {
        TMesh *tm = MakeConvexHull( boundaryTMeshVec );
        DeleteTMeshVec( boundaryTMeshVec );
        boundaryTMeshVec.push_back( tm );
    }

    Results* res = Project( targetTMeshVec, boundaryTMeshVec, dir, diskSegmentBreakdown );

    DeleteTMeshVec( targetTMeshVec );
    DeleteTMeshVec( boundaryTMeshVec );
    return res;
}

Results* ProjectionMgrSingleton::Project( const string &tgeom, bool thullflag, const string &bgeom, bool bhullflag, const vec3d & dir, bool diskSegmentBreakdown )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    vector < TMesh* > targetTMeshVec = veh->CreateTMeshVec( tgeom );
    vector < TMesh* > boundaryTMeshVec = veh->CreateTMeshVec( bgeom );

    if ( thullflag )
    {
        TMesh *tm = MakeConvexHull( targetTMeshVec );
        DeleteTMeshVec( targetTMeshVec );
        targetTMeshVec.push_back( tm );
    }

    if ( bhullflag )
    {
        TMesh *tm = MakeConvexHull( boundaryTMeshVec );
        DeleteTMeshVec( boundaryTMeshVec );
        boundaryTMeshVec.push_back( tm );
    }

    Results* res = Project( targetTMeshVec, boundaryTMeshVec, dir, diskSegmentBreakdown );
    DeleteTMeshVec( targetTMeshVec );
    DeleteTMeshVec( boundaryTMeshVec );
    return res;
}

Results* ProjectionMgrSingleton::Project( vector < TMesh* > &targetTMeshVec, const vec3d & dir )
{
    //==== Create Results ====//
    Results* res = ResultsMgr.CreateResults( "Projection", "Projected area results." );

    vector < TMesh* > solutionTMeshVec;
    vector < vector < vec3d > > solutionPolyVec3d;
    bool success = Project( targetTMeshVec, dir, res, solutionTMeshVec, solutionPolyVec3d );

    if ( success )
    {
        string id = MakeMeshGeom( solutionTMeshVec, solutionPolyVec3d );

        res->Add( new NameValData( "Mesh_GeomID", id, "GeomID of MeshGeom of the projected area." ) );

        // Clear pointers, they have been transferred to the MeshGeom.
        // Do not delete TMeshs.
        solutionTMeshVec.clear();
    }
    else
    {
        res->Add( new NameValData( "Mesh_GeomID", string( "" ), "Empty GeomID.  Projection had no solution." ) );
    }

    return res;
}

bool ProjectionMgrSingleton::Project( vector < TMesh* > &targetTMeshVec, const vec3d & dir, Results* res, vector < TMesh* > &solutionTMeshVec, vector < vector < vec3d > > &solutionPolyVec3d )
{
    Matrix4d mat;
    mat.rotatealongX( dir );

    TransformMeshVec( targetTMeshVec, mat );

    m_BBox.Reset();
    UpdateBBox( targetTMeshVec );

    Matrix4d toclipper, fromclipper;
    double scale = BuildToFromClipper( toclipper, fromclipper );

    TransformMeshVec( targetTMeshVec, toclipper );

    vector < Clipper2Lib::Paths64 > targetvec;
    vector < string > targetids;
    MeshToPathsVec( targetTMeshVec, targetvec, targetids );

    vector < Clipper2Lib::Paths64 > utargetvec;

    Union( targetvec, utargetvec, targetids );

    Vehicle* veh = VehicleMgr.GetVehicle();

    vector < string > namevec( targetids.size() );
    for ( int i = 0; i < targetids.size(); i++ )
    {
        Geom *g = veh->FindGeom( targetids[i] );
        if ( g )
        {
            namevec[i] = g->GetName();
        }
    }

    res->Add( new NameValData( "Comp_Names", namevec, "Names of target Geoms." ) );
    res->Add( new NameValData( "Comp_IDs", targetids, "GeomID's of target Geoms." ) );
    res->Add( new NameValData( "Direction", dir, "Projection direction vector." ) );

    AreaReport( res, "Comp_Areas", "Component projected areas.", utargetvec, scale );

    Clipper2Lib::Paths64 solution;
    Union( utargetvec, solution );
    RemoveSpikes( solution );

    vector < bool > isHole;
    AreaReport( res, "Area", "Projected area.", solution, scale, isHole, true );

    if ( solution.size() > 0 )
    {
        ClosePaths( solution );

        PathsToPolyVec( solution, solutionPolyVec3d );

        TransformPolyVec( solutionPolyVec3d, fromclipper );

        for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
        {
            res->Add( new NameValData( "Planar_Path", solutionPolyVec3d[i], "Path outline of projection in two-dimensional projected plane." ) );
        }

        vector < vector < vec2d > > solutionPolyVec2d;
        Poly3dToPoly2d( solutionPolyVec3d, solutionPolyVec2d );

        solutionTMeshVec = Triangulate( solutionPolyVec2d, solutionPolyVec3d, isHole );

        mat.affineInverse();
        TransformPolyVec( solutionPolyVec3d, mat );

        for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
        {
            res->Add( new NameValData( "Path", solutionPolyVec3d[i], "Path outline of projection in three-dimensional space." ) );
        }

        TransformMeshVec( solutionTMeshVec, mat );

        return true;
    }
    return false;
}

Results* ProjectionMgrSingleton::Project( vector < TMesh* > &targetTMeshVec, vector < TMesh* > &boundaryTMeshVec, const vec3d & dir, bool diskSegmentBreakdown )
{
    //==== Create Results ====//
    Results* res = ResultsMgr.CreateResults( "Projection", "Projected area with bounding mesh results." );

    vector < TMesh* > solutionTMeshVec;
    vector < vector < vec3d > > solutionPolyVec3d;
    bool success = Project( targetTMeshVec, boundaryTMeshVec, dir, diskSegmentBreakdown, res, solutionTMeshVec, solutionPolyVec3d );

    if ( success )
    {
        string id =  MakeMeshGeom( solutionTMeshVec, solutionPolyVec3d );

        res->Add( new NameValData( "Mesh_GeomID", id, "GeomID of MeshGeom of the projected area." ) );

        // Clear pointers, they have been transferred to the MeshGeom.
        // Do not delete TMeshs.
        solutionTMeshVec.clear();
    }
    else
    {
        res->Add( new NameValData( "Mesh_GeomID", string( "" ), "Empty GeomID.  Projection had no solution." ) );
    }

    return res;
}

bool ProjectionMgrSingleton::Project( vector < TMesh* > &targetTMeshVec, vector < TMesh* > &boundaryTMeshVec, const vec3d & dir, bool diskSegmentBreakdown,
                                      Results* res, vector < TMesh* > &solutionTMeshVec, vector < vector < vec3d > > &solutionPolyVec3d )
{
    SetModelLenToBox( targetTMeshVec, boundaryTMeshVec );

    Matrix4d mat;
    mat.rotatealongX( dir );
    Matrix4d matinv = mat;
    matinv.affineInverse();

    TransformMeshVec( targetTMeshVec, mat );
    TransformMeshVec( boundaryTMeshVec, mat );

    m_BBox.Reset();
    UpdateBBox( targetTMeshVec );
    UpdateBBox( boundaryTMeshVec );

    Matrix4d toclipper, fromclipper;
    double scale = BuildToFromClipper( toclipper, fromclipper );

    TransformMeshVec( targetTMeshVec, toclipper );
    TransformMeshVec( boundaryTMeshVec, toclipper );

    vector < Clipper2Lib::Paths64 > targetvec;
    vector < string > targetids;
    MeshToPathsVec( targetTMeshVec, targetvec, targetids );

    vector < Clipper2Lib::Paths64 > utargetvec;

    Union( targetvec, utargetvec, targetids );

    Vehicle* veh = VehicleMgr.GetVehicle();

    vector < string > namevec( targetids.size() );
    for ( int i = 0; i < targetids.size(); i++ )
    {
        Geom *g = veh->FindGeom( targetids[i] );
        if ( g )
        {
            namevec[i] = g->GetName();
        }
    }

    res->Add( new NameValData( "Comp_Names", namevec, "Names of target Geoms." ) );
    res->Add( new NameValData( "Comp_IDs", targetids, "GeomID's of target Geoms." ) );
    res->Add( new NameValData( "Direction", dir, "Projection direction vector." ) );

    AreaReport( res, "Comp_Areas", "Component projected areas.", utargetvec, scale );

    if ( diskSegmentBreakdown )
    {
        // Normal BuildToFromClipper makes the fromclipper transformation translate the 2D plane to the max boundary of the
        // bounding box.  This locates the projected plane at a good location for visualization.  We run this twice to also
        // generate a transformation that will restore something to its original location.
        Matrix4d toclipper_dummy, fromclipper_notrans;
        BuildToFromClipper( toclipper_dummy, fromclipper_notrans, false );

        Clipper2Lib::Paths64 utarget;
        Union( utargetvec, utarget );

        for ( int i = 0; i < boundaryTMeshVec.size(); i++ )
        {
            TMesh *btm = boundaryTMeshVec[i];

            if ( btm->m_SurfType == vsp::DISK_SURF )
            {
                PGMulti pg_multi;
                PGMesh* pgm = pg_multi.AddMesh();

                pgm->BuildFromTMesh( btm, MeshTagTable() );

                // The model length in clipper units.
                pgm->MergeCoincidentNodes( btm->m_ModelLen * scale );

                pgm->PolygonizeMesh();

                vector < Clipper2Lib::Paths64 > boundaryvec;
                vector < double > uminvec, umaxvec, wminvec, wmaxvec;
                vector < vec3d > cenvec;
                PGMeshToPathsVec( pgm, boundaryvec, uminvec, umaxvec, wminvec, wmaxvec, cenvec );

                // Transform segment centers back to world coordinates.
                TransformPolyVec( cenvec, fromclipper_notrans ); // Note fromclipper_notrans here.
                TransformPolyVec( cenvec, matinv );

                vector < Clipper2Lib::Paths64 > solvec;
                Intersect( boundaryvec, utarget, solvec );

                NameValData* area_ptr = AreaReport( res, "Seg_Areas", "Disk segment areas.", solvec, scale );

                vector < double > areavec;
                if ( area_ptr )
                {
                    areavec = area_ptr->GetDoubleData();
                }

                res->Add( new NameValData( "Seg_Umin", uminvec, "Segment U min." ) );
                res->Add( new NameValData( "Seg_Umax", umaxvec, "Segment U max." ) );
                res->Add( new NameValData( "Seg_Wmin", wminvec, "Segment W min." ) );
                res->Add( new NameValData( "Seg_Wmax", wmaxvec, "Segment W max." ) );
                res->Add( new NameValData( "Seg_Center", cenvec, "Segment Center." ) );

                int nseg = wminvec.size();
                vector < double > thetamin( nseg ), thetamax( nseg );
                for ( int j = 0; j < nseg; j++ )
                {
                    thetamin[j] = 360.0 * wminvec[j] / 4.0;
                    thetamax[j] = 360.0 * wmaxvec[j] / 4.0;

                    if ( thetamin[j] == 0 && thetamax[j] > 180.0 )
                    {
                        thetamin[j] = thetamax[j];
                        thetamax[j] = 360.0;
                    }
                }

                res->Add( new NameValData( "Seg_rmin/R", uminvec, "Segment r/R min." ) );
                res->Add( new NameValData( "Seg_rmax/R", umaxvec, "Segment r/R max." ) );
                res->Add( new NameValData( "Seg_thetamin", thetamin, "Segment theta min." ) );
                res->Add( new NameValData( "Seg_thetamax", thetamax, "Segment theta max." ) );

                // Reduce to unique values.
                vector < double > umins = uminvec;
                vector < double > umaxs = umaxvec;
                vector < double > wmins = wminvec;
                vector < double > wmaxs = wmaxvec;

                std::sort( umins.begin(), umins.end() );
                umins.erase( std::unique( umins.begin(), umins.end() ), umins.end() );

                std::sort( umaxs.begin(), umaxs.end() );
                umaxs.erase( std::unique( umaxs.begin(), umaxs.end() ), umaxs.end() );

                std::sort( wmins.begin(), wmins.end() );
                wmins.erase( std::unique( wmins.begin(), wmins.end() ), wmins.end() );

                std::sort( wmaxs.begin(), wmaxs.end() );
                wmaxs.erase( std::unique( wmaxs.begin(), wmaxs.end() ), wmaxs.end() );

                res->Add( new NameValData( "Ann_Umin", umins, "Annulus U min." ) );
                res->Add( new NameValData( "Ann_Umax", umaxs, "Annulus U max." ) );
                res->Add( new NameValData( "Sect_Wmin", wmins, "Sector W min." ) );
                res->Add( new NameValData( "Sect_Wmax", wmaxs, "Sector W max." ) );

                int nsector = wmaxs.size();
                vector < double > thetamins( nsector ), thetamaxs( nsector );
                for ( int j = 0; j < nsector; j++ )
                {
                    thetamins[j] = 360.0 * wmins[j] / 4.0;
                    thetamaxs[j] = 360.0 * wmaxs[j] / 4.0;

                    if ( thetamins[j] == 0 && thetamaxs[j] > 180.0 )
                    {
                        thetamins[j] = thetamaxs[j];
                        thetamaxs[j] = 360.0;
                    }
                }

                res->Add( new NameValData( "Ann_rmin/R", umins, "Annulus r/R min." ) );
                res->Add( new NameValData( "Ann_rmax/R", umaxs, "Annulus r/R max." ) );
                res->Add( new NameValData( "Sect_thetamin", thetamins, "Sector theta min." ) );
                res->Add( new NameValData( "Sect_thetamax", thetamaxs, "Sector theta max." ) );

                if ( areavec.size() == uminvec.size() )
                {
                    int nann = umaxs.size();
                    vector < double > ann_area( nann, 0.0 );
                    vector < double > sect_area( nsector, 0.0 );

                    for ( int j = 0; j < nseg; j++ )
                    {
                        int iann = vector_find_val( umaxs, umaxvec[j] );
                        ann_area[ iann ] += areavec[ j ];

                        int isect = vector_find_val( wmaxs, wmaxvec[ j ] );
                        sect_area[ isect ] += areavec[ j ];
                    }

                    res->Add( new NameValData( "Ann_Areas", ann_area, "Annulus areas." ) );
                    res->Add( new NameValData( "Sect_Areas", sect_area, "Sector areas." ) );
                }
            }
        }
    }

    Clipper2Lib::Paths64 boundary;
    MeshToPaths( boundaryTMeshVec, boundary );


    Clipper2Lib::Paths64 bunion;

    Union( boundary, bunion );

    vector < bool > isHole;
    AreaReport( res, "Boundary_Area", "Boundary projected area.", bunion, scale, isHole );

    vector < Clipper2Lib::Paths64 > solvec;
    Intersect( utargetvec, bunion, solvec );

    AreaReport( res, "Comp_Bounded_Areas", "Bounded component projected areas.", solvec, scale );

    Clipper2Lib::Paths64 solution;

    Union( solvec, solution );
    RemoveSpikes( solution );

    AreaReport( res, "Area", "Bounded projected area.", solution, scale, isHole, true );

    if ( solution.size() > 0 )
    {
        ClosePaths( solution );

        PathsToPolyVec( solution, solutionPolyVec3d );

        TransformPolyVec( solutionPolyVec3d, fromclipper );

        for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
        {
            res->Add( new NameValData( "Planar_Path", solutionPolyVec3d[i], "Path outline of projection in two-dimensional projected plane." ) );
        }

        vector < vector < vec2d > > solutionPolyVec2d;
        Poly3dToPoly2d( solutionPolyVec3d, solutionPolyVec2d );

        solutionTMeshVec = Triangulate( solutionPolyVec2d, solutionPolyVec3d, isHole );

        TransformPolyVec( solutionPolyVec3d, matinv );

        for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
        {
            res->Add( new NameValData( "Path", solutionPolyVec3d[i], "Path outline of projection in three-dimensional space." ) );
        }

        TransformMeshVec( solutionTMeshVec, matinv );

        return true;
    }
    return false;
}

bool TMeshCompare( TMesh* a, TMesh* b )
{
    return ( a->m_OriginGeomID < b->m_OriginGeomID );
}

void ProjectionMgrSingleton::ExportProjectLines( vector < TMesh* > targetTMeshVec )
{
    Vehicle *veh = VehicleMgr.GetVehicle();

    if ( veh )
    {
        // Sort targetTMeshVec ids to match with targetids, which is alphabetized in Union();
        std::sort( targetTMeshVec.begin(), targetTMeshVec.end(), TMeshCompare );

        m_BBox.Reset();
        UpdateBBox( targetTMeshVec );

        Matrix4d toclipper, fromclipper;
        double scale = BuildToFromClipper( toclipper, fromclipper, false ); // Do not translate to bounding box max

        TransformMeshVec( targetTMeshVec, toclipper );

        // Project in X, Y, and Z directions:
        vector < vec2d > proj_dir_vec;
        proj_dir_vec.resize( 3 );
        proj_dir_vec[vsp::X_DIR] = vec2d( 1, 2 );
        proj_dir_vec[vsp::Y_DIR] = vec2d( 0, 2 );
        proj_dir_vec[vsp::Z_DIR] = vec2d( 0, 1 );

        for ( int k = 0; k < proj_dir_vec.size(); k++ )
        {
            vector < Clipper2Lib::Paths64 > targetvec;
            vector < string > targetids;

            MeshToPathsVec( targetTMeshVec, targetvec, targetids, proj_dir_vec[k].x(), proj_dir_vec[k].y() );

            vector < Clipper2Lib::Paths64 > utargetvec;

            Union( targetvec, utargetvec, targetids );

            // Geom Projection Lines:
            for ( unsigned int i = 0; i < utargetvec.size(); i++ )
            {
                vector < vector < vec3d > > TargetPolyVec3d;

                ClosePaths( utargetvec[i] );

                PathsToPolyVec( utargetvec[i], TargetPolyVec3d, proj_dir_vec[k].x(), proj_dir_vec[k].y() );

                TransformPolyVec( TargetPolyVec3d, fromclipper );

                Geom* curr_geom = veh->FindGeom( targetids[i] );

                if ( curr_geom )
                {
                    // Send geom projection lines 
                    curr_geom->SetGeomProjectVec3d( TargetPolyVec3d, k );
                }
            }

            Clipper2Lib::Paths64 solution;
            Union( utargetvec, solution );

            // Total projection Lines:
            if ( solution.size() > 0 )
            {
                vector < vector < vec3d > > SolutionPolyVec3d;

                ClosePaths( solution );

                PathsToPolyVec( solution, SolutionPolyVec3d, proj_dir_vec[k].x(), proj_dir_vec[k].y() );

                TransformPolyVec( SolutionPolyVec3d, fromclipper );

                // Send total projection lines 
                veh->SetVehProjectVec3d( SolutionPolyVec3d, k );
            }
        }
    }
}

void ProjectionMgrSingleton::MeshToCartesian( vector < TMesh* > & tmv )
{
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        for ( int j = 0 ; j < ( int )tmv[i]->m_NVec.size() ; j++ )
        {
            tmv[i]->m_NVec[j]->m_Pnt = ToCartesian( tmv[i]->m_NVec[j]->m_Pnt );
        }
    }
}

void ProjectionMgrSingleton::PolyVecToCartesian( vector < vector < vec3d > > & polyvec )
{
    for ( int i = 0 ; i < ( int )polyvec.size() ; i++ )
    {
        for ( int j = 0 ; j < ( int )polyvec[i].size() ; j++ )
        {
            polyvec[i][j] = ToCartesian( polyvec[i][j] );
        }
    }
}

void ProjectionMgrSingleton::TransformPolyVec( vector < vec3d > & polyvec, const Matrix4d & mat )
{
    for ( int i = 0 ; i < ( int )polyvec.size() ; i++ )
    {
        polyvec[i] = mat.xform( polyvec[i] );
    }
}

void ProjectionMgrSingleton::TransformPolyVec( vector < vector < vec3d > > & polyvec, const Matrix4d & mat )
{
    for ( int i = 0 ; i < ( int )polyvec.size() ; i++ )
    {
        for ( int j = 0 ; j < ( int )polyvec[i].size() ; j++ )
        {
            polyvec[i][j] = mat.xform( polyvec[i][j] );
        }
    }
}

void ProjectionMgrSingleton::UpdateBBox( vector < TMesh* > & tmv )
{
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        for ( int j = 0 ; j < ( int )tmv[i]->m_TVec.size() ; j++ )
        {
            for ( int k = 0; k < 3; k++ )
            {
                m_BBox.Update( tmv[i]->m_TVec[j]->GetTriNode( k )->m_Pnt );
            }
        }
    }
}

void ProjectionMgrSingleton::MeshToPaths( const vector < TMesh* > & tmv, Clipper2Lib::Paths64 & pths )
{
    unsigned int ntri = 0;
    for ( unsigned int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        ntri += tmv[i]->m_TVec.size();
    }
    pths.resize( ntri );

    unsigned int itri = 0;
    for ( unsigned int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        for ( int j = 0 ; j < ( int )tmv[i]->m_TVec.size() ; j++ )
        {
            pths[itri].resize(3);

            for ( int k = 0; k < 3; k++ )
            {
                vec3d p = tmv[i]->m_TVec[j]->GetTriNode( k )->m_Pnt;
                pths[itri][k] = Clipper2Lib::Point64( (int64_t) p.y(), (int64_t) p.z() );
            }

            if ( !Clipper2Lib::IsPositive( pths[itri] ) )
            {
                std::reverse( pths[itri].begin(), pths[itri].end() );
            }

            itri++;
        }
    }
}

void ProjectionMgrSingleton::PGMeshToPathsVec( PGMesh *pgm, vector < Clipper2Lib::Paths64 > & pths,
                                               vector < double > & uminvec, vector < double > & umaxvec,
                                               vector < double > & wminvec, vector < double > & wmaxvec,
                                               vector < vec3d > & cenvec )
{
    const int nface = pgm->m_FaceList.size();
    pths.resize( nface );

    uminvec.resize( nface );
    umaxvec.resize( nface );
    wminvec.resize( nface );
    wmaxvec.resize( nface );
    cenvec.resize( nface );

    unsigned int iface = 0;
    PGFaceList::iterator f;
    for ( f = pgm->m_FaceList.begin() ; f != pgm->m_FaceList.end(); ++f )
    {
        cenvec[iface] = ( *f )->ComputeCenter();

        vector < PGNode* > nodVec;
        ( *f )->GetNodes( nodVec );
        int tag = ( *f )->m_Tag;

        if ( nodVec.size() > 0 )
        {
            // index to size-1 because first/last point is repeated.
            int npt = nodVec.size() - 1;

            pths[iface].resize( 1 );
            pths[iface][0].resize( npt );

            double umin = 100, umax = 0;
            double wmin = 100, wmax = 0;
            for ( int k = 0; k < npt; k++ )
            {
                vec3d p = nodVec[k]->m_Pt->m_Pnt;

                vec2d uw;
                nodVec[k]->GetUW( tag, uw );

                umin = std::min( umin, uw.x() );
                umax = std::max( umax, uw.x() );
                wmin = std::min( wmin, uw.y() );
                wmax = std::max( wmax, uw.y() );


                pths[iface][0][k] = Clipper2Lib::Point64( (int64_t) p.y(), (int64_t) p.z() );
            }
            uminvec[iface] = umin;
            umaxvec[iface] = umax;
            wminvec[iface] = wmin;
            wmaxvec[iface] = wmax;

            if ( !Clipper2Lib::IsPositive( pths[iface][0] ) )
            {
                std::reverse( pths[iface][0].begin(), pths[iface][0].end() );
            }

            iface++;
        }
    }
}

void ProjectionMgrSingleton::MeshToPathsVec( const vector < TMesh* > & tmv, vector < Clipper2Lib::Paths64 > & pthvec, vector < string > & ids, int keepdir1, int keepdir2 )
{
    pthvec.resize( tmv.size() );
    ids.resize( tmv.size() );

    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        pthvec[i].resize( tmv[i]->m_TVec.size() );
        ids[i] = tmv[i]->m_OriginGeomID;

        for ( int j = 0 ; j < ( int )tmv[i]->m_TVec.size() ; j++ )
        {
            pthvec[i][j].resize( 3 );

            for ( int k = 0; k < 3; k++ )
            {
                vec3d p = tmv[i]->m_TVec[j]->GetTriNode( k )->m_Pnt;
                pthvec[i][j][k] = Clipper2Lib::Point64( (int64_t) p.v[keepdir1], (int64_t) p.v[keepdir2] );
            }

            if ( !Clipper2Lib::IsPositive( pthvec[i][j] ) )
            {
                std::reverse( pthvec[i][j].begin(), pthvec[i][j].end() );
            }
        }
    }
}

// Append the points, a and b not included, that bring the chords of an edge's image in az, el within devtol
// radians of the image itself.  Near a pole az, el is stretched, so an edge that spans a degree of arc can sweep
// many degrees of azimuth and bow far from its chord.
static void RefineEdgeImage( const vec3d & a, const vec3d & sa, const vec3d & b, const vec3d & sb, const vec3d & pcen,
                             int depth, vector < vec3d > & sphlist, vector < bool > & atpole )
{
    constexpr double devtol = 1.0e-4;

    if ( depth <= 0 )
    {
        return;
    }

    const vec3d m = 0.5 * ( a + b );
    const vec3d sm = ToSpherical2( m, pcen );
    const double dev = std::max( std::abs( sm.y() - 0.5 * ( sa.y() + sb.y() ) ),
                                 std::abs( sm.z() - 0.5 * ( sa.z() + sb.z() ) ) );

    if ( dev > devtol )
    {
        RefineEdgeImage( a, sa, m, sm, pcen, depth - 1, sphlist, atpole );
        sphlist.push_back( sm );
        atpole.push_back( false );
        RefineEdgeImage( m, sm, b, sb, pcen, depth - 1, sphlist, atpole );
    }
}

void ProjectionMgrSingleton::MeshToSphericalPathsVec( TMesh* tm, Clipper2Lib::Paths64 & pth )
{
    pth.resize( tm->m_TVec.size() );

    constexpr double thtol = 1.0 * M_PI / 180.0; // degrees of arc per edge.
    constexpr int maxdepth = 12;

    double tol = 1e-6;

    for ( int j = 0 ; j < ( int )tm->m_TVec.size() ; j++ )
    {
        TTri *t = tm->m_TVec[j];

        // Get triangle center to determine octant for transformation.
        vec3d pcen = t->ComputeCenter();

        vector < vec3d > sphlist; // Points along the edges, in r, az, el.
        vector < bool > atpole; // Point is a vertex on the Z axis, where azimuth has no value.

        int npole = 0;
        for ( int k = 0; k < 3; k++ )
        {
            vec3d s = t->GetTriNode( k )->m_Pnt;
            vec3d e = t->GetTriNode( k + 1 )->m_Pnt;

            // Walk each edge from the same end, whichever triangle it is in, so the two triangles that share it
            // compute the same points and make the same choices to refine.  Walked the other way, the points
            // differ by ulps, and near devtol one triangle can refine where the other does not, leaving a gap.
            const bool fwd = s.x() != e.x() ? s.x() < e.x() : ( s.y() != e.y() ? s.y() < e.y() : s.z() < e.z() );
            const vec3d & a = fwd ? s : e;
            const vec3d & b = fwd ? e : s;

            const bool apole = std::abs( a.x() ) < tol && std::abs( a.y() ) < tol;
            const bool bpole = std::abs( b.x() ) < tol && std::abs( b.y() ) < tol;
            if ( fwd ? apole : bpole )
            {
                npole++;
            }

            double th = angle( a, b );
            int nref = ceil( th / thtol );
            if ( nref < 1 )
            {
                continue; // A point edge, or one from the eye, adds nothing.
            }

            // Points from a to b, both included.
            vector < vec3d > esph;
            vector < bool > epole;

            vec3d sp = ToSpherical2( a, pcen );
            if ( apole )
            {
                sp.set_z( a.z() > 0 ? 0.5 * M_PI : -0.5 * M_PI );
            }
            esph.push_back( sp );
            epole.push_back( apole );

            vec3d p = a;
            for ( int i = 0; i < nref; i++ )
            {
                vec3d q = ( i + 1 == nref ) ? b : a + ( ( double )( i + 1 ) / ( double )nref ) * ( b - a );
                vec3d sq = ToSpherical2( q, pcen );

                const bool qpole = bpole && i + 1 == nref;
                if ( qpole )
                {
                    sq.set_z( b.z() > 0 ? 0.5 * M_PI : -0.5 * M_PI );
                }

                // An edge from a pole is a meridian, straight in az, el.
                if ( !( apole && i == 0 ) && !qpole )
                {
                    RefineEdgeImage( p, sp, q, sq, pcen, maxdepth, esph, epole );
                }

                esph.push_back( sq );
                epole.push_back( qpole );
                p = q;
                sp = sq;
            }

            // Append the edge from s, without e, which starts the next edge.
            if ( !fwd )
            {
                std::reverse( esph.begin(), esph.end() );
                std::reverse( epole.begin(), epole.end() );
            }
            sphlist.insert( sphlist.end(), esph.begin(), esph.end() - 1 );
            atpole.insert( atpole.end(), epole.begin(), epole.end() - 1 );
        }

        pth[j].clear();

        // A triangle with an edge on the Z axis lies in a plane through the eye, so it hides nothing.
        const int n = sphlist.size();
        if ( npole > 1 || n < 3 )
        {
            continue;
        }

        pth[j].reserve( n + 1 );
        for ( int k = 0; k < n; k++ )
        {
            if ( atpole[k] )
            {
                // In az, el a vertex on the Z axis is the line along el = +-90 deg between the azimuths of the
                // points either side of it.
                const double el = sphlist[k].z();
                const double azprev = sphlist[ ( k + n - 1 ) % n ].y();
                const double aznext = sphlist[ ( k + 1 ) % n ].y();

                pth[j].emplace_back( ( int64_t ) ( SCALERAD * azprev ), ( int64_t ) ( SCALERAD * el ) );
                pth[j].emplace_back( ( int64_t ) ( SCALERAD * aznext ), ( int64_t ) ( SCALERAD * el ) );
            }
            else
            {
                pth[j].emplace_back( ( int64_t ) ( SCALERAD * sphlist[k].y() ), ( int64_t ) ( SCALERAD * sphlist[k].z() ) );
            }
        }

        if ( !Clipper2Lib::IsPositive( pth[j] ) )
        {
            std::reverse( pth[j].begin(), pth[j].end() );
        }
    }
}

void ProjectionMgrSingleton::SphericalDomainPath( Clipper2Lib::Paths64 & pth )
{
    pth.resize( 1 );
    pth[0].resize( 5 );

    constexpr double scaledeg = SCALERAD * M_PI / 180.0;
    const double daz = scaledeg * 5.0;

    pth[0][0] = Clipper2Lib::Point64( ( int64_t ) ( 180.0 * scaledeg ), ( int64_t ) -( 90.0 * scaledeg ) );
    pth[0][1] = Clipper2Lib::Point64( ( int64_t ) ( 180.0 * scaledeg ), ( int64_t ) ( 90.0 * scaledeg ) );
    pth[0][2] = Clipper2Lib::Point64( ( int64_t ) -( 180.0 * scaledeg ), ( int64_t ) ( 90.0 * scaledeg ) );
    pth[0][3] = Clipper2Lib::Point64( ( int64_t ) -( 180.0 * scaledeg ), ( int64_t ) -( 90.0 * scaledeg ) );
    pth[0][4] = pth[0][0];
}

void ProjectionMgrSingleton::OctantDomainPath( int ioct, Clipper2Lib::Paths64 & pth, string & label )
{
    // Set up arrays to index through octants.
    const double az[] = { 90, 0, -90, -180, 90, 0, -90, -180 }; // Positive azimuth toward +Y, the right.
    const double el[] = { 0, 0, 0, 0, -90, -90, -90, -90 }; // Lower then upper.
    const char ud[] = { 'U', 'U', 'U', 'U', 'D', 'D', 'D', 'D'};
    const char fa[] = { 'A', 'F', 'F', 'A', 'A', 'F', 'F', 'A' };
    const char lr[] = { 'R', 'R', 'L', 'L', 'R', 'R', 'L', 'L' };

    label = string( 1, ud[ioct] ) + string( 1, fa[ioct] ) + string( 1, lr[ioct] );

    constexpr double scaledeg = SCALERAD * M_PI / 180.0;
    const int64_t azmin = ( int64_t ) ( az[ ioct ] * scaledeg );
    const int64_t azmax = ( int64_t ) ( ( az[ ioct ] + 90.0 ) * scaledeg );
    const int64_t elmin = ( int64_t ) ( el[ ioct ] * scaledeg );
    const int64_t elmax = ( int64_t ) ( ( el[ ioct ] + 90.0 ) * scaledeg );

    pth.resize( 1 );
    pth[0].resize( 5 );
    pth[0][0] = Clipper2Lib::Point64( azmax, elmin );
    pth[0][1] = Clipper2Lib::Point64( azmax, elmax );
    pth[0][2] = Clipper2Lib::Point64( azmin, elmax );
    pth[0][3] = Clipper2Lib::Point64( azmin, elmin );
    pth[0][4] = pth[0][0];
}

void ProjectionMgrSingleton::PathsToPolyVec( const Clipper2Lib::Paths64 & pths, vector < vector < vec3d > > & polyvec, int keepdir1, int keepdir2 )
{
    polyvec.clear();
    polyvec.reserve( pths.size() );

    int k = 0;
    for ( int i = 0; i < pths.size(); i++ )
    {
        if ( pths[i].size() >= 3 )
        {
            polyvec.resize( polyvec.size() + 1 );
            polyvec[k].resize( pths[i].size() );
            for ( int j = 0; j < pths[i].size(); j++ )
            {
                Clipper2Lib::Point64 p = pths[i][j];
                vec3d pv;
                pv[keepdir1] = p.x;
                pv[keepdir2] = p.y;
                polyvec[k][j] = pv;
            }
            k++;
        }
    }
}

void ProjectionMgrSingleton::PathsToPolyVec( const vector < Clipper2Lib::Paths64 > & pths, vector < vector < vec3d > > & polyvec, int keepdir1, int keepdir2 )
{
    polyvec.clear();

    int npath = 0;
    for ( int i = 0; i < pths.size(); i++ )
    {
        npath += pths[i].size();
    }

    polyvec.reserve( npath );

    int k = 0;
    for ( int i = 0; i < pths.size(); i++ )
    {
        for ( int m = 0; m < pths[i].size(); m++ )
        {
            if ( pths[i][m].size() >= 3 )
            {
                polyvec.resize( polyvec.size() + 1 );
                polyvec[k].resize( pths[i][m].size() );
                for ( int j = 0; j < pths[i][m].size(); j++ )
                {
                    Clipper2Lib::Point64 p = pths[i][m][j];
                    vec3d pv;
                    pv[keepdir1] = p.x;
                    pv[keepdir2] = p.y;
                    polyvec[k][j] = pv;
                }
                k++;
            }
        }

    }
}

void ProjectionMgrSingleton::RefinePolyVec( vector < vector < vec3d > > & polyvec )
{
    constexpr double thtol = SCALERAD * M_PI / 180.0; // degrees of arc per edge.

    for ( int i = 0; i < polyvec.size(); i++ )
    {
        vector < vec3d > pv;
        for ( int j = 0; j < polyvec[ i ].size() - 1; j++ )
        {
            vec3d s = polyvec[ i ][ j ];
            s.set_x( 0 );
            vec3d e = polyvec[ i ][ j + 1 ];
            e.set_x( 0 );
            double th = dist( s, e );

            // Always at least 1, but less than ceil()
            int nref = std::max( 1, (int) round( th / thtol ) );

            for ( int k = 0; k < nref; k++ )
            {
                double frac = (double) k / (double) nref;
                vec3d p = s + frac * ( e - s );
                pv.push_back( p );
            }
        }
        // Place last point of last edge.
        pv.push_back( polyvec[ i ].back() );
        // Replace polyvec with refined version.
        polyvec[ i ] = pv;
    }
}

void ProjectionMgrSingleton::Poly3dToPoly2d( vector < vector < vec3d > > & invec, vector < vector < vec2d > > & outvec )
{
    outvec.resize( invec.size() );
    for ( int i = 0; i < invec.size(); i++ )
    {
        outvec[i].resize( invec[i].size() );
        for ( int j = 0; j < invec[i].size(); j++ )
        {
            outvec[i][j] = vec2d( invec[i][j].y(), invec[i][j].z() );
        }
    }
}

double ProjectionMgrSingleton::BuildToFromClipper( Matrix4d & toclip, Matrix4d & fromclip, bool translate_to_max )
{
    vec3d center = m_BBox.GetCenter();
    double scale = 1e15 / m_BBox.GetLargestDist();

    toclip.loadIdentity();
    toclip.scale( scale );
    toclip.translatef( -center.x(), -center.y(), -center.z() );

    fromclip.loadIdentity();

    // Check flag to translate to the bounding box max or bounding box center
    if ( translate_to_max ) 
    {
        fromclip.translatef( m_BBox.GetMax( 0 ), center.y(), center.z() );
    }
    else
    {
        fromclip.translatef( center.x(), center.y(), center.z() );
    }

    fromclip.scale( 1.0/scale );

    return scale;
}

void ProjectionMgrSingleton::ClosePaths( Clipper2Lib::Paths64 & pths )
{
    for ( int i = 0; i < pths.size(); i++ )
    {
        if ( pths[i].size() >= 3 )
        {
            pths[i].push_back( pths[i][0] );
        }
    }
}

// Drop each repeated vertex and each spike tip, where the outline turns back along the edge it came in on.
// Paths left with fewer than three vertices are dropped.
void ProjectionMgrSingleton::RemoveSpikes( Clipper2Lib::Paths64 & pths )
{
    // A billionth of the 1e15 the grid spans
    const double eps = 1.0e6;

    Clipper2Lib::Paths64 clean;
    for ( int i = 0; i < pths.size(); i++ )
    {
        Clipper2Lib::Path64 p = pths[i];

        bool changed = true;
        while ( changed && p.size() >= 3 )
        {
            changed = false;
            int j = 0;
            while ( j < p.size() && p.size() >= 3 )
            {
                int n = p.size();
                const Clipper2Lib::Point64 &a = p[ ( j + n - 1 ) % n ];
                const Clipper2Lib::Point64 &b = p[ j ];
                const Clipper2Lib::Point64 &c = p[ ( j + 1 ) % n ];

                double ux = static_cast < double > ( b.x - a.x );
                double uy = static_cast < double > ( b.y - a.y );
                double vx = static_cast < double > ( c.x - b.x );
                double vy = static_cast < double > ( c.y - b.y );

                double lu = sqrt( ux * ux + uy * uy );
                double lv = sqrt( vx * vx + vy * vy );
                double cross = ux * vy - uy * vx;
                double dot = ux * vx + uy * vy;

                // The shorter edge's far end lies on the longer edge's line, behind its turn
                if ( lu == 0 || ( dot < 0 && std::abs( cross ) <= eps * std::max( lu, lv ) ) )
                {
                    p.erase( p.begin() + j );
                    changed = true;
                }
                else
                {
                    j++;
                }
            }
        }

        if ( p.size() >= 3 )
        {
            clean.push_back( p );
        }
    }
    pths = clean;
}

void ProjectionMgrSingleton::Union( Clipper2Lib::Paths64 & pths, Clipper2Lib::Paths64 & sol )
{
    Clipper2Lib::Clipper64 clpr;
    clpr.PreserveCollinear( false );
    clpr.AddSubject( pths );

    if ( !clpr.Execute( Clipper2Lib::ClipType::Union, Clipper2Lib::FillRule::Positive, sol ) )
    {
        printf( "Clipper error\n" );
    }
}

void ProjectionMgrSingleton::Union( vector < Clipper2Lib::Paths64 > & pthsvec,  Clipper2Lib::Paths64 & sol )
{
    // Append all paths into one path.
    Clipper2Lib::Paths64 pth;

    for ( int j = 0; j < pthsvec.size(); j++ )
    {
        pth.insert( pth.end(), pthsvec[j].begin(), pthsvec[j].end() );
    }

    // Then union into solution.
    Union( pth, sol );
}

void ProjectionMgrSingleton::Union( vector < Clipper2Lib::Paths64 > & pthsvec, vector < Clipper2Lib::Paths64 > & solvec, vector < string > & ids )
{
    // Sort ids and make unique.
    vector < string > uids = ids;
    std::sort( uids.begin(), uids.end() );
    vector < string >::iterator sit;
    sit = std::unique( uids.begin(), uids.end() );
    uids.resize( distance( uids.begin(), sit ) );

    solvec.resize( uids.size() );

    for ( int i = 0; i < uids.size(); i++ )
    {
        // Append all matching paths into one path.
        Clipper2Lib::Paths64 pth;

        for ( int j = 0; j < ids.size(); j++ )
        {
            if ( uids[i] == ids[j] ) // Match, append.
            {
                pth.insert( pth.end(), pthsvec[j].begin(), pthsvec[j].end() );
            }
        }

        // Then union into its own set.
        Union( pth, solvec[i] );
    }

    // Copy unique ids over passed in id vector.
    ids = uids;
}

void ProjectionMgrSingleton::Intersect( Clipper2Lib::Paths64 & pthA, Clipper2Lib::Paths64 & pthB, Clipper2Lib::Paths64 & sol )
{
    Clipper2Lib::Clipper64 clpr;
    clpr.PreserveCollinear( false );
    clpr.AddSubject( pthA );
    clpr.AddClip( pthB );

    if ( !clpr.Execute( Clipper2Lib::ClipType::Intersection, Clipper2Lib::FillRule::Positive, sol ) )
    {
        printf( "Clipper error\n" );
    }
}

void ProjectionMgrSingleton::Intersect( vector < Clipper2Lib::Paths64 > & pthsvecA, Clipper2Lib::Paths64 & pthB, vector < Clipper2Lib::Paths64 > & solvec )
{
    solvec.resize( pthsvecA.size() );

    for ( int i = 0; i < pthsvecA.size(); i++ )
    {
        Intersect( pthsvecA[i], pthB, solvec[i] );
    }
}

void ProjectionMgrSingleton::Intersect( vector < Clipper2Lib::Paths64 > & pthsvec, Clipper2Lib::Paths64 & sol )
{
    if ( !pthsvec.empty() )
    {
        sol = pthsvec[ 0 ];

        for ( int j = 1; j < pthsvec.size(); j++ )
        {
            Clipper2Lib::Paths64 pth;
            Intersect( sol, pthsvec[ j ], pth );
            sol = pth;
        }
    }
}

vector < TMesh* > ProjectionMgrSingleton::Triangulate( const vector < vector < vec2d > > &solutionPolyVec2d, const vector < vector < vec3d > > &solutionPolyVec3d, const vector < bool > &isHole, const bool addspherepoints, const double r )
{
    vector < TMesh * > tmv;
    vector < vec3d > addpts;

    if ( addspherepoints )
    {
        int naz = 20;
        int nel = 20;
        for ( int iaz = 0; iaz < naz; iaz++ )
        {
            // -pi to pi
            double az = ( -1.0 + 2.0 * ( double ) iaz / ( double ) naz ) * M_PI;
            for ( int iel = 0; iel < nel; iel++ )
            {
                // -pi/2 to pi/2
                double el = ( -0.5 + (double) iel / (double) nel ) * M_PI;
                vec2d p2d = vec2d( az, el );

                if ( !PtInHole( p2d, solutionPolyVec2d, isHole ) )
                {
                    vec3d p( r, az, el );
                    addpts.push_back( p );
                }
            }
        }

        // // Add points according to a Fibonacci lattice
        // // https://extremelearning.com.au/how-to-evenly-distribute-points-on-a-sphere-more-effectively-than-the-canonical-fibonacci-lattice/
        // // This works very well.  However, the Delaunay triangulation done in polar coordinates does an ugly job
        // // connecting the points near the poles.  The simple globe-like distribution above gives better results
        // // overall.
        // double goldenRatio = 0.5 * ( 1.0 + sqrt( 5.0 ) );
        // double epsilon = 0.36; // empirical factor for good average nearest point distance optimization.
        //
        // int nadd = 400;
        //
        // for ( int i = 0; i < nadd; i++ )
        // {
        //     double az = clampAngle( 2.0 * M_PI * (double) i / goldenRatio );
        //     double el = 0.5 * M_PI - ( acos( 1.0 - 2.0 * ( (double) i + epsilon ) / ( (double) nadd - 1.0 + 2.0 * epsilon ) ) );
        //
        //     vec2d p2d = vec2d( az, el );
        //     if ( !PtInHole( p2d ) )
        //     {
        //         vec3d p( r, az, el );
        //         addpts.push_back( p );
        //     }
        // }
    }

    vector < vector < int > > connlist;
    vector < vec3d > newpts;

    // Triangulate_TRI( solutionPolyVec3d, connlist, addpts );
    //
    // if ( connlist.empty() )
    // {
    //     printf( "Triangle failed in Triangulate, trying Delabella.\n" );
    //     Triangulate_DBA( solutionPolyVec3d, connlist, addpts );
    // }

    Triangulate_DBA( solutionPolyVec3d, connlist, addpts );

    if ( connlist.empty() )
    {
        printf( "Delabella failed in Triangulate, trying Triangle.\n" );
        Triangulate_TRI( solutionPolyVec3d, connlist, addpts, newpts );
    }

    int ntri = connlist.size();

    if ( ntri > 0 )
    {
        TMesh *tMesh = new TMesh();
        tmv.push_back( tMesh );

        for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
        {
            for ( int j = 0; j < ( int ) solutionPolyVec3d[ i ].size() - 1; j++ )
            {
                TNode *n = new TNode();
                n->m_Pnt = solutionPolyVec3d[ i ][ j ];
                tMesh->m_NVec.push_back( n );
            }
        }

        for ( int i = 0; i < addpts.size(); i++ )
        {
            TNode *n = new TNode();
            n->m_Pnt = addpts[ i ];
            tMesh->m_NVec.push_back( n );
        }

        // Points the triangulator added, numbered after the given points
        for ( int i = 0; i < newpts.size(); i++ )
        {
            TNode *n = new TNode();
            n->m_Pnt = newpts[ i ];
            tMesh->m_NVec.push_back( n );
        }

        //==== Load Triangles if No New Point Created ====//
        for ( int i = 0; i < ntri; i++ )
        {
            TTri *tPtr = new TTri( tMesh );

            //==== Put Nodes Into Tri ====//
            tPtr->m_N0 = tMesh->m_NVec[ connlist[ i ][ 0 ] ];
            tPtr->m_N1 = tMesh->m_NVec[ connlist[ i ][ 1 ] ];
            tPtr->m_N2 = tMesh->m_NVec[ connlist[ i ][ 2 ] ];

            //tPtr->m_Tags = m_Tags; // Set split tri to have same tags as original triangle
            tPtr->m_Norm = vec3d( -1, 0, 0 );

            vec3d c = tPtr->ComputeCenter();
            vec2d c2d = vec2d( c.y(), c.z() );

            if ( PtInHole( c2d, solutionPolyVec2d, isHole ) )
            {
                delete tPtr;
            }
            else
            {
                tMesh->m_TVec.push_back( tPtr );
            }
        }
    }

    return tmv;
}

void ProjectionMgrSingleton::Triangulate_TRI( const vector < vector < vec3d > > &solutionPolyVec3d, vector < vector < int > > &connlist, const vector < vec3d > &addpts, vector < vec3d > &newpts )
{
    int nseg = 0;
    for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
    {
        nseg += solutionPolyVec3d[i].size() - 1; // Subtract off repeated first point.
    }

    int nadd = addpts.size();
    int npt = nseg + nadd;

    //==== Dump Into Triangle ====//
    context* ctx;
    triangleio in, out;
    int tristatus = TRI_NULL;

    // init
    ctx = triangle_context_create();

    memset( &in, 0, sizeof( in ) ); // Load Zeros
    memset( &out, 0, sizeof( out ) );

    //==== PreAllocate Data For In/Out ====//
    in.pointlist    = ( REAL * ) malloc( npt * 2 * sizeof( REAL ) );
    out.pointlist   = nullptr;

    in.segmentlist  = ( int * ) malloc( nseg * 2 * sizeof( int ) );
    out.segmentlist  = nullptr;
    out.trianglelist  = nullptr;

    in.numberofpointattributes = 0;
    in.pointattributelist = nullptr;
    in.pointmarkerlist = nullptr;
    in.numberofholes = 0;
    in.numberoftriangles = 0;
    in.numberofpointattributes = 0;
    in.numberofedges = 0;
    in.trianglelist = nullptr;
    in.trianglearealist = nullptr;
    in.edgelist = nullptr;
    in.edgemarkerlist = nullptr;
    in.segmentmarkerlist = nullptr;

    //==== Load Points into Triangle Struct ====//
    in.numberofpoints = npt;
    in.numberofsegments = nseg;

    int ptcnt = 0;
    int segcnt = 0;
    for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
    {
        int firstseg = segcnt;
        for ( int j = 0 ; j < ( int )solutionPolyVec3d[i].size() - 1 ; j++ )
        {
            vec3d pnt = solutionPolyVec3d[i][j];

            in.pointlist[ptcnt] = pnt.y();
            ptcnt++;
            in.pointlist[ptcnt] = pnt.z();
            ptcnt++;

            in.segmentlist[2 * segcnt] = segcnt;
            if ( j == solutionPolyVec3d[i].size() - 2 )
            {
                in.segmentlist[2 * segcnt + 1] = firstseg;
            }
            else
            {
                in.segmentlist[2 * segcnt + 1] = segcnt + 1;
            }
            segcnt++;
        }
    }

    for ( int i = 0; i < nadd; i++ )
    {
        vec3d pnt = addpts[i];
        in.pointlist[ptcnt] = pnt.y();
        ptcnt++;
        in.pointlist[ptcnt] = pnt.z();
        ptcnt++;
    }

    char cmdline[] = "zpQ";

    //==== Constrained Delaunay Triangulation ====//
    tristatus = triangle_context_options( ctx, cmdline );
    if ( tristatus != TRI_OK ) printf( "triangle_context_options Error\n" );

    // Triangulate the polygon
    tristatus = triangle_mesh_create( ctx, &in );
    if ( tristatus != TRI_OK ) printf( "triangle_mesh_create Error\n" );

    if ( tristatus == TRI_OK )
    {
        // The points and triangles only: no edge or neighbor lists.
        triangle_mesh_copy( ctx, &out, 0, 0 );

        connlist.clear();
        connlist.resize( out.numberoftriangles);

        //==== Load Triangles if No New Point Created ====//
        ptcnt = 0;
        for ( int i = 0; i < out.numberoftriangles; i++ )
        {
            connlist[i].push_back( out.trianglelist[ptcnt] );
            connlist[i].push_back( out.trianglelist[ptcnt + 1] );
            connlist[i].push_back( out.trianglelist[ptcnt + 2] );

            ptcnt += 3;
        }

        // Triangle adds a point where segments cross; it takes the x every given point shares.
        newpts.clear();
        if ( out.numberofpoints > npt )
        {
            // x of the first point given to Triangle
            double x = 0;
            bool found = false;
            for ( int i = 0; i < solutionPolyVec3d.size() && !found; i++ )
            {
                if ( solutionPolyVec3d[ i ].size() > 1 )
                {
                    x = solutionPolyVec3d[ i ][ 0 ].x();
                    found = true;
                }
            }
            if ( !found && nadd > 0 )
            {
                x = addpts[ 0 ].x();
            }

            for ( int i = npt; i < out.numberofpoints; i++ )
            {
                newpts.push_back( vec3d( x, out.pointlist[ 2 * i ], out.pointlist[ 2 * i + 1 ] ) );
            }
        }
    }

    //==== Free Local Memory ====//
    if ( in.pointlist )
    {
        free( in.pointlist );
    }
    if ( in.segmentlist )
    {
        free( in.segmentlist );
    }

    if ( out.pointlist )
    {
        free( out.pointlist );
    }
    if ( out.pointmarkerlist )
    {
        free( out.pointmarkerlist );
    }
    if ( out.trianglelist )
    {
        free( out.trianglelist );
    }
    if ( out.segmentlist )
    {
        free( out.segmentlist );
    }
    if ( out.segmentmarkerlist )
    {
        free( out.segmentmarkerlist );
    }

    // cleanup
    triangle_context_destroy( ctx );

}

bool ProjectionMgrSingleton::Triangulate_DBA( const vector < vector < vec3d > > &solutionPolyVec3d, vector < vector < int > > &connlist, const vector < vec3d > &addpts )
{
    int nseg = 0;
    for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
    {
        nseg += solutionPolyVec3d[i].size() - 1;
    }

    int nadd = addpts.size();
    int npt = nseg + nadd;

    dba_point* cloud = new dba_point[npt];
    dba_edge* bounds = new dba_edge[nseg];

    int ptcnt = 0;
    int segcnt = 0;
    for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
    {
        int firstseg = segcnt;
        for ( int j = 0; j < ( int )solutionPolyVec3d[i].size() - 1; j++ )
        {
            vec3d pnt = solutionPolyVec3d[i][j];

            cloud[ptcnt].x = pnt.y();
            cloud[ptcnt].y = pnt.z();
            ptcnt++;

            bounds[segcnt].a = segcnt;
            if ( j == ( int )solutionPolyVec3d[i].size() - 2 )
            {
                bounds[segcnt].b = firstseg;
            }
            else
            {
                bounds[segcnt].b = segcnt + 1;
            }
            segcnt++;
        }
    }

    for ( int i = 0; i < nadd; i++ )
    {
        vec3d pnt = addpts[i];
        cloud[ptcnt].x = pnt.y();
        cloud[ptcnt].y = pnt.z();
        ptcnt++;
    }

    IDelaBella2 < double > * idb = IDelaBella2 < double > ::Create();

    bool success = false;

    int verts = idb->Triangulate( npt, &cloud->x, &cloud->y, sizeof( dba_point ) );

    if ( verts > 0 )
    {
        idb->ConstrainEdges( nseg, &bounds->a, &bounds->b, sizeof( dba_edge ) );

        int tris = idb->FloodFill( false, 0, 1 );

        const IDelaBella2<double>::Simplex* dela = idb->GetFirstDelaunaySimplex();

        connlist.clear();
        connlist.resize( tris );

        for ( int i = 0; i < tris; i++ )
        {
            connlist[i].push_back( dela->v[2]->i );
            connlist[i].push_back( dela->v[1]->i );
            connlist[i].push_back( dela->v[0]->i );
            dela = dela->next;
        }

        success = true;
    }
    else
    {
        printf( "DBA Error in Triangulate_DBA: %d\n", verts );
    }

    delete[] cloud;
    delete[] bounds;
    idb->Destroy();

    return success;
}

bool ProjectionMgrSingleton::PtInHole( const vec2d &p, const vector < vector < vec2d > > &polyvec2d, const vector < bool > &isHole )
{
    int incount = 0;
    for ( int i = 0; i < polyvec2d.size(); i++ )
    {
        bool in = PointInPolygon( p, polyvec2d[i] );

        if ( in && isHole[i] )
        {
            incount -= 1;
        }
        else if ( in && !isHole[i] )
        {
            incount += 1;
        }
    }

    if ( incount == 0 )
    {
        return true;
    }

    if ( incount > 1 || incount < 0 )
    {
        printf( "Ambiguous triangle location.\n" );
    }

    return false;
}

string ProjectionMgrSingleton::MakeMeshGeom( const vector < TMesh* > &tmv, const vector < vector < vec3d > > &solutionPolyVec3d )
{
    Vehicle* vehiclePtr = VehicleMgr.GetVehicle();

    GeomType type = GeomType( MESH_GEOM_TYPE, "MESH", true );
    string id = vehiclePtr->AddGeom( type );
    Geom *geom_ptr = vehiclePtr->FindGeom( id );
    if ( geom_ptr )
    {
        MeshGeom* mesh_geom = ( MeshGeom* )( geom_ptr );

        mesh_geom->m_PolyVec = solutionPolyVec3d;

        mesh_geom->m_TMeshVec = tmv;
        SubTagTris( false, mesh_geom->m_TMeshVec, mesh_geom->m_TagTable );
        mesh_geom->m_SurfDirty = true;
        mesh_geom->Update();

        vehiclePtr->SetActiveGeom( id );

    }
    return id;
}

void ProjectionMgrSingleton::MarkHoles( const Clipper2Lib::Paths64 & pths, vector < bool > &isHole )
{
    isHole.resize( pths.size() );

    for ( int i = 0; i < pths.size(); i++ )
    {
        double area = Clipper2Lib::Area( pths[i] );

        if ( area < 0.0 )
        {
            isHole[i] = true;
        }
        else
        {
            isHole[i] = false;
        }
    }
}

void ProjectionMgrSingleton::AreaReport( Results* res, const string &resname, const string &doc, const Clipper2Lib::Paths64 & pths, double scale, vector < bool > &isHole, bool holerpt )
{
    if ( holerpt )
    {
        isHole.resize( pths.size() );
    }

    double asum = 0;
    for ( int i = 0; i < pths.size(); i++ )
    {
        double area = Clipper2Lib::Area( pths[i] );
        asum += area;

        if ( holerpt )
        {
            if ( area < 0.0 )
            {
                isHole[i] = true;
            }
            else
            {
                isHole[i] = false;
            }
        }
    }

    res->Add( new NameValData( resname, asum/(scale*scale), doc ) );
}

NameValData *ProjectionMgrSingleton::AreaReport ( Results *res, const string &resname, const string &doc,
                                                  const vector < Clipper2Lib::Paths64 > &pthsvec, double scale )
{
    vector < double > areavec( pthsvec.size() );

    for ( int i = 0; i < pthsvec.size(); i++ )
    {
        double asum = 0;
        for ( int j = 0; j < pthsvec[i].size(); j++ )
        {
            double area = Clipper2Lib::Area( pthsvec[i][j] );
            asum += area;
        }

        areavec[i] = asum/(scale*scale);
    }

    NameValData * nvd = new NameValData( resname, areavec, doc );
    res->Add( nvd );
    return nvd;
}

void ProjectionMgrSingleton::Dump( vector < vector < vec3d > > & pthsvec, const string & fname )
{
    FILE *fp = fopen( fname.c_str(), "w" );

    fprintf( fp, "clear all\nformat compact\nclose all\n\n" );

    for ( int i = 0; i < pthsvec.size(); i++ )
    {
        fprintf( fp, "l%d = [", i );
        for ( int k = 0; k < pthsvec[ i ].size(); k++ )
        {
            vec3d p = pthsvec[ i ][ k ];
            fprintf( fp, "%f %f %f;\n", p.x(), p.y(), p.z() );
        }
        // Repeat first point.
        vec3d p = pthsvec[ i ][ 0 ];
        fprintf( fp, "%f %f %f];\n\n", p.x(), p.y(), p.z() );

        // fprintf( fp, "plot( l%d(:,2), l%d(:,3) );\nhold on\n\n", i, i );
        fprintf( fp, "fill( l%d(:,2), l%d(:,3), 'b' );\nhold on\n\n", i, i );
    }
    fclose( fp );
}

void ProjectionMgrSingleton::Dump( Clipper2Lib::Paths64 & pth, const string & fname )
{
    vector < vector < vec3d > > polyvec;
    PathsToPolyVec( pth, polyvec, 1, 2 );

    Dump( polyvec, fname );
}

void ProjectionMgrSingleton::Dump( vector < Clipper2Lib::Paths64 > & pthvec, const string & fname )
{
    vector < vector < vec3d > > polyvec;
    PathsToPolyVec( pthvec, polyvec, 1, 2 );

    Dump( polyvec, fname );
}
