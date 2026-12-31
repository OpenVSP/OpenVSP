//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//
//
//////////////////////////////////////////////////////////////////////

#include <unordered_set>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

#include "HumanGeom.h"
#include "HumanBezier.h"
#include "MeshGeom.h"
#include "Vehicle.h"


#include "UnitConversion.h"



#include "MaleGeomDataReduced.h"
#include "FemaleGeomDataReduced.h"
#include "APIDefines.h"
#include "DegenGeom.h"
#include "MaterialMgr.h"
#include "VspSurf.h"
#include "BndBox.h"
#include "DrawObj.h"
#include "HumanECDFData.h"

// The distributions of stature and BMI, from HumanECDFData.h (src/geom_core/humanecdf/human_ecdf.py):
// sinh-arcsinh distributions fitted to the US adults of NHANES 2015-2018, stature in mm and ln( BMI ).

// Phi, the standard normal CDF.
static double NormalCDF( double z )
{
    return 0.5 * std::erfc( -z * 0.70710678118654752 );
}

// Phi^-1, for 0 < p < 1: Abramowitz and Stegun 26.2.23 (error under 4.5e-4), then Halley's method on
// Phi, which converges cubically: three steps reach full precision.
static double NormalQuantile( double p )
{
    double q = p < 0.5 ? p : 1.0 - p;
    double t = std::sqrt( -2.0 * std::log( q ) );
    double z = t - ( 2.515517 + t * ( 0.802853 + t * 0.010328 ) ) /
                   ( 1.0 + t * ( 1.432788 + t * ( 0.189269 + t * 0.001308 ) ) );
    if ( p < 0.5 )
    {
        z = -z;
    }

    for ( int i = 0; i < 3; i++ )
    {
        // ( Phi( z ) - p ) / Phi'( z ); Phi'( z ) = exp( -z^2 / 2 ) / sqrt( 2 pi ).
        double u = ( NormalCDF( z ) - p ) * 2.5066282746310002 * std::exp( 0.5 * z * z );
        z -= u / ( 1.0 + 0.5 * z * u );
    }
    return z;
}

// The value at the fraction p of the sinh-arcsinh distribution { mu, sigma, epsilon, delta }.
static double ShashQuantile( const double d[4], double p )
{
    return d[0] + d[1] * std::sinh( ( std::asinh( NormalQuantile( p ) ) + d[2] ) / d[3] );
}

// The fraction of the sinh-arcsinh distribution { mu, sigma, epsilon, delta } below x.
static double ShashCDF( const double d[4], double x )
{
    return NormalCDF( std::sinh( d[3] * std::asinh( ( x - d[0] ) / d[1] ) - d[2] ) );
}

// Stature (mm) at the stature percentile p (a fraction), and the percentile of a stature.
static double StatureAtPct( int gender, double p )
{
    return ShashQuantile( gender == vsp::MALE ? human_male_stature_shash : human_female_stature_shash, p );
}

static double StaturePct( int gender, double stature_mm )
{
    return ShashCDF( gender == vsp::MALE ? human_male_stature_shash : human_female_stature_shash, stature_mm );
}

// With the percentiles off, stature and BMI are kept only within the range of people who have lived.
#define HUMAN_STATURE_MIN_MM 300.0
#define HUMAN_STATURE_MAX_MM 3000.0
#define HUMAN_BMI_MIN 5.0
#define HUMAN_BMI_MAX 200.0

// BMI at the BMI percentile p (a fraction), and the percentile of a BMI.
static double BMIAtPct( int gender, double p )
{
    return std::exp( ShashQuantile( gender == vsp::MALE ? human_male_bmi_shash : human_female_bmi_shash, p ) );
}

static double BMIPct( int gender, double bmi )
{
    return ShashCDF( gender == vsp::MALE ? human_male_bmi_shash : human_female_bmi_shash, std::log( bmi ) );
}

// The rotation by the rotation vector w ( radians, right handed ).
static Matrix4d RotVecMat( const vec3d &w )
{
    Matrix4d R;
    double a = w.mag();
    if ( a > 1e-15 )
    {
        R.rotate( -a, w / a );
    }
    return R;
}

// The rotation part of a transform.
static Matrix4d RotPart( const Matrix4d &T )
{
    Matrix4d R = T;
    double *m = R.data();
    m[12] = 0.0;
    m[13] = 0.0;
    m[14] = 0.0;
    return R;
}

std::unordered_set < int > HumanGeom::m_VertCopySet;
vector < int > HumanGeom::m_FullSrc;

//==== Constructor ====//
HumanGeom::HumanGeom( Vehicle* vehicle_ptr ) : Geom( vehicle_ptr )
{
    m_Name = "HumanGeom";
    m_Type.m_Name = "Human";
    m_Type.m_Type = HUMAN_GEOM_TYPE;

    // Points per patch of the surfaces, along and around.
    m_TessU.Set( 3 );
    m_TessW.SetMultShift( 1, 0 );
    m_TessW.Set( 3 );
    m_TessU.Deactivate();
    m_TessW.Deactivate();
    m_Origin.Deactivate();

    m_LenUnit.Init( "LenUnit", "Anthropometric", this, vsp::LEN_FT, vsp::LEN_MM, vsp::LEN_YD );
    m_LenUnit.SetDescript( "Length unit" );
    m_PrevLenUnit = m_LenUnit();

    m_MassUnit.Init( "MassUnit", "Anthropometric", this, vsp::MASS_UNIT_LBM, vsp::MASS_UNIT_G, vsp::MASS_LBFSEC2IN );
    m_MassUnit.SetDescript( "Mass unit" );

    m_Representation.Init( "Representation", "Design", this, vsp::HUMAN_REP_MESH, vsp::HUMAN_REP_MESH, vsp::HUMAN_REP_SURF );
    m_Representation.SetDescript( "Represent the human by its mesh or by its surfaces" );

    m_PoseMethod.Init( "PoseMethod", "Pose", this, vsp::HUMAN_POSE_FAST, vsp::HUMAN_POSE_ARAP, vsp::HUMAN_POSE_FAST );
    m_PoseMethod.SetDescript( "Pose the body by ARAP or FAST" );

    m_ARAPMaxIter.Init( "ARAPMaxIter", "Pose", this, 100, 10, 10000 );
    m_ARAPMaxIter.SetDescript( "Most ARAP iterations per pose" );

    m_ARAPTol.Init( "ARAPTol", "Pose", this, 0.2, 1e-6, 100.0 );
    m_ARAPTol.SetDescript( "ARAP stops when no skin point moves more than this (mm) in ten iterations" );

    m_FASTIter.Init( "FASTIter", "Pose", this, 30, 1, 1000 );
    m_FASTIter.SetDescript( "FAST iterations per pose" );

    m_TetGender = -1;

    m_GenderFlag.Init( "GenderFlag", "Anthropometric", this, vsp::MALE, vsp::MALE, vsp::FEMALE );
    m_GenderFlag.SetDescript( "Gender" );

    m_UsePctFlag.Init( "UsePctFlag", "Anthropometric", this, true, false, true );
    m_UsePctFlag.SetDescript( "Set stature and BMI by percentile, and limit them to the range of the percentiles" );

    // Limits wide enough for either sex until the sex sets them.
    m_Stature.Init( "Stature", "Anthropometric", this, StatureAtPct( vsp::MALE, 0.5 ) * Get_mm2UX(),
                    StatureAtPct( vsp::FEMALE, HUMAN_ECDF_PMIN ) * Get_mm2UX(), StatureAtPct( vsp::MALE, HUMAN_ECDF_PMAX ) * Get_mm2UX() );
    m_Stature.SetDescript( "Height of person" );

    m_Stature_pct.Init( "Stature_pct", "Anthropometric", this, .5, HUMAN_ECDF_PMIN, HUMAN_ECDF_PMAX );
    m_Stature_pct.SetDescript( "Percentile height" );

    // Limits wide enough for either sex until the sex sets them.
    m_BMI.Init( "BMI", "Anthropometric", this, BMIAtPct( vsp::MALE, 0.5 ),
                std::min( BMIAtPct( vsp::MALE, HUMAN_ECDF_PMIN ), BMIAtPct( vsp::FEMALE, HUMAN_ECDF_PMIN ) ),
                std::max( BMIAtPct( vsp::MALE, HUMAN_ECDF_PMAX ), BMIAtPct( vsp::FEMALE, HUMAN_ECDF_PMAX ) ) );
    m_BMI.SetDescript( "Body mass index of person" );

    m_BMI_pct.Init( "BMI_pct", "Anthropometric", this, .5, HUMAN_ECDF_PMIN, HUMAN_ECDF_PMAX );
    m_BMI_pct.SetDescript( "Percentile BMI" );

    m_Mass.Init("Mass", "Anthropometric", this, 1, 0, 1e6 );
    m_Mass.SetDescript( "Mass of person" );

    m_Volume.Init( "Volume", "Anthropometric", this, 0, 0, 1e12 );
    m_Volume.SetDescript( "Volume of person" );

    m_AutoDensity.Init( "AutoDensity", "Anthropometric", this, true, false, true );
    m_AutoDensity.SetDescript( "Flag to calculate density based on mass and volume" );

    m_Age.Init( "Age", "Anthropometric", this, 30.0, 18, 80 );
    m_Age.SetDescript( "Age of person" );

    m_SitFrac.Init( "SitFrac", "Anthropometric", this, 0.51, 0.4, 0.6 );
    m_SitFrac.SetDescript( "Sitting height divided by stature" );

    m_ShowSkelFlag.Init( "ShowSkelFlag", "Anthropometric", this, 0, 0, 1 );
    m_ShowSkelFlag.SetDescript( "Flag to show or hide the skeleton." );

    m_RLSymFlag.Init( "RLSym", "Pose", this, 1, 0, 1 );
    m_RLSymFlag.SetDescript( "Set left/right pose parameters equal." );

    m_WristRt.Init( "WristRt", "Pose", this, 0.0, -90.0, 80.0 );
    m_WristRt.SetDescript( "Right wrist angle" );
    m_WristDevRt.Init( "WristDevRt", "Pose", this, 0.0, -20.0, 35.0 );
    m_WristDevRt.SetDescript( "Right wrist ulnar (+) or radial (-) deviation" );

    m_ForearmRt.Init( "ForearmRt", "Pose", this, 0.0, -90.0, 90.0 );
    m_ForearmRt.SetDescript( "Right forearm angle" );

    m_ElbowRt.Init( "ElbowRt", "Pose", this, 15.0, 0, 150.0 );
    m_ElbowRt.SetDescript( "Right elbow angle" );

    m_ShoulderABADRt.Init( "ShoulderABADRt", "Pose", this, 20.0, -20.0, 180.0 );
    m_ShoulderABADRt.SetDescript( "Right shoulder AB/AD angle" );

    m_ShoulderFERt.Init( "ShoulderFERt", "Pose", this, 0.0, -60.0, 180.0 );
    m_ShoulderFERt.SetDescript( "Right shoulder FE angle" );

    m_ShoulderIERt.Init( "ShoulderIERt", "Pose", this, 0.0, -90.0, 90.0 );
    m_ShoulderIERt.SetDescript( "Right shoulder IE angle" );

    m_HipABADRt.Init( "HipABADRt", "Pose", this, 0.5, -30.0, 45.0 );
    m_HipABADRt.SetDescript( "Right hip AB/AD angle" );

    m_HipFERt.Init( "HipFERt", "Pose", this, 2.5, -30.0, 130.0 );
    m_HipFERt.SetDescript( "Right hip FE angle" );

    m_HipIERt.Init( "HipIERt", "Pose", this, 0.0, -45.0, 45.0 );
    m_HipIERt.SetDescript( "Right hip IE angle" );

    m_KneeRt.Init( "KneeRt", "Pose", this, 0.0, 0.0, 140.0 );
    m_KneeRt.SetDescript( "Right knee angle" );

    m_AnkleRt.Init( "AnkleRt", "Pose", this, 0.0, -50.0, 35.0 );
    m_AnkleRt.SetDescript( "Right ankle angle" );

    m_WristLt.Init( "WristLt", "Pose", this, 0.0, -90.0, 80.0 );
    m_WristLt.SetDescript( "Left wrist angle" );
    m_WristDevLt.Init( "WristDevLt", "Pose", this, 0.0, -20.0, 35.0 );
    m_WristDevLt.SetDescript( "Left wrist ulnar (+) or radial (-) deviation" );

    m_ForearmLt.Init( "ForearmLt", "Pose", this, 0.0, -90.0, 90.0 );
    m_ForearmLt.SetDescript( "Left forearm angle" );

    m_ElbowLt.Init( "ElbowLt", "Pose", this, 15.0, 0, 150.0 );
    m_ElbowLt.SetDescript( "Left elbow angle" );

    m_ShoulderABADLt.Init( "ShoulderABADLt", "Pose", this, 20.0, -20.0, 180.0 );
    m_ShoulderABADLt.SetDescript( "Left shoulder AB/AD angle" );

    m_ShoulderFELt.Init( "ShoulderFELt", "Pose", this, 0.0, -60.0, 180.0 );
    m_ShoulderFELt.SetDescript( "Left shoulder FE angle" );

    m_ShoulderIELt.Init( "ShoulderIELt", "Pose", this, 0.0, -90.0, 90.0 );
    m_ShoulderIELt.SetDescript( "Left shoulder IE angle" );

    m_HipABADLt.Init( "HipABADLt", "Pose", this, 0.5, -30.0, 45.0 );
    m_HipABADLt.SetDescript( "Left hip AB/AD angle" );

    m_HipFELt.Init( "HipFELt", "Pose", this, 2.5, -30.0, 130.0 );
    m_HipFELt.SetDescript( "Left hip FE angle" );

    m_HipIELt.Init( "HipIELt", "Pose", this, 0.0, -45.0, 45.0 );
    m_HipIELt.SetDescript( "Left hip IE angle" );

    m_KneeLt.Init( "KneeLt", "Pose", this, 0.0, 0.0, 140.0 );
    m_KneeLt.SetDescript( "Left knee angle" );

    m_AnkleLt.Init( "AnkleLt", "Pose", this, 0.0, -50.0, 35.0 );
    m_AnkleLt.SetDescript( "Left ankle angle" );

    m_Back.Init( "Back", "Pose", this, 0.0, -15, 45.0 );
    m_Back.SetDescript( "Back angle" );

    m_Waist.Init( "Waist", "Pose", this, 0.0, -15, 45.0 );
    m_Waist.SetDescript( "Waist angle" );

    m_TorsoTwist.Init( "TorsoTwist", "Pose", this, 0.0, -45.0, 45.0 );
    m_TorsoTwist.SetDescript( "Torso twist angle, chest turned right positive" );

    m_TorsoBend.Init( "TorsoBend", "Pose", this, 0.0, -30.0, 30.0 );
    m_TorsoBend.SetDescript( "Torso side bend angle, bent right positive" );

    m_Nod.Init( "Nod", "Pose", this, 0.0, -60.0, 50.0 );
    m_Nod.SetDescript( "Nod angle" );

    m_RotateHead.Init( "RotateHead", "Pose", this, 0.0, -80, 80.0 );
    m_RotateHead.SetDescript( "Turn head angle" );

    m_HeadTilt.Init( "HeadTilt", "Pose", this, 0.0, -40.0, 40.0 );
    m_HeadTilt.SetDescript( "Head side tilt angle, tilted right positive" );

    m_PresetPose.Init( "PresetPose", "Pose", this, vsp::HUMAN_PRESET_STANDING, vsp::HUMAN_PRESET_STANDING, vsp::HUMAN_NUM_PRESET_POSE - 1 );
    m_PresetPose.SetDescript( "Pose to set when triggered from GUI" );

    // Setup static member variables to be used by all HumanGeom
    if ( m_FullSrc.empty() )
    {
        SetupFullMesh();
    }

    m_MainSurfVec.clear();
}

