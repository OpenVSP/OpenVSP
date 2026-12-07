//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// GeometryAnalysisMgr.cpp
//
// Rob McDonald
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#define _HAS_STD_BYTE 0
#endif

#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <utility>
#include <Eigen/SVD>

#include "GeometryAnalysisMgr.h"

#include "ModeMgr.h"
#include "StlHelper.h"
#include "Vehicle.h"
#include "ParmMgr.h"
#include "IDMgr.h"
#include "ProjectionMgr.h"

#include "AuxiliaryGeom.h"
#include "GearGeom.h"
#include "HumanGeom.h"
#include "HingeGeom.h"
#include "WingGeom.h"
#include "StringUtil.h"

#include "MeshGeom.h"
#include "TMesh.h"

#include "AnalysisMgr.h"
#include "VSPAEROMgr.h"
#include "Geom.h"
#include "VehicleMgr.h"
#include "APIDefines.h"
#include "DegenGeom.h"
#include "Matrix4d.h"
#include "MessageMgr.h"
#include "ResultsMgr.h"
#include "VspUtil.h"
#include "XmlUtil.h"

GeometryAnalysisCase::GeometryAnalysisCase()
{
    m_GroupName = "InterferenceCase";

    m_PrimarySet.Init( "PrimarySet", m_GroupName, this, DEFAULT_SET, 0, vsp::MAX_NUM_SETS );
    m_PrimarySet.SetDescript( "Selected primary set for operation" );

    m_PrimaryType.Init( "PrimaryType", m_GroupName, this, vsp::SET_TARGET, vsp::SET_TARGET, vsp::NUM_PROJ_TGT_OPTIONS - 1 );


    m_SecondarySet.Init( "SecondarySet", m_GroupName, this, DEFAULT_SET, 0, vsp::MAX_NUM_SETS );
    m_SecondarySet.SetDescript( "Selected secondary set for operation" );

    m_SecondaryType.Init( "SecondaryType", m_GroupName, this, vsp::SET_TARGET, vsp::SET_TARGET, vsp::NUM_PROJ_TGT_OPTIONS - 1 );

    m_SecondaryZGround.Init( "SecondaryZGround", m_GroupName, this, 0.0, -1e12, 1e12 );

    m_SecondaryCCWFlag.Init( "SecondaryCCWFlag", m_GroupName, this, false, false, true );

    m_PolyVisibleFlag.Init( "PolyVisibleFlag", m_GroupName, this, false, false, true );
    m_DiscreteVisibilityFlag.Init( "DiscreteVisibilityFlag", m_GroupName, this, false, false, true );

    m_SecondaryX.Init( "SecondaryX", m_GroupName, this, 0.0, -1e12, 1e12 );
    m_SecondaryY.Init( "SecondaryY", m_GroupName, this, 0.0, -1e12, 1e12 );
    m_SecondaryZ.Init( "SecondaryZ", m_GroupName, this, 0.0, -1e12, 1e12 );

    m_ExtentType.Init( "ExtentType", m_GroupName, this, vsp::EXTENT_FORWARD_INF, vsp::EXTENT_FORWARD_INF, vsp::MOTION_NUM_EXTENT_TYPES - 1 );
    m_DispX.Init( "DispX", m_GroupName, this, 0.0, -1e12, 1e12 );
    m_DispY.Init( "DispY", m_GroupName, this, 0.0, -1e12, 1e12 );
    m_DispZ.Init( "DispZ", m_GroupName, this, 0.0, -1e12, 1e12 );


    m_SymmRotX.Init( "SymmRotX", m_GroupName, this, true, false, true );
    m_SymmRotY.Init( "SymmRotY", m_GroupName, this, true, false, true );
    m_SymmRotZ.Init( "SymmRotZ", m_GroupName, this, true, false, true );

    m_RotXp.Init( "RotXp", m_GroupName, this, 0.0, -180, 180 );
    m_RotYp.Init( "RotYp", m_GroupName, this, 0.0, -180, 180 );
    m_RotZp.Init( "RotZp", m_GroupName, this, 0.0, -180, 180 );

    m_RotXn.Init( "RotXn", m_GroupName, this, 0.0, -180, 180 );
    m_RotYn.Init( "RotYn", m_GroupName, this, 0.0, -180, 180 );
    m_RotZn.Init( "RotZn", m_GroupName, this, 0.0, -180, 180 );

    m_Azimuth.Init( "Azimuth", m_GroupName, this, 0.0, -180, 180 );
    m_Elevation.Init( "Elevation", m_GroupName, this, 0.0, -90, 90 );
    m_N2RefractionIndex.Init( "N2RefractionIndex", m_GroupName, this, 1.0, 0.0, 100 );

    // Wetted Area and Volume
    m_HalfMeshFlag.Init( "HalfMeshFlag", m_GroupName, this, false, false, true );

    m_UseSubSurfFlag.Init( "UseSubSurfFlag", m_GroupName, this, true, false, true );

    // Area Slice and Mass Prop
    m_NumSlices.Init( "NumSlices", m_GroupName, this, 10, 1, 200 );
    m_NumSlices.SetDescript( "Number of slices used in computation" );

    m_SliceDir.Init( "SliceDir", m_GroupName, this, vsp::X_DIR, vsp::X_DIR, vsp::Z_DIR );
    m_SliceDir.SetDescript( "Selects from X,Y,Z Axis for slicing" );

    // Just Area Slice
    m_AutoBoundsFlag.Init( "AutoBoundsFlag", m_GroupName, this, true, false, true );
    m_AutoBoundsFlag.SetDescript( "Automatically sets Planar Start and End locations" );

    m_PlanarStartLocation.Init( "PlanarStartLocation", m_GroupName, this, 0, -1e12, 1e12 );
    m_PlanarStartLocation.SetDescript( "Planar Start Location" );

    m_PlanarEndLocation.Init( "PlanarEndLocation", m_GroupName, this, 10, -1e12, 1e12 );
    m_PlanarEndLocation.SetDescript( "Planar End Location" );

    m_PlanarMeasureDuct.Init( "MeasureDuctFlag", m_GroupName, this, false, false, true );
    m_PlanarMeasureDuct.SetDescript( "Flag to measure negative area inside positive areas" );

    // Projected Area
    m_TargetHullFlag.Init( "TargetHullFlag", m_GroupName, this, false, false, true );
    m_BoundaryEnableFlag.Init( "BoundaryEnableFlag", m_GroupName, this, false, false, true );
    m_BoundaryHullFlag.Init( "BoundaryHullFlag", m_GroupName, this, false, false, true );
    m_DiskSegmentBreakdownFlag.Init( "DiskSegmentBreakdownFlag", m_GroupName, this, false, false, true );
    m_DirectionType.Init( "DirectionType", m_GroupName, this, vsp::X_PROJ, vsp::X_PROJ, vsp::NUM_PROJ_DIR_OPTIONS - 1 );

    // Legacy file output
    m_CompGeomTxtFileFlag.Init( "CompGeomTxtFileFlag", m_GroupName, this, false, false, true );
    m_CompGeomTxtFileFlag.SetDescript( "Flag to write the CompGeom txt file" );

    m_CompGeomCsvFileFlag.Init( "CompGeomCsvFileFlag", m_GroupName, this, false, false, true );
    m_CompGeomCsvFileFlag.SetDescript( "Flag to write the CompGeom csv file" );

    m_SliceTxtFileFlag.Init( "SliceTxtFileFlag", m_GroupName, this, false, false, true );
    m_SliceTxtFileFlag.SetDescript( "Flag to write the planar slice txt file" );

    m_ProjAreaCsvFileFlag.Init( "ProjAreaCsvFileFlag", m_GroupName, this, false, false, true );
    m_ProjAreaCsvFileFlag.SetDescript( "Flag to write the projected area csv file" );

    m_MassPropTxtFileFlag.Init( "MassPropTxtFileFlag", m_GroupName, this, false, false, true );
    m_MassPropTxtFileFlag.SetDescript( "Flag to write the mass properties txt file" );

    m_GeometryAnalysisType.Init( "IntererenceCheckType", m_GroupName, this, vsp::COMP_GEOM, vsp::EXTERNAL_INTERFERENCE, vsp::NUM_INTERFERENCE_TYPES - 1 );

    m_LastResultValue.Init( "LastResult", m_GroupName, this, 0.0, -1e12, 1e12 );
}

GeometryAnalysisCase::~GeometryAnalysisCase()
{
    RemoveAllAzEl();
}

void GeometryAnalysisCase::Update()
{
    UpdateTargetTypes();
    UpdateExtentType();

    if ( m_SymmRotX() )
    {
        m_RotXn = -m_RotXp();
    }
    if ( m_SymmRotY() )
    {
        m_RotYn = -m_RotYp();
    }
    if ( m_SymmRotZ() )
    {
        m_RotZn = -m_RotZp();
    }

    if ( m_GeometryAnalysisType() == vsp::PROJ_AREA )
    {
        UpdateDirection();
    }

    if ( m_AutoBoundsFlag() )
    {
        m_PlanarStartLocation.Deactivate();
        m_PlanarEndLocation.Deactivate();
    }
    else
    {
        m_PlanarStartLocation.Activate();
        m_PlanarEndLocation.Activate();
    }

    UpdateDrawObj_Live();
}

// Force the primary and secondary target types the analysis type allows.  Evaluate calls this too,
// so a case set up through the API follows the same rules as one set up in the GUI.
void GeometryAnalysisCase::UpdateTargetTypes()
{
    // Primary must be singular geometry type -- no Set or Mode allowed.
    if ( m_GeometryAnalysisType() == vsp::GEAR_CG_TIPBACK_ANALYSIS ||
         m_GeometryAnalysisType() == vsp::GEAR_WEIGHT_DISTRIBUTION_ANALYSIS ||
         m_GeometryAnalysisType() == vsp::GEAR_TIPOVER_ANALYSIS ||
         m_GeometryAnalysisType() == vsp::AERO_CENTER )
    {
        m_PrimaryType = vsp::GEOM_TARGET;
    }
    else if ( m_PrimaryType() == vsp::MODE_TARGET && ModeMgr.GetNumModes() == 0 )
    {
        m_PrimaryType = vsp::SET_TARGET;
    }

    // Dual-geometry analyses that require special geometry for secondary
    if ( m_GeometryAnalysisType() == vsp::PLANE_2PT_ANGLE_INTERFERENCE ||
         m_GeometryAnalysisType() == vsp::PLANE_1PT_ANGLE_INTERFERENCE ||
         m_GeometryAnalysisType() == vsp::GEAR_TURN_ANALYSIS ||
         m_GeometryAnalysisType() == vsp::CCE_INTERFERENCE ||
         m_GeometryAnalysisType() == vsp::RISK_ANGLE )
    {
        m_SecondaryType = vsp::GEOM_TARGET;
    }
    else if ( m_GeometryAnalysisType() == vsp::PLANE_STATIC_DISTANCE_INTERFERENCE )
    {
        if ( m_SecondaryType() != vsp::Z_TARGET )
        {
            m_SecondaryType = vsp::GEOM_TARGET;
        }
    }
    // Only Plane Min/Max Distance takes a Z plane and only From Point Visibility a point.
    else if ( m_SecondaryType() == vsp::Z_TARGET ||
              ( m_SecondaryType() == vsp::XYZ_TARGET && m_GeometryAnalysisType() != vsp::VISIBLE_FROM_POINT_ANALYSIS ) )
    {
        m_SecondaryType = vsp::SET_TARGET;
    }
}

// The extents a swept volume can take: a translating joint secondary slides between its limits,
// anything else moves by the displacement.
void GeometryAnalysisCase::GetExtentTypes( vector < int > &types ) const
{
    types.clear();
    types.push_back( vsp::EXTENT_FORWARD_INF );
    types.push_back( vsp::EXTENT_REVERSE_INF );

    bool min_set;
    bool max_set;
    double start;
    double end;
    if ( GetSecondaryTranslatingJoint( min_set, start, max_set, end ) )
    {
        if ( min_set && max_set )
        {
            types.push_back( vsp::EXTENT_SLIDER_FULL );
        }
        if ( min_set )
        {
            types.push_back( vsp::EXTENT_SLIDER_BEFORE );
        }
        if ( max_set )
        {
            types.push_back( vsp::EXTENT_SLIDER_AFTER );
        }
    }
    else
    {
        types.push_back( vsp::EXTENT_FORWARD_FINITE );
        types.push_back( vsp::EXTENT_REVERSE_FINITE );
    }
}

// An extent the secondary no longer offers falls back to the first one.
void GeometryAnalysisCase::UpdateExtentType()
{
    if ( m_GeometryAnalysisType() != vsp::LINEAR_SWEPT_VOLUME_ANALYSIS )
    {
        return;
    }

    vector < int > types;
    GetExtentTypes( types );
    if ( !vector_contains_val( types, m_ExtentType() ) )
    {
        m_ExtentType = types[ 0 ];
    }
}

void GeometryAnalysisCase::UpdateDirection()
{
    vec3d dir = ProjectionMgr.GetDirection( m_DirectionType(), m_DirectionGeomID );

    switch ( m_DirectionType() )
    {
        case vsp::X_PROJ:
        case vsp::Y_PROJ:
        case vsp::Z_PROJ:
        case vsp::GEOM_PROJ:
            m_DispX = dir.x();
            m_DispY = dir.y();
            m_DispZ = dir.z();
            break;
    }
}

void GeometryAnalysisCase::AddAzEl( double az, double el )
{
    Parm* p = ParmMgr.CreateParm( vsp::PARM_DOUBLE_TYPE );
    if ( p )
    {
        int i = (int)m_VizAzimuthVec.size();
        char str[15];
        snprintf( str, sizeof( str ),  "Az_%d", i );
        p->Init( string( str ), m_GroupName, this, az, -180.0, 180.0 );
        p->SetDescript( "Discrete visibility Azimuth" );
        m_VizAzimuthVec.push_back( p );
    }

    p = ParmMgr.CreateParm( vsp::PARM_DOUBLE_TYPE );
    if ( p )
    {
        int i = (int)m_VizElevationVec.size();
        char str[15];
        snprintf( str, sizeof( str ),  "El_%d", i );
        p->Init( string( str ), m_GroupName, this, el, -90.0, 90.0 );
        p->SetDescript( "Discrete Visibility Elevation" );
        m_VizElevationVec.push_back( p );
    }
}

void GeometryAnalysisCase::RemoveAzEl( int indx )
{
    if ( indx >= 0 && indx < (int)m_VizAzimuthVec.size() )
    {
        delete m_VizAzimuthVec[ indx ];
        m_VizAzimuthVec.erase( m_VizAzimuthVec.begin() + indx );

        delete m_VizElevationVec[ indx ];
        m_VizElevationVec.erase( m_VizElevationVec.begin() + indx );
    }
}

