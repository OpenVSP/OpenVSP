//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// VspSurf.cpp:
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#include <cmath>

#include <cstdio>
#include <algorithm>
#include <set>
#include <cfloat>
#include <cassert>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <limits>
#include <utility>

#include "VspSurf.h"
#include "StlHelper.h"
#include "Cluster.h"
#include "VspUtil.h"
#include "CADutil.h"

#include <api/dll_iges.h>
#include <api/dll_entity128.h>
#include <api/dll_entity406.h>

#include "eli/geom/surface/piecewise_body_of_revolution_creator.hpp"
#include "eli/geom/surface/piecewise_multicap_surface_creator.hpp"
#include "eli/geom/intersect/find_rst_surface.hpp"
#include "eli/geom/intersect/minimum_distance_surface.hpp"
#include "eli/geom/intersect/distance_angle_surface.hpp"
#include "eli/geom/intersect/intersect_axis_surface.hpp"
#include "eli/geom/intersect/intersect_segment_surface.hpp"

#include "eli/geom/curve/bezier.hpp"
#include "eli/geom/curve/piecewise.hpp"

typedef piecewise_surface_type::index_type surface_index_type;
typedef piecewise_surface_type::point_type surface_point_type;

// Scalar valued surface, used to carry blend weights.
typedef eli::geom::surface::piecewise<eli::geom::surface::bezier, double, 1> oned_piecewise_surface_type;
typedef eli::geom::surface::bezier<double, 1> oned_surface_patch_type;
typedef oned_piecewise_surface_type::point_type oned_surface_point_type;
typedef piecewise_surface_type::rotation_matrix_type surface_rotation_matrix_type;
typedef piecewise_surface_type::bounding_box_type surface_bounding_box_type;

typedef eli::geom::surface::piecewise_general_skinning_surface_creator<double, 3, surface_tolerance_type> general_creator_type;
typedef eli::geom::surface::piecewise_uniform_skinning_surface_creator<double, 3, surface_tolerance_type> uniform_creator_type;
typedef eli::geom::surface::piecewise_multicap_surface_creator<double, 3, surface_tolerance_type> multicap_creator_type;
typedef eli::geom::surface::piecewise_cubic_spline_skinning_surface_creator<double, 3, surface_tolerance_type> spline_creator_type;

// Tolerant ordering for merging skinning joint parameters: joints closer together than
// the tolerance are the same joint.
static bool JointLess( const double &a, const double &b )
{
    surface_tolerance_type tol;
    return tol.approximately_less_than( a, b );
}

typedef piecewise_curve_type::index_type curve_index_type;
typedef piecewise_curve_type::point_type curve_point_type;
typedef piecewise_curve_type::rotation_matrix_type curve_rotation_matrix_type;
typedef piecewise_curve_type::tolerance_type curve_tolerance_type;

typedef eli::geom::curve::piecewise_point_creator<double, 3, curve_tolerance_type> piecewise_point_creator;
typedef eli::geom::curve::piecewise_circle_creator<double, 3, curve_tolerance_type> piecewise_circle_creator;

//===== Constructor  =====//
VspSurf::VspSurf()
{
    m_FlipNormal = false;
    m_MagicVParm = false;
    m_HalfBOR = false;
    m_SurfType = vsp::NORMAL_SURF;
    m_SurfCfdType = vsp::CFD_NORMAL;
    m_ThickSurf = true;
    m_PlateNum = -1;
    m_CFDCapUMin = false;
    m_CFDCapUMax = false;
    m_CFDCutCaps = false;
    m_SkinType = SKIN_NONE;
    m_SkinBlendedFlag = false;

    m_FeaOrientationType = vsp::FEA_ORIENT_OML_U;
    m_FeaOrientation = vec3d();
    m_FeaSymmIndex = -1;

    m_CapFrameFlag = false;
    m_CamberFlag = false;

    m_CloneIndex = -1;

    SetClustering( 1.0, 1.0 );

    m_FoilSurf = nullptr;
    m_LECluster = 1.0;
    m_TECluster = 1.0;
    m_SkinClosedFlag = 0;

    m_UMapMax = -1;
    m_TrimmedUTess = false;

    m_Lmax = 0;

    m_PlanarUWAspect = -1;
}

void VspSurf::CopyNonSurfaceData( const VspSurf & s )
{
    m_FlipNormal = s.m_FlipNormal;
    m_MagicVParm = s.m_MagicVParm;
    m_HalfBOR = s.m_HalfBOR;
    m_SurfType = s.m_SurfType;
    m_SurfCfdType = s.m_SurfCfdType;

    m_FeaOrientationType = s.m_FeaOrientationType;
    m_FeaOrientation = s.m_FeaOrientation;
    m_FeaSymmIndex = s.m_FeaSymmIndex;

    m_CapFrameFlag = s.m_CapFrameFlag;
    m_CapAxis = s.m_CapAxis;
    m_CapUp = s.m_CapUp;

    m_CamberFlag = s.m_CamberFlag;
    m_CamberOrigin = s.m_CamberOrigin;
    m_CamberX = s.m_CamberX;
    m_CamberZ = s.m_CamberZ;

    m_ThickSurf = s.m_ThickSurf;
    m_PlateNum = s.m_PlateNum;
    m_CFDCapUMin = s.m_CFDCapUMin;
    m_CFDCapUMax = s.m_CFDCapUMax;
    m_CFDCutCaps = s.m_CFDCutCaps;
    // Main surface, do not copy.
    // m_Surface

    m_UFeature = s.m_UFeature;
    m_WFeature = s.m_WFeature;

    m_UMapping = s.m_UMapping;
    m_UMapMax = s.m_UMapMax;
    m_TrimmedUTess = s.m_TrimmedUTess;

    m_Lmax = s.m_Lmax;
    m_LCurve = s.m_LCurve;

    m_LECluster = s.m_LECluster;
    m_TECluster = s.m_TECluster;

    //==== Store Skinning Inputs =====//
    m_SkinType = s.m_SkinType;
    m_SkinBlendedFlag = s.m_SkinBlendedFlag;
    m_SkinRibSets = s.m_SkinRibSets;
    m_SkinWs = s.m_SkinWs;
    m_SkinInsets = s.m_SkinInsets;
    m_BodyRevCurve = s.m_BodyRevCurve;
    m_SkinRibVec = s.m_SkinRibVec;
    m_SkinDegreeVec = s.m_SkinDegreeVec;
    m_SkinParmVec = s.m_SkinParmVec;
    m_SkinClosedFlag = s.m_SkinClosedFlag;

    m_CloneIndex = s.m_CloneIndex;
    m_CloneMat = s.m_CloneMat;

    // Pointer, be careful.
    m_FoilSurf = s.m_FoilSurf;

    m_PlanarUWAspect = s.m_PlanarUWAspect;

    // private:
    m_USkip = s.m_USkip;

    m_RootCluster = s.m_RootCluster;
    m_TipCluster = s.m_TipCluster;
}

void VspSurf::SetClustering( const double &le, const double &te )
{
    m_LECluster = le;
    m_TECluster = te;
}

void VspSurf::CopyClustering( const VspSurf &s )
{
    m_LECluster = s.m_LECluster;
    m_TECluster = s.m_TECluster;
}

void VspSurf::SetRootTipClustering( const vector < double > &root, const vector < double > &tip ) const
{
    m_RootCluster = root;
    m_TipCluster = tip;
}

int VspSurf::GetNumSectU() const
{
    return m_Surface.number_u_patches();
}

bool VspSurf::GetUSkip( const int &index ) const
{
    if ( index >= 0 && index < m_USkip.size() )
    {
        return m_USkip[ index ];
    }
    return false;
}

double VspSurf::GetRootCluster( const int &index ) const
{
    if ( index >= 0 && index < m_RootCluster.size() )
    {
        return m_RootCluster[ index ];
    }
    return 1.0;
}

double VspSurf::GetTipCluster( const int &index ) const
{
    if ( index >= 0 && index < m_TipCluster.size() )
    {
        return m_TipCluster[ index ];
    }
    return 1.0;
}

int VspSurf::GetNumSectW() const
{
    return m_Surface.number_v_patches();
}

bool VspSurf::Empty() const
{
    if ( m_Surface.number_u_patches() == 0 || m_Surface.number_v_patches() == 0)
    {
        // Empty surface.
        return true;
    }
    return false;
}

double VspSurf::GetUMax() const
{
  return m_Surface.get_umax();
}

double VspSurf::GetWMax() const
{
  return m_Surface.get_vmax();
}

void VspSurf::ReverseUDirection()
{
    m_Surface.reverse_u();
}

void VspSurf::ReverseWDirection()
{
    m_Surface.reverse_v();
}

//==== Flip U/W Directions =====//
void VspSurf::SwapUWDirections()
{
    m_Surface.swap_uv();
}

//==== Transform Control Points =====//
void VspSurf::Transform( const Matrix4d & mat )
{
    surface_rotation_matrix_type rmat;
    const double *mmat( mat.const_data() );
    surface_point_type trans;

    rmat << mmat[0], mmat[4], mmat[8],
         mmat[1], mmat[5], mmat[9],
         mmat[2], mmat[6], mmat[10];
    trans << mmat[12], mmat[13], mmat[14];

    m_Surface.rotate( rmat );
    m_Surface.translate( trans );

    // The ribs the surface was skinned from move with it, so it can be skinned again from them where it is.
    piecewise_curve_type::rotation_matrix_type crot;
    crot << mmat[0], mmat[4], mmat[8],
         mmat[1], mmat[5], mmat[9],
         mmat[2], mmat[6], mmat[10];
    piecewise_curve_type::point_type ctrans;
    ctrans << mmat[12], mmat[13], mmat[14];
    for ( int i = 0; i < ( int )m_SkinRibVec.size(); i++ )
    {
        rib_data_type & rib = m_SkinRibVec[i];
        piecewise_curve_type c;
        if ( rib.use_f() )
        {
            c = rib.get_f();
            c.rotate( crot );
            c.translate( ctrans );
            rib.set_f( c );
        }
        if ( rib.use_left_fp() )
        {
            c = rib.get_left_fp();
            c.rotate( crot );
            rib.set_left_fp( c );
        }
        if ( rib.use_right_fp() )
        {
            c = rib.get_right_fp();
            c.rotate( crot );
            rib.set_right_fp( c );
        }
        if ( rib.use_left_fpp() )
        {
            c = rib.get_left_fpp();
            c.rotate( crot );
            rib.set_left_fpp( c );
        }
        if ( rib.use_right_fpp() )
        {
            c = rib.get_right_fpp();
            c.rotate( crot );
            rib.set_right_fpp( c );
        }
    }

    m_FeaOrientation = mat.xformnorm( m_FeaOrientation );

    m_CapAxis = mat.xformnorm( m_CapAxis );
    m_CapUp = mat.xformnorm( m_CapUp );
    m_CamberOrigin = mat.xform( m_CamberOrigin );
}

void VspSurf::SetCamber( const vec3d &origin, const vector < double > &x, const vector < double > &z )
{
    m_CamberFlag = !x.empty() && z.size() == x.size();
    m_CamberOrigin = origin;
    m_CamberX = x;
    m_CamberZ = z;
}

// The value of vals at d, linear between stations xs, which increase, and as at the first or last beyond them.
double VspSurf::CamberInterp( const vector < double > &xs, const vector < double > &vals, double d )
{
    int n = xs.size();
    if ( d <= xs[0] )
    {
        return vals[0];
    }
    for ( int i = 1; i < n; i++ )
    {
        if ( d <= xs[i] )
        {
            double dx = xs[i] - xs[i - 1];
            if ( dx <= 0.0 )
            {
                return vals[i];
            }
            return vals[i - 1] + ( vals[i] - vals[i - 1] ) * ( d - xs[i - 1] ) / dx;
        }
    }
    return vals[n - 1];
}

// Each control point moves.  Where a patch lies between two stations the camber is a linear map, and a Bezier
// patch moves exactly with its control points under one; so each station should fall on a joint across the
// surface, where its cross sections and the cap's end are.
void VspSurf::ApplyCamber()
{
    if ( !m_CamberFlag || !m_CapFrameFlag )
    {
        return;
    }

    vec3d axis = m_CapAxis;
    axis.normalize();
    vec3d up = m_CapUp - axis * dot( axis, m_CapUp );
    up.normalize();

    for ( int iu = 0; iu < ( int )m_Surface.number_u_patches(); iu++ )
    {
        for ( int iv = 0; iv < ( int )m_Surface.number_v_patches(); iv++ )
        {
            piecewise_surface_type::surface_type patch;
            m_Surface.get( patch, iu, iv );
            for ( int i = 0; i <= ( int )patch.degree_u(); i++ )
            {
                for ( int j = 0; j <= ( int )patch.degree_v(); j++ )
                {
                    surface_point_type cp = patch.get_control_point( i, j );
                    vec3d p( cp.x(), cp.y(), cp.z() );
                    vec3d r = p - m_CamberOrigin;
                    double z = CamberInterp( m_CamberX, m_CamberZ, dot( r, axis ) );
                    p = p + up * z;
                    cp << p.x(), p.y(), p.z();
                    patch.set_control_point( cp, i, j );
                }
            }
            m_Surface.set( patch, iu, iv );
        }
    }
}

void VspSurf::GetBoundingBox( BndBox &bb ) const
{
    surface_bounding_box_type bbx;
    vec3d v3min, v3max;

    m_Surface.get_bounding_box( bbx );
    v3min.set_xyz( bbx.get_min().x(), bbx.get_min().y(), bbx.get_min().z() );
    v3max.set_xyz( bbx.get_max().x(), bbx.get_max().y(), bbx.get_max().z() );
    bb.Reset();
    bb.Update( v3min );
    bb.Update( v3max );
}

// The bound comes from the control points of the difference between the two, which enclose it.
// Both are first split and raised to a common structure, so it is found whether or not they
// shared one to begin with.
bool VspSurf::Compare( const VspSurf & other, double & bound ) const
{
    piecewise_surface_type a( m_Surface );
    piecewise_surface_type b( other.m_Surface );

    vector< double > au, aw, bu, bw;
    a.get_pmap_uv( au, aw );
    b.get_pmap_uv( bu, bw );

    // A surface with no patches matches only another with none.
    if ( au.empty() || aw.empty() || bu.empty() || bw.empty() )
    {
        if ( au.empty() == bu.empty() && aw.empty() == bw.empty() )
        {
            bound = 0.0;
            return true;
        }
        bound = -1.0;
        return false;
    }

    double utol = 1e-12 * std::max( 1.0, std::abs( au.back() - au.front() ) );
    double wtol = 1e-12 * std::max( 1.0, std::abs( aw.back() - aw.front() ) );

    if ( std::abs( au.front() - bu.front() ) > utol || std::abs( au.back() - bu.back() ) > utol ||
         std::abs( aw.front() - bw.front() ) > wtol || std::abs( aw.back() - bw.back() ) > wtol )
    {
        bound = -1.0;
        return false;
    }

    vector< piecewise_surface_type::index_type > adu, adw, bdu, bdw;
    a.degree_u( adu );
    a.degree_v( adw );
    b.degree_u( bdu );
    b.degree_v( bdw );

    bool same = au.size() == bu.size() && aw.size() == bw.size() && adu == bdu && adw == bdw;
    for ( int i = 0; same && i < ( int )au.size(); i++ )
    {
        same = std::abs( au[i] - bu[i] ) <= utol;
    }
    for ( int i = 0; same && i < ( int )aw.size(); i++ )
    {
        same = std::abs( aw[i] - bw[i] ) <= wtol;
    }

    // Surfaces whose parameterizations cannot be brought to the same patches cannot be differenced.
    if ( piecewise_surface_type::parm_match_u( a, b ) != piecewise_surface_type::NO_ERRORS ||
         piecewise_surface_type::parm_match_v( a, b ) != piecewise_surface_type::NO_ERRORS )
    {
        bound = -1.0;
        return false;
    }
    piecewise_surface_type::order_match_u( a, b );
    piecewise_surface_type::order_match_v( a, b );

    piecewise_surface_type diff;
    diff.scaledsum( 1.0, a, -1.0, b );

    // No point of the difference lies farther from the origin than its box's farthest corner.
    surface_bounding_box_type bb;
    diff.get_bounding_box( bb );
    double x = std::max( std::abs( bb.get_min().x() ), std::abs( bb.get_max().x() ) );
    double y = std::max( std::abs( bb.get_min().y() ), std::abs( bb.get_max().y() ) );
    double z = std::max( std::abs( bb.get_min().z() ), std::abs( bb.get_max().z() ) );
    bound = sqrt( x * x + y * y + z * z );

    return same;
}

void VspSurf::GetLimitedBoundingBox( BndBox &bb, const double &U0, const double &Uf, const double &W0, const double &Wf )
{
    surface_bounding_box_type bbx;
    vec3d v3min, v3max;

    m_Surface.get_bounding_box( bbx, U0, Uf, W0, Wf );
    v3min.set_xyz( bbx.get_min().x(), bbx.get_min().y(), bbx.get_min().z() );
    v3max.set_xyz( bbx.get_max().x(), bbx.get_max().y(), bbx.get_max().z() );
    bb.Reset();
    bb.Update( v3min );
    bb.Update( v3max );
}

bool VspSurf::IsClosedU() const
{
    return m_Surface.closed_u();
}

bool VspSurf::IsClosedW() const
{
    return m_Surface.closed_v();
}

double VspSurf::FindNearest( double &u, double &w, const vec3d &pt ) const
{
    double dist;
    surface_point_type p;
    p << pt.x(), pt.y(), pt.z();

    dist = eli::geom::intersect::minimum_distance( u, w, m_Surface, p );

    return dist;
}

double VspSurf::FindNearest( double &u, double &w, const vec3d &pt, const double &u0, const double &w0 ) const
{
    double dist;
    surface_point_type p;
    p << pt.x(), pt.y(), pt.z();

    double u0in = u0;
    double w0in = w0;

    u0in = std::clamp( u0in, 0.0, GetUMax() );
    w0in = std::clamp( w0in, 0.0, GetWMax() );

    dist = eli::geom::intersect::minimum_distance( u, w, m_Surface, p, u0in, w0in );

    return dist;
}

double VspSurf::FindNearest01( double &u, double &w, const vec3d &pt ) const
{
    double dist;

    dist = FindNearest( u, w, pt );

    u = u / GetUMax();
    w = w / GetWMax();

    return dist;
}

// Find a normal near a parameter where the surface has none.
//
// A zero normal means the patch at that parameter has no area of its own.  OpenVSP builds such
// patches deliberately -- zero width strips at a leading or trailing edge, so those edges have an
// exact parameter value, and collapsed pieces of an end cap -- and on one of them Su is parallel
// to Sv everywhere, not merely at a point.  The cross product vanishes across the whole region, so
// no expansion about the point can recover anything and the answer has to come from off it.
//
// The nearest surface that has a normal is usually the one to take, and searching outwards and
// stopping at the first hit says that.  What it does not say is that some of those neighbours are
// across a crease.  A zero width strip at a sharp leading edge has a different surface either
// side, so a search that steps through it comes back with a normal from the wrong side -- and at
// a leading edge that is very nearly the negative of the right one.
//
// So the direction the caller asks for is tried, and both directions along the other parameter,
// but stepping the other way along the caller's parameter is a last resort, taken only when
// nothing else has a normal at any distance.  That is the one step that can cross the strip the
// point is sitting on the edge of.
//
// Traced on NormalVecTest2, whose extended trailing edge rounded tip cap is degenerate over
// u in [2.0, 2.4] along v = 1.996: the surface either side in u has the normal (-0.866, 0.5, 0),
// the leading edge strip is 0.008 of V away while the live surface is 0.1 of U away, and taking
// the nearer one returned (0.866, -0.5, 0) -- inverted.
bool VspSurf::FindNearbyNorm( double u, double v, double du, double dv, vec3d &norm ) const
{
    double umax = GetUMax();
    double wmax = GetWMax();

    // Two passes.  The second holds the one direction that can cross a crease.
    for ( int pass = 0; pass < 2; pass++ )
    {
        // Start far finer than any strip OpenVSP builds and grow until the surface turns up, out
        // to the whole parameter range.  A quarter of it is not enough: a wing tip cap whose
        // leading edge has been closed off has S_u zero over a two dimensional region, not a
        // strip.  Doubling rather than quadrupling, so that among the directions tried together
        // the one that turns up first is really the nearer.
        for ( double s = 1.0e-6; s <= 1.0; s *= 2.0 )
        {
            double try_du[3], try_dv[3];
            int ntry;

            if ( pass == 0 )
            {
                try_du[0] = 0.0;  try_dv[0] = dv;
                try_du[1] = du;   try_dv[1] = 0.0;
                try_du[2] = -du;  try_dv[2] = 0.0;
                ntry = 3;
            }
            else
            {
                try_du[0] = 0.0;  try_dv[0] = -dv;
                ntry = 1;
            }

            for ( int k = 0; k < ntry; k++ )
            {
                double un = u + s * try_du[k] * umax;
                double vn = v + s * try_dv[k] * wmax;

                if ( un < 0.0 )
                {
                    un = 0.0;
                }
                if ( un > umax )
                {
                    un = umax;
                }
                if ( vn < 0.0 )
                {
                    vn = 0.0;
                }
                if ( vn > wmax )
                {
                    vn = wmax;
                }

                // The raw surface normal, not CompNorm.  CompNorm applies m_FlipNormal, and so
                // does Tesselate to whatever this returns -- flipping it twice leaves it pointing
                // exactly backwards on any surface that is flipped.  The grid this stands in for
                // is unflipped too, so this has to match it.
                surface_point_type sp( m_Surface.normal( un, vn ) );
                vec3d n( sp.x(), sp.y(), sp.z() );

                if ( n.mag() > 1.0e-6 )
                {
                    n.normalize();
                    norm = n;
                    return true;
                }
            }
        }
    }

    return false;
}
double VspSurf::FindNearest01( double &u, double &w, const vec3d &pt, const double &u0, const double &w0 ) const
{
    double dist;

    dist = FindNearest( u, w, pt, u0 * GetUMax(), w0 * GetWMax() );

    u = u / GetUMax();
    w = w / GetWMax();

    return dist;
}

void VspSurf::FindDistanceAngle( double &u, double &w, const vec3d &pt, const vec3d &dir, const double &d, const double &theta, const double &u0, const double &w0 ) const
{
    surface_point_type p, dr;
    p << pt.x(), pt.y(), pt.z();
    dr << dir.x(), dir.y(), dir.z();

    double dot = cos( theta );

    double wllim, wulim;
    if ( w0 < 2.0 )
    {
        wllim = 0.0 + TMAGIC;
        wulim = 2.0 - TMAGIC;
    }
    else
    {
        wllim = 2.0 + TMAGIC;
        wulim = 4.0 - TMAGIC;
    }

    double wguess = w0;
    if ( wguess <= wllim )
    {
        wguess = wllim + 1e-6;
    }
    else if ( wguess >= wulim )
    {
        wguess = wulim - 1e-6;
    }

    double umin = m_Surface.get_u0();
    double umax = m_Surface.get_umax();
    double uguess = u0;
    if ( uguess <= umin )
    {
        uguess = umin + 1e-6;
    }
    else if ( uguess >= umax )
    {
        uguess = umax - 1e-6;
    }

    int retval;
    eli::geom::intersect::distance_angle( u, w, m_Surface, p, dr, d*d, dot, uguess, wguess, wllim, wulim, retval );
}

void VspSurf::GuessDistanceAngle( double &du, double &dw, const vec3d &udir, const vec3d & wdir, const double &d, const double &theta ) const
{
    if ( udir.mag() < 1e-6 )
    {
        dw = d / wdir.mag();
        du = 0;
    }
    else
    {
        double k = dot( wdir, udir ) / dot( udir, udir );
        vec3d wproju = udir * k;
        vec3d ndir = wdir - wproju;

        double dn = sin ( theta ) / ndir.mag();
        dw = d * dn;

        du = d * ( cos( theta ) / udir.mag() - k * dn );
    }
}

double VspSurf::FindRST( const vec3d & pt, const double &r0, const double &s0, const double &t0, double &r, double &s, double &t ) const
{
    surface_point_type p0;
    p0 << pt.x(), pt.y(), pt.z();
    surface_index_type ret;
    double dist = eli::geom::intersect::find_rst( r, s, t, m_Surface, p0, r0, s0, t0, ret );
    return dist;
}