//==== Destructor ====//
HumanGeom::~HumanGeom()
{

}


// Y = Ybar + Q * X,  where Q = pcs * coeffs is precomputed offline (see
// MaleGeomDataReduced.h).  X is the 6-element anthropometric input vector.
void HumanGeom::ComputeResultsMesh( const REAL_T Q[][6], const vector < double > &X, const REAL_T Ybar[][3], vector < vec3d > &Y )
{
    const int n = 6;
    int npt = NUM_MESH_VERT;

    for ( int i = 0; i < npt; i++ )
    {
        Y[i].set_arr( Ybar[i] );

        double yadd[3];
        for ( int k = 0; k < 3; k++ )
        {
            yadd[k] = 0;
            int l = i * 3 + k;

            for ( int j = 0; j < n; j++ )
            {
                yadd[k] += Q[l][j] * X[j];
            }
        }
        Y[i] += yadd;
        Y[i+NUM_MESH_VERT].set_refy( Y[i] );
    }
}

// Y = Ybar + Q * X,  where Q = pcs * coeffs is precomputed offline (see
// MaleGeomDataReduced.h).  X is the 6-element anthropometric input vector.
void HumanGeom::ComputeResultsSkel( const REAL_T Q[][6], const vector < double > &X, const REAL_T Ybar[][3], vector < vec3d > &Y )
{
    const int n = 6;
    int npt = Y.size();

    for ( int i = 0; i < npt; i++ )
    {
        Y[i].set_arr( Ybar[i] );

        double yadd[3];
        for ( int k = 0; k < 3; k++ )
        {
            yadd[k] = 0;
            int l = i * 3 + k;

            for ( int j = 0; j < n; j++ )
            {
                yadd[k] += Q[l][j] * X[j];
            }
        }
        Y[i] += yadd;
    }
}

void HumanGeom::CopyVertsToSkel( const vector < vec3d > & sv )
{
    m_SkelVerts.resize( NUM_SKEL );

    for ( int i = 0; i < m_SkelVerts.size(); i++ )
    {
        int ind = m_skel_indx[i];

        if ( ind < 0 )
        {
            m_SkelVerts[i].set_refy( sv[-ind] );
        }
        else
        {
            m_SkelVerts[i] = sv[ind];
        }
    }
}

void HumanGeom::GetDesignEyeVec( vector < vec3d > & eyevec ) const
{
    BuildDesignEyeVec( eyevec );
}

vec3d HumanGeom::GetDesignEyePtInSelf() const
{
    return m_PoseSkelVerts[ DES_EYE ];
}

// The eye frame a super cone hangs off.  Reflected on both sides by the flip, so it stays
// unreflected; the cone applies the flip to its own shape.
Matrix4d HumanVertRole::BuildDesignEyeMatrix( bool axisaligned ) const
{
    Matrix4d model = GetRoleModelMatrix();
    Matrix4d flip_mat = GetRoleFlipMat();

    vec3d eyept = GetDesignEyePtInSelf();
    Matrix4d mat;

    if ( axisaligned )
    {
        eyept.Transform( GetRoleShapeMatrix() );
        mat.translatev( eyept );
    }
    else
    {
        vec3d xdir, ydir, zdir;
        GetVisionBasis().getBasis( xdir, ydir, zdir );

        mat.translatev( eyept );
        mat.setBasis( xdir, ydir, zdir );

        Matrix4d seen = flip_mat;
        seen.matMult( mat.data() );
        seen.matMult( flip_mat.data() );
        mat = seen;

        mat.postMult( model );
    }
    return mat;
}

void HumanVertRole::BuildDesignEyeVec( vector < vec3d > & eyevec ) const
{
    Geom* geom_ptr = const_cast < Geom* > ( dynamic_cast < const Geom* > ( this ) );
    if ( !geom_ptr )
    {
        eyevec.clear();
        return;
    }

    vector < Matrix4d > tmv = geom_ptr->GetTransMatVec();

    // One per symmetric copy of the first main surface or mesh.
    vector < int > symindexs;
    geom_ptr->GetSymmIndexs( 0, symindexs );

    eyevec.resize( symindexs.size() );
    for ( int i = 0; i < ( int )symindexs.size(); i++ )
    {
        eyevec[i] = tmv[ symindexs[i] ].xform( GetDesignEyePtInSelf() );
    }
}

double HumanGeom::Get_mm2UX()
{
    return mm2Unit( m_LenUnit() );
}

double HumanGeom::mm2Unit( int len_unit )
{
    double sf = 1.0;

    switch ( len_unit )
    {
        case vsp::LEN_MM:
            sf = 1.0;
            break;
        case vsp::LEN_CM:
            sf = 0.1;
            break;
        case vsp::LEN_M:
            sf = 0.001;
            break;
        case vsp::LEN_IN:
            sf = 1.0/25.4;
            break;
        case vsp::LEN_FT:
            sf = 1.0/(25.4*12.0);
            break;
        case vsp::LEN_YD:
            sf = 1.0/(25.4*12.0*3.0);
            break;
    }
    return sf;
}

void HumanGeom::ValidateParms( )
{
    if ( m_RLSymFlag() )
    {
        m_WristLt = m_WristRt();
        m_WristDevLt = m_WristDevRt();
        m_ForearmLt = m_ForearmRt();
        m_ElbowLt = m_ElbowRt();
        m_ShoulderABADLt = m_ShoulderABADRt();
        m_ShoulderFELt = m_ShoulderFERt();
        m_ShoulderIELt = m_ShoulderIERt();

        m_HipABADLt = m_HipABADRt();
        m_HipFELt = m_HipFERt();
        m_HipIELt = m_HipIERt();
        m_KneeLt = m_KneeRt();
        m_AnkleLt = m_AnkleRt();
    }

    // Stature and BMI.  With the percentiles on, each is set by its percentile or sets it, and both are limited to the
    // range of the percentiles; with them off, the percentiles only follow.
    int g = m_GenderFlag();
    double sf = Get_mm2UX();
    bool use_pct = m_UsePctFlag();

    // The limits open while the values are restated.
    m_Stature.SetLowerLimit( 0.0 );
    m_Stature.SetUpperLimit( 1e12 );
    m_BMI.SetLowerLimit( 0.0 );
    m_BMI.SetUpperLimit( 1e12 );

    // A change of unit restates the stature in the new unit.
    if ( m_PrevLenUnit != m_LenUnit() )
    {
        m_Stature = m_Stature() * sf / mm2Unit( m_PrevLenUnit );
        m_PrevLenUnit = m_LenUnit();
    }

    // A change of sex keeps the percentiles, while they are on; otherwise it keeps the stature and BMI.
    if ( use_pct && UpdatedParm( m_GenderFlag.GetID() ) )
    {
        m_Stature = StatureAtPct( g, m_Stature_pct() ) * sf;
        m_BMI = BMIAtPct( g, m_BMI_pct() );
    }

    if ( use_pct )
    {
        m_Stature.SetLowerLimit( StatureAtPct( g, HUMAN_ECDF_PMIN ) * sf );
        m_Stature.SetUpperLimit( StatureAtPct( g, HUMAN_ECDF_PMAX ) * sf );
        m_BMI.SetLowerLimit( BMIAtPct( g, HUMAN_ECDF_PMIN ) );
        m_BMI.SetUpperLimit( BMIAtPct( g, HUMAN_ECDF_PMAX ) );
        m_Stature_pct.Activate();
        m_BMI_pct.Activate();
    }
    else
    {
        m_Stature.SetLowerLimit( HUMAN_STATURE_MIN_MM * sf );
        m_Stature.SetUpperLimit( HUMAN_STATURE_MAX_MM * sf );
        m_BMI.SetLowerLimit( HUMAN_BMI_MIN );
        m_BMI.SetUpperLimit( HUMAN_BMI_MAX );
        m_Stature_pct.Deactivate();
        m_BMI_pct.Deactivate();
    }

    // The percentiles stop at their limits, so past them they report the 0.5th or 99.5th.
    if ( !use_pct || UpdatedParm( m_Stature.GetID() ) )
    {
        m_Stature_pct = StaturePct( g, m_Stature() / sf );
    }
    else
    {
        m_Stature = StatureAtPct( g, m_Stature_pct() ) * sf;
    }

    double sta_m = 0.001 * m_Stature() / sf;

    if( UpdatedParm( m_Mass.GetID() ) )
    {
        m_BMI = ConvertMass( m_Mass(), m_MassUnit(), vsp::MASS_UNIT_KG ) / ( sta_m * sta_m );
        // The BMI may have stopped at a limit.
        m_Mass = ConvertMass( m_BMI() * sta_m * sta_m, vsp::MASS_UNIT_KG, m_MassUnit() );

        m_BMI_pct = BMIPct( g, m_BMI() );
    }
    else if( !use_pct || UpdatedParm( m_BMI.GetID() ) )
    {
        m_Mass = ConvertMass( m_BMI() * sta_m * sta_m, vsp::MASS_UNIT_KG, m_MassUnit() );

        m_BMI_pct = BMIPct( g, m_BMI() );
    }
    else
    {
        m_BMI = BMIAtPct( g, m_BMI_pct() );

        m_Mass = ConvertMass( m_BMI() * sta_m * sta_m, vsp::MASS_UNIT_KG, m_MassUnit() );
    }
}

