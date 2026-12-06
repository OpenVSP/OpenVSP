//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//////////////////////////////////////////////////////////////////////
// SubSurface.cpp
// Alex Gary
//////////////////////////////////////////////////////////////////////

#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <map>
#include <utility>

#include "SubSurface.h"
#include "Geom.h"
#include "WingGeom.h"
#include "PropGeom.h"
#include "XSecSurfGeom.h"
#include "Vehicle.h"
#include "ParmMgr.h"
#include "IDMgr.h"
#include "StructureMgr.h"
#include "Vec2d.h"
#include "VspUtil.h"
#include "StlHelper.h"
#include "StringUtil.h"

#include "VehicleMgr.h"
#include "Airfoil.h"
#include "FeaStructure.h"
#include "Matrix4d.h"
#include "VspCurve.h"
#include "XSecSurf.h"
#include "XmlUtil.h"
#include "TMesh.h"

#include "eli/geom/intersect/specified_distance_curve.hpp"

SubSurface::SubSurface( const string& compID, int type )
{
    m_Type = type;
    SetParmContainerType( vsp::ATTROBJ_SUBSURF );
    AttachAttrCollection();
    m_CompID = compID;
    m_LineColor = vec3d( 0, 0, 0 );
    m_PolyPntsReadyFlag = false;
    m_FirstSplit = true;
    m_PolyFlag = true;

    m_MainSurfIndx.Init( "MainSurfIndx", "SubSurface", this, -1, -1, 1e12 );
    m_MainSurfIndx.SetDescript( "Surface index for subsurface" );

    m_IncludeType.Init("IncludeFlag", "SubSurface", this, vsp::SS_INC_TREAT_AS_PARENT, vsp::SS_INC_TREAT_AS_PARENT, vsp::SS_INC_ZERO_DRAG);
    m_IncludeType.SetDescript("Indicates whether or not to include wetted area of subsurf in parasite drag calcs");

    // Parasite Drag Parms
    m_PercLam.Init("PercLam", "ParasiteDragProps", this, 0, 0, 100 );
    m_PercLam.SetDescript("Percentage Laminar" );

    m_FFBodyEqnType.Init("FFBodyEqnType", "ParasiteDragProps", this, vsp::FF_B_HOERNER_STREAMBODY, vsp::FF_B_MANUAL, vsp::FF_B_JENKINSON_AFT_FUSE_NACELLE );
    m_FFBodyEqnType.SetDescript("Equation that defines the form factor of a body type surface included this Geom");

    m_FFWingEqnType.Init("FFWingEqnType", "ParasiteDragProps", this, vsp::FF_W_HOERNER, vsp::FF_W_MANUAL, vsp::FF_W_SCHEMENSKY_SUPERCRITICAL_AF );
    m_FFWingEqnType.SetDescript("Equation that defines the form factor of a wing type surface included this Geom");

    m_FFUser.Init("FFUser", "ParasiteDragProps", this, 1, -1, 10 );
    m_FFUser.SetDescript( "User Input Form Factor Value" );

    m_Q.Init("Q", "ParasiteDragProps", this, 1, 0, 3 );
    m_Q.SetDescript( "Interference Factor" );

    m_Roughness.Init("Roughness", "ParasiteDragProps", this, -1, -1, 10 );
    m_Roughness.SetDescript( "Roughness Height" );

    m_TeTwRatio.Init("TeTwRatio", "ParasiteDragProps", this, -1, -1, 1e6 );
    m_TeTwRatio.SetDescript("Temperature Ratio of Freestream to Wall" );

    m_TawTwRatio.Init("TawTwRatio", "ParasiteDragProps", this, -1, -1, 1e6 );
    m_TawTwRatio.SetDescript("Temperature Ratio of Ambient Wall to Wall" );

    m_IncludedElements.Init( "IncludedElements", "SubSurface", this, vsp::FEA_DEPRECATED, vsp::FEA_DEPRECATED, vsp::FEA_SHELL_AND_BEAM );
    m_IncludedElements.SetDescript( "DEPRECATED: Indicates the FeaElements to be Included for the SubSurface" );

    m_CreateBeamElements.Init( "CreateBeamElements","SubSurface", this, false, false, true );
    m_CreateBeamElements.SetDescript( "Flag to indicate whether to create beam elements for this subsurface" );

    m_KeepDelShellElements.Init( "KeepDelShellElements", "SubSurface", this, vsp::FEA_KEEP, vsp::FEA_KEEP, vsp::FEA_NUM_SHELL_TREATMENT_TYPES - 1 );
    m_KeepDelShellElements.SetDescript( "Indicates whether to keep or delete shell elements from this subsurface" );

    m_DrawFeaPartFlag.Init( "DrawFeaPartFlag", "FeaSubSurface", this, true, false, true );
    m_DrawFeaPartFlag.SetDescript( "Flag to Draw FEA SubSurface" );

    m_FeaPropertyIndex.Init( "FeaPropertyIndex", "FeaSubSurface", this, -1, -1, 1e12 ); // Shell property default
    m_FeaPropertyIndex.SetDescript( "FeaPropertyIndex for Shell Elements" );

    m_CapFeaPropertyIndex.Init( "CapFeaPropertyIndex", "FeaSubSurface", this, -1, -1, 1e12 ); // Beam property default
    m_CapFeaPropertyIndex.SetDescript( "FeaPropertyIndex for Beam (Cap) Elements" );

    m_FeaOrientationType.Init( "Orientation", "FeaSubSurface", this, vsp::FEA_ORIENT_PART_U, vsp::FEA_ORIENT_GLOBAL_X, vsp::FEA_NUM_ORIENT_TYPES - 1 );
    m_FeaOrientationType.SetDescript( "Part material orientation type" );
}

SubSurface::~SubSurface()
{
}

void SubSurface::ParmChanged( Parm* parm_ptr, int type )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    // Before the deferred return: a deferred change is still a change.
    if ( veh )
    {
        Geom* geom = veh->FindGeom( m_CompID );
        if ( geom )
        {
            geom->SetDirtyFlag( GeomBase::SUBSURF );
        }
    }

    if ( type == Parm::SET )
    {
        m_LateUpdateFlag = true;
        return;
    }

    Update();

    if ( veh )
    {
        // Update the owning Geom too; a subsurface's Parms do not reach GeomBase::ParmChanged.
        Geom* geom = veh->FindGeom( m_CompID );
        if ( geom )
        {
            geom->Update();
        }

        veh->ParmChanged( parm_ptr, type );
    }
}

void SubSurface::SetName( const string& name, bool removeslashes )
{
    // Mark the owner dirty only on a real change, compared as stored; a Clone's copied
    // subsurfaces are renamed every pass.
    string new_name = name;
    if ( removeslashes )
    {
        StringUtil::remove_all( new_name, '/' );
    }
    bool changed = ( new_name != m_Name );

    ParmContainer::SetName( name, removeslashes );

    if ( changed )
    {
        Vehicle* veh = VehicleMgr.GetVehicle();
        if ( veh )
        {
            Geom* geom = veh->FindGeom( m_CompID );
            if ( geom )
            {
                geom->SetDirtyFlag( GeomBase::SUBSURF );
            }
        }
    }
}

void SubSurface::SetGroupDisplaySuffixes( unordered_map< string, int > & group_count )
{
    // This subsurface's number in each of its groups.
    unordered_map< string, int > num;
    for ( int i = 0 ; i < ( int )m_ParmVec.size() ; i++ )
    {
        Parm* p = ParmMgr.FindParm( m_ParmVec[i] );
        if ( p )
        {
            const string & group = p->GetGroupName();
            if ( num.find( group ) == num.end() )
            {
                num[ group ] = ++group_count[ group ];
            }
            p->SetGroupDisplaySuffix( num[ group ] );
        }
    }
}

void SubSurface::LoadDrawObjs( std::vector< DrawObj* > & draw_obj_vec )
{
    m_SubSurfDO.m_LineColor = m_LineColor;

    draw_obj_vec.push_back( &m_SubSurfDO );
}

void SubSurface::LoadPartialColoredDrawObjs( const string & ss_id, int surf_num, std::vector < DrawObj* > & draw_obj_vec, const vec3d &color )
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        return;
    }

    m_SubSurfHighlightDO[surf_num].m_LineColor = color;
    m_SubSurfHighlightDO[surf_num].m_GeomID = (m_ID + std::to_string((long long)surf_num));
    draw_obj_vec.push_back(&m_SubSurfHighlightDO[surf_num]);
}

vector< TMesh* > SubSurface::CreateTMeshVec( const vector < double > &uvec, const vector < double > &vvec ) const
{
    // In u,v space.  Typical delta observed 2.2e-16
    double tol = 1e-6;

    vector<TMesh*> tmesh_vec;
    tmesh_vec.resize(1);
    tmesh_vec[0] =  new TMesh();

    for ( int ls = 0 ; ls < ( int ) m_LVec.size() ; ls++ )
    {
        vec3d p0 = m_LVec[ls].GetP0();
        vec3d p1 = m_LVec[ls].GetP1();

        bool skip = false;

        if ( std::abs( p0.x() - p1.x() ) < tol && vector_contains_val_approx( uvec, p0.x(), tol ) )
        {
            skip = true;
        }

        if ( std::abs( p0.y() - p1.y() ) < tol && vector_contains_val_approx( vvec, p0.y(), tol ) )
        {
            skip = true;
        }

        if ( !skip )
        {
            m_LVec[ls].AddToTMesh( tmesh_vec[0] );
        }
    }

    return tmesh_vec;
}

void SubSurface::UpdateDrawObjs()
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        return;
    }
    Geom* geom = veh->FindGeom( m_CompID );
    if ( !geom )
    {
        m_SubSurfHighlightDO.clear();
    }

    m_SubSurfDO.m_PntVec.clear();
    m_SubSurfDO.m_GeomID = m_ID + string( "_ss_line" );
    m_SubSurfDO.m_LineWidth = 3.0;
    m_SubSurfDO.m_Type = DrawObj::VSP_LINES;
    m_SubSurfDO.m_GeomChanged = true;
    if ( geom )
    {
        int imain = m_MainSurfIndx();
        int nmain = geom->GetNumMainSurfs();

        vector < int > surflist;
        if ( imain == -1 )
        {
            surflist.resize( nmain );
            for ( int i = 0; i < nmain; i++ )
            {
                surflist[i] = i;
            }
        }
        else
        {
            surflist.push_back( imain );
        }

        int ncopy = geom->GetNumSymmCopies();

        // Resize only when the copy count changes -- reusing the existing DrawObjs preserves
        // their point vector allocations from the previous update.
        if ( ( int )m_SubSurfHighlightDO.size() != ncopy )
        {
            m_SubSurfHighlightDO.clear();
            m_SubSurfHighlightDO.resize( ncopy );
        }
        int num_pnts = CompNumDrawPnts( geom );
        int num_seg = m_LVec.size();

        m_SubSurfDO.m_PntVec.reserve( num_seg * 2 * std::abs( num_pnts ) * ncopy );

        for ( int s = 0 ; s < ncopy ; s++ )
        {
            m_SubSurfHighlightDO[s].m_PntVec.clear();
            m_SubSurfHighlightDO[s].m_PntVec.reserve( num_seg * 2 * std::abs( num_pnts ) );
            m_SubSurfHighlightDO[s].m_Type = DrawObj::VSP_LINES;
            m_SubSurfHighlightDO[s].m_LineWidth = 5.0;
            m_SubSurfHighlightDO[s].m_GeomChanged = true;
        }

        for ( int i = 0; i < surflist.size(); i++ )
        {
            int isurf = surflist[i];
            for ( int ls = 0 ; ls < num_seg; ls++ )
            {
                vector < int > symms;
                geom->GetSymmIndexs( isurf, symms );

                for ( int s = 0; s < symms.size(); s++ )
                {
                    if ( geom->GetSurfPtr( symms[s] ) )
                    {
                        vector < vec3d > pts;
                        m_LVec[ls].GetDOPts( geom->GetSurfPtr( symms[s] ), geom, pts, num_pnts );
                        m_SubSurfDO.m_PntVec.insert( m_SubSurfDO.m_PntVec.end(), pts.begin(), pts.end() );

                        m_SubSurfHighlightDO[s].m_PntVec.insert( m_SubSurfHighlightDO[s].m_PntVec.end(), pts.begin(), pts.end() );
                    }
                }
            }
        }
    }
}

// Ensure all segments are within valid w=[0, 1] bounds.  Split any segments that cross the boundary.
void SubSurface::ClampSegs()
{
    vector < SSLineSeg > segs;
    segs.reserve( 2 * m_LVec.size() ); // Reserve for worst case scenario

    for ( int i = 0; i < m_LVec.size(); i++ )
    {
        vec3d p0 = m_LVec[i].GetSP0();
        vec3d p1 = m_LVec[i].GetSP1();

        bool s = false;
        // Ensure order p0 < p1
        if ( p0.y() > p1.y() )
        {
            std::swap( p0, p1 );
            s = true;
        }

        if ( p0.y() <= 1.0 && p1.y() > 1.0 ) // Segment crosses w=1.0 boundary, split
        {
            double t = ( 1.0 - p0.y() ) / ( p1.y() - p0.y()  );
            double x = p0.x() + t * ( p1.x() - p0.x() );

            vec3d pi( x, 1.0, 0 );

            SSLineSeg seg1, seg2;

            seg1.SetSP0( p0 );
            seg1.SetSP1( pi );

            pi.set_y( pi.y() - 1.0 );
            p1.set_y( p1.y() - 1.0 );

            seg2.SetSP0( pi );
            seg2.SetSP1( p1 );

            if ( s )
            {
                seg1.Flip();
                seg2.Flip();
                std::swap( seg1, seg2 );
            }

            segs.push_back( seg1 );
            segs.push_back( seg2 );
        }
        else if ( p0.y() <= 0.0 && p1.y() > 0.0 ) // Segment crosses w=0.0 boundary, split
        {
            double t = ( 0.0 - p0.y() ) / ( p1.y() - p0.y()  );
            double x = p0.x() + t * ( p1.x() - p0.x() );

            vec3d pi( x, 0.0, 0 );

            SSLineSeg seg1, seg2;

            seg2.SetSP0( pi );
            seg2.SetSP1( p1 );

            p0.set_y( p0.y() + 1.0 );
            pi.set_y( pi.y() + 1.0 );

            seg1.SetSP0( p0 );
            seg1.SetSP1( pi );

            if ( s )
            {
                seg1.Flip();
                seg2.Flip();
                std::swap( seg1, seg2 );
            }

            segs.push_back( seg1 );
            segs.push_back( seg2 );
        }
        else // Segment does not cross boundary, ensure valid w=[0, 1] bounds
        {
            p0.set_y( clampCyclicUBInclusive( p0.y(), 0.0, 1.0 ) );
            p1.set_y( clampCyclicUBInclusive( p1.y(), 0.0, 1.0 ) );

            SSLineSeg seg;
            seg.SetSP0( p0 );
            seg.SetSP1( p1 );

            segs.push_back( seg );
        }
    }
    m_LVec = segs;
}