void GeometryAnalysisCase::RemoveAllAzEl()
{
    for ( int i = 0; i < m_VizAzimuthVec.size(); i++ )
    {
        delete m_VizAzimuthVec[i];
    }
    m_VizAzimuthVec.clear();

    for ( int i = 0; i < m_VizElevationVec.size(); i++ )
    {
        delete m_VizElevationVec[i];
    }
    m_VizElevationVec.clear();
}

void GeometryAnalysisCase::RenameParms()
{
    for ( int i = 0; i < m_VizAzimuthVec.size(); i++ )
    {
        char str[15];
        snprintf( str, sizeof( str ),  "Az_%d", i );
        m_VizAzimuthVec[i]->SetName( string( str ) );

        snprintf( str, sizeof( str ),  "El_%d", i );
        m_VizElevationVec[i]->SetName( string( str ) );
    }
}

string GeometryAnalysisCase::GetPrimaryName() const
{
    // A Mode that is gone falls back to the primary set
    if ( m_PrimaryType() == vsp::SET_TARGET ||
         ( m_PrimaryType() == vsp::MODE_TARGET && !ModeMgr.GetMode( m_PrimaryModeID ) ) )
    {
        Vehicle *veh = VehicleMgr.GetVehicle();
        if ( veh )
        {
            vector < string > setNameVec = veh->GetSetNameVec();
            int pset = m_PrimarySet();
            if ( pset >= 0 && pset < setNameVec.size() )
            {
                return setNameVec[ pset ];
            }
        }
    }
    else if ( m_PrimaryType() == vsp::GEOM_TARGET )
    {
        Vehicle *veh = VehicleMgr.GetVehicle();
        if ( veh )
        {
            Geom *g = veh->FindGeom( m_PrimaryGeomID );
            if ( g )
            {
                return g->GetName();
            }
        }
    }
    else if ( m_PrimaryType() == vsp::MODE_TARGET )
    {
        Mode *m = ModeMgr.GetMode( m_PrimaryModeID );
        if ( m )
        {
            return m->GetName();
        }
    }

    return string();
}

string GeometryAnalysisCase::GetSecondaryName() const
{
    if ( m_SecondaryType() == vsp::SET_TARGET )
    {
        Vehicle *veh = VehicleMgr.GetVehicle();
        if ( veh )
        {
            vector < string > setNameVec = veh->GetSetNameVec();
            int pset = m_SecondarySet();
            if ( pset >= 0 && pset < setNameVec.size() )
            {
                return setNameVec[ pset ];
            }
        }
    }
    else if ( m_SecondaryType() == vsp::GEOM_TARGET )
    {
        Vehicle *veh = VehicleMgr.GetVehicle();
        if ( veh )
        {
            Geom *g = veh->FindGeom( m_SecondaryGeomID );
            if ( g )
            {
                return g->GetName();
            }
        }
    }

    return string();
}

// Whether the analysis reads the secondary at all.
bool GeometryAnalysisCase::UsesSecondary() const
{
    if ( m_GeometryAnalysisType() == vsp::EXTERNAL_SELF_INTERFERENCE ||
         m_GeometryAnalysisType() == vsp::GEAR_CG_TIPBACK_ANALYSIS ||
         m_GeometryAnalysisType() == vsp::GEAR_WEIGHT_DISTRIBUTION_ANALYSIS ||
         m_GeometryAnalysisType() == vsp::GEAR_TIPOVER_ANALYSIS ||
         m_GeometryAnalysisType() == vsp::VISIBLE_AT_SURF_ANALYSIS ||
         m_GeometryAnalysisType() == vsp::COMP_GEOM ||
         m_GeometryAnalysisType() == vsp::PLANAR_SLICE ||
         m_GeometryAnalysisType() == vsp::MASS_PROP ||
         m_GeometryAnalysisType() == vsp::AERO_CENTER ||
       ( m_GeometryAnalysisType() == vsp::PROJ_AREA &&
        !m_BoundaryEnableFlag() ) )
    {
        return false;
    }
    return true;
}

vector< TMesh* > GeometryAnalysisCase::GetPrimaryTMeshVec()
{
    BndBox bbox;
    return GetPrimaryTMeshVec( bbox );
}

vector< TMesh* > GeometryAnalysisCase::GetPrimaryTMeshVec( BndBox & bbox )
{
    vector< TMesh* > tmv;

    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_PrimaryType() == vsp::SET_TARGET || m_PrimaryType() == vsp::MODE_TARGET )
        {
            // A Mode that is gone falls back to the primary set
            int set = m_PrimarySet();

            if ( m_PrimaryType() == vsp::MODE_TARGET )
            {
                Mode *m = ModeMgr.GetMode( m_PrimaryModeID );
                if ( m )
                {
                    set = m->m_NormalSet();
                }
            }

            tmv = veh->CreateTMeshVec( set, bbox );
        }
        else if ( m_PrimaryType() == vsp::GEOM_TARGET )
        {
            tmv = veh->CreateTMeshVec( m_PrimaryGeomID, bbox );
        }
    }

    return tmv;
}

vector< TetraMassProp* > GeometryAnalysisCase::GetPrimaryTetraMassPropVec()
{
    vector< TetraMassProp* > pmv;

    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_PrimaryType() == vsp::SET_TARGET || m_PrimaryType() == vsp::MODE_TARGET )
        {
            // A Mode that is gone falls back to the primary set
            int set = m_PrimarySet();

            if ( m_PrimaryType() == vsp::MODE_TARGET )
            {
                Mode *m = ModeMgr.GetMode( m_PrimaryModeID );
                if ( m )
                {
                    set = m->m_NormalSet();
                }
            }

            pmv = veh->CreateTetraMassPropVec( set );
        }
        else if ( m_PrimaryType() == vsp::GEOM_TARGET )
        {
            pmv = veh->CreateTetraMassPropVec( m_PrimaryGeomID );
        }
    }

    return pmv;
}

vector< TMesh* > GeometryAnalysisCase::GetSecondaryTMeshVec()
{
    vector< TMesh* > tmv;
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::SET_TARGET )
        {
            int set = m_SecondarySet();

            tmv = veh->CreateTMeshVec( set );
        }
        else if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            tmv = veh->CreateTMeshVec( m_SecondaryGeomID );
        }
    }

    return tmv;
}

vector< TMesh* > GeometryAnalysisCase::GetHingeSecondaryTMeshVec()
{
    vector< TMesh* > tmv;
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::SET_TARGET )
        {
            int set = m_SecondarySet();

            tmv = veh->CreateTMeshVec( set );
        }
        else if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_SecondaryGeomID );

            if ( geom )
            {
                // This Geom, not what it copies: the descendants wanted are this one's.
                if ( Geom::CastTo< JointRole >( geom ) )
                {
                    vector < string > descendants;
                    geom->BuildRigidAttachedDescendantList( descendants );

                    tmv = veh->CreateTMeshVec( descendants );
                }
                else
                {
                    tmv = veh->CreateTMeshVec( m_SecondaryGeomID );
                }
            }
        }
    }

    return tmv;
}

BndBox GeometryAnalysisCase::GetPrimaryScaleIndependentBBox() const
{
    BndBox b;

    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_PrimaryType() == vsp::SET_TARGET || m_PrimaryType() == vsp::MODE_TARGET )
        {
            // A Mode that is gone falls back to the primary set
            int set = m_PrimarySet();

            if ( m_PrimaryType() == vsp::MODE_TARGET )
            {
                Mode *m = ModeMgr.GetMode( m_PrimaryModeID );
                if ( m )
                {
                    set = m->m_NormalSet();
                }
            }

            veh->GetScaleIndependentBBoxSet( set, b );
        }
        else if ( m_PrimaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_PrimaryGeomID );
            if ( geom )
            {
                b.Update( veh->GetScaleIndependentBndBox() );
            }
        }
    }

    return b;
}

bool GeometryAnalysisCase::GetPrimaryTwoPtSideContactPtsNormal( vec3d &p1, vec3d &p2, vec3d &normal )
{
    AuxiliaryRole* auxiliary_ptr = GetPrimaryAuxiliaryGeom();
    if ( auxiliary_ptr )
    {
        return auxiliary_ptr->GetTwoPtSideContactPtsNormal( p1, p2, normal );
    }
    return false;
}

bool GeometryAnalysisCase::GetPrimaryContactPointVecNormal( vector < vec3d > &ptvec, vec3d &normal )
{
    AuxiliaryRole* auxiliary_ptr = GetPrimaryAuxiliaryGeom();
    if ( auxiliary_ptr )
    {
        return auxiliary_ptr->GetContactPointVecNormal( ptvec, normal );
    }
    return false;
}

bool GeometryAnalysisCase::GetPrimaryCG( vec3d &cgnom, vector < vec3d > &cgbounds )
{
    AuxiliaryRole* auxiliary_ptr = GetPrimaryAuxiliaryGeom();
    if ( auxiliary_ptr )
    {
        return auxiliary_ptr->GetCG( cgnom, cgbounds );
    }
    return false;
}

AuxiliaryRole* GeometryAnalysisCase::GetPrimaryAuxiliaryGeom() const
{
    Vehicle *veh = VehicleMgr.GetVehicle();

    AuxiliaryRole* auxiliary_ptr = nullptr;

    if ( veh )
    {
        if ( m_PrimaryType() == vsp::SET_TARGET || m_PrimaryType() == vsp::MODE_TARGET )
        {
            // A Mode that is gone falls back to the primary set
            int set = m_PrimarySet();

            if ( m_PrimaryType() == vsp::MODE_TARGET )
            {
                Mode *m = ModeMgr.GetMode( m_PrimaryModeID );
                if ( m )
                {
                    set = m->m_NormalSet();
                }
            }

            // Find first AuxiliaryGeom in set
            vector<string> geom_vec = veh->GetGeomVec();
            for ( int i = 0 ; i < ( int )geom_vec.size() ; i++ )
            {
                Geom* geom = veh->FindGeom( geom_vec[i] );
                if ( geom )
                {
                    if ( geom->GetSetFlag( set ) )
                    {
                        AuxiliaryRole* aux = Geom::CastTo< AuxiliaryRole >( geom );
                        if ( aux )
                        {
                            auxiliary_ptr = aux;
                            break;
                        }
                    }
                }
            }
        }
        else if ( m_PrimaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_PrimaryGeomID );

            auxiliary_ptr = Geom::CastTo< AuxiliaryRole >( geom );
        }
    }

    return auxiliary_ptr;
}

bool GeometryAnalysisCase::GetPrimaryPtNormalMeanContactPtPivotAxisCG( vec3d &pt, vec3d &normal, vec3d &ptaxis, vec3d &axis, bool &usepivot, double &mintheta, double &maxtheta, vec3d &cgnom, vector < vec3d > &cgbounds ) const
{
    AuxiliaryRole* auxiliary_ptr = GetPrimaryAuxiliaryGeom();

    if ( auxiliary_ptr )
    {
        bool r1 = auxiliary_ptr->GetPtNormalMeanContactPtPivotAxis( pt, normal, ptaxis, axis, usepivot, mintheta, maxtheta );
        bool r2 = auxiliary_ptr->GetCG( cgnom, cgbounds );
        return r1 && r2;
    }
    return false;
}

// The secondary Geom's joint, when it translates, with its limits.
JointRole* GeometryAnalysisCase::GetSecondaryTranslatingJoint( bool &min_set, double &start, bool &max_set, double &end ) const
{
    if ( m_SecondaryType() == vsp::GEOM_TARGET )
    {
        Vehicle *veh = VehicleMgr.GetVehicle();
        if ( veh )
        {
            JointRole* joint = Geom::CastTo< JointRole >( veh->FindGeom( m_SecondaryGeomID ) );

            if ( joint && joint->GetJointTransMotion( min_set, start, max_set, end ) )
            {
                return joint;
            }
        }
    }
    return nullptr;
}

bool GeometryAnalysisCase::GetDisplacement( double dist, vec3d &dstart, vec3d &disp )
{
    // Axis and deflection from this Geom; limits from the joint.
    bool min_set;
    bool max_set;
    double start;
    double end;

    JointRole* joint = GetSecondaryTranslatingJoint( min_set, start, max_set, end );

    if ( joint )
    {
        vec3d dir = joint->GetJointAxis();

        const double pos = joint->GetJointTranslate();

        if ( m_ExtentType() == vsp::EXTENT_FORWARD_INF )
        {
            dstart.set_xyz( 0, 0, 0 );
            disp = dist * dir;
        }
        else if ( m_ExtentType() == vsp::EXTENT_REVERSE_INF )
        {
            dstart.set_xyz( 0, 0, 0 );
            disp = -dist * dir;
        }
        else if ( m_ExtentType() == vsp::EXTENT_SLIDER_FULL )
        {
            dstart = ( start - pos ) * dir;
            disp = ( end - start ) * dir;
        }
        else if ( m_ExtentType() == vsp::EXTENT_SLIDER_BEFORE )
        {
            dstart.set_xyz( 0, 0, 0 );
            disp = ( start - pos ) * dir;
        }
        else if ( m_ExtentType() == vsp::EXTENT_SLIDER_AFTER )
        {
            dstart.set_xyz( 0, 0, 0 );
            disp = ( end - pos ) * dir;
        }

        return true;
    }

    vec3d dir( m_DispX(), m_DispY(), m_DispZ() );

    dstart.set_xyz( 0, 0, 0 );
    if ( m_ExtentType() == vsp::EXTENT_FORWARD_INF )
    {
        dir.normalize();
        disp = dist * dir;
    }
    else if ( m_ExtentType() == vsp::EXTENT_REVERSE_INF )
    {
        dir.normalize();
        disp = -dist * dir;
    }
    else if ( m_ExtentType() == vsp::EXTENT_FORWARD_FINITE )
    {
        disp = dir;
    }
    else if ( m_ExtentType() == vsp::EXTENT_REVERSE_FINITE )
    {
        disp = -dir;
    }

    return true;
}

void GeometryAnalysisCase::HandleDispersion( const vec3d &disp, vector < vec3d > & dispvec )
{
    double tol = 1e-6;

    dispvec.clear();
    dispvec.push_back( disp );

    if ( std::abs( m_RotXp() ) > tol &&
         ( std::abs( disp.y() ) > tol || std::abs( disp.z() ) > tol ) )
    {
        Matrix4d mat;
        mat.rotateX( m_RotXp() );
        dispvec.push_back( mat.xform( disp ) );
    }

    if ( std::abs( m_RotYp() ) > tol &&
         ( std::abs( disp.x() ) > tol || std::abs( disp.z() ) > tol ) )
    {
        Matrix4d mat;
        mat.rotateY( m_RotYp() );
        dispvec.push_back( mat.xform( disp ) );
    }

    if ( std::abs( m_RotZp() ) > tol &&
         ( std::abs( disp.x() ) > tol || std::abs( disp.y() ) > tol ) )
    {
        Matrix4d mat;
        mat.rotateZ( m_RotZp() );
        dispvec.push_back( mat.xform( disp ) );
    }

    if ( std::abs( m_RotXn() ) > tol &&
         ( std::abs( disp.y() ) > tol || std::abs( disp.z() ) > tol ) )
    {
        Matrix4d mat;
        mat.rotateX( m_RotXn() );
        dispvec.push_back( mat.xform( disp ) );
    }

    if ( std::abs( m_RotYn() ) > tol &&
         ( std::abs( disp.x() ) > tol || std::abs( disp.z() ) > tol ) )
    {
        Matrix4d mat;
        mat.rotateY( m_RotYn() );
        dispvec.push_back( mat.xform( disp ) );
    }

    if ( std::abs( m_RotZn() ) > tol &&
         ( std::abs( disp.x() ) > tol || std::abs( disp.y() ) > tol ) )
    {
        Matrix4d mat;
        mat.rotateZ( m_RotZn() );
        dispvec.push_back( mat.xform( disp ) );
    }
}

