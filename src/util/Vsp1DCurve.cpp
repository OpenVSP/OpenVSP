//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Vsp1DCurve.h:
//
//////////////////////////////////////////////////////////////////////


#include <cstdio>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <numeric>

#include "Vsp1DCurve.h"
#include "StlHelper.h"
#include "RepeatedPointSpline.h"

#include "eli/geom/curve/length.hpp"
#include "eli/geom/curve/piecewise_creator.hpp"
#include "eli/geom/intersect/one_d_curve_solver.hpp"

typedef oned_piecewise_curve_type::index_type oned_curve_index_type;
typedef oned_piecewise_curve_type::tolerance_type oned_curve_tolerance_type;
typedef oned_piecewise_curve_type::bounding_box_type oned_curve_bounding_box_type;


typedef eli::geom::curve::piecewise_cubic_spline_creator<double, 1, oned_curve_tolerance_type> oned_piecewise_cubic_spline_creator_type;
typedef eli::geom::curve::piecewise_linear_creator<double, 1, oned_curve_tolerance_type> oned_piecewise_linear_creator_type;
typedef eli::geom::curve::piecewise_binary_cubic_creator<double, 1, oned_curve_tolerance_type> oned_piecewise_binary_cubic_creator;

//=============================================================================//
//============================= VspCurve      =================================//
//=============================================================================//

//===== Constructor  =====//
Vsp1DCurve::Vsp1DCurve()
{
}

//==== Copy From Input Curve =====//
void Vsp1DCurve::Copy( const Vsp1DCurve & input_crv )
{
    m_Curve = input_crv.m_Curve;
}

//==== Split at Specified Parameter and Return Remaining Curve =====//
void Vsp1DCurve::Split( double u )
{
    m_Curve.split( u );
}

//==== Append Curve To Existing Curve ====//
void Vsp1DCurve::Append(const Vsp1DCurve & input_crv )
{
    oned_curve_index_type i, nc( input_crv.GetNumSections() );

    for ( i = 0; i < nc; ++i )
    {
        oned_piecewise_curve_type::error_code ec;
        oned_curve_segment_type c;

        input_crv.GetCurveSegment( c, i );
        ec = m_Curve.push_back( c, input_crv.GetCurveDt( i ) );
        if ( ec != oned_piecewise_curve_type::NO_ERRORS )
        {
            std::cerr << "Could not append curve." << std::endl;
        }
    }
}

bool Vsp1DCurve::IsClosed() const
{
    return m_Curve.closed();
}

//===== Interpolate Creates piecewise linear curves ===//
void Vsp1DCurve::InterpolateLinear( const vector< double > & input_pnt_vec, const vector<double> &param, bool closed_flag )
{
    // do some checking of vector lengths
    if ( closed_flag )
    {
        if ( param.size() != ( input_pnt_vec.size() + 1 ) )
        {
            std::cerr << "Invalid number of points and parameters in curve interpolation " << __LINE__ << std::endl;
            assert( false );
            return;
        }
    }
    else
    {
        if ( param.size() != input_pnt_vec.size() )
        {
            std::cerr << "Invalid number of points and parameters in curve interpolation " << __LINE__ << std::endl;
            assert( false );
            return;
        }
    }

    // copy points over to new type
    vector<oned_curve_point_type> pts( input_pnt_vec.size() );
    for ( size_t i = 0; i < pts.size(); ++i )
    {
        pts[i] << input_pnt_vec[i];
    }

    if ( closed_flag )
    {
        pts.push_back( pts[0] );
    }

    // A repeated point adds no segment.
    vector< double > t( param );
    SeparateSharedParameters( pts, t );
    DropRepeatedPoints( pts, t );

    int nseg( pts.size() - 1 );
    oned_piecewise_linear_creator_type plc( nseg );

    // set the delta t for each curve segment
    plc.set_t0( t[0] );
    for ( oned_curve_index_type i = 0; i < plc.get_number_segments(); ++i )
    {
        plc.set_segment_dt( t[i + 1] - t[i], i );
    }

    // set the polygon corners
    for ( oned_curve_index_type i = 0; i < static_cast<oned_curve_index_type>( pts.size() ); ++i )
    {
        plc.set_corner( pts[i], i );
    }

    if ( !plc.create( m_Curve ) )
    {
        std::cerr << "Failed to create linear curve. " << __LINE__ << std::endl;
    }
}

