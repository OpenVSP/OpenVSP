//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// XSec.cpp: implementation of the XSec class.
//
//////////////////////////////////////////////////////////////////////

#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdlib>

#include "Airfoil.h"
#include "ParmMgr.h"
#include "StringUtil.h"
#include <float.h>
#include "VKTAirfoil.h"
#include "Cluster.h"
#include "StlHelper.h"
#include "VspUtil.h"
#include "VehicleMgr.h"
#include "Vehicle.h"
#include "APIDefines.h"
#include "Matrix4d.h"
#include "Vec2d.h"
#include "XmlUtil.h"

using std::string;
using namespace vsp;

typedef Eigen::Matrix< double, 1, 2 > twod_point_type;

/* Equations for NACA 4-Digit camber line derived using computer algebra software maxima.
x: (1-cos(theta))/2;
thp: %pi-acos(2*p-1);
dydx1: 2*m*(p-x)/(p^2);
dydx2: 2*m*(p-x)/((1-p)^2);
z1: 2* dydx1*cos(theta);
z2: 2* dydx2*cos(theta);
cliexpr: ratsimp(integrate( z1, theta, 0, thp ) + integrate( z2, theta, thp, %pi ));
cli(m,p):= ''(cliexpr);
fortran(cliexpr);
pcli:[[0.2, 0.923], [0.3, 0.816], [0.4, 0.767], [0.5, 0.754], [0.6, 0.767], [0.7, 0.816]];
wxplot2d([[discrete, pcli], cli(0.06,p)], [p,0.05,0.95], [style, points, lines], [color, red, blue],[point_type, asterisk],[legend, "TOWS", "eq"],[xlabel, "p"],[ylabel, "cli"],[gnuplot_postamble, "set zeroaxis;"]);
*/

double CalcFourDigitCLi( double m, double p )
{
    if ( m <= 0 || p < 0.1 || p > 0.9 )
    {
        return 0.0;
    }

    double p2 = p * p;
    double p3 = p2 * p;
    double p4 = p2 * p2;

    double CLi = -((m-2.0*m*p)*sin(2.0*acos(2.0*p-1.0))+(2.0*m-4.0*m*p)*acos(2.0*p-1.0)+
    sqrt(4.0*p-4.0*p2)*(16.0*m*p2-16.0*m*p+4.0*m)-2.0*M_PI*m*p2+4.0*M_PI*m*p-2.0*M_PI*m)
    /(2.0*p4-4.0*p3+2.0*p2);

    return CLi;
}

double CalcFourDigitCamber( double CLi, double p )
{
    if ( p < 0.1 || p > 0.9 )
    {
        return 0.0;
    }

    double CLi1 = CalcFourDigitCLi( 1.0, p );

    return CLi / CLi1;
}

//==== Default Constructor ====//
Airfoil::Airfoil( ) : XSecCurve( )
{
    m_Name = "Airfoil";

    m_Invert.Init( "Invert", m_GroupName, this, 0.0, 0.0, 1.0 );
    m_Chord.Init( "Chord", m_GroupName, this, 1.0, 0.0, 1.0e12 );
    m_ThickChord.Init( "ThickChord", m_GroupName, this, 0.1, 0.0, 1.0 );
    m_FitDegree.Init( "FitDegree", m_GroupName, this, 7, 1, MAX_CST_DEG );

    m_yscale = 1.0;
}

//==== Update ====//
void Airfoil::Update()
{
    // Airfoils can have invalid drivers if it was recently converted from another XSecCurve type.  A curve that was
    // previously an ellipse (for example) may have had drivers set to Area and HWRatio.  The conversion calls
    // XSec::CopyFrom() to transfer parameters as best it can.  This includes a direct transfer of the drivers,
    // no matter whether they make sense or not.

    m_DriverGroup->SetChoice( 0, WIDTH_XSEC_DRIVER );
    m_DriverGroup->SetChoice( 1, HEIGHT_XSEC_DRIVER );

    XSecCurve::Update();
}

void Airfoil::UpdateCurve( bool updateParms )
{
    m_OrigCurve = m_Curve;

    Matrix4d mat;
    mat.scale( m_Chord() );

    m_Curve.Transform( mat );

    // invert airfoil if needed
    if ( m_Invert() )
    {
        // reflect about xz-plane
        m_Curve.ReflectXZ();

        // reverse parameterization
        m_Curve.Reverse();
    }
}

//==== Get Width ====//
double Airfoil::GetWidth() const
{
    return m_Chord();
}

//==== Get Height ====//
double Airfoil::GetHeight() const
{
    return m_Chord() * m_ThickChord();
}

//==== Set Width and Height ====//
void Airfoil::SetWidthHeight( double w, double h )
{
    m_Chord = w;
    m_ThickChord = 0.0;

    if ( w > DBL_EPSILON )
    {
        m_ThickChord = h / w;
    }
}

//==== Get Curve ====//
VspCurve& Airfoil::GetOrigCurve()
{
    if ( m_LateUpdateFlag )
    {
        Update();
    }

    return m_OrigCurve;
}

void Airfoil::OffsetCurve( double offset_val )
{
    double c = m_Chord();
    double t = m_Chord() * m_ThickChord();

    double offset_c = c - 2.0*offset_val;
    m_Chord = offset_c;
    double offset_t = t - 2.0*offset_val;
    m_ThickChord = offset_t/m_Chord();
}

void Airfoil::ReadV2File( xmlNodePtr &root )
{
    m_Invert = XmlUtil::FindInt( root, "Inverted_Flag", m_Invert() );

    m_ThickChord = XmlUtil::FindDouble( root, "Thickness", m_ThickChord() );

//    slat_flag = XmlUtil::FindInt( node, "Slat_Flag", slat_flag );
//    slat_shear_flag = XmlUtil::FindInt( node, "Slat_Shear_Flag", slat_shear_flag );
//    slat_chord = XmlUtil::FindDouble( node, "Slat_Chord", slat_chord() );
//    slat_angle = XmlUtil::FindDouble( node, "Slat_Angle", slat_angle() );
//
//    flap_flag = XmlUtil::FindInt( node, "Flap_Flag", flap_flag );
//    flap_shear_flag = XmlUtil::FindInt( node, "Flap_Shear_Flag", flap_shear_flag );
//    flap_chord = XmlUtil::FindDouble( node, "Flap_Chord", flap_chord() );
//    flap_angle = XmlUtil::FindDouble( node, "Flap_Angle", flap_angle() );

}

double Airfoil::CalculateThick()
{
    double tloc;
    return m_Curve.CalculateThick( tloc );
}


//==========================================================================//
//==========================================================================//
//==========================================================================//


NACABase::NACABase() : Airfoil( )
{
}