xmlNodePtr HumanGeom::DecodeXml( xmlNodePtr & node )
{
    // A file may hold a stature or BMI past the percentiles' range, saved with them off; open the limits so it reads
    // whole, for ValidateParms to close them.
    m_Stature.SetLowerLimit( 0.0 );
    m_Stature.SetUpperLimit( 1e12 );
    m_BMI.SetLowerLimit( 0.0 );
    m_BMI.SetUpperLimit( 1e12 );

    xmlNodePtr n = Geom::DecodeXml( node );

    // The stature read is in the unit read.
    m_PrevLenUnit = m_LenUnit();

    return n;
}

// The preset poses: R/L Sym; Back, Waist, TorsoTwist, TorsoBend, Nod, RotateHead, HeadTilt; then for
// the right and left side Wrist, WristDev, Forearm, Elbow, Shoulder AB/AD, FE, IE, Hip AB/AD, FE, IE, Knee,
// Ankle.
struct HumanPresetPose
{
    HumanPresetPose( bool sym, const double ( &trunk )[7], const double ( &side )[2][12] )
    {
        m_Sym = sym;
        for ( int i = 0; i < 7; i++ )
        {
            m_Trunk[i] = trunk[i];
        }
        for ( int s = 0; s < 2; s++ )
        {
            for ( int i = 0; i < 12; i++ )
            {
                m_Side[s][i] = side[s][i];
            }
        }
    }

    bool m_Sym;
    double m_Trunk[7];
    double m_Side[2][12];
};

static const HumanPresetPose human_preset_poses[vsp::HUMAN_NUM_PRESET_POSE] = {
    // STANDING
    { true, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 15.0, 20.0, 0.0, 0.0, 0.5, 2.5, 0.0, 0.0, 0.0 },
        { 0.0, 0.0, 0.0, 15.0, 20.0, 0.0, 0.0, 0.5, 2.5, 0.0, 0.0, 0.0 } } },
    // SITTING
    { true, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 65.0, 15.0, 0.0, 20.0, 0.5, 80.0, 0.0, 80.0, 0.0 },
        { 0.0, 0.0, 0.0, 65.0, 15.0, 0.0, 20.0, 0.5, 80.0, 0.0, 80.0, 0.0 } } },
    // SEATED_ERECT
    { true, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 90.0, 15.0, 0.0, 0.0, 0.0, 90.0, 0.0, 90.0, 0.0 },
        { 0.0, 0.0, 0.0, 90.0, 15.0, 0.0, 0.0, 0.0, 90.0, 0.0, 90.0, 0.0 } } },
    // PASSENGER
    { true, { 0.0, 0.0, 0.0, 0.0, 18.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 45.0, 15.0, 25.0, 20.0, 8.0, 78.0, -9.0, 58.0, 0.0 },
        { 0.0, 0.0, 0.0, 45.0, 15.0, 25.0, 20.0, 8.0, 78.0, -9.0, 58.0, 0.0 } } },
    // DRIVER
    { true, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 55.0, 8.0, 44.0, 20.0, 5.0, 82.0, 0.0, 62.0, 5.0 },
        { 0.0, 0.0, 0.0, 55.0, 8.0, 44.0, 20.0, 5.0, 82.0, 0.0, 62.0, 5.0 } } },
    // PILOT
    { false, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 90.0, 10.0, 25.0, 0.0, 0.5, 88.0, 0.0, 65.0, 0.0 },
        { 0.0, 0.0, 45.0, 100.0, 10.0, 17.0, 0.0, 0.5, 88.0, 0.0, 65.0, 0.0 } } },
    // RECUMBENT
    { true, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 90.0, 15.0, 0.0, 0.0, 0.5, 94.0, 0.0, 105.0, 0.0 },
        { 0.0, 0.0, 0.0, 90.0, 15.0, 0.0, 0.0, 0.5, 94.0, 0.0, 105.0, 0.0 } } },
    // NBP_SKYLAB
    { true, { 0.0, 0.0, 0.0, 0.0, 24.0, 0.0, 0.0 },
      { { 0.0, 0.0, -30.0, 90.0, 47.0, 28.0, 30.0, 18.5, 50.0, 0.0, 50.0, -21.0 },
        { 0.0, 0.0, -30.0, 90.0, 47.0, 28.0, 30.0, 18.5, 50.0, 0.0, 50.0, -21.0 } } },
    // NBP_ISS
    { true, { 0.0, 0.0, 0.0, 0.0, 28.0, 0.0, 0.0 },
      { { 0.0, 0.0, -30.0, 58.0, 53.0, 28.0, 30.0, 18.5, 45.0, 0.0, 55.0, -21.0 },
        { 0.0, 0.0, -30.0, 58.0, 53.0, 28.0, 30.0, 18.5, 45.0, 0.0, 55.0, -21.0 } } },
    // KNEELING
    { true, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 15.0, 20.0, 0.0, 0.0, 0.5, 5.0, 0.0, 90.0, -45.0 },
        { 0.0, 0.0, 0.0, 15.0, 20.0, 0.0, 0.0, 0.5, 5.0, 0.0, 90.0, -45.0 } } },
    // KNEELING_ONE_KNEE
    { false, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 15.0, 20.0, 0.0, 0.0, 0.5, 90.0, 0.0, 90.0, 15.0 },
        { 0.0, 0.0, 0.0, 15.0, 20.0, 0.0, 0.0, 0.5, 5.0, 0.0, 90.0, -45.0 } } },
    // SQUATTING
    { true, { 15.0, 15.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 30.0, 15.0, 45.0, 0.0, 20.0, 110.0, -15.0, 140.0, 25.0 },
        { 0.0, 0.0, 0.0, 30.0, 15.0, 45.0, 0.0, 20.0, 110.0, -15.0, 140.0, 25.0 } } },
    // CRAWLING
    { true, { 0.0, 0.0, 0.0, 0.0, -40.0, 0.0, 0.0 },
      { { -80.0, 0.0, 0.0, 0.0, 0.0, 90.0, 0.0, 0.5, 90.0, 0.0, 90.0, -40.0 },
        { -80.0, 0.0, 0.0, 0.0, 0.0, 90.0, 0.0, 0.5, 90.0, 0.0, 90.0, -40.0 } } },
    // FORWARD_REACH
    { false, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 90.0, 0.0, 0.0, 90.0, 0.0, 0.5, 2.5, 0.0, 0.0, 0.0 },
        { 0.0, 0.0, 0.0, 15.0, 20.0, 0.0, 0.0, 0.5, 2.5, 0.0, 0.0, 0.0 } } },
    // OVERHEAD_REACH
    { false, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 0.0, 0.0, 180.0, 0.0, 0.5, 2.5, 0.0, 0.0, 0.0 },
        { 0.0, 0.0, 0.0, 15.0, 20.0, 0.0, 0.0, 0.5, 2.5, 0.0, 0.0, 0.0 } } },
    // SPAN
    { true, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, -90.0, 0.0, 90.0, 0.0, 0.0, 0.5, 2.5, 0.0, 0.0, 0.0 },
        { 0.0, 0.0, -90.0, 0.0, 90.0, 0.0, 0.0, 0.5, 2.5, 0.0, 0.0, 0.0 } } },
    // WALKING
    { false, { 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0 },
      { { 0.0, 0.0, 0.0, 18.0, 15.0, -18.0, 0.0, 0.5, 25.0, 0.0, 5.0, 0.0 },
        { 0.0, 0.0, 0.0, 35.0, 15.0, 18.0, 0.0, 0.5, -15.0, 0.0, 38.0, -18.0 } } }
};

void HumanGeom::SetPreset()
{
    int p = m_PresetPose();
    if ( p < 0 || p >= vsp::HUMAN_NUM_PRESET_POSE )
    {
        return;
    }
    const HumanPresetPose &pp = human_preset_poses[p];

    m_RLSymFlag = pp.m_Sym;
    Parm *trunk[7] = { &m_Back, &m_Waist, &m_TorsoTwist, &m_TorsoBend, &m_Nod, &m_RotateHead, &m_HeadTilt };
    for ( int j = 0; j < 7; j++ )
    {
        trunk[j]->Set( pp.m_Trunk[j] );
    }

    Parm *sides[2][12] = { { &m_WristRt, &m_WristDevRt, &m_ForearmRt, &m_ElbowRt, &m_ShoulderABADRt, &m_ShoulderFERt, &m_ShoulderIERt,
                             &m_HipABADRt, &m_HipFERt, &m_HipIERt, &m_KneeRt, &m_AnkleRt },
                           { &m_WristLt, &m_WristDevLt, &m_ForearmLt, &m_ElbowLt, &m_ShoulderABADLt, &m_ShoulderFELt, &m_ShoulderIELt,
                             &m_HipABADLt, &m_HipFELt, &m_HipIELt, &m_KneeLt, &m_AnkleLt } };
    for ( int s = 0; s < 2; s++ )
    {
        for ( int j = 0; j < 12; j++ )
        {
            sides[s][j]->Set( pp.m_Side[s][j] );
        }
    }
}

static void SetPartial( const vec3d &pivot, const vec3d &axis, double angle, HumanPartialRot &pr )
{
    pr.m_Pivot = pivot;
    pr.m_Axis = axis;
    pr.m_Angle = angle;
}

// A transformation that rotates about pivot, as a partial rotation.
static void RotationPartial( const vec3d &pivot, const Matrix4d &T, HumanPartialRot &pr )
{
    const double *m = T.const_data();
    double c = 0.5 * ( m[0] + m[5] + m[10] - 1.0 );
    c = std::min( 1.0, std::max( -1.0, c ) );
    double ang = acos( c );
    pr.m_Pivot = pivot;
    pr.m_Axis = vec3d( 0, 0, 1 );
    pr.m_Angle = 0.0;
    if ( sin( ang ) > 1e-9 )
    {
        // Right-handed axis of the matrix ( row, column ) = m[ column * 4 + row ]; Matrix4d::rotate
        // turns left-handed.
        pr.m_Axis = vec3d( m[6] - m[9], m[8] - m[2], m[1] - m[4] );
        pr.m_Angle = -ang;
    }
}