double VspSurf::FindRST( const vec3d & pt, double &r, double &s, double &t ) const
{
    surface_point_type p0;
    p0 << pt.x(), pt.y(), pt.z();
    surface_index_type ret;
    double dist = eli::geom::intersect::find_rst( r, s, t, m_Surface, p0, ret );
    return dist;
}

void VspSurf::FindRST( const vector < vec3d > & pt, vector < double > &r, vector < double > &s, vector < double > &t, vector < double > &d  ) const
{
    int n = pt.size();
    vector <surface_point_type> pts( n );
    vector <surface_index_type> ret(n);

    for ( int i = 0; i < n; i++ )
    {
        pts[i] << pt[i].x(), pt[i].y(), pt[i].z();
    }
    eli::geom::intersect::find_rst( r, s, t, d, m_Surface, pts, ret );
}

void VspSurf::ConvertRSTtoLMN( const double &r, const double &s, const double &t, double &l_out, double &m_out, double &n_out ) const
{
    l_out = m_LCurve.CompPnt( r );
    Vsp1DCurve mcurve;
    BuildMCurve( r, mcurve );
    m_out = mcurve.CompPnt( s );
    n_out = t;
}

void VspSurf::ConvertRtoL( const double &r, double &l_out ) const
{
    l_out = m_LCurve.CompPnt( r );
}

void VspSurf::ConvertLMNtoRST( const double &l, const double &m, const double &n, double &r_out, double &s_out, double &t_out ) const
{
    r_out = m_LCurve.Invert( l );
    Vsp1DCurve mcurve;
    BuildMCurve( r_out, mcurve );
    s_out = mcurve.Invert( m );
    t_out = n;
}

void VspSurf::ConvertLtoR( const double &l, double &r_out) const
{
    r_out = m_LCurve.Invert( l );
}

double VspSurf::ProjectPt( const vec3d &inpt, const int &idir, double &u_out, double &w_out ) const
{
    surface_point_type p, p0;
    p0 << inpt.x(), inpt.y(), inpt.z();

    double idist = eli::geom::intersect::intersect( u_out, w_out, p, m_Surface, p0, idir );

    return idist;
}

double VspSurf::ProjectPt( const vec3d &inpt, const int &idir, const double &u0, const double &w0, double &u_out, double &w_out ) const
{
    surface_point_type p, p0;
    p0 << inpt.x(), inpt.y(), inpt.z();

    double idist = eli::geom::intersect::intersect( u_out, w_out, p, m_Surface, p0, idir, u0, w0 );

    return idist;
}

double VspSurf::ProjectPt01( const vec3d &inpt, const int &idir, double &u_out, double &w_out) const
{
    double idist = ProjectPt( inpt, idir, u_out, w_out );

    // A miss leaves u_out and w_out at -1.
    if ( idist >= 0 )
    {
        u_out = u_out / GetUMax();
        w_out = w_out / GetWMax();
    }

    return idist;
}

double VspSurf::ProjectPt01( const vec3d &inpt, const int &idir, const double &u0, const double &w0, double &u_out, double &w_out ) const
{
    double idist = ProjectPt( inpt, idir, u0 * GetUMax(), w0 * GetWMax(), u_out, w_out );

    // A miss leaves u_out and w_out at -1.
    if ( idist >= 0 )
    {
        u_out = u_out / GetUMax();
        w_out = w_out / GetWMax();
    }

    return idist;
}

bool VspSurf::IsInside( const vec3d &pt ) const
{
    surface_point_type p;
    p << pt.x(), pt.y(), pt.z();

    return eli::geom::intersect::inside( m_Surface, p );
}

void VspSurf::GetUConstCurve( VspCurve &c, const double &u ) const
{
    piecewise_curve_type pwc;

    double uin = u;
    uin = std::clamp( uin, 0.0, GetUMax() );

    m_Surface.get_uconst_curve(pwc, uin);
    c.SetCurve(pwc);
}

void VspSurf::GetWConstCurve( VspCurve &c, const double &w ) const
{
    piecewise_curve_type pwc;

    double win = w;
    win = std::clamp( win, 0.0, GetWMax() );

    m_Surface.get_vconst_curve(pwc, win);
    c.SetCurve(pwc);
}

void VspSurf::GetU01ConstCurve( VspCurve &c, const double &u01 ) const
{
    GetUConstCurve( c, u01 * GetUMax() );
}

void VspSurf::GetW01ConstCurve( VspCurve &c, const double &w01 ) const
{
    GetWConstCurve( c, w01 * GetWMax() );
}

//===== Compute a Relative Rotation Transformation Matrix from Component's
//      Coordinate System to a Surface Coordinate System ====//
Matrix4d VspSurf::CompRotCoordSys( double u, double w ) const
{
    double tol = 1e-10;

    Matrix4d retMat; // Return Matrix

    double uprm = m_UMapping.Invert( u * m_UMapMax ) / GetUMax();

    uprm = std::clamp( uprm, 0.0 + tol, 1.0 - tol );
    w = std::clamp( w, 0.0 + tol, 1.0 - tol );

    // Get du and norm, cross them to get the last orthonormal vector
    vec3d du = CompTanU01( uprm, w );
    du.normalize();
    vec3d norm = CompNorm01( uprm, w ); // use CompNorm01 since normals now face outward
    norm.normalize();

    if ( m_MagicVParm ) // Surfs with magic parameter treatment (wings) have added chances to degenerate
    {
        double tmagic01 = TMAGIC / GetWMax();

        if ( du.mag() < tol ) // Zero direction vector
        {
            if ( w <= tmagic01 ) // Near TE lower
            {
                du = CompTanU01( uprm, tmagic01 + tol );
                du.normalize();
            }

            if ( w >= ( 0.5 - tmagic01 ) && w <= ( 0.5 + tmagic01 ) ) // Near leading edge
            {
                du = CompTanU01( uprm, 0.5 + tmagic01 + tol );
                du.normalize();
            }

            if ( w >= ( 1.0 - tmagic01 ) ) // Near TE upper
            {
                du = CompTanU01( uprm, 1.0 - ( tmagic01 + tol ) );
                du.normalize();
            }
        }

        if ( norm.mag() < tol ) // Zero normal vector
        {
            if ( w <= tmagic01 ) // Near TE lower
            {
                norm = CompNorm01( uprm, tmagic01 + tol );
                norm.normalize();
            }

            if ( w >= ( 0.5 - tmagic01 ) && w <= ( 0.5 + tmagic01 ) ) // Near leading edge
            {
                norm = CompNorm01( uprm, 0.5 + tmagic01 + tol );
                norm.normalize();
            }

            if ( w >= ( 1.0 - tmagic01 ) ) // Near TE upper
            {
                norm = CompNorm01( uprm, 1.0 - ( tmagic01 + tol ) );
                norm.normalize();
            }
        }
    }

    vec3d dw = cross( norm, du );
    dw.normalize();

    // Place axes in as cols of Rot mat
    retMat.setBasis( du, dw, norm );
    return retMat;
}

//===== Compute a Relative Translation Transformation Matrix from Component's
//      Coordinate System to a Surface Coordinate System ====//
Matrix4d VspSurf::CompTransCoordSys( const double &u, const double &w ) const
{
    Matrix4d retMat; // Return Matrix

    double uprm = m_UMapping.Invert( u * m_UMapMax ) / GetUMax();

    // A surface trimmed by an engine model can be shorter than its mapping; stay on the surface.
    uprm = std::clamp( uprm, 0.0, 1.0 );

    // Get x,y,z location of u,w coordinate and place in translation matrix
    vec3d cartCoords = CompPnt01( uprm, w );
    retMat.translatef( cartCoords.x(), cartCoords.y(), cartCoords.z() );
    return retMat;
}

Matrix4d VspSurf::CompRotCoordSysRST( double r, double s, double t ) const
{
    double tol = 1e-10;

    Matrix4d retMat; // Return Matrix

    double rprm = m_UMapping.Invert( r * m_UMapMax ) / GetUMax();

    rprm = std::clamp( rprm, 0.0 + tol, 1.0 - tol );
    s = std::clamp( s, 0.0 + tol, 1.0 - tol );
    t = std::clamp( t, 0.0 + tol, 1.0 - tol );

    vec3d dr = CompTanR( rprm, s, t );
    vec3d ds = CompTanS( rprm, s, t );
    vec3d dt = CompTanT( rprm, s, t );

    dr.normalize();
    ds.normalize();
    dt.normalize();

    vec3d norm = cross( dr, ds );
    if ( norm.mag() < tol )
    {
        norm = dt;
    }
    norm.normalize();

    vec3d d2 = cross( norm, dr );
    if ( d2.mag() < tol )
    {
        d2 = ds;
    }
    d2.normalize();

    // Place axes in as cols of Rot mat
    retMat.setBasis( dr, d2, norm );
    return retMat;
}

Matrix4d VspSurf::CompTransCoordSysRST( const double &r, const double &s, const double &t ) const
{
    Matrix4d retMat; // Return Matrix

    double rprm = m_UMapping.Invert( r * m_UMapMax ) / GetUMax();

    // A surface trimmed by an engine model can be shorter than its mapping; stay on the surface.
    rprm = std::clamp( rprm, 0.0, 1.0 );

    // Get x,y,z location of r, s, t coordinate and place in translation matrix
    vec3d cartCoords = CompPntRST( rprm, s, t );
    retMat.translatef( cartCoords.x(), cartCoords.y(), cartCoords.z() );
    return retMat;
}

Matrix4d VspSurf::CompRotCoordSysLMN( const double &l, const double &m, const double &n ) const
{
    double r, s, t;
    ConvertLMNtoRST( l, m, n, r, s, t );
    return CompRotCoordSysRST( r, s, t );
}

Matrix4d VspSurf::CompTransCoordSysLMN( const double &l, const double &m, const double &n ) const
{
    double r, s, t;
    ConvertLMNtoRST( l, m, n, r, s, t );
    return CompTransCoordSysRST( r, s, t );
}

// Let go of what a previous blend left here.  CopyNonSurfaceData copies these to every
// symmetry image on every update, so a body that was briefly blended would otherwise carry
// and re-copy its old rib sets for the rest of the session -- unread, because the flag
// guards every use, which is the sort of thing that stays true until it does not.  Every
// routine that gives this surface a shape some other way calls it.
void VspSurf::ClearBlendData()
{
    m_SkinBlendedFlag = false;
    m_SkinRibSets.clear();
    m_SkinWs.clear();
    m_SkinInsets.clear();
}

void VspSurf::CreateBodyRevolution( const VspCurve &input_crv, bool match_uparm, int iaxis )
{
    eli::geom::surface::create_body_of_revolution( m_Surface, input_crv.GetCurve(), iaxis, true, match_uparm );

    ResetFlipNormal();
    ResetUSkip();

    //==== Store Skinning Data ====//
    ClearBlendData();
    m_SkinType = SKIN_BODY_REV;
    m_BodyRevCurve = input_crv;
}

void VspSurf::CreateDisk( double dia, int ix, int iy )
{
    vector< VspCurve > crv_vec(2);

    crv_vec[0].MakePoint();

    piecewise_curve_type c;
    curve_point_type origin;
    origin << 0, 0, 0;

    piecewise_circle_creator pcc( 4 );
    curve_point_type start, xdir, ydir;

    xdir = origin;
    ydir = origin;

    xdir( ix ) = 1.0;
    ydir( iy ) = 1.0;

    // set circle params, make sure that entire curve goes from 0 to 4
    pcc.set_origin( origin );
    pcc.set_radius( dia / 2.0 );
    pcc.set_xy_directions( xdir, ydir );
    pcc.set_t0( 0 );
    pcc.set_segment_dt( 1, 0 );
    pcc.set_segment_dt( 1, 1 );
    pcc.set_segment_dt( 1, 2 );
    pcc.set_segment_dt( 1, 3 );

    if ( !pcc.create( c ) )
    {
        std::cerr << "Failed to create circle for disk. " << __LINE__ << std::endl;
    }
    else
    {
        c.reverse();
        crv_vec[1].SetCurve( c );
    }

    SkinC0( crv_vec, false );
}

void VspSurf::CreatePlane( double xmin, double xmax, double ymin, double ymax )
{
    surface_patch_type patch;
    patch.resize( 1, 1 );

    curve_point_type p0, p1, p2, p3;
    p0 << xmin, ymin, 0;
    p1 << xmax, ymin, 0;
    p2 << xmin, ymax, 0;
    p3 << xmax, ymax, 0;

    patch.set_control_point( p0, 0, 0 );
    patch.set_control_point( p1, 1, 0 );
    patch.set_control_point( p2, 0, 1 );
    patch.set_control_point( p3, 1, 1 );

    m_Surface.init_uv( 1, 1 );
    m_Surface.set( patch, 0, 0 );
}

// A grid of bicubic patches from their control points, cpts[i][j] with i along u and j along w,
// 3 nu + 1 by 3 nw + 1; neighbouring patches share the points on their common edge.
void VspSurf::CreateBicubic( const vector < vector < vec3d > > &cpts )
{
    int nu = ( (int)cpts.size() - 1 ) / 3;
    int nw = ( (int)cpts[0].size() - 1 ) / 3;

    m_Surface.clear();
    m_Surface.init_uv( nu, nw );

    for ( int iu = 0; iu < nu; iu++ )
    {
        for ( int iw = 0; iw < nw; iw++ )
        {
            surface_patch_type patch( 3, 3 );

            for ( int i = 0; i < 4; i++ )
            {
                for ( int j = 0; j < 4; j++ )
                {
                    threed_point_type p;
                    cpts[ 3 * iu + i ][ 3 * iw + j ].get_pnt( p );
                    patch.set_control_point( p, i, j );
                }
            }

            m_Surface.set( patch, iu, iw );
        }
    }
}

// Simplifed skinning for when curves and derivatives are known at patches.
void VspSurf::BuildCubic( const vector<rib_data_type> &ribs, const vector < double > &param )
{
    int nribs = ribs.size();
    int nuseg = nribs - 1;

    std::vector < double > joints;
    for ( int i = 0; i < nribs; i++ )
    {
        std::vector < double > rjoints, jts_out;
        ribs[i].get_joints( std::back_inserter( rjoints ) );

        std::set_union( joints.begin(), joints.end(), rjoints.begin(), rjoints.end(), std::back_inserter(jts_out) );
        std::swap(joints, jts_out);
    }

    vector < piecewise_curve_type > fvec( nribs );
    vector < piecewise_curve_type > fpvec( nribs );
    for ( int i = 0; i < nribs; i++ )
    {
        fvec[i] = ribs[i].get_f();
        if ( i == 0 )
        {
            piecewise_curve_type fpl;
            ribs[i].get_fp( fpl, fpvec[i] );
        }
        else
        {
            piecewise_curve_type fpr;
            ribs[i].get_fp( fpvec[i], fpr );
        }

        for ( int j = 0; j < joints.size(); j++ )
        {
            fvec[i].split( joints[j] );
            fpvec[i].split( joints[j] );
        }
    }

    int nvseg = joints.size() - 1;

    m_Surface.clear();
    m_Surface.init_uv( param, joints );

    for ( int iu = 0; iu < nuseg; iu++ )
    {
        double du = param[iu + 1] - param[iu];
        for ( int iv = 0; iv < nvseg; iv++ )
        {
            surface_patch_type s( 3, 3 );

            curve_segment_type p0c, m0c, m1c, p1c;
            fvec[ iu ].get( p0c, iv );
            fpvec[ iu ].get( m0c, iv );
            fpvec[ iu + 1 ].get( m1c, iv );
            fvec[ iu + 1 ].get( p1c, iv );

            for ( int j = 0; j < 4; j++ )
            {
                curve_point_type cp[ 4 ];

                const curve_point_type &p0 = p0c.get_control_point( j );
                const curve_point_type &p1 = p1c.get_control_point( j );
                const curve_point_type &m0 = m0c.get_control_point( j );
                const curve_point_type &m1 = m1c.get_control_point( j );

                cp[ 0 ] = p0;
                cp[ 1 ] = p0 + ( du * m0 / 3.0 );
                cp[ 2 ] = p1 - ( du * m1 / 3.0 );
                cp[ 3 ] = p1;

                for ( int i = 0; i < 4; i++ )
                {
                    s.set_control_point( cp[ i ], i, j );
                }
            }
            m_Surface.set( s, iu, iv );
        }
    }
}

void VspSurf::SkinRibs( const vector<rib_data_type> &ribs, const vector < int > &degree, const vector < double > & param, bool closed_flag )
{
    general_creator_type gc;
    surface_index_type nrib, i;

    nrib = ribs.size();

    if ( nrib == 1 )
    {
        SkinOneRib( ribs, degree, param, closed_flag );
        return;
    }

    std::vector<typename general_creator_type::index_type> max_degree( nrib - 1, 0 );

    assert( degree.size() == nrib - 1 );
    for( i = 0; i < nrib - 1; i++ )
    {
        max_degree[i] = degree[i];
    }

    // create surface
    bool setcond = gc.set_conditions(ribs, max_degree, closed_flag);
    assert( setcond );

    if ( !setcond )
    {
        printf( "Failure in SkinRibs set_conditions\n" );
        return;
    }

    // set the delta u for each surface segment
    gc.set_u0( param[0] );
    for ( i = 0; i < gc.get_number_u_segments(); ++i )
    {
        gc.set_segment_du( param[i + 1] - param[i], i );
    }

    m_Surface.clear();
    bool creat = gc.create( m_Surface );

    if ( !creat )
    {
        printf( "Failure in SkinRibs create\n" );
        return;
    }

    ResetFlipNormal();
    ResetUSkip();

    //==== Store Skinning Data ====//
    m_SkinType = SKIN_RIBS;

    ClearBlendData();

    m_SkinRibVec = ribs;
    m_SkinDegreeVec = degree;
    m_SkinParmVec = param;
    m_SkinClosedFlag = closed_flag;

}

void VspSurf::SkinRibs( const vector<rib_data_type> &ribs, const vector < double > & param, bool closed_flag )
{
    surface_index_type nrib;
    nrib = ribs.size();
    vector< int > degree( nrib - 1, 0 );
    SkinRibs( ribs, degree, param, closed_flag );
}

void VspSurf::SkinRibs( const vector<rib_data_type> &ribs, const vector < int > &degree, bool closed_flag )
{
    surface_index_type nrib;
    nrib = ribs.size();
    vector< double > param( nrib );
    for ( int i = 0; i < nrib; i++ )
    {
        param[i] = 1.0 * i;
    }
    SkinRibs( ribs, degree, param, closed_flag );
}

//==== Interpolate A Set Of Points =====//
void VspSurf::SkinRibs( const vector<rib_data_type> &ribs, bool closed_flag )
{
    surface_index_type nrib;
    nrib = ribs.size();
    vector< int > degree( nrib - 1, 0 );
    SkinRibs( ribs, degree, closed_flag );
}

// The one weight shape there is: degree zero in u, cubic in v, control points [1,1,0,0]
// ramping down across the span or [0,0,1,1] ramping up.  Only where it sits changes.
static void BuildSpanWeight( double u0, double umax, double v0, double vmax, bool down,
                             oned_piecewise_surface_type &w )
{
    vector< double > upmap, vpmap;
    upmap.push_back( u0 );
    upmap.push_back( umax );
    vpmap.push_back( v0 );
    vpmap.push_back( vmax );

    w.init_uv( upmap, vpmap );

    double cp[4] = { 0.0, 0.0, 1.0, 1.0 };
    if ( down )
    {
        cp[0] = 1.0; cp[1] = 1.0; cp[2] = 0.0; cp[3] = 0.0;
    }

    oned_surface_patch_type wp;
    wp.resize( 0, 3 );

    for ( int j = 0; j <= 3; j++ )
    {
        oned_surface_point_type pt;
        pt << cp[j];
        wp.set_control_point( pt, 0, j );
    }

    w.set( wp, 0, 0 );
}

// Raise both patches to the degree of the higher, so their control points can be added.
static void MatchDegree( surface_patch_type &a, surface_patch_type &b )
{
    if ( a.degree_u() < b.degree_u() ) { a.promote_u_to( b.degree_u() ); }
    if ( b.degree_u() < a.degree_u() ) { b.promote_u_to( a.degree_u() ); }
    if ( a.degree_v() < b.degree_v() ) { a.promote_v_to( b.degree_v() ); }
    if ( b.degree_v() < a.degree_v() ) { b.promote_v_to( a.degree_v() ); }
}