void SubSurface::ReverseLSegChain( vector < SSLineSeg > & chain )
{
    std::reverse( chain.begin(), chain.end() );

    for ( int i = 0; i < chain.size(); i++ )
    {
        chain[i].Flip();
    }
}

void SubSurface::ExtendLSegChain( const vector< SSLineSeg > &svec, int iseg, vector < bool > &usedseg, vector < SSLineSeg > & chain )
{
    int nseg = svec.size();

    // Start search for next edge after base edge.
    int jseg = iseg + 1;

    while ( jseg < nseg )
    {
        int jnearest = -1;
        double dmin = 1e10;
        bool flip = false;
        double l1 = 1, l2 = 1;

        // Check remaining edges.
        for ( ; jseg < nseg; jseg++ )
        {
            const SSLineSeg& seg = chain.back();
            l1 = dist( seg.GetSP0(), seg.GetSP1() );

            if ( !usedseg[ jseg ] )
            {
                const SSLineSeg& seg2 = svec[ jseg ];

                double d = dist( seg.GetSP1(), seg2.GetSP0() );
                if ( d < dmin )
                {
                    jnearest = jseg;
                    dmin = d;
                    flip = false;
                    l2 = dist( seg2.GetSP0(), seg2.GetSP1() );
                }

                d = dist( seg.GetSP1(), seg2.GetSP1() );
                if ( d < dmin )
                {
                    jnearest = jseg;
                    dmin = d;
                    flip = true;
                    l2 = dist( seg2.GetSP0(), seg2.GetSP1() );
                }
            }
        }

        if ( jnearest != -1 && ( dmin / ( l1 + l2 ) ) < 1e-3 )
        {
            SSLineSeg seg2 = svec[ jnearest ];

            if ( flip )
            {
                seg2.Flip();
            }

            chain.push_back( seg2 );
            usedseg[ jnearest ] = true;
            // Reset search to base edge.
            jseg = iseg + 1;
        }
    }
}

void SubSurface::BuildLSegChains( const vector< SSLineSeg > &svec, vector < vector < SSLineSeg > > & schainvec )
{
    // Build chains of SSLineSeg.

    // Search for first un-used seg, start new chain.
    int nseg = svec.size();
    vector < bool > usedseg( nseg, false );
    for ( int iseg = 0; iseg < nseg; iseg++ )
    {
        if ( !usedseg[ iseg ] )
        {
            vector< SSLineSeg > chain;
            chain.push_back( svec[ iseg ] );
            usedseg[ iseg ] = true;

            ExtendLSegChain( svec, iseg, usedseg, chain );

            ReverseLSegChain( chain );

            ExtendLSegChain( svec, iseg, usedseg, chain );

            schainvec.push_back( chain );

        }
    }
}

void SubSurface::Update()
{
    if ( m_Type != vsp::SS_CONTROL &&
         m_Type != vsp::SS_LINE )
    {
        ClampSegs();
    }

    Geom* geom = VehicleMgr.GetVehicle()->FindGeom( m_CompID );
    if ( geom )
    {
        for ( int i = 0; i < m_LVec.size(); i++ )
        {
            m_LVec[i].Update( geom, m_MainSurfIndx() );
        }
    }

    // Attempt to update deprecated options to new versions with closest meaning.
    if ( m_IncludedElements() != vsp::FEA_DEPRECATED )
    {
        if ( m_IncludedElements() == vsp::FEA_SHELL )
        {
            m_CreateBeamElements.Set( false );
            m_KeepDelShellElements.Set( vsp::FEA_KEEP );
        }
        else if ( m_IncludedElements() == vsp::FEA_BEAM )
        {
            m_CreateBeamElements.Set( true );
            m_KeepDelShellElements.Set( vsp::FEA_DELETE );
            m_TestType.Set( vsp::NONE );
        }
        else if ( m_IncludedElements() == vsp::FEA_SHELL_AND_BEAM )
        {
            m_CreateBeamElements.Set( true );
            m_KeepDelShellElements.Set( vsp::FEA_KEEP );
        }

        m_IncludedElements.Set( vsp::FEA_DEPRECATED );
    }

    if ( m_KeepDelShellElements() == vsp::FEA_KEEP )
    {
        if ( m_FeaPropertyIndex() != -1 )
        {
            vector < FeaProperty* > prop_vec = StructureMgr.GetFeaPropertyVec();
            if ( m_FeaPropertyIndex() < prop_vec.size() )
            {
                m_FeaPropertyID = prop_vec[ m_FeaPropertyIndex() ]->GetID();
                m_FeaPropertyIndex = -1;
            }
        }

        FeaProperty *shell_prop = StructureMgr.GetFeaProperty( m_FeaPropertyID );
        if ( !shell_prop )
        {
            m_FeaPropertyID = StructureMgr.GetSomeShellProperty();
        }
    }

    if ( m_CreateBeamElements() )
    {
        if ( m_CapFeaPropertyIndex() != -1 )
        {
            vector < FeaProperty* > prop_vec = StructureMgr.GetFeaPropertyVec();
            if ( m_CapFeaPropertyIndex() < prop_vec.size() )
            {
                m_CapFeaPropertyID = prop_vec[ m_CapFeaPropertyIndex() ]->GetID();
                m_CapFeaPropertyIndex = -1;
            }
        }

        FeaProperty *cap_prop = StructureMgr.GetFeaProperty( m_CapFeaPropertyID );
        if ( !cap_prop )
        {
            m_CapFeaPropertyID = StructureMgr.GetSomeBeamProperty();
        }
    }

    UpdateOrientation();

    m_PolyPntsReadyFlag = false;
    UpdateDrawObjs();
}

void SubSurface::UpdateOrientation()
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    if ( !veh )
    {
        return;
    }

    Geom *geom = veh->FindGeom( m_CompID );

    if ( !geom )
    {
        return;
    }

    int isurf = m_MainSurfIndx();
    if ( isurf == -1 )
    {
        // When index == -1, treat as ALL, use Surf 0 orientation.
        isurf = 0;
    }

    vec3d orient;
    if ( m_FeaOrientationType() == vsp::FEA_ORIENT_GLOBAL_X ||
         m_FeaOrientationType() == vsp::FEA_ORIENT_GLOBAL_Y ||
         m_FeaOrientationType() == vsp::FEA_ORIENT_GLOBAL_Z )
    {
        orient = vec3d( 0, 0, 0 );
    }
    else if ( m_FeaOrientationType() == vsp::FEA_ORIENT_COMP_X )
    {
        orient = vec3d( 1.0, 0, 0 );
        Matrix4d model_matrix = geom->GetShapeMatrix();
        orient = model_matrix.xformnorm( orient );
    }
    else if ( m_FeaOrientationType() == vsp::FEA_ORIENT_COMP_Y )
    {
        orient = vec3d( 0, 1.0, 0 );
        Matrix4d model_matrix = geom->GetShapeMatrix();
        orient = model_matrix.xformnorm( orient );
    }
    else if ( m_FeaOrientationType() == vsp::FEA_ORIENT_COMP_Z )
    {
        orient = vec3d( 0, 0, 1.0 );
        Matrix4d model_matrix = geom->GetShapeMatrix();
        orient = model_matrix.xformnorm( orient );
    }
    else if ( m_FeaOrientationType() == vsp::FEA_ORIENT_OML_R )
    {
        orient = geom->CompTanR( isurf, 0.5, 0.25, 0.5 );
    }
    else if ( m_FeaOrientationType() == vsp::FEA_ORIENT_OML_S )
    {
        orient = geom->CompTanS( isurf, 0.5, 0.25, 0.5 );
    }
    else if ( m_FeaOrientationType() == vsp::FEA_ORIENT_OML_T )
    {
        orient = geom->CompTanT( isurf, 0.5, 0.25, 0.5 );
    }
    else if ( m_FeaOrientationType() == vsp::FEA_ORIENT_OML_U ||
              m_FeaOrientationType() == vsp::FEA_ORIENT_PART_U )
    {
        UpdatePolygonPnts();

        // Control surface subsurfaces can have more than one polygon.  Use the first one either way.
        if ( !m_PolyPntsVec.empty() )
        {
            vec2d centroid = poly_centroid( m_PolyPntsVec[0] );

            orient = geom->CompTanU( isurf, centroid.x(), centroid.y() );
        }
    }
    else if ( m_FeaOrientationType() == vsp::FEA_ORIENT_OML_V ||
              m_FeaOrientationType() == vsp::FEA_ORIENT_PART_V )
    {
        UpdatePolygonPnts();

        // Control surface subsurfaces can have more than one polygon.  Use the first one either way.
        if ( !m_PolyPntsVec.empty() )
        {
            vec2d centroid = poly_centroid( m_PolyPntsVec[0] );

            orient = geom->CompTanW( isurf, centroid.x(), centroid.y() );
        }
    }

    orient.normalize();

    // Fill out symmetrical copies of orientation.
    int ncopy = geom->GetNumSymmCopies();

    m_FeaOrientationVec.clear();
    m_FeaOrientationVec.resize( ncopy, orient );

    vector < int > symms;
    geom->GetSymmIndexs( isurf, symms );
    vector<Matrix4d> transMats = geom->GetFeaTransMatVec();

    // symms should hold one index per symmetry copy and each index should reach a transform.
    // The sibling callers assert that, which the release build drops, so check it here: a
    // surface index the geom no longer has leaves symms empty and this walks off the end.
    for ( size_t j = 1; j < ncopy; j++ )
    {
        if ( j >= symms.size() || symms[ j ] < 0 || symms[ j ] >= ( int )transMats.size() )
        {
            continue;
        }

        m_FeaOrientationVec[j] = transMats[ symms[ j ] ].xformnorm( m_FeaOrientationVec[j] );
    }
}

std::string SubSurface::GetTypeName( int type )
{
    if ( type == vsp::SS_LINE )
    {
        return string( "Line" );
    }
    if ( type == vsp::SS_RECTANGLE )
    {
        return string( "Rectangle" );
    }
    if ( type == vsp::SS_ELLIPSE )
    {
        return string( "Ellipse" );
    }
    if ( type == vsp::SS_CONTROL )
    {
        return string( "Control_Surf" );
    }
    if ( type == vsp::SS_LINE_ARRAY )
    {
        return string( "Line_Array" );
    }
    if ( type == vsp::SS_FINITE_LINE )
    {
        return string( "Finite_Line" );
    }
    if ( type == vsp::SS_XSEC_CURVE )
    {
        return string( "XSec_Curve" );
    }
    if ( type == vsp::SS_INTERSECT )
    {
        return string( "Intersect" );
    }
    return string( "NONE" );
}

// Encode Data into XML file
xmlNodePtr SubSurface::EncodeXml( xmlNodePtr & node )
{
    ParmContainer::EncodeXml( node );

    xmlNodePtr ss_info = xmlNewChild( node, nullptr, BAD_CAST "SubSurfaceInfo", nullptr );
    XmlUtil::AddIntNode( ss_info, "Type", m_Type );

    XmlUtil::AddStringNode( node, "FeaPropertyID", m_FeaPropertyID );
    XmlUtil::AddStringNode( node, "CapFeaPropertyID", m_CapFeaPropertyID );

    return ss_info;
}

xmlNodePtr SubSurface::DecodeXml( xmlNodePtr & node )
{
    ParmContainer::DecodeXml( node );

    if ( node )
    {
        m_FeaPropertyID = IDMgr.RemapRefID( XmlUtil::FindString( node, "FeaPropertyID", m_FeaPropertyID ) );
        m_CapFeaPropertyID = IDMgr.RemapRefID( XmlUtil::FindString( node, "CapFeaPropertyID", m_CapFeaPropertyID ) );
    }

    return node;
}

bool SubSurface::Subtag( const vec3d & center )
{
    UpdatePolygonPnts(); // Update polygon vector

    if ( m_TestType() == vsp::NONE )
    {
        return false;
    }

    for ( int p = 0; p < ( int )m_PolyPntsVec.size(); p++ )
    {
        bool inPoly = PointInPolygon( vec2d( center.x(), center.y() ), m_PolyPntsVec[p] );

        if ( inPoly && m_TestType() == vsp::INSIDE )
        {
            return true;
        }
        else if ( inPoly && m_TestType() == vsp::OUTSIDE )
        {
            return false;
        }
    }

    if ( m_TestType() == vsp::OUTSIDE )
    {
        return true;
    }

    return false;
}

//==================================//
// This method updates the polygon points that define the polygon(s) used for the
// point in polygon test used to determine which triangles are inside or outside
// of the subsurface region
//==================================//
void SubSurface::UpdatePolygonPnts()
{
    if ( m_PolyPntsReadyFlag )
    {
        return;
    }

    vector < vector < SSLineSeg > > chainvec;
    BuildLSegChains( m_LVec, chainvec );

    m_PolyPntsVec.clear();
    m_PolyPntsVec.resize( chainvec.size() );

    for ( int i = 0; i < chainvec.size(); i++ )
    {
        m_PolyPntsVec[i].clear();

        vec3d pnt;
        int ls;
        for ( ls = 0; ls < chainvec[i].size(); ls++ )
        {
            pnt = chainvec[i][ls].GetP0();
            m_PolyPntsVec[i].push_back( vec2d( pnt.x(), pnt.y() ) );
        }
        pnt = chainvec[i][ls - 1].GetP1();
        m_PolyPntsVec[i].push_back( vec2d( pnt.x(), pnt.y() ) );

        double du = m_PolyPntsVec[i].back().x() - m_PolyPntsVec[i][0].x();
        if ( du > 1e-3 ) // Close open (in u) polygon
        {
            m_PolyPntsVec[i].push_back( m_PolyPntsVec[i][0] );
        }
    }

    m_PolyPntsReadyFlag = true;
}

bool SubSurface::Subtag( TTri* tri )
{
    vec3d center = tri->ComputeCenterUW();
    return Subtag( center );
}