//===== Interpolate Creates PCHIP ====//
void Vsp1DCurve::InterpolatePCHIP( const vector< double > & input_pnt_vec, const vector<double> &param, bool closed_flag )
{
    // do some checking of vector lengths
    if ( closed_flag )
    {
        if ( param.size() != ( input_pnt_vec.size() + 1 ) )
        {
            std::cerr << "Invalid number of points and parameters in curve interpolation " << __LINE__ << std::endl;
            assert( false );
            return;
        }
    }
    else
    {
        if ( param.size() != input_pnt_vec.size() )
        {
            std::cerr << "Invalid number of points and parameters in curve interpolation " << __LINE__ << std::endl;
            assert( false );
            return;
        }
    }

    // copy points over to new type
    vector<oned_curve_point_type> pts( input_pnt_vec.size() );
    for ( size_t i = 0; i < pts.size(); ++i )
    {
        pts[i] << input_pnt_vec[i];
    }

    // A step, two points at one parameter, gets a segment of its own.
    vector< double > t( param );
    SeparateSharedParameters( pts, t );

    if ( HasRepeatedPoint( pts, t, closed_flag ) )
    {
        if ( !InterpolatePCHIPCorners< oned_piecewise_cubic_spline_creator_type >( pts, t, closed_flag, m_Curve ) )
        {
            std::cerr << "Failed to create PCHIP. " << __LINE__ << std::endl;
        }
        return;
    }

    // create creator for known number of segments
    int nseg( pts.size() - 1 );
    if ( closed_flag )
    {
        ++nseg;
    }
    oned_piecewise_cubic_spline_creator_type pcsc( nseg );

    // set the delta t for each curve segment
    pcsc.set_t0( t[0] );
    for ( size_t i = 0; i < ( t.size() - 1 ); ++i )
    {
        pcsc.set_segment_dt( t[i + 1] - t[i], i );
    }

    if ( closed_flag )
    {
        pcsc.set_chip( pts.begin(), eli::geom::general::C1 );
    }
    else
    {
        pcsc.set_chip( pts.begin(), eli::geom::general::NOT_CONNECTED );
    }

    if ( !pcsc.create( m_Curve ) )
    {
        std::cerr << "Failed to create PCHIP. " << __LINE__ << std::endl;
    }
}

//===== Interpolate Creates cubic spline with either not-a-knot ends or closed ends  ====//
void Vsp1DCurve::InterpolateCSpline( const vector< double > & input_pnt_vec, const vector<double> &param, bool closed_flag )
{
    // do some checking of vector lengths
    if ( closed_flag )
    {
        if ( param.size() != ( input_pnt_vec.size() + 1 ) )
        {
            std::cerr << "Invalid number of points and parameters in curve interpolation " << __LINE__ << std::endl;
            assert( false );
            return;
        }
    }
    else
    {
        if ( param.size() != input_pnt_vec.size() )
        {
            std::cerr << "Invalid number of points and parameters in curve interpolation " << __LINE__ << std::endl;
            assert( false );
            return;
        }
    }

    // copy points over to new type
    vector<oned_curve_point_type> pts( input_pnt_vec.size() );
    for ( size_t i = 0; i < pts.size(); ++i )
    {
        pts[i] << input_pnt_vec[i];
    }

    // create creator for known number of segments
    int nseg( pts.size() - 1 );
    if ( closed_flag )
    {
        ++nseg;
    }
    oned_piecewise_cubic_spline_creator_type pcsc( nseg );

    // set the delta t for each curve segment
    pcsc.set_t0( param[0] );
    for ( size_t i = 0; i < ( param.size() - 1 ); ++i )
    {
        pcsc.set_segment_dt( param[i + 1] - param[i], i );
    }

    if ( closed_flag )
    {
        pcsc.set_closed_cubic_spline( pts.begin() );
    }
    else
    {
        pcsc.set_cubic_spline( pts.begin() );
    }

    if ( !pcsc.create( m_Curve ) )
    {
        std::cerr << "Failed to create CSpline. " << __LINE__ << std::endl;
    }
}