void HumanGeom::UpdateSurf()
{
    ValidateParms();

    // Assemble the 6-element anthropometric input vector used to reconstruct the
    // mesh and skeleton via Y = Ybar + Q * vars.
    double stamm = m_Stature() / Get_mm2UX();

    vector < double > vars(6);
    vars[0] = stamm;
    vars[1] = m_BMI();
    vars[2] = m_SitFrac();
    vars[3] = m_Age();
    vars[4] = m_BMI() * m_Age();
    vars[5] = 1.0;

    // Compute anthropometric skeleton.  Geometry is Y = Ybar + Q * vars, where the
    // precomputed Q folds the old coeffs and principal-component matrices together.
    vector < vec3d > sv( NUM_SKEL_VERT );

    if ( m_GenderFlag() == vsp::MALE )
    {
        ComputeResultsSkel( m_male_skel_Q, vars, m_male_skel_verts, sv );
    }
    else
    {
        ComputeResultsSkel( m_female_skel_Q, vars, m_female_skel_verts, sv );
    }
    CopyVertsToSkel( sv );


    // Compute pose transformations.
    Matrix4d t_rtwrist, t_rtforearm, t_rtbicep, t_rtclav, t_rtgh, t_rtfoot, t_rtshin, t_rtthigh, t_back, t_waist, t_head;
    Matrix4d t_ltwrist, t_ltforearm, t_ltbicep, t_ltclav, t_ltgh, t_ltfoot, t_ltshin, t_ltthigh;

    ComputeShoulderTrans( RSHOULDER, RELBOW, m_ShoulderABADRt() * M_PI / 180.0, m_ShoulderFERt() * M_PI / 180.0,
                          m_ShoulderIERt() * M_PI / 180.0, t_rtbicep );
    ComputeShoulderGirdleTrans( RSHOULDER, RELBOW, t_rtbicep, false, t_rtclav, t_rtgh );
    t_rtbicep.postMult( t_rtgh );

    ComputeElbowTrans( RSHOULDER, RELBOW, RWRIST, m_ElbowRt() * M_PI / 180.0, t_rtforearm );
    t_rtforearm.postMult( t_rtbicep );

    ComputeForearmTrans( RELBOW, RWRIST, RWRISTAX, RFINGER, m_ForearmRt() * M_PI / 180.0, -m_WristRt() * M_PI / 180.0, -m_WristDevRt() * M_PI / 180.0, t_rtwrist);
    t_rtwrist.postMult( t_rtforearm );

    ComputeShoulderTrans( LSHOULDER, LELBOW, -m_ShoulderABADLt() * M_PI / 180.0, m_ShoulderFELt() * M_PI / 180.0,
                          -m_ShoulderIELt() * M_PI / 180.0, t_ltbicep );
    ComputeShoulderGirdleTrans( LSHOULDER, LELBOW, t_ltbicep, true, t_ltclav, t_ltgh );
    t_ltbicep.postMult( t_ltgh );

    ComputeElbowTrans( LSHOULDER, LELBOW, LWRIST, m_ElbowLt() * M_PI / 180.0, t_ltforearm );
    t_ltforearm.postMult( t_ltbicep );

    ComputeForearmTrans( LELBOW, LWRIST, LWRISTAX, LFINGER, -m_ForearmLt() * M_PI / 180.0, m_WristLt() * M_PI / 180.0, -m_WristDevLt() * M_PI / 180.0, t_ltwrist);
    t_ltwrist.postMult( t_ltforearm );

    ComputeHeadTrans( ORIGIN, HEAD, m_Nod() * M_PI / 180.0, m_RotateHead() * M_PI / 180.0, m_HeadTilt() * M_PI / 180.0, t_head );


    // The side bend is split between the back and the waist; the twist turns everything below the
    // chest about the spine.
    double bend = m_TorsoBend() * M_PI / 180.0;
    double twist = m_TorsoTwist() * M_PI / 180.0;
    ComputeBackTrans( ORIGIN, BACK, WAIST, m_Back() * M_PI / 180.0, 0.5 * bend, t_back );

    ComputeWaistTrans( ORIGIN, BACK, WAIST, RHIP, m_Waist() * M_PI / 180.0, 0.5 * bend, twist, t_waist );
    t_waist.postMult( t_back );

    ComputeHipTrans( WAIST, RHIP, RKNEE, m_HipABADRt() * M_PI / 180.0, m_HipFERt() * M_PI / 180.0, m_HipIERt() * M_PI / 180.0,
                     t_rtthigh );
    t_rtthigh.postMult( t_waist );

    ComputeKneeTrans( RHIP, RKNEE, RANKLE, m_KneeRt() * M_PI / 180.0, t_rtshin );
    t_rtshin.postMult( t_rtthigh );

    ComputeAnkleTrans( RKNEE, RANKLE, RTOE, m_AnkleRt() * M_PI / 180.0, t_rtfoot );
    t_rtfoot.postMult( t_rtshin );


    ComputeHipTrans( WAIST, LHIP, LKNEE, -m_HipABADLt() * M_PI / 180.0, m_HipFELt() * M_PI / 180.0, -m_HipIELt() * M_PI / 180.0,
                     t_ltthigh );
    t_ltthigh.postMult( t_waist );

    ComputeKneeTrans( LHIP, LKNEE, LANKLE, m_KneeLt() * M_PI / 180.0, t_ltshin );
    t_ltshin.postMult( t_ltthigh );

    ComputeAnkleTrans( LKNEE, LANKLE, LTOE, m_AnkleLt() * M_PI / 180.0, t_ltfoot );
    t_ltfoot.postMult( t_ltshin );


    // Pose skeleton.
    m_PoseSkelVerts = m_SkelVerts;

    m_PoseSkelVerts[WAIST] = t_back.xform( m_PoseSkelVerts[WAIST] );

    m_PoseSkelVerts[RHIP] = t_waist.xform( m_PoseSkelVerts[RHIP] );
    m_PoseSkelVerts[LHIP] = t_waist.xform( m_PoseSkelVerts[LHIP] );

    m_PoseSkelVerts[HEAD] = t_head.xform( m_PoseSkelVerts[HEAD] );
    m_PoseSkelVerts[REYE] = t_head.xform( m_PoseSkelVerts[REYE] );
    m_PoseSkelVerts[LEYE] = t_head.xform( m_PoseSkelVerts[LEYE] );
    m_PoseSkelVerts[DES_EYE] = t_head.xform( m_PoseSkelVerts[DES_EYE] );

    m_PoseSkelVerts[RSHOULDER] = t_rtclav.xform( m_PoseSkelVerts[RSHOULDER] );
    m_PoseSkelVerts[RELBOW] = t_rtbicep.xform( m_PoseSkelVerts[RELBOW] );
    m_PoseSkelVerts[RWRIST] = t_rtforearm.xform( m_PoseSkelVerts[RWRIST] );
    m_PoseSkelVerts[RWRISTAX] = t_rtforearm.xform( m_PoseSkelVerts[RWRISTAX] );
    m_PoseSkelVerts[RFINGER] = t_rtwrist.xform( m_PoseSkelVerts[RFINGER] );

    m_PoseSkelVerts[LSHOULDER] = t_ltclav.xform( m_PoseSkelVerts[LSHOULDER] );
    m_PoseSkelVerts[LELBOW] = t_ltbicep.xform( m_PoseSkelVerts[LELBOW] );
    m_PoseSkelVerts[LWRIST] = t_ltforearm.xform( m_PoseSkelVerts[LWRIST] );
    m_PoseSkelVerts[LWRISTAX] = t_ltforearm.xform( m_PoseSkelVerts[LWRISTAX] );
    m_PoseSkelVerts[LFINGER] = t_ltwrist.xform( m_PoseSkelVerts[LFINGER] );

    m_PoseSkelVerts[RKNEE] = t_rtthigh.xform( m_PoseSkelVerts[RKNEE] );
    m_PoseSkelVerts[RANKLE] = t_rtshin.xform( m_PoseSkelVerts[RANKLE] );
    m_PoseSkelVerts[RTOE] = t_rtfoot.xform( m_PoseSkelVerts[RTOE] );

    m_PoseSkelVerts[LKNEE] = t_ltthigh.xform( m_PoseSkelVerts[LKNEE] );
    m_PoseSkelVerts[LANKLE] = t_ltshin.xform( m_PoseSkelVerts[LANKLE] );
    m_PoseSkelVerts[LTOE] = t_ltfoot.xform( m_PoseSkelVerts[LTOE] );


    // The transformation of each bone; the bones not set here do not move.
    unsigned int nbones = m_SkelVerts.size();
    vector < Matrix4d > bone_mats( nbones );

    bone_mats[NECK] = t_head;
    bone_mats[SKULL] = t_head;
    bone_mats[LORBITAL] = t_head;
    bone_mats[RORBITAL] = t_head;

    bone_mats[LOWSPINE] = t_waist;

    bone_mats[LPELVIS] = t_waist;
    bone_mats[RPELVIS] = t_waist;

    bone_mats[RHAND] = t_rtwrist;
    bone_mats[RWRISTBASE] = t_rtforearm;
    bone_mats[RFOREARM] = t_rtforearm;
    bone_mats[RBICEP] = t_rtbicep;
    bone_mats[RCLAV] = t_rtclav;

    bone_mats[LHAND] = t_ltwrist;
    bone_mats[LWRISTBASE] = t_ltforearm;
    bone_mats[LFOREARM] = t_ltforearm;
    bone_mats[LBICEP] = t_ltbicep;
    bone_mats[LCLAV] = t_ltclav;

    bone_mats[RFOOT] = t_rtfoot;
    bone_mats[RSHIN] = t_rtshin;
    bone_mats[RTHIGH] = t_rtthigh;

    bone_mats[LFOOT] = t_ltfoot;
    bone_mats[LSHIN] = t_ltshin;
    bone_mats[LTHIGH] = t_ltthigh;

    // Build up vision transformation matrix.
    Matrix4d tcenter1;
    tcenter1.translatev( -m_SkelVerts[WAIST] );
    Matrix4d tfinal1 = t_waist;
    tfinal1.affineInverse();
    tcenter1.matMult( tfinal1 );
    m_TVision = t_head;
    m_TVision.postMult( tcenter1 );

    // Process main geometry
    m_MainVerts.clear();
    m_MainVerts.resize( NUM_MESH_VERT * 2 );

    // Anthropometric calculation of base mesh
    if ( m_GenderFlag() == vsp::MALE )
    {
        ComputeResultsMesh( m_male_half_Q, vars, m_male_half_verts, m_MainVerts );
    }
    else
    {
        ComputeResultsMesh( m_female_half_Q, vars, m_female_half_verts, m_MainVerts );
    }

    // The rotations the tet mesh's handles spread along their bones, as the transformations above
    // apply them.
    vector < HumanPartialRot > partials( HUMAN_NUM_PARTIALS );
    SetPartial( m_SkelVerts[ ORIGIN ], m_SkelVerts[ WAIST ] - m_SkelVerts[ ORIGIN ], twist, partials[ HUMAN_PARTIAL_TORSO ] );
    RotationPartial( m_SkelVerts[ ORIGIN ], t_head, partials[ HUMAN_PARTIAL_NECK ] );
    SetPartial( m_SkelVerts[ RSHOULDER ], m_SkelVerts[ RELBOW ] - m_SkelVerts[ RSHOULDER ], m_ShoulderIERt() * M_PI / 180.0,
                partials[ HUMAN_PARTIAL_RSHOULDER_IE ] );
    SetPartial( m_SkelVerts[ LSHOULDER ], m_SkelVerts[ LELBOW ] - m_SkelVerts[ LSHOULDER ], -m_ShoulderIELt() * M_PI / 180.0,
                partials[ HUMAN_PARTIAL_LSHOULDER_IE ] );
    SetPartial( m_SkelVerts[ RWRIST ], m_SkelVerts[ RWRIST ] - m_SkelVerts[ RELBOW ], m_ForearmRt() * M_PI / 180.0,
                partials[ HUMAN_PARTIAL_RPRONATION ] );
    SetPartial( m_SkelVerts[ LWRIST ], m_SkelVerts[ LWRIST ] - m_SkelVerts[ LELBOW ], -m_ForearmLt() * M_PI / 180.0,
                partials[ HUMAN_PARTIAL_LPRONATION ] );
    SetPartial( m_SkelVerts[ RHIP ], m_SkelVerts[ RKNEE ] - m_SkelVerts[ RHIP ], m_HipIERt() * M_PI / 180.0,
                partials[ HUMAN_PARTIAL_RHIP_IE ] );
    SetPartial( m_SkelVerts[ LHIP ], m_SkelVerts[ LKNEE ] - m_SkelVerts[ LHIP ], -m_HipIELt() * M_PI / 180.0,
                partials[ HUMAN_PARTIAL_LHIP_IE ] );

    PoseTetRig( bone_mats, partials, vars );

    // Get scale for units.
    double sf = Get_mm2UX();

    // Calculate volume of posed figure
    m_Volume = CalculateVolume() * sf * sf * sf;

    if ( m_AutoDensity() )
    {
        m_Density = m_Mass() / m_Volume();
    }

    // Final positioning & scale -- hold waist fixed & origin
    Matrix4d tcenter;
    tcenter.translatev( -m_SkelVerts[WAIST] );

    Matrix4d sc;
    sc.scale( sf );
    tcenter.postMult( sc );

    tcenter.xformvec( m_SkelVerts );

    Matrix4d tfinal = t_waist;
    tfinal.affineInverse();
    tcenter.matMult( tfinal );

    tcenter.xformvec( m_MainVerts );
    tcenter.xformvec( m_PoseSkelVerts );

    // The surfaces, placed as the mesh is.
    if ( m_Representation() == vsp::HUMAN_REP_SURF )
    {
        m_TessU.Activate();
        m_TessW.Activate();

        vector < HumanBezNet > nets;
        BuildHumanBezierNets( m_GenderFlag(), vars, nets );

        // Each control point follows the tet that carries it, as the mesh was posed.
        vector < vec3d > rest;
        for ( int n = 0; n < ( int )nets.size(); n++ )
        {
            for ( int i = 0; i < ( int )nets[n].m_Pnts.size(); i++ )
            {
                rest.insert( rest.end(), nets[n].m_Pnts[i].begin(), nets[n].m_Pnts[i].end() );
            }
        }
        vector < vec3d > posed;
        m_TetRig.PosePoints( rest, posed );
        int k = 0;
        for ( int n = 0; n < ( int )nets.size(); n++ )
        {
            for ( int i = 0; i < ( int )nets[n].m_Pnts.size(); i++ )
            {
                for ( int j = 0; j < ( int )nets[n].m_Pnts[i].size(); j++ )
                {
                    nets[n].m_Pnts[i][j] = posed[k];
                    k++;
                }
            }
        }

        BuildHumanBezierSurfs( m_GenderFlag(), nets, tcenter, m_MainSurfVec );

        // The eyes on the surface, and the design eye between them.
        GetHumanBezierEyes( m_GenderFlag(), nets, m_MainSurfVec, m_PoseSkelVerts[REYE], m_PoseSkelVerts[LEYE] );
        m_PoseSkelVerts[DES_EYE] = ( m_PoseSkelVerts[REYE] + m_PoseSkelVerts[LEYE] ) * 0.5;
    }
    else
    {
        m_TessU.Deactivate();
        m_TessW.Deactivate();

        m_MainSurfVec.clear();
    }
}