void SubSurface::PrepareSplitVec()
{
    m_SplitLVec.clear();
    m_FirstSplit = true;
    m_SplitLVec.push_back( m_LVec );
}

//////////////////////////////////////////////////////
//=================== SSLineSeg =====================//
//////////////////////////////////////////////////////

SSLineSeg::SSLineSeg()
{
    m_TestType = vsp::SS_LINE_TEST_GREATER;
}

SSLineSeg::~SSLineSeg()
{
}

bool SSLineSeg::Subtag( const vec3d & center ) const
{
    // Compute cross product of line and first point to center
    vec3d v0c = center - m_P0;
    vec3d line = m_P1 - m_P0;
    vec3d c_prod = cross( line, v0c );

    if ( m_TestType == vsp::SS_LINE_TEST_NONE )
    {
        return false;
    }

    if ( m_TestType == vsp::SS_LINE_TEST_GREATER && c_prod.z() > 0 )
    {
        return true;
    }
    if ( m_TestType == vsp::SS_LINE_TEST_LESS && c_prod.z() < 0 )
    {
        return true;
    }

    return false;
}

bool SSLineSeg::Subtag( TTri* tri ) const
{
    vec3d center = tri->ComputeCenterUW();

    return Subtag( center );
}

void SSLineSeg::Update( Geom *geom, int indx )
{
    if ( indx < 0 )
    {
        // When index == -1, treat as ALL, use Surf 0 for mapping and limits.
        indx = 0;
    }

    double umax = geom->GetUMapMax( indx );
    double wmax = geom->GetWMax( indx );

    const VspSurf* surf = geom->GetMainSurfPtr( indx );
    if ( surf )
    {
        double u0 = surf->InvertUMapping( m_SP0[ 0 ] * umax );
        double u1 = surf->InvertUMapping( m_SP1[ 0 ] * umax );

        // Update none scaled points
        m_P0.set_xyz( u0, m_SP0[ 1 ] * wmax, 0 );
        m_P1.set_xyz( u1, m_SP1[ 1 ] * wmax, 0 );
    }
}

int SSLineSeg::CompNumDrawPnts( const VspSurf* surf, const Geom* geom ) const
{
    if ( !surf || !geom )
    {
        return 0;
    }
    double avg_num_secs = ( double )( surf->GetUMax() + surf->GetWMax() ) / 2.0;
    double avg_tess = ( double )( geom->m_TessU() + geom->m_TessW() ) / 2.0;

    return ( int )( ( avg_num_secs ) * ( avg_tess - 1 ) );
}

void SSLineSeg::Flip()
{
    std::swap( m_SP0, m_SP1 );
    std::swap( m_P0, m_P1 );
}

void SSLineSeg::GetDOPts( const VspSurf* surf, const Geom* geom, vector < vec3d > &pts, int num_pnts ) const
{
    if ( num_pnts < 0 )
    {
        num_pnts = CompNumDrawPnts( surf, geom );
    }

    pts.resize( 2 * num_pnts );

    vec3d pprev = CompPnt( surf, m_P0 );
    vec3d p = pprev;

    vec3d line = m_P1 - m_P0;
    for ( int i = 0 ; i < num_pnts ; i ++ )
    {
        vec3d uw = ( m_P0 + line * ( ( double )i / ( num_pnts - 1 ) ) );
        p = CompPnt( surf, uw );
        pts[2*i] = pprev;
        pts[2*i+1] = p;
        pprev = p;
    }
}

vec3d SSLineSeg::CompPnt( const VspSurf* surf, vec3d uw_pnt ) const
{
    if ( !surf )
    {
        return vec3d();
    }

    double maxu = surf->GetUMax();
    double maxw = surf->GetWMax();

    uw_pnt.v[0] = std::clamp( uw_pnt.v[0], 0.0, maxu );
    uw_pnt.v[1] = std::clamp( uw_pnt.v[1], 0.0, maxw );

    return surf->CompPnt( uw_pnt.x(), uw_pnt.y() );
}

TMesh* SSLineSeg::CreateTMesh() const
{
    TMesh* tmesh = new TMesh();

    AddToTMesh( tmesh );

    return tmesh;
}

void SSLineSeg::AddToTMesh( TMesh* tmesh ) const
{
    double tol = 1.0e-6;

    vec3d line = m_P1 - m_P0;

    vec3d dc = line;
    vec3d dz = vec3d( 0, 0, 2.0 );
    vec3d start = m_P0 + vec3d( 0, 0, -1 );

    int c, cz;

    vector< vector< vec3d > > pnt_mesh;
    pnt_mesh.resize( 2 );
    for ( int i = 0; i < ( int )pnt_mesh.size(); i++ )
    {
        pnt_mesh[i].resize( 2 );
    }

    // Build plane
    for ( c = 0 ; c < 2 ; c++ )
    {
        for ( cz = 0 ; cz < 2 ; cz++ )
        {
            pnt_mesh[c][cz] = start + dc * c + dz * cz;
        }
    }

    // Build triangles on that plane
    int iQuad = 0;
    for ( c = 0 ; c < ( int )pnt_mesh.size() - 1 ; c++ )
    {
        for ( cz = 0 ; cz < ( int )pnt_mesh[c].size() - 1 ; cz ++ )
        {
            vec3d v0, v1, v2, v3, d01, d21, d20, d03, d23, norm;

            v0 = pnt_mesh[c][cz];
            v1 = pnt_mesh[c + 1][cz];
            v2 = pnt_mesh[c + 1][cz + 1];
            v3 = pnt_mesh[c][cz + 1];

            d21 = v2 - v1;
            d01 = v0 - v1;
            d20 = v2 - v0;

            if ( d21.mag() > tol && d01.mag() > tol && d20.mag() > tol )
            {
                norm = cross( d21, d01 );
                norm.normalize();
                tmesh->AddUWTri( v0, v1, v2, norm, iQuad );
            }

            d03 = v0 - v3;
            d23 = v2 - v3;
            if ( d03.mag() > tol && d23.mag() > tol && d20.mag() > tol )
            {
                norm = cross( d03, d23 );
                norm.normalize();
                tmesh->AddUWTri( v0, v2, v3, norm, iQuad );
            }
            iQuad++;
        }
    }
}

//////////////////////////////////////////////////////
//=================== SSLine =====================//
//////////////////////////////////////////////////////

SSLine::SSLine( const string& comp_id, int type ) : SubSurface( comp_id, type )
{
    m_ConstType.Init( "Const_Line_Type", "SubSurface", this, vsp::CONST_U, 0, 1 );

    m_ConstVal.Init( "Const_Line_Value", "SubSurface", this, 0.5, 0, 1 );
    m_ConstVal.SetDescript( "Either the U or V value of the line depending on what constant line type is chosen in [0, 1] basis." );

    m_TestType.Init( "Test_Type", "SubSurface", this, vsp::SS_LINE_TEST_GREATER, vsp::SS_LINE_TEST_GREATER, vsp::SS_LINE_TEST_NONE );
    m_TestType.SetDescript( "Tag surface as being either greater than or less than const value line" );

    m_Val01.Init( "Value_01", "SubSurface", this, true, false, true );
    m_Val01.SetDescript( "The U or V value is specified in [0, 1] basis or [0, N] basis." );

    m_ConstVal0N.Init( "Const_Line_Value0N", "SubSurface", this, 0.5, 0, 1e12 );
    m_ConstVal0N.SetDescript( "Either the U or V value of the line depending on what constant line type is chosen in [0, N] basis." );
}

SSLine::~SSLine()
{
}

void SSLine::Update()
{
    Geom* geom = VehicleMgr.GetVehicle()->FindGeom( m_CompID );
    if ( !geom )
    {
        return;
    }

    m_LVec.resize( 1 );

    int indx = m_MainSurfIndx();

    if ( indx == -1 )
    {
        // When index == -1, treat as ALL, use Surf 0 for mapping and limits.
        indx = 0;
    }

    // Using m_LVec[0] since SSLine should always only have one line segment
    // Update SSegLine points based on current values
    if ( m_ConstType() == vsp::CONST_U )
    {
        double umax = geom->GetMainUMapMax( indx );

        if ( m_Val01.Get() ) // Use 01 basis
        {
            m_ConstVal0N.Set( m_ConstVal() * umax );
        }
        else
        {
            double val = std::clamp( m_ConstVal0N(), 0.0, umax );
            m_ConstVal0N.Set( val );
            m_ConstVal.Set( val / umax );
        }

        m_LVec[0].SetSP0( vec3d( m_ConstVal(), 1, 0 ) );
        m_LVec[0].SetSP1( vec3d( m_ConstVal(), 0, 0 ) );
    }
    else if ( m_ConstType() == vsp::CONST_W )
    {
        double wmax = geom->GetMainWMax( indx );

        if ( m_Val01.Get() ) // Use 01 basis
        {
            m_ConstVal0N.Set( m_ConstVal() * wmax );
        }
        else
        {
            double val = std::clamp( m_ConstVal0N(), 0.0, wmax );
            m_ConstVal.Set( val / wmax );
        }

        m_LVec[0].SetSP0( vec3d( 0, m_ConstVal(), 0 ) );
        m_LVec[0].SetSP1( vec3d( 1, m_ConstVal(), 0 ) );
    }

    m_LVec[0].m_TestType = m_TestType();

    SubSurface::Update();
}

int SSLine::CompNumDrawPnts( Geom* geom )
{
    int indx = m_MainSurfIndx();

    if ( indx == -1 )
    {
        // When index == -1, treat as ALL, use Surf 0 for mapping and limits.
        indx = 0;
    }

    if ( m_ConstType() == vsp::CONST_W )
    {
        return ( int )( geom->GetMainUMax( indx ) * ( geom->m_TessU() - 2 ) );
    }
    else if ( m_ConstType() == vsp::CONST_U )
    {
        return ( int )( geom->GetMainWMax( indx ) * ( geom->m_TessW() - 4 ) );
    }

    return -1;
}

bool SSLine::Subtag( TTri* tri )
{
    return m_LVec[0].Subtag( tri );
}

bool SSLine::Subtag( const vec3d & center )
{
    return m_LVec[0].Subtag( center );
}

//////////////////////////////////////////////////////
//=================== SSSquare =====================//
//////////////////////////////////////////////////////

//===== Constructor =====//
SSRectangle::SSRectangle( const string& comp_id, int type ) : SubSurface( comp_id, type )
{
    m_CenterU.Init( "Center_U", "SS_Rectangle", this, 0.5, 0, 1 );
    m_CenterU.SetDescript( "Defines the U location of the rectangle center" );
    m_CenterW.Init( "Center_W", "SS_Rectangle", this, 0.5, 0, 1 );
    m_CenterW.SetDescript( "Defines the W location of the rectangle center" );
    m_ULength.Init( "U_Length", "SS_Rectangle", this, .2, 0, 1 );
    m_ULength.SetDescript( "Defines length of rectangle in U direction before rotation" );
    m_WLength.Init( "W_Length", "SS_Rectangle", this, .2, 0, 1 );
    m_WLength.SetDescript( "Defines length of rectangle in W direction before rotation" );
    m_Theta.Init( "Theta", "SS_Rectangle", this, 0, -90, 90 );
    m_Theta.SetDescript( "Defines angle in degrees from U axis to rotate the rectangle" );
    m_TestType.Init( "Test_Type", "SS_Rectangle", this, vsp::INSIDE, vsp::INSIDE, vsp::NONE );
    m_TestType.SetDescript( "Determines whether or not the inside or outside of the region is tagged" );


}

//===== Destructor =====//
SSRectangle::~SSRectangle()
{
}

void SSRectangle::Update()
{
    Geom* geom = VehicleMgr.GetVehicle()->FindGeom( m_CompID );
    if ( !geom )
    {
        return;
    }

    m_LVec.resize(4);

    vec3d center;
    vector< vec3d > pntVec;

    center = vec3d( m_CenterU(), m_CenterW(), 0 );

    // Rotation Matrix
    Matrix4d transMat1, transMat2;
    Matrix4d rotMat;
    rotMat.loadIdentity();
    rotMat.rotateZ( m_Theta() );
    transMat1.loadIdentity();
    transMat1.translatef( center.x() * -1, center.y() * -1, 0 );
    transMat2.loadIdentity();
    transMat2.translatef( center.x(), center.y(), 0 );

    // Make points in counter clockwise fashion;
    pntVec.resize( 5 );
    pntVec[0] = center + vec3d( m_ULength(), m_WLength(), 0 ) * -0.5;
    pntVec[1] = center + vec3d( m_ULength(), -1.0 * m_WLength(), 0 ) * 0.5;
    pntVec[2] = center + vec3d( m_ULength(), m_WLength(), 0 ) * 0.5;
    pntVec[3] = center + vec3d( -1.0 * m_ULength(), m_WLength(), 0 ) * 0.5;
    pntVec[4] = pntVec[0];

    // Apply transformations
    for ( int i = 0; i < 5 ; i++ )
    {
        pntVec[i] = transMat2.xform( rotMat.xform( transMat1.xform( pntVec[i] ) ) );
    }

    int pind = 0;

    for ( int i = 0 ; i < 4; i++ )
    {
        m_LVec[i].SetSP0( pntVec[pind] );
        pind++;
        m_LVec[i].SetSP1( pntVec[pind] );
    }

    SubSurface::Update();
}

//////////////////////////////////////////////////////
//=================== SSEllipse =====================//
//////////////////////////////////////////////////////

//====== Constructor =====//
SSEllipse::SSEllipse( const string& comp_id, int type ) : SubSurface( comp_id, type )
{
    m_CenterU.Init( "Center_U", "SS_Ellipse", this, 0.5, 0, 1 );
    m_CenterU.SetDescript( "Defines the U location of the ellipse center" );
    m_CenterW.Init( "Center_W", "SS_Ellipse", this, 0.5, 0, 1 );
    m_CenterW.SetDescript( "Defines the W location of the ellipse center" );
    m_ULength.Init( "U_Length", "SS_Ellipse", this, 0.2, 0, 1 );
    m_ULength.SetDescript( "Length of ellipse in the u direction" );
    m_WLength.Init( "W_Length", "SS_Ellipse", this, 0.2, 0, 1 );
    m_WLength.SetDescript( "Length of ellipse in the w direction" );
    m_Theta.Init( "Theta", "SS_Ellipse", this, 0, -90, 90 );
    m_Theta.SetDescript( "Defines angle in degrees from U axis to rotate the rectangle" );
    m_Tess.Init( "Tess_Num", "SS_Ellipse", this, 15, 3, 1000 );
    m_Tess.SetDescript( " Number of points to discretize curve" );
    m_TestType.Init( "Test_Type", "SS_Ellipse", this, vsp::INSIDE, vsp::INSIDE, vsp::NONE );
    m_TestType.SetDescript( "Determines whether or not the inside or outside of the region is tagged" );

    m_PolyFlag = false;
}

