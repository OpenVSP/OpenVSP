//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "ISectSnap.h"

#include <algorithm>

bool ISectPntLess( const vec3d & a, const vec3d & b )
{
    if ( a.x() != b.x() )
    {
        return a.x() < b.x();
    }
    if ( a.y() != b.y() )
    {
        return a.y() < b.y();
    }
    return a.z() < b.z();
}

static bool PntEqual( const vec3d & a, const vec3d & b )
{
    return a.x() == b.x() && a.y() == b.y() && a.z() == b.z();
}

// The point with a coordinate of negative zero made positive zero, so points that compare equal have
// the same bits.
static vec3d PositiveZero( const vec3d & p )
{
    return vec3d( p.x() + 0.0, p.y() + 0.0, p.z() + 0.0 );
}

// The points of a simplex in lexicographic order, by insertion: there are at most three.
static void SortSimplex( ISectSimplex & s )
{
    for ( int i = 1 ; i < s.m_N ; i++ )
    {
        for ( int j = i ; j > 0 && ISectPntLess( s.m_P[j], s.m_P[ j - 1 ] ) ; j-- )
        {
            std::swap( s.m_P[j], s.m_P[ j - 1 ] );
        }
    }
}

bool ISectSimplexOf( const vec3d tri[3], int loc, int index, ISectSimplex & s )
{
    if ( loc == ISECT_VERTEX )
    {
        s.m_N = 1;
        s.m_P[0] = PositiveZero( tri[ index ] );
    }
    else if ( loc == ISECT_EDGE )
    {
        s.m_N = 2;
        s.m_P[0] = PositiveZero( tri[ index ] );
        s.m_P[1] = PositiveZero( tri[ ( index + 1 ) % 3 ] );
    }
    else if ( loc == ISECT_INTERIOR )
    {
        s.m_N = 3;
        s.m_P[0] = PositiveZero( tri[0] );
        s.m_P[1] = PositiveZero( tri[1] );
        s.m_P[2] = PositiveZero( tri[2] );
    }
    else
    {
        return false;
    }
    SortSimplex( s );
    return true;
}

static bool SimplexLess( const ISectSimplex & a, const ISectSimplex & b )
{
    if ( a.m_N != b.m_N )
    {
        return a.m_N < b.m_N;
    }
    for ( int i = 0 ; i < a.m_N ; i++ )
    {
        if ( !PntEqual( a.m_P[i], b.m_P[i] ) )
        {
            return ISectPntLess( a.m_P[i], b.m_P[i] );
        }
    }
    return false;
}

static bool SimplexEqual( const ISectSimplex & a, const ISectSimplex & b )
{
    if ( a.m_N != b.m_N )
    {
        return false;
    }
    for ( int i = 0 ; i < a.m_N ; i++ )
    {
        if ( !PntEqual( a.m_P[i], b.m_P[i] ) )
        {
            return false;
        }
    }
    return true;
}

// The name of simplices a and b, in canonical order.
static void NameOf( const ISectSimplex & a, const ISectSimplex & b, ISectName & name )
{
    if ( SimplexLess( b, a ) )
    {
        name.m_S[0] = b;
        name.m_S[1] = a;
    }
    else
    {
        name.m_S[0] = a;
        name.m_S[1] = b;
    }
}

bool MakeISectName( const vec3d tri0[3], int loc0, int index0, const vec3d tri1[3], int loc1, int index1, ISectName & name )
{
    ISectSimplex a;
    ISectSimplex b;
    if ( !ISectSimplexOf( tri0, loc0, index0, a ) || !ISectSimplexOf( tri1, loc1, index1, b ) )
    {
        return false;
    }
    NameOf( a, b, name );
    return true;
}

bool ISectNameLess( const ISectName & a, const ISectName & b )
{
    if ( !SimplexEqual( a.m_S[0], b.m_S[0] ) )
    {
        return SimplexLess( a.m_S[0], b.m_S[0] );
    }
    return SimplexLess( a.m_S[1], b.m_S[1] );
}

bool ISectSimplexLess( const ISectSimplex & a, const ISectSimplex & b )
{
    return SimplexLess( a, b );
}