bool GeometryAnalysisCase::GetSecondaryPt( vector < vec3d > &pt_vec, vector < TMesh* > & fov_vec )
{
    if ( m_SecondaryType() == vsp::XYZ_TARGET )
    {
        pt_vec.push_back( vec3d( m_SecondaryX(), m_SecondaryY(), m_SecondaryZ() ) );
        fov_vec.resize( pt_vec.size(), nullptr );
        return true;
    }
    else
    {
        Vehicle *veh = VehicleMgr.GetVehicle();
        if ( veh )
        {
            if ( m_SecondaryType() == vsp::GEOM_TARGET )
            {
                Geom* geom = veh->FindGeom( m_SecondaryGeomID );

                // A Clone of a human sees from its own eyes.
                HumanVertRole* human_ptr = Geom::CastTo< HumanVertRole >( geom );
                AuxiliaryRole* auxthis = Geom::CastTo< AuxiliaryRole >( geom );

                if ( human_ptr )
                {
                    human_ptr->BuildDesignEyeVec( pt_vec );
                    fov_vec.resize( pt_vec.size(), nullptr );
                    return true;
                }
                else if ( auxthis && auxthis->GetAuxiliaryMode() == vsp::AUX_GEOM_SUPER_CONE )
                {
                    const int n = geom->GetNumTotalSurfs();

                    pt_vec.resize( n );

                    fov_vec = geom->CreateTMeshVec( false );

                    for ( int i = 0; i < n; i++ )
                    {
                        pt_vec[ i ] = geom->CompPnt01( i, 1, 0 );

                        fov_vec[ i ]->IgnoreUGreaterThan( 1.0 );
                        fov_vec[ i ]->FlattenInPlace();
                    }
                    return true;
                }
                else if ( geom )
                {
                    vector < Matrix4d > mat_vec = geom->GetTransMatVec();
                    for ( int i = 0 ; i < ( int )mat_vec.size() ; i++ )
                    {
                        pt_vec.push_back( mat_vec[ i ].xform( vec3d() ) );
                    }
                    fov_vec.resize( pt_vec.size(), nullptr );
                    return true;
                }
            }
            else if ( m_SecondaryType() == vsp::SET_TARGET )
            {
                int set = m_SecondarySet();

                vector < string > geom_vec = veh->GetGeomVec();
                for ( int i = 0 ; i < ( int )geom_vec.size() ; i++ )
                {
                    Geom* geom = veh->FindGeom( geom_vec[ i ] );
                    if ( geom )
                    {
                        if ( geom->GetSetFlag( set ) )
                        {
                            AuxiliaryRole* auxthis = Geom::CastTo< AuxiliaryRole >( geom );

                            if ( auxthis && auxthis->GetAuxiliaryMode() == vsp::AUX_GEOM_SUPER_CONE )
                            {
                                const int n = geom->GetNumTotalSurfs();

                                vector < TMesh* > fov = geom->CreateTMeshVec( false );

                                for ( int j = 0; j < n; j++ )
                                {
                                    pt_vec.push_back( geom->CompPnt01( j, 1, 0 ) );

                                    fov[ j ]->IgnoreUGreaterThan( 1.0 );
                                    fov[ j ]->FlattenInPlace();
                                    fov_vec.push_back( fov[ j ] );
                                }
                            }
                            else
                            {
                                vector < Matrix4d > mat_vec = geom->GetTransMatVec();
                                for ( int j = 0 ; j < ( int )mat_vec.size() ; j++ )
                                {
                                    pt_vec.push_back( mat_vec[ j ].xform( vec3d() ) );
                                    fov_vec.push_back( nullptr );
                                }
                            }
                        }
                    }
                }
                return true;
            }
        }
    }
    return false;
}

bool GeometryAnalysisCase::GetSecondaryPtNormal( vec3d &pt, vec3d &normal )
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_SecondaryGeomID );

            AuxiliaryRole* auxiliary_ptr = Geom::CastTo< AuxiliaryRole >( geom );
            GearContactRole* gear_ptr = Geom::CastTo< GearContactRole >( geom );

            if ( auxiliary_ptr )
            {
                return auxiliary_ptr->GetPtNormal( pt, normal );
            }
            else if ( gear_ptr )
            {
                gear_ptr->GetNominalPtNormalInWorld( pt, normal );
                return true;
            }
        }
    }
    return false;
}

bool GeometryAnalysisCase::GetSecondarySideContactPtRollAxisNormal( vec3d &pt, vec3d &axis, vec3d &normal, int &ysign )
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_SecondaryGeomID );

            AuxiliaryRole* auxiliary_ptr = Geom::CastTo< AuxiliaryRole >( geom );

            if ( auxiliary_ptr )
            {
                return auxiliary_ptr->GetSideContactPtRollAxisNormal( pt, axis, normal, ysign );
            }
        }
    }
    return false;
}


bool GeometryAnalysisCase::GetSecondaryPtNormalMeanContactPivotAxis( vec3d &pt, vec3d &normal, vec3d &ptaxis, vec3d &axis, bool &usepivot, double &mintheta, double &maxtheta )
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_SecondaryGeomID );

            AuxiliaryRole* auxiliary_ptr = Geom::CastTo< AuxiliaryRole >( geom );

            if ( auxiliary_ptr )
            {
                return auxiliary_ptr->GetPtNormalMeanContactPtPivotAxis( pt, normal, ptaxis, axis, usepivot, mintheta, maxtheta );
            }
        }
    }
    return false;
}

bool GeometryAnalysisCase::GetSecondaryPtNormalAftAxleAxis( double thetabogie, vec3d &pt, vec3d &normal, vec3d &ptaxis, vec3d &axis  )
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_SecondaryGeomID );

            AuxiliaryRole* auxiliary_ptr = Geom::CastTo< AuxiliaryRole >( geom );

            if ( auxiliary_ptr )
            {
                return auxiliary_ptr->GetPtNormalAftAxleAxis( thetabogie, pt, normal, ptaxis, axis );
            }
        }
    }
    return false;
}

bool GeometryAnalysisCase::GetSecondaryPtNormalFwdAxleAxis( double thetabogie, vec3d &pt, vec3d &normal, vec3d &ptaxis, vec3d &axis  )
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_SecondaryGeomID );

            AuxiliaryRole* auxiliary_ptr = Geom::CastTo< AuxiliaryRole >( geom );

            if ( auxiliary_ptr )
            {
                return auxiliary_ptr->GetPtNormalFwdAxleAxis( thetabogie, pt, normal, ptaxis, axis );
            }
        }
    }
    return false;
}

bool GeometryAnalysisCase::GetSecondarySpreadTri( vec3d &pt, vec3d &axis, vector < vec3d > &t, int &flip )
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            Geom* geom = veh->FindGeom( m_SecondaryGeomID );

            AuxiliaryRole* auxiliary_ptr = Geom::CastTo< AuxiliaryRole >( geom );

            if ( auxiliary_ptr )
            {
                return auxiliary_ptr->GetSpreadTri( pt, axis, t, flip );
            }
        }
    }
    return false;
}

// Legacy files a case can write, the suffix of each default name, and the XML node holding a name set.
static const int ga_file_types[] = { vsp::COMP_GEOM_TXT_TYPE, vsp::COMP_GEOM_CSV_TYPE, vsp::SLICE_TXT_TYPE, vsp::PROJ_AREA_CSV_TYPE, vsp::MASS_PROP_TXT_TYPE };
static const char *ga_file_suffixes[] = { "_CompGeom.txt", "_CompGeom.csv", "_Slice.txt", "_ProjArea.csv", "_MassProps.txt" };
static const char *ga_file_nodes[] = { "CompGeomTxtFileName", "CompGeomCsvFileName", "SliceTxtFileName", "ProjAreaCsvFileName", "MassPropTxtFileName" };
static const int ga_num_file_types = ( sizeof( ga_file_types ) / sizeof( ga_file_types[0] ) );

static int GAFileIndex( int file_type )
{
    for ( int i = 0; i < ga_num_file_types; i++ )
    {
        if ( ga_file_types[i] == file_type )
        {
            return i;
        }
    }
    return -1;
}

bool GeometryAnalysisCase::IsFileType( int file_type )
{
    return GAFileIndex( file_type ) >= 0;
}

// The name set for a file type, or its default when none is set.
string GeometryAnalysisCase::GetFileName( int file_type ) const
{
    unordered_map< int, string >::const_iterator it = m_FileNames.find( file_type );
    if ( it != m_FileNames.end() && !it->second.empty() )
    {
        return it->second;
    }
    return GetDefaultFileName( file_type );
}

// An empty name goes back to the default.
void GeometryAnalysisCase::SetFileName( int file_type, const string &fname )
{
    if ( IsFileType( file_type ) )
    {
        m_FileNames[ file_type ] = fname;
    }
}

// The model's file name without .vsp3, the case name, and the suffix the legacy analysis uses.
string GeometryAnalysisCase::GetDefaultFileName( int file_type ) const
{
    int indx = GAFileIndex( file_type );
    if ( indx < 0 )
    {
        return string();
    }

    string fname;
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        fname = veh->GetVSP3FileName();
    }

    int pos = fname.find( ".vsp3" );
    if ( pos >= 0 )
    {
        fname.erase( pos, fname.length() - 1 );
    }

    string cname = m_Name;
    StringUtil::change_space_to_underscore( cname );

    fname += "_" + cname + ga_file_suffixes[ indx ];
    return fname;
}

xmlNodePtr GeometryAnalysisCase::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr gcase_node = xmlNewChild( node, NULL, BAD_CAST"GeometryAnalysis", NULL );

    XmlUtil::AddStringNode( gcase_node, "PrimaryModeID", m_PrimaryModeID );
    XmlUtil::AddStringNode( gcase_node, "PrimaryGeomID", m_PrimaryGeomID );
    XmlUtil::AddStringNode( gcase_node, "SecondaryGeomID", m_SecondaryGeomID );
    XmlUtil::AddStringNode( gcase_node, "DirectionGeomID", m_DirectionGeomID );

    //===== Cutout Subsurfaces ====//
    xmlNodePtr cutoutSS_list_node = xmlNewChild( gcase_node, NULL, ( const xmlChar * )"CutoutSS_List", NULL );
    for ( int i = 0 ; i < ( int )m_CutoutVec.size() ; i++ )
    {
        xmlNodePtr cutoutSS_node = xmlNewChild( cutoutSS_list_node, NULL, ( const xmlChar * )"CutoutSS", NULL );
        XmlUtil::AddStringNode( cutoutSS_node, "cutoutSS_ID", m_CutoutVec[i] );
    }

    XmlUtil::AddIntNode( gcase_node, "NumAzEl", (int)m_VizAzimuthVec.size() );

    //===== Legacy File Names, Relative To The Model ====//
    Vehicle *veh = VehicleMgr.GetVehicle();
    for ( int i = 0; i < ga_num_file_types; i++ )
    {
        unordered_map< int, string >::const_iterator it = m_FileNames.find( ga_file_types[i] );
        if ( it != m_FileNames.end() && !it->second.empty() )
        {
            string fname = it->second;
            if ( veh )
            {
                veh->MakeRelativePath( fname );
            }
            // A path with no relative form, such as one on another drive, stays as it is.
            if ( fname.empty() )
            {
                fname = it->second;
            }
            XmlUtil::AddStringNode( gcase_node, ga_file_nodes[i], fname );
        }
    }

    ParmContainer::EncodeXml( gcase_node );

    return gcase_node;
}

xmlNodePtr GeometryAnalysisCase::DecodeXml( xmlNodePtr & node )
{
    m_PrimaryModeID = IDMgr.RemapRefID( XmlUtil::FindString( node, "PrimaryModeID", m_PrimaryModeID ) );
    m_PrimaryGeomID = IDMgr.RemapRefID( XmlUtil::FindString( node, "PrimaryGeomID", m_PrimaryGeomID ) );
    m_SecondaryGeomID = IDMgr.RemapRefID( XmlUtil::FindString( node, "SecondaryGeomID", m_SecondaryGeomID ) );
    m_DirectionGeomID = IDMgr.RemapRefID( XmlUtil::FindString( node, "DirectionGeomID", m_DirectionGeomID ) );

    //==== Cutout Subsurfaces ====//
    xmlNodePtr cutoutSS_list_node = XmlUtil::GetNode( node, "CutoutSS_List", 0 );

    if ( cutoutSS_list_node )
    {
        vector< xmlNodePtr > cutoutSS_nodes = XmlUtil::GetNodes( cutoutSS_list_node, "CutoutSS" );
        int num_cutoutSS = ( int )cutoutSS_nodes.size();
        for ( int i = 0 ; i < num_cutoutSS ; i++ )
        {
            xmlNodePtr cutoutSS_node = cutoutSS_nodes[i];
            string new_cutoutSS = IDMgr.RemapRefID( XmlUtil::FindString( cutoutSS_node, "cutoutSS_ID", string() ) );
            m_CutoutVec.push_back( new_cutoutSS );
        }
    }

    int npt = XmlUtil::FindInt( node, "NumAzEl", 0 );

    while ( m_VizAzimuthVec.size() < npt )
    {
        AddAzEl( 0, 0 );
    }

    //===== Legacy File Names, Relative To The Model ====//
    Vehicle *veh = VehicleMgr.GetVehicle();
    for ( int i = 0; i < ga_num_file_types; i++ )
    {
        string fname = XmlUtil::FindString( node, ga_file_nodes[i], string() );
        if ( !fname.empty() )
        {
            if ( veh )
            {
                veh->MakeAbsolutePath( fname );
            }
            m_FileNames[ ga_file_types[i] ] = fname;
        }
    }

    ParmContainer::DecodeXml( node );

    return node;
}