//===== Destructor =====//
SSEllipse::~SSEllipse()
{

}

// Main Update Routine
void SSEllipse::Update()
{
    Geom* geom = VehicleMgr.GetVehicle()->FindGeom( m_CompID );
    if ( !geom )
    {
        return;
    }

    unsigned int num_pnts = m_Tess();
    m_LVec.resize( num_pnts );

    vec3d center;

    center = vec3d( m_CenterU(), m_CenterW(), 0 );

    // Rotation Matrix
    Matrix4d transMat1, transMat2;
    Matrix4d rotMat;
    rotMat.loadIdentity();
    rotMat.rotateZ( m_Theta() );
    transMat1.loadIdentity();
    transMat1.translatef( center.x() * -1, center.y() * -1, 0 );
    transMat2.loadIdentity();
    transMat2.translatef( center.x(), center.y(), 0 );

    double a = m_ULength() / 2;
    double b = m_WLength() / 2;
    for ( int i = 0 ; i < num_pnts ; i++ )
    {
        double p0 = 2 * M_PI * ( double )i / num_pnts;
        double p1 = 2 * M_PI * ( double )( i + 1 ) / num_pnts;
        vec3d pnt = vec3d();
        pnt.set_xyz( a * cos( p0 ) + m_CenterU(), b * sin( p0 ) + m_CenterW(), 0 );
        pnt = transMat2.xform( rotMat.xform( transMat1.xform( pnt ) ) );
        m_LVec[i].SetSP0( pnt );
        pnt.set_xyz( a * cos( p1 ) + m_CenterU(), b * sin( p1 ) + m_CenterW(), 0 );
        pnt = transMat2.xform( rotMat.xform( transMat1.xform( pnt ) ) );
        m_LVec[i].SetSP1( pnt );
    }

    SubSurface::Update();

}

//////////////////////////////////////////////////////
//=================== SSXSecCurve =====================//
//////////////////////////////////////////////////////

//====== Constructor =====//
SSXSecCurve::SSXSecCurve( const string& comp_id, int type, int curve_type ) : SubSurface( comp_id, type )
{
    m_CenterU.Init( "Center_U", "SS_XsecCurve", this, 0.5, 0, 1 );
    m_CenterU.SetDescript( "Defines the U location of the curve center" );
    m_CenterW.Init( "Center_W", "SS_XsecCurve", this, 0.5, 0, 1 );
    m_CenterW.SetDescript( "Defines the W location of the curve center" );


    m_Tess.Init( "Tess_Num", "SS_XsecCurve", this, 15, 3, 1000 );
    m_Tess.SetDescript( "Number of points to discretize curve" );

    m_TestType.Init( "Test_Type", "SS_XsecCurve", this, vsp::INSIDE, vsp::INSIDE, vsp::NONE );
    m_TestType.SetDescript( "Determines whether or not the inside or outside of the region is tagged" );

    m_PolyFlag = false;

    m_XSCurve = nullptr;
    SetXSecCurveType( curve_type );
}

//===== Destructor =====//
SSXSecCurve::~SSXSecCurve()
{
    delete m_XSCurve;
}

void SSXSecCurve::Scale( double currentScale )
{
    // The sub-surface's cross-section curve carries this sub-surface's dimensional shape
    // (width, height, ...); scaling it scales the sub-surface region.
    if ( m_XSCurve )
    {
        m_XSCurve->SetScale( currentScale );
    }
}

// Main Update Routine
void SSXSecCurve::Update()
{
    Geom* geom = VehicleMgr.GetVehicle()->FindGeom( m_CompID );
    if ( !geom )
    {
        return;
    }

    if ( !m_XSCurve )
    {
        return;
    }

    m_XSCurve->SetSkipCurveMods( true );

    m_XSCurve->Update();

    double w = m_XSCurve->GetWidth();

    VspCurve crv = m_XSCurve->GetCurve();

    Matrix4d mat;
    mat.translatef( -w * 0.5, 0, 0 ); // Move center of XSecCurve to origin
    mat.translatef( m_CenterU(), m_CenterW(), 0 ); // Translate as desired.

    crv.Transform( mat );

    vector< vec3d > pts;
    vector< double > uout;
    crv.TessCornerAdapt( pts, uout, 1e-1, 0.01, 5 );

    unsigned int num_pnts = pts.size();
    if ( num_pnts > 2 )
    {
        m_LVec.resize( num_pnts - 1 );

        for ( int i = 0 ; i < num_pnts - 1; i++ )
        {
            m_LVec[ i ].SetSP0( pts[ i ] );
            m_LVec[ i ].SetSP1( pts[ i + 1 ] );
        }
    }

    SubSurface::Update();
}

void SSXSecCurve::SetXSecCurveType( int type )
{
    double w = 1;
    double h = 1;

    XSecCurve *oldXSCurve = m_XSCurve;

    if ( m_XSCurve )
    {
        if ( type == m_XSCurve->GetType() )
        {
            return;
        }

        w = m_XSCurve->GetWidth();
        h = m_XSCurve->GetHeight();
    }

    m_XSCurve = XSecSurf::CreateXSecCurve( type ) ;

    if ( m_XSCurve )
    {
        m_XSCurve->SetParentContainer( m_ID );

        if ( oldXSCurve )
        {
            m_XSCurve->CopyFrom( oldXSCurve );
            m_XSCurve->DeleteAttributes();
            m_XSCurve->TakeIdentityOf( oldXSCurve );
            delete oldXSCurve;
        }

        m_XSCurve->SetWidthHeight( w, h );
    }
    else  // Failed to create new curve, revert to saved.
    {
        m_XSCurve = oldXSCurve;
    }

    NumberCurve();

    if ( m_XSCurve )
    {
        Parm* width_parm = ParmMgr.FindParm( m_XSCurve->GetWidthParmID() );
        if ( width_parm )
        {
            width_parm->SetLowerUpperLimits( 0, 1 );
        }
        Parm* height_parm = ParmMgr.FindParm( m_XSCurve->GetHeightParmID() );
        if ( height_parm )
        {
            height_parm->SetLowerUpperLimits( 0, 1 );
        }
    }

    Update();
}

void SSXSecCurve::CopyXSecCurve()
{
    Vehicle * veh = VehicleMgr.GetVehicle();

    if ( !veh)
    {
        return;
    }

    veh->SaveXSecCurve( m_XSCurve );
}

void SSXSecCurve::PasteXSecCurve()
{
    Vehicle * veh = VehicleMgr.GetVehicle();

    if ( !veh )
    {
        return;
    }

    XSecCurve* source = veh->GetXSecCurveToPaste();
    if ( source )
    {
        if ( source->GetType() != m_XSCurve->GetType() )
        {
            SetXSecCurveType( source->GetType() );
        }
        m_XSCurve->CopyFrom( source );
    }

    Update();
}

//==== Encode XML ====//
xmlNodePtr SSXSecCurve::EncodeXml(  xmlNodePtr & node  )
{
    SubSurface::EncodeXml( node );

    xmlNodePtr xscrv_node = xmlNewChild( node, NULL, BAD_CAST "XSecCurve", NULL );
    if ( xscrv_node )
    {
        m_XSCurve->EncodeXml( xscrv_node );
    }

    return xscrv_node;
}

//==== Decode XML ====//
xmlNodePtr SSXSecCurve::DecodeXml(  xmlNodePtr & node  )
{
    SubSurface::DecodeXml( node );

    xmlNodePtr xscrv_node = XmlUtil::GetNode( node, "XSecCurve", 0 );
    if ( xscrv_node )
    {

        xmlNodePtr xscrv_node2 = XmlUtil::GetNode( xscrv_node, "XSecCurve", 0 );
        if ( xscrv_node2 )
        {

            int xsc_type = XmlUtil::FindInt( xscrv_node2, "Type", vsp::XS_CIRCLE );

            if ( m_XSCurve )
            {
                if ( m_XSCurve->GetType() != xsc_type )
                {
                    delete m_XSCurve;

                    m_XSCurve = XSecSurf::CreateXSecCurve( xsc_type );
                    m_XSCurve->SetParentContainer( m_ID );
                    NumberCurve();
                }
            }
        }

        if ( m_XSCurve )
        {
            m_XSCurve->DecodeXml( xscrv_node );
        }
    }
    return xscrv_node;
}

void SSXSecCurve::SetGroupDisplaySuffix( int num )
{
    SubSurface::SetGroupDisplaySuffix( num );
    NumberCurve();
}

void SSXSecCurve::SetGroupDisplaySuffixes( unordered_map< string, int > & group_count )
{
    SubSurface::SetGroupDisplaySuffixes( group_count );
    NumberCurve();
}

void SSXSecCurve::NumberCurve()
{
    if ( m_XSCurve )
    {
        m_XSCurve->SetGroupDisplayPrefix( "SS_" );
        m_XSCurve->SetGroupDisplaySuffix( m_CenterU.GetGroupDisplaySuffix() );
    }
}

EditCurveXSec* SSXSecCurve::ConvertToEdit()
{
    EditCurveXSec* xscrv_ptr = m_XSCurve->ConvertToEdit();

    if ( xscrv_ptr && xscrv_ptr != m_XSCurve )
    {
        xscrv_ptr->DeleteAttributes();
        xscrv_ptr->TakeIdentityOf( m_XSCurve );
        delete m_XSCurve;

        m_XSCurve = xscrv_ptr;
        m_XSCurve->SetParentContainer( m_ID );
        NumberCurve();
    }

    return xscrv_ptr;
}

//==== Change IDs =====//
void SSXSecCurve::ChangeID( const string &id )
{
    SubSurface::ChangeID( id );
    if ( m_XSCurve )
    {
        m_XSCurve->SetParentContainer( GetID() );
    }
}

//////////////////////////////////////////////////////
//=================== SSIntersect =====================//
//////////////////////////////////////////////////////

//====== Constructor =====//
// The edit curve an intersection is drawn with, from the start, so none is replaced by it
SSIntersect::SSIntersect( const string& comp_id, int type ) : SSXSecCurve( comp_id, type, vsp::XS_EDIT_CURVE )
{
    m_NCurves.Init( "NCurves", "SS_Intersect", this, 0, 0, 100 );
    m_NCurves.SetDescript( "Number of intersection curves" );

    m_ICurve.Init( "ICurve", "SS_Intersect", this, 0, 0, 100 );
    m_ICurve.SetDescript( "Index of intersection curve to represent" );
}

//===== Destructor =====//
SSIntersect::~SSIntersect()
{

}

void SSIntersect::Intersect()
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    if ( !veh )
    {
        return;
    }

    Geom *geom = veh->FindGeom( m_CompID );
    Geom *igeom = veh->FindGeom( m_IntersectID );

    if ( !geom || !igeom )
    {
        return;
    }

    int isurf = m_MainSurfIndx();
    if ( isurf == -1 )
    {
        // When index == -1, treat as ALL, use Surf 0 orientation.
        isurf = 0;
    }

    vector < TMesh* > comptmv = geom->CreateTMeshVec( false );
    vector < TMesh* > inttmv = igeom->CreateTMeshVec( false );
    SetModelLenToBox( comptmv, inttmv );

    vector < vector < vec3d > > uwchains;

    if ( !comptmv.empty() && !inttmv.empty() )
    {
        TMesh *comptm = nullptr;

        for ( int i = 0; i < ( int )comptmv.size(); i++ )
        {
            if ( comptmv[i]->m_SurfNum == isurf )
            {
                comptm = comptmv[i];
                break;
            }
        }

        TMesh *inttm = inttmv[0];

        if ( comptm && inttm )
        {
            vector < vector < TEdge* > > echainvec;
            // Perform CSG based intersection and chain extraction into echainvec.
            FindISectChains( comptm, inttm, echainvec );

            // Copy chain UW values into uwchains.
            uwchains.resize( echainvec.size() );
            for ( int ichain = 0; ichain < echainvec.size(); ichain++ )
            {
                uwchains[ ichain ].resize( echainvec[ ichain ].size() + 1 );
                int iedge = 0;
                for ( ; iedge < echainvec[ ichain ].size(); iedge++ )
                {
                    uwchains[ ichain ][ iedge ] = echainvec[ ichain ][ iedge ]->m_N0->m_UWPnt;
                }
                uwchains[ ichain ][ iedge ] = echainvec[ ichain ][ iedge - 1 ]->m_N1->m_UWPnt;
            }
        }
    }

    m_NCurves.Set( uwchains.size() );

    if ( m_ICurve() >= m_NCurves() )
    {
        m_ICurve.Set( 0 );
    }
    m_ICurve.SetUpperLimit( std::max( m_NCurves() - 1.0, 0.0 ) );

    // Set subsurface from chain
    if ( uwchains.size() > m_ICurve() )
    {
        SetFromUWChain( uwchains[ m_ICurve() ] );
    }

    // Clean up meshes including chain edges
    DeleteTMeshVec( comptmv );
    DeleteTMeshVec( inttmv );
}

// An earlier way of making an intersection subsurface, working from the Bezier surfaces rather than
// from a discrete mesh.  It worked; the discrete path was taken instead.  Kept for reference.
//
// vsp::LimitedIntersectSurfaces was only ever in the API so that this could reach it, which is a
// layering violation, and it has since been taken back out.  Reviving this wants that call put back
// or replaced with a direct one to SurfaceIntersectionMgr.
//
// void SSIntersect::IntersectBezier()
// {
//     vector < vector < vec3d > > ptchains;
//     vector < vector < vec3d > > uwchains;
//
//     vsp::LimitedIntersectSurfaces( { m_CompID, m_IntersectID }, ptchains, uwchains );
//
//     m_NCurves.Set( uwchains.size() );
//
//     if ( m_ICurve() >= m_NCurves() )
//     {
//         m_ICurve.Set( 0 );
//     }
//
//     // Set subsurface from chain
//     if ( uwchains.size() > m_ICurve() )
//     {
//         SetFromUWChain( uwchains[ m_ICurve() ] );
//     }
// }