double HumanGeom::CalculateVolume()
{
    int num_tris = NUM_MESH_TRI;

    double vol = 0;

    for ( int t = 0 ; t < ( int ) num_tris ; t++ )
    {
        vec3d p0 = m_MainVerts[m_half_tris[t][0]];
        vec3d p1 = m_MainVerts[m_half_tris[t][1]];
        vec3d p2 = m_MainVerts[m_half_tris[t][2]];

        vol += tetra_volume( p0, p1, p2 );
    }

    for ( int t = 0 ; t < ( int ) num_tris ; t++ )
    {
        vec3d p0 = m_MainVerts[m_half_tris[t][0] + NUM_MESH_VERT];
        vec3d p1 = m_MainVerts[m_half_tris[t][2] + NUM_MESH_VERT];
        vec3d p2 = m_MainVerts[m_half_tris[t][1] + NUM_MESH_VERT];

        vol += tetra_volume( p0, p1, p2 );
    }

    return vol;
}

void HumanGeom::UpdateBBox()
{
    if ( !IsHumanMeshRep() )
    {
        Geom::UpdateBBox();
        return;
    }

    BndBox new_box;

    for ( int j = 0 ; j < ( int )m_Verts.size() ; j++ )
    {
        for ( int i = 0; i < ( int )m_Verts[j].size(); i++ )
        {
            new_box.Update( m_Verts[j][i] );
        }
    }

    if ( new_box != m_BBox )
    {
        m_BbXLen = new_box.GetMax( 0 ) - new_box.GetMin( 0 );
        m_BbYLen = new_box.GetMax( 1 ) - new_box.GetMin( 1 );
        m_BbZLen = new_box.GetMax( 2 ) - new_box.GetMin( 2 );

        m_BbXMin = new_box.GetMin( 0 );
        m_BbYMin = new_box.GetMin( 1 );
        m_BbZMin = new_box.GetMin( 2 );

        m_BBox = new_box;
        m_ScaleIndependentBBox = m_BBox;
    }
}

// This is substantially similar to Geom::UpdateSymmAttach() and could probably be combined in a meaningful way.
void HumanGeom::UpdateSymmAttach()
{
    if ( !IsHumanMeshRep() )
    {
        Geom::UpdateSymmAttach();
        return;
    }

    unsigned int num_surf = GetNumTotalMeshs();
    m_Verts.clear();
    m_FlipNormal.clear();

    m_MainSurfIndxVec.clear();
    m_SurfSymmMap.clear();
    m_SurfCopyIndx.clear();

    m_Verts.resize( num_surf );
    m_FlipNormal.resize( num_surf, false );

    m_MainSurfIndxVec.resize( num_surf, -1 );
    m_SurfSymmMap.resize( num_surf );
    m_SurfCopyIndx.resize( num_surf );

    int num_main = GetNumMainMeshs();                 // Currently hard-coded to 1.  Some of below is over-complex for this case.
    for ( int i = 0 ; i < ( int )num_main ; i++ )
    {
        m_Verts[i] = m_MainVerts;
        m_FlipNormal[i] = GetFlipReversesNormal();     // Main mesh is properly oriented unless flipped.
        m_MainSurfIndxVec[i] = i;
        m_SurfSymmMap[ m_MainSurfIndxVec[i] ].push_back( i );
        m_SurfCopyIndx[i] = 0;
    }

    m_TransMatVec.resize( num_surf, Matrix4d() );
    // Compute Relative Translation Matrix
    Matrix4d symmOriginMat;
    Matrix4d relTrans;
    if ( m_SymAncestOriginFlag() )
    {
        symmOriginMat = GetAncestorAttachMatrix( m_SymAncestor() - 1 );
    }
    else
    {
        symmOriginMat = GetAncestorModelMatrix( m_SymAncestor() - 1 );
    }
    relTrans = symmOriginMat;
    relTrans.affineInverse();
    relTrans.matMult( m_ModelMatrix.data() );

    // The flip goes innermost.
    relTrans.matMult( GetFlipMat().data() );

    for ( int i = 0 ; i < ( int )m_TransMatVec.size() ; i++ )
    {
        m_TransMatVec[i].initMat( relTrans.data() );
    }

    // Copy main surfs
    int symFlag = GetSymFlag();
    if ( symFlag != 0 )
    {
        int numShifts = -1;
        Matrix4d Ref; // Reflection Matrix
        Matrix4d Ref_Orig; // Original Reflection Matrix
        Matrix4d Rel; // Relative Transformation matrix with Reflection applied ( this is for the main surfaces )

        double angle = ( 360 ) / ( double )m_SymRotN();
        int currentIndex = num_main;
        bool radial = false;

        for ( int i = 0 ; i < GetNumSymFlags() ; i ++ ) // Loop through each of the set sym flags
        {
            // Find next set sym flag
            while ( true )
            {
                numShifts++;
                if ( ( ( symFlag >> numShifts ) & ( 1 << 0 ) ) || numShifts > vsp::SYM_NUM_TYPES )
                {
                    break;
                }
            }

            // Create Reflection Matrix
            if ( ( 1 << numShifts ) == vsp::SYM_XY )
            {
                Ref.loadXYRef();
            }
            else if ( ( 1 << numShifts ) == vsp::SYM_XZ )
            {
                Ref.loadXZRef();
            }
            else if ( ( 1 << numShifts ) == vsp::SYM_YZ )
            {
                Ref.loadYZRef();
            }
            else if ( ( 1 << numShifts ) == vsp::SYM_ROT_X )
            {
                Ref.loadIdentity();
                Ref.rotateX( angle );
                Ref_Orig = Ref;
                radial = true;
            }
            else if ( ( 1 << numShifts ) == vsp::SYM_ROT_Y )
            {
                Ref.loadIdentity();
                Ref.rotateY( angle );
                Ref_Orig = Ref;
                radial = true;
            }
            else if ( ( 1 << numShifts ) == vsp::SYM_ROT_Z )
            {
                Ref.loadIdentity();
                Ref.rotateZ( angle );
                Ref_Orig = Ref;
                radial = true;
            }

            // number of additional surfaces for a single reflection ( for rotational reflections it is m_SymRotN-1 times this number
            int numAddSurfs = currentIndex;
            int addIndex = 0;

            for ( int j = currentIndex ; j < currentIndex + numAddSurfs ; j++ )
            {
                if ( radial ) // rotational reflection
                {
                    for ( int k = 0 ; k < m_SymRotN() - 1 ; k++ )
                    {
                        m_Verts[j + k * numAddSurfs] = m_Verts[j - currentIndex];
                        m_FlipNormal[j + k * numAddSurfs] = m_FlipNormal[j - currentIndex];

                        m_MainSurfIndxVec[j + k * numAddSurfs] = m_MainSurfIndxVec[j - currentIndex];
                        m_SurfCopyIndx[j + k * numAddSurfs] = m_SurfSymmMap[ m_MainSurfIndxVec[j + k * numAddSurfs] ].size();
                        m_SurfSymmMap[ m_MainSurfIndxVec[j + k * numAddSurfs] ].push_back( j + k * numAddSurfs );
                        m_TransMatVec[j + k * numAddSurfs].initMat( m_TransMatVec[j - currentIndex].data() );
                        m_TransMatVec[j + k * numAddSurfs].postMult( Ref.data() ); // Apply Reflection

                        // Increment rotation by the angle
                        Ref.postMult( Ref_Orig.data() );
                        addIndex++;
                    }
                    // Reset reflection matrices to the beginning angle
                    Ref = Ref_Orig;
                }
                else
                {
                    m_Verts[j] = m_Verts[j - currentIndex];
                    m_FlipNormal[j] = !m_FlipNormal[j - currentIndex];

                    m_MainSurfIndxVec[j] = m_MainSurfIndxVec[j - currentIndex];
                    m_SurfCopyIndx[j] = m_SurfSymmMap[ m_MainSurfIndxVec[j] ].size();
                    m_SurfSymmMap[ m_MainSurfIndxVec[ j ] ].push_back( j );
                    m_TransMatVec[j].initMat( m_TransMatVec[j - currentIndex].data() );
                    m_TransMatVec[j].postMult( Ref.data() ); // Apply Reflection
                    addIndex++;
                }
            }

            currentIndex += addIndex;
            radial = false;
        }
    }

    Matrix4d retrun_relTrans = relTrans;
    retrun_relTrans.affineInverse();

    m_FeaTransMatVec.clear();
    m_FeaTransMatVec.resize( num_surf );

    //==== Save Transformation Matrix and Apply Transformations ====//
    for ( int i = 0 ; i < num_surf ; i++ )
    {
        m_TransMatVec[i].postMult( symmOriginMat.data() );
        m_TransMatVec[i].xformvec( m_Verts[i] );     // Apply total transformation to meshes
        m_FeaTransMatVec[i] = m_TransMatVec[i];
        m_FeaTransMatVec[i].matMult( retrun_relTrans.data() ); // m_FeaTransMatVec does not include the relTrans matrix
    }

}

