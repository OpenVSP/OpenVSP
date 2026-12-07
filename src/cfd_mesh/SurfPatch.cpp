//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// SurfPatch
//
//////////////////////////////////////////////////////////////////////

#include "SurfPatch.h"
#include "SurfPatchPool.h"
#include "Surf.h"
#include "VspUtil.h"
#include "SurfCore.h"
#include "Vec2d.h"
#include <algorithm>
#include <cfloat>
#include <cstdlib>

typedef piecewise_surface_type::bounding_box_type surface_bounding_box_type;

//////////////////////////////////////////////////////////////////////

SurfPatch::SurfPatch()
{
    u_min = w_min = 0.0;
    u_max = w_max = 1.0;
    m_SurfPtr = nullptr;
    sub_depth = 0;
    ClearCache();
}

SurfPatch::SurfPatch( int n, int m, int d ) : m_Patch( n, m )
{
    u_min = w_min = 0.0;
    u_max = w_max = 1.0;
    m_SurfPtr = nullptr;
    sub_depth = d;
    ClearCache();
}

SurfPatch::~SurfPatch()
{
}

//==== Compute Bounding Box ====//
void SurfPatch::compute_bnd_box()
{
    surface_bounding_box_type bbx;

    m_Patch.get_bounding_box( bbx );

    vec3d v3min( bbx.get_min() );
    vec3d v3max( bbx.get_max() );

    bnd_box.Reset();
    bnd_box.Update( v3min );
    bnd_box.Update( v3max );

    ClearCache();
}

//===== Split Patch =====//
void SurfPatch::split_patch( SurfPatch& bp00, SurfPatch& bp10, SurfPatch& bp01, SurfPatch& bp11 ) const
{

    int n = m_Patch.degree_u();
    int m = m_Patch.degree_v();

    // Reuse the two intermediate half-split patches from the thread's pool (resize is a no-op when
    // the degree is unchanged) instead of allocating them on every split.
    SurfPatchPool &pool = SurfPatchPool::instance();
    surface_patch_type &plo = pool.splitScratchLo();
    surface_patch_type &phi = pool.splitScratchHi();
    plo.resize( n, m );
    phi.resize( n, m );

    if ( m >= n ) // Split v first.
    {
        m_Patch.simple_split_v_half( plo, phi );

        plo.simple_split_u_half( *( bp00.getPatch()), *( bp10.getPatch()));

        phi.simple_split_u_half( *( bp01.getPatch()), *( bp11.getPatch()));
    }
    else
    {
        m_Patch.simple_split_u_half( plo, phi );

        plo.simple_split_v_half( *( bp00.getPatch()), *( bp01.getPatch()));

        phi.simple_split_v_half( *( bp10.getPatch()), *( bp11.getPatch()));
    }

    bp00.u_min = u_min;
    bp00.w_min = w_min;
    bp00.u_max = 0.5 * ( u_min + u_max );
    bp00.w_max = 0.5 * ( w_min + w_max );

    bp10.u_min = bp00.u_max;
    bp10.w_min = w_min;
    bp10.u_max = u_max;
    bp10.w_max = bp00.w_max;

    bp01.u_min = u_min;
    bp01.w_min = bp00.w_max;
    bp01.u_max = bp00.u_max;
    bp01.w_max = w_max;

    bp11.u_min = bp00.u_max;
    bp11.w_min = bp00.w_max;
    bp11.u_max = u_max;
    bp11.w_max = w_max;

    bp00.compute_bnd_box();
    bp10.compute_bnd_box();
    bp01.compute_bnd_box();
    bp11.compute_bnd_box();

    bp00.set_surf_ptr( m_SurfPtr );
    bp10.set_surf_ptr( m_SurfPtr );
    bp01.set_surf_ptr( m_SurfPtr );
    bp11.set_surf_ptr( m_SurfPtr );

}

//===== Test If Patch Is Planar (within tol)  =====//
bool SurfPatch::test_planar( double tol ) const
{
    return test_planar_rel( tol / bnd_box.DiagDist() );
}