void SSIntersect::SetFromUWChain( vector < vec3d > uwchain )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    if ( !veh )
    {
        return;
    }

    Geom *geom = veh->FindGeom( m_CompID );

    if ( !geom )
    {
        return;
    }

    int isurf = m_MainSurfIndx();
    if ( isurf == -1 )
    {
        // When index == -1, treat as ALL, use Surf 0 orientation.
        isurf = 0;
    }

    double uscale = geom->GetUMax( isurf );
    double wscale = geom->GetWMax( isurf );

    vector < double > dyvec( uwchain.size(), 0.0 );
    double dy = 0;
    for ( int i = 1 ; i < uwchain.size(); i++ )
    {
        if ( std::abs( uwchain[i].y() - uwchain[i-1].y() ) > wscale / 2 )
        {
            if ( uwchain[i].y() > uwchain[i-1].y() )
            {
                dy -= wscale;
            }
            else
            {
                dy += wscale;
            }
        }
        dyvec[i] = dy;
    }

    for ( int i = 0 ; i < uwchain.size(); i++ )
    {
        uwchain[i].set_y( uwchain[i].y() + dyvec[i] );
    }

    double umin = 1e6, umax = -1e-6, wmin = 1e6, wmax = -1e-6;
    for ( int i = 0 ; i < uwchain.size(); i++ )
    {
        if ( umin > uwchain[i].x() ) umin = uwchain[i].x();
        if ( umax < uwchain[i].x() ) umax = uwchain[i].x();
        if ( wmin > uwchain[i].y() ) wmin = uwchain[i].y();
        if ( wmax < uwchain[i].y() ) wmax = uwchain[i].y();
    }
    double umid = ( umin + umax ) * 0.5;
    double wmid = ( wmin + wmax ) * 0.5;
    double uWidth = umax - umin;
    double wWidth = wmax - wmin;

    if ( uWidth < 1e-6 )
    {
        uWidth = 1.0;
    }
    if ( wWidth < 1e-6 )
    {
        wWidth = 1.0;
    }

    double s = 0;
    vector < double > svec;
    vector < double > rvec( uwchain.size(), 0 );
    for ( int i = 0 ; i < uwchain.size() - 1; i++ )
    {
        svec.push_back( s );
        double ds = ( uwchain[i + 1] - uwchain[i] ).mag();
        s += ds;
    }
    svec.push_back( s );

    vector < vec3d > uw( uwchain.size() );
    for ( int i = 0 ; i < uwchain.size(); i++ )
    {
        uw[i].set_xyz( ( uwchain[i].x() - umid ) / uWidth, ( uwchain[i].y() - wmid ) / wWidth, 0 );
        svec[i] /= s;
    }

    double duw = dist ( uwchain[0], uwchain.back() );

    bool closed = true;
    if ( duw > 1e-3 )
    {
        closed = false;
    }

    SetXSecCurveType( vsp::XS_EDIT_CURVE );

    EditCurveXSec* xscrv_ptr = dynamic_cast < EditCurveXSec * > ( m_XSCurve );

    if ( xscrv_ptr )
    {
        xscrv_ptr->m_SymType.Set( vsp::SYM_NONE );
        xscrv_ptr->m_CurveType = vsp::LINEAR;

        xscrv_ptr->m_CloseFlag = closed;

        // Transfer width and height parm values
        xscrv_ptr->SetWidthHeight( uWidth / uscale, wWidth / wscale );

        m_CenterU.Set( umid / uscale );
        m_CenterW.Set( clampCyclic( wmid / wscale, 0.0, 1.0 ) );

        // Set Bezier control points
        xscrv_ptr->SetPntVecs( svec, uw, rvec );

    }

}

//==== Encode XML ====//
xmlNodePtr SSIntersect::EncodeXml(  xmlNodePtr & node  )
{
    xmlNodePtr xscrv_node = SSXSecCurve::EncodeXml( node );

    XmlUtil::AddStringNode( node, "IntersectID", m_IntersectID );

    return xscrv_node;
}

//==== Decode XML ====//
xmlNodePtr SSIntersect::DecodeXml(  xmlNodePtr & node  )
{
    xmlNodePtr xscrv_node = SSXSecCurve::DecodeXml( node );

    m_IntersectID = IDMgr.RemapRefID( XmlUtil::FindString( node, "IntersectID", m_IntersectID ) );

    return xscrv_node;
}

//////////////////////////////////////////////////////
//=================== SSControlSurface =====================//
//////////////////////////////////////////////////////

SSControlSurf::SSControlSurf( const string& compID, int type ) : SubSurface( compID, type )
{
    m_Tess.Init( "Tess_Num", "SS_Control", this, 15, 1, 1000 );
    m_Tess.SetDescript( " Number of points to discretize edges" );

    m_StartLenFrac.Init( "Length_C_Start", "SS_Control", this, 0.25, 0, 1 );
    m_StartLenFrac.SetDescript( "Specifies control surface width as fraction of chord" );

    m_EndLenFrac.Init( "Length_C_End", "SS_Control", this, 0.25, 0, 1 );
    m_EndLenFrac.SetDescript( "Specifies control surface width as fraction of chord" );

    m_StartLength.Init( "Length_Start", "SS_Control", this, 1.0, 0, 1e12 );
    m_StartLength.SetDescript( "Control surface width." );

    m_EndLength.Init( "Length_End", "SS_Control", this, 1.0, 0, 1e12 );
    m_EndLength.SetDescript( "Control surface width." );

    m_AbsRelFlag.Init( "Abs_Rel_Flag", "SS_Control", this, vsp::REL, vsp::ABS, vsp::REL );
    m_AbsRelFlag.SetDescript( "Specify control surface with absolute or relative parameter." );

    m_UStart.Init( "UStart", "SS_Control", this, 0.4, 0, 1 );
    m_UStart.SetDescript( "The U starting location of the control surface" );

    m_UEnd.Init( "UEnd", "SS_Control", this, 0.6, 0, 1 );
    m_UEnd.SetDescript( "The U ending location of the control surface" );

    m_EtaStart.Init( "EtaStart", "SS_Control", this, 0.4, 0, 1 );
    m_EtaStart.SetDescript( "The eta starting location of the control surface" );

    m_EtaEnd.Init( "EtaEnd", "SS_Control", this, 0.6, 0, 1 );
    m_EtaEnd.SetDescript( "The eta ending location of the control surface" );

    m_EtaFlag.Init( "EtaFlag", "SS_Control", this, false, 0, 1 );
    m_EtaFlag.SetDescript( "Use eta (true) or u (false) for spanwise coordinate." );

    m_TestType.Init( "Test_Type", "SS_Control", this, vsp::INSIDE, vsp::INSIDE, vsp::NONE );
    m_TestType.SetDescript( "Determines whether or not the inside or outside of the region is tagged" );

    m_SurfType.Init( "Surf_Type", "SS_Control", this, vsp::SS_CONTROL_BOTH_SURF, vsp::SS_CONTROL_UPPER_SURF, vsp::SS_CONTROL_BOTH_SURF );
    m_SurfType.SetDescript( "Flag to determine whether the control surface is on the upper,lower, or both surface(s) of the wing" );

    m_ConstFlag.Init( "SE_Const_Flag", "SS_Control", this, true, 0, 1 );
    m_ConstFlag.SetDescript( "Control surface start/end parameters equal." );

    m_LEFlag.Init( "LE_Flag", "SS_Control", this, false, 0, 1 );
    m_LEFlag.SetDescript( "Flag to determine whether control surface is on the leading/trailing edge." );

    m_StartAngle.Init( "StartAngle", "SS_Control", this, 90, 0, 180 );
    m_StartAngle.SetDescript( "Angle that control surface start meets leading/trailing edge." );

    m_EndAngle.Init( "EndAngle", "SS_Control", this, 90, 0, 180 );
    m_EndAngle.SetDescript( "Angle that control surface end meets leading/trailing edge." );

    m_StartAngleFlag.Init( "StartAngleFlag", "SS_Control", this, false, 0, 1 );
    m_StartAngleFlag.SetDescript( "Flag to determine whether to set control surface start angle." );

    m_EndAngleFlag.Init( "EndAngleFlag", "SS_Control", this, false, 0, 1 );
    m_EndAngleFlag.SetDescript( "Flag to determine whether to set control surface end angle." );

    m_SameAngleFlag.Init( "SameAngleFlag", "SS_Control", this, true, 0, 1 );
    m_SameAngleFlag.SetDescript( "Flag to set control surface start/end angles equal." );

    m_PolyFlag = false;
}

//==== Destructor ====//
SSControlSurf::~SSControlSurf()
{

}

void SSControlSurf::Scale( double currentScale )
{
    // Absolute control-surface chord distances (authoritative when m_AbsRelFlag selects absolute
    // lengths; the fractional m_StartLenFrac / m_EndLenFrac Parms are dimensionless and untouched).
    m_StartLength.Set( m_StartLength() * currentScale );
    m_EndLength.Set( m_EndLength() * currentScale );
}

bool SSControlSurf::IsValidParent( Geom* geom )
{
    if ( !geom )
    {
        return false;
    }

    Geom* behavior = geom->GetBehaviorGeom();
    if ( dynamic_cast< WingGeom* > ( behavior ) || dynamic_cast< PropGeom* > ( behavior ) )
    {
        return true;
    }

    // A Custom Geom or a component built in C++ with a surface skinned as a wing.
    if ( dynamic_cast< XSecSurfGeom* > ( behavior ) )
    {
        for ( int i = 0; i < behavior->GetNumMainSurfs(); i++ )
        {
            const VspSurf* surf = behavior->GetMainSurfPtr( i );
            if ( surf && surf->GetSurfType() == vsp::WING_SURF && surf->IsMagicVParm() )
            {
                return true;
            }
        }
    }
    return false;
}

