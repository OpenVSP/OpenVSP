//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Bounding Box  BndBox.h:
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#include "BndBox.h"
#include "VspUtil.h"
#include <cassert>
#include <cmath>
#include <limits>
#include "Mathematics/DistRay3AlignedBox3.h"
#include "Mathematics/Ray.h"
#include "Mathematics/DistLine3AlignedBox3.h"
#include "Mathematics/DistPointAlignedBox.h"

#include <assert.h>

//===== Constructor =====//
BndBox::BndBox()
{
    m_Min.set_xyz( 1.0e12, 1.0e12, 1.0e12 );
    m_Max.set_xyz( -1.0e12, -1.0e12, -1.0e12 );
}

//===== Constructor:   =====//
BndBox::BndBox( const vec3d& min_pnt, const vec3d& max_pnt )
{
    m_Min = min_pnt;
    m_Max = max_pnt;
}

bool operator==( const BndBox& a, const BndBox& b )
{
    if ( a.m_Min == b.m_Min && a.m_Max == b.m_Max )
    {
        return true;
    }
    return false;
}

bool operator!=( const BndBox& a, const BndBox& b )
{
    return !(a == b);
}

//==== Reset Box ====//
void BndBox::Reset()
{
    m_Min.set_xyz( 1.0e12, 1.0e12, 1.0e12 );
    m_Max.set_xyz( -1.0e12, -1.0e12, -1.0e12 );
}

//====== Max[i] = value ======//
void BndBox::SetMax( int ind, double val )
{
    assert( ind >= 0 && ind < 3 );
    m_Max[ind] = val;
}

//====== Min[i] = value ======//
void BndBox::SetMin( int ind, double val )
{
    assert( ind >= 0 && ind < 3 );
    m_Min[ind] = val;
}

//====== f = max[i] ======//
double BndBox::GetMax( int ind ) const
{
    assert( ind >= 0 && ind < 3 );
    return m_Max[ind];
}

//====== f = min[i] ======//
double BndBox::GetMin( int ind ) const
{
    assert( ind >= 0 && ind < 3 );
    return m_Min[ind];
}

//==== Update Bounding Box - vec3d ====//
void BndBox::Update( const vec3d& pnt )
{
    if ( pnt.x() < m_Min[0] )
    {
        m_Min[0] = pnt.x();
    }
    if ( pnt.x() > m_Max[0] )
    {
        m_Max[0] = pnt.x();
    }

    if ( pnt.y() < m_Min[1] )
    {
        m_Min[1] = pnt.y();
    }
    if ( pnt.y() > m_Max[1] )
    {
        m_Max[1] = pnt.y();
    }

    if ( pnt.z() < m_Min[2] )
    {
        m_Min[2] = pnt.z();
    }
    if ( pnt.z() > m_Max[2] )
    {
        m_Max[2] = pnt.z();
    }
}

void BndBox::Update( const std::vector < vec3d > &pntvec )
{
    for ( int i = 0; i < pntvec.size(); i++ )
    {
        Update( pntvec[ i ] );
    }
}

void BndBox::Update( const std::vector < std::vector < vec3d > > &pntvecvec )
{
    for ( int i = 0; i < pntvecvec.size(); i++ )
    {
        Update( pntvecvec[ i ] );
    }
}

void BndBox::Update( const std::vector < std::vector < std::vector < vec3d > > > &pntvecvecvec )
{
    for ( int i = 0; i < pntvecvecvec.size(); i++ )
    {
        Update( pntvecvecvec[ i ] );
    }
}

//==== Update Bounding Box - Bbox ====//
void BndBox::Update( const BndBox& bb )
{
    if ( bb.m_Min[0] < m_Min[0] )
    {
        m_Min[0] = bb.m_Min[0];
    }
    if ( bb.m_Min[1] < m_Min[1] )
    {
        m_Min[1] = bb.m_Min[1];
    }
    if ( bb.m_Min[2] < m_Min[2] )
    {
        m_Min[2] = bb.m_Min[2];
    }

    if ( bb.m_Max[0] > m_Max[0] )
    {
        m_Max[0] = bb.m_Max[0];
    }
    if ( bb.m_Max[1] > m_Max[1] )
    {
        m_Max[1] = bb.m_Max[1];
    }
    if ( bb.m_Max[2] > m_Max[2] )
    {
        m_Max[2] = bb.m_Max[2];
    }
}

void BndBox::Update( const std::vector < BndBox > &bbvec )
{
    for ( int i = 0; i < bbvec.size(); i++ )
    {
        Update( bbvec[i] );
    }
}