void HumanGeom::UpdateDrawObj()
{
    if ( !IsHumanMeshRep() )
    {
        Geom::UpdateDrawObj();
        return;
    }

    BuildHumanDrawObjs( m_Verts, m_FlipNormal, m_WireShadeDrawObj_vec );

    //==== Bounding Box ====//
    m_HighlightDrawObj.m_PntVec = m_BBox.GetBBoxDrawLines();
    m_HighlightDrawObj.m_GeomChanged = true;


    // Flag the DrawObjects as changed
    for ( int i = 0 ; i < ( int )m_WireShadeDrawObj_vec.size(); i++ )
    {
        m_WireShadeDrawObj_vec[i].m_GeomChanged = true;
    }

    //=== Axis ===//
    if ( m_AxisDrawObj_vec.size() != 3 )
    {
        m_AxisDrawObj_vec.clear();
        m_AxisDrawObj_vec.resize( 3 );
    }
    for ( int i = 0; i < 3; i++ )
    {
        m_AxisDrawObj_vec[i].m_PntVec.clear();
        MakeDashedLine( m_AttachOrigin,  m_AttachAxis[i], 4, m_AxisDrawObj_vec[i].m_PntVec );
        vec3d c;
        c.v[i] = 1.0;
        m_AxisDrawObj_vec[i].m_LineColor = c;
        m_AxisDrawObj_vec[i].m_GeomChanged = true;
    }
}

void HumanGeom::LoadDrawObjs( vector< DrawObj* > & draw_obj_vec )
{
    if ( !IsHumanMeshRep() )
    {
        Geom::LoadDrawObjs( draw_obj_vec );
        return;
    }

    char str[256];

    for ( int i = 0 ; i < ( int )m_WireShadeDrawObj_vec.size() ; i++ )
    {
        // Symmetry drawObjs have same m_ID. Make them unique by adding index
        // at the end of m_ID.
        snprintf( str, sizeof( str ),  "_%d", i );
        m_WireShadeDrawObj_vec[i].m_GeomID = m_ID + str;
        m_WireShadeDrawObj_vec[i].m_Visible = GetSetFlag( vsp::SET_SHOWN );

        // Set Render Destination to Main VSP Window.
        m_WireShadeDrawObj_vec[i].m_Screen = DrawObj::VSP_MAIN_SCREEN;

        Material * material = m_GuiDraw.getMaterial();

        for ( int j = 0; j < 4; j++ )
            m_WireShadeDrawObj_vec[i].m_MaterialInfo.Ambient[j] = (float)material->m_Ambi[j];

        for ( int j = 0; j < 4; j++ )
            m_WireShadeDrawObj_vec[i].m_MaterialInfo.Diffuse[j] = (float)material->m_Diff[j];

        for ( int j = 0; j < 4; j++ )
            m_WireShadeDrawObj_vec[i].m_MaterialInfo.Specular[j] = (float)material->m_Spec[j];

        for ( int j = 0; j < 4; j++ )
            m_WireShadeDrawObj_vec[i].m_MaterialInfo.Emission[j] = (float)material->m_Emis[j];

        m_WireShadeDrawObj_vec[i].m_MaterialInfo.Shininess = (float)material->m_Shininess;


        vec3d lineColor = vec3d( m_GuiDraw.GetWireColor().x() / 255.0,
                                 m_GuiDraw.GetWireColor().y() / 255.0,
                                 m_GuiDraw.GetWireColor().z() / 255.0 );

        m_WireShadeDrawObj_vec[i].m_LineWidth = 1.0;
        m_WireShadeDrawObj_vec[i].m_LineColor = lineColor;


        draw_obj_vec.push_back( &m_WireShadeDrawObj_vec[i] );

    }

    TMeshRole::SetTriDrawObjTypes( m_WireShadeDrawObj_vec, m_GuiDraw.GetDrawType() );

    LoadMarkerDrawObjs( draw_obj_vec );

    // Load BoundingBox and Axes
    m_HighlightDrawObj.m_Screen = DrawObj::VSP_MAIN_SCREEN;
    m_HighlightDrawObj.m_GeomID = BBOXHEADER + m_ID;
    m_HighlightDrawObj.m_Visible = m_Vehicle->IsGeomActive( m_ID );
    m_HighlightDrawObj.m_LineWidth = 2.0;
    m_HighlightDrawObj.m_LineColor = vec3d( 1.0, 0., 0.0 );
    m_HighlightDrawObj.m_Type = DrawObj::VSP_LINES;
    draw_obj_vec.push_back( &m_HighlightDrawObj );

    for ( int i = 0; i < m_AxisDrawObj_vec.size(); i++ )
    {
        m_AxisDrawObj_vec[i].m_Screen = DrawObj::VSP_MAIN_SCREEN;
        snprintf( str, sizeof( str ),  "_%d", i );
        m_AxisDrawObj_vec[i].m_GeomID = m_ID + "Axis_" + str;
        m_AxisDrawObj_vec[i].m_Visible = m_Vehicle->IsGeomActive( m_ID );
        m_AxisDrawObj_vec[i].m_LineWidth = 2.0;
        m_AxisDrawObj_vec[i].m_Type = DrawObj::VSP_LINES;
        draw_obj_vec.push_back( &m_AxisDrawObj_vec[i] );
    }

}

// The skeleton, as built and as posed, at placer's main copy.
void HumanGeom::BuildMarkerDrawObjs( Geom* placer, vector< DrawObj > &marker_vec )
{
    if ( marker_vec.size() != 2 )
    {
        marker_vec.clear();
        marker_vec.resize(2);
    }
    marker_vec[0].m_PntVec.clear();
    marker_vec[1].m_PntVec.clear();
    marker_vec[0].m_GeomChanged = true;
    marker_vec[0].m_LineWidth = 3.0;
    marker_vec[0].m_LineColor = vec3d( 0.0, 0.0, 0.0 );
    marker_vec[1].m_GeomChanged = true;
    marker_vec[1].m_LineWidth = 3.0;
    marker_vec[1].m_LineColor = vec3d( 0.0, 0.0, 1.0 );

    for ( int i = 0; i < 2; i++ )
    {
        char str[256];
        snprintf( str, sizeof( str ),  "_%d", i );
        marker_vec[i].m_Screen = DrawObj::VSP_MAIN_SCREEN;
        marker_vec[i].m_GeomID = placer->GetID() + "Feature_" + str;
        marker_vec[i].m_Type = DrawObj::VSP_LINES;
    }

    vector< Matrix4d > trans_vec = placer->GetTransMatVec();
    if ( trans_vec.empty() )
    {
        return;
    }

    marker_vec[0].m_PntVec.resize( ( NUM_SKEL - 1 ) * 2 );
    marker_vec[1].m_PntVec.resize( ( NUM_SKEL - 1 ) * 2 );

    const int prevarr[] = {-1, 0, 1, 0, 2, 4, 5, 6, 2, 8, 9, 10, 0, 12, 13, 14, 0, 16, 17, 18, 22, 22, 3, 18, 14};

    for ( int i = 1; i < NUM_SKEL; i++ )
    {
        int iprev = prevarr[i];

        marker_vec[0].m_PntVec[ (i - 1) * 2 ] = m_SkelVerts[iprev];
        marker_vec[0].m_PntVec[ (i - 1) * 2 + 1 ] = m_SkelVerts[i];

        marker_vec[1].m_PntVec[ (i - 1) * 2 ] = m_PoseSkelVerts[iprev];
        marker_vec[1].m_PntVec[ (i - 1) * 2 + 1 ] = m_PoseSkelVerts[i];
    }

    // The skeleton is in the Human's own frame, like the body.
    trans_vec[0].xformvec( marker_vec[0].m_PntVec );
    trans_vec[0].xformvec( marker_vec[1].m_PntVec );
}

// Shown with the feature lines, when this Human says to show its skeleton.
void HumanGeom::SetMarkerVisibility( Geom* placer, vector< DrawObj > &marker_vec )
{
    bool visible = placer->m_GuiDraw.GetDispFeatureFlag() && placer->GetSetFlag( vsp::SET_SHOWN ) && m_ShowSkelFlag();
    for ( int i = 0; i < ( int )marker_vec.size(); i++ )
    {
        marker_vec[i].m_Visible = visible;
    }
}

//==== Count Number of Sym Surfaces ====//
int HumanGeom::GetNumTotalMeshs() const
{
    return GetNumSymmCopies() * GetNumMainMeshs();
}

void HumanGeom::ApplyScale( double currentScale )
{
}

void HumanGeom::CreateDegenGeom( vector<DegenGeom> &dgs, bool preview, const int & n_ref )
{
    if ( !IsHumanMeshRep() )
    {
        Geom::CreateDegenGeom( dgs, preview, n_ref );
        return;
    }

    unsigned int num_meshes = GetNumTotalMeshs();

    dgs.resize( num_meshes );

    for ( int i = 0; i < num_meshes; i++ )
    {
        DegenGeom &degenGeom = dgs[i];

        degenGeom.setType( DegenGeom::MESH_TYPE );

        degenGeom.setParentGeom( this );
        degenGeom.setSurfNum( i );
        degenGeom.setFlipNormal( m_FlipNormal[i] );
        degenGeom.setMainSurfInd( m_MainSurfIndxVec[i] );
        degenGeom.setSymCopyInd( m_SurfCopyIndx[i] );

        vector < double > tmatvec( 16 );
        for ( int j = 0; j < 16; j++ )
        {
            tmatvec[ j ] = m_TransMatVec[i].data()[ j ];
        }
        degenGeom.setTransMat( tmatvec );

        degenGeom.setNumXSecs( 0 );
        degenGeom.setNumPnts( 0 );
        degenGeom.setName( GetName() );
    }
}


//==== HumanVertRole: shared by HumanGeom and a Clone of one ====//

void HumanVertRole::ExpandMainVerts( const vector < vec3d > &main_verts,
                                     const vector < Matrix4d > &trans_mat_vec,
                                     vector < vector < vec3d > > &verts )
{
    verts.clear();
    verts.resize( trans_mat_vec.size() );

    for ( int i = 0 ; i < ( int )trans_mat_vec.size() ; i++ )
    {
        verts[i] = main_verts;
        trans_mat_vec[i].xformvec( verts[i] );
    }
}

vector < TMesh* > HumanVertRole::BuildHumanTMeshVec( const vector < vector < vec3d > > &verts,
                                                     const vector < bool > &flipnormal,
                                                     const Geom* geom_ptr )
{
    vector < TMesh* > retTMeshVec;

    for ( int j = 0; j < ( int )verts.size(); j++ )
    {
        if ( verts[j].size() < 2 * NUM_MESH_VERT )
        {
            continue;
        }

        bool flip = false;
        if ( j < ( int )flipnormal.size() )
        {
            flip = flipnormal[j];
        }

        TMesh* tMesh = new TMesh();
        tMesh->LoadGeomAttributes( geom_ptr );
        tMesh->m_SurfNum = j;

        // Each half is stitched with the same connectivity, the second mirrored.
        for ( int half = 0; half < 2; half++ )
        {
            int offset = 0;
            int i2 = 1;
            int i3 = 2;

            if ( half == 1 )
            {
                offset = NUM_MESH_VERT;
                i2 = 2;
                i3 = 1;
            }

            if ( flip )
            {
                std::swap( i2, i3 );
            }

            for ( int i = 0 ; i < NUM_MESH_TRI ; i++ )
            {
                vec3d p0 = verts[j][ HumanGeom::m_half_tris[i][0] + offset ];
                vec3d p1 = verts[j][ HumanGeom::m_half_tris[i][i2] + offset ];
                vec3d p2 = verts[j][ HumanGeom::m_half_tris[i][i3] + offset ];

                vec3d p10 = p1 - p0;
                vec3d p20 = p2 - p0;
                vec3d norm = cross( p10, p20 );
                norm.normalize();

                tMesh->AddTri( p0, p1, p2, norm, -1 );
            }
        }

        retTMeshVec.push_back( tMesh );
    }

    return retTMeshVec;
}