//==== Update Method ===//
void SSControlSurf::Update()
{
    m_StartLength.Activate();
    m_EndLength.Activate();

    m_StartLenFrac.Activate();
    m_EndLenFrac.Activate();

    // Build Control Surface as a rectangle with the points counter clockwise

    vec3d c_uws_upper, c_uws_lower, c_uwe_upper, c_uwe_lower;

    vec3d c_uwm_upper, c_uwm_lower;

    vec3d c_uws1_upper, c_uws1_lower, c_uwe1_upper, c_uwe1_lower;
    vec3d c_uw1_upper, c_uw1_lower;
    vec3d c_uws2_upper, c_uws2_lower, c_uwe2_upper, c_uwe2_lower;
    vec3d c_uw2_upper, c_uw2_lower;

    Geom* geom = VehicleMgr.GetVehicle()->FindGeom( m_CompID );
    if ( !geom ) { return; }

    if ( !IsValidParent( geom ) )
    {
        m_UWStart01.clear();
        m_UWEnd01.clear();
        m_UWStart.clear();
        m_UWEnd.clear();
        m_LVec.clear();
        m_SepIndex = 0;
        SubSurface::Update();
        return;
    }

    // The main surface the control surface is built on; with -1, on every one, it is built on the first.
    int isurf = m_MainSurfIndx();
    if ( isurf < 0 || isurf >= geom->GetNumMainSurfs() )
    {
        isurf = 0;
    }

    double umax = geom->GetUMax( isurf );

    // Eta is converted by the wing shown; the subsurface may be on a Clone of it.
    if ( WingGeom * behavior_wing = dynamic_cast< WingGeom* > ( geom->GetBehaviorGeom() ) )
    {
        if ( m_EtaFlag() )
        {
            m_UStart = behavior_wing->EtatoU( m_EtaStart() ) / umax;
            m_UEnd = behavior_wing->EtatoU( m_EtaEnd() ) / umax;
        }
        else
        {
            m_EtaStart = behavior_wing->UtoEta( m_UStart() * umax );
            m_EtaEnd = behavior_wing->UtoEta( m_UEnd() * umax );
        }
    }
    else if ( PropGeom * behavior_prop = dynamic_cast< PropGeom* > ( geom->GetBehaviorGeom() ) )
    {
        m_EtaStart.SetLowerLimit( behavior_prop->GetR0() );
        if ( m_EtaFlag() )
        {
            m_UStart = behavior_prop->EtatoU( m_EtaStart() ) / umax;
            m_UEnd = behavior_prop->EtatoU( m_EtaEnd() ) / umax;
        }
        else
        {
            m_EtaStart = behavior_prop->UtoEta( m_UStart() * umax );
            m_EtaEnd = behavior_prop->UtoEta( m_UEnd() * umax );
        }
    }

    const VspSurf* surf = geom->GetMainSurfPtr( isurf );
    if ( !surf ) { return; }

    m_UWStart01.clear();
    m_UWEnd01.clear();

    VspCurve startcrv;
    surf->GetU01ConstCurve( startcrv, m_UStart() );

    piecewise_curve_type c = startcrv.GetCurve();

    double vmin = c.get_parameter_min(); // Really must be 0.0
    double vmax = c.get_parameter_max(); // Really should be 4.0

    double umin = 0.0;
    double ucs = m_UStart() * umax;

    double vle = ( vmin + vmax ) * 0.5;

    double vtelow = vmin + TMAGIC;
    double vteup = vmax - TMAGIC;
    double vlelow = vle - TMAGIC;
    double vleup = vle + TMAGIC;

    curve_point_type te, le;
    te = c.f( vmin );
    le = c.f( vle );

    double chord, d;
    chord = dist( vec3d( le ), vec3d(te ) );

    if ( m_AbsRelFlag() == vsp::REL )
    {
        d = chord * m_StartLenFrac();
        m_StartLength.Set( d );
    }
    else
    {
        d = m_StartLength();
        m_StartLenFrac.Set( d / chord );
    }

    if ( m_ConstFlag.Get() )
    {
        if ( m_AbsRelFlag() == vsp::REL )
        {
            m_EndLenFrac.Set( d / chord );
        }
        else
        {
            m_EndLength.Set( d );
        }
    }

    if ( m_SameAngleFlag() && m_EndAngleFlag() && m_StartAngleFlag() )
    {
        m_EndAngle = m_StartAngle();
    }

    curve_point_type telow, teup;
    telow = c.f( vtelow );
    teup = c.f( vteup );

    curve_point_type lelow, leup;
    lelow = c.f( vlelow );
    leup = c.f( vleup );

    double u, v;

    if ( m_SurfType() != vsp::SS_CONTROL_LOWER_SURF )
    {
        if ( !m_LEFlag() )
        {
            if ( m_StartAngleFlag() )
            {
                vec3d udir = surf->CompTanU( ucs, vteup );
                vec3d vdir;
                vdir = ( le - te ) / 2.0; // reverse direction
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, m_StartAngle() * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( teup ), udir, d, m_StartAngle() * M_PI / 180.0, ucs + du, vteup - dv ); // reverse v
                c_uws_upper = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( teup ), udir, d / 3.0, m_StartAngle() * M_PI / 180.0, ucs + du / 3.0, vteup - dv / 3.0 ); // reverse v
                c_uws1_upper = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( teup ), udir, 2.0 * d / 3.0, m_StartAngle() * M_PI / 180.0, ucs + 2.0 * du / 3.0, vteup - 2.0 * dv / 3.0 ); // reverse v
                c_uws2_upper = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, cup, teup, d );
                c_uws_upper = vec3d( m_UStart(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, cup, teup, d / 3.0 );
                c_uws1_upper = vec3d( m_UStart(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, cup, teup, 2.0 * d / 3.0 );
                c_uws2_upper = vec3d( m_UStart(), v / vmax, 0 );
            }
        }
        else
        {
            if ( m_StartAngleFlag() )
            {
                vec3d udir = surf->CompTanU( ucs, vleup );
                vec3d vdir;
                vdir = ( te - le ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, m_StartAngle() * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( leup ), udir, d, m_StartAngle() * M_PI / 180.0, ucs + du, vleup + dv );
                c_uws_upper = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( leup ), udir, d / 3.0, m_StartAngle() * M_PI / 180.0, ucs + du / 3.0, vleup + dv / 3.0 );
                c_uws1_upper = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( leup ), udir, 2.0 * d / 3.0, m_StartAngle() * M_PI / 180.0, ucs + 2.0 * du / 3.0, vleup + 2.0 * dv / 3.0 );
                c_uws2_upper = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, cup, leup, d );
                c_uws_upper = vec3d( m_UStart(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, cup, leup, d / 3.0 );
                c_uws1_upper = vec3d( m_UStart(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, cup, leup, 2.0 * d / 3.0 );
                c_uws2_upper = vec3d( m_UStart(), v / vmax, 0 );
            }
        }
        m_UWStart01.push_back( c_uws_upper );
    }

    if ( m_SurfType() != vsp::SS_CONTROL_UPPER_SURF )
    {
        if ( !m_LEFlag() )
        {
            if ( m_StartAngleFlag() )
            {
                vec3d udir = surf->CompTanU( ucs, vtelow );
                vec3d vdir;
                vdir = ( le - te ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, m_StartAngle() * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( telow ), udir, d, m_StartAngle() * M_PI / 180.0, ucs + du, vtelow + dv );
                c_uws_lower = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( telow ), udir, d / 3.0, m_StartAngle() * M_PI / 180.0, ucs + du / 3.0, vtelow + dv / 3.0 );
                c_uws1_lower = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( telow ), udir, 2.0 * d / 3.0, m_StartAngle() * M_PI / 180.0, ucs + 2.0 * du / 3.0, vtelow + 2.0 * dv / 3.0 );
                c_uws2_lower = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, clow, telow, d );
                c_uws_lower = vec3d( m_UStart(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, clow, telow, d / 3.0 );
                c_uws1_lower = vec3d( m_UStart(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, clow, telow, 2.0 * d / 3.0);
                c_uws2_lower = vec3d( m_UStart(), v / vmax, 0 );
            }
        }
        else
        {
            if ( m_StartAngleFlag() )
            {
                vec3d udir = surf->CompTanU( ucs, vlelow );
                vec3d vdir;
                vdir = ( te - le ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, m_StartAngle() * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( lelow ), udir, d, m_StartAngle() * M_PI / 180.0, ucs + du, vlelow - dv );
                c_uws_lower = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( lelow ), udir, d / 3.0, m_StartAngle() * M_PI / 180.0, ucs + du / 3.0, vlelow - dv / 3.0 );
                c_uws1_lower = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( lelow ), udir, 2.0 * d / 3.0, m_StartAngle() * M_PI / 180.0, ucs + 2.0 * du / 3.0, vlelow - 2.0 * dv / 3.0 );
                c_uws2_lower = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, clow, lelow, d );
                c_uws_lower = vec3d( m_UStart(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, clow, lelow, d / 3.0 );
                c_uws1_lower = vec3d( m_UStart(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, clow, lelow, 2.0 * d / 3.0 );
                c_uws2_lower = vec3d( m_UStart(), v / vmax, 0 );
            }
        }
        m_UWStart01.push_back( c_uws_lower );
    }

    if ( !m_StartAngleFlag() )
    {
        if ( m_LEFlag() )
        {
            vec3d udir = surf->CompTanU( ucs, vleup );
            udir.normalize();
            vec3d vdir;
            vdir = ( te - le ) / 2.0;
            vdir.normalize();
            m_StartAngle = angle( udir, vdir ) * 180.0 / M_PI;
        }
        else
        {
            vec3d udir = surf->CompTanU( ucs, vtelow );
            udir.normalize();
            vec3d vdir;
            vdir = ( le - te ) / 2.0;
            vdir.normalize();
            m_StartAngle = angle( udir, vdir ) * 180.0 / M_PI;
        }
    }

    VspCurve endcrv;
    surf->GetU01ConstCurve( endcrv, m_UEnd() );
    c = endcrv.GetCurve();

    te = c.f( vmin );
    le = c.f( vle );

    chord = dist( vec3d( le ), vec3d( te ) );


    if ( m_AbsRelFlag() == vsp::REL )
    {
        d = chord * m_EndLenFrac();
        m_EndLength.Set( d );
    }
    else
    {
        d = m_EndLength();
        m_EndLenFrac.Set( d / chord );
    }

    telow = c.f( vtelow );
    teup = c.f( vteup );
    lelow = c.f( vlelow );
    leup = c.f( vleup );

    ucs = m_UEnd() * umax;

    if ( m_SurfType() != vsp::SS_CONTROL_LOWER_SURF )
    {
        if ( !m_LEFlag() )
        {
            if ( m_EndAngleFlag() )
            {
                vec3d udir = surf->CompTanU( ucs, vteup );
                vec3d vdir;
                vdir = ( le - te ) / 2.0; // reverse direction
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, m_EndAngle() * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( teup ), udir, d, m_EndAngle() * M_PI / 180.0, ucs + du, vteup - dv ); // reverse v
                c_uwe_upper = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( teup ), udir, d / 3.0, m_EndAngle() * M_PI / 180.0, ucs + du / 3.0, vteup - dv / 3.0 ); // reverse v
                c_uwe1_upper = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( teup ), udir, 2.0 * d / 3.0, m_EndAngle() * M_PI / 180.0, ucs + 2.0 * du / 3.0, vteup - 2.0 * dv / 3.0 ); // reverse v
                c_uwe2_upper = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, cup, teup, d );
                c_uwe_upper = vec3d( m_UEnd(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, cup, teup, d / 3.0 );
                c_uwe1_upper = vec3d( m_UEnd(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, cup, teup, 2.0 * d / 3.0 );
                c_uwe2_upper = vec3d( m_UEnd(), v / vmax, 0 );
            }
        }
        else
        {
            if ( m_EndAngleFlag() )
            {
                vec3d udir = surf->CompTanU( ucs, vleup );
                vec3d vdir;
                vdir = ( te - le ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, m_EndAngle() * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( leup ), udir, d, m_EndAngle() * M_PI / 180.0, ucs + du, vleup + dv );
                c_uwe_upper = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( leup ), udir, d / 3.0, m_EndAngle() * M_PI / 180.0, ucs + du / 3.0, vleup + dv / 3.0 );
                c_uwe1_upper = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( leup ), udir, 2.0 * d / 3.0, m_EndAngle() * M_PI / 180.0, ucs + 2.0 * du / 3.0, vleup + 2.0 * dv / 3.0 );
                c_uwe2_upper = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, cup, leup, d );
                c_uwe_upper = vec3d( m_UEnd(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, cup, leup, d / 3.0 );
                c_uwe1_upper = vec3d( m_UEnd(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, cup, leup, 2.0 * d / 3.0 );
                c_uwe2_upper = vec3d( m_UEnd(), v / vmax, 0 );
            }
        }
        m_UWEnd01.push_back( c_uwe_upper );
    }

    if ( m_SurfType() != vsp::SS_CONTROL_UPPER_SURF )
    {
        if ( !m_LEFlag() )
        {
            if ( m_EndAngleFlag() )
            {
                vec3d udir = surf->CompTanU( ucs, vtelow );
                vec3d vdir;
                vdir = ( le - te ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, m_EndAngle() * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( telow ), udir, d, m_EndAngle() * M_PI / 180.0, ucs + du, vtelow + dv );
                c_uwe_lower = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( telow ), udir, d / 3.0, m_EndAngle() * M_PI / 180.0, ucs + du / 3.0, vtelow + dv / 3.0 );
                c_uwe1_lower = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( telow ), udir, 2.0 * d / 3.0, m_EndAngle() * M_PI / 180.0, ucs + 2.0 * du / 3.0, vtelow + 2.0 * dv / 3.0 );
                c_uwe2_lower = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, clow, telow, d );
                c_uwe_lower = vec3d( m_UEnd(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, clow, telow, d / 3.0 );
                c_uwe1_lower = vec3d( m_UEnd(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, clow, telow, 2.0 * d / 3.0 );
                c_uwe2_lower = vec3d( m_UEnd(), v / vmax, 0 );
            }
        }
        else
        {
            if ( m_EndAngleFlag() )
            {
                vec3d udir = surf->CompTanU( ucs, vlelow );
                vec3d vdir;
                vdir = ( te - le ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, m_EndAngle() * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( lelow ), udir, d, m_EndAngle() * M_PI / 180.0, ucs + du, vlelow - dv );
                c_uwe_lower = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( lelow ), udir, d / 3.0, m_EndAngle() * M_PI / 180.0, ucs + du / 3.0, vlelow - dv / 3.0 );
                c_uwe1_lower = vec3d( u / umax, v / vmax, 0 );

                surf->FindDistanceAngle( u, v, vec3d( lelow ), udir, 2.0 * d / 3.0, m_EndAngle() * M_PI / 180.0, ucs + 2.0 * du / 3.0, vlelow - 2.0 * dv / 3.0 );
                c_uwe2_lower = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, clow, lelow, d );
                c_uwe_lower = vec3d( m_UEnd(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, clow, lelow, d / 3.0 );
                c_uwe1_lower = vec3d( m_UEnd(), v / vmax, 0 );

                eli::geom::intersect::specified_distance( v, clow, lelow, 2.0 * d / 3.0 );
                c_uwe2_lower = vec3d( m_UEnd(), v / vmax, 0 );
            }
        }
        m_UWEnd01.push_back( c_uwe_lower );
    }

    if ( !m_EndAngleFlag() )
    {
        if ( m_LEFlag() )
        {
            vec3d udir = surf->CompTanU( ucs, vleup );
            udir.normalize();
            vec3d vdir;
            vdir = ( te - le ) / 2.0;
            vdir.normalize();
            m_EndAngle = angle( udir, vdir ) * 180.0 / M_PI;
        }
        else
        {
            vec3d udir = surf->CompTanU( ucs, vtelow );
            udir.normalize();
            vec3d vdir;
            vdir = ( le - te ) / 2.0;
            vdir.normalize();
            m_EndAngle = angle( udir, vdir ) * 180.0 / M_PI;
        }
    }

    // Terrible hack to place middle points.
    c_uw1_upper = c_uws_upper + ( c_uwe_upper - c_uws_upper ) / 3.0;
    c_uw1_lower = c_uws_lower + ( c_uwe_lower - c_uws_lower ) / 3.0;

    c_uw2_upper = c_uws_upper + 2.0 * ( c_uwe_upper - c_uws_upper ) / 3.0;
    c_uw2_lower = c_uws_lower + 2.0 * ( c_uwe_lower - c_uws_lower ) / 3.0;

    // Now do a better job as needed.

    bool midangleflag = true;
    if ( !m_StartAngleFlag() && !m_EndAngleFlag() )
    {
        midangleflag = false;
    }

    double midangle = 0;
    double umid = 0;

    double angle1 = m_StartAngle() + ( m_EndAngle() - m_StartAngle() ) / 3.0;
    double u1 = m_UStart() + ( m_UEnd() - m_UStart() ) / 3.0;

    double angle2 = m_StartAngle() + 2.0 * ( m_EndAngle() - m_StartAngle() ) / 3.0;
    double u2 = m_UStart() + 2.0 * ( m_UEnd() - m_UStart() ) / 3.0;

    VspCurve crv1;
    surf->GetU01ConstCurve( crv1, u1 );
    VspCurve crv2;
    surf->GetU01ConstCurve( crv2, u2 );

    double d1;
    double d2;

    if ( midangleflag )
    {
        double startt = m_StartLength() * sin( m_StartAngle() * M_PI / 180.0 );
        double endt = m_EndLength() * sin( m_EndAngle() * M_PI / 180.0 );
        d = 0.5 * ( startt + endt ) / sin( midangle * M_PI / 180.0 );

        if ( angle1 < 1e-6 )
        {
            d1 = 0.0;
        }
        else
        {
            d1 = ( startt + ( endt - startt ) / 3.0   ) / sin( angle1 * M_PI / 180.0 );
        }

        if ( angle2 < 1e-6 )
        {
            d2 = 0.0;
        }
        else
        {
            d2 = ( startt + 2.0 * ( endt - startt ) / 3.0 ) / sin( angle2 * M_PI / 180.0 );
        }
    }
    else
    {
        d = 0.5 * ( m_StartLength() + m_EndLength() );
        d1 = m_StartLength() + ( m_EndLength() - m_StartLength() ) / 3.0;
        d2 = m_StartLength() + 2.0 * ( m_EndLength() - m_StartLength() ) / 3.0;
    }

    c = crv1.GetCurve();
    umid = u1;
    d = d1;
    midangle = angle1;

    te = c.f( vmin );
    le = c.f( vle );

    telow = c.f( vtelow );
    teup = c.f( vteup );
    lelow = c.f( vlelow );
    leup = c.f( vleup );

    ucs = umid * umax;

    if ( m_SurfType() != vsp::SS_CONTROL_LOWER_SURF )
    {
        if ( !m_LEFlag() )
        {
            if ( midangleflag )
            {
                vec3d udir = surf->CompTanU( ucs, vteup );
                vec3d vdir;
                vdir = ( le - te ) / 2.0; // reverse direction
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, midangle * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( teup ), udir, d, midangle * M_PI / 180.0, ucs + du, vteup - dv ); // reverse v
                c_uwm_upper = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, cup, teup, d );
                c_uwm_upper = vec3d( umid, v / vmax, 0 );
            }
        }
        else
        {
            if ( midangleflag )
            {
                vec3d udir = surf->CompTanU( ucs, vleup );
                vec3d vdir;
                vdir = ( te - le ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, midangle * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( leup ), udir, d, midangle * M_PI / 180.0, ucs + du, vleup + dv );
                c_uwm_upper = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, cup, leup, d );
                c_uwm_upper = vec3d( umid, v / vmax, 0 );
            }
        }
    }

    if ( m_SurfType() != vsp::SS_CONTROL_UPPER_SURF )
    {
        if ( !m_LEFlag() )
        {
            if ( midangleflag )
            {
                vec3d udir = surf->CompTanU( ucs, vtelow );
                vec3d vdir;
                vdir = ( le - te ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, midangle * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( telow ), udir, d, midangle * M_PI / 180.0, ucs + du, vtelow + dv );
                c_uwm_lower = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, clow, telow, d );
                c_uwm_lower = vec3d( umid, v / vmax, 0 );
            }
        }
        else
        {
            if ( midangleflag )
            {
                vec3d udir = surf->CompTanU( ucs, vlelow );
                vec3d vdir;
                vdir = ( te - le ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, midangle * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( lelow ), udir, d, midangle * M_PI / 180.0, ucs + du, vlelow - dv );
                c_uwm_lower = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, clow, lelow, d );
                c_uwm_lower = vec3d( umid, v / vmax, 0 );
            }
        }
    }

    c_uw1_upper = c_uwm_upper;
    c_uw1_lower = c_uwm_lower;

    //////////////////////////// Repeat Block

    c = crv2.GetCurve();
    umid = u2;
    d = d2;
    midangle = angle2;

    te = c.f( vmin );
    le = c.f( vle );

    telow = c.f( vtelow );
    teup = c.f( vteup );
    lelow = c.f( vlelow );
    leup = c.f( vleup );

    ucs = umid * umax;

    if ( m_SurfType() != vsp::SS_CONTROL_LOWER_SURF )
    {
        if ( !m_LEFlag() )
        {
            if ( midangleflag )
            {
                vec3d udir = surf->CompTanU( ucs, vteup );
                vec3d vdir;
                vdir = ( le - te ) / 2.0; // reverse direction
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, midangle * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( teup ), udir, d, midangle * M_PI / 180.0, ucs + du, vteup - dv ); // reverse v
                c_uwm_upper = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, cup, teup, d );
                c_uwm_upper = vec3d( umid, v / vmax, 0 );
            }
        }
        else
        {
            if ( midangleflag )
            {
                vec3d udir = surf->CompTanU( ucs, vleup );
                vec3d vdir;
                vdir = ( te - le ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, midangle * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( leup ), udir, d, midangle * M_PI / 180.0, ucs + du, vleup + dv );
                c_uwm_upper = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, cup, leup, d );
                c_uwm_upper = vec3d( umid, v / vmax, 0 );
            }
        }
    }

    if ( m_SurfType() != vsp::SS_CONTROL_UPPER_SURF )
    {
        if ( !m_LEFlag() )
        {
            if ( midangleflag )
            {
                vec3d udir = surf->CompTanU( ucs, vtelow );
                vec3d vdir;
                vdir = ( le - te ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, midangle * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( telow ), udir, d, midangle * M_PI / 180.0, ucs + du, vtelow + dv );
                c_uwm_lower = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, clow, telow, d );
                c_uwm_lower = vec3d( umid, v / vmax, 0 );
            }
        }
        else
        {
            if ( midangleflag )
            {
                vec3d udir = surf->CompTanU( ucs, vlelow );
                vec3d vdir;
                vdir = ( te - le ) / 2.0;
                double du, dv;
                surf->GuessDistanceAngle( du, dv, udir, vdir, d, midangle * M_PI / 180.0 );
                udir.normalize();
                surf->FindDistanceAngle( u, v, vec3d( lelow ), udir, d, midangle * M_PI / 180.0, ucs + du, vlelow - dv );
                c_uwm_lower = vec3d( u / umax, v / vmax, 0 );
            }
            else
            {
                piecewise_curve_type clow, cup;
                c.split( clow, cup, vle );
                eli::geom::intersect::specified_distance( v, clow, lelow, d );
                c_uwm_lower = vec3d( umid, v / vmax, 0 );
            }
        }
    }

    c_uw2_upper = c_uwm_upper;
    c_uw2_lower = c_uwm_lower;

    //////////////////////////// Repeat Block

    // Deactivate non driving parms and Activate driving parms
    if ( m_AbsRelFlag() == vsp::ABS )
    {
        m_StartLenFrac.Deactivate();
        m_EndLenFrac.Deactivate();
    }
    else
    {
        m_StartLength.Deactivate();
        m_EndLength.Deactivate();
    }

    if ( m_ConstFlag.Get() )
    {
        m_EndLenFrac.Deactivate();
        m_EndLength.Deactivate();
    }

    // Build Control Surface
    vector< vec3d > up_pnt_vec;
    vector< vec3d > low_pnt_vec;


    up_pnt_vec.reserve( 13 );
    low_pnt_vec.reserve( 13 );
    if ( !m_LEFlag() )
    {
        if ( m_SurfType() == vsp::SS_CONTROL_UPPER_SURF )
        {
            up_pnt_vec.push_back( vec3d( m_UStart(), 1, 0 ) );
            up_pnt_vec.push_back( c_uws1_upper );
            up_pnt_vec.push_back( c_uws2_upper );
            up_pnt_vec.push_back( c_uws_upper );
            up_pnt_vec.push_back( c_uw1_upper );
            up_pnt_vec.push_back( c_uw2_upper );
            up_pnt_vec.push_back( c_uwe_upper );
            up_pnt_vec.push_back( c_uwe2_upper );
            up_pnt_vec.push_back( c_uwe1_upper );
            up_pnt_vec.push_back( vec3d( m_UEnd(), 1, 0 ) );
        }
        else if ( m_SurfType() == vsp::SS_CONTROL_LOWER_SURF )
        {
            low_pnt_vec.push_back( vec3d( m_UStart(), 0, 0 ) );
            low_pnt_vec.push_back( c_uws1_lower );
            low_pnt_vec.push_back( c_uws2_lower );
            low_pnt_vec.push_back( c_uws_lower );
            low_pnt_vec.push_back( c_uw1_lower );
            low_pnt_vec.push_back( c_uw2_lower );
            low_pnt_vec.push_back( c_uwe_lower );
            low_pnt_vec.push_back( c_uwe2_lower );
            low_pnt_vec.push_back( c_uwe1_lower );
            low_pnt_vec.push_back( vec3d( m_UEnd(), 0, 0 ) );
        }
        else
        {
            up_pnt_vec.push_back( vec3d( m_UStart(), 1, 0 ) );
            up_pnt_vec.push_back( c_uws1_upper );
            up_pnt_vec.push_back( c_uws2_upper );
            up_pnt_vec.push_back( c_uws_upper );
            up_pnt_vec.push_back( c_uw1_upper );
            up_pnt_vec.push_back( c_uw2_upper );
            up_pnt_vec.push_back( c_uwe_upper );
            up_pnt_vec.push_back( c_uwe2_upper );
            up_pnt_vec.push_back( c_uwe1_upper );
            up_pnt_vec.push_back( vec3d( m_UEnd(), 1, 0 ) );

            low_pnt_vec.push_back( vec3d( m_UEnd(), 0, 0 ) );
            low_pnt_vec.push_back( c_uwe1_lower );
            low_pnt_vec.push_back( c_uwe2_lower );
            low_pnt_vec.push_back( c_uwe_lower );
            low_pnt_vec.push_back( c_uw2_lower );
            low_pnt_vec.push_back( c_uw1_lower );
            low_pnt_vec.push_back( c_uws_lower );
            low_pnt_vec.push_back( c_uws2_lower );
            low_pnt_vec.push_back( c_uws1_lower );
            low_pnt_vec.push_back( vec3d( m_UStart(), 0, 0 ) );
        }
        //  pnt_vec[3] = pnt_vec[0];
    }
    else
    {
        if ( m_SurfType() == vsp::SS_CONTROL_UPPER_SURF )
        {
            up_pnt_vec.push_back( vec3d( m_UEnd(), 0.5, 0 ) );
            up_pnt_vec.push_back( c_uwe1_upper );
            up_pnt_vec.push_back( c_uwe2_upper );
            up_pnt_vec.push_back( c_uwe_upper );
            up_pnt_vec.push_back( c_uw2_upper );
            up_pnt_vec.push_back( c_uw1_upper );
            up_pnt_vec.push_back( c_uws_upper );
            up_pnt_vec.push_back( c_uws2_upper );
            up_pnt_vec.push_back( c_uws1_upper );
            up_pnt_vec.push_back( vec3d( m_UStart(), 0.5, 0 ) );
            up_pnt_vec.push_back( vec3d( m_UStart() + ( m_UEnd() - m_UStart() ) / 3.0, 0.5, 0 ) );
            up_pnt_vec.push_back( vec3d( m_UStart() + 2.0 * ( m_UEnd() - m_UStart() ) / 3.0, 0.5, 0 ) );
            up_pnt_vec.push_back( up_pnt_vec[0] );
        }
        else if ( m_SurfType() == vsp::SS_CONTROL_LOWER_SURF )
        {
            low_pnt_vec.push_back( vec3d( m_UEnd(), 0.5, 0 ) );
            low_pnt_vec.push_back( c_uwe1_lower );
            low_pnt_vec.push_back( c_uwe2_lower );
            low_pnt_vec.push_back( c_uwe_lower );
            low_pnt_vec.push_back( c_uw2_lower );
            low_pnt_vec.push_back( c_uw1_lower );
            low_pnt_vec.push_back( c_uws_lower );
            low_pnt_vec.push_back( c_uws2_lower );
            low_pnt_vec.push_back( c_uws1_lower );
            low_pnt_vec.push_back( vec3d( m_UStart(), 0.5, 0 ) );
            low_pnt_vec.push_back( vec3d( m_UStart() + ( m_UEnd() + m_UStart() ) / 3.0, 0.5, 0 ) );
            low_pnt_vec.push_back( vec3d( m_UStart() + 2.0 * ( m_UEnd() + m_UStart() ) / 3.0, 0.5, 0 ) );
            low_pnt_vec.push_back( low_pnt_vec[0] );
        }
        else
        {
            up_pnt_vec.push_back( vec3d( m_UEnd(), 0.5, 0 ) );
            up_pnt_vec.push_back( c_uwe1_upper );
            up_pnt_vec.push_back( c_uwe2_upper );
            up_pnt_vec.push_back( c_uwe_upper );
            up_pnt_vec.push_back( c_uw2_upper );
            up_pnt_vec.push_back( c_uw1_upper );
            up_pnt_vec.push_back( c_uws_upper );
            up_pnt_vec.push_back( c_uws2_upper );
            up_pnt_vec.push_back( c_uws1_upper );
            up_pnt_vec.push_back( vec3d( m_UStart(), 0.5, 0 ) );

            low_pnt_vec.push_back( vec3d( m_UStart(), 0.5, 0 ) );
            low_pnt_vec.push_back( c_uws1_lower );
            low_pnt_vec.push_back( c_uws2_lower );
            low_pnt_vec.push_back( c_uws_lower );
            low_pnt_vec.push_back( c_uw1_lower );
            low_pnt_vec.push_back( c_uw2_lower );
            low_pnt_vec.push_back( c_uwe_lower );
            low_pnt_vec.push_back( c_uwe2_lower );
            low_pnt_vec.push_back( c_uwe1_lower );
            low_pnt_vec.push_back( vec3d( m_UEnd(), 0.5, 0 ) );
        }
        //  pnt_vec[3] = pnt_vec[0];
    }


    if ( !up_pnt_vec.empty() )
    {
        RefVec( up_pnt_vec, m_Tess() );
    }

    if ( !low_pnt_vec.empty() )
    {
        RefVec( low_pnt_vec, m_Tess() );
    }

    m_LVec.clear();

    if ( !up_pnt_vec.empty() )
    {
        for ( int i = 0; i < up_pnt_vec.size() - 1; i++ )
        {
            m_LVec.push_back( SSLineSeg() );
            m_LVec.back().SetSP0( up_pnt_vec[i] );
            m_LVec.back().SetSP1( up_pnt_vec[i+1] );
        }
    }

    m_SepIndex = m_LVec.size();

    if ( !low_pnt_vec.empty() )
    {
        for ( int i = 0; i < low_pnt_vec.size() - 1; i++ )
        {
            m_LVec.push_back( SSLineSeg() );
            m_LVec.back().SetSP0( low_pnt_vec[i] );
            m_LVec.back().SetSP1( low_pnt_vec[i+1] );
        }
    }

    m_UWStart.resize( m_UWStart01.size() );
    m_UWEnd.resize( m_UWStart01.size() );
    for ( int i = 0; i < m_UWStart01.size(); i++ )
    {
        m_UWStart[i] = vec3d( m_UWStart01[i].x() * umax, m_UWStart01[i].y() * vmax, 0.0 );
        m_UWEnd[i] = vec3d( m_UWEnd01[i].x() * umax, m_UWEnd01[i].y() * vmax, 0.0 );
    }

    SubSurface::Update();
}

