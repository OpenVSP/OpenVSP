//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// ISegChain
//
//////////////////////////////////////////////////////////////////////

#include "ISegChain.h"
#include "CfdMeshMgr.h"
#include "SurfCore.h"
#include "SurfaceIntersectionMgr.h"

#include <Eigen/Dense>

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <cassert>
#include <cstdlib>

//////////////////////////////////////////////////////////////////////
//==== UW Point on Surface ====//
//////////////////////////////////////////////////////////////////////
Puw::Puw()
{
    m_Surf = nullptr;
    m_KeepFlag = false;
}

Puw::Puw( Surf* s, const vec2d &uw )
{
    m_Surf = s;
    m_UW = uw;
    m_KeepFlag = false;
}

Puw::~Puw()
{
}


//////////////////////////////////////////////////////////////////////
//==== Shared Intersection Point ====//
//////////////////////////////////////////////////////////////////////
IPnt::IPnt()
{
    m_UsedFlag = false;
    m_GroupedFlag = false;
    m_KeepFlag = false;
    m_AllIndex = -1;
}

IPnt::IPnt( Puw* p0, Puw* p1 )
{
    m_UsedFlag = false;
    m_GroupedFlag = false;
    m_KeepFlag = false;
    m_AllIndex = -1;
    m_Puws.reserve( 2 );
    m_Puws.push_back( p0 );
    m_Puws.push_back( p1 );
}

IPnt::~IPnt()
{
}

void IPnt::CompPnt()
{
    vec3d psum;
    for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
    {
        vec2d uw = m_Puws[i]->m_UW;
        vec3d p  = m_Puws[i]->m_Surf->CompPnt( uw[0], uw[1] );
        psum = psum + p;
    }
    if ( m_Puws.size() )
    {
        psum = psum * ( 1.0 / ( double )m_Puws.size() );
    }

    m_Pnt = psum;
}

void IPnt::CompPnt_WithMetrics()
{
    vector < vec3d > pts( m_Puws.size() );
    vec3d psum;
    for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
    {
        vec2d uw = m_Puws[i]->m_UW;
        vec3d p  = m_Puws[i]->m_Surf->CompPnt( uw[0], uw[1] );
        psum = psum + p;

        pts[i] = p;
    }
    if ( m_Puws.size() )
    {
        psum = psum * ( 1.0 / ( double )m_Puws.size() );

        double dave = 0;
        for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
        {
            dave += dist( pts[i], psum );
        }
        dave /= m_Puws.size();

        printf( "Number in group %zu average spread %e\n", m_Puws.size(), dave );
    }

    m_Pnt = psum;
}

double IPnt::CalcDave()
{
    vector < vec3d > pts( m_Puws.size() );
    vec3d psum;
    double dave = -1;

    for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
    {
        vec2d uw = m_Puws[i]->m_UW;
        vec3d p  = m_Puws[i]->m_Surf->CompPnt( uw[0], uw[1] );
        psum = psum + p;

        pts[i] = p;
    }
    if ( m_Puws.size() )
    {
        dave = 0;
        psum = psum * ( 1.0 / ( double )m_Puws.size() );

        for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
        {
            dave += dist( pts[i], psum );
        }
        dave /= m_Puws.size();

    }

    return dave;
}

void IPnt::DumpMatlab( FILE* fp, int figno )
{
    vector < vec3d > pts( m_Puws.size() );

    fprintf( fp, "figure( %d );\n", figno );
    fprintf( fp, "hold on\n" );

    vec3d psum;
    for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
    {
        vec2d uw = m_Puws[i]->m_UW;
        vec3d p  = m_Puws[i]->m_Surf->CompPnt( uw[0], uw[1] );
        fprintf( fp, "plot3( %.19e, %.19e, %.19e, 'kx' );\n", p.x(), p.y(), p.z() );
        psum = psum + p;
        pts[i] = p;
    }
    if ( m_Puws.size() )
    {
        psum = psum * ( 1.0 / ( double )m_Puws.size() );
        fprintf( fp, "plot3( %.19e, %.19e, %.19e, 'bo' );\n", psum.x(), psum.y(), psum.z() );

        double dave = 0;
        for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
        {
            dave += dist( pts[i], psum );
        }
        dave /= m_Puws.size();
        fprintf( fp, "title( 'N = %zu dave = %.19e' );\n", m_Puws.size(), dave );
    }
    fprintf( fp, "hold off\n" );
    fprintf( fp, "axis equal\n" );

}

void IPnt::GetDOPts( vector < vec3d > &pts )
{
    int offset = pts.size();
    pts.resize( offset + m_Puws.size() );
    for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
    {
        vec2d uw = m_Puws[i]->m_UW;
        vec3d p  = m_Puws[i]->m_Surf->CompPnt( uw[0], uw[1] );
        pts[ i + offset ] = p;
    }
}

Puw* IPnt::GetPuw( Surf* surf )
{
    for ( int i = 0 ; i < ( int )m_Puws.size() ; i++ )
    {
        if ( surf == m_Puws[i]->m_Surf )
        {
            return m_Puws[i];
        }
    }
    return nullptr;
}

void IPnt::AddPuws( IPnt* ip )
{
    for ( int i = 0 ; i < ( int )ip->m_Puws.size() ; i++ )
    {
        m_Puws.push_back( ip->m_Puws[i] );
    }
}


void IPnt::AddSegRef( ISeg* seg )
{
    for ( int i = 0 ; i < ( int )m_Segs.size() ; i++ )
    {
        if ( m_Segs[i] == seg )
        {
            return;
        }
    }
    m_Segs.push_back( seg );

}
void IPnt::RemoveSegRef( ISeg* seg )
{
    vector< ISeg* > svec;
    for ( int i = 0 ; i < ( int )m_Segs.size() ; i++ )
    {
        if ( m_Segs[i] != seg )
        {
            svec.push_back( m_Segs[i] );
        }
    }
    m_Segs = svec;
}

//////////////////////////////////////////////////////////////////////
//==== IPnt Group ====//
//////////////////////////////////////////////////////////////////////
double IPntGroup::GroupDist( IPntGroup* g )
{
    vec3d p0 = m_IPntVec[0]->m_Pnt;
    vec3d p1 = g->m_IPntVec[0]->m_Pnt;

    return dist( p0, p1 );
}

void IPntGroup::AddGroup( IPntGroup* g )
{
    for ( int i = 0 ; i < ( int )g->m_IPntVec.size() ; i++ )
    {
        m_IPntVec.push_back( g->m_IPntVec[i] );
    }
}


//////////////////////////////////////////////////////////////////////
//==== Intersection Segment ====//
//////////////////////////////////////////////////////////////////////
ISeg::ISeg()
{
    m_SurfA = m_SurfB = nullptr;
    m_IPnt[0] = m_IPnt[1] = nullptr;
}

ISeg::~ISeg()
{
}

ISeg::ISeg( Surf* sA, Surf* sB, IPnt* ip0, IPnt* ip1 )
{
    m_SurfA = sA;
    m_SurfB = sB;
    m_IPnt[0] = ip0;
    m_IPnt[1] = ip1;
    ip0->AddSegRef( this );
    ip1->AddSegRef( this );
}

void ISeg::Copy( const ISeg & s )
{
    m_SurfA   = s.m_SurfA;
    m_SurfB   = s.m_SurfB;
    m_IPnt[0] = s.m_IPnt[0];
    m_IPnt[1] = s.m_IPnt[1];

}