//==== Get Diagonal Dist ====//
double BndBox::DiagDist() const
{
    return ( dist( m_Min, m_Max ) );
}

//==== Get Largest Dimension ====//
double BndBox::GetLargestDist() const
{
    double del_x = m_Max[0] - m_Min[0];
    double del_y = m_Max[1] - m_Min[1];
    double del_z = m_Max[2] - m_Min[2];

    if ( del_x > del_y && del_x > del_z )
    {
        return( del_x );
    }
    else if ( del_y > del_z )
    {
        return( del_y );
    }
    else
    {
        return( del_z );
    }
}

//==== Get Smallest Dimension ====//
double BndBox::GetSmallestDist() const
{
    double del_x = m_Max[0] - m_Min[0];
    double del_y = m_Max[1] - m_Min[1];
    double del_z = m_Max[2] - m_Min[2];

    if ( del_x < del_y && del_x < del_z )
    {
        return( del_x );
    }
    else if ( del_y < del_z )
    {
        return( del_y );
    }
    else
    {
        return( del_z );
    }
}

//==== Get Estimated Area ====//
double BndBox::GetEstArea() const
{
    double del_x = m_Max[0] - m_Min[0];
    double del_y = m_Max[1] - m_Min[1];
    double del_z = m_Max[2] - m_Min[2];

    if ( del_x >= del_z && del_y >= del_z )
    {
        return( del_x * del_y );
    }
    else if ( del_x >= del_y && del_z >= del_y )
    {
        return( del_x * del_z );
    }
    else
    {
        return( del_y * del_z );
    }
}


//==== Get Center f Bounding Box ====//
vec3d BndBox::GetCenter() const
{
    return ( ( m_Max + m_Min ) * 0.5 );
}

vec3d  BndBox::GetCornerPnt( int ind ) const
{
    switch ( ind )
    {
    case 0:
        return ( m_Min );
    case 1:
        return ( vec3d ( m_Max[0], m_Min[1], m_Min[2] ) );
    case 2:
        return ( vec3d ( m_Min[0], m_Max[1], m_Min[2] ) );
    case 3:
        return ( vec3d ( m_Max[0], m_Max[1], m_Min[2] ) );
    case 4:
        return ( vec3d ( m_Min[0], m_Min[1], m_Max[2] ) );
    case 5:
        return ( vec3d ( m_Max[0], m_Min[1], m_Max[2] ) );
    case 6:
        return ( vec3d ( m_Min[0], m_Max[1], m_Max[2] ) );

    default:
        return ( m_Max );
    }
    return m_Max;
}

std::vector< vec3d > BndBox::GetCornerPnts() const
{
    std::vector< vec3d > pnt_vec;
    pnt_vec.emplace_back( vec3d( m_Min.x(), m_Min.y(), m_Min.z() ) );
    pnt_vec.emplace_back( vec3d( m_Min.x(), m_Max.y(), m_Min.z() ) );
    pnt_vec.emplace_back( vec3d( m_Max.x(), m_Max.y(), m_Min.z() ) );
    pnt_vec.emplace_back( vec3d( m_Max.x(), m_Min.y(), m_Min.z() ) );
    pnt_vec.emplace_back( vec3d( m_Min.x(), m_Min.y(), m_Max.z() ) );
    pnt_vec.emplace_back( vec3d( m_Min.x(), m_Max.y(), m_Max.z() ) );
    pnt_vec.emplace_back( vec3d( m_Max.x(), m_Max.y(), m_Max.z() ) );
    pnt_vec.emplace_back( vec3d( m_Max.x(), m_Min.y(), m_Max.z() ) );
    return pnt_vec;
}

//==== Expland Bounding Box ====//
void BndBox::Expand( double val )
{
    m_Min = m_Min - vec3d( val, val, val );
    m_Max = m_Max + vec3d( val, val, val );
}

//==== Scale Bounding Box ====//
void BndBox::Scale( const vec3d & scale_xyz )
{
    vec3d center = GetCenter();
    for ( int i = 0 ; i < 3 ; i++ )
    {
        m_Min[i] = center[i] + ( m_Min[i] - center[i] ) * scale_xyz[i];
        m_Max[i] = center[i] + ( m_Max[i] - center[i] ) * scale_xyz[i];
    }
}

//==== Compare Bounding Box ====//
bool BndBox::CheckPnt( double x, double y, double z ) const
{
    if ( x < m_Min[0] )
    {
        return false;
    }
    if ( x > m_Max[0] )
    {
        return false;
    }
    if ( y < m_Min[1] )
    {
        return false;
    }
    if ( y > m_Max[1] )
    {
        return false;
    }
    if ( z < m_Min[2] )
    {
        return false;
    }
    if ( z > m_Max[2] )
    {
        return false;
    }
    return true;
}