void HumanVertRole::BuildHumanDrawObjs( const vector < vector < vec3d > > &verts,
                                        const vector < bool > &flipnormal,
                                        vector < DrawObj > &draw_obj_vec )
{
    draw_obj_vec.resize( 1, DrawObj() );

    unsigned int pi = 0;
    unsigned int isize = 0;

    for ( int m = 0 ; m < ( int )verts.size() ; m++ )
    {
        if ( verts[m].size() < 2 * NUM_MESH_VERT )
        {
            continue;
        }

        bool flip = false;
        if ( m < ( int )flipnormal.size() )
        {
            flip = flipnormal[m];
        }

        isize = isize + NUM_MESH_TRI * 3 * 2;
        draw_obj_vec[0].m_PntVec.resize( isize );
        draw_obj_vec[0].m_NormVec.resize( isize );

        for ( int half = 0; half < 2; half++ )
        {
            int offset = 0;
            int i2 = 1;
            int i3 = 2;

            if ( half == 1 )
            {
                offset = NUM_MESH_VERT;
                i2 = 2;
                i3 = 1;
            }

            if ( flip )
            {
                std::swap( i2, i3 );
            }

            for ( int t = 0 ; t < NUM_MESH_TRI ; t++ )
            {
                vec3d p0 = verts[m][ HumanGeom::m_half_tris[t][0] + offset ];
                vec3d p1 = verts[m][ HumanGeom::m_half_tris[t][i2] + offset ];
                vec3d p2 = verts[m][ HumanGeom::m_half_tris[t][i3] + offset ];

                vec3d p10 = p1 - p0;
                vec3d p20 = p2 - p0;
                vec3d norm = cross( p10, p20 );
                norm.normalize();

                draw_obj_vec[0].m_PntVec[pi]     = p0;
                draw_obj_vec[0].m_PntVec[pi + 1] = p1;
                draw_obj_vec[0].m_PntVec[pi + 2] = p2;

                draw_obj_vec[0].m_NormVec[pi]     = norm;
                draw_obj_vec[0].m_NormVec[pi + 1] = norm;
                draw_obj_vec[0].m_NormVec[pi + 2] = norm;

                pi += 3;
            }
        }
    }

    for ( int i = 0 ; i < ( int )draw_obj_vec.size(); i++ )
    {
        draw_obj_vec[i].m_GeomChanged = true;
    }
}

void HumanVertRole::BuildHumanBndBox( const vector < vector < vec3d > > &verts, BndBox &bbox )
{
    bbox.Reset();

    for ( int j = 0 ; j < ( int )verts.size() ; j++ )
    {
        for ( int i = 0; i < ( int )verts[j].size(); i++ )
        {
            bbox.Update( verts[j][i] );
        }
    }
}

vector<TMesh*> HumanGeom::CreateTMeshVec( bool skipnegflipnormal, const int & n_ref ) const
{
    if ( !IsHumanMeshRep() )
    {
        return Geom::CreateTMeshVec( skipnegflipnormal, n_ref );
    }

    return BuildHumanTMeshVec( m_Verts, m_FlipNormal, this );
}

// The surfaces are tessellated per patch: m_TessU points along each and m_TessW around each.
void HumanGeom::GetUWTess( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen, vector< double > &utess, vector< double > &vtess, const int & n_ref ) const
{
    int num_w = surf.GetNumSectW() * ( m_TessW() - 1 ) + 1;
    vector < int > num_u_vec( surf.GetNumSectU(), m_TessU() );
    std::vector<int> umerge = std::vector<int>();
    surf.GetUWTess( utess, vtess, num_u_vec, num_w, m_CapUMinTess(), m_TessU(), degen, umerge, n_ref );
}

void HumanGeom::UpdateTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen, vector< vector< vec3d > > &pnts, vector< vector< vec3d > > &norms, vector< vector< vec3d > > &uw_pnts, const int & n_ref ) const
{
    int num_w = surf.GetNumSectW() * ( m_TessW() - 1 ) + 1;
    surf.Tesselate( m_TessU(), num_w, pnts, norms, uw_pnts, m_CapUMinTess(), m_TessU(), degen, n_ref );
}

void HumanGeom::UpdateSplitTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, vector< vector< vector< vec3d > > > &pnts, vector< vector< vector< vec3d > > > &norms ) const
{
    int num_w = surf.GetNumSectW() * ( m_TessW() - 1 ) + 1;
    surf.SplitTesselate( m_TessU(), num_w, pnts, norms, m_CapUMinTess(), m_TessU() );
}

bool HumanGeom::IsHumanMeshRep() const
{
    return m_Representation() == vsp::HUMAN_REP_MESH;
}

void HumanGeom::SetupFullMesh()
{
    // The half mesh's vertices on the centre plane serve both halves.
    m_VertCopySet.clear();
    for ( int i = 0; i < NUM_MESH_VERT; i++ )
    {
        double y = m_male_half_verts[i][1];
        if ( y == -y )
        {
            m_VertCopySet.emplace_hint( m_VertCopySet.end(), i );
        }
    }

    m_FullSrc.clear();
    for ( int i = 0; i < NUM_MESH_VERT; i++ )
    {
        m_FullSrc.push_back( i );
    }
    for ( int i = 0; i < NUM_MESH_VERT; i++ )
    {
        if ( m_VertCopySet.count( i ) == 0 )
        {
            m_FullSrc.push_back( i + NUM_MESH_VERT );
        }
    }
}

// Pose m_MainVerts (the body in the data pose, mm) by ARAP or FAST on the tet mesh, placed again
// when the body changes.
void HumanGeom::PoseTetRig( const vector < Matrix4d > &bone_mats, const vector < HumanPartialRot > &partials, const vector < double > &vars )
{
    int nf = m_FullSrc.size();

    // A body is the same when its inputs agree to rounding; ValidateParms' percentile round trip
    // moves BMI in its last bit.
    bool same = m_TetRig.IsBuilt() && m_TetGender == m_GenderFlag() && m_TetVars.size() == vars.size();
    for ( int i = 0; i < ( int ) vars.size() && same; i++ )
    {
        same = std::fabs( vars[i] - m_TetVars[i] ) <= 1e-9 * std::max( 1.0, std::fabs( vars[i] ) );
    }
    if ( !same )
    {
        vector < vec3d > skin( nf );
        for ( int i = 0; i < nf; i++ )
        {
            skin[i] = m_MainVerts[ m_FullSrc[i] ];
        }
        m_TetRig.Build( m_GenderFlag(), vars, skin, m_SkelVerts );
        m_TetGender = m_GenderFlag();
        m_TetVars = vars;
    }

    vector < vec3d > posed;
    if ( m_PoseMethod() == vsp::HUMAN_POSE_ARAP )
    {
        m_TetRig.PoseARAP( bone_mats, partials, m_ARAPMaxIter(), m_ARAPTol(), posed );
    }
    else
    {
        m_TetRig.PoseFAST( bone_mats, partials, m_FASTIter(), posed );
    }

    for ( int i = 0; i < nf; i++ )
    {
        m_MainVerts[ m_FullSrc[i] ] = posed[i];
    }
    for ( int i = 0; i < NUM_MESH_VERT; i++ )
    {
        if ( m_VertCopySet.count( i ) )
        {
            m_MainVerts[ i + NUM_MESH_VERT ] = m_MainVerts[i];
        }
    }
}

void HumanGeom::ComputeHeadTrans( const int &iorigin, const int &ihead, const double &ang, const double &ang2, const double &ang3, Matrix4d &T )
{
    const vec3d &porigin = m_SkelVerts[ iorigin ];
    const vec3d &phead = m_SkelVerts[ ihead ];

    vec3d axis = vec3d( 0, 1, 0 );

    vec3d vneck = phead - porigin;
    vneck.normalize();

    T.translatev( porigin );
    T.rotate( ang, axis );
    T.rotate( ang2, vneck );
    T.rotate( ang3, vec3d( 1, 0, 0 ) );
    T.translatev( -porigin );
}

// The shoulder rhythm of the upper extremity model of Holzbaur, Murray and Delp (2005), after
// de Groot and Brand (2001): the clavicle and scapula turn in proportion to the humerus's
// elevation from hanging.  In the model's thorax frame (forward, up, right; m): the
// sternoclavicular joint, the clavicle's axes and rates, the acromioclavicular joint from the
// sternoclavicular one, the scapula's axes and rates, and the shoulder joint from the
// acromioclavicular one.
static const double girdle_150 = 150.0 * M_PI / 180.0;
static const double girdle_sc[3] = { 0.006325, 0.00693, 0.025465 };
static const double girdle_sc_axes[2][3] = { { 0.015299995323, 0.989298697571, -0.145099955643 },
                                             { -0.994472543667, 0.0, -0.10499695182 } };
static const double girdle_sc_rates[2] = { -0.633555 / girdle_150, 0.322013 / M_PI };
static const double girdle_ac[3] = { -0.01433, 0.02007, 0.135535 };
static const double girdle_ac_axes[3][3] = { { 0.157094932444, 0.947268592643, -0.279290879896 },
                                             { -0.754084039566, 0.297594015615, 0.58548703072 },
                                             { 0.637699853329, 0.118599972722, 0.761099824947 } };
static const double girdle_ac_rates[3] = { -0.128282 / girdle_150, 1.03673 / girdle_150, 0.466003 / girdle_150 };
static const double girdle_gh[3] = { -0.00955, -0.034, 0.009 };

// The shoulder joint, in the model's frame, at elevation elv (radians).
static vec3d ShoulderGirdle( double elv )
{
    Matrix4d Rc;
    for ( int i = 0; i < 2; i++ )
    {
        Rc.rotate( -girdle_sc_rates[i] * elv, vec3d( girdle_sc_axes[i][0], girdle_sc_axes[i][1], girdle_sc_axes[i][2] ) );
    }

    Matrix4d Rs;
    for ( int i = 0; i < 3; i++ )
    {
        Rs.rotate( -girdle_ac_rates[i] * elv, vec3d( girdle_ac_axes[i][0], girdle_ac_axes[i][1], girdle_ac_axes[i][2] ) );
    }

    return vec3d( girdle_sc[0], girdle_sc[1], girdle_sc[2] ) +
           Rc.xformnorm( vec3d( girdle_ac[0], girdle_ac[1], girdle_ac[2] ) ) +
           Rs.xformnorm( vec3d( girdle_gh[0], girdle_gh[1], girdle_gh[2] ) );
}

// The shoulder girdle's transform Tclav, and the move Tgh of the shoulder joint, for the arm
// posed by Tbicep.  The model is scaled by the shoulder joint's distance from the centre plane,
// and the girdle moves from the rest arm's elevation to the posed one's.
// The girdle swings about the sternoclavicular joint to point at the moved shoulder joint, and
// stretches along that line by the change in their distance.
void HumanGeom::ComputeShoulderGirdleTrans( const int &ishoulder, const int &ielbow, const Matrix4d &Tbicep, bool mirror, Matrix4d &Tclav, Matrix4d &Tgh )
{
    const vec3d &pshoulder = m_SkelVerts[ ishoulder ];

    // From the rest arm's elevation to the posed one's.
    vec3d u0 = m_SkelVerts[ ielbow ] - pshoulder;
    u0.normalize();
    vec3d u1 = Tbicep.xformnorm( u0 );

    double e0 = acos( std::clamp( -u0.z(), -1.0, 1.0 ) );
    double e1 = acos( std::clamp( -u1.z(), -1.0, 1.0 ) );

    vec3d g0 = ShoulderGirdle( e0 );
    vec3d g1 = ShoulderGirdle( e1 );
    double scale = std::abs( pshoulder.y() ) / std::abs( ShoulderGirdle( 0.0 ).z() );

    // The model's forward, up and right axes in the Human's frame.
    double side = 1.0;
    if ( mirror )
    {
        side = -1.0;
    }
    Matrix4d G;
    G.setBasis( vec3d( -1, 0, 0 ), vec3d( 0, 0, 1 ), vec3d( 0, side, 0 ) );

    vec3d sc = pshoulder + G.xformnorm( ( vec3d( girdle_sc[0], girdle_sc[1], girdle_sc[2] ) - g0 ) * scale );
    vec3d d = G.xformnorm( ( g1 - g0 ) * scale );

    // The smallest rotation from the rest girdle line to the moved one.
    vec3d a = pshoulder - sc;
    vec3d b = pshoulder + d - sc;
    a.normalize();
    b.normalize();
    vec3d axis = cross( a, b );

    Tclav.loadIdentity();
    Tclav.translatev( pshoulder + d );
    if ( axis.mag() > 1e-15 )
    {
        Tclav.rotate( -atan2( axis.mag(), dot( a, b ) ), axis );
    }
    Tclav.translatev( -pshoulder );

    Tgh.loadIdentity();
    Tgh.translatev( d );
}