bool ISeg::Match( ISeg* seg )
{
    double tol = 0.01 * 0.01;
    Puw* s1uw0 = m_IPnt[0]->GetPuw( m_SurfA );
    Puw* s1uw1 = m_IPnt[1]->GetPuw( m_SurfA );
    Puw* s2uw0 = seg->m_IPnt[0]->GetPuw( m_SurfA );
    Puw* s2uw1 = seg->m_IPnt[1]->GetPuw( m_SurfA );

    double d00 = dist_squared( s1uw0->m_UW, s2uw0->m_UW );
    double d11 = dist_squared( s1uw1->m_UW, s2uw1->m_UW );

    double d10 = dist_squared( s1uw1->m_UW, s2uw0->m_UW );
    double d01 = dist_squared( s1uw0->m_UW, s2uw1->m_UW );

    if ( d00 < tol && d11 < tol )
    {
        return true;
    }
    else if ( d10 < tol && d01 < tol )
    {
        return true;
    }

    return false;
}


void ISeg::FlipDir()
{
    IPnt* tmp = m_IPnt[0];
    m_IPnt[0] = m_IPnt[1];
    m_IPnt[1] = tmp;
}

double ISeg::MinDist( ISeg* seg )
{
    Puw* s1uw0 = m_IPnt[0]->GetPuw( m_SurfA );
    Puw* s1uw1 = m_IPnt[1]->GetPuw( m_SurfA );
    Puw* s2uw0 = seg->m_IPnt[0]->GetPuw( m_SurfA );
    Puw* s2uw1 = seg->m_IPnt[1]->GetPuw( m_SurfA );

    double min_dist = dist_squared( s1uw0->m_UW, s2uw0->m_UW );
    min_dist = min( min_dist, dist_squared( s1uw0->m_UW, s2uw1->m_UW )  );
    min_dist = min( min_dist, dist_squared( s1uw1->m_UW, s2uw0->m_UW )  );
    min_dist = min( min_dist, dist_squared( s1uw1->m_UW, s2uw1->m_UW )  );

    return min_dist;
}

double ISeg::MinDist( IPnt* ip )
{
    Puw* uw  = ip->GetPuw( m_SurfA );
    Puw* uw0 = m_IPnt[0]->GetPuw( m_SurfA );
    Puw* uw1 = m_IPnt[1]->GetPuw( m_SurfA );

    double min_dist = dist_squared( uw->m_UW, uw0->m_UW );
    min_dist = min( min_dist, dist_squared( uw->m_UW, uw1->m_UW )  );

    return min_dist;
}

void ISeg::JoinBack( ISeg* seg )
{
    double df = dist_squared( m_IPnt[1]->m_Pnt, seg->m_IPnt[0]->m_Pnt );
    double db = dist_squared( m_IPnt[1]->m_Pnt, seg->m_IPnt[1]->m_Pnt );

    if ( db < df )
    {
        seg->FlipDir();
    }
}

void ISeg::JoinFront( ISeg* seg )
{
    double df = dist_squared( m_IPnt[0]->m_Pnt, seg->m_IPnt[0]->m_Pnt );
    double db = dist_squared( m_IPnt[0]->m_Pnt, seg->m_IPnt[1]->m_Pnt );

    if ( df < db )
    {
        seg->FlipDir();
    }
}

ISeg* ISeg::Split( const ISegSplit &split, SurfaceIntersectionSingleton *MeshMgr )
{
    Surf* sPtr = split.m_Surf;
    const vec2d &uw = split.m_UW;

    vec2d uwa, uwb;
    if ( sPtr == m_SurfA )
    {
        double denom = dist( m_IPnt[0]->GetPuw( m_SurfA )->m_UW, m_IPnt[1]->GetPuw( m_SurfA )->m_UW );
        double numer = dist( m_IPnt[0]->GetPuw( m_SurfA )->m_UW, uw );
        double fract = 0.0;
        if ( denom )
        {
            fract = numer / denom;
        }
        uwa = uw;
        uwb = m_IPnt[0]->GetPuw( m_SurfB )->m_UW +
              ( m_IPnt[1]->GetPuw( m_SurfB )->m_UW - m_IPnt[0]->GetPuw( m_SurfB )->m_UW ) * fract;
        if ( split.m_OtherFlag )
        {
            uwb = split.m_UWOther;
        }
    }
    else
    {
        double denom = dist( m_IPnt[0]->GetPuw( m_SurfB )->m_UW, m_IPnt[1]->GetPuw( m_SurfB )->m_UW );
        double numer = dist( m_IPnt[0]->GetPuw( m_SurfB )->m_UW, uw );
        double fract = 0.0;
        if ( denom )
        {
            fract = numer / denom;
        }
        uwb = uw;
        uwa = m_IPnt[0]->GetPuw( m_SurfA )->m_UW +
              ( m_IPnt[1]->GetPuw( m_SurfA )->m_UW - m_IPnt[0]->GetPuw( m_SurfA )->m_UW ) * fract;
        if ( split.m_OtherFlag )
        {
            uwa = split.m_UWOther;
        }
    }

    if ( m_SurfA->ValidUW( uwa ) && m_SurfB->ValidUW( uwb ) )
    {
        Puw* pwa = new Puw( m_SurfA, uwa );
        MeshMgr->AddDelPuw( pwa );
        Puw* pwb = new Puw( m_SurfB, uwb );
        MeshMgr->AddDelPuw( pwb );
        IPnt* ip = new IPnt( pwa, pwb );
        MeshMgr->AddDelIPnt( ip );
        ip->CompPnt();
        ISeg* sseg = new ISeg( m_SurfA, m_SurfB, ip, m_IPnt[1] );
        m_IPnt[1] = ip;

        return sseg;
    }

    return nullptr;

}

/*
void ISeg::Draw()
{
    glBegin( GL_LINES );
      glVertex3dv( m_IPnt[0]->m_Pnt.data() );
      glVertex3dv( m_IPnt[1]->m_Pnt.data() );
    glEnd();
}
*/

////////////////////////////////////////////////////////////////////////
////==== Bound Box Surrounding ISeg Chains ====//
////////////////////////////////////////////////////////////////////////
ISegBox::~ISegBox()
{
    delete m_SubBox[0];
    delete m_SubBox[1];
}

// A box over eight segments or fewer is taken from their points; a larger one is split in two
// and made of its halves' boxes, which bound the same points.
void ISegBox::BuildSubDivide()
{
    if ( m_EndInd - m_BeginInd <= 8 )
    {
        vec2d uw0, uw1;
        for ( int i = m_BeginInd ; i < m_EndInd ; i++ )
        {
            uw0 = m_ChainPtr->m_ISegVec[i]->m_IPnt[0]->GetPuw( m_Surf )->m_UW;
            uw1 = m_ChainPtr->m_ISegVec[i]->m_IPnt[1]->GetPuw( m_Surf )->m_UW;
            m_Box.Update( vec3d( uw0.x(), uw0.y(), 0.0 ) );
            m_Box.Update( vec3d( uw1.x(), uw1.y(), 0.0 ) );
        }
        return;
    }

    m_SubBox[0] = new ISegBox;
    m_SubBox[1] = new ISegBox;

    m_SubBox[0]->m_ChainPtr = m_ChainPtr;
    m_SubBox[1]->m_ChainPtr = m_ChainPtr;

    m_SubBox[0]->m_Surf = m_Surf;
    m_SubBox[1]->m_Surf = m_Surf;

    int split = ( m_EndInd + m_BeginInd ) / 2;

    m_SubBox[0]->m_BeginInd = m_BeginInd;
    m_SubBox[0]->m_EndInd   = split;

    m_SubBox[1]->m_BeginInd = split;
    m_SubBox[1]->m_EndInd = m_EndInd;

    m_SubBox[0]->BuildSubDivide();
    m_SubBox[1]->BuildSubDivide();

    m_Box.Update( m_SubBox[0]->m_Box );
    m_Box.Update( m_SubBox[1]->m_Box );
}

// The surface of a segment that is not s
static Surf* OtherSurf( ISeg* seg, Surf* s )
{
    if ( seg->m_SurfA == s )
    {
        return seg->m_SurfB;
    }
    return seg->m_SurfA;
}