// Skin one surface per condition set and blend the results.
//
// A single skin cannot enforce different conditions on different parts of a cross section
// without tearing: adjacent control point strips share their end control points, so if two
// neighboring strips are solved under different constraints their shared patch edge is
// computed twice and the two answers disagree.  Solving the whole surface once per set and
// blending is continuous by construction -- every input surface is continuous, the weights
// are continuous, and control points shared between patches receive identical weights.
//
// Each set enforces its conditions exactly at its own station, where its weight is one and
// the others are zero, and blends in between.  That is the same compromise the condition
// values already make: they come from one periodic spline through all four stations.
void VspSurf::SkinRibsBlended( const vector< vector< rib_data_type > > &ribsets, const vector < double > &ws,
                               const vector < vector < bool > > &insets, const vector < double > & param, bool closed_flag )
{
    int nset = ribsets.size();

    if ( nset <= 0 )
    {
        return;
    }

    // Nothing to blend -- take the ordinary path so the common case costs one solve.  One section has no span
    // to blend across.
    if ( nset == 1 || ribsets[0].size() == 1 )
    {
        SkinRibs( ribsets[0], param, closed_flag );
        return;
    }

    surface_index_type nrib = ribsets[0].size();

    // Every set skins the same cross sections, and param says where each one sits.  A caller
    // that disagrees would be read past the end of one of these rather than told.
    if ( ( int )param.size() < nrib )
    {
        printf( "SkinRibsBlended: %d parameters for %d ribs\n", ( int )param.size(), ( int )nrib );
        return;
    }

    for ( int s = 1; s < nset; s++ )
    {
        if ( ( surface_index_type )ribsets[s].size() != nrib )
        {
            printf( "SkinRibsBlended: set %d has %d ribs against %d\n",
                    s, ( int )ribsets[s].size(), ( int )nrib );
            return;
        }
    }

    int nst = ws.size();

    // Where each set is wanted.
    //
    // A set's weight is one at its own stations and zero at every other, ramping across the
    // spans between, so it is nonzero only on the spans touching a station it owns.  Every
    // other span multiplies that set's solution by zero.  Since a span has two ends, no span
    // ever needs more than two of the sets, however many there are -- so solving every set
    // over the whole cross section costs N skins where the answer only ever uses two.
    vector< vector< double > > vlo( nset ), vhi( nset );

    for ( int s = 0; s < nset; s++ )
    {
        for ( int k = 0; k < nst; k++ )
        {
            double a = ws[k];

            // The last span closes onto the seam, whose parameter is not known until the
            // surface exists.  Leave its far end open.
            double b = 1.0e30;
            if ( k + 1 < nst )
            {
                b = ws[k + 1];
            }

            if ( insets[s][k] || insets[s][( k + 1 ) % nst] )
            {
                vlo[s].push_back( a );
                vhi[s].push_back( b );
            }
        }
    }

    // Bring the sets onto one patch grid.  Each set is skinned on its own, and the creator
    // takes a surface's v joints from that set's own rib joints and condition breaks, so two
    // sets need not agree.  The blend below indexes every set by a single grid, so collect
    // the joints every set asks for and split every set's ribs to the union.  set_conditions
    // then reaches the same v-parameterization for each set, since the union already holds
    // everything it would add, and patch (u,v) is the same span in every set.
    vector< double > vjoints;

    for ( int s = 0; s < nset; s++ )
    {
        general_creator_type gc;
        std::vector< typename general_creator_type::index_type > max_degree( nrib - 1, 0 );

        if ( !gc.set_conditions( ribsets[s], max_degree, closed_flag ) )
        {
            printf( "Failure in SkinRibsBlended set_conditions\n" );
            return;
        }

        vector< double > sjoints( 1, gc.get_v0() );
        for ( surface_index_type j = 0; j < gc.get_number_v_segments(); j++ )
        {
            sjoints.push_back( sjoints[j] + gc.get_segment_dv( j ) );
        }

        vector< double > merged;
        std::set_union( vjoints.begin(), vjoints.end(), sjoints.begin(), sjoints.end(),
                        std::back_inserter( merged ), JointLess );
        vjoints.swap( merged );
    }

    vector< piecewise_surface_type > surfvec( nset );

    for ( int s = 0; s < nset; s++ )
    {
        general_creator_type gc;
        std::vector< typename general_creator_type::index_type > max_degree( nrib - 1, 0 );

        vector< rib_data_type > ribs( ribsets[s] );
        for ( surface_index_type i = 0; i < nrib; i++ )
        {
            vector< typename general_creator_type::index_type > jdegs;
            ribs[i].split( vjoints.begin(), vjoints.end(), std::back_inserter( jdegs ) );
        }

        if ( !gc.set_conditions( ribs, max_degree, closed_flag ) )
        {
            printf( "Failure in SkinRibsBlended set_conditions\n" );
            return;
        }

        gc.set_u0( param[0] );
        for ( surface_index_type i = 0; i < gc.get_number_u_segments(); ++i )
        {
            gc.set_segment_du( param[i + 1] - param[i], i );
        }

        if ( !gc.create( surfvec[s], vlo[s], vhi[s] ) )
        {
            printf( "Failure in SkinRibsBlended create\n" );
            return;
        }
    }

    // Multiply each solution by its weight surface and sum the products.  Every term is an
    // exact Bernstein product, so the result is exactly sum_s w_s * S_s: it inherits the
    // continuity of the surfaces and of the weights rather than approximating it.
    double u0 = surfvec[0].get_u0();
    double umax = surfvec[0].get_umax();
    double vmax = surfvec[0].get_vmax();

    // Assemble the blend a span at a time.
    //
    // Between two stations there are only ever two cases.  If both ends belong to the
    // same set, that set's weight is identically one across the span and every other
    // set's is identically zero, so the answer is that set's patches -- copied, with no
    // arithmetic at all.  If the ends belong to different sets, exactly those two
    // contribute, one ramping down and the other up, and they are the only spans that
    // cost a product and a sum.
    //
    // So the only weight patches that exist are [1,1,0,0] and [0,0,1,1], degree zero in
    // u and cubic in v.  Where a span sits is a matter of v0 and dv, not of shape, and
    // nothing has to be built per set or carried across the whole cross section.
    vector< double > upmap, vpmap;
    surfvec[0].get_pmap_uv( upmap, vpmap );

    m_Surface.init_uv( upmap, vpmap );

    surface_index_type npu = surfvec[0].number_u_patches();
    int nvseg = ( int )vpmap.size() - 1;

    // Every set is cut in the same places, because the ribs were all split to the union of
    // every set's joints before they were skinned.  The assembly below relies on it: it
    // pairs patches by index, and piecewise::get leaves its output untouched and merely
    // returns an error code when asked for a patch that is not there, which summed and
    // stored would put a patch at the origin with nothing said.  Say it here instead.
    for ( int s = 1; s < nset; s++ )
    {
        if ( surfvec[s].number_u_patches() != npu ||
             ( int )surfvec[s].number_v_patches() != nvseg )
        {
            printf( "SkinRibsBlended: set %d has a %d by %d patch grid against %d by %d\n",
                    s, ( int )surfvec[s].number_u_patches(), ( int )surfvec[s].number_v_patches(),
                    ( int )npu, nvseg );
            return;
        }
    }

    double uw0 = upmap[0];
    double uwmax = upmap[upmap.size() - 1];

    // Which set owns each station.  A station belongs to exactly one.
    vector< int > owner( nst, 0 );
    for ( int s = 0; s < nset; s++ )
    {
        for ( int k = 0; k < nst; k++ )
        {
            if ( insets[s][k] )
            {
                owner[k] = s;
            }
        }
    }

    for ( int k = 0; k < nst; k++ )
    {
        double wa = ws[k];
        double wb = vpmap[nvseg];
        if ( k + 1 < nst )
        {
            wb = ws[k + 1];
        }

        // The skin's joints include every station, so each of its segments lies wholly
        // within one span.
        int va = -1;
        int vb = -1;
        for ( int v = 0; v < nvseg; v++ )
        {
            double vmid = 0.5 * ( vpmap[v] + vpmap[v + 1] );
            if ( vmid > wa && vmid < wb )
            {
                if ( va < 0 )
                {
                    va = v;
                }
                vb = v;
            }
        }

        if ( va < 0 )
        {
            continue;
        }

        int g0 = owner[k];
        int g1 = owner[( k + 1 ) % nst];

        if ( g0 == g1 )
        {
            for ( int v = va; v <= vb; v++ )
            {
                for ( surface_index_type u = 0; u < npu; u++ )
                {
                    surface_patch_type sp;
                    if ( surfvec[g0].get( sp, u, v ) != piecewise_surface_type::NO_ERRORS )
                    {
                        printf( "SkinRibsBlended: no patch %d %d in set %d\n", ( int )u, v, g0 );
                        return;
                    }
                    if ( m_Surface.set( sp, u, v ) != piecewise_surface_type::NO_ERRORS )
                    {
                        printf( "Failure setting patch in SkinRibsBlended\n" );
                        return;
                    }
                }
            }
            continue;
        }

        // A transition.  One weight ramps down across the span, the other up; split each
        // at whatever joints fall inside, which is a handful, not the whole quilt.
        oned_piecewise_surface_type wdn, wup;
        BuildSpanWeight( uw0, uwmax, wa, wb, true, wdn );
        BuildSpanWeight( uw0, uwmax, wa, wb, false, wup );

        for ( int v = va; v < vb; v++ )
        {
            wdn.split_v( vpmap[v + 1] );
            wup.split_v( vpmap[v + 1] );
        }

        for ( int v = va; v <= vb; v++ )
        {
            oned_surface_patch_type wp0, wp1;
            wdn.get( wp0, 0, v - va );
            wup.get( wp1, 0, v - va );

            for ( surface_index_type u = 0; u < npu; u++ )
            {
                surface_patch_type s0, s1, p0, p1, acc;

                if ( surfvec[g0].get( s0, u, v ) != piecewise_surface_type::NO_ERRORS ||
                     surfvec[g1].get( s1, u, v ) != piecewise_surface_type::NO_ERRORS )
                {
                    printf( "SkinRibsBlended: no patch %d %d in set %d or %d\n", ( int )u, v, g0, g1 );
                    return;
                }

                p0.product1d( s0, wp0 );
                p1.product1d( s1, wp1 );

                MatchDegree( p0, p1 );
                acc.sum( p0, p1 );

                if ( m_Surface.set( acc, u, v ) != piecewise_surface_type::NO_ERRORS )
                {
                    printf( "Failure setting patch in SkinRibsBlended\n" );
                    return;
                }
            }
        }
    }

    ResetFlipNormal();
    ResetUSkip();

    //==== Store Skinning Data ====//
    m_SkinType = SKIN_RIBS;
    m_SkinRibVec = ribsets[0];
    m_SkinDegreeVec = vector< int >( nrib - 1, 0 );
    m_SkinParmVec = param;
    m_SkinClosedFlag = closed_flag;

    // Keep everything the blend was made of.  m_SkinRibVec alone is one group's ribs, which
    // is not this surface and, once a group's conditions are confined to its own spans, not
    // even a valid rib for the uniform creator.
    m_SkinBlendedFlag = true;
    m_SkinRibSets = ribsets;
    m_SkinWs = ws;
    m_SkinInsets = insets;
}

// Skin again from modified rib sets, keeping the weights and parameterization this surface
// was blended with.
void VspSurf::ReSkinBlended( const vector< vector< rib_data_type > > & sets )
{
    SkinRibsBlended( sets, m_SkinWs, m_SkinInsets, m_SkinParmVec, m_SkinClosedFlag );
}

void VspSurf::SkinRibsBlended( const vector< vector< rib_data_type > > &ribsets, const vector < double > &ws,
                               const vector < vector < bool > > &insets, bool closed_flag )
{
    if ( ribsets.empty() )
    {
        return;
    }

    surface_index_type nrib = ribsets[0].size();
    vector< double > param( nrib );
    for ( int i = 0; i < nrib; i++ )
    {
        param[i] = 1.0 * i;
    }
    SkinRibsBlended( ribsets, ws, insets, param, closed_flag );
}

void VspSurf::SkinOneRib( const vector<rib_data_type> &ribs, const vector < int > &degree, const vector < double > & param, bool closed_flag )
{
    typedef piecewise_surface_type::surface_type surface_type;
    typedef piecewise_curve_type::curve_type curve_type;

    // Split where the skinning would split it: at the joints of its curve and its conditions, and where the
    // conditions change.
    piecewise_curve_type crv = ribs[0].get_f();
    vector< double > joints;
    ribs[0].get_joints( std::back_inserter( joints ) );
    vector< double > brks;
    ribs[0].get_condition_breaks( brks );
    joints.insert( joints.end(), brks.begin(), brks.end() );
    for ( int i = 0; i < ( int )joints.size(); i++ )
    {
        if ( joints[i] > crv.get_t0() && joints[i] < crv.get_tmax() )
        {
            crv.split( joints[i] );
        }
    }

    // One section across, of degree zero.
    vector< double > umap( 2 );
    umap[0] = param[0];
    umap[1] = param[0] + 1.0;
    vector< double > vmap;
    crv.get_pmap( vmap );

    m_Surface.clear();
    m_Surface.init_uv( umap, vmap );

    for ( int j = 0; j < ( int )crv.number_segments(); j++ )
    {
        curve_type c;
        crv.get( c, j );

        surface_type patch( 0, c.degree() );
        for ( int k = 0; k <= ( int )c.degree(); k++ )
        {
            patch.set_control_point( c.get_control_point( k ), 0, k );
        }
        m_Surface.replace( patch, 0, j );
    }

    ResetFlipNormal();
    ResetUSkip();

    //==== Store Skinning Data ====//
    m_SkinType = SKIN_RIBS;

    ClearBlendData();

    m_SkinRibVec = ribs;
    m_SkinDegreeVec = degree;
    m_SkinParmVec = param;
    m_SkinClosedFlag = closed_flag;
}

void VspSurf::SkinRibsUniform( const vector<rib_data_type> &ribs, const vector < int > &degree, const vector < double > & param, bool closed_flag )
{
    uniform_creator_type gc;
    surface_index_type nrib, i;

    nrib = ribs.size();

    if ( nrib == 1 )
    {
        SkinOneRib( ribs, degree, param, closed_flag );
        return;
    }

    std::vector<typename uniform_creator_type::index_type> max_degree( nrib - 1, 0 );

    assert( degree.size() == nrib - 1 );
    for( i = 0; i < nrib - 1; i++ )
    {
        max_degree[i] = degree[i];
    }

    // create surface
    bool setcond = gc.set_conditions(ribs, max_degree, closed_flag);
    assert( setcond );

    if ( !setcond )
    {
        printf( "Failure in SkinRibsUniform set_conditions\n" );
        return;
    }

    // set the delta u for each surface segment
    gc.set_u0( param[0] );
    for ( i = 0; i < gc.get_number_u_segments(); ++i )
    {
        gc.set_segment_du( param[i + 1] - param[i], i );
    }

    m_Surface.clear();
    bool creat = gc.create( m_Surface );

    if ( !creat )
    {
        printf( "Failure in SkinRibsUniform create\n" );
        return;
    }

    ResetFlipNormal();
    ResetUSkip();

    //==== Store Skinning Data ====//
    m_SkinType = SKIN_RIBS;

    ClearBlendData();

    m_SkinRibVec = ribs;
    m_SkinDegreeVec = degree;
    m_SkinParmVec = param;
    m_SkinClosedFlag = closed_flag;

}

void VspSurf::SkinRibsUniform( const vector<rib_data_type> &ribs, const vector < double > & param, bool closed_flag )
{
    surface_index_type nrib;
    nrib = ribs.size();
    vector< int > degree( nrib - 1, 0 );
    SkinRibsUniform( ribs, degree, param, closed_flag );
}

void VspSurf::SkinRibsUniform( const vector<rib_data_type> &ribs, const vector < int > &degree, bool closed_flag )
{
    surface_index_type nrib;
    nrib = ribs.size();
    vector< double > param( nrib );
    for ( int i = 0; i < nrib; i++ )
    {
        param[i] = 1.0 * i;
    }
    SkinRibsUniform( ribs, degree, param, closed_flag );
}

void VspSurf::SkinRibsUniform( const vector<rib_data_type> &ribs, bool closed_flag )
{
    surface_index_type nrib;
    nrib = ribs.size();
    vector< int > degree( nrib - 1, 0 );
    SkinRibsUniform( ribs, degree, closed_flag );
}

void VspSurf::SkinCubicSpline( const vector<rib_data_type> &ribs, const vector<double> &param, const vector <double> &tdisc, const vector < int > &degree, bool closed_flag )
{
    ClearBlendData();

    spline_creator_type sc;
    surface_index_type nrib, i;

    nrib = ribs.size();

    std::vector<typename spline_creator_type::index_type> max_degree( nrib - 1, 0 );

    assert( degree.size() == nrib - 1 );
    for( i = 0; i < nrib - 1; i++ )
    {
        max_degree[i] = degree[i];
    }

    // create surface
    bool setcond = sc.set_conditions(ribs, max_degree, closed_flag);
    assert( setcond );

    if ( !setcond )
    {
        printf( "Failure in SkinCubicSpline set_conditions\n" );
    }

    // set the delta u for each surface segment
    sc.set_u0( param[0] );
    for ( i = 0; i < sc.get_number_u_segments(); ++i )
    {
        sc.set_segment_du( param[i + 1] - param[i], i );
    }

    sc.set_tdisc( tdisc );

    m_Surface.clear();
    bool creat = sc.create( m_Surface );

    if ( !creat )
    {
        printf( "Failure in SkinCubicSpline create\n" );
    }

    ResetFlipNormal();
    ResetUSkip();
}

//==== Interpolate A Set Of Points =====//
void VspSurf::SkinCubicSpline( const vector<rib_data_type> &ribs, const vector<double> &param, const vector <double> &tdisc, bool closed_flag )
{
    surface_index_type nrib;
    nrib = ribs.size();
    vector< int > degree( nrib - 1, 0 );
    SkinCubicSpline( ribs, param, tdisc, degree, closed_flag );
}

//==== Interpolate A Set Of Points =====//
void VspSurf::SkinCubicSpline( const vector<rib_data_type> &ribs, const vector<double> &param, bool closed_flag )
{
    surface_index_type nrib;
    nrib = ribs.size();
    vector< int > degree( nrib - 1, 0 );
    vector < double > tdisc(2);
    tdisc[0] = param[0];
    tdisc[1] = param.back();

    SkinCubicSpline( ribs, param, tdisc, degree, closed_flag );
}

void VspSurf::SkinCX( const vector< VspCurve > &input_crv_vec, const vector< int > &cx, const vector < int > &degree, const vector<double> &param, bool closed_flag )
{
    surface_index_type i, ncrv;

    ncrv = input_crv_vec.size();

    std::vector<rib_data_type> ribs( ncrv );

    for( i = 0; i < ncrv; i++ )
    {
        ribs[i].set_f( input_crv_vec[i].GetCurve() );
    }

    for( i = 1; i < ncrv-1; i++ )
    {
        ribs[i].set_continuity( ( rib_data_type::connection_continuity ) cx[i] );
    }

    // create surface
    SkinRibs( ribs, degree, param, closed_flag );
}

void VspSurf::SkinCX( const vector< VspCurve > &input_crv_vec, const vector< int > &cx, const vector< int > &degree, bool closed_flag )
{
    surface_index_type ncrv;
    ncrv = input_crv_vec.size();
    vector< double > param( ncrv );
    for ( int i = 0; i < ncrv; i++ )
    {
        param[i] = 1.0 * i;
    }

    SkinCX( input_crv_vec, cx, degree, param, closed_flag );
}

void VspSurf::SkinCX( const vector< VspCurve > &input_crv_vec, const vector< int > &cx, const vector< double > &param, bool closed_flag )
{
    surface_index_type ncrv;

    ncrv = input_crv_vec.size();
    vector< int > degree( ncrv - 1, 0 );

    SkinCX( input_crv_vec, cx, degree, param, closed_flag );
}

void VspSurf::SkinCX( const vector< VspCurve > &input_crv_vec, int cx, const vector< double > &param, bool closed_flag )
{
    surface_index_type ncrv;

    ncrv = input_crv_vec.size();

    vector < int > cxv( ncrv, cx );
    cxv[ 0 ] = 0;
    cxv[ ncrv - 1 ] = 0;

    vector< int > degree( ncrv - 1, 0 );

    SkinCX( input_crv_vec, cxv, degree, param, closed_flag );
}

void VspSurf::SkinCX( const vector< VspCurve > &input_crv_vec, const vector< int > &cx, bool closed_flag )
{
    surface_index_type ncrv;

    ncrv = input_crv_vec.size();
    vector< int > degree( ncrv - 1, 0 );
    SkinCX( input_crv_vec, cx, degree, closed_flag );
}

//==== Interpolate A Set Of Points =====//
void VspSurf::SkinCX( const vector< VspCurve > &input_crv_vec, int cx, bool closed_flag  )
{
    surface_index_type ncrv;

    ncrv = input_crv_vec.size();

    vector < int > cxv( ncrv, cx );
    cxv[ 0 ] = 0;
    cxv[ ncrv - 1 ] = 0;

    SkinCX( input_crv_vec, cxv, closed_flag );
}

void VspSurf::SkinC0( const vector< VspCurve > &input_crv_vec, const vector<double> &param, bool closed_flag )
{
    SkinCX( input_crv_vec, rib_data_type::C0, param, closed_flag );
}

//==== Interpolate A Set Of Points =====//
void VspSurf::SkinC0( const vector< VspCurve > &input_crv_vec, bool closed_flag )
{
    SkinCX( input_crv_vec, rib_data_type::C0, closed_flag );
}

//==== Interpolate A Set Of Points =====//
void VspSurf::SkinC1( const vector< VspCurve > &input_crv_vec, bool closed_flag )
{
    SkinCX( input_crv_vec, rib_data_type::C1, closed_flag );
}

void VspSurf::SkinCXUniform( const vector< VspCurve > &input_crv_vec, const vector< int > &cx, const vector < int > &degree, const vector<double> &param, bool closed_flag )
{
    surface_index_type i, ncrv;

    ncrv = input_crv_vec.size();

    std::vector<rib_data_type> ribs( ncrv );

    for( i = 0; i < ncrv; i++ )
    {
        ribs[i].set_f( input_crv_vec[i].GetCurve() );
    }

    for( i = 1; i < ncrv-1; i++ )
    {
        ribs[i].set_continuity( ( rib_data_type::connection_continuity ) cx[i] );
    }

    // create surface
    SkinRibsUniform( ribs, degree, param, closed_flag );
}

void VspSurf::SkinC0Uniform( const vector< VspCurve > &input_crv_vec, const vector<double> &param, bool closed_flag )
{
    surface_index_type ncrv;

    ncrv = input_crv_vec.size();

    vector < int > cxv( ncrv, rib_data_type::C0 );
    vector< int > degree( ncrv - 1, 0 );

    SkinCXUniform( input_crv_vec, cxv, degree, param, closed_flag );
}

void VspSurf::SkinC0Uniform( const vector< VspCurve > &input_crv_vec, bool closed_flag )
{
    surface_index_type ncrv;

    ncrv = input_crv_vec.size();

    vector< double > param( ncrv );
    for ( int i = 0; i < ncrv; i++ )
    {
        param[i] = 1.0 * i;
    }

    SkinC0Uniform( input_crv_vec, param, closed_flag );
}

//==== Interpolate A Set Of Points =====//
void VspSurf::SkinC2( const vector< VspCurve > &input_crv_vec, bool closed_flag )
{
    SkinCX( input_crv_vec, rib_data_type::C2, closed_flag );
}

// Point Curve Point linear skinning.
// Used by SuperCone because it is much faster than the general skinning routine.
void VspSurf::SkinPCPC0( const vec3d & p0, const VspCurve &c, const vec3d & p1 )
{
    vector < double > du_vec { 1, 1 };
    const piecewise_curve_type &pc = c.GetCurve();

    vector < double > v_vec, dv_vec;
    pc.get_pmap( v_vec );

    dv_vec.resize( v_vec.size() - 1 );
    for ( int i = 0; i < v_vec.size() - 1; i++ )
    {
        dv_vec[i] = v_vec[ i + 1 ] - v_vec[ i ];
    }
    m_Surface.init_uv( du_vec.begin(), du_vec.end(), dv_vec.begin(), dv_vec.end() );

    curve_point_type p0e, p1e;
    p0.get_pnt( p0e );
    p1.get_pnt( p1e );

    const int nseg = pc.number_segments();
    for ( int iseg = 0; iseg < nseg; iseg++ )
    {
        curve_segment_type curve;
        double t, dt;
        pc.get( curve, t, dt, iseg );
        surface_patch_type patch( 1, curve.degree() );

        for ( int ipt = 0; ipt < curve.degree() + 1; ipt++ )
        {
            patch.set_control_point( p0e, 0, ipt );
            patch.set_control_point( curve.get_control_point( ipt ), 1, ipt );
        }
        m_Surface.set( patch, 0, iseg );

        for ( int ipt = 0; ipt < curve.degree() + 1; ipt++ )
        {
            patch.set_control_point( curve.get_control_point( ipt ), 0, ipt );
            patch.set_control_point( p1e, 1, ipt );
        }
        m_Surface.set( patch, 1, iseg );
    }

    ResetFlipNormal();
    ResetUSkip();
}

//===== Compute Point On Surf Given  U V (Between 0 1 ) =====//
vec3d VspSurf::CompPnt01( double u, double v ) const
{
    return CompPnt( u * GetUMax(), v * GetWMax() );
}

//===== Compute Degen Point On Plate or Surf Given  U V (Between 0 1 ) =====//
vec3d VspSurf::CompDegenPnt01( int type, double u, double v ) const
{
    return CompDegenPnt( type, u * GetUMax(), v * GetWMax() );
}

//===== Compute Tangent In U Direction   =====//
vec3d VspSurf::CompTanU01( double u01, double v01 ) const
{
    return CompTanU( u01 * GetUMax(), v01 * GetWMax() ) * GetUMax();
}

//===== Compute Tangent In W Direction   =====//
vec3d VspSurf::CompTanW01( double u01, double v01 ) const
{
    return CompTanW( u01 * GetUMax(), v01 * GetWMax() ) * GetWMax();
}

//===== Compute Second Derivative U,U   =====//
vec3d VspSurf::CompTanUU01( double u01, double v01 ) const
{
    return CompTanUU( u01 * GetUMax(), v01 * GetWMax() ) * ( GetUMax() * GetUMax() );
}

//===== Compute Second Derivative W,W   =====//
vec3d VspSurf::CompTanWW01( double u01, double v01 ) const
{
    return CompTanWW( u01 * GetUMax(), v01 * GetWMax() ) * ( GetWMax() * GetWMax() );
}

//===== Compute Second Derivative U,W   =====//
vec3d VspSurf::CompTanUW01( double u01, double v01 ) const
{
    return CompTanUW( u01 * GetUMax(), v01 * GetWMax() ) * ( GetUMax() * GetWMax() );
}