bool ISectNameEqual( const ISectName & a, const ISectName & b )
{
    return SimplexEqual( a.m_S[0], b.m_S[0] ) && SimplexEqual( a.m_S[1], b.m_S[1] );
}

static double Clamp01( double t )
{
    return std::max( 0.0, std::min( 1.0, t ) );
}

// Where a segment whose ends lie d0 and d1 from a plane, signed, crosses it: the fraction of the way
// from its first end, kept on the segment.
static double CrossParam( double d0, double d1 )
{
    if ( d0 == d1 )
    {
        return 0.0;
    }
    return Clamp01( d0 / ( d0 - d1 ) );
}

// Midway between the points where segments a0-a1 and b0-b1 pass closest to each other's line, each
// kept on its segment.  Each is where its segment crosses the plane through the other along their
// common normal, found from the signed areas its ends make with the other segment seen along that
// normal, which stay well conditioned when the segments meet at a small angle.  False when the
// segments are parallel or either is a point.
static bool SegSegMid( const vec3d & a0, const vec3d & a1, const vec3d & b0, const vec3d & b1, vec3d & pnt )
{
    vec3d u = a1 - a0;
    vec3d v = b1 - b0;
    vec3d n = cross( u, v );
    if ( !( dot( n, n ) > 0.0 ) )
    {
        return false;
    }

    double s = CrossParam( dot( cross( v, a0 - b0 ), n ), dot( cross( v, a1 - b0 ), n ) );
    double t = CrossParam( dot( cross( u, b0 - a0 ), n ), dot( cross( u, b1 - a0 ), n ) );
    pnt = ( ( a0 + u * s ) + ( b0 + v * t ) ) * 0.5;
    return true;
}

// Where the line of segment a0-a1 crosses the plane of b0 b1 b2, kept on the segment.  False when
// the segment is parallel to the plane.
static bool SegPlaneCross( const vec3d & a0, const vec3d & a1, const vec3d & b0, const vec3d & b1, const vec3d & b2, vec3d & pnt )
{
    vec3d n = cross( b1 - b0, b2 - b0 );
    double da = dot( a0 - b0, n );
    double db = dot( a1 - b0, n );
    if ( da == db )
    {
        return false;
    }
    double t = Clamp01( da / ( da - db ) );
    pnt = a0 + ( a1 - a0 ) * t;
    return true;
}

bool ISectNamePnt( const ISectName & name, vec3d & pnt )
{
    const ISectSimplex & a = name.m_S[0];
    const ISectSimplex & b = name.m_S[1];
    bool ok = false;
    if ( a.m_N == 1 )
    {
        pnt = a.m_P[0];
        ok = true;
    }
    else if ( a.m_N == 2 && b.m_N == 2 )
    {
        ok = SegSegMid( a.m_P[0], a.m_P[1], b.m_P[0], b.m_P[1], pnt );
    }
    else if ( a.m_N == 2 && b.m_N == 3 )
    {
        ok = SegPlaneCross( a.m_P[0], a.m_P[1], b.m_P[0], b.m_P[1], b.m_P[2], pnt );
    }
    return ok && pnt.isfinite();
}

// The squared distance from p to segment a-b.
static double SegDistSquared( const vec3d & p, const vec3d & a, const vec3d & b )
{
    vec3d d = b - a;
    double len2 = dot( d, d );
    double t = 0.0;
    if ( len2 > 0.0 )
    {
        t = Clamp01( dot( p - a, d ) / len2 );
    }
    return dist_squared( p, a + d * t );
}

// The place on tri of simplex s, one of tri's own.  False when s is not one of them.
static bool PlaceOf( const vec3d tri[3], const ISectSimplex & s, int & loc, int & index )
{
    if ( s.m_N == 3 )
    {
        loc = ISECT_INTERIOR;
        index = -1;
        return true;
    }
    for ( int k = 0 ; k < 3 ; k++ )
    {
        if ( s.m_N == 1 && PntEqual( tri[k], s.m_P[0] ) )
        {
            loc = ISECT_VERTEX;
            index = k;
            return true;
        }
        if ( s.m_N == 2 )
        {
            const vec3d & a = tri[k];
            const vec3d & b = tri[ ( k + 1 ) % 3 ];
            if ( ( PntEqual( a, s.m_P[0] ) && PntEqual( b, s.m_P[1] ) ) || ( PntEqual( a, s.m_P[1] ) && PntEqual( b, s.m_P[0] ) ) )
            {
                loc = ISECT_EDGE;
                index = k;
                return true;
            }
        }
    }
    return false;
}