// A segment's parameters on one of its surfaces, a fraction t of the way along
static vec2d LerpUW( ISeg* seg, Surf* s, double t )
{
    vec2d uw0 = seg->m_IPnt[0]->GetPuw( s )->m_UW;
    vec2d uw1 = seg->m_IPnt[1]->GetPuw( s )->m_UW;
    return uw0 + ( uw1 - uw0 ) * t;
}

// Parameters within a surface
static void ClampUW( Surf* s, vec2d &uw )
{
    const SurfCore *core = s->GetSurfCore();
    uw[0] = std::min( std::max( uw[0], core->GetMinU() ), core->GetMaxU() );
    uw[1] = std::min( std::max( uw[1], core->GetMinW() ), core->GetMaxW() );
}

// The point on three surfaces nearest the guesses: a Newton solve of Sa = Sb = Sc in their six
// parameters.  Returns false, leaving the guesses, where it does not converge or lands farther
// than reach from where it started.
static bool IntersectThree( Surf* sa, vec2d &uwa, Surf* sb, vec2d &uwb, Surf* sc, vec2d &uwc, double reach )
{
    Surf* surfs[3] = { sa, sb, sc };
    vec2d uw[3] = { uwa, uwb, uwc };

    double size = std::max( sa->GetBBox().DiagDist(), std::max( sb->GetBBox().DiagDist(), sc->GetBBox().DiagDist() ) );
    double ftol = 1.0e-12 * size;

    for ( int k = 0; k < 3; k++ )
    {
        ClampUW( surfs[k], uw[k] );
    }
    vec3d start = sa->CompPnt( uw[0][0], uw[0][1] );

    bool converged = false;
    for ( int iter = 0; iter < 30 && !converged; iter++ )
    {
        vec3d p[3], du[3], dw[3];
        for ( int k = 0; k < 3; k++ )
        {
            p[k] = surfs[k]->CompPnt( uw[k][0], uw[k][1] );
            du[k] = surfs[k]->GetSurfCore()->CompTanU( uw[k][0], uw[k][1] );
            dw[k] = surfs[k]->GetSurfCore()->CompTanW( uw[k][0], uw[k][1] );
        }

        Eigen::Matrix < double, 6, 1 > f;
        Eigen::Matrix < double, 6, 6 > jac;
        jac.setZero();
        for ( int r = 0; r < 3; r++ )
        {
            f( r ) = p[0][r] - p[1][r];
            f( r + 3 ) = p[1][r] - p[2][r];

            jac( r, 0 ) = du[0][r];
            jac( r, 1 ) = dw[0][r];
            jac( r, 2 ) = -du[1][r];
            jac( r, 3 ) = -dw[1][r];

            jac( r + 3, 2 ) = du[1][r];
            jac( r + 3, 3 ) = dw[1][r];
            jac( r + 3, 4 ) = -du[2][r];
            jac( r + 3, 5 ) = -dw[2][r];
        }

        if ( f.lpNorm < Eigen::Infinity > () <= ftol )
        {
            converged = true;
            break;
        }

        Eigen::FullPivLU < Eigen::Matrix < double, 6, 6 > > lu( jac );
        if ( !lu.isInvertible() )
        {
            return false;
        }
        Eigen::Matrix < double, 6, 1 > dx = lu.solve( -f );

        for ( int k = 0; k < 3; k++ )
        {
            uw[k][0] += dx( 2 * k );
            uw[k][1] += dx( 2 * k + 1 );
            ClampUW( surfs[k], uw[k] );
        }
    }

    if ( !converged || dist( sa->CompPnt( uw[0][0], uw[0][1] ), start ) > reach )
    {
        return false;
    }

    uwa = uw[0];
    uwb = uw[1];
    uwc = uw[2];
    return true;
}

// The fraction of the way from a to b at which uw projects onto the segment between them, and
// whether it falls within it
static bool FractionOnSeg( const vec2d &uw, const vec2d &a, const vec2d &b, double &frac )
{
    vec2d ab = b - a;
    double len2 = dot( ab, ab );
    if ( len2 <= 0.0 )
    {
        return false;
    }

    frac = dot( uw - a, ab ) / len2;

    return frac >= 0.0 && frac <= 1.0;
}

// Where two segments meet end to end, the end they share and how far along each it lies.  Two
// curves that touch at a point of both are cut there however they meet, and the crossing test
// misses a touch at an end by rounding, or between segments close to parallel.
static bool SharedEnd( const vec2d &p0, const vec2d &p1, const vec2d &p2, const vec2d &p3, vec2d &pnt,
                       double &t0, double &t1 )
{
    const double tol = 1.0e-12;
    const vec2d *a[2] = { &p0, &p1 };
    const vec2d *b[2] = { &p2, &p3 };

    for ( int i = 0; i < 2; i++ )
    {
        for ( int j = 0; j < 2; j++ )
        {
            if ( dist( *a[i], *b[j] ) < tol )
            {
                pnt = *a[i];
                t0 = i;
                t1 = j;
                return true;
            }
        }
    }

    return false;
}

// Whether two chains run together near segments i of a and j of b: a segment of a at or next to i
// has both ends on those of a segment of b at or next to j.
static bool RunTogether( ISegChain* a, int i, ISegChain* b, int j, Surf* s )
{
    const double tol = 1.0e-12;

    for ( int ii = i - 1; ii <= i + 1; ii++ )
    {
        if ( ii < 0 || ii >= ( int )a->m_ISegVec.size() )
        {
            continue;
        }
        vec2d a0 = a->m_ISegVec[ii]->m_IPnt[0]->GetPuw( s )->m_UW;
        vec2d a1 = a->m_ISegVec[ii]->m_IPnt[1]->GetPuw( s )->m_UW;

        for ( int jj = j - 1; jj <= j + 1; jj++ )
        {
            if ( jj < 0 || jj >= ( int )b->m_ISegVec.size() )
            {
                continue;
            }
            vec2d b0 = b->m_ISegVec[jj]->m_IPnt[0]->GetPuw( s )->m_UW;
            vec2d b1 = b->m_ISegVec[jj]->m_IPnt[1]->GetPuw( s )->m_UW;

            if ( ( dist( a0, b0 ) < tol && dist( a1, b1 ) < tol ) ||
                 ( dist( a0, b1 ) < tol && dist( a1, b0 ) < tol ) )
            {
                return true;
            }
        }
    }

    return false;
}