//===== Test If Patch Is Planar (within relative tol)  =====//
bool SurfPatch::test_planar_rel( double reltol ) const
{
    if ( sub_depth > 0 && reltol == m_PlanarTol )
    {
        return m_Planar;
    }

    surface_patch_type approx = m_Patch;
    approx.planar_approx();

    double dst = m_Patch.simple_eqp_distance_bound( approx );

    bool planar = dst < ( reltol * bnd_box.DiagDist() );

    if ( sub_depth > 0 )
    {
        m_PlanarTol = reltol;
        m_Planar = planar;
    }

    return planar;
}

// The direction normal to this patch's diagonals, and the extent of its control points along it.
// False where the diagonals give no direction.
bool SurfPatch::OwnExtent( vec3d &norm, double &hmin, double &hmax ) const
{
    if ( sub_depth > 0 && m_ExtentKnown )
    {
        norm = m_ExtentNorm;
        hmin = m_ExtentMin;
        hmax = m_ExtentMax;
        return m_ExtentNormOK;
    }

    int n = m_Patch.degree_u();
    int m = m_Patch.degree_v();

    bool ok = false;
    hmin = DBL_MAX;
    hmax = -DBL_MAX;

    norm = cross( vec3d( m_Patch.get_control_point( n, m ) ) - vec3d( m_Patch.get_control_point( 0, 0 ) ),
                  vec3d( m_Patch.get_control_point( 0, m ) ) - vec3d( m_Patch.get_control_point( n, 0 ) ) );
    if ( norm.mag() > 0.0 )
    {
        ok = true;
        norm.normalize();

        for ( int i = 0; i <= n; i++ )
        {
            for ( int j = 0; j <= m; j++ )
            {
                double h = dot( vec3d( m_Patch.get_control_point( i, j ) ), norm );
                hmin = std::min( hmin, h );
                hmax = std::max( hmax, h );
            }
        }
    }

    if ( sub_depth > 0 )
    {
        m_ExtentKnown = true;
        m_ExtentNormOK = ok;
        m_ExtentNorm = norm;
        m_ExtentMin = hmin;
        m_ExtentMax = hmax;
    }

    return ok;
}

//===== Test If Two Patches Are Apart Along This Patch's Normal =====//
// Each patch lies inside the hull of its control points, so where their control points' extents
// along a direction do not overlap, neither do the patches.  The direction is normal to this
// patch's diagonals.  That parts two nearly parallel surfaces as soon as each patch is thinner
// across than the gap between them, long before their bounding boxes do: the box of a patch
// that runs at an angle to the axes is as deep as the patch is wide.
bool SurfPatch::test_separated( const SurfPatch& other ) const
{
    vec3d norm;
    double amin, amax;
    if ( !OwnExtent( norm, amin, amax ) )
    {
        return false;
    }

    int on = other.m_Patch.degree_u();
    int om = other.m_Patch.degree_v();

    double bmin = DBL_MAX;
    double bmax = -DBL_MAX;
    for ( int i = 0; i <= on; i++ )
    {
        for ( int j = 0; j <= om; j++ )
        {
            double h = dot( vec3d( other.m_Patch.get_control_point( i, j ) ), norm );
            bmin = std::min( bmin, h );
            bmax = std::max( bmax, h );
        }
    }

    return bmin > amax || amin > bmax;
}

//===== Find Closest UW On Patch to Given Point with Initial Guess  =====//
void SurfPatch::find_closest_uw( const vec3d& pnt_in, const double guess_uw[2], double uw[2] ) const
{
    surface_point_type p;
    p << pnt_in.x(), pnt_in.y(), pnt_in.z();

    double u, w;
    eli::geom::intersect::minimum_distance( u, w, m_Patch, p, ( guess_uw[0] - u_min ) / ( u_max - u_min ), ( guess_uw[1] - w_min ) / ( w_max - w_min ) );

    uw[0] = u_min + u * ( u_max - u_min );
    uw[1] = w_min + w * ( w_max - w_min );
}