//===== Interpolate Creates cubic spline with set end slopes ====//
void Vsp1DCurve::InterpolateCSpline( const vector< double > & input_pnt_vec, const double &start_slope, const double &end_slope, const vector<double> &param )
{
    // do some checking of vector lengths
    if ( param.size() != input_pnt_vec.size() )
    {
        std::cerr << "Invalid number of points and parameters in curve interpolation " << __LINE__ << std::endl;
        assert( false );
        return;
    }

    // copy points over to new type
    vector<oned_curve_point_type> pts( input_pnt_vec.size() );
    oned_curve_point_type sslope, eslope;

    for ( size_t i = 0; i < pts.size(); ++i )
    {
        pts[i] << input_pnt_vec[i];
    }
    sslope << start_slope;
    eslope << end_slope;

    // create creator for known number of segments
    oned_piecewise_cubic_spline_creator_type pcsc( pts.size() - 1 );

    // set the delta t for each curve segment
    pcsc.set_t0( param[0] );
    for ( size_t i = 0; i < ( param.size() - 1 ); ++i )
    {
        pcsc.set_segment_dt( param[i + 1] - param[i], i );
    }

    pcsc.set_clamped_cubic_spline( pts.begin(), sslope, eslope );

    if ( !pcsc.create( m_Curve ) )
    {
        std::cerr << "Failed to create CSpline. " << __LINE__ << std::endl;
    }
}

void Vsp1DCurve::BinCubicTMap( vector < double > &tmap, vector < double > &tdisc ) const
{
    oned_piecewise_binary_cubic_creator pbcc;

    // Setup copies base curve into creator.
    // tolerance, min adapt levels, max adapt levels
    pbcc.setup( m_Curve, 1e-2, 0.01, 0, 7 );

    // Pick off discontinuities because we want to return them as well
    // as use them in corner_create
    m_Curve.find_discontinuities( 0.01, tdisc );
    tdisc.push_back( m_Curve.get_tmax() );

    // Create makes new curve
    oned_piecewise_curve_type c;
    pbcc.corner_create( c, tdisc );
    // Get parameter map
    c.get_pmap( tmap );
}

void Vsp1DCurve::GetTMap( vector < double > &tmap, vector < double > &tdisc ) const
{
    // Pick off discontinuities because we want to return them as well
    // as use them in corner_create
    m_Curve.find_discontinuities( 0.01, tdisc );
    tdisc.push_back( m_Curve.get_tmax() );

    // Get parameter map
    m_Curve.get_pmap( tmap );
}

void Vsp1DCurve::GetTMap( vector < double > &tmap ) const
{
    // Get parameter map
    m_Curve.get_pmap( tmap );
}

void Vsp1DCurve::ToBinaryCubic( )
{
    oned_piecewise_binary_cubic_creator pbcc;

    // Setup copies base curve into creator.
    // ttol -- tolerance on gap between curve midpoints
    // atol -- angle tolerance used to detect corners before adaptation.  Smooth if:  abs(1-cos(theta)) <= atol
    // dmin -- minimum number of divisions of curve
    // dmax -- maximum number of divisions of curve
    pbcc.setup( m_Curve, 5e-2, 0.01, 0, 4 );
    // Create makes new curve
    pbcc.corner_create( m_Curve );
}

void Vsp1DCurve::ToCubic()
{
    m_Curve.to_cubic( 0.01 );
}

void Vsp1DCurve::SetCubicControlPoints( const vector< double > & cntrl_pts, bool closed_flag )
{
    int ncp = cntrl_pts.size();
    int nseg = ( ncp - 1 ) / 3;

    m_Curve.clear();
    m_Curve.set_t0( 0.0 );

    for ( int i = 0; i < nseg; i++ )
    {
        oned_curve_segment_type c;
        c.resize( 3 );

        for ( int j = 0; j < 4; j++ )
        {
            int k = i * 3 + j;

            double p = cntrl_pts[k];

            oned_curve_point_type cp;
            cp << p;

            c.set_control_point( cp, j );
        }
        m_Curve.push_back( c );
    }
}

void Vsp1DCurve::SetCubicControlPoints( const vector< double > & cntrl_pts, const vector< double > & param, bool closed_flag )
{
    int ncp = cntrl_pts.size();
    int nseg = ( ncp - 1 ) / 3;

    assert( ncp == param.size() );

    m_Curve.clear();
    m_Curve.set_t0( param[0] );

    for ( int i = 0; i < nseg; i++ )
    {
        oned_curve_segment_type c;
        c.resize( 3 );

        for ( int j = 0; j < 4; j++ )
        {
            int k = i * 3 + j;

            double p = cntrl_pts[k];

            oned_curve_point_type cp;
            cp << p;

            c.set_control_point( cp, j );
        }
        m_Curve.push_back( c, param[ 3 * ( i + 1 ) ] - param[ 3 * i ] );
    }
}