void ISegBox::Intersect( ISegBox* box )
{
    int i, j;
    if ( !Compare( m_Box, box->m_Box ) )
    {
        return;
    }

    if ( m_SubBox[0] && m_SubBox[1] )
    {
        m_SubBox[0]->Intersect( box );
        m_SubBox[1]->Intersect( box );
    }
    else if ( box->m_SubBox[0] && box->m_SubBox[1] )
    {
        Intersect( box->m_SubBox[0] );
        Intersect( box->m_SubBox[1] );
    }
    else
    {
        //==== Check Segments for Intersections ====//
        for (  i = m_BeginInd ; i < m_EndInd ; i++ )
        {
            vec2d p0 = m_ChainPtr->m_ISegVec[i]->m_IPnt[0]->GetPuw( m_Surf )->m_UW;
            vec2d p1 = m_ChainPtr->m_ISegVec[i]->m_IPnt[1]->GetPuw( m_Surf )->m_UW;
            for ( j = box->m_BeginInd ; j < box->m_EndInd ; j++ )
            {
                vec2d int_pnt;
                vec2d p2 = box->m_ChainPtr->m_ISegVec[j]->m_IPnt[0]->GetPuw( m_Surf )->m_UW;
                vec2d p3 = box->m_ChainPtr->m_ISegVec[j]->m_IPnt[1]->GetPuw( m_Surf )->m_UW;

                double t0, t1;
                if ( seg_seg_intersect( p0, p1, p2, p3, int_pnt, t0, t1 ) ||
                     ( SharedEnd( p0, p1, p2, p3, int_pnt, t0, t1 ) &&
                       !RunTogether( m_ChainPtr, i, box->m_ChainPtr, j, m_Surf ) ) )
                {
                    ISeg* seg0 = m_ChainPtr->m_ISegVec[i];
                    ISeg* seg1 = box->m_ChainPtr->m_ISegVec[j];

                    // Each chain's other surface.  Two curves on one surface cross where it
                    // meets both of the others, so where the three are different surfaces the
                    // crossing is the point on all three, and each chain ends on it exactly.
                    Surf* sx = OtherSurf( seg0, m_Surf );
                    Surf* sy = OtherSurf( seg1, m_Surf );

                    vec2d uws = int_pnt;
                    vec2d uwx = LerpUW( seg0, sx, t0 );
                    vec2d uwy = LerpUW( seg1, sy, t1 );

                    double reach = dist( seg0->m_IPnt[0]->m_Pnt, seg0->m_IPnt[1]->m_Pnt ) +
                                   dist( seg1->m_IPnt[0]->m_Pnt, seg1->m_IPnt[1]->m_Pnt );

                    // The point on all three is used only where it lies on both segments, each
                    // split at the fraction along its segment the point falls at
                    double s0 = 0.0;
                    double s1 = 0.0;
                    if ( sx != m_Surf && sy != m_Surf && sx != sy &&
                         IntersectThree( m_Surf, uws, sx, uwx, sy, uwy, reach ) &&
                         FractionOnSeg( uws, p0, p1, s0 ) && FractionOnSeg( uws, p2, p3, s1 ) )
                    {
                        m_ChainPtr->AddSplit( m_Surf, i, uws, s0, uwx );
                        box->m_ChainPtr->AddSplit( box->m_Surf, j, uws, s1, uwy );
                    }
                    else
                    {
                        m_ChainPtr->AddSplit( m_Surf, i, int_pnt, t0 );
                        box->m_ChainPtr->AddSplit( box->m_Surf, j, int_pnt, t1 );
                    }
                }
            }
        }
    }
}

void ISegBox::AppendLineSegs( vector < vec3d > &lsegs )
{
    vec3d uw;
    vec3d pnt0, pnt;

    if ( m_Surf )
    {
        uw = m_Box.GetCornerPnt( 0 );
        pnt = m_Surf->CompPnt( uw.x(), uw.y() );
        pnt0 = pnt;

        lsegs.push_back( pnt );

        uw = m_Box.GetCornerPnt( 1 );
        pnt = m_Surf->CompPnt( uw.x(), uw.y() );

        lsegs.push_back( pnt );
        lsegs.push_back( pnt );

        uw = m_Box.GetCornerPnt( 3 );
        pnt = m_Surf->CompPnt( uw.x(), uw.y() );

        lsegs.push_back( pnt );
        lsegs.push_back( pnt );

        uw = m_Box.GetCornerPnt( 2 );
        pnt = m_Surf->CompPnt( uw.x(), uw.y() );

        lsegs.push_back( pnt );
        lsegs.push_back( pnt );

        lsegs.push_back( pnt0 );
    }

    if ( m_SubBox[0] )
    {
        m_SubBox[0]->AppendLineSegs( lsegs );
        m_SubBox[1]->AppendLineSegs( lsegs );
    }
}



//
//void ISegBox::Draw()
//{
//  if (!m_Surf)
//      return;
//
//  vec3d uw;
//  vec3d pnt;
//  glLineWidth( 1.0 );
//
//  glColor3ub( 0, 255, 0 );
//
//  glBegin( GL_LINE_LOOP );
//
//  uw = m_Box.get_pnt( 0 );
//  pnt = m_Surf->CompPnt( uw.x(), uw.y() );
//  glVertex3dv( pnt.data() );
//  uw = m_Box.get_pnt( 1 );
//  pnt = m_Surf->CompPnt( uw.x(), uw.y() );
//  glVertex3dv( pnt.data() );
//  uw = m_Box.get_pnt( 3 );
//  pnt = m_Surf->CompPnt( uw.x(), uw.y() );
//  glVertex3dv( pnt.data() );
//  uw = m_Box.get_pnt( 2 );
//  pnt = m_Surf->CompPnt( uw.x(), uw.y() );
//  glVertex3dv( pnt.data() );
//
//  glEnd();
//
//  if ( m_SubBox[0] )
//      m_SubBox[0]->Draw();
//
//  if ( m_SubBox[1] )
//      m_SubBox[1]->Draw();
//}

//////////////////////////////////////////////////////////////////////
//==== ISeg Chain - Intersection Between Two Surfaces ====//
//////////////////////////////////////////////////////////////////////
ISegChain::ISegChain()
{
    m_SurfA = m_SurfB = nullptr;
    m_BorderFlag = false;
    m_WakeAttachChain = nullptr;
    m_SSIntersectIndex = -1;
    m_PatchJoinFlag = false;
}

ISegChain::~ISegChain()
{
    int i;
    for ( i = 0 ; i < ( int )m_ISegVec.size() ; i++ )
    {
        delete m_ISegVec[i];
    }

    for ( i = 0 ; i < ( int )m_SplitVec.size() ; i++ )
    {
        delete m_SplitVec[i];
    }

    for ( i = 0 ; i < ( int )m_CreatedIPnts.size() ; i++ )
    {
        delete m_CreatedIPnts[i];
    }

}

void ISegChain::FlipDir()
{
    std::reverse( m_ISegVec.begin(), m_ISegVec.end() );

    for ( int i = 0 ; i < ( int )m_ISegVec.size() ; i++ )
    {
        m_ISegVec[i]->FlipDir();
    }
}

double ISegChain::MatchDist( ISeg* seg )
{
    ISeg* frontSeg = m_ISegVec.front();
    ISeg* backSeg = m_ISegVec.back();

    if ( frontSeg->m_SurfA != seg->m_SurfA || frontSeg->m_SurfB != seg->m_SurfB )
    {
        return 1.0e12;
    }

    double close_dist = seg->MinDist( frontSeg->m_IPnt[0] );
    close_dist = min( close_dist, seg->MinDist( backSeg->m_IPnt[1] ) );

    return close_dist;
}

double ISegChain::ChainDist( ISegChain* B )
{
    ISeg* frontSegA = m_ISegVec.front();
    ISeg* frontSegB = B->m_ISegVec.front();

    if ( frontSegA->m_SurfA != frontSegB->m_SurfA || frontSegA->m_SurfB != frontSegB->m_SurfB )
    {
        return 1.0e12;
    }

    ISeg* backSegA = m_ISegVec.back();
    ISeg* backSegB = B->m_ISegVec.back();

    double close_dist = frontSegA->MinDist( frontSegB );
    close_dist = min( close_dist, frontSegA->MinDist( backSegB ) );
    close_dist = min( close_dist, backSegA->MinDist( frontSegB ) );
    close_dist = min( close_dist, backSegA->MinDist( backSegB ) );

    return close_dist;
}