//===== Find Closest UW on Patch to Given Point for Approximately Planar Patch =====//
void SurfPatch::find_closest_uw_planar_approx( const vec3d& pnt_in, double uw[2] ) const
{
    // Note, this function assumes that the patch is approximately planar (see test_planar_rel)
    long an( degree_u() ), am( degree_v() );

    vec3d a0 = m_Patch.get_control_point( 0, 0 );  // origin
    vec3d a1 = m_Patch.get_control_point( an, 0 ); // u direction
    vec3d a2 = m_Patch.get_control_point( 0, am ); // v direction
    vec3d a3 = m_Patch.get_control_point( an, am );

    vec3d u_vec = a1 - a0;
    vec3d w_vec = a2 - a0;

    // Calculate normalized surface coordinates of the intersection point
    vec2d close_uw_01 = MapToPlane( pnt_in, a0, u_vec, w_vec );

    double u01 = clamp( close_uw_01.x(), 0.0, 1.0 );
    double w01 = clamp( close_uw_01.y(), 0.0, 1.0 );

    // A patch with a collapsed edge at its origin, as at the apex of a cone, is mapped from the
    // corner across from it.
    double area0 = cross( u_vec, w_vec ).mag();
    vec3d u_far = a2 - a3;
    vec3d w_far = a1 - a3;
    double area3 = cross( u_far, w_far ).mag();
    if ( area0 < 1.0e-3 * area3 )
    {
        vec2d far_uw_01 = MapToPlane( pnt_in, a3, u_far, w_far );
        u01 = clamp( 1.0 - far_uw_01.x(), 0.0, 1.0 );
        w01 = clamp( 1.0 - far_uw_01.y(), 0.0, 1.0 );
    }

    // Scale the normalized local surface coordinates [0, 1] by the patch U and W range
    uw[0] = u_min + u01 * ( u_max - u_min );
    uw[1] = w_min + w01 * ( w_max - w_min );
}

void SurfPatch::IntersectLineSeg( vec3d & p0, vec3d & p1, BndBox & line_box, vector< double > & t_vals ) const
{
    if ( !Compare( line_box, bnd_box ) )
    {
        return;
    }

    //==== Do Tri Seg intersection ====//
    if ( test_planar( 1.0e-5 ) )  // Uses a dimensional tolerance in test.
    {
        int n( m_Patch.degree_u() ), m( m_Patch.degree_v() );

        double r, s, t;
        vec3d OA1 = m_Patch.get_control_point( 0, 0 );
        vec3d A1 = m_Patch.get_control_point( n, m ) - OA1;
        vec3d B1 = m_Patch.get_control_point( n, 0 ) - OA1;
        vec3d C1 = m_Patch.get_control_point( 0, m ) - OA1;

        vec3d p1p0 = p1 - p0;

        if ( tri_seg_intersect( OA1, A1, B1, p0, p1p0, r, s, t ) )
        {
            AddTVal( t, t_vals );
        }
        if ( tri_seg_intersect( OA1, C1, A1, p0, p1p0, r, s, t ) )
        {
            AddTVal( t, t_vals );
        }
        return;
    }

    int n = degree_u();
    int m = degree_v();
    int d = GetSubDepth() + 1;

    SurfPatchPool &pool = SurfPatchPool::instance();
    SurfPatch *bps0, *bps1, *bps2, *bps3;
    int mark = pool.acquire4( n, m, d, bps0, bps1, bps2, bps3 );

    split_patch( *bps0, *bps1, *bps2, *bps3 );

    bps0->IntersectLineSeg( p0, p1, line_box, t_vals );
    bps1->IntersectLineSeg( p0, p1, line_box, t_vals );
    bps2->IntersectLineSeg( p0, p1, line_box, t_vals );
    bps3->IntersectLineSeg( p0, p1, line_box, t_vals );

    pool.release( mark );
}

void SurfPatch::AddTVal( double t, vector< double > & t_vals ) const
{
    bool add_flag = true;
    for ( int i = 0 ; i < ( int )t_vals.size() ; i++ )
    {
        if ( std::abs( t - t_vals[i] ) < 1.0e-6 )
        {
            add_flag = false;
        }
    }

    if ( add_flag )
    {
        t_vals.push_back( t );
    }
}

//===== Get the Patch Edge Lines for 3D Drawing =====//
vector < vec3d > SurfPatch::GetPatchDrawLines() const
{
    long an( degree_u() ), am( degree_v() );

    vec3d a0 = m_Patch.get_control_point( 0, 0 ); // origin
    vec3d a1 = m_Patch.get_control_point( an, 0 );  // u direction
    vec3d a2 = m_Patch.get_control_point( an, am ); // unused
    vec3d a3 = m_Patch.get_control_point( 0, am ); // v direction

    return vector < vec3d > {a0, a3, a3, a2, a2, a1, a1, a0};
}