void Vsp1DCurve::GetCubicControlPoints( vector< double > & cntrl_pts, vector< double > & param )
{
    unsigned int nseg = m_Curve.number_segments();

    unsigned int ncp = nseg * 3  + 1;

    cntrl_pts.clear();
    param.clear();

    cntrl_pts.reserve( ncp );
    param.reserve( ncp );

    vector < double > pmap;
    m_Curve.get_pmap( pmap );

    for ( int i = 0; i < nseg; i++ )
    {
        oned_curve_segment_type c;

        m_Curve.get( c, i );

        for ( int j = 0; j < c.degree(); j++ )
        {
            oned_curve_point_type p;
            p = c.get_control_point( j );

            cntrl_pts.push_back( p[0] );
        }

        double tstart = pmap[ i ];
        double tend = pmap[ i + 1 ];
        double dt = tend - tstart;

        param.push_back( tstart );
        param.push_back( tstart + dt / 3.0 );
        param.push_back( tend - dt / 3.0 );

        if ( i == nseg - 1 )
        {
            oned_curve_point_type p;
            p = c.get_control_point( 3 );

            cntrl_pts.push_back( p[0] );
            param.push_back( tend );
        }
    }
}

//===== Get Number Of Sections =====//
int Vsp1DCurve::GetNumSections() const
{
    return m_Curve.number_segments();
}

const oned_piecewise_curve_type & Vsp1DCurve::GetCurve() const
{
    return m_Curve;
}

void Vsp1DCurve::SetCurve( const oned_piecewise_curve_type &c )
{
    m_Curve = c;
}

void Vsp1DCurve::GetCurveSegment( oned_curve_segment_type &c, int i ) const
{
    if ( i < GetNumSections() )
    {
        m_Curve.get( c, i );
    }
}

double Vsp1DCurve::GetCurveDt( int i ) const
{
    double dt( -1 );

    if ( i < GetNumSections() )
    {
        oned_curve_segment_type c;

        m_Curve.get( c, dt, i );
    }

    return dt;
}

double Vsp1DCurve::FindNearest( double &u, const double &pt ) const
{
    double dist;
    oned_curve_point_type p( pt );

    dist = eli::geom::intersect::minimum_distance( u, m_Curve, p );

    return dist;
}

double Vsp1DCurve::FindNearest( double &u, const double &pt, const double &u0 ) const
{
    double dist;
    oned_curve_point_type p( pt );

    dist = eli::geom::intersect::minimum_distance( u, m_Curve, p, u0 );

    return dist;
}

double Vsp1DCurve::FindNearest01( double &u, const double &pt ) const
{
    double dist;

    dist = FindNearest( u, pt );

    u = u / m_Curve.get_tmax();

    return dist;
}

double Vsp1DCurve::FindNearest01( double &u, const double &pt, const double &u0 ) const
{
    double dist;

    dist = FindNearest( u, pt, u0 * m_Curve.get_tmax() );

    u = u / m_Curve.get_tmax();

    return dist;
}

void Vsp1DCurve::AppendCurveSegment( const oned_curve_segment_type &c )
{
    m_Curve.push_back( c, 1 );
}

//===== Compute Point  =====//
double Vsp1DCurve::CompPnt( double u ) const
{
    if ( m_Curve.number_segments() <= 0 )
    {
        return 0.0;
    }

    if ( u < m_Curve.get_parameter_min() ||
         u > m_Curve.get_parameter_max() )
    {
        return 0.0;
    }

    oned_curve_point_type v( m_Curve.f( u ) );

    return v.x();
}

//===== Compute Tangent  =====//
double Vsp1DCurve::CompTan( double u ) const
{
    if ( m_Curve.number_segments() <= 0 )
    {
        return 0.0;
    }

    oned_curve_point_type v( m_Curve.fp( u ) );

    return v.x();
}

//===== Compute Point U 0.0 -> 1.0 =====//
double Vsp1DCurve::CompPnt01( double u ) const
{
    return CompPnt( u * m_Curve.get_tmax() );
}


//===== Compute Tan U 0.0 -> 1.0 =====//
double Vsp1DCurve::CompTan01( double u ) const
{
    return CompTan( u * m_Curve.get_tmax() );
}