// Test if ISegChain B matches this ISegChain.
bool ISegChain::Match( ISegChain* B )
{
    double tol = 1e-8;

    // Check that parent surfaces are the same.
    if( m_SurfA->GetSurfID() != B->m_SurfA->GetSurfID() )
    {
        return false;
    }

    // Find 3d x,y,z coordinates of each chain's end points.
    ISeg* frontSegA = m_ISegVec.front();
    frontSegA->m_IPnt[0]->CompPnt();
    vec3d pA0 = frontSegA->m_IPnt[0]->m_Pnt;

    ISeg* frontSegB = B->m_ISegVec.front();
    frontSegB->m_IPnt[0]->CompPnt();
    vec3d pB0 = frontSegB->m_IPnt[0]->m_Pnt;

    ISeg* backSegA = m_ISegVec.back();
    backSegA->m_IPnt[1]->CompPnt();
    vec3d pA1 = backSegA->m_IPnt[1]->m_Pnt;

    ISeg* backSegB = B->m_ISegVec.back();
    backSegB->m_IPnt[1]->CompPnt();
    vec3d pB1 = backSegB->m_IPnt[1]->m_Pnt;

    // Test for matching end points.
    if( dist_squared( pA0, pB0 ) < tol && dist_squared( pA1, pB1 ) < tol )
    {
        return true;
    }

    // Check for flipped matching end points.
    if( dist_squared( pA0, pB1 ) < tol && dist_squared( pA1, pB0 ) < tol )
    {
        this->FlipDir();
        printf( "Flipping\n" );
        return true;
    }

    // No match.
    return false;
}

bool ISegChain::Valid()
{
    if ( m_ISegVec.size() < 1 )
    {
        return false;
    }

    double len = 0.0;
    for ( int i = 0 ; i < ( int )m_ISegVec.size() ; i++ )
    {
        len += dist( m_ISegVec[i]->m_IPnt[0]->m_Pnt, m_ISegVec[i]->m_IPnt[1]->m_Pnt );
    }

    // At least 1e-4 long, or 2.5e-5 of the size of the surfaces it lies on where that is less
    double tol = 1.0e-4;
    if ( m_SurfA && m_SurfB )
    {
        double size = std::max( m_SurfA->GetBBox().DiagDist(), m_SurfB->GetBBox().DiagDist() );
        tol = std::min( tol, 2.5e-5 * size );
    }

    return len >= tol;
}

void ISegChain::BuildBoxes()
{
    if ( m_ISegVec.size() == 0 )
    {
        return;
    }

    m_SurfA = m_ISegVec[0]->m_SurfA;
    m_SurfB = m_ISegVec[0]->m_SurfB;

    m_ISegBoxA.m_ChainPtr = this;
    m_ISegBoxA.m_Surf = m_SurfA;

    m_ISegBoxA.m_BeginInd = 0;
    m_ISegBoxA.m_EndInd   = m_ISegVec.size();

    m_ISegBoxA.BuildSubDivide();

    m_ISegBoxB.m_ChainPtr = this;
    m_ISegBoxB.m_Surf = m_SurfB;

    m_ISegBoxB.m_BeginInd = 0;
    m_ISegBoxB.m_EndInd   = m_ISegVec.size();

    m_ISegBoxB.BuildSubDivide();

}

// Free the boxes BuildBoxes made below the two top ones.
void ISegChain::ClearBoxes()
{
    ISegBox* boxes[2] = { &m_ISegBoxA, &m_ISegBoxB };
    for ( int i = 0 ; i < 2 ; i++ )
    {
        delete boxes[i]->m_SubBox[0];
        delete boxes[i]->m_SubBox[1];
        boxes[i]->m_SubBox[0] = nullptr;
        boxes[i]->m_SubBox[1] = nullptr;
    }
}

void ISegChain::Intersect( Surf* surfPtr, ISegChain* B )
{
    ISegBox* box1;
    if ( surfPtr == m_SurfA )
    {
        box1 = &m_ISegBoxA;
    }
    else
    {
        box1 = &m_ISegBoxB;
    }

    ISegBox* box2;
    if ( surfPtr == B->m_SurfA )
    {
        box2 = &B->m_ISegBoxA;
    }
    else
    {
        box2 = &B->m_ISegBoxB;
    }

    box1->Intersect( box2 );

}

void ISegChain::AddSplit( Surf* surfPtr, int index, const vec2d &int_pnt, double t )
{
    //jrg 9/27
    //==== Check if chain already has a point there =====//
    //double tol = 0.00001;
    //if ( surfPtr == m_SurfA )
    //{
    //  if ( dist( int_pnt, m_ISegVec[index]->m_IPnt[0]->GetPuw(m_SurfA)->m_UW ) < tol )
    //      return;
    //  if ( dist( int_pnt, m_ISegVec[index]->m_IPnt[1]->GetPuw(m_SurfA)->m_UW ) < tol )
    //      return;
    //}
    //else if ( surfPtr == m_SurfB )
    //{
    //  if ( dist( int_pnt, m_ISegVec[index]->m_IPnt[0]->GetPuw(m_SurfB)->m_UW ) < tol )
    //      return;
    //  if ( dist( int_pnt, m_ISegVec[index]->m_IPnt[1]->GetPuw(m_SurfB)->m_UW ) < tol )
    //      return;
    //}


    ISegSplit* split = new ISegSplit;
    split->m_Surf  = surfPtr;
    split->m_Index = index;
    split->m_Fract = t;
    split->m_UW    = int_pnt;
    m_SplitVec.push_back( split );

}

void ISegChain::AddSplit( Surf* surfPtr, int index, const vec2d &int_pnt, double t, const vec2d &uw_other )
{
    AddSplit( surfPtr, index, int_pnt, t );
    m_SplitVec.back()->m_OtherFlag = true;
    m_SplitVec.back()->m_UWOther = uw_other;
}
bool ISegChain::AddBorderSplit( Puw* uw )
{

//  double tol = 0.000001;
    double tol = 1.0e-3;
    Surf* surfPtr = uw->m_Surf;

    int closest_index = -1;
    double closest_fract = 0.0;
    double closest_dist = 1.0e12;
    vec2d closest_proj;
    double split_tol = tol;

    if ( m_SurfA == m_SurfB )
    {
        split_tol = 1e-1;
    }

    for ( int i = 0 ; i < ( int )m_ISegVec.size() ; i++ )
    {
        //==== Find Distance From Seg ====//
        vec2d iuw0 = m_ISegVec[i]->m_IPnt[0]->GetPuw( surfPtr )->m_UW;
        vec2d iuw1 = m_ISegVec[i]->m_IPnt[1]->GetPuw( surfPtr )->m_UW;
        double u = proj_pnt_on_line_u( iuw0, iuw1, uw->m_UW );
        if ( ( u >= 0.0 && u <= 1.0 ) && 
            ( !( u >= ( 1.0 - 1e-5 ) && i == m_ISegVec.size() - 1 ) && !( u <= 1e-5 && i == 0 ) ) ) // Do not split endpoints of m_ISegVec
        {
            vec2d proj = iuw0 + ( iuw1 - iuw0 ) * u;

//jrg Why 3D ????
            //==== Find Distance in 3D ====//
            vec3d proj3d = surfPtr->CompPnt( proj[0], proj[1] );
            vec3d uw3d =  surfPtr->CompPnt( uw->m_UW[0], uw->m_UW[1] );

            double d = dist( uw3d, proj3d );
            if ( d < closest_dist )
            {
                closest_dist = d;
                closest_index = i;
                closest_proj = proj;
                closest_fract = 0.0;
                vec3d p0 = surfPtr->CompPnt( iuw0[0], iuw0[1] );
                vec3d p1 = surfPtr->CompPnt( iuw1[0], iuw1[1] );
                double denom = dist( p0, p1 );
                if ( denom > 1.0e-7 )
                {
                    closest_fract = dist( p0, proj3d ) / denom;
                }
            }
        }
    }

    // An end of the chain is not split, compared here in 3D, relative to the length of the end
    // segment: a cap whose grid collapses reaches one point from more than one u,w.
    const double endtol = 1.0e-5;
    vec3d uw3d = surfPtr->CompPnt( uw->m_UW[0], uw->m_UW[1] );
    ISeg* front = m_ISegVec.front();
    ISeg* back = m_ISegVec.back();
    if ( dist( uw3d, front->m_IPnt[0]->m_Pnt ) < endtol * dist( front->m_IPnt[0]->m_Pnt, front->m_IPnt[1]->m_Pnt ) ||
         dist( uw3d, back->m_IPnt[1]->m_Pnt ) < endtol * dist( back->m_IPnt[0]->m_Pnt, back->m_IPnt[1]->m_Pnt ) )
    {
        return false;
    }

    if ( closest_dist < split_tol )
    {
        ISegSplit* split = new ISegSplit;
        split->m_Surf  = surfPtr;
        split->m_Index = closest_index;
        split->m_Fract = closest_fract;
        // On the segment, where ISeg::Split measures its fraction
        split->m_UW    = closest_proj;
        m_SplitVec.push_back( split );
        return true; // AddBorderSplit success
    }
    return false; // AddBorderSplit failure

#ifdef DEBUG_CFD_MESH
    static bool once = true;
    if ( once )
    {
        fprintf( CfdMeshMgr.m_DebugFile, "ISegChain::AddBorderSplit \n" );
        once = false;
    }
    if ( closest_dist < 0.1 )
    {
        fprintf( CfdMeshMgr.m_DebugFile, "  Closest_Dist = %12.10f\n", closest_dist );
    }
#endif

}