string GeometryAnalysisCase::Evaluate()
{
    m_LastResultValue = 1.0;
    m_LastResult.clear();

    DeleteTMeshVec( m_TMeshVec );
    DeleteTMeshVec( m_SliceTMeshVec );
    m_LinePtsVec.clear();
    m_PointsVec.clear();

    UpdateTargetTypes();
    UpdateExtentType();

    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_PrimaryType() == vsp::MODE_TARGET )
        {
            Mode *m = ModeMgr.GetMode( m_PrimaryModeID );
            if ( m )
            {
                m->ApplySettings();
                // fullupdate = false skips feature lines, subsurfaces, and structured tessellation.
                veh->Update( false );
            }
        }

        vector< TMesh* > primary_tmv;
        vector< TMesh* > secondary_tmv;

        // The tags each mesh is given as it is intersected.
        MeshTagTable primary_tags;
        MeshTagTable secondary_tags;

        switch ( m_GeometryAnalysisType() )
        {
            case vsp::EXTERNAL_INTERFERENCE:
            {
                primary_tmv = GetPrimaryTMeshVec();
                secondary_tmv = GetSecondaryTMeshVec();
                SetModelLenToBox( primary_tmv, secondary_tmv );
                if ( !primary_tmv.empty() && !secondary_tmv.empty() )
                {
                    Results *res = ResultsMgr.CreateResults( "External_Interference", "External interference check." );
                    if ( res )
                    {
                        m_LastResult = res->GetID();
                        ExteriorInterferenceCheck( primary_tmv, secondary_tmv, m_LastResult, m_TMeshVec );
                        m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                    }
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary or secondary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::PACKAGING_INTERFERENCE:
            {
                primary_tmv = GetPrimaryTMeshVec();
                secondary_tmv = GetSecondaryTMeshVec();
                SetModelLenToBox( primary_tmv, secondary_tmv );
                if ( !primary_tmv.empty() && !secondary_tmv.empty() )
                {
                    m_LastResult = PackagingInterferenceCheck( primary_tmv, secondary_tmv, m_TMeshVec );
                    m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary or secondary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::EXTERNAL_SELF_INTERFERENCE:
            {
                primary_tmv = GetPrimaryTMeshVec();
                SetModelLenToBox( primary_tmv );
                if ( !primary_tmv.empty() )
                {
                    m_LastResult = ExteriorSelfInterferenceCheck( primary_tmv, m_TMeshVec );
                    m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::PLANE_STATIC_DISTANCE_INTERFERENCE:
            {
                Results *res = ResultsMgr.CreateResults( "Static_Plane_Distance_Interference", "Static point plane distance interference check." );
                if( res )
                {
                    m_LastResult = res->GetID();
                    primary_tmv = GetPrimaryTMeshVec();
                    SetModelLenToBox( primary_tmv );

                    if ( !primary_tmv.empty() )
                    {
                        CSGMesh( primary_tmv, primary_tags );
                        FlattenTMeshVec( primary_tmv );

                        TMesh *primary_tm = MergeTMeshVec( primary_tmv );
                        primary_tm->LoadBndBox();

                        bool success = false;

                        vec3d org, norm;
                        if ( m_SecondaryType() == vsp::Z_TARGET )
                        {
                            org.set_z( m_SecondaryZGround() );
                            norm.set_z( 1 );
                            success = true;
                        }
                        else
                        {
                            success = GetSecondaryPtNormal( org, norm );
                        }

                        if ( success )
                        {
                            // Create MeshGeom of matching plane.
                            // Vehicle * veh = VehicleMgr.GetVehicle();
                            // string meshid = veh->AddMeshGeom( vsp::SET_NONE, vsp::SET_NONE, false );
                            // Geom* geom_ptr = veh->FindGeom( meshid );
                            // MeshGeom *mg = dynamic_cast<  MeshGeom* > ( geom_ptr );
                            // mg->m_TMeshVec.push_back( MakeSlice( org, norm, 10 ) );
                            // mg->m_SurfDirty = true;
                            // mg->Update();

                            PlaneInterferenceCheck( primary_tm, org, norm, m_LastResult, m_TMeshVec );
                            m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );

                            bool interference_flag = true;
                            NameValData* nvd = res->FindPtr( "Interference", 0 );
                            if( nvd )
                            {
                                interference_flag = nvd->GetBool( 0 );
                            }

                            // When interference_flag is true, primary_tm has been placed in m_TMeshVec
                            if ( !interference_flag )
                            {
                                delete primary_tm;
                            }
                        }
                        else
                        {
                            MessageData errMsgData;
                            errMsgData.m_String = "Error";
                            errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                            char buf[255];
                            snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                            errMsgData.m_StringVec.emplace_back( string( buf ) );

                            MessageMgr::getInstance().SendAll( errMsgData );
                        }
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                break;
            }
            case vsp::PLANE_2PT_ANGLE_INTERFERENCE:
            {
                Results *res = ResultsMgr.CreateResults( "Plane_2pt_Angle_Interference", "Two point plane angle interference check." );
                if( res )
                {
                    m_LastResult = res->GetID();
                    primary_tmv = GetPrimaryTMeshVec();
                    SetModelLenToBox( primary_tmv );

                    if ( !primary_tmv.empty() )
                    {
                        CSGMesh( primary_tmv, primary_tags );
                        FlattenTMeshVec( primary_tmv );
                        TMesh *primary_tm = MergeTMeshVec( primary_tmv );
                        primary_tm->LoadBndBox();

                        vec3d pivot_org, pivot_norm;
                        vec3d pivot_ptaxis, pivot_axis;
                        bool usepivot = false;
                        double mintheta, maxtheta;
                        if ( GetSecondaryPtNormalMeanContactPivotAxis( pivot_org, pivot_norm, pivot_ptaxis, pivot_axis, usepivot, mintheta, maxtheta ) )
                        {
                            // Check un-rotated for collision
                            // If violated, intersect mesh, calculate volume, etc.
                            PlaneInterferenceCheck( primary_tm, pivot_org, pivot_norm, m_LastResult, m_TMeshVec );

                            bool interference_flag = true;
                            NameValData* nvd = res->FindPtr( "Interference", 0 );
                            if( nvd )
                            {
                                interference_flag = nvd->GetBool( 0 );
                            }

                            if ( !interference_flag )
                            {
                                int ccw = 1;
                                if ( m_SecondaryCCWFlag() )
                                {
                                    ccw = -1;
                                }

                                vector < vec3d > tip_pts;
                                vec3d p1, p2;

                                double tip_bogie = 1e12 * M_PI / 180;
                                double tip_wheel = 1e12 * M_PI / 180;;

                                bool skipwheel = false;

                                // Find if there are wheels (at lest) in tandem on bogie.
                                if ( usepivot )
                                {
                                    // Do tilt analysis
                                    tip_bogie = ccw * primary_tm->MinAngle( pivot_org, pivot_norm, pivot_ptaxis, pivot_axis, tip_bogie, ccw, p1, p2 );

                                    // Check back tilt limit
                                    if ( ccw > 0 && tip_bogie > maxtheta )
                                    {
                                        // If exceeded, set bogietheta to limit
                                        tip_bogie = maxtheta;
                                    }
                                    else if ( ccw < 0 && tip_bogie < mintheta )
                                    {
                                        // If exceeded, set bogietheta to limit
                                        tip_bogie = mintheta;
                                    }
                                    else
                                    {
                                        tip_pts.push_back( p1 );
                                        tip_pts.push_back( p2 );
                                        skipwheel = true;
                                    }
                                }
                                else
                                {
                                    tip_bogie = 0;
                                }

                                if ( !skipwheel )
                                {
                                    vec3d aft_org, aft_norm;
                                    vec3d aft_ptaxis, aft_axis;

                                    // Get aft axle parms
                                    if ( ccw > 0 )
                                    {
                                        // Ignore return value because we could not get here with wrong Geom types.
                                        (void) GetSecondaryPtNormalAftAxleAxis( tip_bogie, aft_org, aft_norm, aft_ptaxis, aft_axis );
                                    }
                                    else
                                    {
                                        // Ignore return value because we could nto get here with wrong Geom types.
                                        (void) GetSecondaryPtNormalFwdAxleAxis( tip_bogie, aft_org, aft_norm, aft_ptaxis, aft_axis );
                                    }

                                    // Do tilt analysis
                                    tip_wheel = ccw * primary_tm->MinAngle( aft_org, aft_norm, aft_ptaxis, aft_axis, tip_wheel, ccw, p1, p2 );
                                    tip_pts.push_back( p1 );
                                    tip_pts.push_back( p2 );

                                    vec3d p3 = pivot_ptaxis + RotateArbAxis( p2 - pivot_ptaxis, tip_bogie, pivot_axis );
                                    tip_pts.push_back( p2 );
                                    tip_pts.push_back( p3 );
                                }
                                else
                                {
                                    tip_wheel = 0;
                                }

                                double tip = ( tip_bogie + tip_wheel ) * 180.0 / M_PI;

                                res->Add( new NameValData( "CCW", m_SecondaryCCWFlag(), "CCW tip direction flag." ) );
                                res->Add( new NameValData( "TipBogie", tip_bogie * 180.0 / M_PI, "Bogie tip angle to contact." ) );
                                res->Add( new NameValData( "TipWheel", tip_wheel * 180.0 / M_PI, "Wheel tip angle to contact." ) );
                                res->Add( new NameValData( "Tip", tip, "Total tip angle to contact." ) );
                                res->Add( new NameValData( "TipPts", tip_pts, "Tip contact arc end points." ) );

                                // Over-write previous results values from planar distance check
                                nvd = res->FindPtr( "Con_Val", 0 );
                                if ( nvd )
                                {
                                    nvd->SetDoubleData( { tip } );
                                }

                                nvd = res->FindPtr( "Result", 0 );
                                if ( nvd )
                                {
                                    nvd->SetDoubleData( { tip } );
                                }

                                m_LinePtsVec.insert( m_LinePtsVec.end(), tip_pts.begin(), tip_pts.end() );

                                delete primary_tm;
                            }
                        }
                        else
                        {
                            MessageData errMsgData;
                            errMsgData.m_String = "Error";
                            errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                            char buf[255];
                            snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                            errMsgData.m_StringVec.emplace_back( string( buf ) );

                            MessageMgr::getInstance().SendAll( errMsgData );
                        }
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                break;
            }
            case vsp::PLANE_1PT_ANGLE_INTERFERENCE:
            {
                Results *res = ResultsMgr.CreateResults( "Plane_1pt_Angle_Interference", "One point plane angle interference check." );
                if( res )
                {
                    m_LastResult = res->GetID();
                    primary_tmv = GetPrimaryTMeshVec();
                    SetModelLenToBox( primary_tmv );

                    if ( !primary_tmv.empty() )
                    {
                        CSGMesh( primary_tmv, primary_tags );
                        FlattenTMeshVec( primary_tmv );
                        TMesh *primary_tm = MergeTMeshVec( primary_tmv );
                        primary_tm->LoadBndBox();

                        vec3d pt, normal;
                        vec3d roll_axis;
                        int ysign;
                        if ( GetSecondarySideContactPtRollAxisNormal( pt, roll_axis, normal, ysign ) )
                        {
                            // Check un-rotated for collision
                            // If violated, intersect mesh, calculate volume, etc.
                            PlaneInterferenceCheck( primary_tm, pt, normal, m_LastResult, m_TMeshVec );

                            bool interference_flag = true;
                            NameValData* nvd = res->FindPtr( "Interference", 0 );
                            if( nvd )
                            {
                                interference_flag = nvd->GetBool( 0 );
                            }

                            if ( !interference_flag )
                            {
                                int ccw = -ysign;

                                vector < vec3d > tip_pts;
                                vec3d p1, p2;

                                double roll = 1e12 * M_PI / 180;

                                // Do tilt analysis
                                roll = ccw * primary_tm->MinAngle( pt, normal, pt, roll_axis, roll, ccw, p1, p2 );

                                tip_pts.push_back( p1 );
                                tip_pts.push_back( p2 );

                                res->Add( new NameValData( "RollAngle", roll * 180.0 / M_PI, "Roll angle to contact." ) );
                                res->Add( new NameValData( "RollPts", tip_pts, "Roll contact arc end points." ) );

                                // Over-write previous results values from planar distance check
                                nvd = res->FindPtr( "Con_Val", 0 );
                                if ( nvd )
                                {
                                    nvd->SetDoubleData( { roll * 180.0 / M_PI } );
                                }

                                nvd = res->FindPtr( "Result", 0 );
                                if ( nvd )
                                {
                                    nvd->SetDoubleData( { roll * 180.0 / M_PI } );
                                }

                                m_LinePtsVec.insert( m_LinePtsVec.end(), tip_pts.begin(), tip_pts.end() );

                                delete primary_tm;
                            }
                        }
                        else
                        {
                            MessageData errMsgData;
                            errMsgData.m_String = "Error";
                            errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                            char buf[255];
                            snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                            errMsgData.m_StringVec.emplace_back( string( buf ) );

                            MessageMgr::getInstance().SendAll( errMsgData );
                        }
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                break;
            }
            case vsp::RISK_ANGLE:
            {
                Results *res = ResultsMgr.CreateResults( "Risk_Angle", "Thrown debris risk angle analysis." );
                if( res )
                {
                    m_LastResult = res->GetID();
                    primary_tmv = GetPrimaryTMeshVec();
                    SetModelLenToBox( primary_tmv );

                    if ( !primary_tmv.empty() )
                    {
                        CSGMesh( primary_tmv, primary_tags );
                        FlattenTMeshVec( primary_tmv );
                        TMesh *primary_tm = MergeTMeshVec( primary_tmv );
                        DeleteTMeshVec( primary_tmv );
                        primary_tm->LoadBndBox();

                        vec3d ptaxis;
                        vec3d axis;
                        vector < vec3d > t;
                        TMesh *tm = new TMesh();

                        int flip;
                        if ( GetSecondarySpreadTri( ptaxis, axis, t, flip ) )
                        {
                            vector < double > ang;
                            vector < int > offset;

                            for ( int it = 0; it < 2; it++ )
                            {
                                int ioffset = it * 3;
                                vec3d &v0 = t[0 + ioffset];
                                vec3d &v1 = t[1 + ioffset];
                                vec3d &v2 = t[2 + ioffset];

                                vec3d norm = cross( v1 - v0, v2 - v0 );
                                norm.normalize();

                                vector < int > ccwvec = {1, -1};
                                for ( int idir = 0; idir < ccwvec.size(); idir++ )
                                {
                                    int ccw = ccwvec[ idir ];

                                    vec3d p1, p2;

                                    double theta = ccw * primary_tm->MinAngleTri( norm, v0, v1, v2, ptaxis, axis, std::numeric_limits<double>::quiet_NaN(), ccw, p1, p2 );

                                    if ( !std::isnan( theta ) )
                                    {
                                        vec3d r0 = ptaxis + RotateArbAxis( v0 - ptaxis, -theta, axis );
                                        vec3d r1 = ptaxis + RotateArbAxis( v1 - ptaxis, -theta, axis );
                                        vec3d r2 = ptaxis + RotateArbAxis( v2 - ptaxis, -theta, axis );
                                        tm->AddTri( r0, r1, r2, 0 );

                                        ang.push_back( clampCyclic( -flip * theta , 0.0, 2.0 * M_PI ) );

                                        offset.push_back( ioffset );
                                    }
                                }
                            }

                            if ( ang.empty() )
                            {
                                res->Add( new NameValData( "Result", 0.0, "Risk angle" ) );
                            }
                            else
                            {
                                vector < double > angs = ang;
                                std::sort( angs.begin(), angs.end(), angle_less );

                                double th1 = angs.front();
                                double th2 = angs.back();
                                double dth = std::remainder( th2 - th1, 2.0 * M_PI );

                                vector < double > keep = { th1, th2 };

                                for ( int i = 0; i < ang.size(); i++ )
                                {
                                    if ( !vector_contains_val( keep, ang[i] ) )
                                    {
                                        tm->m_TVec[i]->m_IgnoreTriFlag = true;
                                    }
                                }
                                tm->FlattenInPlace();

                                vector < double > startend = { th1 * 180.0 / M_PI, th2 * 180.0 / M_PI };
                                res->Add( new NameValData( "StartEnd", startend, "Release angle to contact start and end." ) );

                                res->Add( new NameValData( "Result", dth * 180.0 / M_PI, "Risk angle" ) );
                                m_TMeshVec.push_back( tm );
                            }

                            m_TMeshVec.push_back( tm );
                        }
                        else
                        {
                            MessageData errMsgData;
                            errMsgData.m_String = "Error";
                            errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                            char buf[255];
                            snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                            errMsgData.m_StringVec.emplace_back( string( buf ) );

                            MessageMgr::getInstance().SendAll( errMsgData );
                        }
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                break;
            }
            case vsp::GEAR_CG_TIPBACK_ANALYSIS:
            {
                Results *res = ResultsMgr.CreateResults( "Gear_CG_Tipback", "Gear / CG tipback angle analysis." );
                if( res )
                {
                    m_LastResult = res->GetID();

                    vec3d pt, normal, ptaxis, axis;
                    bool usepivot;
                    double mintheta, maxtheta;

                    vec3d cgnom;
                    vector < vec3d > cgbounds;
                    if ( GetPrimaryPtNormalMeanContactPtPivotAxisCG( pt, normal, ptaxis, axis, usepivot, mintheta, maxtheta, cgnom, cgbounds ) )
                    {
                        vec3d p0, p1;
                        double anglenominal = tipback( cgnom, normal, ptaxis, axis, p0, p1 );

                        vector < vec3d > tip_pts;
                        tip_pts.reserve( 12 );
                        tip_pts.push_back( p0 );
                        tip_pts.push_back( p1 );
                        tip_pts.push_back( p0 );
                        tip_pts.push_back( cgnom );


                        double anglemin = 10;
                        double anglemax = -10;
                        vec3d p0min, p1min;
                        vec3d p0max, p1max;
                        int imin;
                        int imax;

                        for ( int i = 0; i < cgbounds.size(); ++i )
                        {
                            double angle = tipback( cgbounds[i], normal, ptaxis, axis, p0, p1 );
                            if ( angle < anglemin )
                            {
                                anglemin = angle;
                                p0min = p0;
                                p1min = p1;
                                imin = i;
                            }
                            if ( angle > anglemax )
                            {
                                anglemax = angle;
                                p0max = p0;
                                p1max = p1;
                                imax = i;
                            }
                        }

                        tip_pts.push_back( p0min );
                        tip_pts.push_back( p1min );
                        tip_pts.push_back( p0min );
                        tip_pts.push_back( cgbounds[ imin ] );

                        tip_pts.push_back( p0max );
                        tip_pts.push_back( p1max );
                        tip_pts.push_back( p0max );
                        tip_pts.push_back( cgbounds[ imax ] );

                        res->Add( new NameValData( "NominalTip", anglenominal * 180.0 / M_PI, "Nominal tipback angle." ) );
                        res->Add( new NameValData( "MinTip", anglemin * 180.0 / M_PI, "Minimum tipback angle." ) );
                        res->Add( new NameValData( "MaxTip", anglemax * 180.0 / M_PI, "Maximum tipback angle." ) );
                        res->Add( new NameValData( "Pts", tip_pts, "Tipback arc end points." ) );
                        res->Add( new NameValData( "Result", anglenominal * 180.0 / M_PI, "Interference result" ) );
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }

                m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                break;
            }
            case vsp::GEAR_WEIGHT_DISTRIBUTION_ANALYSIS:
            {
                Results *res = ResultsMgr.CreateResults( "Gear_Weight_Distribution", "Gear weight distribution analysis." );
                if( res )
                {
                    m_LastResult = res->GetID();

                    vec3d cgnom;
                    vector < vec3d > cgbounds;
                    bool s1 = GetPrimaryCG( cgnom, cgbounds );

                    vector < vec3d > ptvec;
                    vec3d normal;
                    bool s2 = GetPrimaryContactPointVecNormal( ptvec, normal );

                    if ( s1 && s2 )
                    {
                        vec3d resnom = weightdist( cgnom, ptvec, normal );
                        double minnom = resnom[ resnom.minor_comp() ];

                        vector < vec3d > resvec;
                        resvec.resize( cgbounds.size() );
                        for ( int i = 0; i < cgbounds.size(); ++i )
                        {
                            resvec[i] = weightdist( cgbounds[i], ptvec, normal );
                        }

                        // Empty points vector for results.
                        vector < vec3d > pts;
                        res->Add( new NameValData( "NominalReactions", resnom, "Gear reactions for nominal CG." ) );
                        res->Add( new NameValData( "ExcursionReactions", resvec, "Gear reactions for CG range." ) );
                        res->Add( new NameValData( "Pts", pts, "Not used." ) );
                        res->Add( new NameValData( "Result", minnom, "Smallest reaction for nominal CG (typically nose gear reaction)." ) );
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                break;
            }
            case vsp::GEAR_TIPOVER_ANALYSIS:
            {
                Results *res = ResultsMgr.CreateResults( "Gear_Tipover", "Gear tipover analysis." );
                if( res )
                {
                    m_LastResult = res->GetID();

                    vec3d cgnom;
                    vector < vec3d > cgbounds;
                    bool s1 = GetPrimaryCG( cgnom, cgbounds );

                    vec3d pa, pb, normal;
                    bool s2 = GetPrimaryTwoPtSideContactPtsNormal( pa, pb, normal );

                    if ( s1 && s2 )
                    {

                        vec3d ax = pb - pa;
                        ax.normalize();

                        vec3d p0, p1, p2;
                        double anglenominal = tipover( cgnom, normal, pa, ax, p0, p1 );

                        double l = dist( p0, cgnom );

                        vector < vec3d > tip_pts;
                        tip_pts.reserve( 12 );

                        tip_pts.push_back( p0 );
                        tip_pts.push_back( p1 );

                        tip_pts.push_back( p0 );
                        tip_pts.push_back( cgnom );

                        double anglemin = 10;
                        double anglemax = -10;
                        vec3d p0min, p1min;
                        vec3d p0max, p1max;
                        int imin;
                        int imax;

                        for ( int i = 0; i < cgbounds.size(); ++i )
                        {
                            double angle = tipover( cgbounds[i], normal, pa, ax, p0, p1 );
                            if ( angle < anglemin )
                            {
                                anglemin = angle;
                                p0min = p0;
                                p1min = p1;
                                imin = i;
                            }
                            if ( angle > anglemax )
                            {
                                anglemax = angle;
                                p0max = p0;
                                p1max = p1;
                                imax = i;
                            }
                        }

                        tip_pts.push_back( p0min );
                        tip_pts.push_back( p1min );
                        tip_pts.push_back( p0min );
                        tip_pts.push_back( cgbounds[ imin ] );

                        tip_pts.push_back( p0max );
                        tip_pts.push_back( p1max );
                        tip_pts.push_back( p0max );
                        tip_pts.push_back( cgbounds[ imax ] );

                        res->Add( new NameValData( "NominalTip", anglenominal * 180.0 / M_PI, "Nominal tipover angle." ) );
                        res->Add( new NameValData( "MinTip", anglemin * 180.0 / M_PI, "Minimum tipover angle." ) );
                        res->Add( new NameValData( "MaxTip", anglemax * 180.0 / M_PI, "Maximum tipover angle." ) );
                        res->Add( new NameValData( "Pts", tip_pts, "Tipover arc end points." ) );
                        res->Add( new NameValData( "Result", anglenominal * 180.0 / M_PI, "Interference result" ) );
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }

                m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                break;
            }
            case vsp::GEAR_TURN_ANALYSIS:
            {
                Results *res = ResultsMgr.CreateResults( "Gear_Turn", "Gear turn analysis." );
                if( res )
                {
                    m_LastResult = res->GetID();
                    primary_tmv = GetPrimaryTMeshVec();
                    SetModelLenToBox( primary_tmv );

                    if ( !primary_tmv.empty() )
                    {
                        CSGMesh( primary_tmv, primary_tags );
                        FlattenTMeshVec( primary_tmv );

                        TMesh *primary_tm = MergeTMeshVec( primary_tmv );
                        primary_tm->LoadBndBox();

                        bool success = false;
                        bool noturn = false;
                        if ( m_SecondaryType() == vsp::GEOM_TARGET )
                        {
                            Geom* geom = veh->FindGeom( m_SecondaryGeomID );

                            AuxiliaryRole* auxiliary_ptr = Geom::CastTo< AuxiliaryRole >( geom );
                            if ( auxiliary_ptr )
                            {
                                vec3d cor;
                                vec3d normal;
                                vector < double > rvec;
                                noturn = true;
                                if ( auxiliary_ptr->CalculateTurn(cor, normal, rvec) )
                                {


                                    vector < vec3d > distpts(2);
                                    double max_dist = -1;
                                    max_dist = primary_tm->MaxDistanceRay( cor, normal, max_dist, distpts[0], distpts[1] );


                                    vector < vec3d > pts;
                                    pts.push_back( cor );
                                    pts.push_back( cor + normal );

                                    int nseg = 36;

                                    vector < vec3d > cirpts;
                                    for ( int i = 0; i < rvec.size(); ++i )
                                    {
                                        MakeCircle( cor, normal, rvec[i], cirpts, nseg );
                                        pts.insert( pts.end(), cirpts.begin(), cirpts.end() );
                                    }

                                    MakeCircle( distpts[0], normal, max_dist, cirpts, nseg );
                                    pts.insert( pts.end(), cirpts.begin(), cirpts.end() );

                                    res->Add( new NameValData( "Pts", pts, "Visualization of rotation axis and swept circles." ) );
                                    res->Add( new NameValData( "COR", cor, "Center of rotation." ) );
                                    res->Add( new NameValData( "Axis", normal, "Axis of rotation." ) );
                                    res->Add( new NameValData( "GearTurnRadii", rvec, "Radii of gear turning circles." ) );
                                    res->Add( new NameValData( "MaxRadii", max_dist, "Maximum turning radius of primary geometry." ) );
                                    m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                                    success = true;
                                }
                            }
                        }

                        // A gear whose contact points name no bogie, or whose steered axle is
                        // parallel to the others, turns about no center.
                        if ( !success && noturn )
                        {
                            MessageData errMsgData;
                            errMsgData.m_String = "Error";
                            errMsgData.m_IntVec.push_back( vsp::VSP_INVALID_INPUT_VAL );
                            char buf[255];
                            snprintf( buf, sizeof( buf ), "Error:  %s's gear has no center of rotation: a contact point names no bogie, or no wheel is steered.", m_Name.c_str() );
                            errMsgData.m_StringVec.emplace_back( string( buf ) );

                            MessageMgr::getInstance().SendAll( errMsgData );
                        }
                        else if ( !success )
                        {
                            MessageData errMsgData;
                            errMsgData.m_String = "Error";
                            errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                            char buf[255];
                            snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                            errMsgData.m_StringVec.emplace_back( string( buf ) );

                            MessageMgr::getInstance().SendAll( errMsgData );
                        }
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                break;
            }
            case vsp::VISIBLE_FROM_POINT_ANALYSIS:
            {
                primary_tmv = GetPrimaryTMeshVec();
                SetModelLenToBox( primary_tmv );

                if ( !primary_tmv.empty() )
                {

                    vector < vec3d > cen_vec;
                    vector < TMesh* > fov_vec;
                    if ( GetSecondaryPt( cen_vec, fov_vec ) )
                    {
                        if ( m_DiscreteVisibilityFlag() )
                        {
                            if ( !m_VizAzimuthVec.empty() )
                            {
                                Results* res = ResultsMgr.CreateResults( "Point_Visibility", "Discrete visibility from a point." );
                                if( res )
                                {
                                    m_LastResult = res->GetID();
                                    vector < double > azvec;
                                    vector < double > elvec;

                                    for ( int i = 0; i < m_VizAzimuthVec.size(); ++i )
                                    {
                                        azvec.push_back( m_VizAzimuthVec[i]->Get() );
                                        elvec.push_back( m_VizElevationVec[i]->Get() );
                                    }

                                    DiscreteVisibility( primary_tmv, azvec, elvec, cen_vec, fov_vec, m_LastResult, m_CutoutVec );
                                }
                            }
                            else
                            {
                                MessageData errMsgData;
                                errMsgData.m_String = "Error";
                                errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                                char buf[255];
                                snprintf( buf, sizeof( buf ), "Error:  No discrete azimuth/elevations in %s.", m_Name.c_str() );
                                errMsgData.m_StringVec.emplace_back( string( buf ) );

                                MessageMgr::getInstance().SendAll( errMsgData );
                            }

                            DeleteTMeshVec( fov_vec );
                        }
                        else
                        {
                            m_LastResult = ProjectionMgr.PointVisibility( primary_tmv, cen_vec, fov_vec, m_TMeshVec, m_PolyVisibleFlag(), m_CutoutVec );
                            // PointVisibility deletes fov_vec
                        }

                        m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Wrong geom type in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::CCE_INTERFERENCE:
            {
                Results *res = ResultsMgr.CreateResults( "Carrier_Composite_Envelope_Interference", "Carrier composite envelope interference check." );
                if( res )
                {
                    m_LastResult = res->GetID();
                    primary_tmv = GetPrimaryTMeshVec();
                    secondary_tmv = GetSecondaryTMeshVec();
                    SetModelLenToBox( primary_tmv, secondary_tmv );

                    if ( !primary_tmv.empty() && !secondary_tmv.empty() )
                    {
                        CSGMesh( primary_tmv, primary_tags );
                        FlattenTMeshVec( primary_tmv );
                        TMesh *primary_tm = MergeTMeshVec( primary_tmv );
                        primary_tm->LoadBndBox();

                        TMesh *secondary_tm = new TMesh();
                        secondary_tm->CopyFlatten( secondary_tmv[0] );
                        secondary_tm->LoadBndBox();

                        CCEInterferenceCheck( primary_tm, secondary_tm, m_LastResult, m_TMeshVec );
                        m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Empty primary or secondary mesh in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                break;
            }
            case vsp::LINEAR_SWEPT_VOLUME_ANALYSIS:
            {
                primary_tmv = GetPrimaryTMeshVec();
                secondary_tmv = GetHingeSecondaryTMeshVec();
                SetModelLenToBox( primary_tmv, secondary_tmv );

                if ( !primary_tmv.empty() && !secondary_tmv.empty() )
                {
                    Results *res = ResultsMgr.CreateResults( "Linear_Swept_Volume_Interference", "Linear swept volume interference check." );
                    if( res )
                    {
                        m_LastResult = res->GetID();

                        CSGMesh( primary_tmv, primary_tags );
                        FlattenTMeshVec( primary_tmv );
                        TMesh *primary_tm = MergeTMeshVec( primary_tmv );
                        primary_tm->LoadBndBox();

                        BndBox bbox;
                        UpdateBBox( bbox, secondary_tmv );
                        primary_tm->UpdateBBox( bbox );

                        double dist = 1.1 * bbox.DiagDist();

                        vec3d dstart, disp;
                        GetDisplacement( dist, dstart, disp );

                        vector < vec3d > dispvec;
                        HandleDispersion( disp, dispvec );

                        Matrix4d T;
                        T.translatev( dstart );

                        TransformMeshVec( secondary_tmv, T );

                        CSGMesh( secondary_tmv, secondary_tags );
                        FlattenTMeshVec( secondary_tmv );
                        TMesh *secondary_tm = MergeTMeshVec( secondary_tmv );
                        secondary_tm->LoadBndBox();


                        SweptVolumeInterferenceCheck( primary_tm, secondary_tm, secondary_tags, dispvec, m_LastResult, m_TMeshVec );
                        m_LinePtsVec = ResultsMgr.GetVec3dResults( m_LastResult, "Pts", 0 );
                    }
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary or secondary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::VISIBLE_AT_SURF_ANALYSIS:
            {
                primary_tmv = GetPrimaryTMeshVec();
                SetModelLenToBox( primary_tmv );

                if ( !primary_tmv.empty() )
                {
                    Results* res = ResultsMgr.CreateResults( "Look_At_Visibility", "Visibility of a surface from a direction." );
                    if( res )
                    {
                        m_LastResult = res->GetID();

                        CSGMesh( primary_tmv, primary_tags, true );
                        FlattenTMeshVec( primary_tmv );
                        TMesh *primary_tm = MergeTMeshVec( primary_tmv );

                        vec3d dir = ToCartesian( vec3d( 1, -m_Azimuth() * M_PI / 180.0, -m_Elevation() * M_PI / 180.0 ) );

                        LookAtVisibility( primary_tm, primary_tags, dir, m_N2RefractionIndex(), m_LastResult, m_TMeshVec );
                    }
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::COMP_GEOM:
            {
                primary_tmv = GetPrimaryTMeshVec();
                SetModelLenToBox( primary_tmv );

                if ( !primary_tmv.empty() )
                {
                    Results* res = ResultsMgr.CreateResults( "WetArea_Volume", "Calculate wetted area and volume of geometry." );
                    if( res )
                    {
                        m_LastResult = res->GetID();

                        // Hold MeshInfo for communication from IntersectTrim to PostIntersectTrim
                        MeshInfo info;

                        // Mesh BBox output.
                        BndBox bbox;

                        // Debugging subsurface mesh output.
                        vector < TMesh* > subSurfVec;

                        // SubSurface whitelist.  Empty to allow all.
                        const vector < string > sub_vec;


                        IntersectTrim( primary_tmv, subSurfVec, bbox,
                                       /*degen*/ false, /* intSubsFlag */ m_UseSubSurfFlag(), /* halfFlag */ m_HalfMeshFlag(), /*deleteopen*/ false,
                                       sub_vec, primary_tags, res, info );

                        // Dummy to hold output DegenGeom, not used since 'degen' is false
                        vector< DegenGeom > dg;

                        PostIntersectTrim( primary_tmv, dg, /*degen*/ false, /* intSubsFlag */ m_UseSubSurfFlag(), primary_tags, info, res );

                        vector < double > wetareavec = ResultsMgr.GetDoubleResults( m_LastResult, "Total_Wet_Area", 0 );
                        if ( wetareavec.size() == 1 )
                        {
                            res->Add( new NameValData( "Result", wetareavec[ 0 ], "Wetted area result" ) );
                        }

                        if ( m_CompGeomTxtFileFlag() )
                        {
                            res->WriteCompGeomTxtFile( GetFileName( vsp::COMP_GEOM_TXT_TYPE ) );
                        }

                        if ( m_CompGeomCsvFileFlag() )
                        {
                            res->WriteCompGeomCsvFile( GetFileName( vsp::COMP_GEOM_CSV_TYPE ) );
                        }

                        m_TMeshVec = CopyTMeshVec( primary_tmv );

                        // Delete subsurface debugging meshes
                        DeleteTMeshVec(  subSurfVec );
                    }
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::PLANAR_SLICE:
            {
                BndBox bbox;
                primary_tmv = GetPrimaryTMeshVec( bbox );
                SetModelLenToBox( primary_tmv );

                if ( !primary_tmv.empty() )
                {
                    Results* res = ResultsMgr.CreateResults( "Planar_Slice", "Calculate planar slices and area distribution of geometry." );
                    if( res )
                    {
                        m_LastResult = res->GetID();

                        vector<TMesh*> slicevec;

                        vec3d norm_axis;
                        norm_axis[ m_SliceDir.Get() ] = 1;

                        AreaSlice( primary_tmv, slicevec, bbox, m_NumSlices(), norm_axis, m_AutoBoundsFlag(), m_PlanarStartLocation(), m_PlanarEndLocation(), m_PlanarMeasureDuct(), res );

                        m_TMeshVec = CopyTMeshVec( primary_tmv );
                        FlattenTMeshVec( m_TMeshVec );

                        m_SliceTMeshVec = slicevec;
                        FlattenTMeshVec( m_SliceTMeshVec );

                        vector < double > avec = ResultsMgr.GetDoubleResults( m_LastResult, "Slice_Area", 0 );
                        double maxarea = 0;
                        for ( int i = 0; i < avec.size(); i++ )
                        {
                            if ( avec[ i ] > maxarea )
                            {
                                maxarea = avec[ i ];
                            }
                        }
                        res->Add( new NameValData( "Result", maxarea, "Planar slice result" ) );

                        if ( m_SliceTxtFileFlag() )
                        {
                            res->WriteSliceFile( GetFileName( vsp::SLICE_TXT_TYPE ) );
                        }
                    }
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::PROJ_AREA:
            {
                // After the Mode, which can move the direction Geom.
                UpdateDirection();

                if ( !ProjectionMgr.CheckDirection( m_DirectionType(), m_DirectionGeomID, vec3d( m_DispX(), m_DispY(), m_DispZ() ) ) )
                {
                    break;
                }

                primary_tmv = GetPrimaryTMeshVec();

                if ( !primary_tmv.empty() )
                {
                    Results *res = ResultsMgr.CreateResults( "Projected_Area", "Projected area calculation." );
                    if ( res )
                    {
                        m_LastResult = res->GetID();

                        vec3d dir = vec3d( m_DispX(), m_DispY(), m_DispZ() );
                        vector < vector < vec3d > > solutionPolyVec3d;

                        if ( m_BoundaryEnableFlag() )
                        {
                            secondary_tmv = GetSecondaryTMeshVec();

                            if ( !secondary_tmv.empty() )
                            {
                                // Do bounded projected area calculations
                                if ( m_TargetHullFlag() )
                                {
                                    TMesh *tm = MakeConvexHull( primary_tmv );
                                    DeleteTMeshVec( primary_tmv );
                                    primary_tmv.push_back( tm );
                                }

                                if ( m_BoundaryHullFlag() )
                                {
                                    TMesh *tm = MakeConvexHull( secondary_tmv );
                                    DeleteTMeshVec( secondary_tmv );
                                    secondary_tmv.push_back( tm );
                                }

                                ProjectionMgr.Project( primary_tmv, secondary_tmv, dir, m_DiskSegmentBreakdownFlag(), res, m_TMeshVec, solutionPolyVec3d );
                            }
                            else
                            {
                                MessageData errMsgData;
                                errMsgData.m_String = "Error";
                                errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                                char buf[255];
                                snprintf( buf, sizeof( buf ), "Error:  Empty secondary mesh in %s.", m_Name.c_str() );
                                errMsgData.m_StringVec.emplace_back( string( buf ) );

                                MessageMgr::getInstance().SendAll( errMsgData );
                            }
                        }
                        else
                        {
                            // Do unbounded projected area calculations

                            if ( m_TargetHullFlag() )
                            {
                                TMesh *tm = MakeConvexHull( primary_tmv );
                                DeleteTMeshVec( primary_tmv );
                                primary_tmv.push_back( tm );
                            }

                            ProjectionMgr.Project( primary_tmv, dir, res, m_TMeshVec, solutionPolyVec3d  );
                        }

                        vector < double > avec = ResultsMgr.GetDoubleResults( m_LastResult, "Area", 0 );
                        if ( avec.size() == 1 )
                        {
                            res->Add( new NameValData( "Result", avec[ 0 ], "Projected area result" ) );
                        }

                        if ( m_ProjAreaCsvFileFlag() )
                        {
                            res->WriteCSVFile( GetFileName( vsp::PROJ_AREA_CSV_TYPE ) );
                        }

                        // Convert solutionPolyVec3d from vector of VSP_LINE_STRIP to VSP_LINES
                        for ( int i = 0; i < solutionPolyVec3d.size(); i++ )
                        {
                            for ( int k = 0; k < solutionPolyVec3d[i].size() - 1; k++ )
                            {
                                m_LinePtsVec.push_back( solutionPolyVec3d[ i ][ k ] );
                                m_LinePtsVec.push_back( solutionPolyVec3d[ i ][ k + 1 ] );
                            }
                        }

                    }
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::MASS_PROP:
            {

                primary_tmv = GetPrimaryTMeshVec();
                SetModelLenToBox( primary_tmv );

                if ( !primary_tmv.empty() )
                {
                    Results* res = ResultsMgr.CreateResults( "Mass_Properties", "Calculate mass properties of geometry." );
                    if( res )
                    {
                        m_LastResult = res->GetID();

                        vector<TMesh*> slicevec;
                        BndBox bbox;
                        vector<DegenGeom> dg;

                        double totalMass;
                        vec3d centerOfGrav;
                        vec3d IxxIyyIzz;
                        vec3d IxyIxzIyz;

                        vector < TetraMassProp* > pointMassVec = GetPrimaryTetraMassPropVec();

                        // This will clean up pointMassVec
                        MassSlice( primary_tmv, slicevec, bbox, dg, /*degen*/ false, m_NumSlices(), m_SliceDir(), totalMass, centerOfGrav, IxxIyyIzz, IxyIxzIyz, pointMassVec, res );

                        if ( m_MassPropTxtFileFlag() )
                        {
                            res->WriteMassProp( GetFileName( vsp::MASS_PROP_TXT_TYPE ) );
                        }

                        m_TMeshVec = CopyTMeshVec( primary_tmv );
                        FlattenTMeshVec( m_TMeshVec );

                        m_SliceTMeshVec = slicevec;
                        FlattenTMeshVec( m_SliceTMeshVec );
                    }
                }
                else
                {
                    MessageData errMsgData;
                    errMsgData.m_String = "Error";
                    errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                    char buf[255];
                    snprintf( buf, sizeof( buf ), "Error:  Empty primary mesh in %s.", m_Name.c_str() );
                    errMsgData.m_StringVec.emplace_back( string( buf ) );

                    MessageMgr::getInstance().SendAll( errMsgData );
                }
                break;
            }
            case vsp::AERO_CENTER:
            {
                if ( m_PrimaryType() == vsp::GEOM_TARGET )
                {

                    // Reference dimensions from the wing shown; name and CG from the Geom asked.
                    Geom *asked = veh->FindGeom( m_PrimaryGeomID );
                    WingGeom *behavior_wing = nullptr;
                    if ( asked )
                    {
                        behavior_wing = dynamic_cast < WingGeom* > ( asked->GetBehaviorGeom() );
                    }
                    if ( behavior_wing )
                    {
                        Results* res = ResultsMgr.CreateResults( "Aero_Center", "Calculate aero center of wing." );
                        if( res )
                        {
                            m_LastResult = res->GetID();

                            string fname_before = veh->getExportFileName( vsp::VSPAERO_VSPGEOM_TYPE );

                            string fname = asked->GetName();
                            StringUtil::change_space_to_underscore( fname );

                            fname += "_" + asked->GetID() + "_AERO_CENTER.vspgeom";

                            veh->setExportFileName( vsp::VSPAERO_VSPGEOM_TYPE, fname );
                            VSPAEROMgr.UpdateFilenames();

                            double Sref = behavior_wing->m_TotalArea();
                            double bref = behavior_wing->m_TotalSpan();
                            double cref = behavior_wing->m_MAC();

                            double xcg = asked->m_XLoc();
                            double ycg = asked->m_YLoc();
                            double zcg = asked->m_ZLoc();

                            // Here we use an instance of the analysis directly rather than the AnalysisMgr.
                            // This allows us to set all the settings without clobbering those stored in the
                            // AnalysisMgr instance of this analysis.
                            VSPAEROComputeGeometryAnalysis vspg;
                            vspg.SetDefaults();

                            vspg.m_Inputs.SetIntData( "GeomSet", { vsp::SET_NONE } );
                            vspg.m_Inputs.SetIntData( "ThinGeomSet", { vsp::SET_NONE } );
                            vspg.m_Inputs.SetStringData( "SingleGeomID", { m_PrimaryGeomID } );

                            // Remainder of Geometry inputs are default
                            vspg.m_Inputs.SetIntData( "NRef", { 0 } );
                            vspg.m_Inputs.SetIntData( "Symmetry", { 0 } );

                            vspg.m_Inputs.SetIntData( "UseModeFlag", { 0 } );
                            vspg.m_Inputs.SetStringData( "ModeID", { "NONE" } );

                            vspg.m_Inputs.SetDoubleData( "CullFrac", { 0.03 } );
                            vspg.m_Inputs.SetIntData( "CullFracFlag", { 0 } );
                            vspg.m_Inputs.SetIntData( "FindBodyWakesFlag", { 0 } );

                            string grid = vspg.Execute();

                            VSPAEROSweepAnalysis vspa;
                            vspa.SetDefaults();

                            vspa.m_Inputs.SetIntData( "GeomSet", { vsp::SET_NONE } );
                            vspa.m_Inputs.SetIntData( "ThinGeomSet", { vsp::SET_NONE } );

                            vspa.m_Inputs.SetDoubleData( "AlphaStart", { 0 } );
                            vspa.m_Inputs.SetDoubleData( "AlphaEnd", { 1 } );
                            vspa.m_Inputs.SetIntData( "AlphaNpts", { 2 } );

                            vspa.m_Inputs.SetDoubleData( "ReCref", { 1.0e7 } );

                            vspa.m_Inputs.SetDoubleData( "MachStart", { 0.0 } );

                            vspa.m_Inputs.SetIntData( "RefFlag", { vsp::MANUAL_REF } );
                            vspa.m_Inputs.SetDoubleData( "Sref", { Sref } );
                            vspa.m_Inputs.SetDoubleData( "bref", { bref } );
                            vspa.m_Inputs.SetDoubleData( "cref", { cref } );

                            vspa.m_Inputs.SetDoubleData( "Xcg", { xcg } );
                            vspa.m_Inputs.SetDoubleData( "Ycg", { ycg } );
                            vspa.m_Inputs.SetDoubleData( "Zcg", { zcg } );

                            vspa.m_Inputs.SetIntData( "FixedWakeFlag", { 1 } ); // 0
                            vspa.m_Inputs.SetIntData( "WakeNumIter", { 3 } );
                            vspa.m_Inputs.SetIntData( "NumWakeNodes", { 8 } );

                            // Redirec to null
                            vspa.m_Inputs.SetStringData( "RedirectFile", { "" } );

                            // Remainder of Geometry inputs are default
                            vspa.m_Inputs.SetIntData( "UseModeFlag", { 0 } );
                            vspa.m_Inputs.SetStringData( "ModeID", { "NONE" } );

                            vspa.m_Inputs.SetStringData( "WingID", { "NONE" } );
                            vspa.m_Inputs.SetIntData( "MACFlag", { 0 } );


                            vspa.m_Inputs.SetIntData( "SCurveFlag", { 0 } );

                            vspa.m_Inputs.SetIntData( "CGGeomSet", { vsp::SET_NONE } );
                            vspa.m_Inputs.SetIntData( "CGDegenSet", { vsp::SET_NONE } );
                            vspa.m_Inputs.SetIntData( "CGUseModeFlag", { 0 } );
                            vspa.m_Inputs.SetStringData( "CGModeID", { "NONE" } );
                            vspa.m_Inputs.SetIntData( "NumMassSlice", { 10 } );
                            vspa.m_Inputs.SetIntData( "MassSliceDir", { vsp::X_DIR } );

                            vspa.m_Inputs.SetDoubleData( "BetaStart", { 0.0 } );
                            vspa.m_Inputs.SetDoubleData( "BetaEnd", { 0.0 } );
                            vspa.m_Inputs.SetIntData( "BetaNpts", { 1 } );

                            vspa.m_Inputs.SetDoubleData( "MachEnd", { 0.0 } );
                            vspa.m_Inputs.SetIntData( "MachNpts", { 1 } );

                            vspa.m_Inputs.SetIntData( "NCPU", { 4 } );

                            vspa.m_Inputs.SetIntData( "UnsteadyType", { vsp::STABILITY_OFF } );
                            vspa.m_Inputs.SetIntData( "Symmetry", { 0 } );
                            vspa.m_Inputs.SetIntData( "2DFEMFlag", { 0 } );
                            vspa.m_Inputs.SetIntData( "TecplotFlag", { 0 } );
                            vspa.m_Inputs.SetIntData( "FromSteadyState", { 0 } );
                            vspa.m_Inputs.SetIntData( "GroundEffectToggle", { 0 } );
                            vspa.m_Inputs.SetDoubleData( "GroundEffect", { -1 } );
                            vspa.m_Inputs.SetDoubleData( "Vinf", { 100 } );
                            vspa.m_Inputs.SetDoubleData( "Rho", { 0.002377 } );

                            vspa.m_Inputs.SetDoubleData( "ReCrefEnd", { 2.0e7 } );
                            vspa.m_Inputs.SetIntData( "ReCrefNpts", { 1 } );
                            vspa.m_Inputs.SetIntData( "StallModel", { vsp::STALL_OFF } );
                            vspa.m_Inputs.SetDoubleData( "Clo2D", { 0 } );
                            vspa.m_Inputs.SetDoubleData( "CLMax2D", { 1 } );
                            vspa.m_Inputs.SetIntData( "FarDistToggle", { 0 } );
                            vspa.m_Inputs.SetDoubleData( "FarDist", { -1 } );
                            vspa.m_Inputs.SetIntData( "FreezeMultiPoleAtIteration", { 10000 } );
                            vspa.m_Inputs.SetIntData( "FreezeWakeAtIteration", { 10000 } );
                            vspa.m_Inputs.SetIntData( "FreezeWakeRootVortices", { 0 } );
                            vspa.m_Inputs.SetIntData( "ImplicitWake", { 0 } );
                            vspa.m_Inputs.SetIntData( "ImplicitWakeStartIteration", { 0 } );
                            vspa.m_Inputs.SetDoubleData( "WakeRelax", { 1 } );
                            vspa.m_Inputs.SetDoubleData( "ForwardGMRESConvergenceFactor", { 1 } );
                            vspa.m_Inputs.SetDoubleData( "AdjointGMRESConvergenceFactor", { 1 } );
                            vspa.m_Inputs.SetDoubleData( "NonLinearConvergenceFactor", { 1 } );
                            vspa.m_Inputs.SetDoubleData( "CoreSizeFactor", { 1 } );
                            vspa.m_Inputs.SetDoubleData( "FarAway", { 5 } );
                            vspa.m_Inputs.SetIntData( "UpdateMatrixPreconditioner", { 0 } );
                            vspa.m_Inputs.SetIntData( "UseWakeNodeMatrixPreconditioner", { 0 } );
                            vspa.m_Inputs.SetIntData( "QuadTreeBufferLevels", { 0 } );
                            vspa.m_Inputs.SetIntData( "PropBladesMode", { vsp::VSPAERO_PROP_STATIC } );
                            vspa.m_Inputs.SetIntData( "HoverRampFlag", { 0 } );
                            vspa.m_Inputs.SetDoubleData( "HoverRamp", { 0 } );
                            vspa.m_Inputs.SetIntData( "NumTimeSteps", { 25 } );
                            vspa.m_Inputs.SetIntData( "StartAveragingTimeStep", { 1 } );
                            vspa.m_Inputs.SetDoubleData( "TimeStepSize", { 1e-3 } );
                            vspa.m_Inputs.SetIntData( "AutoTimeStepFlag", { 1 } );
                            vspa.m_Inputs.SetIntData( "AutoTimeNumRevs", { 5 } );
                            vspa.m_Inputs.SetDoubleData( "Machref", { 0.3 } );
                            vspa.m_Inputs.SetDoubleData( "Vref", { 100 } );
                            vspa.m_Inputs.SetIntData( "ManualVrefFlag", { 0 } );
                            vspa.m_Inputs.SetIntData( "NoiseCalcFlag", { 0 } );
                            vspa.m_Inputs.SetIntData( "NoiseCalcType", { vsp::NOISE_FLYBY } );
                            vspa.m_Inputs.SetIntData( "NoiseUnits", { vsp::NOISE_SI } );
                            vspa.m_Inputs.SetIntData( "StopBeforeRun", { 0 } );

                            string rid = vspa.Execute();

                            // ResultsMgr.PrintResults( rid );
                            // ResultsMgr.PrintResults( grid );

                            Results *gres = ResultsMgr.FindResultsPtr( grid );
                            if ( gres )
                            {
                                NameValData * meshnvd = gres->FindPtr( "Mesh_GeomID", 0 );
                                vector < string > meshids = meshnvd->GetStringData();
                                if ( !meshids.empty() )
                                {
                                    veh->DeleteGeomVec( { meshids[0] } );
                                }
                            }

                            Results *vres = ResultsMgr.FindResultsPtr( rid );

                            if ( vres )
                            {
                                NameValData * resvecnvd = vres->FindPtr( "ResultsVec", 0 );
                                if ( resvecnvd )
                                {
                                    vector < string > resvec = resvecnvd->GetStringData();

                                    if ( resvec.size() >= 3 )
                                    {
                                        string polarid = resvec[2];

                                        // ResultsMgr.PrintResults( polarid );

                                        Results* polarres = ResultsMgr.FindResultsPtr( polarid );

                                        if ( polarres )
                                        {
                                            NameValData * cmnvd = polarres->FindPtr( "CMiy", 0 );
                                            NameValData * cznvd = polarres->FindPtr( "CFiz", 0 );

                                            if ( cmnvd && cznvd )
                                            {
                                                vector < double > cm = cmnvd->GetDoubleData();
                                                vector < double > cz = cznvd->GetDoubleData();

                                                if ( cm.size() >= 2 && cz.size() >= 2 )
                                                {
                                                    double dcm = cm[1] - cm[0];
                                                    double dcz = cz[1] - cz[0];

                                                    double deltax = - cref * dcm / dcz;
                                                    double xac = xcg + deltax;

                                                    vec3d ac( xac, ycg, zcg );
                                                    vec3d le = ac - cref * vec3d( 0.25, 0, 0 );
                                                    vec3d te = ac + cref * vec3d( 0.75, 0, 0 );
                                                    double xmac = le.x();

                                                    m_PointsVec.push_back( ac );
                                                    m_LinePtsVec.push_back( le );
                                                    m_LinePtsVec.push_back( te );

                                                    res->Add( new NameValData( "AC", ac, "Aerodynamic center point." ) );
                                                    res->Add( new NameValData( "DeltaX", deltax, "Offset of X coordinate of aerodynamic center from wing reference point." ) );
                                                    res->Add( new NameValData( "Xac", xac, "X coordinate of aerodynamic center." ) );
                                                    res->Add( new NameValData( "cbar", cref, "Mean aerodynamic chord." ) );
                                                    res->Add( new NameValData( "MAC", m_LinePtsVec, "Mean aerodynamic chord LE and TE points." ) );
                                                    res->Add( new NameValData( "Xmac", xmac, "X coordinate of mean aerodynamic chord LE." ) );
                                                    res->Add( new NameValData( "Result", xac, "Aerodynamic center result" ) );

                                                }
                                            }
                                        }
                                    }
                                }
                            }


                            // Restore base VSPAERO file name.
                            veh->setExportFileName( vsp::VSPAERO_VSPGEOM_TYPE, fname_before );
                            VSPAEROMgr.UpdateFilenames();
                        }
                        else // if ( res )
                        {
                            // Probably eliminate.
                        }
                    }
                    else
                    {
                        MessageData errMsgData;
                        errMsgData.m_String = "Error";
                        errMsgData.m_IntVec.push_back( vsp::VSP_WRONG_GEOM_TYPE );
                        char buf[255];
                        snprintf( buf, sizeof( buf ), "Error:  Geom is not a wing in %s.", m_Name.c_str() );
                        errMsgData.m_StringVec.emplace_back( string( buf ) );

                        MessageMgr::getInstance().SendAll( errMsgData );
                    }
                }
                break;
            }
        }

        // These are safe for empty vectors.
        DeleteTMeshVec( primary_tmv );
        DeleteTMeshVec( secondary_tmv );


        Results *lastres = ResultsMgr.FindResultsPtr( m_LastResult );
        if ( lastres )
        {
            lastres->Add( new NameValData( "Case_Name", m_Name, "Geometry analysis case name." ) );
        }

        vector < double > resvec = ResultsMgr.GetDoubleResults( m_LastResult, "Result", 0 );
        if ( resvec.size() > 0 )
        {
            m_LastResultValue = resvec[0];
        }

    }

    UpdateDrawObj_PostAnalysis();

    return m_LastResult;
}

vec3d GeometryAnalysisCase::weightdist( const vec3d &cg, const vector < vec3d > &ptvec, const vec3d &normal )
{
    typedef Eigen::Matrix< double, 3, 3 > mat3;
    typedef Eigen::Matrix< double, 4, 3 > mat43;
    typedef Eigen::Matrix< double, 1, 3 > row3;
    typedef Eigen::Matrix< double, 3, 1 > vec3;

    mat3 moments = mat3::Zero();
    for ( unsigned int i = 0; i < ptvec.size(); ++i )
    {
        vec3d v = ptvec[i] - cg;
        vec3d m = cross( normal, v );

        row3 col;
        m.get_pnt( col );

        moments.col( i ) = col.transpose();
    }

    row3 forces;
    forces << 1, 1, 1;

    mat43 sys;
    sys.topRows( 1 ) = forces;
    sys.bottomRows( 3 ) = moments;

    Eigen::Matrix< double, 4, 1 > rhs;
    rhs << 1, 0, 0, 0;

    Eigen::JacobiSVD < mat43 > svd( sys, Eigen::ComputeThinU | Eigen::ComputeThinV );
    vec3 sol = svd.solve( rhs );

    vec3d res( sol );
    return res;
}

double GeometryAnalysisCase::tipback( const vec3d &cg, const vec3d &normal, const vec3d &ptaxis, const vec3d &axis, vec3d &p0, vec3d &p1 )
{
    const vec3d v = cg - ptaxis;

    const vec3d vpar = dot( v, axis ) * axis;
    const vec3d vperp = v - vpar;
    const vec3d vup = dot( vperp, normal ) * normal;

    p0 = ptaxis + vpar;
    p1 = p0 + vup;
    return signed_angle( vperp, normal, axis );
}

double GeometryAnalysisCase::tipover( const vec3d &cg, const vec3d &normal, const vec3d &ptaxis, const vec3d &axis, vec3d &p0, vec3d &p1 )
{
    const vec3d v = cg - ptaxis;

    const vec3d vpar = dot( v, axis ) * axis;
    const vec3d vperp = v - vpar;

    const vec3d vup = dot( vperp, normal ) * normal;
    const vec3d vrem = vperp - vup;

    p0 = ptaxis + vpar;
    p1 = p0 + vrem;
    return angle( vperp, vrem );
}

void GeometryAnalysisCase::ShowBoth()
{
    ShowPrimary();
    ShowSecondary();
}

void GeometryAnalysisCase::ShowOnlyBoth()
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        veh->NoShowSet( vsp::SET_ALL );

        ShowBoth();
    }
}

void GeometryAnalysisCase::ShowPrimary()
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        // A Mode that is gone falls back to the primary set
        if ( m_PrimaryType() == vsp::SET_TARGET ||
             ( m_PrimaryType() == vsp::MODE_TARGET && !ModeMgr.GetMode( m_PrimaryModeID ) ) )
        {
            veh->ShowSet( m_PrimarySet() );
        }
        else if ( m_PrimaryType() == vsp::GEOM_TARGET )
        {
            Geom *g = veh->FindGeom( m_PrimaryGeomID );
            if ( g )
            {
                g->Show();
            }
        }
        else if ( m_PrimaryType() == vsp::MODE_TARGET )
        {
            Mode *m = ModeMgr.GetMode( m_PrimaryModeID );
            if ( m )
            {
                m->ApplySettings();

                m->Show();
            }
        }
    }
}

void GeometryAnalysisCase::ShowOnlyPrimary()
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        veh->NoShowSet( vsp::SET_ALL );

        ShowPrimary();
    }
}

void GeometryAnalysisCase::ShowSecondary()
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        if ( m_SecondaryType() == vsp::SET_TARGET )
        {
            veh->ShowSet( m_SecondarySet() );
        }
        else if ( m_SecondaryType() == vsp::GEOM_TARGET )
        {
            Geom *g = veh->FindGeom( m_SecondaryGeomID );
            if ( g )
            {
                g->Show();
            }
        }
    }
}

void GeometryAnalysisCase::ShowOnlySecondary()
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        veh->NoShowSet( vsp::SET_ALL );

        ShowSecondary();
    }
}

void GeometryAnalysisCase::AssignTMeshDO( TMesh *tm, const Material & mat, const vec3d & color, int indx )
{
    unsigned int num_tris = tm->m_TVec.size();

    unsigned int pi = 0;
    vector<TTri*>& tris = tm->m_TVec;
    m_MeshResultDO_vec[indx].m_PntVec.resize( num_tris * 3 );
    m_MeshResultDO_vec[indx].m_NormVec.resize( num_tris * 3 );
    for ( int t = 0 ; t < ( int ) num_tris ; t++ )
    {
        m_MeshResultDO_vec[indx].m_PntVec[pi] = tris[t]->m_N0->m_Pnt;
        m_MeshResultDO_vec[indx].m_PntVec[pi + 1] = tris[t]->m_N1->m_Pnt;
        m_MeshResultDO_vec[indx].m_PntVec[pi + 2] = tris[t]->m_N2->m_Pnt;
        m_MeshResultDO_vec[indx].m_NormVec[pi] = tris[t]->m_Norm;
        m_MeshResultDO_vec[indx].m_NormVec[pi + 1] = tris[t]->m_Norm;
        m_MeshResultDO_vec[indx].m_NormVec[pi + 2] = tris[t]->m_Norm;
        pi += 3;
    }

    // Flag the DrawObjects as changed
    m_MeshResultDO_vec[indx].m_GeomChanged = true;

    for ( int j = 0; j < 4; j++ )
    {
        m_MeshResultDO_vec[indx].m_MaterialInfo.Ambient[j] = (float)mat.m_Ambi[j];
        m_MeshResultDO_vec[indx].m_MaterialInfo.Diffuse[j] = (float)mat.m_Diff[j];
        m_MeshResultDO_vec[indx].m_MaterialInfo.Specular[j] = (float)mat.m_Spec[j];
        m_MeshResultDO_vec[indx].m_MaterialInfo.Emission[j] = (float)mat.m_Emis[j];
    }
    m_MeshResultDO_vec[indx].m_MaterialInfo.Shininess = (float)mat.m_Shininess;

    m_MeshResultDO_vec[indx].m_LineColor = color;

    char str[255];
    snprintf( str, sizeof( str ),  "_%d", indx );
    m_MeshResultDO_vec[indx].m_GeomID = m_ID + str;
    m_MeshResultDO_vec[indx].m_Screen = DrawObj::VSP_MAIN_SCREEN;
    m_MeshResultDO_vec[indx].m_Type = DrawObj::VSP_WIRE_SHADED_TRIS;
}

void GeometryAnalysisCase::UpdateDrawObj_PostAnalysis()
{
    m_MeshResultDO_vec.resize( m_TMeshVec.size() + m_SliceTMeshVec.size(), DrawObj() );

    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        Material mat;
        mat.SetMaterial( "Red Default" );
        mat.m_Diff[3] = 0.25; // Make translucent

        vec3d color = DrawObj::Color( DrawObj::RED );

        if ( ( i == 0 && m_GeometryAnalysisType() == vsp::LINEAR_SWEPT_VOLUME_ANALYSIS ) ||
             m_GeometryAnalysisType() == vsp::VISIBLE_AT_SURF_ANALYSIS ||
             m_GeometryAnalysisType() == vsp::COMP_GEOM ||
             m_GeometryAnalysisType() == vsp::PLANAR_SLICE ||
             m_GeometryAnalysisType() == vsp::PROJ_AREA ||
             m_GeometryAnalysisType() == vsp::MASS_PROP )
        {
            mat.SetMaterialToDefault();
            mat.m_Diff[3] = 0.25; // Make translucent

            color = DrawObj::Color( DrawObj::GRAY );
        }

        AssignTMeshDO( m_TMeshVec[i], mat, color, i );
    }

    for ( int i = 0 ; i < ( int )m_SliceTMeshVec.size() ; i++ )
    {
        Material mat;
        mat.SetMaterial( "Blue Default" );
        mat.m_Diff[3] = 0.25; // Make translucent
        vec3d color = DrawObj::Color( DrawObj::BLUE );

        AssignTMeshDO( m_SliceTMeshVec[i], mat, color, m_TMeshVec.size() + i );
    }

    m_LineResultDO.m_GeomID = m_ID + "Line";
    m_LineResultDO.m_Screen = DrawObj::VSP_MAIN_SCREEN;
    m_LineResultDO.m_Type = DrawObj::VSP_LINES;
    m_LineResultDO.m_LineColor = DrawObj::Color( DrawObj::RED );
    m_LineResultDO.m_LineWidth = 3.0;

    m_LineResultDO.m_GeomChanged = true;
    m_LineResultDO.m_PntVec = m_LinePtsVec;

    m_PointResultDO.m_GeomID = m_ID + "Point";
    m_PointResultDO.m_Screen = DrawObj::VSP_MAIN_SCREEN;
    m_PointResultDO.m_Type = DrawObj::VSP_POINTS;
    m_PointResultDO.m_PointColor = DrawObj::Color( DrawObj::RED );
    m_PointResultDO.m_PointSize = 15.0;

    m_PointResultDO.m_GeomChanged = true;
    m_PointResultDO.m_PntVec = m_PointsVec;
}

void GeometryAnalysisCase::UpdateDrawObj_Live()
{
    m_SecondaryVizPointDO.m_PntVec.clear();
    if ( m_GeometryAnalysisType() == vsp::VISIBLE_FROM_POINT_ANALYSIS )
    {
        vector < vec3d > pt_vec;
        vector < TMesh* > fov_vec;
        if ( GetSecondaryPt( pt_vec, fov_vec ) )
        {
            m_SecondaryVizPointDO.m_GeomID = m_ID + "VizPoint";
            m_SecondaryVizPointDO.m_Screen = DrawObj::VSP_MAIN_SCREEN;
            m_SecondaryVizPointDO.m_Type = DrawObj::VSP_POINTS;
            m_SecondaryVizPointDO.m_PntVec = pt_vec;
            m_SecondaryVizPointDO.m_PointColor = DrawObj::Color( DrawObj::RED );
            m_SecondaryVizPointDO.m_PointSize = 20.0;
            m_SecondaryVizPointDO.m_GeomChanged = true;
        }
        DeleteTMeshVec( fov_vec );
    }
}


void GeometryAnalysisCase::LoadDrawObjs( vector< DrawObj* > & draw_obj_vec )
{
    for ( int i = 0 ; i < ( int )m_MeshResultDO_vec.size() ; i++ )
    {
        m_MeshResultDO_vec[i].m_Visible = true;
        draw_obj_vec.push_back( &m_MeshResultDO_vec[i] );
    }

    m_LineResultDO.m_Visible = true;
    draw_obj_vec.push_back( &m_LineResultDO );

    m_PointResultDO.m_Visible = true;
    draw_obj_vec.push_back( &m_PointResultDO );

    if ( m_GeometryAnalysisType() == vsp::VISIBLE_FROM_POINT_ANALYSIS )
    {
        m_SecondaryVizPointDO.m_Visible = true;
        draw_obj_vec.push_back( &m_SecondaryVizPointDO );
    }
    else
    {
        m_SecondaryVizPointDO.m_Visible = false;
    }
}

string GeometryAnalysisCase::MakeMeshGeom()
{
    Vehicle* vehiclePtr = VehicleMgr.GetVehicle();

    GeomType type = GeomType( MESH_GEOM_TYPE, "MESH", true );
    string id = vehiclePtr->AddGeom( type );
    Geom *geom_ptr = vehiclePtr->FindGeom( id );
    if ( geom_ptr )
    {
        MeshGeom* mesh_geom = ( MeshGeom* )( geom_ptr );

        // mesh_geom->m_PolyVec = solutionPolyVec3d;
        mesh_geom->m_PolyVec.push_back( m_LinePtsVec );

        mesh_geom->m_TMeshVec = CopyTMeshVec( m_TMeshVec );
        mesh_geom->m_SliceVec = CopyTMeshVec( m_SliceTMeshVec );

        mesh_geom->m_SurfDirty = true;
        mesh_geom->Update();

        vehiclePtr->SetActiveGeom( id );

    }
    return id;
}

//===============================================================================//
//===============================================================================//
//===============================================================================//


GeometryAnalysisMgrSingleton::GeometryAnalysisMgrSingleton()
{

}

GeometryAnalysisMgrSingleton::~GeometryAnalysisMgrSingleton()
{
    Wype();
}

xmlNodePtr GeometryAnalysisMgrSingleton::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr geometryanalysismgr_node = xmlNewChild( node, NULL, BAD_CAST"GeometryAnalysisMgr", NULL );

    if ( geometryanalysismgr_node )
    {
        for ( int i = 0; i < m_GeometryAnalysisVec.size(); i++ )
        {
            m_GeometryAnalysisVec[i]->EncodeXml( geometryanalysismgr_node );
        }
    }

    return geometryanalysismgr_node;
}

xmlNodePtr GeometryAnalysisMgrSingleton::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr geometryanalysismgr_node = XmlUtil::GetNode( node, "GeometryAnalysisMgr", 0 );

    if ( geometryanalysismgr_node )
    {


        vector< xmlNodePtr > gcase_nodes = XmlUtil::GetNodes( geometryanalysismgr_node, "GeometryAnalysis" );
        int num_gcase = ( int )gcase_nodes.size();
        for ( int i = 0; i < num_gcase; i++ )
        {
            xmlNodePtr gcasenode = gcase_nodes[i];

            if ( gcasenode )
            {
                string id = AddGeometryAnalysis();
                GeometryAnalysisCase* gcase = GetGeometryAnalysis( id );

                if ( gcase )
                {
                    gcase->DecodeXml( gcasenode );
                }
            }
        }
    }

    return node;
}

void GeometryAnalysisMgrSingleton::Renew()
{
    Wype();
}

void GeometryAnalysisMgrSingleton::Wype()
{
    for ( int i = 0; i < (int)m_GeometryAnalysisVec.size(); i++ )
    {
        delete m_GeometryAnalysisVec[i];
    }
    m_GeometryAnalysisVec.clear();
    m_ActiveGeometryAnalysisID = "";
}

void GeometryAnalysisMgrSingleton::Update()
{
    for ( int i = 0; i < (int)m_GeometryAnalysisVec.size(); i++ )
    {
        m_GeometryAnalysisVec[i]->Update();
    }

}

string GeometryAnalysisMgrSingleton::EvaluateAll()
{
    std::vector <string> res_id_vector;

    for ( int i = 0; i < (int)m_GeometryAnalysisVec.size(); i++ )
    {
        string rid = m_GeometryAnalysisVec[i]->Evaluate();
        res_id_vector.push_back( rid );
    }

    Results *res = ResultsMgr.CreateResults( "GeometryAnalysisAll", "All geometry analysis results for model." );
    if( res )
    {
        res->Add( new NameValData( "ResultsVec", res_id_vector, "ID's of geometry analysis results." ) );
        return res->GetID();
    }
    return string();
}

void GeometryAnalysisMgrSingleton::AddTopContainerIDs( vector< string > & container_ids )
{
    for ( int i = 0; i < (int)m_GeometryAnalysisVec.size(); i++ )
    {
        if ( m_GeometryAnalysisVec[i] )
        {
            m_GeometryAnalysisVec[i]->AddTopContainerIDs( container_ids );
        }
    }
}

string GeometryAnalysisMgrSingleton::AddGeometryAnalysis()
{
    GeometryAnalysisCase* ic = new GeometryAnalysisCase();

    m_GeometryAnalysisVec.push_back( ic );
    return ic->GetID();
}

void GeometryAnalysisMgrSingleton::DeleteGeometryAnalysis( const string &id )
{
    int indx = GetGeometryAnalysisIndex( id );
    DeleteGeometryAnalysis( indx );
}

void GeometryAnalysisMgrSingleton::DeleteGeometryAnalysis( int indx )
{
    if ( indx >= 0 && indx < m_GeometryAnalysisVec.size() )
    {
        if ( m_GeometryAnalysisVec[ indx ]->GetID() == m_ActiveGeometryAnalysisID )
        {
            m_ActiveGeometryAnalysisID = "";
        }

        delete m_GeometryAnalysisVec[ indx ];

        m_GeometryAnalysisVec.erase( m_GeometryAnalysisVec.begin() + indx );
    }
}

void GeometryAnalysisMgrSingleton::DeleteAllGeometryAnalyses()
{
    for ( int i = 0; i < (int)m_GeometryAnalysisVec.size(); i++ )
    {
        delete m_GeometryAnalysisVec[i];
    }
    m_GeometryAnalysisVec.clear();
}

GeometryAnalysisCase * GeometryAnalysisMgrSingleton::GetGeometryAnalysis( int indx ) const
{
    if ( indx >= 0 && indx < m_GeometryAnalysisVec.size() )
    {
        return m_GeometryAnalysisVec[ indx ];
    }
    return nullptr;
}

GeometryAnalysisCase * GeometryAnalysisMgrSingleton::GetGeometryAnalysis( const string &id ) const
{
    for ( int i = 0; i < (int)m_GeometryAnalysisVec.size(); i++ )
    {
        if ( m_GeometryAnalysisVec[i]->GetID() == id )
        {
            return m_GeometryAnalysisVec[i];
        }
    }

    return nullptr;
}

int GeometryAnalysisMgrSingleton::GetGeometryAnalysisIndex( const string &id ) const
{
    for ( int i = 0; i < (int)m_GeometryAnalysisVec.size(); i++ )
    {
        if ( m_GeometryAnalysisVec[i]->GetID() == id )
        {
            return i;
        }
    }

    return -1;
}

vector < string > GeometryAnalysisMgrSingleton::GetAllGeometryAnalysesIDVec() const
{
    vector < string > ret( m_GeometryAnalysisVec.size() );

    for ( int i = 0; i < (int)m_GeometryAnalysisVec.size(); i++ )
    {
        ret[i] = m_GeometryAnalysisVec[i]->GetID();
    }
    return ret;
}