//===== Tesselate =====//
void Vsp1DCurve::TesselateNoCorner( int num_pnts_u, double umin, double umax, vector< double > & output, vector< double > &uout )
{
    oned_curve_index_type i;
    oned_curve_point_type p;
    double delta;

    delta = ( umax - umin ) / ( num_pnts_u - 1 );

    uout.resize( num_pnts_u );
    for ( i = 0; i < num_pnts_u; ++i )
    {
        double u = umin + delta * i;
        uout[i] = u;
    }

    Tesselate( uout, output );
}

void Vsp1DCurve::Tesselate( const vector< double > &u, vector< double > & output )
{
    unsigned int num_pnts_u = u.size();
    oned_curve_index_type i;
    oned_curve_point_type p;

    output.resize( num_pnts_u );

    for ( i = 0; i < num_pnts_u; ++i )
    {
        p = m_Curve.f( u[i] );
        output[i] = p.x();
    }
}

//===== Tesselate =====//
void Vsp1DCurve::TessAdapt( vector< double > & output, vector< double > & uout, double tol, int Nlimit  )
{
    TessAdapt( m_Curve.get_parameter_min(), m_Curve.get_parameter_max(), output, uout, tol, Nlimit );
}

void Vsp1DCurve::TessAdapt( double umin, double umax, std::vector< double > & pnts, vector< double > & uout, double tol, int Nlimit )
{
    double pmin = CompPnt( umin );
    double pmax = CompPnt( umax );

    TessAdapt( umin, umax, pmin, pmax, pnts, uout, tol, Nlimit );

    pnts.push_back( pmax );
    uout.push_back( umax );
}

void Vsp1DCurve::TessAdapt( double umin, double umax, const double & pmin, const double & pmax, std::vector< double > & pnts, vector< double > & uout, double tol, int Nlimit, int Nadapt )
{
    double umid = ( umin + umax ) * 0.5;

    double pmid = CompPnt( umid );

    double d = std::abs( pmid - ( pmax + pmin ) / 2.0 );

    if ( ( d > tol && Nlimit > 0 ) || Nadapt < 3 )
    {
        TessAdapt( umin, umid, pmin, pmid, pnts, uout, tol, Nlimit - 1, Nadapt + 1 );
        TessAdapt( umid, umax, pmid, pmax, pnts, uout, tol, Nlimit - 1, Nadapt + 1 );
    }
    else
    {
        pnts.push_back( pmin );
        pnts.push_back( pmid );

        uout.push_back( umin );
        uout.push_back( umid );
    }
}

void Vsp1DCurve::Scale( double s )
{
    m_Curve.scale( s );
}

void Vsp1DCurve::Reverse()
{
    m_Curve.reverse();
}

void Vsp1DCurve::Roll( double u )
{
    if ( GetNumSections() <= 0 )
    {
        return;
    }

    m_Curve.split( u );

    vector < double > pmap;
    m_Curve.get_pmap( pmap );
    // Within tolerance of a joint, the split makes none; the roll is to the nearest joint.
    int iu = vector_find_nearest( pmap, u );

    m_Curve.roll( iu );
}

void Vsp1DCurve::Trim( double u, bool before )
{
    if ( GetNumSections() <= 0 )
    {
        return;
    }

    oned_piecewise_curve_type c1, c2;

    m_Curve.split( c1, c2, u );

    if ( before )
    {
        m_Curve = c1;
    }
    else
    {
        c2.set_t0( 0.0 );
        m_Curve = c2;
    }
}

void Vsp1DCurve::Join( const Vsp1DCurve &a, const Vsp1DCurve &b )
{
    if ( a.GetNumSections() <= 0 || b.GetNumSections() <= 0)
    {
        return;
    }

    m_Curve = a.GetCurve();
    m_Curve.push_back( b.GetCurve() );
}

void Vsp1DCurve::CapMax()
{
    if ( GetNumSections() <= 0 )
    {
        return;
    }

    vector < double > val( 2, -1.0 );
    vector < double > u( 2, 0.0 );
    u[1] = 1.0;

    Vsp1DCurve cap;
    cap.InterpolateLinear( val, u, false );

    m_Curve.push_back( cap.GetCurve() );
}

void Vsp1DCurve::CapMin()
{
    if ( GetNumSections() <= 0 )
    {
        return;
    }

    vector < double > val( 2, -1.0 );
    vector < double > u( 2, 0.0 );
    u[1] = 1.0;

    Vsp1DCurve cap;
    cap.InterpolateLinear( val, u, false );

    cap.m_Curve.push_back( m_Curve );
    m_Curve = cap.GetCurve();
}