// One step of SnapISectEnd: the lower dimensional simplex for side, of two, within tol of the name's
// point pnt.  False when there is none.
static bool SnapStep( const ISectSimplex s[2], const vec3d & pnt, double tol, int & side, ISectSimplex & lower )
{
    double tol2 = tol * tol;
    int first = 0;
    if ( SimplexLess( s[1], s[0] ) )
    {
        first = 1;
    }
    int order[2] = { first, 1 - first };

    // A vertex of either simplex.
    double best = tol2;
    side = -1;
    for ( int o = 0 ; o < 2 ; o++ )
    {
        int t = order[o];
        if ( s[t].m_N < 2 )
        {
            continue;
        }
        for ( int i = 0 ; i < s[t].m_N ; i++ )
        {
            double d2 = dist_squared( pnt, s[t].m_P[i] );
            if ( d2 < best )
            {
                best = d2;
                side = t;
                lower.m_N = 1;
                lower.m_P[0] = s[t].m_P[i];
            }
        }
    }
    if ( side >= 0 )
    {
        return true;
    }

    // An edge of a triangle, when its own point stays within tol.
    const int edge[3][2] = { { 0, 1 }, { 0, 2 }, { 1, 2 } };
    for ( int o = 0 ; o < 2 ; o++ )
    {
        int t = order[o];
        if ( s[t].m_N != 3 )
        {
            continue;
        }
        for ( int k = 0 ; k < 3 ; k++ )
        {
            ISectSimplex e;
            e.m_N = 2;
            e.m_P[0] = s[t].m_P[ edge[k][0] ];
            e.m_P[1] = s[t].m_P[ edge[k][1] ];
            double d2 = SegDistSquared( pnt, e.m_P[0], e.m_P[1] );
            if ( d2 < best )
            {
                ISectName moved;
                NameOf( e, s[ 1 - t ], moved );
                vec3d p;
                if ( ISectNamePnt( moved, p ) && dist_squared( p, pnt ) < tol2 )
                {
                    best = d2;
                    side = t;
                    lower = e;
                }
            }
        }
    }
    return side >= 0;
}

bool SnapISectEnd( const vec3d * const tri[2], double tol, int loc[2], int index[2], ISectName & name, vec3d & pnt )
{
    ISectSimplex s[2];
    for ( int t = 0 ; t < 2 ; t++ )
    {
        if ( !ISectSimplexOf( tri[t], loc[t], index[t], s[t] ) )
        {
            return false;
        }
    }

    NameOf( s[0], s[1], name );
    if ( !ISectNamePnt( name, pnt ) )
    {
        return false;
    }

    // Each step lowers the points of one simplex, so there are at most four.
    int side;
    ISectSimplex lower;
    bool moved = false;
    while ( SnapStep( s, pnt, tol, side, lower ) )
    {
        moved = true;
        s[ side ] = lower;
        NameOf( s[0], s[1], name );
        if ( !ISectNamePnt( name, pnt ) )
        {
            return false;
        }
    }

    if ( !moved )
    {
        return true;
    }

    int newloc[2];
    int newindex[2];
    for ( int t = 0 ; t < 2 ; t++ )
    {
        if ( !PlaceOf( tri[t], s[t], newloc[t], newindex[t] ) )
        {
            return false;
        }
    }
    for ( int t = 0 ; t < 2 ; t++ )
    {
        loc[t] = newloc[t];
        index[t] = newindex[t];
    }
    return true;
}

vec3d ISectEndPntOn( const vec3d tri[3], int loc, int index, const vec3d & pnt )
{
    if ( loc == ISECT_VERTEX )
    {
        return tri[ index ];
    }
    return pnt;
}