bool BndBox::CheckPnt( const vec3d & pnt ) const
{
    return CheckPnt( pnt[0], pnt[1], pnt[2] );
}

//==== Compare Bounding Box ====//
bool Compare( const BndBox& bb1, const BndBox& bb2, double tol )
{
    if ( ( bb2.m_Min[0] - bb1.m_Max[0] ) > tol )
    {
        return false;
    }
    if ( ( bb1.m_Min[0] - bb2.m_Max[0] ) > tol )
    {
        return false;
    }
    if ( ( bb2.m_Min[1] - bb1.m_Max[1] ) > tol )
    {
        return false;
    }
    if ( ( bb1.m_Min[1] - bb2.m_Max[1] ) > tol )
    {
        return false;
    }
    if ( ( bb2.m_Min[2] - bb1.m_Max[2] ) > tol )
    {
        return false;
    }
    if ( ( bb1.m_Min[2] - bb2.m_Max[2] ) > tol )
    {
        return false;
    }
    return true;
}

bool BndBox::IntersectPlane( const vec3d &org, const vec3d &norm )
{
    vec3d dMin, dMax;
    //  Find points at end of diagonal
    //  nearest plane normal
    for ( int idir = 0; idir < 3; idir++ )
    {
        if ( norm[idir] >= 0 )
        {
            dMin[idir] = m_Min[idir];
            dMax[idir] = m_Max[idir];
        }
        else
        {
            dMin[idir] = m_Max[idir];
            dMax[idir] = m_Min[idir];
        }
    }

    //  Check if minimal point on diagonal
    //  is on positive side of plane
    if ( dot( ( dMin - org ), norm ) >= 0 )
    {
        return false;
    }
    else
    {
        return true;
    }
}

// Naive brute foce implementation.  Can likely be optimized substantially.
void BndBox::MinMaxDistPlane( const vec3d &org, const vec3d &norm, double &mind, double &maxd )
{
    vec3d p0 = GetCornerPnt( 0 );

    mind = dist_pnt_2_plane( org, norm, p0 );
    maxd = mind;

    for ( int i = 1; i < 8; i++ )
    {
        double d = dist_pnt_2_plane( org, norm, GetCornerPnt( i ) );

        if ( d < mind )
        {
            mind = d;
        }
        if ( d > maxd )
        {
            maxd = d;
        }
    }
}

void BndBox::MinMaxAnglePlane( const vec3d &org, const vec3d &norm, const vec3d& ptaxis, const vec3d& axis, int ccw, double &mina, double &maxa )
{
    vec3d p0 = GetCornerPnt( 0 );

    vec3d prot;
    mina = angle_pnt_2_plane( org, norm, ptaxis, axis, p0, ccw, prot );
    maxa = mina;

    for ( int i = 1; i < 8; i++ )
    {
        double a = angle_pnt_2_plane( org, norm, ptaxis, axis, GetCornerPnt( i ), ccw, prot );

        if ( a < mina )
        {
            mina = a;
        }
        if ( a > maxa )
        {
            maxa = a;
        }
    }
}