//void ISegChain::AddBorderSplit( IPnt* ip, Puw* uw )
//{
//  double tol = 0.001;
//  Surf* surfPtr = uw->m_Surf;
//  bool add_flag = true;
//  int  add_index = -1;
//  for ( int i = 0 ; i < (int)m_ISegVec.size() ; i++ )
//  {
//      vec2d iuw0 = m_ISegVec[i]->m_IPnt[0]->GetPuw(surfPtr)->m_UW;
//      vec2d iuw1 = m_ISegVec[i]->m_IPnt[1]->GetPuw(surfPtr)->m_UW;
//      double del_u = fabs( iuw0[0] - uw->m_UW[0] );
//      double del_w = fabs( iuw0[1] - uw->m_UW[1] );
//      if ( del_u > tol && del_w > tol )
//      {
//          add_flag = false;
//      }
//      else if ( (del_u > del_w) && ( uw->m_UW[0] >= iuw0[0] ) && ( uw->m_UW[0] <= iuw1[0] )  )
//      {
//          add_index = i;
//      }
//      else if ( (del_u > del_w) && ( uw->m_UW[0] <= iuw0[0] ) && ( uw->m_UW[0] >= iuw1[0] )  )
//      {
//          add_index = i;
//      }
//      else if ( (del_u <= del_w) && ( uw->m_UW[1] >= iuw0[1] ) && ( uw->m_UW[1] <= iuw1[1] ) )
//      {
//          add_index = i;
//      }
//      else if ( (del_u <= del_w) && ( uw->m_UW[1] <= iuw0[1] ) && ( uw->m_UW[1] >= iuw1[1] ) )
//      {
//          add_index = i;
//      }
//  }
//
//  if ( add_flag && add_index >= 0 )
//  {
//      ISegSplit* split = new ISegSplit;
//      split->m_Surf  = surfPtr;
//      split->m_Index = add_index;
//      split->m_UW    = uw->m_UW;
//      m_SplitVec.push_back( split );
//  }
//}


// When splitting intersection chains (IntersectSplitChains) or border curves (SplitBorderCurves), compound
// intersections can lead to identified split points that are separate, but should be coincident.  MergeSplits
// identifies these splits and merges them.
// Coincident splits are identified with a dimensional (model XYZ) tolerance.  This tolerance could likely be much
// larger than it is as it is really a search radius.  We do not expect false positives to be very close at all.
// When done, the first split identified of each group is used.  No averaging or smearing is currently performed.
void ISegChain::MergeSplits()
{
    int i, j;
    //==== Compute 3D Pnts ====//
    for (  i = 0 ; i < ( int )m_SplitVec.size() ; i++ )
    {
        vec2d uw = m_SplitVec[i]->m_UW;
        m_SplitVec[i]->m_Pnt  = m_SplitVec[i]->m_Surf->CompPnt( uw[0], uw[1] );
    }

//  double tol = 0.01;
    double tol = 1.0e-6;
    vector < vector< ISegSplit* > > mergedVec;

    // A split joins the first group made whose first split is within tol of it.  Groups are found
    // through cells two tol across; a group or split with no cell is compared with every split or
    // group.
    const double cellsize = 2.0 * tol;
    const double cellmax = 1.0e15;
    map < array < long long, 3 >, vector < int > > cells;
    vector < int > loose;

    for (  i = 0 ; i < ( int )m_SplitVec.size() ; i++ )
    {
        const vec3d &p = m_SplitVec[i]->m_Pnt;
        bool usable = true;
        for ( int k = 0; k < 3; k++ )
        {
            if ( !std::isfinite( p[k] ) || fabs( p[k] / cellsize ) > cellmax )
            {
                usable = false;
            }
        }

        array < long long, 3 > cell = { 0, 0, 0 };
        int join = -1;

        if ( !usable )
        {
            for ( j = 0 ; j < ( int )mergedVec.size() ; j++ )
            {
                if ( dist( p, mergedVec[j][0]->m_Pnt ) < tol )
                {
                    join = j;
                    break;
                }
            }
        }
        else
        {
            for ( j = 0 ; j < ( int )loose.size() ; j++ )
            {
                if ( dist( p, mergedVec[ loose[j] ][0]->m_Pnt ) < tol )
                {
                    join = loose[j];
                    break;
                }
            }

            cell[0] = ( long long ) floor( p.x() / cellsize );
            cell[1] = ( long long ) floor( p.y() / cellsize );
            cell[2] = ( long long ) floor( p.z() / cellsize );

            for ( int dx = -1; dx <= 1; dx++ )
            {
                for ( int dy = -1; dy <= 1; dy++ )
                {
                    for ( int dz = -1; dz <= 1; dz++ )
                    {
                        array < long long, 3 > nbcell = { cell[0] + dx, cell[1] + dy, cell[2] + dz };
                        map < array < long long, 3 >, vector < int > >::const_iterator it = cells.find( nbcell );
                        if ( it == cells.end() )
                        {
                            continue;
                        }

                        // Groups in the order made; the first within tol is the earliest.
                        const vector < int > &groups = it->second;
                        for ( j = 0 ; j < ( int )groups.size() ; j++ )
                        {
                            if ( join >= 0 && groups[j] > join )
                            {
                                break;
                            }
                            if ( dist( p, mergedVec[ groups[j] ][0]->m_Pnt ) < tol )
                            {
                                join = groups[j];
                                break;
                            }
                        }
                    }
                }
            }
        }

        if ( join >= 0 )
        {
            // A split joins one group only, so it is freed at most once below.
            mergedVec[ join ].push_back( m_SplitVec[i] );
        }
        else
        {
            vector< ISegSplit* > v;
            v.push_back( m_SplitVec[i] );
            mergedVec.push_back( v );

            if ( usable )
            {
                cells[ cell ].push_back( ( int )mergedVec.size() - 1 );
            }
            else
            {
                loose.push_back( ( int )mergedVec.size() - 1 );
            }
        }
    }

    // A group's split is one whose other surface's parameters are known, where there is one
    vector< ISegSplit* > newVec;
    for (  j = 0 ; j < ( int )mergedVec.size() ; j++ )
    {
        ISegSplit* keep = mergedVec[j][0];
        for ( int k = 0 ; k < ( int )mergedVec[j].size() ; k++ )
        {
            if ( mergedVec[j][k]->m_OtherFlag )
            {
                keep = mergedVec[j][k];
                break;
            }
        }
        newVec.push_back( keep );

        for ( int k = 0 ; k < ( int )mergedVec[j].size() ; k++ )
        {
            if ( mergedVec[j][k] != keep )
            {
                delete mergedVec[j][k];
            }
        }
    }
    m_SplitVec = newVec;
}