void SSControlSurf::UpdateDrawObjs()
{
    SubSurface::UpdateDrawObjs();

    Vehicle* veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        return;
    }

    double axlen = veh->m_AxisLength();

    Geom* geom = veh->FindGeom( m_CompID );
    if ( geom )
    {
        m_HingeDO.m_PntVec.clear();
        m_HingeDO.m_LineWidth = 2.0;
        m_HingeDO.m_Type = DrawObj::VSP_LINES;
        m_HingeDO.m_GeomID = m_ID + string( "_ss_hinge" );
        m_HingeDO.m_GeomChanged = true;

        m_ArrowDO.m_PntVec.clear();
        m_ArrowDO.m_NormVec.clear();
        m_ArrowDO.m_Type = DrawObj::VSP_SHADED_TRIS;
        m_ArrowDO.m_GeomID = m_ID + string( "_ss_arrow" );
        m_ArrowDO.m_GeomChanged = true;

        for ( int i = 0; i < 4; i++ )
        {
            m_ArrowDO.m_MaterialInfo.Ambient[i] = 0.2f;
            m_ArrowDO.m_MaterialInfo.Diffuse[i] = 0.1f;
            m_ArrowDO.m_MaterialInfo.Specular[i] = 0.7f;
            m_ArrowDO.m_MaterialInfo.Emission[i] = 0.0f;
        }
        m_ArrowDO.m_MaterialInfo.Diffuse[3] = 0.5f;
        m_ArrowDO.m_MaterialInfo.Shininess = 5.0f;


        int imain = m_MainSurfIndx();
        int nmain = geom->GetNumMainSurfs();

        vector < int > surflist;
        if ( imain == -1 )
        {
            surflist.resize( nmain );
            for ( int i = 0; i < nmain; i++ )
            {
                surflist[i] = i;
            }
        }
        else
        {
            surflist.push_back( imain );
        }


        for ( int is = 0; is < surflist.size(); is++ )
        {
            int isurf = surflist[is];

            vector < int > symms;
            geom->GetSymmIndexs( isurf, symms );

            int npt = m_UWStart01.size();
            if ( npt == 0 )
            {
                continue;
            }

            for ( int s = 0 ; s < symms.size() ; s++ )
            {
                const VspSurf* surf = geom->GetSurfPtr( symms[ s ] );
                if ( !surf )
                {
                    continue;
                }

                vec3d pst, pend;
                for ( int i = 0; i < npt; i++ )
                {
                    pst = pst + surf->CompPnt01( m_UWStart01[i].x(), m_UWStart01[i].y() );
                    pend = pend + surf->CompPnt01( m_UWEnd01[i].x(), m_UWEnd01[i].y() );
                }
                pst = pst / ( 1.0 * npt );
                pend = pend / ( 1.0 * npt );

                vec3d pmid = ( pst + pend ) * 0.5;

                vec3d dir = pend - pst;
                double len = dir.mag();
                dir.normalize();

                m_HingeDO.m_PntVec.push_back( pst );
                m_HingeDO.m_PntVec.push_back( pend );

                MakeCircleArrow( pmid, dir, 0.25 * axlen, 0.25 * axlen, m_HingeDO, m_ArrowDO );
            }
        }
    }
}