//===== Compute Second Derivative U,U   =====//
vec3d VspSurf::CompTanUU( double u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f_uu( u, v ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

//===== Compute Second Derivative W,W   =====//
vec3d VspSurf::CompTanWW( double u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f_vv( u, v ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

//===== Compute Second Derivative U,W   =====//
vec3d VspSurf::CompTanUW( double u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f_uv( u, v ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

//===== Compute Tangent In U Direction   =====//
vec3d VspSurf::CompTanU( double u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f_u( u, v ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

//===== Compute Tangent In W Direction   =====//
vec3d VspSurf::CompTanW( double u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f_v( u, v ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

vec3d VspSurf::CompPntRST( double r, double s, double t ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.fRST( r, s, t ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

vec3d VspSurf::CompTanR( double r, double s, double t ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f_R( r, s, t ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

vec3d VspSurf::CompTanS( double r, double s, double t ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f_S( r, s, t ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

vec3d VspSurf::CompTanT( double r, double s, double t ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f_T( r, s, t ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

//===== Compute Point On Surf Given  U W =====//
vec3d VspSurf::CompPnt( double u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.f( u, v ) );

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

//===== Compute Point On Surf Given  U W =====//
vec3d VspSurf::CompDegenPnt( const int &type, const double &u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    const double wmax = GetWMax();

    surface_point_type p( m_Surface.f( u, v ) );

    if ( type != 0 )
    {
        // Opposite point.
        double vop;

        if ( type == 2 )
        {
            vop = clampCyclic( 0.5 * wmax - v, wmax );
        }
        else // types 1 & 3
        {
            vop = clampCyclic( wmax - v, wmax );
        }

        const surface_point_type pop( m_Surface.f( u, vop ) );
        p = 0.5 * ( p + pop );
    }

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

//===== Compute Normal  =====//
vec3d VspSurf::CompNorm( double u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.normal( u, v ) );

    if ( m_FlipNormal )
    {
        p = -p;
    }

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

vec3d VspSurf::CompAveNorm( double u, double v ) const
{
    if ( Empty() )
    {
        return vec3d();
    }

    vec3d rtn;
    surface_point_type p( m_Surface.average_normal( u, v ) );

    if ( m_FlipNormal )
    {
        p = -p;
    }

    rtn.set_xyz( p.x(), p.y(), p.z() );
    return rtn;
}

//===== Compute Normal  0->1.0  =====//
vec3d VspSurf::CompNorm01( double u01, double v01 ) const
{
    return CompNorm( u01 * GetUMax(), v01 * GetWMax() );
}

vec3d VspSurf::CompAveNorm01( double u01, double v01 ) const
{
    return CompAveNorm( u01 * GetUMax(), v01 * GetWMax() );
}

//===== Compute Surface Curvature Metrics Given  U W =====//
void VspSurf::CompCurvature( double u, double w, double& k1, double& k2, double& ka, double& kg ) const
{
    if ( Empty() )
    {
        k1 = 0.0;
        k2 = 0.0;
        ka = 0.0;
        kg = 0.0;
        return;
    }

    double umn = m_Surface.get_u0();
    double wmn = m_Surface.get_v0();

    double umx = m_Surface.get_umax();
    double wmx = m_Surface.get_vmax();

    double slop = 1e-3;
    if( u < (umn - slop) || w < (wmn - slop) || u > (umx + slop) || w > (wmx + slop) )
    {
        printf("BAD parameter in VspSurf::CompCurvature! %f %f\n", u, w );
        assert(false);
    }

    if ( u < umn )
        u = umn;

    if ( w < wmn )
        w = wmn;

    if ( u > umx )
        u = umx;

    if ( w > wmx )
        w = wmx;

    double tol = 1e-10;

    double bump = 1e-3;

    // First derivative vectors
    vec3d S_u = CompTanU( u, w );
    vec3d S_w = CompTanW( u, w );

    double E = dot( S_u, S_u );
    double G = dot( S_w, S_w );

    if( E < tol && G < tol )
    {
        double umid = ( umn + umx ) / 2.0;
        double wmid = ( wmn + wmx ) / 2.0;

        u = u + ( umid - u ) * bump;
        w = w + ( wmid - w ) * bump;

        S_u = CompTanU( u, w );
        S_w = CompTanW( u, w );

        E = dot( S_u, S_u );
        G = dot( S_w, S_w );
    }
    else if( E < tol ) // U direction degenerate
    {
        double wmid = ( wmn + wmx ) / 2.0;
        w = w + ( wmid - w ) * bump;

        S_u = CompTanU( u, w );
        S_w = CompTanW( u, w );

        E = dot( S_u, S_u );
        G = dot( S_w, S_w );
    }
    else if( G < tol ) // W direction degenerate
    {
        double umid = ( umn + umx ) / 2.0;
        u = u + ( umid - u ) * bump;

        S_u = CompTanU( u, w );
        S_w = CompTanW( u, w );

        E = dot( S_u, S_u );
        G = dot( S_w, S_w );
    }

    // Second derivative vectors
    vec3d S_uu = CompTanUU( u, w );
    vec3d S_uw = CompTanUW( u, w );
    vec3d S_ww = CompTanWW( u, w );

    // Unit normal vector
    vec3d Q = cross( S_u, S_w );
    Q.normalize();

    double F = dot( S_u, S_w );

    double L = dot( S_uu, Q );
    double M = dot( S_uw, Q );
    double N = dot( S_ww, Q );

    // Mean curvature
    ka = ( E * N + G * L - 2.0 * F * M ) / ( 2.0 * ( E * G - F * F ) );

    // Gaussian curvature
    kg = ( L * N - M * M ) / ( E * G - F * F );

    double b = sqrt( ka * ka - kg );

    // Principal curvatures
    double kmax = ka + b;
    double kmin = ka - b;

    // Ensure k1 has largest magnitude
    if( std::abs( kmax ) > std::abs( kmin ) )
    {
        k1 = kmax;
        k2 = kmin;
    }
    else
    {
        k1 = kmin;
        k2 = kmax;
    }
}

//===== Compute Normal  0->1.0  =====//
void VspSurf::CompCurvature01( double u01, double v01, double& k1, double& k2, double& ka, double& kg ) const
{
    CompCurvature( u01 * GetUMax(), v01 * GetWMax(), k1, k2, ka, kg );
}

void VspSurf::ResetUSkip() const
{
    piecewise_surface_type::index_type ip, nupatch, nwpatch;

    nupatch = m_Surface.number_u_patches();
    nwpatch = m_Surface.number_v_patches();

    m_RootCluster.resize( nupatch );
    m_TipCluster.resize( nupatch );

    m_USkip.resize( nupatch );

    for ( ip = 0; ip < nupatch; ip++ )
    {
        m_USkip[ip] = false;
        m_RootCluster[ip] = 1.0;
        m_TipCluster[ip] = 1.0;
    }
}

void VspSurf::SetUSkipFirst( int nskip, bool f )
{
    if( !m_USkip.empty() )
    {
        for ( int iskip = 0; iskip < m_USkip.size() && iskip < nskip; iskip++ )
        {
            m_USkip[ iskip ] = f;
        }
    }
}

void VspSurf::SetUSkipLast( int nskip, bool f )
{
    if( !m_USkip.empty() )
    {
        int n = m_USkip.size();
        for ( int iskip = 0; iskip < n && iskip < nskip; iskip++ )
        {
            m_USkip[ n - iskip - 1 ] = f;
        }
    }
}

void VspSurf::FlagDuplicate( const VspSurf &othersurf ) const
{
    piecewise_surface_type::index_type ip, jp, nupatch, nvpatch;

    nupatch = m_Surface.number_u_patches();
    nvpatch = m_Surface.number_v_patches();

    vector < int > umatchcnt( nupatch, 0 );
    vector < int > vmatchcnt( nvpatch, 0 );

    double tol = 0.00000001;

    for( ip = 0; ip < nupatch; ++ip )
    {
        for( jp = 0; jp < nvpatch; ++jp )
        {

            const surface_patch_type * patch = m_Surface.get_patch( ip, jp );
            const surface_patch_type * otherpatch = othersurf.m_Surface.get_patch( ip, jp );

            if ( patch->abouteq( *otherpatch, tol ) )
            {
                umatchcnt[ip]++;
                vmatchcnt[jp]++;
            }
            else
            {
                umatchcnt[ip]--;
                vmatchcnt[jp]--;
            }
        }
    }

    for( ip = 0; ip < nupatch; ++ip )
    {
        if ( umatchcnt[ip] == nvpatch )
        {
            m_USkip[ip] = true;
            othersurf.m_USkip[ip] = true;
        }
    }

}

void VspSurf::GetUWTess( vector < double > &u, vector < double > &v, const vector<int> &num_u, int num_v, const int &n_cap, const int &n_default, bool degen, const std::vector<int> & umerge, const int & n_ref ) const
{
    MakeVTess( num_v, v, n_cap, degen, n_ref );
    MakeUTess( u, num_u, umerge, n_cap, n_default, n_ref );
}

void VspSurf::MakeUTess( vector < double > &u, vector < int > num_u, const std::vector < int > &umerge, int n_cap, int n_default, const int & n_ref ) const
{
    // Refine tess parameters.
    int n_mult = 1 << n_ref;
    for ( int i = 0; i < num_u.size(); i++ )
    {
        num_u[i] = n_mult * ( num_u[i] - 1 ) + 1;
    }
    n_cap = n_mult * ( n_cap - 1 ) + 1;
    n_default = n_mult * ( n_default - 1 ) + 1;

    if ( umerge.size() != 0 )
    {
        const unsigned int nusect = num_u.size();

        // Build merged version of m_USkip as uskip.
        vector <bool> uskip( nusect, false );
        int iusect = 0;
        for ( int i = 0; i < nusect; i++ )
        {
            uskip[i] = GetUSkip( iusect );
            for (int j = 0; j < umerge[i]; j++)
            {
                iusect++;
            }
        }

        if ( nusect != umerge.size() )
        {
            printf( "Error.  num_u does not match umerge.\n" );
        }
        assert( uskip.size() == nusect );

        unsigned int nu = 1;
        for ( int i = 0; i < nusect; i++ )
        {
            if ( !uskip[i] )
            {
                nu += num_u[i] - 1;
            }
        }

        iusect = 0;
        double ustart = m_Surface.get_u0();
        double uend = ustart;

        u.resize( nu );
        int iu = 0;

        for ( int i = 0; i < nusect; i++ )
        {
            for ( int j = 0; j < umerge[i]; j++ )
            {
                double du;
                du = m_Surface.get_du( iusect );

                uend += du;
                iusect++;
            }

            double du = uend - ustart;

            if ( !uskip[i] )
            {
                for ( int isecttess = 0; isecttess < num_u[i] - 1; ++isecttess )
                {
                    u[iu] = ustart + du * Cluster(static_cast<double>( isecttess ) / (num_u[i] - 1), GetRootCluster( i ), GetTipCluster( i ) );
                    iu++;
                }
            }

            if ( !( i == nusect - 1 && uskip[i] ) )
            {
                ustart = uend;
            }

        }
        u.back() = ustart;


    }
    else if ( !m_TrimmedUTess )
    {
        // Each section's rows are spaced along the whole section, wherever the patches within it meet.
        const int nusect = m_Surface.number_u_patches();

        // The section of the original each patch maps to, and where each patch starts in u.
        vector < int > iorigvec( nusect );
        vector < double > upatch( nusect + 1 );
        upatch[0] = m_Surface.get_u0();
        for ( int isect = 0; isect < nusect; ++isect )
        {
            iorigvec[isect] = floor( m_UMapping.GetSegFirstPoint( isect ) );
            upatch[isect + 1] = upatch[isect] + m_Surface.get_du( isect );
        }

        u.clear();
        double ulast = upatch[0];
        int isect = 0;
        while ( isect < nusect )
        {
            // The patches isect to iend - 1 make up one section.
            int iorig = iorigvec[isect];
            int iend = isect + 1;
            while ( iend < nusect && iorigvec[iend] == iorig )
            {
                iend++;
            }

            int nuu = n_default;
            double rc = 1.0;
            double tc = 1.0;
            bool skip = false;
            if ( iorig == -1 )        // Cap added by GeomEngine::UpdateEngine();
            {
                nuu = n_cap;
            }
            else if ( iorig >= 0 )    // Maps to an original section.
            {
                skip = GetUSkip( iorig );
                nuu = num_u[iorig];
                rc = GetRootCluster( iorig );
                tc = GetTipCluster( iorig );
            }

            if ( !skip )
            {
                double fstart = m_UMapping.GetSegFirstPoint( isect );
                double fend = m_UMapping.GetSegLastPoint( iend - 1 );
                int ip = isect;
                for ( int isecttess = 0; isecttess < nuu - 1; ++isecttess )
                {
                    double s = Cluster( static_cast<double>( isecttess ) / ( nuu - 1 ), rc, tc );
                    if ( fend > fstart )
                    {
                        // The row's place in the section, found in the patch that holds it.
                        double f = fstart + s * ( fend - fstart );
                        while ( ip < iend - 1 && f >= m_UMapping.GetSegLastPoint( ip ) )
                        {
                            ip++;
                        }
                        double f0 = m_UMapping.GetSegFirstPoint( ip );
                        double f1 = m_UMapping.GetSegLastPoint( ip );
                        double t = 0.0;
                        if ( f1 > f0 )
                        {
                            t = ( f - f0 ) / ( f1 - f0 );
                        }
                        u.push_back( upatch[ip] + t * ( upatch[ip + 1] - upatch[ip] ) );
                    }
                    else
                    {
                        u.push_back( upatch[isect] + s * ( upatch[iend] - upatch[isect] ) );
                    }
                }
                ulast = upatch[iend];
            }
            isect = iend;
        }
        u.push_back( ulast );
    }
    else
    {
        // A surface GeomEngine trimmed gives each piece of a section the rows of the whole section nearest its ends,
        // so a section cut short keeps the rows the untrimmed section has.
        const int nusect = m_Surface.number_u_patches();

        vector < double > umap;
        m_UMapping.GetTMap( umap );

        vector < int > num_uu( nusect );
        vector < double > rootc( nusect );
        vector < double > tipc( nusect );
        vector < bool > skip( nusect );

        // Count nu and build up tess parameters, translating from specification to modified
        // parameter space in the case of a GeomEngine.
        int nu = 1;
        int inext = 0;
        for ( int isect = 0; isect < nusect; ++isect )
        {
            double ustart = m_UMapping.GetSegFirstPoint( isect );
            double uend  = m_UMapping.GetSegLastPoint( isect );

            // Determine original section index from mapping.
            // I believe the operations performed on the mapping make it impossible for floor to give a wrong result
            // in this situation.
            int iorig = floor( ustart );

            if ( iorig == -1 )        // Cap added by GeomEngine::UpdateEngine();
            {
                num_uu[isect] = n_cap;
                rootc[isect] = 1.0;
                tipc[isect] = 1.0;
                nu += num_uu[isect] - 1;
                skip[isect] = false;
            }
            else if ( iorig == -2 )   // Extension added by GeomEngine::UpdateEngine()
            {
                num_uu[isect] = n_default;
                rootc[isect] = 1.0;
                tipc[isect] = 1.0;
                nu += num_uu[isect] - 1;
                skip[isect] = false;
            }
            else                      // Maps to an original segment.
            {
                skip[isect] = GetUSkip( iorig );
                if ( !skip[isect] )
                {
                    int nuu = num_u[iorig];
                    double rc = GetRootCluster( iorig );
                    double tc = GetTipCluster( iorig );

                    double fstart = ustart - iorig;
                    double fend = uend - iorig;

                    double tol = 1e-6;
                    if ( fstart > tol || fend < ( 1.0 - tol ) )
                    {
                        // Find where points will lie for fully tessellated section.
                        vector < double > fvec( nuu );
                        for ( int ifv = 0; ifv < nuu; ifv++ )
                        {
                            fvec[ ifv ] = Cluster( static_cast<double>( ifv ) / ( nuu - 1 ), rc, tc );
                        }

                        int istart = vector_find_nearest( fvec, fstart );
                        int iend = vector_find_nearest( fvec, fend );

                        // Each point goes to the first piece that reaches it, and the piece at the section's
                        // start keeps that start however short the piece is.
                        if ( fstart <= tol )
                        {
                            inext = 0;
                            if ( iend == 0 && nuu > 1 )
                            {
                                iend = 1;
                            }
                        }
                        if ( istart < inext )
                        {
                            istart = inext;
                        }
                        if ( iend < istart )
                        {
                            iend = istart;
                        }
                        inext = iend;

                        if ( istart > 0 )
                        {
                            if ( istart < nuu - 1 )
                            {
                                rc = 2.0 / ( ( fvec[ istart + 1 ] - fvec[ istart - 1 ] ) * ( nuu - 1 ) );
                            }
                            else
                            {
                                rc = 1.0 / ( ( fvec[ istart ] - fvec[ istart - 1 ] ) * ( nuu - 1 ) );
                            }
                        }

                        if ( iend < ( nuu - 1 ))
                        {
                            if ( iend > 0 )
                            {
                                tc = 2.0 / ( ( fvec[ iend + 1 ] - fvec[ iend - 1 ] ) * ( nuu - 1 ) );
                            }
                            else
                            {
                                tc = 1.0 / ( ( fvec[ iend + 1 ] - fvec[ iend ] ) * ( nuu - 1 ) );
                            }
                        }

                        if ( istart > 0 || iend < ( nuu - 1 ) )
                        {
                            nuu = iend - istart + 1;
                        }
                    }

                    nu += nuu - 1;

                    num_uu[isect] = nuu;
                    rootc[isect] = rc;
                    tipc[isect] = tc;
                }
            }
        }

        // The last section that is not skipped.
        int ilast = nusect - 1;
        while ( ilast > 0 && skip[ ilast ] )
        {
            ilast--;
        }

        // Construct u tessellation.
        u.resize( nu );
        double uumin( m_Surface.get_u0() );
        int iu = 0;
        for ( int isect = 0; isect < nusect; ++isect )
        {
            double du = m_Surface.get_du( isect );

            if ( !skip[ isect ] )
            {
                for ( int isecttess = 0; isecttess < num_uu[ isect ] - 1; ++isecttess )
                {
                    u[iu] = uumin + du * Cluster( static_cast<double>( isecttess ) / ( num_uu[ isect ] - 1 ), rootc[ isect ], tipc[ isect ] );
                    iu++;
                }
            }
            if ( isect <= ilast )
            {
                uumin += du;
            }
        }
        u.back() = uumin;
    }
}

void VspSurf::MakeVTess( int num_v, std::vector<double> &vtess, int n_cap, bool degen, const int & n_ref ) const
{
    // Refine tess parameters.
    int n_mult = 1 << n_ref;
    num_v = n_mult * ( num_v - 1 ) + 1;
    n_cap = n_mult * ( n_cap - 1 ) + 1;

    double vmin, vmax, vabsmin, vabsmax, vle, vlelow, vleup;
    surface_index_type nv( num_v );

    vmin = m_Surface.get_v0();
    vmax = m_Surface.get_vmax();

    vabsmin = vmin;
    vabsmax = vmax;

    double tol = 1e-8;

    // This case applies to wings, propellers, and flowthrough bodies of revolution
    if ( IsMagicVParm() && !IsHalfBOR() ) // V uses 'Magic' values for things like blunted TE.
    {
        vmin += TMAGIC;
        vmax -= TMAGIC;

        vle = ( vmin + vmax ) * 0.5;
        vlelow = vle - TMAGIC;
        vleup = vle + TMAGIC;

        vtess.resize(nv);
        int jle = ( nv - 1 ) / 2;
        int j = 0;
        if ( degen )
        {
            vtess[j] = vabsmin;
            j++;
        }
        // The lower surface is laid out with the same spacing as the upper surface below, so the
        // two halves mirror each other.  That leaves the lower half one step short of vlelow; the
        // point that reaches it is added after these loops.
        for ( ; j < jle; ++j )
        {
            vtess[j] = vmin + ( vlelow - vmin ) * Cluster( static_cast<double>( j ) / jle, m_TECluster, m_LECluster );
        }
        if ( degen )
        {
            vtess[j] = vle;
            j++;
        }
        for ( ; j < nv; ++j )
        {
            vtess[j] = vleup + ( vmax - vleup ) * ( 1.0 - Cluster( 1.0 - 2.0 * static_cast<double>( j - jle ) / ( nv - 1 ), m_TECluster, m_LECluster ));
        }
        if ( degen )
        {
            vtess[ nv - 1 ] = vabsmax;
        }

        if ( degen ) // DegenGeom, don't tessellate blunt TE or LE.
        {
            return;
        }

        piecewise_curve_type c1, c2;
        m_Surface.get_vconst_curve( c1, vabsmin );
        m_Surface.get_vconst_curve( c2, vmin );

        // Note: piecewise_curve_type::abouteq test is based on distance squared.
        if ( !c1.abouteq( c2, tol * tol ) ) // V Min edge is not repeated.
        {
            for ( j = 0; j < n_cap; j++ )
            {
                vtess.push_back( vabsmin + TMAGIC * j / (n_cap -1) );
            }
        }

        m_Surface.get_vconst_curve( c1, vabsmax );
        m_Surface.get_vconst_curve( c2, vmax );

        if ( !c1.abouteq( c2, tol * tol ) ) // V Max edge is not repeated.
        {
            for ( j = 0; j < n_cap; j++ )
            {
                vtess.push_back( vmax + TMAGIC * j / (n_cap -1) );
            }
        }

        m_Surface.get_vconst_curve( c1, vlelow );
        m_Surface.get_vconst_curve( c2, vleup );

        if ( !c1.abouteq( c2, tol * tol ) ) // Leading edge is not repeated.
        {
            for ( j = 0; j < n_cap * 2 - 1; j++ )
            {
                vtess.push_back( vlelow + TMAGIC * j / (n_cap -1) );
            }
        }

        // Sort parameters
        std::sort( vtess.begin(), vtess.end() );

        // Remove duplicate parameters
        vector < double >::iterator sit;
        sit=std::unique( vtess.begin(), vtess.end() );
        vtess.resize( distance( vtess.begin(), sit ) );
    }
    else if ( IsMagicVParm() && IsHalfBOR() ) // This case applies to upper/lower bodies of revolution
    {
        vmin += TMAGIC;
        vmax -= TMAGIC;

        vtess.resize(nv);
        int j = 0;
        if ( degen )
        {
            vtess[j] = vabsmin;
            j++;
        }
        for ( ; j < nv; ++j )
        {
            vtess[j] = vmin + ( vmax - vmin ) * Cluster( static_cast<double>( j ) / ( nv - 1 ), m_TECluster, m_LECluster );
        }
        if ( degen )
        {
            vtess[ nv - 1 ] = vabsmax;
        }

        if ( degen ) // DegenGeom, don't tessellate blunt TE or LE.
        {
            return;
        }

        piecewise_curve_type c1, c2;
        m_Surface.get_vconst_curve( c1, vabsmin );
        m_Surface.get_vconst_curve( c2, vmin );

        // Note: piecewise_curve_type::abouteq test is based on distance squared.
        if ( !c1.abouteq( c2, tol * tol ) ) // V Min edge is not repeated.
        {
            for ( j = 0; j < n_cap; j++ )
            {
                vtess.push_back( vabsmin + TMAGIC * j / (n_cap -1) );
            }
        }

        m_Surface.get_vconst_curve( c1, vabsmax );
        m_Surface.get_vconst_curve( c2, vmax );

        if ( !c1.abouteq( c2, tol * tol ) ) // V Max edge is not repeated.
        {
            for ( j = 0; j < n_cap; j++ )
            {
                vtess.push_back( vmax + TMAGIC * j / (n_cap -1) );
            }
        }

        // Sort parameters
        std::sort( vtess.begin(), vtess.end() );

        // Remove duplicate parameters
        vector < double >::iterator sit;
        sit=std::unique( vtess.begin(), vtess.end() );
        vtess.resize( distance( vtess.begin(), sit ) );
    }
    else // Magic values not employed on this surface.
    {
        vtess.resize(nv);
        for ( int j = 0; j < nv; ++j )
        {
            vtess[j] = vmin + ( vmax - vmin ) * static_cast<double>( j ) / ( nv - 1 );
        }
    }
}

void VspSurf::GetWakeTECurve( piecewise_curve_type & curve ) const
{
    m_Surface.get_vconst_curve( curve, 0 );
}

// FeaDome::UpdateDrawObjs
// Geom::UpdateTesselate
void VspSurf::Tesselate( int num_u, int num_v, vector< vector< vec3d > > & pnts, vector< vector< vec3d > > & norms, vector< vector< vec3d > > & uw_pnts, const int &n_cap, const int &n_default, bool degen, const int & n_ref ) const
{
    vector<int> num_u_vec( GetNumSectU(), num_u );
    std::vector<int> umerge = std::vector<int>();
    Tesselate( num_u_vec, num_v, pnts, norms, uw_pnts, n_cap, n_default, degen, umerge, n_ref );
}

// Geom::UpdateSplitTesselate
void VspSurf::SplitTesselate( int num_u, int num_v, vector< vector< vector< vec3d > > > & pnts, vector< vector< vector< vec3d > > > & norms, const int &n_cap, const int &n_default ) const
{
    vector<int> num_u_vec( GetNumSectU(), num_u );
    SplitTesselate( num_u_vec, num_v, pnts, norms, n_cap, n_default );
}

// VspSurf::Tesselate
// FuselageGeom::UpdateTesselate
// PropGeom::UpdateTesselate
// StackGeom::UpdateTesselate
// WingGeom::UpdateTesselate
void VspSurf::Tesselate( const vector<int> &num_u, int num_v, std::vector< vector< vec3d > > & pnts,  std::vector< vector< vec3d > > & norms,  std::vector< vector< vec3d > > & uw_pnts, const int &n_cap, const int &n_default, bool degen, const std::vector<int> & umerge, const int & n_ref ) const
{
    if( m_Surface.number_u_patches() == 0 || m_Surface.number_v_patches() == 0 )
    {
        return;
    }

    std::vector<double> u, v;

    MakeVTess( num_v, v, n_cap, degen, n_ref );
    MakeUTess( u, num_u, umerge, n_cap, n_default, n_ref );

    Tesselate( u, v, pnts, norms, uw_pnts );
}

// VspSurf::SplitTesselate
// FuselageGeom::UpdateSplitTesselate
// PropGeom::UpdateSplitTesselate
// StackGeom::UpdateSplitTesselate
// WingGeom::UpdateSplitTesselate
void VspSurf::SplitTesselate( const vector<int> &num_u, int num_v, std::vector< vector< vector< vec3d > > > & pnts,  std::vector< vector< vector< vec3d > > > & norms, const int &n_cap, const int &n_default, const std::vector<int> & umerge ) const
{
    if( m_Surface.number_u_patches() == 0 || m_Surface.number_v_patches() == 0 )
    {
        return;
    }

    std::vector<double> u, v;

    MakeVTess( num_v, v, n_cap, false, 0 );
    MakeUTess( u, num_u, umerge, n_cap, n_default, 0 );

    SplitTesselate( m_UFeature, m_WFeature, u, v, pnts, norms );
}

// VspSurf::SplitTesselate
// VspSurf::Tesselate
// Low level routine that actually calls Code-Eli to evaluate grid of points.
// No smarts about what U/V tess to work on, just evaluates what it is told.
// Also called by SplitTess below.
void VspSurf::Tesselate( const vector<double> &u, const vector<double> &v, std::vector< vector< vec3d > > & pnts,  std::vector< vector< vec3d > > & norms,  std::vector< vector< vec3d > > & uw_pnts ) const
{
    if ( u.size() == 0 || v.size() == 0 )
    {
        printf( "ERROR: Empty U or V vectors \n\tFile: %s \tLine:%d\n", __FILE__, __LINE__ );
        return;
    }

    unsigned int nu = (unsigned int)u.size();
    unsigned int nv = (unsigned int)v.size();

    vector < vector < surface_point_type > > ptmat, nmat;

    m_Surface.f_pt_normal_grid( u, v, ptmat, nmat);

    // resize pnts and norms
    pnts.resize( nu );
    norms.resize( nu );
    uw_pnts.resize( nu );
    for ( surface_index_type i = 0; i < nu; ++i )
    {
        pnts[i].resize( nv );
        norms[i].resize( nv );
        uw_pnts[i].resize( nv );

        for ( surface_index_type j = 0; j < nv; j++ )
        {
            pnts[i][j] = ptmat[i][j];

            vec3d norm = nmat[i][j];
            if ( norm.mag() < 1e-6 ) // Zero normal vector
            {
                // The strip through this parameter has no area, so its normal has to come from
                // off the strip.  FindNearbyNorm decides where from; all the block supplies is a
                // tie-break.  Tesselate is handed one block at a time, already split at its
                // feature lines, so at the low edge of a block the surface lies up and at the
                // high edge it lies down.
                //
                // This replaces four hard coded tests against TMAGIC and the half way point of W,
                // which only described where a wing keeps its degenerate strips.
                double dv = 1.0;
                if ( j == nv - 1 )
                {
                    dv = -1.0;
                }

                double du = 1.0;
                if ( i == nu - 1 )
                {
                    du = -1.0;
                }

                FindNearbyNorm( u[i], v[j], du, dv, norm );
            }

            if ( m_FlipNormal )
            {
                norms[i][j] = -1.0 * norm;
            }
            else
            {
                norms[i][j] = norm;
            }
            uw_pnts[i][j].set_xyz( u[i], v[j], 0.0 );
        }
    }
}

// VspSurf::SplitTesselate
// Low level SplitTesselate
// Does not figure out what U/V tess to work on, just does what it is told
// Splits at split lines, returning 3D vectors of results for patches.
void VspSurf::SplitTesselate( const vector<double> &usplit, const vector<double> &vsplit, const vector<double> &u, const vector<double> &v, std::vector< vector< vector< vec3d > > > & pnts,  std::vector< vector< vector< vec3d > > > & norms ) const
{
    if ( usplit.size() == 0 || vsplit.size() == 0 )
    {
        printf( "ERROR: Empty U or V split \n\tFile: %s \tLine:%d\n", __FILE__, __LINE__ );
        return;
    }
    vector < int > iusplit;
    iusplit.resize( usplit.size() );

    for ( int i = 0; i < usplit.size(); i++ )
    {
        double d = std::numeric_limits < double > ::max();

        int j = 0;
        if ( i > 0 )
        {
            j = iusplit[ i - 1 ];
        }
        for ( ; j < u.size(); j++ )
        {
            double dnew = std::abs( u[j] - usplit[i] );
            if ( dnew < d )
            {
                d = dnew;
                iusplit[i] = j;
            }
        }
    }

    vector < int > ivsplit;
    ivsplit.resize( vsplit.size() );

    for ( int i = 0; i < vsplit.size(); i++ )
    {
        double d = std::numeric_limits < double > ::max();

        int j = 0;
        if ( i > 0 )
        {
            j = ivsplit[ i - 1 ];
        }
        for ( ; j < v.size(); j++ )
        {
            double dnew = std::abs( v[j] - vsplit[i] );
            if ( dnew < d )
            {
                d = dnew;
                ivsplit[i] = j;
            }
        }
    }

    unsigned int nu = usplit.size() - 1;
    unsigned int nv = vsplit.size() - 1;

    unsigned int n = nu * nv;

    pnts.resize( n );
    norms.resize( n );

    vector< vector< vec3d > > uw_pnts;

    int k = 0;
    for ( int i = 0; i < nu; i++ )
    {
        vector < double > usubs( u.begin() + iusplit[i], u.begin() + iusplit[i+1] + 1 );

        for ( int j = 0; j < nv; j++ )
        {
            vector < double > vsubs( v.begin() + ivsplit[j], v.begin() + ivsplit[j+1] + 1 );

            Tesselate( usubs, vsubs, pnts[k], norms[k], uw_pnts );
            k++;
        }
    }
}

int VspSurf::TessULine( double u, std::vector < vec3d > &pnts, double tol ) const
{
    VspCurve c;
    GetUConstCurve( c, u );

    // Use WFeature points as starting point for adaptation for U lines because file-type
    // XSecs can be made of a large number of segments and using them would be inefficient.
    pnts.clear();
    vector < double > tout;
    return c.TessBreaks( m_WFeature, pnts, tout, tol, 10 );
}

int VspSurf::TessUFeatureLine( int iu, std::vector < vec3d > &pnts, double tol ) const
{
    double u = m_UFeature[ iu ];

    return TessULine( u, pnts, tol );
}

int VspSurf::TessWFeatureLine( int iw, std::vector < vec3d > &pnts, double tol ) const
{
    double v = m_WFeature[ iw ];

    VspCurve c;
    GetWConstCurve( c, v );

    // Use segment boundary points as starting point for adaptation for W lines because
    // not all segment boundaries are features and this helps resolve behavior along a body.
    vector < double > upts;
    m_Surface.get_pmap_u( upts );

    pnts.clear();
    vector < double > tout;
    return c.TessBreaks( upts, pnts, tout, tol, 10 );
}

// void VspSurf::TessAdaptLine( double umin, double umax, double wmin, double wmax, std::vector< vec3d > & pnts, double tol, int Nlimit ) const
// {
//     vec3d pmin = CompPnt( umin, wmin );
//     vec3d pmax = CompPnt( umax, wmax );
//
//     TessAdaptLine( umin, umax, wmin, wmax, pmin, pmax, pnts, tol, Nlimit );
//
//     pnts.push_back( pmax );
// }
//
// void VspSurf::TessAdaptLine( double umin, double umax, double wmin, double wmax, const vec3d & pmin, const vec3d & pmax, std::vector< vec3d > & pnts, double tol, int Nlimit, int Nadapt ) const
// {
//     double umid = ( umin + umax ) * 0.5;
//     double wmid = ( wmin + wmax ) * 0.5;
//
//     vec3d pmid = CompPnt( umid, wmid );
//
//     double len = dist( pmin, pmax );
//     double d = dist_pnt_2_line( pmin, pmax, pmid ) / len;
//
//     if ( ( len > DBL_EPSILON && d > tol && Nlimit > 0 ) || Nadapt < 2 )
//     {
//         TessAdaptLine( umin, umid, wmin, wmid, pmin, pmid, pnts, tol, Nlimit - 1, Nadapt + 1 );
//         TessAdaptLine( umid, umax, wmid, wmax, pmid, pmax, pnts, tol, Nlimit - 1, Nadapt + 1 );
//     }
//     else
//     {
//         pnts.push_back( pmin );
//         pnts.push_back( pmid );
//     }
// }

void VspSurf::BuildSimpleFeatureLines()
{
    m_Surface.get_pmap_uv( m_UFeature, m_WFeature );
}

void VspSurf::BuildFeatureLines( bool force_xsec_flag)
{
    if ( m_Surface.number_u_patches() > 0 && m_Surface.number_v_patches() > 0 )
    {
        // Detect feature lines, clear()'s both vectors as first step. Any derivative vectors with
        // angle larger than acos(1-0.01)~8.1 deg will be considered a feature edge.
        m_Surface.find_interior_feature_edges( m_UFeature, m_WFeature, 0.01 );

        // Add start/end curves.
        double umin = m_Surface.get_u0();
        double umax = m_Surface.get_umax();
        double urng = umax - umin;

        if ( GetSurfType() == vsp::WING_SURF || force_xsec_flag )
        {
            // Forget result of find_interior_feature_edges above.
            m_UFeature.clear();

            // Force all patch boundaries in u direction.
            // umin and umax are close to integers, but might not be exactly.  Furthermore, this code does not
            // guarantee that umax is added.
            for ( double u = umin; u <= umax; u++ )
            {
                m_UFeature.push_back( u );
            }
        }

        // Make sure start/end are always included.
        m_UFeature.push_back( umin );
        m_UFeature.push_back( umax );

        // Add start/mid/end curves.
        double vmin = m_Surface.get_v0();
        double vmax = m_Surface.get_vmax();
        double vrng = vmax - vmin;
        double vmid = vmin + vrng * 0.5;

        m_WFeature.push_back( vmin );
        m_WFeature.push_back( vmid );
        m_WFeature.push_back( vmax );

        // If fuse-type, add .25 and .75 curves.
        if ( GetSurfType() != vsp::WING_SURF )
        {
            m_WFeature.push_back( vmin + 0.25 * vrng );
            m_WFeature.push_back( vmin + 0.75 * vrng );
        }
        else
        {
            if ( IsHalfBOR() )
            {
                m_WFeature.push_back(vmin + TMAGIC);
                m_WFeature.push_back(vmax - TMAGIC);
            }
            else
            {
                m_WFeature.push_back(vmin + TMAGIC);
                m_WFeature.push_back(vmid - TMAGIC);
                m_WFeature.push_back(vmid + TMAGIC);
                m_WFeature.push_back(vmax - TMAGIC);
            }
        }

        // Sort feature parameters
        std::sort( m_UFeature.begin(), m_UFeature.end() );
        std::sort( m_WFeature.begin(), m_WFeature.end() );

        // Remove duplicate feature parameters
        vector < double >::iterator sit;
        sit=std::unique( m_UFeature.begin(), m_UFeature.end() );
        m_UFeature.resize( distance( m_UFeature.begin(), sit ) );
        sit=std::unique( m_WFeature.begin(), m_WFeature.end() );
        m_WFeature.resize( distance( m_WFeature.begin(), sit ) );

        if ( m_UFeature.size() < 3 )
        {
            m_UFeature.push_back( umin + 0.5 * urng );

            // Sort feature parameters
            std::sort( m_UFeature.begin(), m_UFeature.end() );

            // Remove duplicate feature parameters
            sit=std::unique( m_UFeature.begin(), m_UFeature.end() );
            m_UFeature.resize( distance( m_UFeature.begin(), sit ) );
        }
    }
    else
    {
        m_UFeature.resize( 0 );
        m_WFeature.resize( 0 );
    }
}

bool VspSurf::CapUMin(int CapType, double len, double str, double offset, const vec3d &pt, bool swflag, double rad, double ogang, double pexp, double haack, bool trunc, bool shear, bool scaled)
{
    bool capped = CapUHandler( multicap_creator_type::CAP_UMIN, CapType, len, str, offset, pt, swflag, rad, ogang, pexp, haack, trunc, shear,
                        scaled );
    if ( capped )
    {
        m_CFDCapUMin = true;
    }
    return capped;
}

bool VspSurf::CapUMax(int CapType, double len, double str, double offset, const vec3d &pt, bool swflag, double rad, double ogang, double pexp, double haack, bool trunc, bool shear, bool scaled)
{
    bool capped = CapUHandler( multicap_creator_type::CAP_UMAX, CapType, len, str, offset, pt, swflag, rad, ogang, pexp, haack, trunc, shear,
                        scaled );
    if ( capped )
    {
        m_CFDCapUMax = true;
    }
    return capped;
}

// Code-Eli cap type for an end cap type, and whether an extended round cap extends past the leading
// and trailing edges.
static int MultiCapType( int CapType, bool &extle, bool &extte )
{
    int captype = multicap_creator_type::FLAT;

    extle = false;
    extte = false;

    switch( CapType ){
      case vsp::FLAT_END_CAP:
        captype = multicap_creator_type::FLAT;
        break;
      case vsp::ROUND_END_CAP:
        captype = multicap_creator_type::ROUND;
        break;
      case vsp::EDGE_END_CAP:
        captype = multicap_creator_type::EDGE;
        break;
      case vsp::SHARP_END_CAP:
        captype = multicap_creator_type::SHARP;
        break;
      case vsp::POINT_END_CAP:
        captype = multicap_creator_type::POINT;
        break;
      case vsp::ROUND_EXT_END_CAP_NONE:
        captype = multicap_creator_type::ROUND_EXT;
        break;
      case vsp::ROUND_EXT_END_CAP_LE:
        captype = multicap_creator_type::ROUND_EXT;
        extle = true;
        break;
      case vsp::ROUND_EXT_END_CAP_TE:
        captype = multicap_creator_type::ROUND_EXT;
        extte = true;
        break;
      case vsp::ROUND_EXT_END_CAP_BOTH:
        captype = multicap_creator_type::ROUND_EXT;
        extle = true;
        extte = true;
        break;
      case vsp::CONE_END_CAP:
        captype = multicap_creator_type::CONE;
        break;
      case vsp::OGIVE_END_CAP:
      case vsp::OGIVE_SURF_END_CAP:
        captype = multicap_creator_type::OGIVE;
        break;
      case vsp::POWER_LAW_END_CAP:
      case vsp::VON_KARMAN_END_CAP:
      case vsp::SEARS_HAACK_END_CAP:
        captype = multicap_creator_type::PROFILE;
        break;
    }
    return captype;
}

// Code-Eli profile for a profile end cap type.
static int MultiCapProfile( int CapType )
{
    if ( CapType == vsp::VON_KARMAN_END_CAP )
    {
        return multicap_creator_type::VON_KARMAN;
    }
    if ( CapType == vsp::SEARS_HAACK_END_CAP )
    {
        return multicap_creator_type::SEARS_HAACK;
    }
    return multicap_creator_type::POWER_LAW;
}

// Give cc the height of an extended round cap on the edge with control point rows edg and edgnext, and find
// where the edge is to be split, wlow and wup, where the cap is highest.  wmax is the edge's last w.  False
// where the edge gives no curve.
static bool RoundExtConditions( const piecewise_curve_type &edg, const piecewise_curve_type &edgnext, double wmax,
                                multicap_creator_type &cc, bool extle, bool extte, double len, double str,
                                const surface_point_type &p, bool swflag, double &wlow, double &wup )
{
    piecewise_curve_type b, e, d, dsq;

    cc.set_ext_conditions( extle, extte );

    bool rtn_flag = cc.set_conditions( edg, edgnext, multicap_creator_type::FLAT, 1.0, len, 0, str, p, swflag );
    if ( rtn_flag )
    {
        rtn_flag = cc.create_curve( b );
    }

    if ( rtn_flag )
    {
        rtn_flag = cc.set_conditions( edg, edgnext, multicap_creator_type::ROUND, 1.0, len, 0, str, p, swflag );
    }
    if ( rtn_flag )
    {
        rtn_flag = cc.create_curve( e );
    }

    if ( !rtn_flag )
    {
        return false;
    }

    // Height of the round cap across the forward direction.
    b.scale( -1.0 );
    d.sum( b, e );
    cc.remove_forward_component( d );
    dsq.square( d );

    typedef piecewise_curve_type::onedpiecewisecurve onedpwc;
    typedef onedpwc::point_type onedpt;
    onedpwc objfun;

    objfun = dsq.sumcompcurve();

    // Negate to allow minimization instead of maximization.
    objfun.scale( -1.0 );

    cc.dirty_prep(); // Needed because the caller splits the edge and needs it re-loaded later.

    double utmax;
    double hmax = sqrt( -1.0 * eli::geom::intersect::minimum_dimension( utmax, objfun, 0 ) );

    double xloc;

    wlow = utmax;
    wup = wmax - ( utmax - 0.0 );

    typedef onedpwc::curve_type onedcurve_type;
    onedcurve_type c;

    onedpt onedp;
    objfun.get( c, 1 );
    onedp = c.get_control_point( 0 );
    double h_start = sqrt( -onedp.x() );

    objfun.get( c, objfun.number_segments() - 2 );
    onedp = c.get_control_point( c.degree() );
    double h_end = sqrt( -onedp.x() );

    // Need to pass wlow (which we do) and then search for i_hmax internally after surface has been split,
    // flipped, and matched top to bottom.  This matching is likely throwing off the patch count.
    cc.set_h_vals( wlow, hmax, h_start, h_end );

    return true;
}

// Give cc the frame a surface is built in, axis and up, for its umax or umin end.  The surface runs along
// axis, so away from the body is along axis at its umax end and against it at its umin end, where the
// surface does not say.
static void CapFrameConditions( bool frame, const vec3d &axis, const vec3d &up, bool umax, multicap_creator_type &cc )
{
    if ( !frame )
    {
        return;
    }

    vec3d out = axis;
    if ( !umax )
    {
        out = -1.0 * axis;
    }

    surface_point_type a, u;
    a << out.x(), out.y(), out.z();
    u << up.x(), up.y(), up.z();
    cc.set_frame_conditions( a, u );
}

bool VspSurf::CapUHandler(int whichCap, int CapType, double len, double str, double offset, const vec3d &pt, bool swflag, double rad, double ogang, double pexp, double haack, bool trunc, bool shear, bool scaled)
{
    if (CapType == vsp::NO_END_CAP)
    {
      ResetUSkip();
      return false;
    }
    multicap_creator_type cc;
    bool rtn_flag;

    bool extle, extte;
    int captype = MultiCapType( CapType, extle, extte );

    surface_point_type p;
    p << pt.x(), pt.y(), pt.z();

    if ( captype == multicap_creator_type::ROUND_EXT )
    {
        piecewise_curve_type edg, edgnext;
        multicap_creator_type::get_edge_curves( m_Surface, (typename multicap_creator_type::edge_cap_identifier) whichCap, edg, edgnext );

        double wlow, wup;
        // No cap where the edge gives no curve, such as an edge closed to a point.
        if ( !RoundExtConditions( edg, edgnext, m_Surface.get_vmax(), cc, extle, extte, len, str, p, swflag, wlow, wup ) )
        {
            ResetUSkip();
            return false;
        }

        SplitW( wup );
        SplitW( wlow );
    }

    rtn_flag = cc.set_conditions(m_Surface, captype, 1.0, (typename multicap_creator_type::edge_cap_identifier) whichCap, len, offset, str, p, swflag );
    cc.set_cone_conditions( rad );
    cc.set_ogive_conditions( ogang, CapType == vsp::OGIVE_SURF_END_CAP );
    cc.set_profile_conditions( MultiCapProfile( CapType ), pexp, haack );
    cc.set_truncate_conditions( trunc );
    cc.set_shear_conditions( shear );
    cc.set_scaled_conditions( scaled );
    CapFrameConditions( m_CapFrameFlag, m_CapAxis, m_CapUp, whichCap == multicap_creator_type::CAP_UMAX, cc );

    if ( whichCap == multicap_creator_type::CAP_UMAX )
    {
        m_UMapping.CapMax();
    }
    else
    {
        m_UMapping.CapMin();
    }

    if (!rtn_flag)
    {
      ResetUSkip();
      return false;
    }

    rtn_flag = cc.create(m_Surface);

    if (!rtn_flag)
    {
      ResetUSkip();
      return false;
    }

    if ( whichCap == multicap_creator_type::CAP_UMIN )
    {
        m_Surface.set_u0( 0.0 );
    }

    ResetUSkip();
    return true;
}

// Give cc the cap of type capType on the umax or umin end of surface s, of length len and offset offset, in
// the frame axis and up where frame is set.  The cap depends only on the end's row of control points and the
// row next to it.
static bool EdgeCapConditions( const piecewise_surface_type &s, bool umax, int capType, double len, double str,
                               double offset, bool swflag, bool frame, const vec3d &axis, const vec3d &up,
                               multicap_creator_type &cc )
{
    if ( capType == vsp::NO_END_CAP )
    {
        return false;
    }

    bool extle, extte;
    int captype = MultiCapType( capType, extle, extte );

    typename multicap_creator_type::edge_cap_identifier whichCap = multicap_creator_type::CAP_UMIN;
    if ( umax )
    {
        whichCap = multicap_creator_type::CAP_UMAX;
    }

    if ( s.number_u_patches() == 0 || s.number_v_patches() == 0 )
    {
        return false;
    }

    piecewise_curve_type edg, edgnext;
    multicap_creator_type::get_edge_curves( s, whichCap, edg, edgnext );

    surface_point_type p;
    p << 0, 0, 0;

    if ( captype == multicap_creator_type::ROUND_EXT )
    {
        double wlow, wup;
        RoundExtConditions( edg, edgnext, s.get_vmax(), cc, extle, extte, len, str, p, swflag, wlow, wup );

        edg.split( wup );
        edg.split( wlow );
        edgnext.split( wup );
        edgnext.split( wlow );
    }

    if ( !cc.set_conditions( edg, edgnext, captype, 1.0, len, offset, str, p, swflag ) )
    {
        return false;
    }
    CapFrameConditions( frame, axis, up, umax, cc );
    return true;
}

// Greatest height of the tip of a cap across the end's forward direction per unit non-dimensional length,
// and greatest distance it moves per unit non-dimensional offset, for a cap of non-dimensional length len.
bool VspSurf::CapScales( bool umax, int capType, double len, double str, bool swflag, double &lenscale, double &offscale ) const
{
    lenscale = 0.0;
    offscale = 0.0;

    multicap_creator_type cc;

    typedef piecewise_curve_type::onedpiecewisecurve onedpwc;
    onedpwc lensq, offsq;

    if ( !EdgeCapConditions( m_Surface, umax, capType, len, str, 0.0, swflag, m_CapFrameFlag, m_CapAxis, m_CapUp,
                             cc ) ||
         !cc.create_scale_sq_curves( lensq, offsq ) )
    {
        return false;
    }

    // Negate to allow minimization instead of maximization.
    lensq.scale( -1.0 );
    offsq.scale( -1.0 );

    double t;
    lenscale = sqrt( std::max( 0.0, -1.0 * eli::geom::intersect::minimum_dimension( t, lensq, 0 ) ) );
    offscale = sqrt( std::max( 0.0, -1.0 * eli::geom::intersect::minimum_dimension( t, offsq, 0 ) ) );
    return true;
}

// Where the tip of a cap of type capType, length len and offset offset reaches the middle of the umax or umin
// end: the point its length and offset place.  Found from the end before it is capped.
bool VspSurf::CapTipPnt( bool umax, int capType, double len, double str, double offset, bool swflag, vec3d &pnt ) const
{
    multicap_creator_type cc;
    if ( !EdgeCapConditions( m_Surface, umax, capType, len, str, offset, swflag, m_CapFrameFlag, m_CapAxis, m_CapUp,
                             cc ) )
    {
        return false;
    }

    piecewise_curve_type c;
    if ( !cc.create_curve( c ) )
    {
        return false;
    }

    surface_point_type p = c.f( ( c.get_t0() + c.get_tmax() ) * 0.5 );
    pnt.set_xyz( p.x(), p.y(), p.z() );
    return true;
}

void VspSurf::RollU( const double &u )
{
    m_Surface.split_u( u );

    vector < double > pmap;
    m_Surface.get_pmap_u( pmap );
    // Within tolerance of a joint, the split makes none; the roll is to the nearest joint.
    int iu = vector_find_nearest( pmap, u );

    m_Surface.roll_u( iu );

    m_UMapping.Roll( u );
}

void VspSurf::RollW( const double &w )
{
    m_Surface.split_v( w );

    vector < double > pmap;
    m_Surface.get_pmap_v( pmap );
    // Within tolerance of a joint, the split makes none; the roll is to the nearest joint.
    int iw = vector_find_nearest( pmap, w );

    m_Surface.roll_v( iw );
}

void VspSurf::SplitU( const double &u )
{
    m_Surface.split_u( u );
}

void VspSurf::SplitW( const double &w )
{
    m_Surface.split_v( w );
}

void VspSurf::JoinU( const VspSurf & sa, const VspSurf & sb )
{
    m_Surface.join_u( sa.m_Surface, sb.m_Surface );

    m_UMapping.Join( sa.m_UMapping, sb.m_UMapping );

    m_UMapMax = std::max( sa.m_UMapMax, sb.m_UMapMax );
}

void VspSurf::JoinW( const VspSurf & sa, const VspSurf & sb )
{
    m_Surface.join_v( sa.m_Surface, sb.m_Surface );
}

void VspSurf::SplitSurfs( vector< piecewise_surface_type > &surfvec, const vector < double > &usuppress, const vector < double > &wsuppress, vector< vector< UWRegion > > &regionvec ) const
{
    vector < double > usplits = m_UFeature;
    vector < double > wsplits = m_WFeature;

    vector_remove_vector( usplits, usuppress );
    vector_remove_vector( wsplits, wsuppress );

    SplitSurfsU( surfvec, usplits, regionvec );
    SplitSurfsW( surfvec, wsplits, regionvec );
}

void VspSurf::SplitSurfs( vector< piecewise_surface_type > &surfvec, const vector < double > &usuppress, const vector < double > &wsuppress ) const
{
    vector < double > usplits = m_UFeature;
    vector < double > wsplits = m_WFeature;

    vector_remove_vector( usplits, usuppress );
    vector_remove_vector( wsplits, wsuppress );

    SplitSurfsU( surfvec, usplits );
    SplitSurfsW( surfvec, wsplits );
}

void VspSurf::SplitSurfs( vector< piecewise_surface_type > &surfvec ) const
{
    SplitSurfsU( surfvec, m_UFeature );
    SplitSurfsW( surfvec, m_WFeature );
}

// Cut one surface's regions at a value given in the patch's own parameters.
//
// A region either falls wholly on one side of the cut or straddles it; a straddling region is
// divided in two.  The map itself does not change -- only the piece of the original that the
// region covers -- so the new extents come from running the cut back through the map.
static void SplitRegionsU( const vector< UWRegion > &in, double usplit,
                           vector< UWRegion > &lo, vector< UWRegion > &hi )
{
    for ( int i = 0; i < ( int )in.size(); i++ )
    {
        double a, b;
        in[i].PatchExtentU( a, b );

        if ( b <= usplit )
        {
            lo.push_back( in[i] );
        }
        else if ( a >= usplit )
        {
            hi.push_back( in[i] );
        }
        else
        {
            double ucut = in[i].ToOrigU( usplit );

            UWRegion r0 = in[i];
            UWRegion r1 = in[i];

            if ( in[i].m_USign > 0.0 )
            {
                r0.m_UMax = ucut;       // the patch runs the same way as the original
                r1.m_UMin = ucut;
            }
            else
            {
                r0.m_UMin = ucut;       // and the other way when it is reversed
                r1.m_UMax = ucut;
            }

            lo.push_back( r0 );
            hi.push_back( r1 );
        }
    }
}

static void SplitRegionsW( const vector< UWRegion > &in, double wsplit,
                           vector< UWRegion > &lo, vector< UWRegion > &hi )
{
    for ( int i = 0; i < ( int )in.size(); i++ )
    {
        double a, b;
        in[i].PatchExtentW( a, b );

        if ( b <= wsplit )
        {
            lo.push_back( in[i] );
        }
        else if ( a >= wsplit )
        {
            hi.push_back( in[i] );
        }
        else
        {
            double wcut = in[i].ToOrigW( wsplit );

            UWRegion r0 = in[i];
            UWRegion r1 = in[i];

            if ( in[i].m_WSign > 0.0 )
            {
                r0.m_WMax = wcut;
                r1.m_WMin = wcut;
            }
            else
            {
                r0.m_WMin = wcut;
                r1.m_WMax = wcut;
            }

            lo.push_back( r0 );
            hi.push_back( r1 );
        }
    }
}

// Where a split written in the original surface's parameters lands in a patch's own.
//
// A patch built by joining two pieces of the surface covers two disjoint stretches of the
// original, and the second of them sits at parameters that continue past the first -- so the
// value a feature line is written at says nothing about where that line falls on the patch
// until it is run back through the region map.  Comparing the two directly silently drops the
// line on the joined half and could cut the wrong place on a reversed one.
//
// One original value can land in more than one piece, so all of them are returned.  Splits
// that fall on a patch edge are not splits and are left out.
static void PatchSplitsW( const vector< UWRegion > &rv, double worig,
                          double v0, double vmax, vector < double > &splits )
{
    for ( int i = 0; i < ( int )rv.size(); i++ )
    {
        if ( worig > rv[i].m_WMin && worig < rv[i].m_WMax )
        {
            double w = rv[i].ToPatchW( worig );

            if ( w > v0 && w < vmax )
            {
                splits.push_back( w );
            }
        }
    }
}

static void PatchSplitsU( const vector< UWRegion > &rv, double uorig,
                          double u0, double umax, vector < double > &splits )
{
    for ( int i = 0; i < ( int )rv.size(); i++ )
    {
        if ( uorig > rv[i].m_UMin && uorig < rv[i].m_UMax )
        {
            double u = rv[i].ToPatchU( uorig );

            if ( u > u0 && u < umax )
            {
                splits.push_back( u );
            }
        }
    }
}

void SplitSurfsU( vector< piecewise_surface_type > &surfvec, const vector < double > &USplit,
                  vector< vector< UWRegion > > &regionvec )
{
    for ( int i = 0; i < USplit.size(); ++i )
    {
        vector < piecewise_surface_type > splitsurfvec;
        vector < vector < UWRegion > > splitregionvec;

        for ( int j = 0; j < surfvec.size(); j++ )
        {
            // A joined patch can see one original value in either of its two pieces, so the
            // pieces are worked over until none of them still contains it.  Kept in order, so
            // the numbering of the patches that come out does not depend on this.
            vector < piecewise_surface_type > q;
            vector < vector < UWRegion > > qr;

            q.push_back( std::move( surfvec[j] ) );
            qr.push_back( std::move( regionvec[j] ) );

            for ( int k = 0; k < ( int )q.size(); k++ )
            {
                vector < double > cuts;
                PatchSplitsU( qr[k], USplit[i], q[k].get_u0(), q[k].get_umax(), cuts );

                if ( cuts.empty() )
                {
                    continue;
                }

                piecewise_surface_type s1, s2;
                vector < UWRegion > r1, r2;

                s1 = std::move( q[k] );
                s1.split_u( s2, cuts[0] );
                SplitRegionsU( qr[k], cuts[0], r1, r2 );

                bool keep1 = ( s1.number_u_patches() > 0 && s1.number_v_patches() > 0 );
                bool keep2 = ( s2.number_u_patches() > 0 && s2.number_v_patches() > 0 );

                if ( keep1 && keep2 )
                {
                    q[k] = std::move( s1 );
                    qr[k] = std::move( r1 );
                    q.insert( q.begin() + k + 1, std::move( s2 ) );
                    qr.insert( qr.begin() + k + 1, std::move( r2 ) );
                    k--;
                }
                else if ( keep1 )
                {
                    q[k] = std::move( s1 );
                    qr[k] = std::move( r1 );
                    k--;
                }
                else if ( keep2 )
                {
                    q[k] = std::move( s2 );
                    qr[k] = std::move( r2 );
                    k--;
                }
                else
                {
                    q.erase( q.begin() + k );
                    qr.erase( qr.begin() + k );
                    k--;
                }
            }

            for ( int k = 0; k < ( int )q.size(); k++ )
            {
                splitsurfvec.push_back( std::move( q[k] ) );
                splitregionvec.push_back( std::move( qr[k] ) );
            }
        }
        surfvec.swap( splitsurfvec );
        regionvec.swap( splitregionvec );
    }
}

void SplitSurfsW( vector< piecewise_surface_type > &surfvec, const vector < double > &WSplit,
                  vector< vector< UWRegion > > &regionvec )
{
    for ( int i = 0; i < WSplit.size(); ++i )
    {
        vector < piecewise_surface_type > splitsurfvec;
        vector < vector < UWRegion > > splitregionvec;

        for ( int j = 0; j < surfvec.size(); j++ )
        {
            // A joined patch can see one original value in either of its two pieces, so the
            // pieces are worked over until none of them still contains it.  Kept in order, so
            // the numbering of the patches that come out does not depend on this.
            vector < piecewise_surface_type > q;
            vector < vector < UWRegion > > qr;

            q.push_back( std::move( surfvec[j] ) );
            qr.push_back( std::move( regionvec[j] ) );

            for ( int k = 0; k < ( int )q.size(); k++ )
            {
                vector < double > cuts;
                PatchSplitsW( qr[k], WSplit[i], q[k].get_v0(), q[k].get_vmax(), cuts );

                if ( cuts.empty() )
                {
                    continue;
                }

                piecewise_surface_type s1, s2;
                vector < UWRegion > r1, r2;

                s1 = std::move( q[k] );
                s1.split_v( s2, cuts[0] );
                SplitRegionsW( qr[k], cuts[0], r1, r2 );

                bool keep1 = ( s1.number_u_patches() > 0 && s1.number_v_patches() > 0 );
                bool keep2 = ( s2.number_u_patches() > 0 && s2.number_v_patches() > 0 );

                if ( keep1 && keep2 )
                {
                    q[k] = std::move( s1 );
                    qr[k] = std::move( r1 );
                    q.insert( q.begin() + k + 1, std::move( s2 ) );
                    qr.insert( qr.begin() + k + 1, std::move( r2 ) );
                    k--;
                }
                else if ( keep1 )
                {
                    q[k] = std::move( s1 );
                    qr[k] = std::move( r1 );
                    k--;
                }
                else if ( keep2 )
                {
                    q[k] = std::move( s2 );
                    qr[k] = std::move( r2 );
                    k--;
                }
                else
                {
                    q.erase( q.begin() + k );
                    qr.erase( qr.begin() + k );
                    k--;
                }
            }

            for ( int k = 0; k < ( int )q.size(); k++ )
            {
                splitsurfvec.push_back( std::move( q[k] ) );
                splitregionvec.push_back( std::move( qr[k] ) );
            }
        }
        surfvec.swap( splitsurfvec );
        regionvec.swap( splitregionvec );
    }
}

void SplitSurfsU( vector< piecewise_surface_type > &surfvec, const vector < double > &USplit )
{
    for ( int i = 0; i < USplit.size(); ++i )
    {
        vector < piecewise_surface_type > splitsurfvec;
        for ( int j = 0; j < surfvec.size(); j++ )
        {
            piecewise_surface_type s, s2;

            s = std::move( surfvec[j] );

            if ( s.get_u0() < USplit[i] && s.get_umax() > USplit[i] )
            {
                s.split_u( s2, USplit[i] );

                if ( s.number_u_patches() > 0 && s.number_v_patches() > 0 )
                {
                    splitsurfvec.push_back( std::move( s ) );
                }
                if ( s2.number_u_patches() > 0 && s2.number_v_patches() > 0 )
                {
                    splitsurfvec.push_back( std::move( s2 ) );
                }
            }
            else
            {
                splitsurfvec.push_back( std::move( s ) );
            }
        }
        surfvec.swap( splitsurfvec );
    }
}

void SplitSurfsW( vector< piecewise_surface_type > &surfvec, const vector < double > &WSplit )
{
    for ( int i = 0; i < WSplit.size(); ++i )
    {
        vector < piecewise_surface_type > splitsurfvec;
        for ( int j = 0; j < surfvec.size(); j++ )
        {
            piecewise_surface_type s, s2;

            s = std::move( surfvec[j] );

            if ( s.get_v0() < WSplit[i] && s.get_vmax() > WSplit[i] )
            {
                s.split_v( s2, WSplit[i] );

                if ( s.number_u_patches() > 0 && s.number_v_patches() > 0 )
                {
                    splitsurfvec.push_back( std::move( s ) );
                }
                if ( s2.number_u_patches() > 0 && s2.number_v_patches() > 0 )
                {
                    splitsurfvec.push_back( std::move( s2 ) );
                }
            }
            else
            {
                splitsurfvec.push_back( std::move( s ) );
            }
        }
        surfvec.swap( splitsurfvec );
    }
}

void VspSurf::TrimU( double u, bool before )
{
    piecewise_surface_type s1, s2;

    m_Surface.split_u( s1, s2, u );

    if ( before )
    {
        m_Surface = s1;
    }
    else
    {
        s2.set_u0( 0.0 );
        m_Surface = s2;
    }

    m_UMapping.Trim( u, before );
}

void VspSurf::TrimV( double v, bool before )
{
    piecewise_surface_type s1, s2;

    m_Surface.split_v( s1, s2, v );

    if ( before )
    {
        m_Surface = s1;
    }
    else
    {
        s2.set_v0( 0.0 );
        m_Surface = s2;
    }
}

void VspSurf::TrimClosedV( double vstart, double vend )
{
    piecewise_surface_type s;

    if ( vstart != vend )
    {
        if ( m_Surface.trim_v( vstart, vend, s ) ) // Success.
        {
            m_Surface = s;
        }
    }
}

// Whether a patch encloses no area: every control point of |Su x Sv|^2 vanishes, which Code-Eli
// tests exactly.  A patch of degree zero one way is a curve or a point, with no area and no
// derivative that way for the test to ask about -- degenerate_area throws on it -- so it is
// answered directly.
static bool PatchHasNoArea( const surface_patch_type *patch )
{
    if ( patch->degree_u() == 0 || patch->degree_v() == 0 )
    {
        return true;
    }
    return patch->degenerate_area( 1.0e-10 );
}

// Check for degenerate patches by looking for coincident corners and edges.
// This will return false for normal watertight surfaces, so it should only be
// used to test patches from split surfaces.
bool VspSurf::CheckValidPatch( const piecewise_surface_type &surf )
{
    if ( surf.number_u_patches() == 0 || surf.number_v_patches() == 0 )
    {
        // Empty surface.
        return false;
    }

    double umin, vmin, umax, vmax;
    surf.get_parameter_min( umin, vmin );
    surf.get_parameter_max( umax, vmax );

    surface_point_type p1( surf.f( umin, vmin ) );
    surface_point_type p2( surf.f( umax, vmin ) );
    surface_point_type p3( surf.f( umax, vmax ) );
    surface_point_type p4( surf.f( umin, vmax ) );

    double d1 = ( p2 - p1 ).norm();
    double d2 = ( p3 - p2 ).norm();
    double d3 = ( p4 - p3 ).norm();
    double d4 = ( p1 - p4 ).norm();

    double tol = 1.0e-8;

    if ( ( d1 < tol && d2 < tol ) || ( d2 < tol && d3 < tol ) || ( d3 < tol && d4 < tol ) || ( d4 < tol && d1 < tol ) )
    {
        // Degenerate surface, skip it.
        // Two consecutive edges have collapsed, i.e. three corners are coincident.
        return false;
    }

    piecewise_curve_type c1, c2;
    surf.get_umin_bndy_curve( c1 );
    surf.get_umax_bndy_curve( c2 );

    // Note: piecewise_curve_type::abouteq test is based on distance squared.
    if ( c1.abouteq( c2, tol * tol ) )
    {
        // Degenerate surface, skip it.
        // Opposite edges are equal.
        return false;
    }

    surf.get_vmin_bndy_curve( c1 );
    surf.get_vmax_bndy_curve( c2 );

    if ( c1.abouteq( c2, tol * tol ) )
    {
        // Degenerate surface, skip it.
        // Opposite edges are equal.
        return false;
    }

    // A patch that encloses no area is not a surface, whatever its outline looks like, and
    // nothing downstream can make anything of it: the distance map flattens it to a singular
    // system, and every triangle built on it is degenerate.
    //
    // The tests above do not see these.  The ones that come off a wing tip have a whole side
    // collapsed to a point, and their other three sides all lie along one curve -- the long
    // side retraces exactly what the two short ones cover, so the boundary runs out and back
    // and encloses nothing.  Their corners are distinct and no two opposite edges are equal,
    // so both earlier tests pass them.
    //
    // Rather than try to enumerate the ways an outline can fold, ask the surface for the one
    // thing that has to be true of it: it must have area.  The area integrand is never
    // negative, so it integrates to zero exactly when it is everywhere zero, and there is no
    // need to integrate to find that out -- it is enough that every control point of
    // |Su x Sv|^2 vanish.  Code-Eli builds that surface exactly.  Nothing here depends on how
    // the patch is oriented or how big the model is.
    //
    // A surface has area if any one of its patches does.
    bool anyarea = false;

    for ( int ip = 0; ip < surf.number_u_patches() && !anyarea; ip++ )
    {
        for ( int jp = 0; jp < surf.number_v_patches() && !anyarea; jp++ )
        {
            const surface_patch_type *patch = surf.get_patch( ip, jp );

            if ( patch && !PatchHasNoArea( patch ) )
            {
                anyarea = true;
            }
        }
    }

    if ( !anyarea )
    {
        // Collapsed onto a curve, or onto a point.
        return false;
    }

    // Passed all tests, valid surface.
    return true;
}

// Keep the tessellation lines that fall within a split piece of a surface, and make sure
// the piece's own edges are among them.  Splitting happens along feature lines, which are
// usually tessellation lines too, but the ends have to be there either way.
// Merge a list of parameter values, dropping ones that repeat.  The seam between two
// pieces of a joined patch is a boundary of both, so it arrives twice.
static void SortUniqueTess( vector < double > &v )
{
    std::sort( v.begin(), v.end() );

    if ( v.size() < 2 )
    {
        return;
    }

    double tol = 1.0e-6 * ( v.back() - v.front() );

    vector < double > out;
    out.push_back( v[0] );

    for ( int i = 1; i < ( int )v.size(); i++ )
    {
        if ( v[i] > out.back() + tol )
        {
            out.push_back( v[i] );
        }
    }

    // Reversing a region can turn a zero into a negative zero, which compares equal but
    // prints as "-0".  Nothing downstream should have to wonder about that.
    for ( int i = 0; i < ( int )out.size(); i++ )
    {
        if ( out[i] == 0.0 )
        {
            out[i] = 0.0;
        }
    }

    v = out;
}

// The Geom's tessellation lines are given in the Geom's parameters.  A patch may cover more
// than one piece of that surface, and may carry a piece reversed, so each piece is clipped
// against the part of the original it covers and then converted to the patch's parameters.
// For a patch that is a plain piece this comes out the same as clipping against the patch's
// own range.
static void ClipTessRegionsU( const vector < double > &tess, const vector < UWRegion > &rv,
                              vector < double > &clipped )
{
    clipped.clear();

    for ( int i = 0; i < ( int )rv.size(); i++ )
    {
        double lo = rv[i].m_UMin;
        double hi = rv[i].m_UMax;
        double tol = 1.0e-6 * ( hi - lo );

        double plo, phi;
        rv[i].PatchExtentU( plo, phi );

        clipped.push_back( plo );
        clipped.push_back( phi );

        for ( int j = 0; j < ( int )tess.size(); j++ )
        {
            if ( tess[j] > lo + tol && tess[j] < hi - tol )
            {
                clipped.push_back( rv[i].ToPatchU( tess[j] ) );
            }
        }
    }

    SortUniqueTess( clipped );
}

static void ClipTessRegionsW( const vector < double > &tess, const vector < UWRegion > &rv,
                              vector < double > &clipped )
{
    clipped.clear();

    for ( int i = 0; i < ( int )rv.size(); i++ )
    {
        double lo = rv[i].m_WMin;
        double hi = rv[i].m_WMax;
        double tol = 1.0e-6 * ( hi - lo );

        double plo, phi;
        rv[i].PatchExtentW( plo, phi );

        clipped.push_back( plo );
        clipped.push_back( phi );

        for ( int j = 0; j < ( int )tess.size(); j++ )
        {
            if ( tess[j] > lo + tol && tess[j] < hi - tol )
            {
                clipped.push_back( rv[i].ToPatchW( tess[j] ) );
            }
        }
    }

    SortUniqueTess( clipped );
}

// A patch that is a plain piece of the surface, the same way round.
static vector < UWRegion > MakeIdentityRegion( double u0, double u1, double w0, double w1 )
{
    vector < UWRegion > rv( 1 );

    rv[0].m_UMin = u0;
    rv[0].m_UMax = u1;
    rv[0].m_WMin = w0;
    rv[0].m_WMax = w1;

    return rv;
}

// Add t to lines unless a line within tol of it is there already.
static void AddLine( vector < double > &lines, double t, double tol )
{
    for ( int i = 0; i < ( int )lines.size(); i++ )
    {
        if ( std::abs( lines[i] - t ) <= tol )
        {
            return;
        }
    }

    lines.push_back( t );
}

static bool HasLine( const vector < double > &lines, double t, double tol )
{
    for ( int i = 0; i < ( int )lines.size(); i++ )
    {
        if ( std::abs( lines[i] - t ) <= tol )
        {
            return true;
        }
    }

    return false;
}

// Add a line that is not there already, and note it among those added.
static void AddNewLine( vector < double > &lines, double t, double tol, vector < double > &added )
{
    if ( !HasLine( lines, t, tol ) )
    {
        lines.push_back( t );
        added.push_back( t );
    }
}

// On a closed direction the seam is one line with two names; call it by its start.
static double SeamToStart( double t, double tmin, double tmax, bool closed, double tol )
{
    if ( closed && std::abs( t - tmax ) <= tol )
    {
        return tmin;
    }

    return t;
}

// Does the line at this u (or w) lie in the symmetry plane the mesher cuts a half mesh along?
//
// Sampled rather than solved: a body's lines are either in the plane along their whole length or
// nowhere near it, so a handful of stations settles it.
bool VspSurf::LineInSymPlane( bool uline, double t, double tol ) const
{
    const int nstation = 9;

    double smin = m_Surface.get_v0();
    double smax = m_Surface.get_vmax();
    if ( !uline )
    {
        smin = m_Surface.get_u0();
        smax = m_Surface.get_umax();
    }

    for ( int i = 0; i <= nstation; i++ )
    {
        double sp = smin + ( smax - smin ) * ( double )i / ( double )nstation;

        vec3d p;
        if ( uline )
        {
            p = CompPnt( t, sp );
        }
        else
        {
            p = CompPnt( sp, t );
        }

        if ( std::abs( p.y() ) > tol )
        {
            return false;
        }
    }

    return true;
}

// A patch may not close on itself, so a direction the surface closes in needs at least two cuts
// around it.  With one, the second goes opposite it.  With none, the surface is cut into two
// halves about a plane of its own symmetry.  Every plane through a body of revolution's axis is
// one, so its start and half lines serve, wherever the curve it was turned from lies.  A skinned
// body starts at the side of its sections, so its quarter and three quarter lines run along the
// top and bottom.  A pair lying in the symmetry plane is taken whatever the skinning, so that a
// half mesh throws away whole patches.
void VspSurf::AddPeriodicCuts( bool udir, double symtol, double tol, vector < double > &cuts, vector < double > &added ) const
{
    double tmin = m_Surface.get_v0();
    double tmax = m_Surface.get_vmax();
    if ( udir )
    {
        tmin = m_Surface.get_u0();
        tmax = m_Surface.get_umax();
    }
    double period = tmax - tmin;

    if ( cuts.size() == 1 )
    {
        double t = cuts[0] + 0.5 * period;
        if ( t >= tmax - tol )
        {
            t -= period;
        }
        AddNewLine( cuts, t, tol, added );
    }
    else if ( cuts.empty() )
    {
        double tqtr = tmin + 0.25 * period;
        double tmid = tmin + 0.5 * period;
        double tthreeqtr = tmin + 0.75 * period;

        bool start_in_plane = LineInSymPlane( udir, tmin, symtol ) && LineInSymPlane( udir, tmid, symtol );
        bool qtr_in_plane = LineInSymPlane( udir, tqtr, symtol ) && LineInSymPlane( udir, tthreeqtr, symtol );

        if ( start_in_plane || ( !qtr_in_plane && GetSkinType() == SKIN_BODY_REV ) )
        {
            AddNewLine( cuts, tmin, tol, added );
            AddNewLine( cuts, tmid, tol, added );
        }
        else
        {
            AddNewLine( cuts, tqtr, tol, added );
            AddNewLine( cuts, tthreeqtr, tol, added );
        }
    }
}

// Decide where CFDMesh cuts this surface into patches, and which feature lines it holds as
// creases inside them instead.  A patch boundary goes:
//
//   - at a sharp corner, in u or w;
//   - along the strips a lifting surface keeps at its trailing and leading edges;
//   - where an end cap meets the surface;
//   - in a half mesh, along any feature line in the symmetry plane;
//   - at least twice around a direction the surface closes on itself in.
//
// Every other feature line is held as a crease, so the mesh still follows it.  FEA leaves out
// both kinds of line where a planar structural part lies along it.
void VspSurf::BuildCFDMeshLines( bool capumin, bool capumax, bool symcut, double sharptol, const vector < double > &usuppress,
                                 const vector < double > &wsuppress, CFDMeshLines &lines ) const
{
    double umin = m_Surface.get_u0();
    double umax = m_Surface.get_umax();
    double vmin = m_Surface.get_v0();
    double vmax = m_Surface.get_vmax();
    double vmid = 0.5 * ( vmin + vmax );

    double utol = 1.0e-9 * ( umax - umin );
    double wtol = 1.0e-9 * ( vmax - vmin );

    bool uclosed = IsClosedU();
    bool wclosed = IsClosedW();

    BndBox bbox;
    GetBoundingBox( bbox );
    double symtol = 1.0e-8 * std::max( bbox.GetLargestDist(), 1.0 );

    // Sharp corners, found on the curves along every patch edge; on a closed direction the seam
    // is tested too.  An end cap is never cut inside, and its own sections are left out of the
    // test: a cap closes on its tip, and a tip folded flat turns back on itself at the leading
    // and trailing edges.
    double ucapmin = umin;
    double ucapmax = umax;
    if ( capumin )
    {
        ucapmin = umin + 1.0;
    }
    if ( capumax )
    {
        ucapmax = umax - 1.0;
    }

    vector < double > upmap, vpmap, tdisc;
    m_Surface.get_pmap_uv( upmap, vpmap );
    piecewise_curve_type c;

    for ( int i = 0; i < ( int )vpmap.size(); i++ )
    {
        m_Surface.get_vconst_curve( c, vpmap[i] );
        c.find_discontinuities( sharptol, tdisc );

        for ( int j = 0; j < ( int )tdisc.size(); j++ )
        {
            if ( tdisc[j] < ucapmin - utol || tdisc[j] > ucapmax + utol )
            {
                continue;
            }
            AddLine( lines.m_UCut, SeamToStart( tdisc[j], umin, umax, uclosed, utol ), utol );
        }
    }
    for ( int i = 0; i < ( int )upmap.size(); i++ )
    {
        if ( upmap[i] < ucapmin - utol || upmap[i] > ucapmax + utol )
        {
            continue;
        }

        m_Surface.get_uconst_curve( c, upmap[i] );
        c.find_discontinuities( sharptol, tdisc );

        for ( int j = 0; j < ( int )tdisc.size(); j++ )
        {
            // A lifting surface's corners at its trailing and leading edges are the edges of the
            // strips it keeps there, which are cut below.  A corner found inside a strip is one
            // collapsed to nothing on one side, and the strip stays whole.  A half body of
            // revolution has no leading edge strip.
            if ( IsMagicVParm() && ( tdisc[j] < vmin + TMAGIC - wtol || tdisc[j] > vmax - TMAGIC + wtol ||
                                     ( !IsHalfBOR() && std::abs( tdisc[j] - vmid ) < TMAGIC - wtol ) ) )
            {
                continue;
            }
            AddLine( lines.m_WCut, SeamToStart( tdisc[j], vmin, vmax, wclosed, wtol ), wtol );
        }
    }

    // The trailing and leading edge strips.  A half body of revolution has no leading edge.
    if ( IsMagicVParm() )
    {
        AddLine( lines.m_WCut, vmin + TMAGIC, wtol );
        AddLine( lines.m_WCut, vmax - TMAGIC, wtol );

        if ( !IsHalfBOR() )
        {
            AddLine( lines.m_WCut, vmid - TMAGIC, wtol );
            AddLine( lines.m_WCut, vmid + TMAGIC, wtol );
        }
    }

    if ( capumin )
    {
        AddLine( lines.m_UCut, umin + 1.0, utol );
    }
    if ( capumax )
    {
        AddLine( lines.m_UCut, umax - 1.0, utol );
    }

    if ( symcut )
    {
        for ( int i = 0; i < ( int )m_UFeature.size(); i++ )
        {
            if ( LineInSymPlane( true, m_UFeature[i], symtol ) )
            {
                AddLine( lines.m_UCut, SeamToStart( m_UFeature[i], umin, umax, uclosed, utol ), utol );
            }
        }
        for ( int i = 0; i < ( int )m_WFeature.size(); i++ )
        {
            if ( LineInSymPlane( false, m_WFeature[i], symtol ) )
            {
                AddLine( lines.m_WCut, SeamToStart( m_WFeature[i], vmin, vmax, wclosed, wtol ), wtol );
            }
        }
    }

    vector < double > ucut, wcut;
    for ( int i = 0; i < ( int )lines.m_UCut.size(); i++ )
    {
        if ( !HasLine( usuppress, lines.m_UCut[i], utol ) )
        {
            ucut.push_back( lines.m_UCut[i] );
        }
    }
    for ( int i = 0; i < ( int )lines.m_WCut.size(); i++ )
    {
        if ( !HasLine( wsuppress, lines.m_WCut[i], wtol ) )
        {
            wcut.push_back( lines.m_WCut[i] );
        }
    }
    lines.m_UCut = ucut;
    lines.m_WCut = wcut;

    if ( uclosed )
    {
        // A surface closed in u has no end caps to leave these cuts out of.
        vector < double > uperiodic;
        AddPeriodicCuts( true, symtol, utol, lines.m_UCut, uperiodic );
    }
    if ( wclosed )
    {
        AddPeriodicCuts( false, symtol, wtol, lines.m_WCut, lines.m_WPeriodic );
    }

    std::sort( lines.m_UCut.begin(), lines.m_UCut.end() );
    std::sort( lines.m_WCut.begin(), lines.m_WCut.end() );

    // The ends of an open direction are its boundary, not a crease.  A closed direction's seam
    // is written at its end, where the patch holding it meets itself.
    for ( int i = 0; i < ( int )m_UFeature.size(); i++ )
    {
        double u = m_UFeature[i];
        bool atend = ( std::abs( u - umin ) <= utol || std::abs( u - umax ) <= utol );

        if ( ( !uclosed && atend ) || HasLine( usuppress, u, utol ) ||
             HasLine( lines.m_UCut, SeamToStart( u, umin, umax, uclosed, utol ), utol ) )
        {
            continue;
        }
        if ( atend )
        {
            u = umax;
        }
        AddLine( lines.m_UJoin, u, utol );
    }
    for ( int i = 0; i < ( int )m_WFeature.size(); i++ )
    {
        double w = m_WFeature[i];
        bool atend = ( std::abs( w - vmin ) <= wtol || std::abs( w - vmax ) <= wtol );

        if ( ( !wclosed && atend ) || HasLine( wsuppress, w, wtol ) ||
             HasLine( lines.m_WCut, SeamToStart( w, vmin, vmax, wclosed, wtol ), wtol ) )
        {
            continue;
        }
        if ( atend )
        {
            w = vmax;
        }
        AddLine( lines.m_WJoin, w, wtol );
    }
}

// Start a surface closed in u again at the first of the cuts, unless one is at its seam: the
// stretch from that cut round to the seam and the stretch from the seam on to the cut become
// one patch.  The regions follow, the second stretch at parameters a period on.  s is a plain
// piece of the surface in u here, so the cuts are in its own parameters.
static void RollToFirstCutU( piecewise_surface_type &s, vector < UWRegion > &rv, const vector < double > &cuts,
                             double tol )
{
    double umin = s.get_u0();
    double umax = s.get_umax();

    if ( cuts.empty() || cuts[0] <= umin + tol || cuts[0] >= umax - tol )
    {
        return;
    }

    piecewise_surface_type before, after;
    s.split_u( before, after, cuts[0] );

    vector < UWRegion > rbefore, rafter;
    SplitRegionsU( rv, cuts[0], rbefore, rafter );

    for ( int i = 0; i < ( int )rbefore.size(); i++ )
    {
        rbefore[i].m_UOff -= rbefore[i].m_USign * ( umax - umin );
    }

    s.join_u( after, before );

    rv = rafter;
    rv.insert( rv.end(), rbefore.begin(), rbefore.end() );
}

// The same in w.
static void RollToFirstCutW( piecewise_surface_type &s, vector < UWRegion > &rv, const vector < double > &cuts,
                             double tol )
{
    double vmin = s.get_v0();
    double vmax = s.get_vmax();

    if ( cuts.empty() || cuts[0] <= vmin + tol || cuts[0] >= vmax - tol )
    {
        return;
    }

    piecewise_surface_type below, above;
    s.split_v( below, above, cuts[0] );

    vector < UWRegion > rbelow, rabove;
    SplitRegionsW( rv, cuts[0], rbelow, rabove );

    for ( int i = 0; i < ( int )rbelow.size(); i++ )
    {
        rbelow[i].m_WOff -= rbelow[i].m_WSign * ( vmax - vmin );
    }

    s.join_v( above, below );

    rv = rabove;
    rv.insert( rv.end(), rbelow.begin(), rbelow.end() );
}

// Take a wing's end caps off the ends of s, and fold each at its tip into one patch.
static void FoldWingCaps( piecewise_surface_type &s, bool capumin, bool capumax,
                          vector < piecewise_surface_type > &surfvec, vector < vector < UWRegion > > &regionvec,
                          vector < pair < vec3d, vec3d > > &joins )
{
    double umin = s.get_u0();
    double umax = s.get_umax();

    double vmin = s.get_v0();
    double vmax = s.get_vmax();
    double vmid = 0.5 * ( vmin + vmax );

    piecewise_surface_type srest;

    if ( capumin )
    {
        piecewise_surface_type scaplower, scapupper, scap;
        double ucap = umin + 1.0;

        s.split_u( scap, srest, ucap );
        s = std::move( srest );

        scap.split_v( scaplower, scapupper, vmid );

        scapupper.reverse_u();
        scapupper.reverse_v();
        scaplower.set_v0( scapupper.get_v0() );
        scaplower.set_u0( scapupper.get_umax() );
        // The upper half's edge at u = umin, which the lower half meets along.
        joins.push_back( make_pair( vec3d( umin, vmid, 0 ), vec3d( umin, vmax, 0 ) ) );

        scap.join_u( scapupper, scaplower );

        surfvec.emplace_back( std::move( scap ) );

        // The upper half was turned end for end in both directions; the lower half was
        // slid up to meet it.  Neither covers the same parameters it started in.
        {
            vector < UWRegion > rv( 2 );

            rv[0].m_UMin = umin;    rv[0].m_UMax = ucap;
            rv[0].m_WMin = vmid;    rv[0].m_WMax = vmax;
            rv[0].m_USign = -1.0;   rv[0].m_UOff = umin + ucap;
            rv[0].m_WSign = -1.0;   rv[0].m_WOff = vmid + vmax;

            rv[1].m_UMin = umin;    rv[1].m_UMax = ucap;
            rv[1].m_WMin = vmin;    rv[1].m_WMax = vmid;
            rv[1].m_USign = 1.0;    rv[1].m_UOff = umin - ucap;
            rv[1].m_WSign = 1.0;    rv[1].m_WOff = vmin - vmid;

            regionvec.push_back( rv );
        }
    }

    if ( capumax )
    {
        piecewise_surface_type scaplower, scapupper, scap;
        double ucap = umax - 1.0;

        s.split_u( srest, scap, ucap );
        s = std::move( srest );

        scap.split_v( scaplower, scapupper, vmid );

        scapupper.reverse_u();
        scapupper.reverse_v();
        scapupper.set_v0( scaplower.get_v0() );
        scapupper.set_u0( scaplower.get_umax() );
        joins.push_back( make_pair( vec3d( umax, vmin, 0 ), vec3d( umax, vmid, 0 ) ) );

        scap.join_u( scaplower, scapupper );


        surfvec.emplace_back( std::move( scap ) );

        // Here the lower half stayed where it was and the upper half was turned round
        // and slid past the end of it.
        {
            vector < UWRegion > rv( 2 );

            rv[0].m_UMin = ucap;    rv[0].m_UMax = umax;
            rv[0].m_WMin = vmin;    rv[0].m_WMax = vmid;
            rv[0].m_USign = 1.0;    rv[0].m_UOff = 0.0;
            rv[0].m_WSign = 1.0;    rv[0].m_WOff = 0.0;

            rv[1].m_UMin = ucap;    rv[1].m_UMax = umax;
            rv[1].m_WMin = vmid;    rv[1].m_WMax = vmax;
            rv[1].m_USign = -1.0;   rv[1].m_UOff = 2.0 * umax;
            rv[1].m_WSign = -1.0;   rv[1].m_WOff = vmin + vmax;

            regionvec.push_back( rv );
        }
    }
}

// True if the patch has no extent in u: along u, each run of its control points is one point.
static bool PatchCollapsedU( const surface_patch_type *patch, double tol )
{
    for ( int j = 0; j <= ( int )patch->degree_v(); j++ )
    {
        for ( int i = 1; i <= ( int )patch->degree_u(); i++ )
        {
            if ( eli::geom::point::distance( patch->get_control_point( i, j ), patch->get_control_point( 0, j ) ) > tol )
            {
                return false;
            }
        }
    }
    return true;
}

// True if the patch has no extent in v.
static bool PatchCollapsedV( const surface_patch_type *patch, double tol )
{
    for ( int i = 0; i <= ( int )patch->degree_u(); i++ )
    {
        for ( int j = 1; j <= ( int )patch->degree_v(); j++ )
        {
            if ( eli::geom::point::distance( patch->get_control_point( i, j ), patch->get_control_point( i, 0 ) ) > tol )
            {
                return false;
            }
        }
    }
    return true;
}

// Clear every flag but those in the runs at either end of the vector.
static void KeepEndRuns( vector < bool > &flag )
{
    int n = ( int )flag.size();
    int lo = 0;
    while ( lo < n && flag[lo] )
    {
        lo++;
    }
    int hi = n - 1;
    while ( hi >= lo && flag[hi] )
    {
        hi--;
    }
    for ( int i = lo; i <= hi; i++ )
    {
        flag[i] = false;
    }
}

// Cut off each strip of patches at an end of a surface that has no area -- every patch across the
// surface at those parameters -- so that the check for a valid surface drops it.  A flat end cap
// ruled across a straight side has one at each end, where both points it rules between lie on that
// side.
static void SplitOffNoArea( vector< piecewise_surface_type > &surfvec, vector< vector< UWRegion > > &regionvec )
{
    vector < piecewise_surface_type > outsurf;
    vector < vector < UWRegion > > outregion;

    for ( int j = 0; j < ( int )surfvec.size(); j++ )
    {
        piecewise_surface_type &s = surfvec[j];
        int nu = s.number_u_patches();
        int nv = s.number_v_patches();

        vector < vector < bool > > noarea( nu, vector < bool > ( nv, false ) );
        for ( int ip = 0; ip < nu; ip++ )
        {
            for ( int jp = 0; jp < nv; jp++ )
            {
                const surface_patch_type *patch = s.get_patch( ip, jp );
                noarea[ip][jp] = ( patch && PatchHasNoArea( patch ) );
            }
        }

        vector < bool > colnone( nv, true ), rownone( nu, true );
        for ( int ip = 0; ip < nu; ip++ )
        {
            for ( int jp = 0; jp < nv; jp++ )
            {
                if ( !noarea[ip][jp] )
                {
                    colnone[jp] = false;
                    rownone[ip] = false;
                }
            }
        }

        // A strip with no length across it is left: cutting it off would gain nothing, and its
        // neighbour's border, which still carries the strip's end as a segment of no length, would
        // no longer match this surface's.
        surface_bounding_box_type bbx;
        s.get_bounding_box( bbx );
        double tol = 1.0e-10 * eli::geom::point::distance( bbx.get_min(), bbx.get_max() );

        for ( int ip = 0; ip < nu; ip++ )
        {
            if ( rownone[ip] )
            {
                bool collapsed = true;
                for ( int jp = 0; jp < nv && collapsed; jp++ )
                {
                    const surface_patch_type *patch = s.get_patch( ip, jp );
                    if ( patch && !PatchCollapsedU( patch, tol ) )
                    {
                        collapsed = false;
                    }
                }
                if ( collapsed )
                {
                    rownone[ip] = false;
                }
            }
        }
        for ( int jp = 0; jp < nv; jp++ )
        {
            if ( colnone[jp] )
            {
                bool collapsed = true;
                for ( int ip = 0; ip < nu && collapsed; ip++ )
                {
                    const surface_patch_type *patch = s.get_patch( ip, jp );
                    if ( patch && !PatchCollapsedV( patch, tol ) )
                    {
                        collapsed = false;
                    }
                }
                if ( collapsed )
                {
                    colnone[jp] = false;
                }
            }
        }

        // Only a strip at an end of the surface is cut off.  Everything such a strip covers lies
        // on the border it leaves behind, which the neighbouring surface's border runs along.  A
        // strip in the middle would leave the pieces either side meeting along two different
        // stretches of the curve it folds onto, a slit with open borders; the caps that make
        // these strips never put one there.
        KeepEndRuns( rownone );
        KeepEndRuns( colnone );

        vector < double > upmap, vpmap;
        s.get_pmap_uv( upmap, vpmap );

        vector < double > ucuts, vcuts;
        for ( int ip = 1; ip < nu; ip++ )
        {
            if ( rownone[ip] != rownone[ip - 1] )
            {
                ucuts.push_back( upmap[ip] );
            }
        }
        for ( int jp = 1; jp < nv; jp++ )
        {
            if ( colnone[jp] != colnone[jp - 1] )
            {
                vcuts.push_back( vpmap[jp] );
            }
        }

        vector < piecewise_surface_type > pieces;
        vector < vector < UWRegion > > pieceregions;
        pieces.push_back( std::move( s ) );
        pieceregions.push_back( std::move( regionvec[j] ) );

        // Each cut is in the surface's own parameters, which splitting leaves as they were.
        for ( int i = ( int )vcuts.size() - 1; i >= 0; i-- )
        {
            piecewise_surface_type lo, hi;
            vector < UWRegion > rlo, rhi;
            pieces[0].split_v( lo, hi, vcuts[i] );
            SplitRegionsW( pieceregions[0], vcuts[i], rlo, rhi );
            pieces[0] = std::move( lo );
            pieceregions[0] = std::move( rlo );
            pieces.insert( pieces.begin() + 1, std::move( hi ) );
            pieceregions.insert( pieceregions.begin() + 1, std::move( rhi ) );
        }
        for ( int k = 0; k < ( int )pieces.size(); k++ )
        {
            vector < piecewise_surface_type > upieces;
            vector < vector < UWRegion > > upieceregions;
            upieces.push_back( std::move( pieces[k] ) );
            upieceregions.push_back( std::move( pieceregions[k] ) );

            for ( int i = ( int )ucuts.size() - 1; i >= 0; i-- )
            {
                piecewise_surface_type lo, hi;
                vector < UWRegion > rlo, rhi;
                upieces[0].split_u( lo, hi, ucuts[i] );
                SplitRegionsU( upieceregions[0], ucuts[i], rlo, rhi );
                upieces[0] = std::move( lo );
                upieceregions[0] = std::move( rlo );
                upieces.insert( upieces.begin() + 1, std::move( hi ) );
                upieceregions.insert( upieceregions.begin() + 1, std::move( rhi ) );
            }
            for ( int m = 0; m < ( int )upieces.size(); m++ )
            {
                outsurf.push_back( std::move( upieces[m] ) );
                outregion.push_back( std::move( upieceregions[m] ) );
            }
        }
    }

    surfvec.swap( outsurf );
    regionvec.swap( outregion );
}

// Whether the edge of a surface at its first or last v is a single point: every control point
// along it lies within tol of its first.  The convex hull makes the test exact.
static bool VEdgeIsPoint( const piecewise_surface_type &s, bool vmax, double tol )
{
    int jp = 0;
    if ( vmax )
    {
        jp = s.number_v_patches() - 1;
    }

    const surface_patch_type *first = s.get_patch( 0, jp );
    int jfirst = 0;
    if ( vmax )
    {
        jfirst = first->degree_v();
    }
    surface_point_type p0 = first->get_control_point( 0, jfirst );

    for ( int ip = 0; ip < s.number_u_patches(); ip++ )
    {
        const surface_patch_type *patch = s.get_patch( ip, jp );
        int j = 0;
        if ( vmax )
        {
            j = patch->degree_v();
        }
        for ( int i = 0; i <= ( int )patch->degree_u(); i++ )
        {
            if ( eli::geom::point::distance( patch->get_control_point( i, j ), p0 ) > tol )
            {
                return false;
            }
        }
    }
    return true;
}

void VspSurf::FetchXFerSurf( const std::string &geom_id, const std::string &name, int surf_ind, int comp_ind, int copyindex, int part_surf_num, vector< XferSurf > &xfersurfs, const vector < double > &usuppress, const vector < double > &wsuppress, const vector < double > &utess, const vector < double > &wtess, bool capumin, bool capumax, bool splitjoin, double sharptol, bool symcut, bool cfdcaps ) const
{
    vector < piecewise_surface_type > surfvec;

    // Where each of those came from on this surface.  Runs parallel to surfvec.
    vector < vector < UWRegion > > regionvec;

    // Where this surface gets joined to itself.  See XferSurf::m_JoinLines.
    vector < pair < vec3d, vec3d > > joins;

    // The caps an engine closed its surfaces with, which the CFD mesh cuts apart like end caps.
    bool cfdcapumin = cfdcaps && m_CFDCutCaps && m_CFDCapUMin;
    bool cfdcapumax = cfdcaps && m_CFDCutCaps && m_CFDCapUMax;
    bool cutumin = capumin || cfdcapumin;
    bool cutumax = capumax || cfdcapumax;

    if ( splitjoin )
    {
        CFDMeshLines lines;
        BuildCFDMeshLines( cutumin, cutumax, symcut, sharptol, usuppress, wsuppress, lines );

        piecewise_surface_type s( m_Surface );

        FoldWingCaps( s, capumin, capumax, surfvec, regionvec, joins );
        int ncap = surfvec.size();

        vector < UWRegion > rv = MakeIdentityRegion( s.get_u0(), s.get_umax(), s.get_v0(), s.get_vmax() );

        // A surface closed on itself starts again at its first cut, so the stretch either side
        // of its seam is one patch: a trailing edge, or the side of a body its seam runs down.
        if ( IsClosedU() )
        {
            RollToFirstCutU( s, rv, lines.m_UCut, 1.0e-9 * ( s.get_umax() - s.get_u0() ) );
        }
        if ( IsClosedW() )
        {
            RollToFirstCutW( s, rv, lines.m_WCut, 1.0e-9 * ( s.get_vmax() - s.get_v0() ) );
        }

        surfvec.push_back( std::move( s ) );
        regionvec.push_back( rv );

        double umin = m_Surface.get_u0();
        double umax = m_Surface.get_umax();
        double vmin = m_Surface.get_v0();
        double vmax = m_Surface.get_vmax();

        for ( int i = 0; i < ( int )lines.m_UJoin.size(); i++ )
        {
            joins.push_back( make_pair( vec3d( lines.m_UJoin[i], vmin, 0 ), vec3d( lines.m_UJoin[i], vmax, 0 ) ) );
        }
        for ( int i = 0; i < ( int )lines.m_WJoin.size(); i++ )
        {
            joins.push_back( make_pair( vec3d( umin, lines.m_WJoin[i], 0 ), vec3d( umax, lines.m_WJoin[i], 0 ) ) );
        }

        // A folded cap is open, so the cuts that only open a closed surface are not made in it.
        vector < piecewise_surface_type > caps( std::make_move_iterator( surfvec.begin() ),
                                                std::make_move_iterator( surfvec.begin() + ncap ) );
        vector < vector < UWRegion > > capregions( std::make_move_iterator( regionvec.begin() ),
                                                   std::make_move_iterator( regionvec.begin() + ncap ) );
        surfvec.erase( surfvec.begin(), surfvec.begin() + ncap );
        regionvec.erase( regionvec.begin(), regionvec.begin() + ncap );

        // A folded cap's two v-edges are the lines from the body out to the fold and back that
        // the cap was folded about.  Where the cap closes on a line, as a flat or round cap does,
        // those lines have no length.  Where they have length -- a cap that closes on a point, as
        // a cone does, or a round cap extended at the trailing edge -- they run out and back along
        // themselves, so the cap's border would have to match another border of the same surface,
        // which the mesher cannot do: a point on it keeps one set of parameters per surface.  Such
        // a cap is left as its two halves.
        for ( int k = ( int )caps.size() - 1; k >= 0; k-- )
        {
            double ufold = caps[k].get_u0() + 1.0;
            if ( ufold >= caps[k].get_umax() )
            {
                continue;
            }

            surface_bounding_box_type bbx;
            caps[k].get_bounding_box( bbx );
            double tol = 1.0e-10 * eli::geom::point::distance( bbx.get_min(), bbx.get_max() );

            bool retraces = !VEdgeIsPoint( caps[k], false, tol ) || !VEdgeIsPoint( caps[k], true, tol );

            if ( retraces )
            {
                piecewise_surface_type lo, hi;
                vector < UWRegion > rlo, rhi;
                caps[k].split_u( lo, hi, ufold );
                SplitRegionsU( capregions[k], ufold, rlo, rhi );
                caps[k] = std::move( lo );
                capregions[k] = std::move( rlo );
                caps.insert( caps.begin() + k + 1, std::move( hi ) );
                capregions.insert( capregions.begin() + k + 1, std::move( rhi ) );
            }
        }

        // The cuts that only open the surface are the very values AddPeriodicCuts added.
        vector < double > capwcut;
        for ( int i = 0; i < ( int )lines.m_WCut.size(); i++ )
        {
            if ( std::find( lines.m_WPeriodic.begin(), lines.m_WPeriodic.end(), lines.m_WCut[i] ) == lines.m_WPeriodic.end() )
            {
                capwcut.push_back( lines.m_WCut[i] );
            }
        }

        SplitSurfsU( caps, lines.m_UCut, capregions );
        SplitSurfsW( caps, capwcut, capregions );

        SplitSurfsU( surfvec, lines.m_UCut, regionvec );
        SplitSurfsW( surfvec, lines.m_WCut, regionvec );

        surfvec.insert( surfvec.begin(), std::make_move_iterator( caps.begin() ), std::make_move_iterator( caps.end() ) );
        regionvec.insert( regionvec.begin(), std::make_move_iterator( capregions.begin() ),
                          std::make_move_iterator( capregions.end() ) );
    }
    else
    {
        surfvec.push_back( m_Surface );
        regionvec.push_back( MakeIdentityRegion( m_Surface.get_u0(), m_Surface.get_umax(),
                                                 m_Surface.get_v0(), m_Surface.get_vmax() ) );

        SplitSurfs( surfvec, usuppress, wsuppress, regionvec );

        vector < double > ucap;
        if ( cfdcapumin )
        {
            ucap.push_back( m_Surface.get_u0() + 1.0 );
        }
        if ( cfdcapumax )
        {
            ucap.push_back( m_Surface.get_umax() - 1.0 );
        }
        if ( !ucap.empty() )
        {
            SplitSurfsU( surfvec, ucap, regionvec );
        }
    }

    SplitOffNoArea( surfvec, regionvec );

    int num_sections = surfvec.size();

    int ivalid = 0;
    for ( int isect = 0; isect < num_sections; isect++ )
    {
        piecewise_surface_type & surf = surfvec[isect];

        if ( !CheckValidPatch( surf ) )
        {
            continue;
        }

        // Made it through all checks, keep surface.
        XferSurf xsurf;
        xsurf.m_FlipNormal = m_FlipNormal;
        xsurf.m_Surface = std::move( surf );
        xsurf.m_GeomID = geom_id;
        xsurf.m_Name = name;
        xsurf.m_SplitNum = ivalid;

        xsurf.m_UWRegions = std::move( regionvec[isect] );
        xsurf.m_JoinLines = joins;

        if ( !utess.empty() )
        {
            ClipTessRegionsU( utess, xsurf.m_UWRegions, xsurf.m_UTess );
        }
        if ( !wtess.empty() )
        {
            ClipTessRegionsW( wtess, xsurf.m_UWRegions, xsurf.m_WTess );
        }

        xsurf.m_SurfIndx = surf_ind;
        xsurf.m_SurfType = GetSurfType();
        xsurf.m_SurfCfdType = m_SurfCfdType;
        xsurf.m_FeaOrientationType = m_FeaOrientationType;
        xsurf.m_FeaOrientation = m_FeaOrientation;
        xsurf.m_ThickSurf = m_ThickSurf;
        xsurf.m_PlateNum = m_PlateNum;
        xsurf.m_CopyIndex = copyindex;
        xsurf.m_PlanarUWAspect = m_PlanarUWAspect;
        xsurf.m_CompIndx = comp_ind;
        xsurf.m_FeaPartSurfNum = part_surf_num;
        xsurf.m_FeaSymmIndex = m_FeaSymmIndex;
        xfersurfs.push_back( std::move( xsurf ) );
        ivalid++;
    }
}

void VspSurf::ToSTEP_BSpline_Quilt( STEPutil *step, vector < SdaiB_spline_surface_with_knots * > &surfs,
                                    const string &labelprefix, bool splitsurf, bool mergepts, bool tocubic, double tol,
                                    bool trimte, bool mergeLETE, const vector < double > &USplit,
                                    const vector < double > &WSplit, bool labelSplitNo, bool labelAirfoilPart,
                                    const string &delim ) const
{
    vector < piecewise_surface_type > surfvec = PrepCADSurfs( splitsurf, tocubic, tol, trimte, mergeLETE, USplit, WSplit );

    //==== Compute Tol ====//
    BndBox bbox;
    GetBoundingBox( bbox );
    double merge_tol = bbox.DiagDist() * 1.0e-10;

    if ( merge_tol < 1.0e-10 )
    {
        merge_tol = 1.0e-10;
    }

    for ( int isurf = 0; isurf < surfvec.size(); isurf++ )
    {
        piecewise_surface_type s = surfvec[isurf];

        // Face out of the body, as the surface does unless its normal is flipped
        if( m_FlipNormal )
        {
            s.reverse_v();
        }

        // Don't export degenerate split patches
        if ( splitsurf && !CheckValidPatch( s ) )
        {
            continue;
        }

        string label = labelprefix;

        if ( labelSplitNo )
        {
            if ( label.size() > 0 )
            {
                label.append( delim );
            }
            label.append( std::to_string( isurf ) );
        }

        if ( splitsurf && GetSurfType() == vsp::WING_SURF && labelAirfoilPart )
        {
            // Overall surface parameter limits.
            double vmax = m_Surface.get_vmax();
            double vmid = 0.5 * vmax;

            // Center parameter of this patch.
            double vave = 0.5 * ( s.get_v0() + s.get_vmax() );

            string af_label;
            if ( mergeLETE )
            {
                if ( vave < vmid - TMAGIC )
                {
                    af_label = "lower";
                }
                else if ( vave < vmid + TMAGIC )
                {
                    af_label = "le";
                }
                else if ( vave < vmax - TMAGIC )
                {
                    af_label = "upper";
                }
                else
                {
                    af_label = "te";
                }
            }
            else
            {
                if ( vave < TMAGIC )
                {
                    af_label = "telower";
                }
                else if ( vave < vmid - TMAGIC )
                {
                    af_label = "lower";
                }
                else if ( vave < vmid )
                {
                    af_label = "lelower";
                }
                else if ( vave < vmid + TMAGIC )
                {
                    af_label = "leupper";
                }
                else if ( vave < vmax - TMAGIC )
                {
                    af_label = "upper";
                }
                else
                {
                    af_label = "teupper";
                }
            }

            if ( label.size() > 0 )
            {
                label.append( delim );
            }
            label.append( af_label );
        }

        SdaiSurface* surf = step->MakeSurf( s, label, mergepts, merge_tol );
        SdaiB_spline_surface_with_knots* nurbs = dynamic_cast<SdaiB_spline_surface_with_knots*>( surf );

        surfs.push_back( nurbs );
    }
}

void VspSurf::ToIGES( IGESutil *iges, bool splitsurf, bool tocubic, double tol, bool trimTE, bool mergeLETE,
                      const vector < double > &USplit, const vector < double > &WSplit, const string &labelprefix,
                      bool labelSplitNo, bool labelAirfoilPart, const string &delim ) const
{
    vector < piecewise_surface_type > surfvec = PrepCADSurfs( splitsurf, tocubic, tol, trimTE, mergeLETE, USplit, WSplit );

    for ( int is = 0; is < surfvec.size(); is++ )
    {
        piecewise_surface_type s = surfvec[is];

        // Face out of the body, as the surface does unless its normal is flipped
        if( m_FlipNormal )
        {
            s.reverse_v();
        }

        // Don't export degenerate split patches
        if ( splitsurf && !CheckValidPatch( s ) )
        {
            continue;
        }

        string label = labelprefix;

        if ( labelSplitNo )
        {
            if ( label.size() > 0 )
            {
                label.append( delim );
            }
            label.append( std::to_string( is ) );
        }

        if ( splitsurf && GetSurfType() == vsp::WING_SURF && labelAirfoilPart )
        {
            // Overall surface parameter limits.
            double vmax = m_Surface.get_vmax();
            double vmid = 0.5 * vmax;

            // Center parameter of this patch.
            double vave = 0.5 * ( s.get_v0() + s.get_vmax() );

            string af_label;
            if ( mergeLETE )
            {
                if ( vave < vmid - TMAGIC )
                {
                    af_label = "lower";
                }
                else if ( vave < vmid + TMAGIC )
                {
                    af_label = "le";
                }
                else if ( vave < vmax - TMAGIC )
                {
                    af_label = "upper";
                }
                else
                {
                    af_label = "te";
                }
            }
            else
            {
                if ( vave < TMAGIC )
                {
                    af_label = "telower";
                }
                else if ( vave < vmid - TMAGIC )
                {
                    af_label = "lower";
                }
                else if ( vave < vmid )
                {
                    af_label = "lelower";
                }
                else if ( vave < vmid + TMAGIC )
                {
                    af_label = "leupper";
                }
                else if ( vave < vmax - TMAGIC )
                {
                    af_label = "upper";
                }
                else
                {
                    af_label = "teupper";
                }
            }

            if ( label.size() > 0 )
            {
                label.append( delim );
            }
            label.append( af_label );
        }

        iges->MakeSurf( s, label );
    }
}

vector < piecewise_surface_type >
VspSurf::PrepCADSurfs( bool splitsurf, bool tocubic, double tol, bool trimTE, bool mergeLETE,
                       const vector < double > &USplit, const vector < double > &WSplit ) const
{
    // Make copy for local changes.
    piecewise_surface_type s( m_Surface );

    vector < double > usuppress;
    vector < double > wsuppress;

    if ( GetSurfType() == vsp::WING_SURF )
    {
        if ( trimTE )
        {
            piecewise_surface_type s1, s2;
            s.split_v( s1, s2, s.get_v0() + TMAGIC );
            s2.split_v( s, s1, s.get_vmax() - TMAGIC );
        }
        else if ( mergeLETE )
        {
            // V parameter of lower TE corner.
            double v = s.get_v0() + TMAGIC;

            // Equivalent to RollV(v)
            s.split_v( v);

            vector < double > pmap;
            s.get_pmap_v( pmap );
            int iv = vector_find_val( pmap, v );

            s.roll_v( iv );
            // End of equivalent code.

            // roll_v() sets v0 = 0.0.  Re-set v0 back to original value.
            s.set_v0( v );

            // Suppress splitting along these feature lines.
            wsuppress.push_back( 0.0 ); // TE center line from bottom (should not exist, v0 = TMAGIC now)
            wsuppress.push_back( 2.0 ); // LE center line
            wsuppress.push_back( 4.0 ); // TE center line from top
        }
    }

    if ( tocubic )
    {
        // Only demote, do not promote
        piecewise_surface_type::index_type minu, minv;
        piecewise_surface_type::index_type maxu, maxv;
        s.degree_u( minu, maxu );
        s.degree_v( minv, maxv );

        if ( maxu > 3 )
        {
            s.to_cubic_u( tol );
        }
        if ( maxv > 3 )
        {
            s.to_cubic_v( tol );
        }
    }

    vector < piecewise_surface_type > surfvec;
    surfvec.push_back( s );
    if ( splitsurf )
    {
        SplitSurfs( surfvec, usuppress, wsuppress );
    }

    SplitSurfsU( surfvec, USplit );
    SplitSurfsW( surfvec, WSplit );

    return surfvec;
}

void VspSurf::Offset( const vec3d &offvec )
{
    threed_point_type p;
    p << offvec.x(), offvec.y(), offvec.z();

    m_Surface.translate( p );
}

void VspSurf::OffsetX( double x )
{
    vec3d off( x, 0, 0 );
    Offset( off );
}

void VspSurf::OffsetY( double y )
{
    vec3d off( 0, y, 0 );
    Offset( off );
}

void VspSurf::OffsetZ( double z )
{
    vec3d off( 0, 0, z );
    Offset( off );
}

void VspSurf::Scale( double s )
{
    m_Surface.scale( s );
}

void VspSurf::ScaleX( double s )
{
    m_Surface.scale_x( s );
}

void VspSurf::ScaleY( double s )
{
    m_Surface.scale_y( s );
}

void VspSurf::ScaleZ( double s )
{
    m_Surface.scale_z( s );
}

void VspSurf::MakePlaneSurf( const vec3d &ptA, const vec3d &ptB, const vec3d &ptC, const vec3d &ptD, double expand )
{
    // This function is used to construct a plane, using the four inputs as corner points
    // If the inputs are not truly planar, the function will work, but the surface will be
    // constructed via bi-linear interpolation

    vec3d cen = 0.25 * ( ptA + ptB + ptC + ptD );
    vec3d uA = ptA - cen;
    vec3d uB = ptB - cen;
    vec3d uC = ptC - cen;
    vec3d uD = ptD - cen;

    vec3d pA = cen + expand * uA;
    vec3d pB = cen + expand * uB;
    vec3d pC = cen + expand * uC;
    vec3d pD = cen + expand * uD;

    surface_patch_type patch;
    patch.resize( 1, 1 );

    threed_point_type pt0, pt1, pt2, pt3;

    pA.get_pnt( pt0 );
    pB.get_pnt( pt1 );
    pC.get_pnt( pt2 );
    pD.get_pnt( pt3 );

    patch.set_control_point( pt0, 0, 0 );
    patch.set_control_point( pt1, 1, 0 );
    patch.set_control_point( pt2, 0, 1 );
    patch.set_control_point( pt3, 1, 1 );

    double du = dist( pA, pB ) + dist( pC, pD );
    double dv = dist( pA, pC ) + dist( pB, pD );

    m_PlanarUWAspect = du / dv;

    m_Surface.init_uv( 1, 1 );
    m_Surface.set( patch, 0, 0 );
}

void VspSurf::MakePolyPlaneSurf( const vector < vec3d > &up_pts, const vector < vec3d > &low_pts )
{
    int npts = up_pts.size();
    assert( npts == low_pts.size() );

    // ensure at least one patch to ensure safe uv getter access
    int npatch = std::max( npts - 1, 1 );
    m_Surface.init_uv( npatch , 1 );

    for ( int i = 0; i < npatch; i++ )
    {
        surface_patch_type patch;
        patch.resize( 1, 1 );

        threed_point_type pt0, pt1, pt2, pt3;

        if ( i > npts - 2 )
        {
            vec3d null_vec = vec3d( 0.0, 0.0, 0.0 );

            null_vec.get_pnt( pt0 );
            null_vec.get_pnt( pt1 );
            null_vec.get_pnt( pt2 );
            null_vec.get_pnt( pt3 );
        }
        else
        {
            up_pts[ i ].get_pnt( pt0 );
            up_pts[ i + 1 ].get_pnt( pt1 );
            low_pts[ i ].get_pnt( pt2 );
            low_pts[ i + 1 ].get_pnt( pt3 );
        }
        patch.set_control_point( pt0, 0, 0 );
        patch.set_control_point( pt1, 1, 0 );
        patch.set_control_point( pt2, 0, 1 );
        patch.set_control_point( pt3, 1, 1 );

        // patch.octave_print( i + 1 );

        m_Surface.set( patch, i, 0 );
    }

    // m_Surface.octave_print( npts );
}

void VspSurf::DegenCamberSurf( const VspSurf & parent )
{
    piecewise_surface_type s1, s2;
    double umin, vmin, umax, vmax, vmid;

    parent.m_Surface.get_parameter_min( umin, vmin );
    parent.m_Surface.get_parameter_max( umax, vmax );
    vmid = ( vmin + vmax ) * 0.5;

    parent.m_Surface.split_v( s1, s2, vmid );

    s2.reverse_v();
    s2.set_v0( vmin );

    m_Surface.sum( s1, s2);
    m_Surface.scale( 0.5 );

    m_ThickSurf = false;
    SetSurfCfdType( vsp::CFD_TRANSPARENT );
    FlipNormal();
}

void VspSurf::DegenPlanarSurf( const VspSurf & parent, int vhflag )
{
    vector < VspCurve > crvs( 2 );
    vector < double > param( 2 );

    double umin, vmin, umax, vmax, dv;

    parent.m_Surface.get_parameter_min( umin, vmin );
    parent.m_Surface.get_parameter_max( umax, vmax );
    dv = vmax - vmin;

    double vstart, vend;
    if ( vhflag ) // vertical.
    {
        vstart = vmin + 0.25 * dv;
        vend = vmin + 0.75 * dv;
    }
    else // horizontal.
    {
        vstart = vmin;
        vend = vmin + 0.5 * dv;
    }

    parent.GetWConstCurve( crvs[0], vstart );
    parent.GetWConstCurve( crvs[1], vend );

    param[ 0 ] = vstart;
    param[ 1 ] = vend;

    SkinC0( crvs, param, false );
    SwapUWDirections();
    FlipNormal();
    m_ThickSurf = false;
    SetSurfCfdType( vsp::CFD_TRANSPARENT );
}

void VspSurf::InitUMapping()
{
    m_UMapMax = GetUMax();

    vector < double > umap;
    m_Surface.get_pmap_u( umap );

    m_UMapping.InterpolateLinear( umap, umap, false );
}

void VspSurf::InitUMapping( double val )
{
    int n = GetNumSectU() + 1;

    vector < double > uvals( n, val );
    vector < double > tvals( n );
    for ( int i = 0; i < n; i++ )
    {
        tvals[i] = 1.0 * i;
    }

    m_UMapping.InterpolateLinear( uvals, tvals, false );
}

void VspSurf::PrintUMapping() const
{
    m_UMapping.GetCurve().print();
}

void VspSurf::ParmReport()
{
    m_Surface.parameter_report();
}

double VspSurf::InvertUMapping( double u ) const
{
    if ( m_UMapMax >= 0 )
    {
        // A surface trimmed by an engine model can be shorter than its mapping; stay on the surface.
        return std::clamp( m_UMapping.Invert( u ), 0.0, GetUMax() );
    }
    return u;
}

double VspSurf::EvalUMapping( double u ) const
{
    if ( m_UMapMax >= 0 )
    {
        return m_UMapping.CompPnt( u );
    }
    return u;
}

void VspSurf::BuildLCurve()
{
    if ( Empty() )
    {
        m_Lmax = 0;
        m_LCurve = Vsp1DCurve();
        return;
    }
    double umin, vmin, umax, vmax, dv;
    double vlow, vup;

    m_Surface.get_parameter_min( umin, vmin );
    m_Surface.get_parameter_max( umax, vmax );
    dv = vmax - vmin;

    vlow = vmin + 0.25 * dv;
    vup = vmin + 0.75 * dv;

    piecewise_curve_type c, clow, cup;

    m_Surface.get_vconst_curve( clow, vlow );
    m_Surface.get_vconst_curve( cup, vup );

    c.sum( clow, cup );
    c.scale( 0.5 );

    VspCurve spine;
    spine.SetCurve( c );

    vector< vec3d > x;
    vector< double > u;
    spine.TessSegAdapt( x, u, 1e-2, 10 );

    if ( x.size() > 0 )
    {
        vector < double > s;
        s.resize( x.size(), 0.0 );
        for ( int i = 1; i < x.size(); i++ )
        {
            vec3d dx = x[i] - x[i-1];
            s[i] = s[i-1] + dx.mag();
        }

        m_Lmax = s[ x.size() - 1 ];

        for ( int i = 0; i < x.size(); i++ )
        {
            s[i] /= m_Lmax;
            u[i] /= umax;
        }

        m_LCurve.InterpolateLinear( s, u, false );
    }
    else
    {
        m_Lmax = 0;
        m_LCurve = Vsp1DCurve();
    }
}

void VspSurf::BuildMCurve( const double &r, Vsp1DCurve &mcurve ) const
{
    if ( m_Surface.number_u_patches() > 0 && m_Surface.number_v_patches() > 0 )
    {
        double umin, vmin, umax, vmax;
        double vmid;

        m_Surface.get_parameter_min( umin, vmin );
        m_Surface.get_parameter_max( umax, vmax );
        vmid = 0.5 * ( vmin + vmax );

        double u = r * umax;

        piecewise_curve_type cut, clow, cup, cspine;
        m_Surface.get_uconst_curve( cut, u );

        cut.split( clow, cup, vmid );
        cup.reverse();

        cspine.sum( clow, cup );
        cspine.scale( 0.5 );

        VspCurve spine;
        spine.SetCurve( cspine );

        vector< vec3d > x;
        vector< double > s;
        spine.TessAdapt( x, s, 1e-2, 10 );

        vector < double > m;
        m.resize( x.size(), 0.0 );
        for ( int i = 1; i < x.size(); i++ )
        {
            vec3d dx = x[i] - x[i-1];
            m[i] = m[ i - 1 ] + dx.mag();
        }

        double mmax = m[ x.size() - 1 ];
        double vvmax = s[ x.size() - 1 ];

        for ( int i = 0; i < x.size(); i++ )
        {
            m[i] /= mmax;
            s[i] /= vvmax;
        }

        mcurve.InterpolateLinear( m, s, false );
    }
}

#include <type_traits>
// Guard the rule-of-zero cleanup: a user-declared destructor or copy operation would silently
// suppress the implicit move operations that vector<VspSurf> relies on to avoid deep copies.
// MSVC's std::map move operations are not noexcept (sentinel node allocation), so the
// nothrow guarantee cannot hold for types holding Code-Eli piecewise members there --
// vector reallocation copies these types on MSVC and moves them elsewhere.
#if defined(_MSC_VER)
static_assert( std::is_move_constructible< VspSurf >::value, "VspSurf must be move constructible" );
static_assert( std::is_move_assignable< VspSurf >::value, "VspSurf must be move assignable" );
#else
static_assert( std::is_nothrow_move_constructible< VspSurf >::value, "VspSurf must be nothrow move constructible" );
static_assert( std::is_nothrow_move_assignable< VspSurf >::value, "VspSurf must be nothrow move assignable" );
#endif