void ISegChain::RemoveChainEndSplits()
{
    double tol = 1.0e-7;

    Puw* frontPuwA = m_ISegVec.front()->m_IPnt[0]->GetPuw( m_SurfA );
    Puw* frontPuwB = m_ISegVec.front()->m_IPnt[0]->GetPuw( m_SurfB );
    Puw* backPuwA  = m_ISegVec.back()->m_IPnt[1]->GetPuw( m_SurfA );
    Puw* backPuwB  = m_ISegVec.back()->m_IPnt[1]->GetPuw( m_SurfB );

    //==== Check Distance ====//
    vector< ISegSplit* > newVec;
    for (  int i = 0 ; i < ( int )m_SplitVec.size() ; i++ )
    {
        ISegSplit* split = m_SplitVec[i];
        double close_dist = 1.0e12;
        if ( split->m_Surf == m_SurfA )
        {
            double dfront = dist( split->m_UW, frontPuwA->m_UW );
            if ( dfront < close_dist )
            {
                close_dist = dfront;
            }
            double dback = dist( split->m_UW, backPuwA->m_UW );
            if ( dback < close_dist )
            {
                close_dist = dback;
            }
        }
        else if ( split->m_Surf == m_SurfB )
        {
            double dfront = dist( split->m_UW, frontPuwB->m_UW );
            if ( dfront < close_dist )
            {
                close_dist = dfront;
            }
            double dback = dist( split->m_UW, backPuwB->m_UW );
            if ( dback < close_dist )
            {
                close_dist = dback;
            }
        }
        else
        {
            assert( 0 );
        }

        if ( close_dist > tol )
        {
            newVec.push_back( split );
        }
        else
        {
            delete split;
        }

    }

    m_SplitVec = newVec;

}




bool SplitCompare( const ISegSplit* a, const ISegSplit* b )
{
    if ( a->m_Index == b->m_Index )
    {
        return ( a->m_Fract > b->m_Fract );
    }
    return ( a->m_Index > b->m_Index );
}


vector< ISegChain* > ISegChain::SortAndSplit( SurfaceIntersectionSingleton *MeshMgr )
{
//for ( int i = 0 ; i < (int)m_SplitVec.size() ; i++ )
//  printf("Split Index = %d %f\n", m_SplitVec[i]->m_Index,  m_SplitVec[i]->m_Fract );

    sort( m_SplitVec.begin(), m_SplitVec.end(), SplitCompare );

//for ( int i = 0 ; i < (int)m_SplitVec.size() ; i++ )
//  printf("Sort Split Index = %d %f\n", m_SplitVec[i]->m_Index,  m_SplitVec[i]->m_Fract );

    vector< ISegChain* > new_chains;

    for ( int i = 0 ; i < ( int )m_SplitVec.size() ; i++ )
    {
        ISegSplit* s = m_SplitVec[i];
        ISeg* new_seg = m_ISegVec[s->m_Index]->Split( *s, MeshMgr );

        if ( new_seg )
        {
            ISegChain* nc = new ISegChain();
            nc->m_SurfA = m_SurfA;
            nc->m_SurfB = m_SurfB;
            nc->m_PatchJoinFlag = m_PatchJoinFlag;
            nc->m_ALine = m_ALine;
            nc->m_BLine = m_BLine;
            nc->m_ISegVec.reserve( m_ISegVec.size() - s->m_Index );
            nc->m_ISegVec.push_back( new_seg );
            for ( int j = s->m_Index + 1 ; j < ( int )m_ISegVec.size() ; j++ )
            {
                nc->m_ISegVec.push_back( m_ISegVec[j] );
            }

            int num_remove = ( int )m_ISegVec.size() - s->m_Index - 1;
            for ( int j = 0 ; j < num_remove ; j++ )
            {
                m_ISegVec.pop_back();
            }

            new_chains.push_back( nc );
        }
    }

    return new_chains;
}

vector< ISegChain* > ISegChain::FindCoPlanarChains( Surf* sPtr, SurfaceIntersectionSingleton *MeshMgr )
{
    vector< ISegChain* > new_chains;

    vector< IPnt* > ipnt_vec;
    for ( int i = 0 ; i < ( int )m_TessVec.size() ; i++ )
    {
        IPnt* ip = m_TessVec[i];
        vec3d p = ip->m_Pnt;

        //==== See if Point Is On Surface ====//
        double tol = 1.0e-04;
        vec2d uw = sPtr->ClosestUW( p, sPtr->GetSurfCore()->GetMidU(), sPtr->GetSurfCore()->GetMidW() );

        vec3d sp = sPtr->CompPnt( uw[0], uw[1] );

        if ( dist( p, sp ) < tol )
        {
            Puw* puwa = new Puw( sPtr, vec2d( uw[0], uw[1] ) );
            MeshMgr->AddDelPuw( puwa );

            Puw* puwb = new Puw( sPtr, vec2d( uw[0], uw[1] ) );
            MeshMgr->AddDelPuw( puwb );

            IPnt* newip  = new IPnt( puwa, puwb );
            m_CreatedIPnts.push_back( newip );

            ipnt_vec.push_back( newip );
        }
    }

    if ( ipnt_vec.size() > 1 )
    {
        ISegChain* nc = new ISegChain();
        nc->m_SurfA = sPtr;
        nc->m_SurfB = sPtr;
        nc->m_BorderFlag = true;
        new_chains.push_back( nc );

        nc->m_TessVec = ipnt_vec;
    }

    return new_chains;
}


void ISegChain::MergeInteriorIPnts()
{
    for ( int i = 1 ; i < ( int )m_ISegVec.size() ; i++ )
    {
        IPnt* ipe = m_ISegVec[i - 1]->m_IPnt[1];

#ifdef DEBUG_CFD_MESH
        IPnt* ipb = m_ISegVec[i]->m_IPnt[0];
        static double max_dist = 0.0;
        double d = dist( ipe->m_Pnt, ipb->m_Pnt );

        if ( d > max_dist )
        {
            max_dist = d;
            fprintf( CfdMeshMgr.m_DebugFile, "ISegChain::MergeInteriorIPnts Max Dist = %10.10f \n", max_dist );
        }
#endif

        m_ISegVec[i]->m_IPnt[0] = ipe;
        ipe->AddSegRef( m_ISegVec[i] );

//      delete ipb;
    }

}

void ISegChain::BuildCurves( )
{
    //==== A SCurve ====//
    vector< vec3d > auw_pnts( m_ISegVec.size() + 1 );
    Puw* uw = m_ISegVec.front()->m_IPnt[0]->GetPuw( m_SurfA );
    auw_pnts[0] = vec3d( uw->m_UW[0], uw->m_UW[1], 0.0 );
    for ( int i = 0 ; i < ( int )m_ISegVec.size() ; i++ )
    {
        uw = m_ISegVec[i]->m_IPnt[1]->GetPuw( m_SurfA );
        auw_pnts[ i + 1 ] = vec3d( uw->m_UW[0], uw->m_UW[1], 0.0 );
    }

    m_ACurve.SetSurf( m_SurfA );
    m_ACurve.InterpolateLinear( auw_pnts );
    m_ACurve.SetParmLine( m_ALine );

    //==== B SCurve ====//
    vector< vec3d > buw_pnts( m_ISegVec.size() + 1 );
    uw = m_ISegVec.front()->m_IPnt[0]->GetPuw( m_SurfB );
    buw_pnts[0] = vec3d( uw->m_UW[0], uw->m_UW[1], 0.0 );
    for ( int i = 0 ; i < ( int )m_ISegVec.size() ; i++ )
    {
        uw = m_ISegVec[i]->m_IPnt[1]->GetPuw( m_SurfB );
        buw_pnts[ i + 1 ] = vec3d( uw->m_UW[0], uw->m_UW[1], 0.0 );
    }

    m_BCurve.SetSurf( m_SurfB );
    m_BCurve.InterpolateLinear( buw_pnts );
    m_BCurve.SetParmLine( m_BLine );
}