void SSControlSurf::LoadDrawObjs( std::vector< DrawObj* > & draw_obj_vec )
{
    SubSurface::LoadDrawObjs( draw_obj_vec );

    m_HingeDO.m_LineColor = m_LineColor;
    draw_obj_vec.push_back( &m_HingeDO );
    draw_obj_vec.push_back( &m_ArrowDO );
}

void SSControlSurf::RefVec( vector < vec3d > &pt_vec, int nref )
{
    vector < vec3d > pnt_ref;

    unsigned int nseg = ( pt_vec.size() - 1 ) / 3;
    pnt_ref.reserve( nref * nseg + 1 );

    vector < double > parm(4,0);
//    parm[1] = 0.5; parm[2] = 1.0;
    parm[1] = 1.0/3.0; parm[2] = 2.0/3.0; parm[3] = 1.0;

    VspCurve crv;
    for ( int iseg = 0; iseg < nseg; iseg++ )
    {
        int ifirst = iseg * 3;

        vector < vec3d > pts;
        pts.insert( pts.begin(), pt_vec.begin() + ifirst, pt_vec.begin() + ifirst + 4 );

        crv.InterpolatePCHIP( pts, parm, false );

        for ( int iref = 0; iref < nref; iref++ )
        {
            double p = iref * 1.0 / ( 1.0 * nref );
            pnt_ref.push_back( crv.CompPnt( p ) );
        }
    }
    pnt_ref.push_back( crv.CompPnt( 1.0 ) );

    pt_vec = pnt_ref;
}


void SSControlSurf::UpdatePolygonPnts()
{
    if ( m_PolyPntsReadyFlag )
    {
        return;
    }

    if ( m_LVec.empty() )
    {
        m_PolyPntsVec.clear();
        m_PolyPntsReadyFlag = true;
        return;
    }

    if ( m_SurfType() == vsp::SS_CONTROL_UPPER_SURF || m_SurfType() == vsp::SS_CONTROL_LOWER_SURF )
    {
        SubSurface::UpdatePolygonPnts();
        vec3d pnt = m_LVec[0].GetP0();
        m_PolyPntsVec[0].push_back( vec2d( pnt.x(), pnt.y() ) );
        return;
    }

    m_PolyPntsVec.resize( 2 );

    vec3d pnt;
    int ipp = 0;
    m_PolyPntsVec[ipp].clear();
    for ( int i = 0; i < m_SepIndex; i++ )
    {
        pnt = m_LVec[i].GetP0();
        m_PolyPntsVec[ipp].push_back( vec2d( pnt.x(), pnt.y() ) );
    }
    pnt = m_LVec[ m_SepIndex - 1 ].GetP1();
    m_PolyPntsVec[ipp].push_back( vec2d( pnt.x(), pnt.y() ) );
    m_PolyPntsVec[ipp].push_back( m_PolyPntsVec[ipp][0] );

    ipp = 1;
    m_PolyPntsVec[ipp].clear();
    for ( int i = m_SepIndex; i < m_LVec.size(); i++ )
    {
        pnt = m_LVec[i].GetP0();
        m_PolyPntsVec[ipp].push_back( vec2d( pnt.x(), pnt.y() ) );
    }
    pnt = m_LVec[ m_LVec.size() - 1 ].GetP1();
    m_PolyPntsVec[ipp].push_back( vec2d( pnt.x(), pnt.y() ) );
    m_PolyPntsVec[ipp].push_back( m_PolyPntsVec[ipp][0] );

    m_PolyPntsReadyFlag = true;
}

void SSControlSurf::PrepareSplitVec()
{
    m_SplitLVec.clear();
    m_FirstSplit = true;

    vector<SSLineSeg> grp;
    grp.reserve( m_Tess() );

    int cnt = 0;
    for ( int i = 0; i < m_LVec.size(); i++ )
    {
        grp.push_back( m_LVec[i] );
        cnt++;

        if ( cnt >= m_Tess() )
        {
            m_SplitLVec.push_back( grp );
            grp.clear();
            cnt = 0;
        }
    }
}

//////////////////////////////////////////////////////
//================== SSLineArray ===================//
//////////////////////////////////////////////////////

SSLineArray::SSLineArray( const string& comp_id, int type ) : SubSurface( comp_id, type )
{
    m_ConstType.Init( "ConstLineType", "SS_LineArray", this, vsp::CONST_U, vsp::CONST_U, vsp::CONST_W );
    m_ConstType.SetDescript( "Either Constant U or Constant W SSLines" );

    m_PositiveDirectionFlag.Init( "PositiveDirectionFlag", "SS_LineArray", this, true, false, true );
    m_PositiveDirectionFlag.SetDescript( "Flag to Increment SSLines in Positive or Negative Direction" );

    m_Spacing.Init( "Spacing", "SS_LineArray", this, 0.2, 1e-6, 1.0 );
    m_Spacing.SetDescript( "Spacing Between SSLines in Array" );

    m_StartLocation.Init( "StartLocation", "SS_LineArray", this, 0.0, 0.0, 1.0 );
    m_StartLocation.SetDescript( "Location of First SSLine in Array" );

    m_EndLocation.Init( "EndLocation", "SS_LineArray", this, 1.0, 0.0, 1.0 );
    m_EndLocation.SetDescript( "Location for Final SSLine in Array" );

    // Set to only Beam elements (cap) with no tags (tris)
    m_TestType = vsp::SS_LINE_TEST_NONE;
    m_CreateBeamElements = true;

    m_NumLines = 0;
}

SSLineArray::~SSLineArray()
{
}

void SSLineArray::Update()
{
    CalcNumLines();

    m_LVec.resize( m_NumLines );

    for ( size_t i = 0; i < m_NumLines; i++ )
    {
        double dir = 1;
        if ( !m_PositiveDirectionFlag() )
        {
            dir = -1;
        }

        double const_val = m_StartLocation() + dir * i * m_Spacing();

        if ( m_ConstType() == vsp::CONST_U )
        {
            m_LVec[i].SetSP0( vec3d( const_val, 1, 0 ) );
            m_LVec[i].SetSP1( vec3d( const_val, 0, 0 ) );
        }
        else if ( m_ConstType() == vsp::CONST_W )
        {
            m_LVec[i].SetSP0( vec3d( 0, const_val, 0 ) );
            m_LVec[i].SetSP1( vec3d( 1, const_val, 0 ) );
        }

        m_LVec[i].m_TestType = m_TestType();

        Geom* geom = VehicleMgr.GetVehicle()->FindGeom( m_CompID );

        if ( !geom )
        {
            return;
        }
    }

    SubSurface::Update();
}

void SSLineArray::CalcNumLines()
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    if ( veh )
    {
        Geom* current_geom = veh->FindGeom( m_CompID );

        if ( !current_geom )
        {
            return;
        }

        if ( m_PositiveDirectionFlag() )
        {
            if ( m_EndLocation() < m_StartLocation() )
            {
                double temp_end = m_EndLocation();
                m_EndLocation.Set( m_StartLocation() );
                m_StartLocation.Set( temp_end );
            }

            m_EndLocation.SetLowerUpperLimits( m_StartLocation(), 1.0 );
            m_StartLocation.SetLowerUpperLimits( 0.0, m_EndLocation() );

            m_Spacing.SetLowerUpperLimits( ( m_EndLocation() - m_StartLocation() ) / 100, ( m_EndLocation() - m_StartLocation() ) ); // Limit to 100 lines
            m_NumLines = 1 + (int)floor( ( m_EndLocation() - m_StartLocation() ) / m_Spacing() );
        }
        else
        {
            if ( m_StartLocation() < m_EndLocation() )
            {
                double temp_start = m_StartLocation();
                m_StartLocation.Set( m_EndLocation() );
                m_EndLocation.Set( temp_start );
            }

            m_StartLocation.SetLowerUpperLimits( m_EndLocation(), 1.0 );
            m_EndLocation.SetLowerUpperLimits( 0.0, m_StartLocation() );

            m_Spacing.SetLowerUpperLimits( ( m_StartLocation() - m_EndLocation() ) / 100, ( m_StartLocation() - m_EndLocation() ) ); // Limit to 100 lines
            m_NumLines = 1 + (int)floor( ( m_StartLocation() - m_EndLocation() ) / m_Spacing() );
        }

        if ( m_NumLines < 1 || m_NumLines > 101 )
        {
            m_NumLines = 1;
        }
    }
}

SSLine* SSLineArray::AddSSLine( double location, int ind )
{
    SSLine* ssline = new SSLine( m_CompID );

    if ( ssline )
    {
        ssline->m_KeepDelShellElements.Set( m_KeepDelShellElements() );
        ssline->m_CreateBeamElements.Set( m_CreateBeamElements() );
        ssline->m_ConstType.Set( m_ConstType() );
        ssline->m_ConstVal.Set( location );
        ssline->m_Val01.Set( true );
        // ssline->m_ConstVal0N.Set(); // Will be set by Update().
        ssline->m_TestType.Set( m_TestType() );
        ssline->m_MainSurfIndx.Set( m_MainSurfIndx() );
        ssline->m_FeaPropertyIndex.Set( m_FeaPropertyIndex() );
        ssline->m_CapFeaPropertyIndex.Set( m_CapFeaPropertyIndex() );
        ssline->m_FeaPropertyID = m_FeaPropertyID;
        ssline->m_CapFeaPropertyID = m_CapFeaPropertyID;
        ssline->m_IncludedElements.Set( m_IncludedElements() ); // Deprecated
        ssline->m_CreateBeamElements.Set( m_CreateBeamElements() );
        ssline->m_KeepDelShellElements.Set( m_KeepDelShellElements() );
        ssline->m_DrawFeaPartFlag.Set( m_DrawFeaPartFlag() );
        ssline->m_FeaOrientationType.Set( m_FeaOrientationType() );

        ssline->SetName( string( m_Name + "_SSLine_" + std::to_string( ind ) ) );

        ssline->Update();
    }

    return ssline;
}

int SSLineArray::CompNumDrawPnts( Geom* geom )
{
    if ( m_ConstType() == vsp::CONST_W )
    {
        return (int)( geom->GetUMax(0) * ( geom->m_TessU() - 2 ) );
    }
    else if ( m_ConstType() == vsp::CONST_U )
    {
        return (int)( geom->GetWMax(0) * ( geom->m_TessW() - 4 ) );
    }

    return -1;
}

//////////////////////////////////////////////////////
//=================== SSFiniteLine =====================//
//////////////////////////////////////////////////////

SSFiniteLine::SSFiniteLine( const string& comp_id, int type ) : SubSurface( comp_id, type )
{
    m_UStart.Init( "UStart", "SS_FiniteLine", this, 0.4, 0, 1 );
    m_UStart.SetDescript( "The U starting location of the finite line" );

    m_UEnd.Init( "UEnd", "SS_FiniteLine", this, 0.6, 0, 1 );
    m_UEnd.SetDescript( "The U ending location of the finite line" );

    m_WStart.Init( "WStart", "SS_FiniteLine", this, 0.3, 0, 1 );
    m_WStart.SetDescript( "The W starting location of the finite line" );

    m_WEnd.Init( "WEnd", "SS_FiniteLine", this, 0.3, 0, 1 );
    m_WEnd.SetDescript( "The W ending location of the finite line" );

    m_TestType.Init( "Test_Type", "SubSurface", this, vsp::SS_LINE_TEST_NONE, vsp::SS_LINE_TEST_NONE, vsp::SS_LINE_TEST_NONE );
    m_TestType.SetDescript( "Tag surface as being either greater than or less than const value line" );

    m_CreateBeamElements = true;
}

SSFiniteLine::~SSFiniteLine()
{
}

void SSFiniteLine::Update()
{
    m_LVec.resize( 1 );

    // Using m_LVec[0] since SSLine should always only have one line segment
    // Update SSegLine points based on current values
    m_LVec[0].SetSP0( vec3d( m_UStart(), m_WStart(), 0 ) );
    m_LVec[0].SetSP1( vec3d( m_UEnd(), m_WEnd(), 0 ) );

    m_LVec[0].m_TestType = m_TestType();
    Geom* geom = VehicleMgr.GetVehicle()->FindGeom( m_CompID );
    if ( !geom )
    {
        return;
    }

    SubSurface::Update();
}