// The smallest rotation from a limb's reference direction R0 d0 to the vertical.
static Matrix4d ToVertical( const vec3d &d0, const Matrix4d &R0 )
{
    vec3d dr = R0.xformnorm( d0 );
    dr.normalize();
    vec3d down( 0, 0, -1 );
    vec3d wr = cross( down, dr );
    double sn = wr.mag();
    if ( sn > 1e-15 )
    {
        wr = wr * ( atan2( sn, dot( down, dr ) ) / sn );
    }
    return RotVecMat( wr * -1.0 );
}

// A limb's transform about its proximal joint p, by abduction abad, flexion fe and internal
// rotation ie ( radians ), all zero with the limb vertical.  The limb, rest direction d0, is
// twisted by ie about d0, turned by the reference rotation R0, and taken from its reference
// direction to the vertical by the smallest rotation; it is then swung by the rotation vector
// fe Y + abad X.  So fe alone turns it forward and abad alone outward ( for the right side ),
// each in its own plane, and neither has a singularity short of 180.
static void ComputeSwingTwistTrans( const vec3d &p, const vec3d &d0, const Matrix4d &R0, double abad, double fe, double ie,
                                    Matrix4d &T )
{
    vec3d w = vec3d( 0, 1, 0 ) * fe + vec3d( 1, 0, 0 ) * abad;

    vec3d axis = d0;
    axis.normalize();

    T.loadIdentity();
    T.translatev( p );
    T.matMult( RotVecMat( w ) );
    T.matMult( ToVertical( d0, R0 ) );
    T.matMult( R0 );
    T.rotate( ie, axis );
    T.translatev( -p );
}

// As ComputeSwingTwistTrans, but in the order of the ISB hip: flexion fe about Y, then abduction
// abad about the floating axis ( perpendicular to Y and the flexed limb ), then internal rotation
// ie about the limb.  abad is then the limb's angle out of its flexion plane, whatever the
// flexion; the order is singular only at abad +-90.
static void ComputeFlexAbductTwistTrans( const vec3d &p, const vec3d &d0, const Matrix4d &R0, double abad, double fe,
                                         double ie, Matrix4d &T )
{
    Matrix4d Rf = RotVecMat( vec3d( 0, 1, 0 ) * fe );
    vec3d f = Rf.xformnorm( vec3d( 0, 0, -1 ) );
    vec3d floating = cross( f, vec3d( 0, 1, 0 ) );
    floating.normalize();

    vec3d axis = d0;
    axis.normalize();

    T.loadIdentity();
    T.translatev( p );
    T.matMult( RotVecMat( floating * abad ) );
    T.matMult( Rf );
    T.matMult( ToVertical( d0, R0 ) );
    T.matMult( R0 );
    T.rotate( ie, axis );
    T.translatev( -p );
}

// The upper arm's transform; its twist reference is the two-angle shoulder's arm at zero.
void HumanGeom::ComputeShoulderTrans( const int &ishoulder, const int &ielbow, const double &abad, const double &fe,
                                      const double &ie, Matrix4d &T )
{
    Matrix4d Tref;
    ComputeShoulderRefTrans( ishoulder, ielbow, Tref );
    const vec3d &pshoulder = m_SkelVerts[ ishoulder ];
    ComputeSwingTwistTrans( pshoulder, m_SkelVerts[ ielbow ] - pshoulder, RotPart( Tref ), abad, fe, ie, T );
}

// The thigh's transform, flexion first; its twist reference is the two-angle hip's thigh at zero.
// Positive ie turns the thigh inward.
void HumanGeom::ComputeHipTrans( const int &iwaist, const int &ihip, const int &iknee, const double &abad, const double &fe,
                                 const double &ie, Matrix4d &T )
{
    Matrix4d Tref;
    ComputeHipRefTrans( iwaist, ihip, iknee, Tref );
    const vec3d &phip = m_SkelVerts[ ihip ];
    ComputeFlexAbductTwistTrans( phip, m_SkelVerts[ iknee ] - phip, RotPart( Tref ), abad, fe, ie, T );
}

// The twist reference of ComputeShoulderTrans: the two-angle shoulder's arm at zero.
void HumanGeom::ComputeShoulderRefTrans( const int &ishoulder, const int &ielbow, Matrix4d &T )
{
    const vec3d &pshoulder = m_SkelVerts[ ishoulder ];
    const vec3d &pelbow = m_SkelVerts[ ielbow ];

    vec3d vbicep = pelbow - pshoulder;

    vec3d vfwd = vec3d( -1, 0, 0 );

    vec3d out = cross( vbicep, vfwd );
    out.normalize();
    vbicep.normalize();

    vfwd = cross( out, vbicep );
    vfwd.normalize();

    Matrix4d Tstart;
    Tstart.setBasis( vfwd, out, vbicep );
    vec3d angles = Tstart.getAngles();

    T.translatev( pshoulder );
    T.rotateY( -angles.y() );
    T.translatev( -pshoulder );
}

// Flexion ( radians ) about the upper arm's lateral axis, so the forearm turns forward; the rest
// forearm's bend sets zero, and its carrying angle is kept.
void HumanGeom::ComputeElbowTrans( const int &ishoulder, const int &ielbow, const int &ihand, const double &ang, Matrix4d &T )
{
    const vec3d &pshoulder = m_SkelVerts[ ishoulder ];
    const vec3d &pelbow = m_SkelVerts[ ielbow ];
    const vec3d &phand = m_SkelVerts[ ihand ];

    vec3d vbicep = pelbow - pshoulder;
    double angle0 = angle( phand - pelbow, vbicep );

    vec3d axis = cross( vbicep, vec3d( -1, 0, 0 ) );
    axis.normalize();

    T.translatev( pelbow );
    T.matMult( RotVecMat( axis * ( ang - angle0 ) ) );
    T.translatev( -pelbow );
}

void HumanGeom::ComputeForearmTrans( const int &ielbow, const int &iwrist, const int &iwristax, const int &ifinger, const double &ang, const double &ang2, const double &ang3, Matrix4d &T )
{
    const vec3d &pelbow = m_SkelVerts[ ielbow ];
    const vec3d &pwrist = m_SkelVerts[ iwrist ];
    const vec3d &pwristax = m_SkelVerts[ iwristax ];
    const vec3d &pfinger = m_SkelVerts[ ifinger ];

    vec3d vforearm = pwrist - pelbow;
    vec3d vwrist = pwristax - pwrist;
    vforearm.normalize();
    vwrist.normalize();

    // Deviation turns the hand in the plane of the palm, about the axis normal to it, after
    // flexion about the wrist's axis.
    vec3d vdev = cross( vwrist, pfinger - pwrist );
    vdev.normalize();

    T.translatev( pwrist );
    T.rotate( ang, vforearm );
    T.rotate( ang2, vwrist );
    T.rotate( ang3, vdev );
    T.translatev( -pwrist );
}

// The twist reference of ComputeHipTrans: the two-angle hip's thigh at zero.
void HumanGeom::ComputeHipRefTrans( const int &iwaist, const int &ihip, const int &iknee, Matrix4d &T )
{
    const vec3d &pwaist = m_SkelVerts[ iwaist ];
    const vec3d &phip = m_SkelVerts[ ihip ];
    const vec3d &pknee = m_SkelVerts[ iknee ];

    vec3d vthigh = pknee - phip;

    vec3d vfwd = vec3d( -1, 0, 0 );

    vec3d out = cross( vthigh, vfwd );
    out.normalize();
    vthigh.normalize();

    vfwd = cross( out, vthigh );
    vfwd.normalize();

    Matrix4d Tstart;
    Tstart.setBasis( vfwd, out, vthigh );
    vec3d angles = Tstart.getAngles();

    T.translatev( phip );
    T.rotateX( 180.0 - angles.x() );
    T.rotateY( -angles.y() );
    T.translatev( -phip );
}

void HumanGeom::ComputeKneeTrans( const int &ihip, const int &iknee, const int &iankle, const double &ang, Matrix4d &T )
{
    const vec3d &phip = m_SkelVerts[ ihip ];
    const vec3d &pknee = m_SkelVerts[ iknee ];
    const vec3d &pankle = m_SkelVerts[ iankle ];

//    vec3d vthigh = pknee - phip;
//    vec3d vshin = pankle - pknee;

    // double angle0 = angle( vshin, vthigh );

    vec3d axis = vec3d( 0, 1, 0 ); // cross( vshin, vthigh );

    T.translatev( pknee );
    T.rotate( ang , axis );
    T.translatev( -pknee );
}

void HumanGeom::ComputeAnkleTrans( const int &iknee, const int &iankle, const int &itoe, const double &ang, Matrix4d &T )
{
    const vec3d &pknee = m_SkelVerts[ iknee ];
    const vec3d &pankle = m_SkelVerts[ iankle ];
    const vec3d &ptoe = m_SkelVerts[ itoe ];

    vec3d vfoot = ptoe - pankle;
    vec3d vshin = pankle - pknee;

    // double angle0 = angle( vfoot, vshin );

    vec3d axis = cross( vfoot, vshin );

    T.translatev( pankle );
    T.rotate( ang, axis );
    T.translatev( -pankle );
}

void HumanGeom::ComputeBackTrans( const int &iorigin, const int &iback, const int &iwaist, const double &ang, const double &bend, Matrix4d &T )
{
    const vec3d &porigin = m_SkelVerts[ iorigin ];
    const vec3d &pback = m_SkelVerts[ iback ];
    const vec3d &pwaist = m_SkelVerts[ iwaist ];

    vec3d vupper = pback - porigin;
    vec3d vlower = pwaist - pback;

    double angle0 = angle( vlower, vupper );

    vec3d axis = vec3d( 0, 1, 0 ); // cross( vshin, vthigh );

    T.translatev( pback );
    T.rotate( -ang, axis );
    T.rotate( -bend, vec3d( 1, 0, 0 ) );
    T.translatev( -pback );
}

void HumanGeom::ComputeWaistTrans( const int &iorigin, const int &iback, const int &iwaist, const int &ihip, const double &ang,
                                   const double &bend, const double &twist, Matrix4d &T )
{
    const vec3d &porigin = m_SkelVerts[ iorigin ];
    const vec3d &pback = m_SkelVerts[ iback ];
    const vec3d &pwaist = m_SkelVerts[ iwaist ];
    vec3d phip = m_SkelVerts[ ihip ];
    phip.set_y( 0.0 );

    vec3d vupper = pwaist - pback;
    vec3d vlower = phip - pwaist;

    double angle0 = angle( vlower, vupper );

    vec3d axis = vec3d( 0, 1, 0 ); // cross( vshin, vthigh );

    T.translatev( pwaist );
    T.rotate( -ang , axis );
    T.rotate( -bend, vec3d( 1, 0, 0 ) );
    T.translatev( -pwaist );

    // The twist about the spine, from the chest's base to the waist, goes first.
    T.translatev( porigin );
    T.rotate( twist, pwaist - porigin );
    T.translatev( -porigin );
}