void NACABase::BuildCurve( const naca_airfoil_type & af )
{
    const unsigned int npts = 201; // Must be odd to hit LE point.

    double t0 = -1.0;
    double t = t0;
    double dt = 2.0 / ( npts - 1 );
    int ile = ( npts - 1 ) / 2;

    vector< vec3d > pnts( npts );
    vector< double > arclen( npts );

    twod_point_type tmp = af.f( t );
    vec2d p2d( tmp.x(), tmp.y() );
    pnts[0] = p2d;
    arclen[0] = 0.0;
    for ( int i = 1 ; i < npts ; i++ )
    {
        if ( i == ile )
        {
            t = 0.0; // Ensure LE point precision.
        }
        else if ( i == ( npts - 1 ) )
        {
            t = 1.0;  // Ensure end point precision.
        }
        else
        {
            t = t0 + dt * i; // All other points.
        }

        double tc = sgn( t ) * Cluster( std::abs( t ), 0.01, 0.1 );

        tmp = af.f( tc );
        p2d = vec2d ( tmp.x(), tmp.y() );
        pnts[i] = p2d;

        double ds = dist( pnts[i], pnts[i-1] );
        if ( ds < 1e-8 )
        {
            ds = 1.0/npts;
        }
        arclen[i] = arclen[i-1] + ds;
    }

    double lenlower = arclen[ile];
    double lenupper = arclen[npts-1] - lenlower;

    double lowerscale = 2.0/lenlower;
    int i;
    for ( i = 1; i < ile; i++ )
    {
        arclen[i] = arclen[i] * lowerscale;
    }
    arclen[ile] = 2.0;
    i++;

    double upperscale = 2.0/lenupper;
    for ( ; i < npts - 1; i++ )
    {
        arclen[i] = 2.0 + ( arclen[i] - lenlower) * upperscale;
    }
    arclen[npts-1] = 4.0;

    m_Curve.InterpolatePCHIP( pnts, arclen, false );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
FourSeries::FourSeries( ) : NACABase( )
{
    m_Type = XS_FOUR_SERIES;
    m_Name = "FourSeries";
    m_Camber.Init( "Camber", m_GroupName, this, 0.0, 0.0, 0.09 );
    m_CamberLoc.Init( "CamberLoc", m_GroupName, this, 0.2, 0.1, 0.9 );
    m_SharpTE.Init( "SharpTEFlag", m_GroupName, this, true, 0, 1 );

    // Output only parameter.
    m_IdealCl.Init( "IdealCl", m_GroupName, this, 0.0, 0.0, 1e12 );

    m_CamberInputFlag.Init( "CamberInputFlag", m_GroupName, this, MAX_CAMB, MAX_CAMB, DESIGN_CL );
}

void FourSeries::UpdateDesignLiftCoeff()
{
    if ( m_CamberInputFlag() == MAX_CAMB )
    {
        m_IdealCl.Set( CalcFourDigitCLi( m_Camber(), m_CamberLoc() ) );
    }
    else
    {
        m_Camber.Set( CalcFourDigitCamber( m_IdealCl(), m_CamberLoc() ) );
    }
}

//==== Update ====//
void FourSeries::UpdateCurve( bool updateParms )
{
    UpdateDesignLiftCoeff();

    four_digit_airfoil_type af;
    af.set_sharp_trailing_edge( m_SharpTE() );

    af.set_thickness( m_ThickChord() );
    af.set_camber( m_Camber(), m_CamberLoc() );

    BuildCurve( af );

    Airfoil::UpdateCurve( updateParms );
}

void FourSeries::SetDesignLiftCoeff( double cli )
{
    m_IdealCl.Set( cli );
    m_Camber.Set( CalcFourDigitCamber( cli, m_CamberLoc() ) );
}

double FourSeries::GetDesignLiftCoeff()
{
    UpdateDesignLiftCoeff();
    return m_IdealCl();
}

void FourSeries::GetLiftCamberParmID( vector < string > &ids )
{
    ids.push_back( m_Camber.GetID() );
    ids.push_back( m_IdealCl.GetID() );
}

//===== Load Name And Number of 4 Series =====//
string FourSeries::GetAirfoilName()
{
    int icam     = int( m_Camber() * 100.0f + 0.5f );
    int icam_loc = int( m_CamberLoc() * 10.0f + 0.5f );
    int ithick   = int( m_ThickChord() * 100.0f + 0.5f );

    if ( icam == 0 )
    {
        icam_loc = 0;
    }

    char str[255];
    snprintf( str, sizeof( str ),  "  NACA %d%d%02d", icam, icam_loc, ithick );

    return string( str );
}

void FourSeries::ReadV2File( xmlNodePtr &root )
{
    Airfoil::ReadV2File( root );

    m_Camber = XmlUtil::FindDouble( root, "Camber", m_Camber() );
    m_CamberLoc = XmlUtil::FindDouble( root, "Camber_Loc", m_CamberLoc() );
}

// Interpolate all parameters of like-type XSecCurves -- except width, height, and cli.
void FourSeries::Interp( XSecCurve *start, XSecCurve *end, double frac )
{
    FourSeries *s = dynamic_cast< FourSeries* > ( start );
    FourSeries *e = dynamic_cast< FourSeries* > ( end );

    if ( s && e )
    {
        INTERP_PARM( s, e, frac, m_Camber );
        INTERP_PARM( s, e, frac, m_CamberLoc );
    }
    XSecCurve::Interp( start, end, frac );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
FourDigMod::FourDigMod( ) : NACABase( )
{
    m_Type = XS_FOUR_DIGIT_MOD;
    m_Name = "FourDigitMod";
    m_Camber.Init( "Camber", m_GroupName, this, 0.0, 0.0, 0.09 );
    m_CamberLoc.Init( "CamberLoc", m_GroupName, this, 0.2, 0.1, 0.9 );
    m_ThickLoc.Init( "ThickLoc", m_GroupName, this, 0.3, 0.2, 0.6 );
    m_LERadIndx.Init( "LERadIndx", m_GroupName, this, 6.0, 0.0, 9.0 );
    m_SharpTE.Init( "SharpTEFlag", m_GroupName, this, true, 0, 1 );

    // Output only parameter.
    m_IdealCl.Init( "IdealCl", m_GroupName, this, 0.0, 0.0, 1e12 );
    m_CamberInputFlag.Init( "CamberInputFlag", m_GroupName, this, MAX_CAMB, MAX_CAMB, DESIGN_CL );
}

void FourDigMod::UpdateDesignLiftCoeff()
{
    if ( m_CamberInputFlag() == MAX_CAMB )
    {
        m_IdealCl.Set( CalcFourDigitCLi( m_Camber(), m_CamberLoc() ) );
    }
    else
    {
        m_Camber.Set( CalcFourDigitCamber( m_IdealCl(), m_CamberLoc() ) );
    }
}

//==== Update ====//
void FourDigMod::UpdateCurve( bool updateParms )
{
    UpdateDesignLiftCoeff();

    four_digit_mod_airfoil_type af( m_Camber(), m_CamberLoc(), m_ThickChord(), m_LERadIndx(),  m_ThickLoc(), m_SharpTE() );

    BuildCurve( af );
    Airfoil::UpdateCurve( updateParms );
}

void FourDigMod::SetDesignLiftCoeff( double cli )
{
    m_IdealCl.Set( cli );
    m_Camber.Set( CalcFourDigitCamber( cli, m_CamberLoc() ) );
}

double FourDigMod::GetDesignLiftCoeff()
{
    UpdateDesignLiftCoeff();
    return m_IdealCl();
}

void FourDigMod::GetLiftCamberParmID( vector < string > &ids )
{
    ids.push_back( m_Camber.GetID() );
    ids.push_back( m_IdealCl.GetID() );
}

//===== Load Name And Number of 4 Series =====//
string FourDigMod::GetAirfoilName()
{
    int icam     = int( m_Camber() * 100.0f + 0.5f );
    int icam_loc = int( m_CamberLoc() * 10.0f + 0.5f );
    int ithick   = int( m_ThickChord() * 100.0f + 0.5f );
    int ilerad   = int( m_LERadIndx() + 0.5 );
    int ithick_loc = int( m_ThickLoc() * 10.0f + 0.5f );

    if ( icam == 0 )
    {
        icam_loc = 0;
    }

    char str[255];
    snprintf( str, sizeof( str ),  "  NACA %d%d%02d-%d%d", icam, icam_loc, ithick, ilerad, ithick_loc );

    return string( str );
}

// Interpolate all parameters of like-type XSecCurves -- except width, height, and cli.
void FourDigMod::Interp( XSecCurve *start, XSecCurve *end, double frac )
{
    FourDigMod *s = dynamic_cast< FourDigMod* > ( start );
    FourDigMod *e = dynamic_cast< FourDigMod* > ( end );

    if ( s && e )
    {
        INTERP_PARM( s, e, frac, m_Camber );
        INTERP_PARM( s, e, frac, m_CamberLoc );
        INTERP_PARM( s, e, frac, m_ThickLoc );
        INTERP_PARM( s, e, frac, m_LERadIndx );
    }
    XSecCurve::Interp( start, end, frac );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
FiveDig::FiveDig( ) : NACABase( )
{
    m_Type = XS_FIVE_DIGIT;
    m_Name = "FiveDigit";

    m_IdealCl.Init( "IdealCl", m_GroupName, this, 0.3, 0.0, 1.0 );
    m_CamberLoc.Init( "CamberLoc", m_GroupName, this, 0.15, 0.0, 0.423 );
    m_SharpTE.Init( "SharpTEFlag", m_GroupName, this, true, 0, 1 );
}

//==== Update ====//
void FiveDig::UpdateCurve( bool updateParms )
{
    five_digit_airfoil_type m_AF( m_ThickChord(), m_IdealCl(), m_CamberLoc(), m_SharpTE() );

    BuildCurve( m_AF );
    Airfoil::UpdateCurve( updateParms );
}

void FiveDig::SetDesignLiftCoeff( double cli )
{
    m_IdealCl = cli;
}

double FiveDig::GetDesignLiftCoeff()
{
    return m_IdealCl();
}

void FiveDig::GetLiftCamberParmID( vector < string > &ids )
{
    ids.push_back( m_IdealCl.GetID() );
}

//===== Load Name And Number of 4 Series =====//
string FiveDig::GetAirfoilName()
{
    int icl     = int( m_IdealCl() * ( 2.0f / 3.0f ) * 10.0f + 0.5f );
    int icam_loc = int( m_CamberLoc() * 2.0f * 100.0f + 0.5f );
    int ithick   = int( m_ThickChord() * 100.0f + 0.5f );

    if ( icl == 0 )
    {
        icam_loc = 0;
    }

    char str[255];
    snprintf( str, sizeof( str ),  "  NACA %d%02d%02d", icl, icam_loc, ithick );

    return string( str );
}

// Interpolate all parameters of like-type XSecCurves -- except width, height, and cli.
void FiveDig::Interp( XSecCurve *start, XSecCurve *end, double frac )
{
    FiveDig *s = dynamic_cast< FiveDig* > ( start );
    FiveDig *e = dynamic_cast< FiveDig* > ( end );

    if ( s && e )
    {
        INTERP_PARM( s, e, frac, m_CamberLoc );
    }
    XSecCurve::Interp( start, end, frac );
}
//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
FiveDigMod::FiveDigMod( ) : NACABase( )
{
    m_Type = XS_FIVE_DIGIT_MOD;
    m_Name = "FiveDigitMod";

    m_IdealCl.Init( "IdealCl", m_GroupName, this, 0.3, 0.0, 1.0 );
    m_CamberLoc.Init( "CamberLoc", m_GroupName, this, 0.15, 0.0, 0.423 );
    m_ThickLoc.Init( "ThickLoc", m_GroupName, this, 0.3, 0.2, 0.6 );
    m_LERadIndx.Init( "LERadIndx", m_GroupName, this, 6.0, 0.0, 9.0 );
    m_SharpTE.Init( "SharpTEFlag", m_GroupName, this, true, 0, 1 );
}

//==== Update ====//
void FiveDigMod::UpdateCurve( bool updateParms )
{
    five_digit_mod_airfoil_type m_AF( m_ThickChord(), m_IdealCl(), m_CamberLoc(), m_LERadIndx(), m_ThickLoc(), m_SharpTE() );

    BuildCurve( m_AF );
    Airfoil::UpdateCurve( updateParms );
}

void FiveDigMod::SetDesignLiftCoeff( double cli )
{
    m_IdealCl = cli;
}

double FiveDigMod::GetDesignLiftCoeff()
{
    return m_IdealCl();
}

void FiveDigMod::GetLiftCamberParmID( vector < string > &ids )
{
    ids.push_back( m_IdealCl.GetID() );
}

//===== Load Name And Number of 4 Series =====//
string FiveDigMod::GetAirfoilName()
{
    int icl     = int( m_IdealCl() * ( 2.0f / 3.0f ) * 10.0f + 0.5f );
    int icam_loc = int( m_CamberLoc() * 2.0f * 100.0f + 0.5f );
    int ithick   = int( m_ThickChord() * 100.0f + 0.5f );
    int ilerad   = int( m_LERadIndx() + 0.5 );
    int ithick_loc = int( m_ThickLoc() * 10.0f + 0.5f );

    if ( icl == 0 )
    {
        icam_loc = 0;
    }

    char str[255];
    snprintf( str, sizeof( str ),  "  NACA %d%02d%02d-%d%d", icl, icam_loc, ithick, ilerad, ithick_loc );

    return string( str );
}

// Interpolate all parameters of like-type XSecCurves -- except width, height, and cli.
void FiveDigMod::Interp( XSecCurve *start, XSecCurve *end, double frac )
{
    FiveDigMod *s = dynamic_cast< FiveDigMod* > ( start );
    FiveDigMod *e = dynamic_cast< FiveDigMod* > ( end );

    if ( s && e )
    {
        INTERP_PARM( s, e, frac, m_CamberLoc );
        INTERP_PARM( s, e, frac, m_ThickLoc );
        INTERP_PARM( s, e, frac, m_LERadIndx );
    }
    XSecCurve::Interp( start, end, frac );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
OneSixSeries::OneSixSeries( ) : NACABase( )
{
    m_Type = XS_ONE_SIX_SERIES;
    m_Name = "OneSixSeries";
    m_IdealCl.Init( "IdealCl", m_GroupName, this, 0.2, 0.0, 1.0 );
    m_SharpTE.Init( "SharpTEFlag", m_GroupName, this, true, 0, 1 );
}

//==== Update ====//
void OneSixSeries::UpdateCurve( bool updateParms )
{
    one_six_series_airfoil_type m_AF( m_ThickChord(), m_IdealCl(), m_SharpTE() );

    BuildCurve( m_AF );
    Airfoil::UpdateCurve( updateParms );
}

void OneSixSeries::SetDesignLiftCoeff( double cli )
{
    m_IdealCl = cli;
}

double OneSixSeries::GetDesignLiftCoeff()
{
    return m_IdealCl();
}

void OneSixSeries::GetLiftCamberParmID( vector < string > &ids )
{
    ids.push_back( m_IdealCl.GetID() );
}

//===== Load Name And Number of 4 Series =====//
string OneSixSeries::GetAirfoilName()
{
    int icl     = int( m_IdealCl() * 10.0f + 0.5f );
    int ithick   = int( m_ThickChord() * 100.0f + 0.5f );

    char str[255];
    snprintf( str, sizeof( str ),  "  NACA 16-%d%02d", icl, ithick );

    return string( str );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
SixSeries::SixSeries( ) : Airfoil( )
{
    m_Type = XS_SIX_SERIES;
    m_Name = "SixSeries";

    m_Series.Init( "Series", m_GroupName, this, SIX_SERIES_63, SIX_SERIES_63, NUM_SIX_SERIES - 1 );
    m_IdealCl.Init( "IdealCl", m_GroupName, this, 0.0, 0.0, 2.0 );
    m_A.Init( "A", m_GroupName, this, 1.0, 0.0, 1.0 );
    m_ThickChord.SetUpperLimit( 0.5 );
}

//==== Update ====//
void SixSeries::UpdateCurve( bool updateParms )
{
    //==== Run Six Series Fortran Generation Code ====//
    float cli = ( float )m_IdealCl();
    float toc = ( float )m_ThickChord();
    int sixser = 63;
    if ( m_Series() <= SIX_SERIES_67 )
    {
        sixser = m_Series() + 63;
        m_A.Activate();
    }
    else if ( m_Series() < NUM_SIX_SERIES )
    {
        m_A = 0.8;
        m_A.Deactivate();
        sixser = -( m_Series() + 58 );
    }
    float ta = ( float )m_A();

    //==== Generate Airfoil ====//
    sixseries_( &sixser, &toc, &cli, &ta );

    unsigned int num_pnts_upper = sixpnts_.nmu;
    unsigned int num_pnts_lower = sixpnts_.nml;

    // Force trailing edge point closed and x = 1.0.
    double yte = ( sixpnts_.yyl[ num_pnts_lower - 1 ] + sixpnts_.yyu[ num_pnts_upper - 1 ] ) * 0.5;
    sixpnts_.yyl[ num_pnts_lower - 1 ] = yte;
    sixpnts_.yyu[ num_pnts_upper - 1 ] = yte;

    sixpnts_.xxl[ num_pnts_lower - 1 ] = 1.0;
    sixpnts_.xxu[ num_pnts_upper - 1 ] = 1.0;

    //==== Load Points ====//
    vector< vec3d > pnts;
    pnts.resize( num_pnts_lower + num_pnts_upper - 1 );
    int k = 0;
    for ( int i = num_pnts_lower - 1 ; i >= 0 ; i-- )
    {
        pnts[k] = vec3d( sixpnts_.xxl[i], sixpnts_.yyl[i], 0.0 );
        k++;
    }
    for ( int i = 1 ; i < num_pnts_upper; i++ )
    {
        pnts[k] = vec3d( sixpnts_.xxu[i], sixpnts_.yyu[i], 0.0 );
        k++;
    }

    vector< double > arclen;
    unsigned int npts = pnts.size();
    arclen.resize( npts );
    arclen[0] = 0.0;

    for ( int i = 1 ; i < npts ; i++ )
    {
        double ds = dist( pnts[i], pnts[i-1] );
        if ( ds < 1e-8 )
        {
            ds = 1.0/npts;
        }
        arclen[i] = arclen[i-1] + ds;
    }

    int ile = num_pnts_lower - 1;
    double lenlower = arclen[ile];
    double lenupper = arclen[npts-1] - lenlower;

    double lowerscale = 2.0/lenlower;
    int i;
    for ( i = 0; i < ile; i++ )
    {
        arclen[i] = arclen[i] * lowerscale;
    }

    double upperscale = 2.0/lenupper;
    for ( ; i < npts; i++ )
    {
        arclen[i] = 2.0 + ( arclen[i] - lenlower) * upperscale;
    }

    m_Curve.InterpolatePCHIP( pnts, arclen, false );

    Airfoil::UpdateCurve( updateParms );
}

void SixSeries::SetDesignLiftCoeff( double cli )
{
    m_IdealCl = cli;
}

double SixSeries::GetDesignLiftCoeff()
{
    return m_IdealCl();
}

void SixSeries::GetLiftCamberParmID( vector < string > &ids )
{
    ids.push_back( m_IdealCl.GetID() );
}

//===== Load Name And Number of 4 Series =====//
string SixSeries::GetAirfoilName()
{
    // int() truncates, +0.5 makes it round.
    int ithick   = int( m_ThickChord() * 100.0 + 0.5f );
    int icl = int( m_IdealCl() * 10.0 + 0.5f );
    float fa = int( m_A() * 10.0 + 0.5f ) / 10.0;

    int sixser = 63;
    if ( m_Series() <= SIX_SERIES_67 )
    {
        sixser = m_Series() + 63;
    }
    else if ( m_Series() < NUM_SIX_SERIES )
    {
        sixser = -( m_Series() + 58 );
    }

    char str[255];
    if ( sixser > 0 )
    {
        snprintf( str, sizeof( str ),  "  NACA %d-%d%02d  a=%.1f",  sixser, icl, ithick, fa );
    }
    else
    {
        snprintf( str, sizeof( str ),  "  NACA %dA%d%02d  a=%.1f mod",  -sixser, icl, ithick, fa );
    }
    return string( str );
}

void SixSeries::ReadV2File( xmlNodePtr &root )
{
    Airfoil::ReadV2File( root );

    int sixser = XmlUtil::FindInt( root, "Six_Series", 63 );

    if ( sixser > 0 )
    {
        m_Series = sixser - 63;
    }
    else
    {
        m_Series = 58 - sixser;
    }

    m_IdealCl = XmlUtil::FindDouble( root, "Ideal_Cl", m_IdealCl() );
    m_A = XmlUtil::FindDouble( root, "A", m_A() );
}

// Interpolate all parameters of like-type XSecCurves -- except width, height, and cli.
void SixSeries::Interp( XSecCurve *start, XSecCurve *end, double frac )
{
    SixSeries *s = dynamic_cast< SixSeries* > ( start );
    SixSeries *e = dynamic_cast< SixSeries* > ( end );

    if ( s && e )
    {
        INTERP_PARM( s, e, frac, m_A );
    }
    XSecCurve::Interp( start, end, frac );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
Biconvex::Biconvex( ) : Airfoil( )
{
    m_Type = XS_BICONVEX;
    m_Name = "BiConvex";

    m_ThickFracUp.Init( "ThickFracUp", m_GroupName, this, 0.5, 0.0, 1.0 );
    m_ThickFracUp.SetDescript( "Fraction of the thickness above the chord line." );

    m_ThickLoc.Init( "ThickLoc", m_GroupName, this, 0.5, 0.0, 1.0 );
    m_ThickLoc.SetDescript( "X/C location of the upper surface's maximum thickness." );

    m_ThickLocLow.Init( "ThickLocLow", m_GroupName, this, 0.5, 0.0, 1.0 );
    m_ThickLocLow.SetDescript( "X/C location of the lower surface's maximum thickness." );

    m_UseCircleArc.Init( "UseCircleArc", m_GroupName, this, false, 0, 1 );
    m_UseCircleArc.SetDescript( "Flag to build each side from circular arcs rather than parabolas." );

    m_LERadius.Init( "LERadius", m_GroupName, this, 0.0, 0.0, 0.5 );
    m_LERadius.SetDescript( "Leading edge radius divided by chord." );

    m_LERadiusType.Init( "LERadiusType", m_GroupName, this, vsp::LE_RADIUS_KEEP_CREST, vsp::LE_RADIUS_KEEP_CREST,
                         vsp::NUM_LE_RADIUS_TYPE - 1 );
    m_LERadiusType.SetDescript( "What the section keeps when its leading edge is rounded." );
}

void Airfoil::Arc( vector< vec3d > & cp, vector< double > & dt, const vec3d & c, double r, double th0, double sweep )
{
    // At most a quarter circle a segment, each the cubic whose inner control points are k r along the end tangents,
    // k as Code-Eli takes it for a circle.
    int nseg = ( int )ceil( std::abs( sweep ) / ( 0.5 * M_PI ) - 1.0e-9 );
    nseg = std::max( nseg, 1 );
    double dth = sweep / nseg;
    double k = eli::constants::math< double >::cubic_bezier_circle_const() * tan( std::abs( dth ) / 4.0 ) * r;
    double sgn = 1.0;
    if ( dth < 0.0 )
    {
        sgn = -1.0;
    }
    for ( int i = 0; i < nseg; i++ )
    {
        double t0 = th0 + i * dth;
        double t1 = t0 + dth;
        vec3d p0 = c + vec3d( r * cos( t0 ), r * sin( t0 ), 0.0 );
        vec3d p3 = c + vec3d( r * cos( t1 ), r * sin( t1 ), 0.0 );
        vec3d d0( -sin( t0 ) * sgn, cos( t0 ) * sgn, 0.0 );
        vec3d d1( -sin( t1 ) * sgn, cos( t1 ) * sgn, 0.0 );
        if ( cp.empty() )
        {
            cp.push_back( p0 );
        }
        cp.push_back( p0 + d0 * k );
        cp.push_back( p3 - d1 * k );
        cp.push_back( p3 );
        dt.push_back( r * std::abs( dth ) );
    }
}

// The sweep from th0 to th1 the way sgn turns, positive counterclockwise, between zero and a full turn.
static double ArcSweep( double th0, double th1, double sgn )
{
    double sweep = th1 - th0;
    while ( sweep * sgn < 0.0 )
    {
        sweep += sgn * 2.0 * M_PI;
    }
    while ( sweep * sgn > 2.0 * M_PI )
    {
        sweep -= sgn * 2.0 * M_PI;
    }
    return sweep;
}

bool Airfoil::NoseSweep( double r, const vec3d & t, bool upper, double & sweep )
{
    double sgn = 1.0;
    if ( upper )
    {
        sgn = -1.0;
    }
    sweep = ArcSweep( M_PI, atan2( t.y(), t.x() - r ), sgn );
    return std::abs( sweep ) > 1.0e-9 && std::abs( sweep ) < 0.5 * M_PI;
}

bool Airfoil::NoseArc( vector< vec3d > & cp, vector< double > & dt, double r, const vec3d & t, bool upper )
{
    double sweep = 0.0;
    if ( !NoseSweep( r, t, upper, sweep ) )
    {
        return false;
    }
    Arc( cp, dt, vec3d( r, 0.0, 0.0 ), r, M_PI, sweep );
    return true;
}

// Scales the segments' lengths to shares of a side's parameter length 2.
static void SideShares( vector< double > & dt )
{
    double total = 0.0;
    for ( int i = 0; i < ( int )dt.size(); i++ )
    {
        total += dt[i];
    }
    for ( int i = 0; i < ( int )dt.size(); i++ )
    {
        dt[i] = 2.0 * dt[i] / total;
    }
}

// Appends the quadratic Bezier a, b, c to cp as a cubic, and its length, from a polyline of it, to dt.
static void AppendQuad( vector< vec3d > & cp, vector< double > & dt, const vec3d & a, const vec3d & b, const vec3d & c )
{
    double len = 0.0;
    vec3d prev = a;
    for ( int j = 1; j <= 32; j++ )
    {
        double t = j / 32.0;
        vec3d p = a * ( ( 1.0 - t ) * ( 1.0 - t ) ) + b * ( 2.0 * t * ( 1.0 - t ) ) + c * ( t * t );
        len += dist( p, prev );
        prev = p;
    }
    if ( cp.empty() )
    {
        cp.push_back( a );
    }
    cp.push_back( a + ( b - a ) * ( 2.0 / 3.0 ) );
    cp.push_back( c + ( b - c ) * ( 2.0 / 3.0 ) );
    cp.push_back( c );
    dt.push_back( len );
}

void Biconvex::CircleSide( vector< vec3d > & cp, vector< double > & dt, double h, double xm )
{
    cp.clear();
    dt.clear();

    // A side with no height is the chord line.
    if ( std::abs( h ) < 1.0e-12 )
    {
        cp.push_back( vec3d( 0.0, 0.0, 0.0 ) );
        cp.push_back( vec3d( 1.0 / 3.0, 0.0, 0.0 ) );
        cp.push_back( vec3d( 2.0 / 3.0, 0.0, 0.0 ) );
        cp.push_back( vec3d( 1.0, 0.0, 0.0 ) );
        dt.push_back( 2.0 );
        return;
    }

    // Each arc is level at the peak, on a circle centered below it for a side above the chord line, above it for
    // one below, of radius ( d^2 + h^2 ) / 2h for a run d along the chord.  It turns clockwise above, counterclockwise
    // below.
    double sgn = -1.0;
    double thpeak = 0.5 * M_PI;
    if ( h < 0.0 )
    {
        sgn = 1.0;
        thpeak = -0.5 * M_PI;
    }

    double rf = ( xm * xm + h * h ) / ( 2.0 * std::abs( h ) );
    vec3d cf( xm, h + sgn * rf, 0.0 );
    double th0 = atan2( -cf.y(), -cf.x() );
    Arc( cp, dt, cf, rf, th0, ArcSweep( th0, thpeak, sgn ) );

    double d = 1.0 - xm;
    double rb = ( d * d + h * h ) / ( 2.0 * std::abs( h ) );
    vec3d cb( xm, h + sgn * rb, 0.0 );
    double th1 = atan2( -cb.y(), 1.0 - cb.x() );
    Arc( cp, dt, cb, rb, thpeak, ArcSweep( thpeak, th1, sgn ) );

    double total = 0.0;
    for ( int i = 0; i < ( int )dt.size(); i++ )
    {
        total += dt[i];
    }
    for ( int i = 0; i < ( int )dt.size(); i++ )
    {
        dt[i] = 2.0 * dt[i] / total;
    }
}

void Biconvex::ParabolaSide( vector< vec3d > & cp, vector< double > & dt, double h, double xm )
{
    // Quadratic Bezier segments: each parabola's control point is where its end tangents meet.
    vector< vec3d > q;
    if ( xm > 0.0 )
    {
        q.push_back( vec3d( 0.0, 0.0, 0.0 ) );
        q.push_back( vec3d( 0.5 * xm, h, 0.0 ) );
        q.push_back( vec3d( xm, h, 0.0 ) );
    }
    else
    {
        q.push_back( vec3d( 0.0, 0.0, 0.0 ) );
        q.push_back( vec3d( 0.0, 0.5 * h, 0.0 ) );
        q.push_back( vec3d( 0.0, h, 0.0 ) );
    }
    if ( xm < 1.0 )
    {
        q.push_back( vec3d( xm, h, 0.0 ) );
        q.push_back( vec3d( 0.5 * ( 1.0 + xm ), h, 0.0 ) );
        q.push_back( vec3d( 1.0, 0.0, 0.0 ) );
    }
    else
    {
        q.push_back( vec3d( 1.0, h, 0.0 ) );
        q.push_back( vec3d( 1.0, 0.5 * h, 0.0 ) );
        q.push_back( vec3d( 1.0, 0.0, 0.0 ) );
    }

    cp.clear();
    dt.clear();
    double total = 0.0;
    for ( int i = 0; i < ( int )q.size(); i += 3 )
    {
        const vec3d & a = q[i];
        const vec3d & b = q[i + 1];
        const vec3d & c = q[i + 2];

        // The arc length, from a polyline of the segment.
        double len = 0.0;
        vec3d prev = a;
        for ( int j = 1; j <= 32; j++ )
        {
            double t = j / 32.0;
            vec3d p = a * ( ( 1.0 - t ) * ( 1.0 - t ) ) + b * ( 2.0 * t * ( 1.0 - t ) ) + c * ( t * t );
            len += dist( p, prev );
            prev = p;
        }

        // A segment of no length, the line at an edge of a flat side, is left out.
        if ( len < 1.0e-12 )
        {
            continue;
        }
        if ( cp.empty() )
        {
            cp.push_back( a );
        }
        cp.push_back( a + ( b - a ) * ( 2.0 / 3.0 ) );
        cp.push_back( c + ( b - c ) * ( 2.0 / 3.0 ) );
        cp.push_back( c );
        dt.push_back( len );
        total += len;
    }

    for ( int i = 0; i < ( int )dt.size(); i++ )
    {
        dt[i] = 2.0 * dt[i] / total;
    }
}

void Biconvex::Side( vector< vec3d > & cp, vector< double > & dt, double h, double xm ) const
{
    if ( m_UseCircleArc() )
    {
        CircleSide( cp, dt, h, xm );
    }
    else
    {
        ParabolaSide( cp, dt, h, xm );
    }
}

bool Biconvex::CircleRoundSide( vector< vec3d > & cp, vector< double > & dt, double h, double xm, double r, int type )
{
    cp.clear();
    dt.clear();

    double ah = std::abs( h );
    if ( ah <= r )
    {
        return false;
    }

    // As in CircleSide: centers below the peak above the chord line, turning clockwise; the reverse below.
    double sgn = -1.0;
    double thpeak = 0.5 * M_PI;
    bool upper = true;
    if ( h < 0.0 )
    {
        sgn = 1.0;
        thpeak = -0.5 * M_PI;
        upper = false;
    }

    // The forward arc, level at the peak ( xp, h ), touches the nose circle about n, which lies inside it, so its
    // center is R - r from n.  Keeping the crest, xp stays and R grows; keeping the angle, R stays and the arc slides
    // forward.
    vec3d n( r, 0.0, 0.0 );
    double xp = xm;
    double rf = 0.0;
    if ( type == vsp::LE_RADIUS_KEEP_ANGLE )
    {
        rf = ( xm * xm + h * h ) / ( 2.0 * ah );
        double q = ( rf - r ) * ( rf - r ) - ( ah - rf ) * ( ah - rf );
        if ( q < 0.0 )
        {
            return false;
        }
        xp = r + sqrt( q );
    }
    else
    {
        rf = ( ( xm - r ) * ( xm - r ) + h * h - r * r ) / ( 2.0 * ( ah - r ) );
    }
    if ( rf <= r || xp >= 1.0 )
    {
        return false;
    }

    vec3d cf( xp, h + sgn * rf, 0.0 );
    vec3d d = n - cf;
    if ( d.mag() < 1.0e-12 )
    {
        return false;
    }
    vec3d t = cf + d * ( rf / d.mag() );
    if ( t.x() >= xp )
    {
        return false;
    }

    if ( !NoseArc( cp, dt, r, t, upper ) )
    {
        return false;
    }

    double th0 = atan2( t.y() - cf.y(), t.x() - cf.x() );
    Arc( cp, dt, cf, rf, th0, ArcSweep( th0, thpeak, sgn ) );

    double run = 1.0 - xp;
    double rb = ( run * run + h * h ) / ( 2.0 * ah );
    vec3d cb( xp, h + sgn * rb, 0.0 );
    double th1 = atan2( -cb.y(), 1.0 - cb.x() );
    Arc( cp, dt, cb, rb, thpeak, ArcSweep( thpeak, th1, sgn ) );

    SideShares( dt );
    return true;
}

// For a parabola level at its peak h high, reaching the chord line a run L ahead of it: where the curve r inside it,
// toward the chord line, crosses the chord line.  v is how far ahead of the peak the parabola's point is, and dx how
// far the crossing is behind the peak's chord fraction ( negative when it is ahead ).  False if it does not cross.
static bool ParabolaInside( double h, double L, double r, double & v, double & dx )
{
    double ah = std::abs( h );
    double lo = 0.0;
    double hi = L;
    for ( int i = 0; i < 60; i++ )
    {
        double mid = 0.5 * ( lo + hi );
        double w = 2.0 * ah * mid / ( L * L );
        double g = ah * ( 1.0 - mid * mid / ( L * L ) ) - r / sqrt( 1.0 + w * w );
        if ( g > 0.0 )
        {
            lo = mid;
        }
        else
        {
            hi = mid;
        }
    }
    v = 0.5 * ( lo + hi );
    if ( v <= 0.0 || v >= L )
    {
        return false;
    }
    double w = 2.0 * ah * v / ( L * L );
    dx = -v + r * w / sqrt( 1.0 + w * w );
    return true;
}

bool Biconvex::ParabolaRoundSide( vector< vec3d > & cp, vector< double > & dt, double h, double xm, double r,
                                  int type )
{
    cp.clear();
    dt.clear();

    if ( std::abs( h ) <= r || xm <= 0.0 )
    {
        return false;
    }

    // The forward parabola touches the nose circle where the curve r inside it crosses the chord line at the
    // circle's center, x = r.  Keeping the crest, its run L grows until that is so; keeping the angle, it keeps the
    // run xm and slides forward.
    double v = 0.0;
    double dx = 0.0;
    double xp = xm;
    double L = xm;
    if ( type == vsp::LE_RADIUS_KEEP_ANGLE )
    {
        if ( !ParabolaInside( h, L, r, v, dx ) )
        {
            return false;
        }
        xp = r - dx;
    }
    else
    {
        if ( !ParabolaInside( h, L, r, v, dx ) || xm + dx < r )
        {
            return false;
        }
        double lo = xm;
        double hi = 2.0 * xm;
        int ngrow = 0;
        while ( ParabolaInside( h, hi, r, v, dx ) && xm + dx > r && ngrow < 40 )
        {
            lo = hi;
            hi *= 2.0;
            ngrow++;
        }
        for ( int i = 0; i < 60; i++ )
        {
            double mid = 0.5 * ( lo + hi );
            if ( ParabolaInside( h, mid, r, v, dx ) && xm + dx > r )
            {
                lo = mid;
            }
            else
            {
                hi = mid;
            }
        }
        L = 0.5 * ( lo + hi );
        if ( !ParabolaInside( h, L, r, v, dx ) )
        {
            return false;
        }
    }
    if ( xp >= 1.0 )
    {
        return false;
    }

    vec3d t( xp - v, h * ( 1.0 - v * v / ( L * L ) ), 0.0 );
    if ( !NoseArc( cp, dt, r, t, h > 0.0 ) )
    {
        return false;
    }

    // A piece of a parabola is a parabola: its control point is halfway along in x, level with the peak.
    AppendQuad( cp, dt, t, vec3d( 0.5 * ( t.x() + xp ), h, 0.0 ), vec3d( xp, h, 0.0 ) );
    AppendQuad( cp, dt, vec3d( xp, h, 0.0 ), vec3d( 0.5 * ( 1.0 + xp ), h, 0.0 ), vec3d( 1.0, 0.0, 0.0 ) );

    SideShares( dt );
    return true;
}

bool Biconvex::RoundSide( vector< vec3d > & cp, vector< double > & dt, double h, double xm, double r, int type ) const
{
    if ( m_UseCircleArc() )
    {
        return CircleRoundSide( cp, dt, h, xm, r, type );
    }
    return ParabolaRoundSide( cp, dt, h, xm, r, type );
}

double Biconvex::MaxLERadius() const
{
    double hup = m_ThickFracUp() * m_ThickChord();
    double hlow = ( m_ThickFracUp() - 1.0 ) * m_ThickChord();
    int type = m_LERadiusType();
    vector< vec3d > cp;
    vector< double > dt;

    // No side can be rounded to more than its height, and usually it can be rounded to just short of it.
    double lo = 0.0;
    double hi = std::min( std::abs( hup ), std::abs( hlow ) );
    double nearly = hi * ( 1.0 - 1.0e-9 );
    if ( RoundSide( cp, dt, hup, m_ThickLoc(), nearly, type ) &&
         RoundSide( cp, dt, hlow, m_ThickLocLow(), nearly, type ) )
    {
        return nearly;
    }
    for ( int i = 0; i < 50; i++ )
    {
        double mid = 0.5 * ( lo + hi );
        if ( RoundSide( cp, dt, hup, m_ThickLoc(), mid, type ) &&
             RoundSide( cp, dt, hlow, m_ThickLocLow(), mid, type ) )
        {
            lo = mid;
        }
        else
        {
            hi = mid;
        }
    }
    return lo;
}

//==== Update ====//
void Biconvex::UpdateCurve( bool updateParms )
{
    vector< vec3d > ucp;
    vector< double > udt;
    vector< vec3d > lcp;
    vector< double > ldt;
    double hup = m_ThickFracUp() * m_ThickChord();
    double hlow = ( m_ThickFracUp() - 1.0 ) * m_ThickChord();

    m_LERadius.SetUpperLimit( MaxLERadius() );
    double r = m_LERadius();
    int type = m_LERadiusType();
    if ( r <= 0.0 || !RoundSide( ucp, udt, hup, m_ThickLoc(), r, type ) ||
         !RoundSide( lcp, ldt, hlow, m_ThickLocLow(), r, type ) )
    {
        Side( ucp, udt, hup, m_ThickLoc() );
        Side( lcp, ldt, hlow, m_ThickLocLow() );
    }

    // The lower side from the trailing edge to the leading edge, then the upper side back.
    std::reverse( lcp.begin(), lcp.end() );
    std::reverse( ldt.begin(), ldt.end() );
    vector< vec3d > cp = lcp;
    cp.insert( cp.end(), ucp.begin() + 1, ucp.end() );
    vector< double > dt = ldt;
    dt.insert( dt.end(), udt.begin(), udt.end() );

    // A parameter for every control point; only those at the segments' ends are used.
    vector< double > param( cp.size(), 0.0 );
    for ( int i = 0; i < ( int )dt.size(); i++ )
    {
        for ( int j = 1; j <= 3; j++ )
        {
            param[3 * i + j] = param[3 * i] + dt[i] * j / 3.0;
        }
    }
    m_Curve.SetCubicControlPoints( cp, param );

    Airfoil::UpdateCurve( updateParms );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

// Interpolate all parameters of like-type XSecCurves -- except width, height, and cli.
void Biconvex::Interp( XSecCurve *start, XSecCurve *end, double frac )
{
    Biconvex *s = dynamic_cast< Biconvex* > ( start );
    Biconvex *e = dynamic_cast< Biconvex* > ( end );

    if ( s && e )
    {
        INTERP_PARM( s, e, frac, m_ThickFracUp );
        INTERP_PARM( s, e, frac, m_ThickLoc );
        INTERP_PARM( s, e, frac, m_ThickLocLow );
        INTERP_PARM( s, e, frac, m_LERadius );
        m_UseCircleArc = s->m_UseCircleArc();
    }
    XSecCurve::Interp( start, end, frac );
}

//==== Constructor ====//
Wedge::Wedge( ) : Airfoil( )
{
    m_Type = XS_WEDGE;
    m_Name = "Wedge";

    m_ThickLoc.Init( "ThickLoc", m_GroupName, this, 0.5, 0.0, 1.0 );
    m_ThickLoc.SetDescript( "X/C location of first max thickness location on top surface." );

    m_ThickLocLow.Init( "ThickLocLow", m_GroupName, this, 0.5, 0.0, 1.0 );
    m_ThickLocLow.SetDescript( "X/C location of first max thickness location on lower surface." );

    m_FlatUp.Init( "FlatUp", m_GroupName, this, 0.0, 0.0, 1.0 );
    m_FlatUp.SetDescript( "X/C extent of flat on upper surface." );
    m_FlatLow.Init( "FlatLow", m_GroupName, this, 0.0, 0.0, 1.0 );
    m_FlatUp.SetDescript( "X/C extent of flat on lower surface." );

    m_ZCamber.Init( "ZCamber", m_GroupName, this, 0.0, 0.0, 1.0 );
    m_ZCamber.SetDescript( "Z/C height of camber curve." );

    m_UForeUp.Init( "UForeUp", m_GroupName, this, 0.75, 0.5, 1.0 );
    m_UForeUp.SetDescript( "U location of forward upper surface corner." );
    m_UForeLow.Init( "UForeLow", m_GroupName, this, 0.25, 0.0, 0.5 );
    m_UForeLow.SetDescript( "U location of forward lower surface corner." );

    m_DuUp.Init( "DuUp", m_GroupName, this, 0.1, 0.001, 0.5 );
    m_DuUp.SetDescript( "U extent of upper surface flat." );
    m_DuLow.Init( "DuLow", m_GroupName, this, 0.1, 0.001, 0.5 );
    m_DuLow.SetDescript( "U extent of lower surface flat." );

    m_SymmThick.Init( "SymmThick", m_GroupName, this, true, 0, 1 );
    m_SymmThick.SetDescript( "Flag to set symmetrical thickness distribution parameters." );

    m_LERadius.Init( "LERadius", m_GroupName, this, 0.0, 0.0, 0.5 );
    m_LERadius.SetDescript( "Leading edge radius divided by chord." );

    m_LERadiusType.Init( "LERadiusType", m_GroupName, this, vsp::LE_RADIUS_KEEP_CREST, vsp::LE_RADIUS_KEEP_CREST,
                         vsp::NUM_LE_RADIUS_TYPE - 1 );
    m_LERadiusType.SetDescript( "What the section keeps when its leading edge is rounded." );
}

bool Wedge::NoseLine( double r, int type, const vec3d & crest, bool upper, vec3d & t, vec3d & newcrest )
{
    vec3d n( r, 0.0, 0.0 );
    if ( type == vsp::LE_RADIUS_KEEP_ANGLE )
    {
        // The side keeps the direction from the leading edge to the crest, moved out to touch the circle; the crest
        // is where it reaches the crest's height.
        double len = crest.mag();
        if ( len < 1.0e-12 )
        {
            return false;
        }
        vec3d dir = crest / len;
        if ( std::abs( dir.y() ) < 1.0e-12 )
        {
            return false;
        }
        vec3d out( dir.y(), -dir.x(), 0.0 );
        if ( upper )
        {
            out = vec3d( -dir.y(), dir.x(), 0.0 );
        }
        t = n + out * r;
        double along = ( crest.y() - t.y() ) / dir.y();
        if ( along <= 0.0 )
        {
            return false;
        }
        newcrest = t + dir * along;
    }
    else
    {
        // The side runs from the crest to the circle, touching it.
        vec3d d = crest - n;
        double len = d.mag();
        if ( len <= r * ( 1.0 + 1.0e-12 ) )
        {
            return false;
        }
        double th = atan2( d.y(), d.x() );
        double turn = acos( r / len );
        if ( upper )
        {
            th += turn;
        }
        else
        {
            th -= turn;
        }
        t = n + vec3d( r * cos( th ), r * sin( th ), 0.0 );
        newcrest = crest;
    }

    double sweep = 0.0;
    return t.x() < newcrest.x() && newcrest.x() < 1.0 && NoseSweep( r, t, upper, sweep );
}

double Wedge::MaxLERadius( const vec3d & crestup, const vec3d & crestlow ) const
{
    int type = m_LERadiusType();
    vec3d t;
    vec3d c;

    // No nose is wider than the chord.
    double lo = 0.0;
    double hi = 0.5;
    if ( NoseLine( hi, type, crestup, true, t, c ) && NoseLine( hi, type, crestlow, false, t, c ) )
    {
        return hi;
    }
    for ( int i = 0; i < 50; i++ )
    {
        double mid = 0.5 * ( lo + hi );
        if ( NoseLine( mid, type, crestup, true, t, c ) && NoseLine( mid, type, crestlow, false, t, c ) )
        {
            lo = mid;
        }
        else
        {
            hi = mid;
        }
    }
    return lo;
}

// Appends to cp a line from its last point to p as a cubic, and to uend its parameter there.
static void AppendLine( vector< vec3d > & cp, vector< double > & uend, const vec3d & p, double u )
{
    vec3d a = cp.back();
    cp.push_back( a + ( p - a ) / 3.0 );
    cp.push_back( a + ( p - a ) * ( 2.0 / 3.0 ) );
    cp.push_back( p );
    uend.push_back( u );
}

// Appends to cp the cubic segments of acp, which start at cp's last point, and to uend their parameters, from u0 to u1
// in shares of their lengths adt.
static void AppendSegments( vector< vec3d > & cp, vector< double > & uend, const vector< vec3d > & acp,
                            const vector< double > & adt, double u0, double u1 )
{
    double total = 0.0;
    for ( int i = 0; i < ( int )adt.size(); i++ )
    {
        total += adt[i];
    }
    double sofar = 0.0;
    for ( int i = 0; i < ( int )adt.size(); i++ )
    {
        cp.push_back( acp[3 * i + 1] );
        cp.push_back( acp[3 * i + 2] );
        cp.push_back( acp[3 * i + 3] );
        sofar += adt[i];
        uend.push_back( u0 + ( u1 - u0 ) * sofar / total );
    }
}

void Wedge::RoundedCurve( double r, const vec3d & clow, const vec3d & tlow, const vec3d & cup, const vec3d & tup,
                          bool flatlow, bool flatup )
{
    // The nose from the leading edge to each side, the lower one turned to run toward the leading edge.
    vector< vec3d > lowarc;
    vector< double > lowdt;
    NoseArc( lowarc, lowdt, r, tlow, false );
    std::reverse( lowarc.begin(), lowarc.end() );
    std::reverse( lowdt.begin(), lowdt.end() );
    vector< vec3d > uparc;
    vector< double > updt;
    NoseArc( uparc, updt, r, tup, true );

    double lowlen = 0.0;
    for ( int i = 0; i < ( int )lowdt.size(); i++ )
    {
        lowlen += lowdt[i];
    }
    double uplen = 0.0;
    for ( int i = 0; i < ( int )updt.size(); i++ )
    {
        uplen += updt[i];
    }

    // The corners keep their U; each side's run from its crest to the leading edge is shared by line and arc length.
    double ucl = m_UForeLow() * 4.0;
    double ucu = m_UForeUp() * 4.0;
    double linelow = dist( clow, tlow );
    double lineup = dist( cup, tup );
    double utlow = ucl + ( 2.0 - ucl ) * linelow / ( linelow + lowlen );
    double utup = 2.0 + ( ucu - 2.0 ) * uplen / ( uplen + lineup );

    vector< vec3d > cp;
    vector< double > uend;
    cp.push_back( vec3d( 1, 0, 0 ) );
    if ( flatlow )
    {
        AppendLine( cp, uend, vec3d( clow.x() + m_FlatLow(), clow.y(), 0 ), ( m_UForeLow() - m_DuLow() ) * 4.0 );
    }
    AppendLine( cp, uend, clow, ucl );
    AppendLine( cp, uend, tlow, utlow );
    AppendSegments( cp, uend, lowarc, lowdt, utlow, 2.0 );
    AppendSegments( cp, uend, uparc, updt, 2.0, utup );
    AppendLine( cp, uend, cup, ucu );
    if ( flatup )
    {
        AppendLine( cp, uend, vec3d( cup.x() + m_FlatUp(), cup.y(), 0 ), ( m_UForeUp() + m_DuUp() ) * 4.0 );
    }
    AppendLine( cp, uend, vec3d( 1, 0, 0 ), 4.0 );

    // A parameter for every control point; only those at the segments' ends are used.
    vector< double > param( cp.size(), 0.0 );
    double u0 = 0.0;
    for ( int i = 0; i < ( int )uend.size(); i++ )
    {
        for ( int j = 1; j <= 3; j++ )
        {
            param[3 * i + j] = u0 + ( uend[i] - u0 ) * j / 3.0;
        }
        u0 = uend[i];
    }
    m_Curve.SetCubicControlPoints( cp, param );
}

//==== Update ====//
void Wedge::UpdateCurve( bool updateParms )
{
    if ( m_SymmThick() )
    {
        m_ThickLocLow = m_ThickLoc();
        m_FlatLow = m_FlatUp();
    }

    m_FlatUp.SetUpperLimit( 1.0 - m_ThickLoc() );
    m_FlatLow.SetUpperLimit( 1.0 - m_ThickLocLow() );

    m_DuUp.SetUpperLimit( 1.0 - m_UForeUp() );
    m_DuLow.SetUpperLimit( 0.5 - m_UForeLow() );

    double halfthick = m_ThickChord() / 2.0;

    int npt = 4;

    bool flatlow = false;
    if ( m_FlatLow() > 0.001 )
    {
        flatlow = true;
        npt++;
    }

    bool flatup = false;
    if ( m_FlatUp() > 0.001 )
    {
        flatup = true;
        npt++;
    }

    vec3d crestup( m_ThickLoc(), halfthick + m_ZCamber(), 0 );
    vec3d crestlow( m_ThickLocLow(), -halfthick + m_ZCamber(), 0 );
    m_LERadius.SetUpperLimit( MaxLERadius( crestup, crestlow ) );
    double r = m_LERadius();
    int type = m_LERadiusType();
    vec3d tup;
    vec3d cup;
    vec3d tlow;
    vec3d clow;
    if ( r > 0.0 && NoseLine( r, type, crestup, true, tup, cup ) && NoseLine( r, type, crestlow, false, tlow, clow ) )
    {
        RoundedCurve( r, clow, tlow, cup, tup, flatlow, flatup );
        Airfoil::UpdateCurve( updateParms );
        return;
    }

    vector<vec3d> pt( npt );
    vector<double> u( npt + 1 );

    // Position the points
    int ipt = 0;
    pt[ipt].set_xyz( 1, 0, 0 ); ipt++;
    if ( flatlow )
    {
        pt[ipt].set_xyz( m_ThickLocLow() + m_FlatLow(), -halfthick + m_ZCamber(), 0 ); ipt++;
    }
    pt[ipt].set_xyz(m_ThickLocLow(), -halfthick + m_ZCamber(), 0 ); ipt++;
    pt[ipt].set_xyz( 0, 0, 0 ); ipt++;
    pt[ipt].set_xyz(m_ThickLoc(), halfthick + m_ZCamber(), 0 ); ipt++;
    if ( flatup )
    {
        pt[ipt].set_xyz( m_ThickLoc() + m_FlatUp(), halfthick + m_ZCamber(), 0 ); ipt++;
    }

    // Assign the U parameters
    ipt = 0;
    u[ipt] = 0; ipt++;
    if ( flatlow )
    {
        u[ipt] = ( m_UForeLow() - m_DuLow() ) * 4.0; ipt++;
    }
    u[ipt] = m_UForeLow() * 4.0; ipt++;
    u[ipt] = 2; ipt++;
    u[ipt] = m_UForeUp() * 4.0; ipt++;
    if ( flatup )
    {
        u[ipt] = ( m_UForeUp() + m_DuUp() ) * 4.0; ipt++;
    }
    u[ipt] = 4; ipt++;

    // build the wedge
    m_Curve.InterpolateLinear( pt, u, true );

    Airfoil::UpdateCurve( updateParms );
}

void Wedge::ReadV2File( xmlNodePtr &root )
{
    Airfoil::ReadV2File( root );

    m_ThickLoc = XmlUtil::FindDouble( root, "Thickness_Loc", m_ThickLoc() );
}

// Interpolate all parameters of like-type XSecCurves -- except width, height, and cli.
void Wedge::Interp( XSecCurve *start, XSecCurve *end, double frac )
{
    Wedge *s = dynamic_cast< Wedge* > ( start );
    Wedge *e = dynamic_cast< Wedge* > ( end );

    if ( s && e )
    {
        INTERP_PARM( s, e, frac, m_ThickLoc );
        INTERP_PARM( s, e, frac, m_ThickLocLow );
        INTERP_PARM( s, e, frac, m_FlatUp );
        INTERP_PARM( s, e, frac, m_FlatLow );
        INTERP_PARM( s, e, frac, m_ZCamber );
        INTERP_PARM( s, e, frac, m_UForeUp );
        INTERP_PARM( s, e, frac, m_DuUp );
        INTERP_PARM( s, e, frac, m_UForeLow );
        INTERP_PARM( s, e, frac, m_DuLow );
        INTERP_PARM( s, e, frac, m_LERadius );
    }
    XSecCurve::Interp( start, end, frac );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
FileAirfoil::FileAirfoil( ) : Airfoil( )
{
    m_Type = XS_FILE_AIRFOIL;
    m_Name = "FileAirfoil";

    m_BaseThickness.Init( "BaseThickChord", m_GroupName, this, 0.1, 0.0, 1.0 );

    // Initialize to closed circle.
    int n = 21;
    for ( int i = 0; i < n; i++ )
    {
        double theta = M_PI-M_PI*i/(n-1);
        m_UpperPnts.push_back( vec3d( 0.5 + 0.5*cos(theta), 0.5*sin(theta), 0.0 ) );
        theta = M_PI+M_PI*i/(n-1);
        m_LowerPnts.push_back( vec3d( 0.5 + 0.5*cos(theta), 0.5*sin(theta), 0.0 ) );
    }

    MakeCurve();
    m_ThickChord.Set( m_BaseThickness() );
}

void FileAirfoil::MakeCurve()
{
    //==== Load Points ====//
    vector< vec3d > pnts;

    for ( int i = ( int )m_LowerPnts.size() - 1 ; i >= 0; i-- )
    {
        pnts.push_back( m_LowerPnts[i] );
    }
    for ( int i = 1 ; i < ( int )m_UpperPnts.size(); i++ )
    {
        pnts.push_back( m_UpperPnts[i] );
    }

    int num_pnts_lower = m_LowerPnts.size();

    vector< double > arclen;
    unsigned int npts = pnts.size();
    arclen.resize( npts );
    arclen[0] = 0.0;

    for ( int i = 1 ; i < npts ; i++ )
    {
        double ds = dist( pnts[i], pnts[i-1] );
        if ( pnts[i] == pnts[i-1] )
        {
            ds = 0.0; // Repeated point, a corner.
        }
        else if ( ds < 1e-8 )
        {
            ds = 1.0/npts;
        }
        arclen[i] = arclen[i-1] + ds;
    }

    int ile = num_pnts_lower - 1;
    double lenlower = arclen[ile];
    double lenupper = arclen[npts - 1] - lenlower;

    double lowerscale = 2.0/lenlower;
    int i;
    for ( i = 0; i < ile; i++ )
    {
        arclen[i] = arclen[i] * lowerscale;
    }

    double upperscale = 2.0/lenupper;
    for ( ; i < npts; i++ )
    {
        arclen[i] = 2.0 + ( arclen[i] - lenlower) * upperscale;
    }

    // The copies of a repeated point share one parameter.
    vector< double > tcorner;
    for ( i = npts - 1; i > 0; i-- )
    {
        if ( pnts[i] == pnts[i-1] )
        {
            arclen[i-1] = arclen[i];
            tcorner.push_back( arclen[i] );
        }
    }

    VspCurve BaseCurve;
    BaseCurve.InterpolatePCHIP( pnts, arclen, false );

    double toc = BaseCurve.Decompose( m_CamberCurve, m_HalfThickCurve, tcorner );

    m_Curve.Compose( m_CamberCurve, m_HalfThickCurve, 1.0 );

    m_BaseThickness.Set( toc );
}

//==== Update ====//
void FileAirfoil::UpdateCurve( bool updateParms )
{
    double rat = m_ThickChord() / m_BaseThickness();

    m_Curve.Compose( m_CamberCurve, m_HalfThickCurve, rat );

    Airfoil::UpdateCurve( updateParms );
}

//==== Encode XML ====//
xmlNodePtr FileAirfoil::EncodeXml( xmlNodePtr & node )
{
    Airfoil::EncodeXml( node );

    xmlNodePtr child_node = xmlNewChild( node, nullptr, BAD_CAST "FileAirfoil", nullptr );
    if ( child_node )
    {
        XmlUtil::AddStringNode( child_node, "AirfoilName", m_AirfoilName );

        //==== Encode Pnts ====//
        XmlUtil::AddVectorVec3dNode( child_node, "UpperPnts", m_UpperPnts );
        XmlUtil::AddVectorVec3dNode( child_node, "LowerPnts", m_LowerPnts );
    }
    return child_node;
}

//==== Decode XML ====//
xmlNodePtr FileAirfoil::DecodeXml( xmlNodePtr & node )
{
    Airfoil::DecodeXml( node );

    xmlNodePtr child_node = XmlUtil::GetNode( node, "FileAirfoil", 0 );
    if ( child_node )
    {
        m_AirfoilName = XmlUtil::FindString( child_node, "AirfoilName", m_AirfoilName );
        m_UpperPnts = XmlUtil::ExtractVectorVec3dNode( child_node, "UpperPnts" );
        m_LowerPnts = XmlUtil::ExtractVectorVec3dNode( child_node, "LowerPnts" );

        MakeCurve();

        // Ver reports the version of the file being read from disk.
        // When working in memory (copy/paste), ver should equal -1.
        int ver = VehicleMgr.GetVehicle()->GetFileVersion();
        if ( ver > 0 && ver < 5 ) // Reading from a file and the file is of version less than 5.
        {
            // The existing T/C value is meaningless and should be over-ridden with the base value.
            m_ThickChord.Set( m_BaseThickness() );
        }
    }
    return child_node;
}

////==== Set GroupName ====//
//void FileAirfoil::SetGroupName( string group_name )
//{
//
//}

void FileAirfoil::OffsetCurve( double offset_val )
{
    double c = m_Chord();
    double t = m_BaseThickness() * c;

    double offset_c = c - 2.0*offset_val;
    m_Chord = offset_c;

    double offset_t = t - 2.0 * offset_val;

    if ( offset_t < 0 )
    {
        offset_t = 0;
    }

    m_ThickChord = offset_t / offset_c;
}

//==== Read Airfoil File ====//
bool FileAirfoil::ReadFile( const string &file_name )
{
    //==== Open File ====//
    FILE* file_id =  fopen( file_name.c_str(), "r" );
    if ( file_id == ( FILE * )nullptr )
    {
        return false;
    }

    char buff[256];
    string line;

    if ( !fgets( buff, 255, file_id ) )
    {
        fclose( file_id );
        return false;
    }
    line.assign( buff );

    size_t found = line.find( "AIRFOIL FILE" );

    bool valid_file = false;
    if ( found == string::npos )
    {
        valid_file = ReadSeligAirfoil( file_id );           // Check If Selig Format

        if ( !valid_file )
        {
            valid_file = ReadLednicerAirfoil( file_id );    // Check If Lednicer Format
        }
    }
    else
    {
        if ( fgets( buff, 255, file_id ) )                  // Name
        {
            valid_file = ReadVspAirfoil( file_id );         // VSP Format
        }
    }

    if ( !valid_file )
    {
        fclose( file_id );
        return false;
    }

    //==== Extract Name ====//
    m_AirfoilName.assign( buff );
    StringUtil::change_from_to( m_AirfoilName, '\n', ' ' );
    StringUtil::change_from_to( m_AirfoilName, '\r', ' ' );
    StringUtil::remove_trailing( m_AirfoilName, ' ' );

    MakeCurve();
    m_ThickChord.Set( m_BaseThickness() );

    fclose( file_id );

    return valid_file;
}

//==== Read Selig Airfoil File ====//
bool FileAirfoil::ReadSeligAirfoil( FILE* file_id )
{
    int i;
    char buff[256];
    float x, y;

    vector< float > xvec;
    vector< float > yvec;

    int more_data_flag = 1;
    while ( more_data_flag )
    {
        more_data_flag = 0;
        if ( fgets( buff, 255, file_id ) )
        {
            more_data_flag = 1;
        }

        if ( more_data_flag )
        {
            x = y = 100000.0;
            sscanf( buff, "%f %f", &x, &y );

            // This check is actually a test to determine the input file format.  Lednicer files will
            // read in the number of points on the top/bottom into these numbers.  Those values will
            // fail this test -- while reasonable airfoil points (even with some leading edge leakage,
            // or high lift devices) will pass.
            if ( x <= 3.0 && y <= 3.0 )
            {
                xvec.push_back( x );
                yvec.push_back( y );
            }
            else
            {
                more_data_flag = 0;
            }
        }
    }

    int totalPnts = xvec.size();

    if ( totalPnts < 5 )
    {
        return false;
    }

    //==== Find Leading Edge Index ====//
    int leInd = 0;
    float smallestX = 1.0e06;
    for ( i = 0 ; i < totalPnts ; i++ )
    {
        if ( xvec[i] < smallestX )
        {
            smallestX = xvec[i];
            leInd = i;
        }
    }

    //==== Not Enough Pnts ====//
    int num_pnts_lower = totalPnts - leInd;
    int num_pnts_upper = leInd + 1;

    if ( num_pnts_lower < 3 || num_pnts_upper < 3 )
    {
        return false;
    }

    m_UpperPnts.clear();
    m_LowerPnts.clear();

    //==== Load Em Up ====//
    for ( i = leInd ; i >= 0 ; i-- )
    {
        m_UpperPnts.push_back( vec3d( xvec[i], yvec[i], 0.0 ) );
    }

    for ( i = leInd ; i < totalPnts ; i++ )
    {
        m_LowerPnts.push_back( vec3d( xvec[i], yvec[i], 0.0 ) );
    }

    return true;
}

//==== Read Lednicer Airfoil File ====//
bool FileAirfoil::ReadLednicerAirfoil( FILE* file_id )
{
    char buff[256];
    float x, y;

    rewind( file_id );

    if ( !fgets( buff, 255, file_id ) )
    {
        return false;
    }
    if ( !fgets( buff, 255, file_id ) || sscanf( buff, "%f %f", &x, &y ) != 2 )
    {
        return false;
    }

    // The counts are numbers of points, so anything past a million is not a Lednicer header.
    if ( !( x >= 2.5f && y >= 2.5f && x < 1.0e6f && y < 1.0e6f ) )
    {
        return false;
    }
    int num_pnts_upper = ( int )( x + 0.5 );
    int num_pnts_lower = ( int )( y + 0.5 );

    m_UpperPnts.clear();
    m_LowerPnts.clear();

    // Every point line must hold two numbers; a file that ends early is not a Lednicer airfoil.
    if ( !fgets( buff, 255, file_id ) )
    {
        return false;
    }
    for ( int i = 0 ; i < num_pnts_upper ; i++ )
    {
        if ( !fgets( buff, 255, file_id ) || sscanf( buff, "%f %f", &x, &y ) != 2 )
        {
            return false;
        }
        m_UpperPnts.push_back( vec3d( x, y, 0.0 ) );
    }
    if ( !fgets( buff, 255, file_id ) )
    {
        return false;
    }
    for ( int i = 0 ; i < num_pnts_lower ; i++ )
    {
        if ( !fgets( buff, 255, file_id ) || sscanf( buff, "%f %f", &x, &y ) != 2 )
        {
            return false;
        }
        m_LowerPnts.push_back( vec3d( x, y, 0.0 ) );
    }

    return true;
}

//==== Read VSP Airfoil File ====//
bool FileAirfoil::ReadVspAirfoil( FILE* file_id )
{
    int i;
    char buff[256];

    int sym_flag;
    int num_pnts_upper, num_pnts_lower;
    float x, y;

    if ( !fgets( buff, 255, file_id ) )
    {
        return false;
    }
    sscanf( buff, "%d", &sym_flag );

    if ( !fgets( buff, 255, file_id ) )
    {
        return false;
    }
    sscanf( buff, "%d", &num_pnts_upper );

    if ( sym_flag )
    {
        num_pnts_lower = num_pnts_upper;
    }
    else
    {
        if ( !fgets( buff, 255, file_id ) )
        {
            return false;
        }
        sscanf( buff, "%d", &num_pnts_lower );
    }

    m_UpperPnts.clear();
    m_LowerPnts.clear();
    for ( i = 0 ; i < num_pnts_upper ; i++ )
    {
        if ( !fgets( buff, 255, file_id ) )
        {
            return false;
        }
        sscanf( buff, "%f %f", &x, &y );

        m_UpperPnts.push_back( vec3d( x, y, 0.0 ) );

        if ( sym_flag )
        {
            m_LowerPnts.push_back( vec3d( x, -y, 0.0 ) );
        }
    }
    if ( !sym_flag )
    {
        // Blank line between the upper and lower points.
        if ( !fgets( buff, 255, file_id ) )
        {
            return false;
        }
        for ( i = 0 ; i < num_pnts_lower ; i++ )
        {
            if ( !fgets( buff, 255, file_id ) )
            {
                return false;
            }
            sscanf( buff, "%f %f", &x, &y );
            m_LowerPnts.push_back( vec3d( x, y, 0.0 ) );
        }
    }

    return true;
}

void FileAirfoil::ReadV2File( xmlNodePtr &root )
{
    Airfoil::ReadV2File( root );

    m_AirfoilName = XmlUtil::FindString( root, "Name", m_AirfoilName );

//    orig_af_thickness = (float)XmlUtil::FindDouble( root, "Original_AF_Thickness", orig_af_thickness );
//    radius_le_correction_factor = (float)XmlUtil::FindDouble( root, "Radius_LE_Correction_Factor", radius_le_correction_factor );
//    radius_te_correction_factor = (float)XmlUtil::FindDouble( root, "Radius_TE_Correction_Factor", radius_te_correction_factor );

    xmlNodePtr upp_node = XmlUtil::GetNode( root, "Upper_Pnts", 0 );
    if ( upp_node )
    {
        int num_arr = XmlUtil::GetNumArray( upp_node, ',' );
        double* arr = (double*)malloc( num_arr*sizeof(double) );
        XmlUtil::ExtractDoubleArray( upp_node, ',', arr, num_arr );

        int num_upper = num_arr/2;

        m_UpperPnts.clear();
        for ( int i = 0 ; i < num_arr ; i+=2)
        {
            m_UpperPnts.push_back( vec3d( arr[i], arr[i+1], 0.0 ) );
        }
        free(arr);
    }

    xmlNodePtr low_node = XmlUtil::GetNode( root, "Lower_Pnts", 0 );
    if ( low_node )
    {
        int num_arr = XmlUtil::GetNumArray( low_node, ',' );
        double* arr = (double*)malloc( num_arr*sizeof(double) );
        XmlUtil::ExtractDoubleArray( low_node, ',', arr, num_arr );

        int num_lower = num_arr/2;

        m_LowerPnts.clear();
        for ( int i = 0 ; i < num_arr ; i+=2)
        {
            m_LowerPnts.push_back( vec3d( arr[i], arr[i+1], 0.0 ) );
        }
        free(arr);
    }

    MakeCurve();
    m_ThickChord.Set( m_BaseThickness() );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//


//==== Constructor ====//
CSTAirfoil::CSTAirfoil( ) : Airfoil( )
{
    m_Type = XS_CST_AIRFOIL;
    m_Name = "CSTAirfoil";

    int initorder = 10;
    for ( int i = 0; i < initorder; i++ )
    {
        AddUpParm();
        AddLowParm();
    }

    double coeff[] = { 0.170987592880629, 0.157286894410384, 0.162311658384540,
        0.143623187913493, 0.149218456400780, 0.137218405082418, 0.140720628655908,
        0.141104769355436
    };

    m_UpDeg.Init( "UpDegree", m_GroupName, this, 7, 2, MAX_CST_DEG );
    m_LowDeg.Init( "LowDegree", m_GroupName, this, 7, 2, MAX_CST_DEG );

    m_ContLERad.Init( "ContLERad", m_GroupName, this, 1, 0, 1 );

    for ( int i = 0; i <= m_UpDeg(); i++ )
    {
        Parm* p = m_UpCoeffParmVec[i];
        if ( p )
        {
            p->Set( coeff[i] );
        }

        p = m_LowCoeffParmVec[i];
        if ( p )
        {
            p->Set( -coeff[i] );
        }
    }
}

CSTAirfoil::~CSTAirfoil()
{
    for ( int i = 0; i < m_UpCoeffParmVec.size(); i++ )
    {
        delete m_UpCoeffParmVec[i];
    }
    m_UpCoeffParmVec.clear();

    for ( int i = 0; i < m_LowCoeffParmVec.size(); i++ )
    {
        delete m_LowCoeffParmVec[i];
    }
    m_LowCoeffParmVec.clear();
}

//==== Update ====//
void CSTAirfoil::UpdateCurve( bool updateParms )
{
    cst_airfoil_type cst;

    MakeCSTAirfoil( cst );

    piecewise_cst_creator pcst;

    // create curve
    pcst.set_conditions( cst );
    pcst.set_t0( 0 );
    pcst.set_segment_dt( 2, 0 );
    pcst.set_segment_dt( 2, 1 );

    piecewise_curve_type pc;
    pcst.create( pc );

    const unsigned int npts = 101; // Must be odd to hit LE point.

    double t = 0.0;
    double dt = 4.0 / ( npts - 1 );
    int ile = ( npts - 1 ) / 2;

    vector< vec3d > pnts( npts );
    vector< double > arclen( npts );

    pnts[0] = pc.f( t );
    arclen[0] = 0.0;
    for ( int i = 1 ; i < npts ; i++ )
    {
        if ( i == ile )
        {
            t = 2.0; // Ensure LE point precision.
        }
        else if ( i == ( npts - 1 ) )
        {
            t = 4.0;  // Ensure end point precision.
        }
        else
        {
            t = dt * i; // All other points.
        }

        pnts[i] = pc.f( t );

        double ds = dist( pnts[i], pnts[i-1] );
        if ( ds < 1e-8 )
        {
            ds = 1.0/npts;
        }
        arclen[i] = arclen[i-1] + ds;
    }

    double lenlower = arclen[ile];
    double lenupper = arclen[npts-1] - lenlower;

    double lowerscale = 2.0/lenlower;
    int i;
    for ( i = 1; i < ile; i++ )
    {
        arclen[i] = arclen[i] * lowerscale;
    }
    arclen[ile] = 2.0;
    i++;

    double upperscale = 2.0/lenupper;
    for ( ; i < npts - 1; i++ )
    {
        arclen[i] = 2.0 + ( arclen[i] - lenlower) * upperscale;
    }
    arclen[npts-1] = 4.0;

    m_Curve.InterpolatePCHIP( pnts, arclen, false );

    m_ThickChord.Set( CalculateThick() );

    Airfoil::UpdateCurve( updateParms );
}

void CSTAirfoil::PromoteUpper()
{
    if ( m_UpDeg() >= MAX_CST_DEG )
    {
        return;
    }

    cst_airfoil_type cst;

    MakeCSTAirfoil( cst );

    cst.upper_degree_promote();

    CSTtoParms( cst );
}

void CSTAirfoil::PromoteLower()
{
    if ( m_LowDeg() >= MAX_CST_DEG )
    {
        return;
    }

    cst_airfoil_type cst;

    MakeCSTAirfoil( cst );

    cst.lower_degree_promote();

    CSTtoParms( cst );
}

void CSTAirfoil::DemoteUpper()
{
    cst_airfoil_type cst;

    MakeCSTAirfoil( cst );

    cst.upper_degree_demote();

    CSTtoParms( cst );
}

void CSTAirfoil::DemoteLower()
{
    cst_airfoil_type cst;

    MakeCSTAirfoil( cst );

    cst.lower_degree_demote();

    CSTtoParms( cst );
}

void CSTAirfoil::FitCurve( const VspCurve &c, int deg )
{
    piecewise_curve_type pwc;
    pwc = c.GetCurve();

    const unsigned int n = 101;

    vector < curve_point_type > lpt( n );
    vector < curve_point_type > upt( n );

    double t0 = pwc.get_t0();
    double tmax = pwc.get_tmax();
    double tmid = ( t0 + tmax ) / 2.0;

    for ( int i = 0; i < n; i++ )
    {
        double tlow = tmid - (tmid - t0) * double(i)/double(n-1);
        double tup = tmid + (tmax - tmid) * double(i)/double(n-1);
        lpt[i] = pwc.f( tlow );
        upt[i] = pwc.f( tup );
    }

    cst_fitter_type cst_fitter;

    cst_fitter.set_conditions(upt.begin(), upt.size(), deg,
                              lpt.begin(), lpt.size(), deg, true);

    cst_fitter.set_t0( t0 );
    cst_fitter.set_segment_dt( tmid - t0, 0 );
    cst_fitter.set_segment_dt( tmax - tmid, 1 );

    Eigen::Matrix<double, 3, 3> transform_out;
    curve_point_type translate_out;
    double actual_leading_edge_t;

    cst_airfoil_type cst;

    cst_fitter.create( cst, transform_out, translate_out, actual_leading_edge_t );

    // The fit's scale, rotation and shift carry the CST shape onto the curve fitted.
    double fit_scale = 1.0 / transform_out(2,2);
    double fit_theta = std::atan2( -transform_out(1,0), transform_out(0,0) );

    translate_out = (translate_out*fit_scale)*transform_out*fit_scale;
    double fit_dx = -translate_out.x();
    double fit_dy = -translate_out.y();

    double fit_shift;
    if ( actual_leading_edge_t < 0 )
    {
        fit_shift = -2.0 * sqrt( -actual_leading_edge_t );
    }
    else
    {
        fit_shift = 2.0 * sqrt( actual_leading_edge_t );
    }

    // The section's own scale, rotation and shift then apply to the fitted curve, as RotTransScale
    // applies them: x' = scale * R( theta ) * x + delta.
    double scale = m_Scale();
    double theta = m_Theta() * M_PI / 180.0;
    double ct = std::cos( theta );
    double st = std::sin( theta );

    m_DeltaX = scale * ( ct * fit_dx - st * fit_dy ) + m_DeltaX();
    m_DeltaY = scale * ( st * fit_dx + ct * fit_dy ) + m_DeltaY();
    m_Scale = scale * fit_scale;
    m_Theta = clampCyclic( ( theta + fit_theta ) * 180.0 / M_PI, -180.0, 180.0 );
    m_ShiftLE = m_ShiftLE() + fit_shift;

    double dte = cst.get_trailing_edge_thickness() * fit_scale;

    if ( std::abs( dte ) > 1e-6 )
    {
        m_TECloseType = CLOSE_SKEWBOTH;
        m_TECloseAbsRel = REL;
        m_TECloseThickChord = dte;
    }

    CSTtoParms( cst );
}

vector < double > CSTAirfoil::GetUpperCST()
{
    vector < double > retvec( m_UpDeg() + 1 );

    for ( int i = 0; i <= m_UpDeg(); ++i )
    {
        Parm* p = m_UpCoeffParmVec[i];
        if ( p )
        {
            retvec[i] = p->Get();
        }
    }

    return retvec;
}

vector < double > CSTAirfoil::GetLowerCST()
{
    vector < double > retvec( m_LowDeg() + 1 );

    for ( int i = 0; i <= m_LowDeg(); ++i )
    {
        Parm* p = m_LowCoeffParmVec[i];
        if ( p )
        {
            retvec[i] = p->Get();
        }
    }

    return retvec;
}

int CSTAirfoil::GetUpperDegree()
{
    return m_UpDeg();
}

int CSTAirfoil::GetLowerDegree()
{
    return m_LowDeg();
}

void CSTAirfoil::SetUpperCST( int deg, const vector < double > &coefs )
{
    ZeroUpParms();

    m_UpDeg = deg;

    ReserveUpDeg( m_UpDeg() );
    for ( int i = 0; i <= m_UpDeg(); ++i )
    {
        Parm* p = m_UpCoeffParmVec[i];
        if ( p )
        {
            p->Set( coefs[i] );
        }
    }
}

void CSTAirfoil::SetLowerCST( int deg, const vector < double > &coefs )
{
    ZeroLowParms();

    m_LowDeg = deg;

    ReserveLowDeg( m_LowDeg() );
    for ( int i = 0; i <= m_LowDeg(); ++i )
    {
        Parm* p = m_LowCoeffParmVec[i];
        if ( p )
        {
            p->Set( coefs[i] );
        }
    }

}

void CSTAirfoil::MakeCSTAirfoil( cst_airfoil_type &cst )
{
    CheckLERad();

    typedef cst_airfoil_type::control_point_type cst_airfoil_control_point_type;

    cst.resize_upper( m_UpDeg() );
    cst.resize_lower( m_LowDeg() );

    cst.set_trailing_edge_thickness( 0.0 );

    for ( int i = 0; i <= m_UpDeg(); ++i )
    {
        Parm* p = m_UpCoeffParmVec[i];
        if ( p )
        {
            cst_airfoil_control_point_type x;
            x << p->Get();
            cst.set_upper_control_point( x, i );
        }
        else
        {
            cst_airfoil_control_point_type x;
            x << 0.0;
            cst.set_upper_control_point( x, i );
        }
    }

    for ( int i = 0; i <= m_LowDeg(); ++i )
    {
        Parm* p = m_LowCoeffParmVec[i];
        if ( p )
        {
            cst_airfoil_control_point_type x;
            x << p->Get();
            cst.set_lower_control_point( x, i );
        }
        else
        {
            cst_airfoil_control_point_type x;
            x << 0.0;
            cst.set_lower_control_point( x, i );
        }
    }
}

void CSTAirfoil::CSTtoParms( cst_airfoil_type &cst )
{
    typedef cst_airfoil_type::control_point_type cst_airfoil_control_point_type;

    ZeroParms();

    m_UpDeg = cst.upper_degree();

    ReserveUpDeg( m_UpDeg() );
    for ( int i = 0; i <= m_UpDeg(); ++i )
    {
        Parm* p = m_UpCoeffParmVec[i];
        if ( p )
        {
            cst_airfoil_control_point_type x;
            x = cst.get_upper_control_point( i );

            p->Set( x.value() );
        }
    }

    m_LowDeg = cst.lower_degree();

    ReserveLowDeg( m_LowDeg() );
    for ( int i = 0; i <= m_LowDeg(); ++i )
    {
        Parm* p = m_LowCoeffParmVec[i];
        if ( p )
        {
            cst_airfoil_control_point_type x;
            x = cst.get_lower_control_point( i );
            p->Set( x.value() );
        }
    }

    CheckLERad();
}

void CSTAirfoil::ZeroParms()
{
    ZeroUpParms();
    ZeroLowParms();
}

void CSTAirfoil::ZeroUpParms()
{
    for ( int i = 0; i < m_UpCoeffParmVec.size(); ++i )
    {
        Parm* p = m_UpCoeffParmVec[i];
        if ( p )
        {
            p->Set( 0.0 );
        }
    }
}

void CSTAirfoil::ZeroLowParms()
{
    for ( int i = 0; i < m_LowCoeffParmVec.size(); ++i )
    {
        Parm* p = m_LowCoeffParmVec[i];
        if ( p )
        {
            p->Set( 0.0 );
        }
    }
}

void CSTAirfoil::ReserveUpDeg( int d )
{
    while ( m_UpCoeffParmVec.size() < d + 1 )
    {
        AddUpParm();
    }
}

void CSTAirfoil::ReserveLowDeg( int d )
{
    while ( m_LowCoeffParmVec.size() < d + 1 )
    {
        AddLowParm();
    }
}

//==== Encode Data Into XML Data Struct ====//
xmlNodePtr CSTAirfoil::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr child_node = xmlNewChild( node, nullptr, BAD_CAST "CSTAirfoil", nullptr );
    if ( child_node )
    {
        XmlUtil::AddIntNode( child_node, "NumUpCoeff", m_UpCoeffParmVec.size() );
        XmlUtil::AddIntNode( child_node, "NumLowCoeff", m_LowCoeffParmVec.size() );
    }
    Airfoil::EncodeXml( node );

    return child_node;
}

//==== Encode Data Into XML Data Struct ====//
xmlNodePtr CSTAirfoil::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr child_node = XmlUtil::GetNode( node, "CSTAirfoil", 0 );
    if ( child_node )
    {
        int nup = XmlUtil::FindInt( child_node, "NumUpCoeff", m_UpCoeffParmVec.size() );
        int nlow = XmlUtil::FindInt( child_node, "NumLowCoeff", m_LowCoeffParmVec.size() );

        ReserveUpDeg( nup - 1 );
        ReserveLowDeg( nlow - 1 );
    }
    Airfoil::DecodeXml( node );

    return child_node;
}

string CSTAirfoil::AddUpParm()
{
    Parm* p = ParmMgr.CreateParm( PARM_DOUBLE_TYPE );

    if ( p )
    {
        int i = m_UpCoeffParmVec.size();
        char str[255];
        snprintf( str, sizeof( str ),  "Au_%d", i );
        p->Init( string( str ), "UpperCoeff", this, 0.0, -1.0e12, 1.0e12 );
        p->SetDescript( "Upper surface CST coefficient" );
        m_UpCoeffParmVec.push_back( p );
        return p->GetID();
    }
    return string();
}

string CSTAirfoil::AddLowParm()
{
    Parm* p = ParmMgr.CreateParm( PARM_DOUBLE_TYPE );

    if ( p )
    {
        int i = m_LowCoeffParmVec.size();
        char str[255];
        snprintf( str, sizeof( str ),  "Al_%d", i );
        p->Init( string( str ), "LowerCoeff", this, 0.0, -1.0e12, 1.0e12 );
        p->SetDescript( "Lower surface CST coefficient" );
        m_LowCoeffParmVec.push_back( p );
        return p->GetID();
    }
    return string();
}

void CSTAirfoil::CheckLERad()
{
    if ( m_ContLERad() )
    {
        if ( m_UpCoeffParmVec.size() >= 1 && m_LowCoeffParmVec.size() >= 1 )
        {
            m_LowCoeffParmVec[0]->Set( -m_UpCoeffParmVec[0]->Get() );
        }
    }
}

void CSTAirfoil::OffsetCurve( double offset_val )
{
    double t = CalculateThick();
    double c = m_Chord();

    double offset_c = c - 2.0*offset_val;
    m_Chord = offset_c;

    double offset_t = t - 2.0 * offset_val;

    if ( offset_t < 0 )
    {
        offset_t = 0;
    }

    m_yscale = ( offset_t / offset_c ) / ( t / c );
}

//==========================================================================//
//==========================================================================//
//==========================================================================//

//==== Constructor ====//
VKTAirfoil::VKTAirfoil( ) : Airfoil( )
{
    m_Type = XS_VKT_AIRFOIL;
    m_Name = "VKTAirfoil";

    m_Epsilon.Init( "Epsilon", m_GroupName, this, 0.1, 0.0, 10.0 );
    m_Kappa.Init( "Kappa", m_GroupName, this, 0.1, -5.0, 5.0 );
    m_Tau.Init( "Tau", m_GroupName, this, 10.0, 0.0, 180.0 );
}

//==== Update ====//
void VKTAirfoil::UpdateCurve( bool updateParms )
{
    const unsigned int npts = 101;

    vector< vec3d > pnts( npts );

    int ile = 0;
    double dmax = -1.0;
    // Evaluate points and track furthest from TE as surrogate for LE.
    // Would be better to identify LE as tightest curvature or similar.
    for ( int i = 0; i < npts - 1; i++ )
    {
        // Clockwise from TE
        double theta = 2.0 * M_PI * (1.0 - i * 1.0 / ( npts - 1 ) );
        pnts[i] = vkt_airfoil_point( theta, m_Epsilon(), m_Kappa(), m_Tau() * M_PI / 180.0 );

        double d = dist( pnts[i], pnts[0] );
        if ( d > dmax )
        {
            dmax = d;
            ile = i;
        }
    }
    pnts[npts-1] = pnts[0]; // Ensure closure

    // Shift and scale airfoil such that xle=0 and xte=1.
    double scale = pnts[ 0 ].x() - pnts[ ile ].x();
    double xshift = pnts[ ile ].x();

    for ( int i = 0; i < npts; i++ )
    {
        pnts[i].offset_x( -xshift );
        pnts[i] = pnts[i] / scale;
    }

    vector< double > arclen;

    arclen.resize( npts );
    arclen[0] = 0.0;

    for ( int i = 1 ; i < npts ; i++ )
    {
        double ds = dist( pnts[i], pnts[i-1] );
        if ( ds < 1e-8 )
        {
            ds = 1.0/npts;
        }
        arclen[i] = arclen[i-1] + ds;
    }

    double lenlower = arclen[ile];
    double lenupper = arclen[npts-1] - lenlower;

    double lowerscale = 2.0/lenlower;
    int i;
    for ( i = 0; i < ile; i++ )
    {
        arclen[i] = arclen[i] * lowerscale;
    }

    double upperscale = 2.0/lenupper;
    for ( ; i < npts; i++ )
    {
        arclen[i] = 2.0 + ( arclen[i] - lenlower) * upperscale;
    }

    m_Curve.InterpolatePCHIP( pnts, arclen, false );

    m_ThickChord.Set( CalculateThick() );

    Airfoil::UpdateCurve( updateParms );
}

void VKTAirfoil::OffsetCurve( double offset_val )
{
    double t = CalculateThick();
    double c = m_Chord();

    double offset_c = c - 2.0*offset_val;
    m_Chord = offset_c;

    double offset_t = t - 2.0 * offset_val;

    if ( offset_t < 0 )
    {
        offset_t = 0;
    }

    m_yscale = ( offset_t / offset_c ) / ( t / c );
}

// Interpolate all parameters of like-type XSecCurves -- except width, height, and cli.
void VKTAirfoil::Interp( XSecCurve *start, XSecCurve *end, double frac )
{
    VKTAirfoil *s = dynamic_cast< VKTAirfoil* > ( start );
    VKTAirfoil *e = dynamic_cast< VKTAirfoil* > ( end );

    if ( s && e )
    {
        INTERP_PARM( s, e, frac, m_Epsilon );
        INTERP_PARM( s, e, frac, m_Kappa );
        INTERP_PARM( s, e, frac, m_Tau );
    }
    XSecCurve::Interp( start, end, frac );
}