double Vsp1DCurve::Invert( double f ) const
{
    if ( m_Curve.number_segments() > 0 )
    {
        oned_curve_point_type p0;
        p0 << -f;

        oned_piecewise_curve_type shifted = m_Curve;
        shifted.translate( p0 );

        int n = shifted.number_segments();
        oned_curve_segment_type c;
        oned_curve_point_type p;

        vector < double > tmap;
        m_Curve.get_pmap( tmap );

        for ( int i = 0; i < n; i++ )
        {
            shifted.get( c, i );

            int ncross = c.numzerocrossings();

            if ( ncross < 0 )
            {
                // function is zero everywhere.
                double tmin = tmap[i];
                double tmax = tmap[i+1];
                return ( tmin + tmax ) * 0.5;
            }
            if ( ncross > 0 )
            {
                // function crosses zero ncross times.
                double t;
                double val;
                val = eli::geom::intersect::find_zero( t, c, 0.5, 0, 1 );

                double tmin = tmap[i];
                double dt = tmap[i+1] - tmin;
                return tmin + t * dt;
            }
        }
    }
    return f; // target value not found, return input value.
}

void Vsp1DCurve::product( Vsp1DCurve c1, Vsp1DCurve c2 )
{
    vector < double > pmap;
    c1.m_Curve.get_pmap( pmap );

    vector < double > pmap2;
    c2.m_Curve.get_pmap( pmap2 );

    pmap.insert( pmap.end(), pmap2.begin(), pmap2.end() );
    std::sort( pmap.begin(), pmap.end() );
    auto pmit = std::unique( pmap.begin(), pmap.end() );
    pmap.erase( pmit, pmap.end() );

    for( int i = 0; i < pmap.size(); i++ )
    {
        c1.m_Curve.split( pmap[i] );
        c2.m_Curve.split( pmap[i] );
    }

    m_Curve.product1d( c1.m_Curve, c2.m_Curve );
}

bool Vsp1DCurve::IsEqual( const Vsp1DCurve & crv )
{
    int ns0 = m_Curve.number_segments();
    int ns1 = crv.m_Curve.number_segments();

    if ( ns0 != ns1 )
        return false;

    // get control points and print
    int i, pp;

    for ( pp=0 ; pp < ns0 ; ++pp )
    {
      oned_curve_segment_type bez0;
      oned_curve_segment_type bez1;

      m_Curve.get(bez0, pp);
      crv.m_Curve.get(bez1, pp);

      if ( bez0.degree() != bez1.degree() )
          return false;

      for (i=0; i<=bez0.degree(); ++i)
      {
          oned_curve_point_type cp0 = bez0.get_control_point(i);
          oned_curve_point_type cp1 = bez1.get_control_point(i);
          double v0 = cp0.x();
          double v1 = cp1.x();

          if ( std::abs( v0 - v1 ) > 1.0e-12 )
              return false;
      }
    }

    return true;

}

void Vsp1DCurve::GetBoundingBox( double &ymin, double &ymax ) const
{
    oned_curve_bounding_box_type bbx;

    m_Curve.get_bounding_box( bbx );
    ymin = bbx.get_min().x();
    ymax = bbx.get_max().x();
}

struct crv_functor
{
    double operator()( const double &r )
    {
        return m_crv->CompPnt( r );
    }
    Vsp1DCurve *m_crv;
};

struct crv_r_functor
{
    double operator()( const double &r )
    {
        return m_crv->CompPnt( r ) * r;
    }
    Vsp1DCurve *m_crv;
};

struct crv_rsq_functor
{
    double operator()( const double &r )
    {
        return m_crv->CompPnt( r ) * r * r;
    }
    Vsp1DCurve *m_crv;
};

struct crv_rcub_functor
{
    double operator()( const double &r )
    {
        return m_crv->CompPnt( r ) * r * r * r;
    }
    Vsp1DCurve *m_crv;
};

struct crv_sqrt_prod_functor
{
    double operator()( const double &r )
    {
        return sqrt( m_crv1->CompPnt( r ) ) * m_crv2->CompPnt( r );
    }
    Vsp1DCurve *m_crv1;
    Vsp1DCurve *m_crv2;
};

double Vsp1DCurve::IntegrateCrv()
{
    return IntegrateCrv( 0 );
}