// Returns true if this bounding box could contain a contact angle that improves curr_min_angle.
bool BndBox::MinMaxAngleTriangle( const vec3d &norm, const vec3d &v0, const vec3d &v1, const vec3d &v2, const vec3d &ptaxis, const vec3d &axis, int ccw, double curr_min_angle )
{
    // Rotation preserves z = dot(pt - ptaxis, axis) and r = radial distance from axis.
    // If the z or r ranges of the triangle and box don't overlap, no contact is possible.
    vec3d axis_unit = axis;
    axis_unit.normalize();

    const vec3d tri_verts[3] = { v0, v1, v2 };

    vec3d q0 = tri_verts[0] - ptaxis;
    double z0 = dot( q0, axis_unit );
    double r0 = ( q0 - z0 * axis_unit ).mag();

    double z_tri_min = z0, z_tri_max = z0;
    double r_tri_min = r0, r_tri_max = r0;

    for ( int i = 1; i < 3; i++ )
    {
        vec3d q = tri_verts[i] - ptaxis;
        double z = dot( q, axis_unit );
        double r = ( q - z * axis_unit ).mag();
        if ( z < z_tri_min )
        {
            z_tri_min = z;
        }
        if ( z > z_tri_max )
        {
            z_tri_max = z;
        }
        if ( r < r_tri_min )
        {
            r_tri_min = r;
        }
        if ( r > r_tri_max )
        {
            r_tri_max = r;
        }
    }

    vec3d qb0 = GetCornerPnt( 0 ) - ptaxis;
    double zb0 = dot( qb0, axis_unit );
    double rb0 = ( qb0 - zb0 * axis_unit ).mag();

    double z_box_min = zb0, z_box_max = zb0;
    double r_box_max = rb0;

    for ( int i = 1; i < 8; i++ )
    {
        vec3d q = GetCornerPnt( i ) - ptaxis;
        double z = dot( q, axis_unit );
        double r = ( q - z * axis_unit ).mag();
        if ( z < z_box_min )
        {
            z_box_min = z;
        }
        if ( z > z_box_max )
        {
            z_box_max = z;
        }
        if ( r > r_box_max )
        {
            r_box_max = r;
        }
    }

    double r_box_min;
    MinDistRay( ptaxis, axis_unit, r_box_min );

    if ( z_tri_max < z_box_min || z_tri_min > z_box_max ||
         r_tri_max < r_box_min || r_tri_min > r_box_max )
    {
        return false;
    }

    // Find the minimum contact angle over all 8 bounding box corners and both solutions.
    double mina = std::numeric_limits<double>::quiet_NaN();

    for ( int i = 0; i < 8; i++ )
    {
        vec3d prot1, prot2;
        double theta1, theta2;
        angle_pnt_2_plane_or_nan( v0, norm, ptaxis, axis, GetCornerPnt( i ), ccw, prot1, prot2, theta1, theta2 );

        if ( angle_less( theta1, mina ) )
        {
            mina = theta1;
        }
        if ( angle_less( theta2, mina ) )
        {
            mina = theta2;
        }
    }

    // NaN means no valid bound was computed (e.g. a corner on the rotation axis).
    // Conservatively assume improvement is possible.
    if ( std::isnan( mina ) )
    {
        return true;
    }

    return angle_less( mina, curr_min_angle );
}

// Naive brute foce implementation.  Can likely be optimized substantially.
void BndBox::MaxDistRay( const vec3d &org, const vec3d &norm, double &maxd )
{
    vec3d p0 = GetCornerPnt( 0 );

    maxd = dist_pnt_2_ray( org, norm, p0 );

    for ( int i = 1; i < 8; i++ )
    {
        double d = dist_pnt_2_ray( org, norm, GetCornerPnt( i ) );

        if ( d > maxd )
        {
            maxd = d;
        }
    }
}

void BndBox::MinDistRay( const vec3d &org, const vec3d &norm, double &mind )
{
    gte::DCPQuery < double, gte::Ray3 < double >, gte::AlignedBox3 < double > > dcpq;

    gte::Vector3 < double > inOrigin, inDirection, pmin, pmax;

    for ( int j = 0; j < 3; j++ )
    {
        inOrigin[j] = org.v[j];
        inDirection[j] = norm.v[j];
        pmin[j] = m_Min.v[j];
        pmax[j] = m_Max.v[j];
    }

    gte::Ray3 < double > ray( inOrigin, inDirection );

    gte::AlignedBox3 < double > box( pmin, pmax );

    auto result = dcpq( ray, box );

    mind = result.distance;
}

void BndBox::MinDistPt( const vec3d &org, double &mind )
{
    gte::DCPQuery < double, gte::Vector3 < double >, gte::AlignedBox3 < double > > dcpq;

    gte::Vector3 < double > inPnt, pmin, pmax;

    for ( int j = 0; j < 3; j++ )
    {
        inPnt[j] = org.v[j];
        pmin[j] = m_Min.v[j];
        pmax[j] = m_Max.v[j];
    }

    gte::AlignedBox3 < double > box( pmin, pmax );

    auto result = dcpq( inPnt, box );

    mind = result.distance;
}

//==== Assemble Boundbox Draw Lines ====//
std::vector< vec3d > BndBox::GetBBoxDrawLines() const
{
    static int index[24] = {0, 1, 0, 2, 1, 3, 2, 3, 0, 4, 1, 5,
                            2, 6, 3, 7, 4, 5, 4, 6, 5, 7, 6, 7
                           };

    std::vector< vec3d > lines(24);

    for ( int i = 0 ; i < 24 ; i++ )
    {
        lines[i] = GetCornerPnt( index[i] );
    }
    return lines;
}

bool BndBox::IsEmpty() const
{
    return m_Min.v[0] > m_Max.v[0];
}

void BndBox::Transform( const Matrix4d & mat )
{
    std::vector< vec3d > corners = GetCornerPnts();
    mat.xformvec( corners );
    Reset();
    Update( corners );
}