void ISegChain::TransferTess( )
{
    vector< double > autess = m_ACurve.GetUTessPnts();
    m_BCurve.Tesselate( autess );
}

void ISegChain::ApplyTess( SurfaceIntersectionSingleton *MeshMgr )
{
    //==== Clear Old Tess ====//
    m_TessVec.clear();

    vector< vec3d > tuwa = m_ACurve.GetUWTessPnts();
    vector< vec3d > tuwb = m_BCurve.GetUWTessPnts();
    assert( tuwa.size() == tuwb.size() );

    m_TessVec.reserve( tuwa.size() );

    //==== Add Other IPnts ====//
    for ( int i = 0 ; i < ( int )tuwa.size() ; i++ )
    {
        Puw* puwa = new Puw( m_SurfA, vec2d( tuwa[i][0], tuwa[i][1] ) );
        MeshMgr->AddDelPuw( puwa );
        Puw* puwb = new Puw( m_SurfB, vec2d( tuwb[i][0], tuwb[i][1] ) );
        MeshMgr->AddDelPuw( puwb );

        IPnt* ip  = new IPnt( puwa, puwb );

        m_CreatedIPnts.push_back( ip );
        //m_CreatedPuws.push_back( puwa );
        //m_CreatedPuws.push_back( puwb );

        //vec3d pA = m_SurfA->CompPnt( tuwa[i][0], tuwa[i][1] );
        //vec3d pB = m_SurfB->CompPnt( tuwb[i][0], tuwb[i][1] );

        //double d = dist( pA, pB );
        //  printf( "%d Big D = %f \n",i, d );

        ip->CompPnt();
        m_TessVec.push_back( ip );
    }

//double d = dist( m_TessVec.front()->m_Pnt,  m_TessVec.back()->m_Pnt );
//printf("Tess Chain Size = %d %f\n", m_TessVec.size(), d );
}

void ISegChain::SplitTessSeg( int j, SurfaceIntersectionSingleton *MeshMgr )
{
    vector< double > utess = m_ACurve.GetUTessPnts();

    if ( utess.size() != m_TessVec.size() || j < 0 || 2 * j + 2 >= ( int )m_TessVec.size() )
    {
        return;
    }

    double uq[2];
    uq[0] = 0.5 * ( utess[ 2 * j ] + utess[ 2 * j + 1 ] );
    uq[1] = 0.5 * ( utess[ 2 * j + 1 ] + utess[ 2 * j + 2 ] );

    IPnt* ip[2];
    for ( int k = 0; k < 2; k++ )
    {
        vec3d uwa = m_ACurve.CompPntUW( uq[k] );
        vec3d uwb = m_BCurve.CompPntUW( uq[k] );

        Puw* puwa = new Puw( m_SurfA, vec2d( uwa[0], uwa[1] ) );
        MeshMgr->AddDelPuw( puwa );
        Puw* puwb = new Puw( m_SurfB, vec2d( uwb[0], uwb[1] ) );
        MeshMgr->AddDelPuw( puwb );

        ip[k] = new IPnt( puwa, puwb );
        m_CreatedIPnts.push_back( ip[k] );
        ip[k]->CompPnt();
    }

    m_TessVec.insert( m_TessVec.begin() + 2 * j + 2, ip[1] );
    m_TessVec.insert( m_TessVec.begin() + 2 * j + 1, ip[0] );

    utess.insert( utess.begin() + 2 * j + 2, uq[1] );
    utess.insert( utess.begin() + 2 * j + 1, uq[0] );

    m_ACurve.Tesselate( utess );
    m_BCurve.Tesselate( utess );
}

// The A curve's table stations, which evaluate only the A curve and surface A.
void ISegChain::BuildDistTableGeom()
{
    m_ACurve.BuildDistTableGeom();
}

// Where the B curve sits at those stations, which evaluates only the B curve and surface B.
void ISegChain::BuildDistTableGeomB()
{
    m_ACurve.BuildDistTableGeomB( &m_BCurve );
}

void ISegChain::SpreadDensity( )
{
    m_ACurve.SpreadDensity( &m_BCurve );
}

void ISegChain::SpreadDensityA( )
{
    m_ACurve.SpreadDensityA();
}

void ISegChain::SpreadDensityB( )
{
    m_ACurve.SpreadDensityB( &m_BCurve );
}

void ISegChain::CalcDensity( SimpleGridDensity* grid_den, SplitSourceSet & splitSources )
{
    m_ACurve.CalcDensity( grid_den, &m_BCurve, splitSources );
}

void ISegChain::Tessellate()
{
    m_ACurve.Tesselate();
    m_ACurve.CleanupDistTable();
}

void ISegChain::TessEndPts()
{
    m_ACurve.TessEndPts();
}

/*
void ISegChain::Draw()
{
    //glBegin( GL_LINES );
    //deque< ISeg* >::iterator s;
    //for ( s = m_ISegVec.begin() ; s != m_ISegVec.end(); s++ )
    //{
    //  (*s)->Draw();
    //}
    //glEnd();

    //ISeg* backSeg  = m_ISegVec.back();
    //ISeg* frontSeg = m_ISegVec.front();


    //glBegin( GL_POINTS );
    //  glVertex3dv( backSeg->m_IPnt[1]->m_Pnt.data() );
    //  glVertex3dv( frontSeg->m_IPnt[0]->m_Pnt.data() );
    //glEnd();

    //glColor3ub( 255, 255, 0 );
    //m_ACurve.Draw();
    //glColor3ub( 0, 255, 255 );
    //m_BCurve.Draw();

//  glColor3ub( 255, 0, 255 );
    glLineWidth(1.0);
    glBegin( GL_LINE_STRIP );
    for ( int i = 0 ; i < (int)m_TessVec.size() ; i++ )
    {
        IPnt* ip = m_TessVec[i];
        vec2d uw = ip->GetPuw( m_SurfA )->m_UW;
        vec3d p = m_SurfA->CompPnt( uw[0], uw[1] );
        glVertex3dv( p.data() );
    }
    glEnd();
    glPointSize(4.0);
    glBegin( GL_POINTS );
    for ( int i = 0 ; i < (int)m_TessVec.size() ; i++ )
    {
        IPnt* ip = m_TessVec[i];
        vec2d uw = ip->GetPuw( m_SurfA )->m_UW;
        vec3d p = m_SurfA->CompPnt( uw[0], uw[1] );
        glVertex3dv( p.data() );
    }
    glEnd();

    //ISeg* backSeg  = m_ISegVec.back();
    //ISeg* frontSeg = m_ISegVec.front();

    //glPointSize(4.0);
    //glBegin( GL_POINTS );
    //  vec2d uw = frontSeg->m_AUW[0];
    //  vec3d p = frontSeg->m_SurfA->CompPnt( uw[0], uw[1] );
    //  glVertex3dv(p.data() );
    //  uw = backSeg->m_AUW[1];
    //  p = backSeg->m_SurfA->CompPnt( uw[0], uw[1] );
    //  glVertex3dv(p.data() );

    //glEnd();

    ////glPointSize(5.0);
    ////glColor3ub( 0, 255, 255 );
    ////glBegin( GL_POINTS );
    ////for ( int i = 0 ; i < (int)m_SplitVec.size() ; i++ )
    ////{
    ////    glVertex3dv(m_SplitVec[i].m_Pnt.data() );
    ////}
    ////glEnd();



}
*/