double Vsp1DCurve::IntegrateCrv( double r0 )
{
    double rmin = m_Curve.get_t0();
    double rmax = m_Curve.get_tmax();
    if ( r0 < rmin )
    {
        r0 = rmin;
    }

    crv_functor fun;
    fun.m_crv = this;

    eli::mutil::quad::simpson< double > quad;

    return quad( fun, r0, rmax );
}

// Calculate the integral of a given curve weighted by radius.
// The parameter itself is fraction of the radius.
double Vsp1DCurve::IntegrateCrv_r()
{
    return IntegrateCrv_r( 0 );
}

double Vsp1DCurve::IntegrateCrv_r( double r0 )
{
    double rmin = m_Curve.get_t0();
    double rmax = m_Curve.get_tmax();
    if ( r0 < rmin )
    {
        r0 = rmin;
    }

    crv_r_functor fun;
    fun.m_crv = this;

    eli::mutil::quad::simpson< double > quad;

    return quad( fun, r0, rmax );
}

// Calculate the integral of a given curve weighted by radius squared.
// The parameter itself is fraction of the radius.
double Vsp1DCurve::IntegrateCrv_rsq()
{
    return IntegrateCrv_rsq( 0 );
}

double Vsp1DCurve::IntegrateCrv_rsq( double r0 )
{
    double rmin = m_Curve.get_t0();
    double rmax = m_Curve.get_tmax();
    if ( r0 < rmin )
    {
        r0 = rmin;
    }

    crv_rsq_functor fun;
    fun.m_crv = this;

    eli::mutil::quad::simpson< double > quad;

    return quad( fun, r0, rmax );
}

// Calculate the integral of a given curve weighted by radius cubed.
// The parameter itself is fraction of the radius.
double Vsp1DCurve::IntegrateCrv_rcub()
{
    return IntegrateCrv_rcub( 0 );
}

double Vsp1DCurve::IntegrateCrv_rcub( double r0 )
{
    double rmin = m_Curve.get_t0();
    double rmax = m_Curve.get_tmax();
    if ( r0 < rmin )
    {
        r0 = rmin;
    }

    crv_rcub_functor fun;
    fun.m_crv = this;

    eli::mutil::quad::simpson< double > quad;

    return quad( fun, r0, rmax );
}

double Vsp1DCurve::IntegrateSqrtCrv_Prod( Vsp1DCurve *c )
{
    double rmin = m_Curve.get_t0();
    double rmax = m_Curve.get_tmax();

    crv_sqrt_prod_functor fun;
    fun.m_crv1 = this;
    fun.m_crv2 = c;

    eli::mutil::quad::simpson< double > quad;

    return quad( fun, rmin, rmax );
}

double Vsp1DCurve::GetSegFirstPoint( int i ) const
{
    oned_curve_segment_type c;

    if ( m_Curve.get( c, i ) != oned_piecewise_curve_type::NO_ERRORS )
    {
        printf( "Invalid curve segment\n" );
        assert(false);
    }

    oned_curve_point_type p;
    p = c.get_control_point( 0 );
    return p[0];
}

double Vsp1DCurve::GetSegLastPoint( int i ) const
{
    oned_curve_segment_type c;

    if ( m_Curve.get( c, i ) != oned_piecewise_curve_type::NO_ERRORS )
    {
        printf( "Invalid curve segment\n" );
        assert(false);
    }

    oned_curve_point_type p;
    p = c.get_control_point( c.degree() );
    return p[0];
}

#include <type_traits>
// Guard the rule-of-zero cleanup: a user-declared destructor or copy operation would silently
// suppress the implicit move operations that containers rely on to avoid deep copies.
// MSVC's std::map move operations are not noexcept (sentinel node allocation), so the
// nothrow guarantee cannot hold for types holding Code-Eli piecewise members there --
// vector reallocation copies these types on MSVC and moves them elsewhere.
#if defined(_MSC_VER)
static_assert( std::is_move_constructible< Vsp1DCurve >::value, "Vsp1DCurve must be move constructible" );
static_assert( std::is_move_assignable< Vsp1DCurve >::value, "Vsp1DCurve must be move assignable" );
#else
static_assert( std::is_nothrow_move_constructible< Vsp1DCurve >::value, "Vsp1DCurve must be nothrow move constructible" );
static_assert( std::is_nothrow_move_assignable< Vsp1DCurve >::value, "Vsp1DCurve must be nothrow move assignable" );
#endif
