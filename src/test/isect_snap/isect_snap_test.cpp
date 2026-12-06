//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Unit tests of the names SnapISectEnd gives the ends of tri_tri_intersection_test_3d's segments, and
// of their points: on constructed near coincidences under every ordering of the vertices and of the
// two triangles, across the pairs of triangles of two small meshes that share a vertex or an edge,
// on edges that cross at small angles, and on random near coincidences, which must give the same
// names and points under every ordering.  An end with the same name must get the same point, bit
// for bit, from every pair.

#include "ISectSnap.h"
#include "tri_tri_intersect.h"
#include "predicates.h"

#include "cpptest.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

using std::map;
using std::string;
using std::vector;

static const double SNAP_TOL = 1e-5;

// A snapped end: its name as the labels of its two simplices, and its point.
struct SnapEnd
{
    string m_Name;
    vec3d m_Pnt;
    vec3d m_Float;
    bool m_Named;
    bool m_Renamed;
};

// The simplex at loc, index on the triangle labeled lab, as its labels in order, e.g. "AB".
static string SimplexText( int loc, int index, const char lab[3] )
{
    string s;
    if ( loc == ISECT_VERTEX )
    {
        s += lab[ index ];
    }
    else if ( loc == ISECT_EDGE )
    {
        s += lab[ index ];
        s += lab[ ( index + 1 ) % 3 ];
    }
    else if ( loc == ISECT_INTERIOR )
    {
        s = string( lab, 3 );
    }
    std::sort( s.begin(), s.end() );
    return s;
}

// The name of an end as text: the two simplices' labels, the shorter first, e.g. "AB DEF".
static string NameText( const int loc[2], const int index[2], const char lab[2][3] )
{
    string a = SimplexText( loc[0], index[0], lab[0] );
    string b = SimplexText( loc[1], index[1], lab[1] );
    if ( b.size() < a.size() || ( b.size() == a.size() && b < a ) )
    {
        std::swap( a, b );
    }
    return a + " " + b;
}

static bool SameBits( const vec3d & a, const vec3d & b )
{
    return memcmp( &a, &b, sizeof( vec3d ) ) == 0;
}

// The snapped ends where triangles p[0] and p[1], labeled lab, meet; false when they do not cross.
static bool SnapPair( const vec3d p[2][3], const char lab[2][3], vector< SnapEnd > & ends )
{
    ends.clear();
    double q[2][3][3];
    for ( int t = 0 ; t < 2 ; t++ )
    {
        for ( int k = 0 ; k < 3 ; k++ )
        {
            for ( int d = 0 ; d < 3 ; d++ )
            {
                q[t][k][d] = p[t][k][d];
            }
        }
    }
    int coplanar = 0;
    double seg[2][3];
    tri_tri_end raw[2];
    int iflag = tri_tri_intersection_test_3d( q[0][0], q[0][1], q[0][2], q[1][0], q[1][1], q[1][2],
                                              &coplanar, seg[0], seg[1], raw );
    if ( !iflag || coplanar )
    {
        return false;
    }
    const vec3d * const tri[2] = { p[0], p[1] };
    for ( int e = 0 ; e < 2 ; e++ )
    {
        SnapEnd end;
        int loc[2] = { raw[e].loc[0], raw[e].loc[1] };
        int index[2] = { raw[e].index[0], raw[e].index[1] };
        end.m_Float = vec3d( seg[e][0], seg[e][1], seg[e][2] );
        ISectName name;
        end.m_Named = SnapISectEnd( tri, SNAP_TOL, loc, index, name, end.m_Pnt );
        if ( end.m_Named )
        {
            // The name given is the name of the places given.
            ISectName check;
            vec3d pnt;
            end.m_Named = MakeISectName( p[0], loc[0], index[0], p[1], loc[1], index[1], check ) &&
                          ISectNameEqual( name, check ) && ISectNamePnt( check, pnt ) && SameBits( pnt, end.m_Pnt );
        }
        end.m_Renamed = loc[0] != raw[e].loc[0] || loc[1] != raw[e].loc[1] || index[0] != raw[e].index[0] || index[1] != raw[e].index[1];
        if ( end.m_Named )
        {
            end.m_Name = NameText( loc, index, lab );
        }
        else
        {
            end.m_Name = "U";
            end.m_Pnt = end.m_Float;
        }
        ends.push_back( end );
    }
    return true;
}

static const int g_Perm[6][3] = { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 0, 2, 1 }, { 2, 1, 0 }, { 1, 0, 2 } };

// Records the point of each name; false when a name was seen before with a different point.
static bool SamePntPerName( map< string, vec3d > & seen, const SnapEnd & end )
{
    if ( !end.m_Named )
    {
        return true;
    }
    map< string, vec3d >::iterator it = seen.find( end.m_Name );
    if ( it == seen.end() )
    {
        seen[ end.m_Name ] = end.m_Pnt;
        return true;
    }
    return SameBits( it->second, end.m_Pnt );
}

struct SnapCase
{
    const char * m_Name;
    double m_P[6][3];       // A B C, then D E F
    const char * m_End0;    // Expected names, in either order
    const char * m_End1;
};

// The names of both ends under every ordering of each triangle's vertices and of the triangles.
// Returns the number of orderings whose names differ from the expected ones or whose points differ
// from another ordering's for the same name.
static int CheckAllOrders( const SnapCase & c )
{
    int nbad = 0;
    map< string, vec3d > seen;
    for ( int swap = 0 ; swap < 2 ; swap++ )
    {
        for ( int i = 0 ; i < 6 ; i++ )
        {
            for ( int j = 0 ; j < 6 ; j++ )
            {
                vec3d p[2][3];
                char lab[2][3];
                for ( int k = 0 ; k < 3 ; k++ )
                {
                    const double * a = c.m_P[ g_Perm[i][k] ];
                    const double * b = c.m_P[ 3 + g_Perm[j][k] ];
                    p[ swap ][k] = vec3d( a[0], a[1], a[2] );
                    p[ 1 - swap ][k] = vec3d( b[0], b[1], b[2] );
                    lab[ swap ][k] = ( char )( 'A' + g_Perm[i][k] );
                    lab[ 1 - swap ][k] = ( char )( 'D' + g_Perm[j][k] );
                }
                vector< SnapEnd > ends;
                bool ok = SnapPair( p, lab, ends );
                if ( ok )
                {
                    ok = ( ends[0].m_Name == c.m_End0 && ends[1].m_Name == c.m_End1 ) ||
                         ( ends[0].m_Name == c.m_End1 && ends[1].m_Name == c.m_End0 );
                    for ( int e = 0 ; e < 2 ; e++ )
                    {
                        ok = SamePntPerName( seen, ends[e] ) && ok;
                    }
                }
                if ( !ok )
                {
                    string n0 = "-";
                    string n1 = "-";
                    if ( ends.size() == 2 )
                    {
                        n0 = ends[0].m_Name;
                        n1 = ends[1].m_Name;
                    }
                    printf( "%s: order %d %d swap %d: [%s] [%s]\n", c.m_Name, i, j, swap, n0.c_str(), n1.c_str() );
                    nbad++;
                }
            }
        }
    }
    return nbad;
}

class ISectSnapTestSuite : public Test::Suite
{
public:
    ISectSnapTestSuite()
    {
        TEST_ADD( ISectSnapTestSuite::PointTest )
        TEST_ADD( ISectSnapTestSuite::SmallAngleTest )
        TEST_ADD( ISectSnapTestSuite::ConstructedTest )
        TEST_ADD( ISectSnapTestSuite::SharedSimplexTest )
        TEST_ADD( ISectSnapTestSuite::RandomTest )
        TEST_ADD( ISectSnapTestSuite::RandomOrderTest )
    }

protected:
    void PointTest();
    void SmallAngleTest();
    void ConstructedTest();
    void SharedSimplexTest();
    void RandomTest();
    void RandomOrderTest();
};

// The points of names: on the edge for an edge and a triangle, midway between two edges, the vertex
// otherwise; the same whichever order the simplices and their vertices come in.
void ISectSnapTestSuite::PointTest()
{
    vec3d tri[3] = { vec3d( 0, 0, 0 ), vec3d( 4, 0, 0 ), vec3d( 0, 4, 0 ) };
    vec3d other[3] = { vec3d( 1, 1, -1 ), vec3d( 1, 1, 3 ), vec3d( 3, -1, 1 ) };

    ISectName n0;
    ISectName n1;
    vec3d p0;
    vec3d p1;

    // Edge DE of other, crossing tri's plane at z = 0, a quarter of the way along it.
    TEST_ASSERT( MakeISectName( tri, ISECT_INTERIOR, -1, other, ISECT_EDGE, 0, n0 ) );
    TEST_ASSERT( ISectNamePnt( n0, p0 ) );
    TEST_ASSERT( dist( p0, vec3d( 1, 1, 0 ) ) < 1e-15 );
    vec3d rtri[3] = { tri[2], tri[0], tri[1] };
    vec3d rother[3] = { other[1], other[0], other[2] };
    TEST_ASSERT( MakeISectName( rother, ISECT_EDGE, 0, rtri, ISECT_INTERIOR, -1, n1 ) );
    TEST_ASSERT( ISectNameEqual( n0, n1 ) );
    TEST_ASSERT( ISectNamePnt( n1, p1 ) );
    TEST_ASSERT( SameBits( p0, p1 ) );

    // An edge whose line crosses the plane beyond its end is kept on the edge.
    vec3d high[3] = { vec3d( 1, 1, 1 ), vec3d( 1, 1, 3 ), vec3d( 3, -1, 1 ) };
    TEST_ASSERT( MakeISectName( tri, ISECT_INTERIOR, -1, high, ISECT_EDGE, 0, n0 ) );
    TEST_ASSERT( ISectNamePnt( n0, p0 ) );
    TEST_ASSERT( SameBits( p0, high[0] ) );

    // Two crossing edges, 2e-7 apart: midway.
    vec3d skew[3] = { vec3d( 2, -1, 2e-7 ), vec3d( 2, 1, 2e-7 ), vec3d( 5, 5, 5 ) };
    TEST_ASSERT( MakeISectName( tri, ISECT_EDGE, 0, skew, ISECT_EDGE, 0, n0 ) );
    TEST_ASSERT( ISectNamePnt( n0, p0 ) );
    TEST_ASSERT( dist( p0, vec3d( 2, 0, 1e-7 ) ) < 1e-15 );

    // A vertex and anything: the vertex.
    TEST_ASSERT( MakeISectName( tri, ISECT_EDGE, 1, other, ISECT_VERTEX, 2, n0 ) );
    TEST_ASSERT( ISectNamePnt( n0, p0 ) );
    TEST_ASSERT( SameBits( p0, other[2] ) );

    // Two triangles have no point.
    TEST_ASSERT( MakeISectName( tri, ISECT_INTERIOR, -1, other, ISECT_INTERIOR, -1, n0 ) );
    TEST_ASSERT( !ISectNamePnt( n0, p0 ) );

    // A vertex with a negative zero names the same as one with a positive zero, at the same bits.
    vec3d negz[3] = { vec3d( 0, -0.0, 0 ), vec3d( 4, 0, 1 ), vec3d( 4, 4, 0 ) };
    vec3d posz[3] = { vec3d( 0, 0.0, 0 ), vec3d( -1, -1, 0 ), vec3d( 0, -1, -1 ) };
    TEST_ASSERT( MakeISectName( negz, ISECT_VERTEX, 0, posz, ISECT_VERTEX, 0, n0 ) );
    TEST_ASSERT( MakeISectName( posz, ISECT_VERTEX, 0, negz, ISECT_VERTEX, 0, n1 ) );
    TEST_ASSERT( ISectNameEqual( n0, n1 ) );
    TEST_ASSERT( ISectNamePnt( n0, p0 ) );
    TEST_ASSERT( ISectNamePnt( n1, p1 ) );
    TEST_ASSERT( SameBits( p0, p1 ) );
}

// Edges that cross at small angles: the point of their name is where they cross, both ways round.
void ISectSnapTestSuite::SmallAngleTest()
{
    const double angles[5] = { 1e-2, 1e-4, 1e-6, 1e-8, 1e-10 };
    double worst = 0.0;
    for ( int i = 0 ; i < 5 ; i++ )
    {
        double h = angles[i];
        // Edge AB along x; edge DE through ( 0.3, 0, 0 ) at angle h to it, in the plane z = 0.
        vec3d tri[3] = { vec3d( 0, 0, 0 ), vec3d( 1, 0, 0 ), vec3d( 0.5, 0, 1 ) };
        vec3d other[3] = { vec3d( 0.3 - 0.5, -0.5 * h, 0 ), vec3d( 0.3 + 0.7, 0.7 * h, 0 ), vec3d( 0.7, 0.3, 0.5 ) };
        ISectName n0;
        ISectName n1;
        vec3d p0;
        vec3d p1;
        TEST_ASSERT( MakeISectName( tri, ISECT_EDGE, 0, other, ISECT_EDGE, 0, n0 ) );
        TEST_ASSERT( MakeISectName( other, ISECT_EDGE, 0, tri, ISECT_EDGE, 0, n1 ) );
        TEST_ASSERT( ISectNamePnt( n0, p0 ) );
        TEST_ASSERT( ISectNamePnt( n1, p1 ) );
        TEST_ASSERT( SameBits( p0, p1 ) );
        worst = std::max( worst, dist( p0, vec3d( 0.3, 0, 0 ) ) );
    }
    printf( "ISectSnap small angles: farthest edge-edge point from the crossing %g\n", worst );
    TEST_ASSERT( worst < 1e-12 );
}

void ISectSnapTestSuite::ConstructedTest()
{
    const double d = 1e-7;
    static const SnapCase cases[] =
    {
        // Across two edges of ABC, inside DEF: nothing near.
        { "generic", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 1, -1, -1 }, { 1, -1, 1 }, { 1, 6, 0.5 } },
          "AB DEF", "BC DEF" },
        // Across edge AB d from vertex A.
        { "near-vertex", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { -1 + d, -1, -1 }, { -1 + d, -1, 1 }, { 5 + d, 5, 0.5 } },
          "A DEF", "BC DEF" },
        // Edge DE inside ABC, d from edge AB.
        { "near-edge-edge", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 2, -1 + d, -1 }, { 2, 1 + d, 1 }, { 2, 5 + d, -1 } },
          "AB DE", "BC DEF" },
        // Vertex D inside ABC, d from edge AB.
        { "near-vertex-edge", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 2, d, 0 }, { 1, 1, 1 }, { 1, 1, -1 } },
          "D AB", "EF ABC" },
        // Vertex D inside ABC, d from vertex A.
        { "near-vertex-vertex", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { d, d, 0 }, { 1, 1, 1 }, { 1, 1, -1 } },
          "A D", "EF ABC" },
        // Vertex D inside ABC, 1e-3 from edge AB: left inside.
        { "far-vertex", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 2, 1e-3, 0 }, { 1, 1, 1 }, { 1, 1, -1 } },
          "D ABC", "EF ABC" },
        // Edge DE inside ABC, 0.9 tol from edge AB: snapped.
        { "edge-edge-in", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 2, -1 + 0.9e-5, -1 }, { 2, 1 + 0.9e-5, 1 }, { 2, 5, -1 } },
          "AB DE", "BC DEF" },
        // Edge DE inside ABC, 1.1 tol from edge AB: left inside.
        { "edge-edge-out", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 2, -1 + 1.1e-5, -1 }, { 2, 1 + 1.1e-5, 1 }, { 2, 5, -1 } },
          "DE ABC", "BC DEF" },
        // Edge DE crosses edge AB exactly.
        { "edge-edge", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 2, -1, -1 }, { 2, 1, 1 }, { 2, 5, -1 } },
          "AB DE", "BC DEF" },
        // Vertex D on vertex A exactly.
        { "vertex-vertex", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 0, 0, 0 }, { 1, 1, 1 }, { 1, 1, -1 } },
          "A D", "EF ABC" },
    };

    for ( int i = 0 ; i < ( int )( sizeof( cases ) / sizeof( cases[0] ) ) ; i++ )
    {
        int nbad = CheckAllOrders( cases[i] );
        printf( "ISectSnap %-20s %d of 72 orderings wrong\n", cases[i].m_Name, nbad );
        TEST_ASSERT( nbad == 0 );
    }
}

// Two meshes of two triangles each: ABC and BAD share edge AB, EFG and FEH share edge EF.  Every
// pair of a triangle of one and of the other, under every ordering of all four triangles' vertices,
// both ways round.  Returns the number of ends whose point differs from another end of the same
// name, and gives the names seen.
static int CheckSharedEdges( const vec3d v[8], map< string, int > & names )
{
    static const int tris[4][3] = { { 0, 1, 2 }, { 1, 0, 3 }, { 4, 5, 6 }, { 5, 4, 7 } };
    map< string, vec3d > seen;
    int nbad = 0;
    for ( int o = 0 ; o < 6 * 6 * 6 * 6 ; o++ )
    {
        int perm[4] = { o % 6, ( o / 6 ) % 6, ( o / 36 ) % 6, ( o / 216 ) % 6 };
        for ( int a = 0 ; a < 2 ; a++ )
        {
            for ( int b = 2 ; b < 4 ; b++ )
            {
                for ( int swap = 0 ; swap < 2 ; swap++ )
                {
                    vec3d p[2][3];
                    char lab[2][3];
                    int which[2] = { a, b };
                    for ( int t = 0 ; t < 2 ; t++ )
                    {
                        int w = which[t];
                        int s = t;
                        if ( swap )
                        {
                            s = 1 - t;
                        }
                        for ( int k = 0 ; k < 3 ; k++ )
                        {
                            int vi = tris[w][ g_Perm[ perm[w] ][k] ];
                            p[s][k] = v[ vi ];
                            lab[s][k] = ( char )( 'A' + vi );
                        }
                    }
                    vector< SnapEnd > ends;
                    if ( !SnapPair( p, lab, ends ) )
                    {
                        continue;
                    }
                    for ( int e = 0 ; e < 2 ; e++ )
                    {
                        names[ ends[e].m_Name ]++;
                        if ( !SamePntPerName( seen, ends[e] ) )
                        {
                            nbad++;
                        }
                    }
                }
            }
        }
    }
    return nbad;
}

// Edges AB and EF cross, or nearly: every pair of triangles names the point where they cross AB EF
// when they are within tol, the same point from every pair; else each pair names the point where its
// edge crosses the other's triangle, the same from both triangles on that edge.
void ISectSnapTestSuite::SharedSimplexTest()
{
    const double gaps[4] = { 0.0, 1e-7, 3e-6, 1e-3 };
    for ( int g = 0 ; g < 4 ; g++ )
    {
        double d = gaps[g];
        vec3d v[8] = { vec3d( 0, 0, 0 ), vec3d( 4, 0, 0 ), vec3d( 2, 3, 0.2 ), vec3d( 2, -3, -0.2 ),
                       vec3d( 2.001, d, -2 ), vec3d( 1.999, d, 2 ), vec3d( 2, 3, 0.1 ), vec3d( 2, -3, -0.1 ) };
        map< string, int > names;
        int nbad = CheckSharedEdges( v, names );
        string all;
        for ( map< string, int >::iterator it = names.begin() ; it != names.end() ; ++it )
        {
            char buf[64];
            snprintf( buf, sizeof( buf ), " [%s] %d", it->first.c_str(), it->second );
            all += buf;
        }
        printf( "ISectSnap shared edges gap %g: %d ends off their name's point;%s\n", d, nbad, all.c_str() );
        TEST_ASSERT( nbad == 0 );
        TEST_ASSERT( names.count( "U" ) == 0 );
        if ( d < SNAP_TOL )
        {
            // Near AB and EF, the only name is AB EF.
            TEST_ASSERT( names.count( "AB EF" ) == 1 );
            TEST_ASSERT( names.count( "AB EFG" ) == 0 && names.count( "AB EFH" ) == 0 );
            TEST_ASSERT( names.count( "EF ABC" ) == 0 && names.count( "EF ABD" ) == 0 );
        }
        else
        {
            TEST_ASSERT( names.count( "AB EF" ) == 0 );
        }
    }
}

// Two meshes of two triangles each sharing an edge, placed at random with their shared edges or
// vertices near one another at random gaps: the same name always has the same point, a snapped point
// stays near the computed end, and the point of an end left as it was is the computed end.
void ISectSnapTestSuite::RandomTest()
{
    std::mt19937 gen( 4321 );
    std::uniform_real_distribution< double > u( -1.0, 1.0 );
    std::uniform_real_distribution< double > ex( -9.0, -3.0 );
    static const int tris[4][3] = { { 0, 1, 2 }, { 1, 0, 3 }, { 4, 5, 6 }, { 5, 4, 7 } };
    int nend = 0;
    int nnamed = 0;
    int nsnapped = 0;
    int nbad = 0;
    int nfar = 0;
    double kept = 0.0;
    for ( int trial = 0 ; trial < 20000 ; trial++ )
    {
        vec3d v[8];
        for ( int i = 0 ; i < 8 ; i++ )
        {
            v[i] = vec3d( u( gen ), u( gen ), u( gen ) );
        }
        // Bring E near a point of AB, or near A, by a random small gap.
        double gap = pow( 10.0, ex( gen ) );
        vec3d dir( u( gen ), u( gen ), u( gen ) );
        dir.normalize();
        double s = 0.5 * ( u( gen ) + 1.0 );
        if ( trial % 3 == 0 )
        {
            s = 0.0;
        }
        vec3d target = v[0] + ( v[1] - v[0] ) * s + dir * gap;
        vec3d shift = target - v[4];
        for ( int i = 4 ; i < 8 ; i++ )
        {
            v[i] = v[i] + shift;
        }

        map< string, vec3d > seen;
        for ( int a = 0 ; a < 2 ; a++ )
        {
            for ( int b = 2 ; b < 4 ; b++ )
            {
                vec3d p[2][3];
                char lab[2][3];
                for ( int k = 0 ; k < 3 ; k++ )
                {
                    p[0][k] = v[ tris[a][k] ];
                    p[1][k] = v[ tris[b][k] ];
                    lab[0][k] = ( char )( 'A' + tris[a][k] );
                    lab[1][k] = ( char )( 'A' + tris[b][k] );
                }
                vector< SnapEnd > ends;
                if ( !SnapPair( p, lab, ends ) )
                {
                    continue;
                }
                for ( int e = 0 ; e < 2 ; e++ )
                {
                    nend++;
                    if ( ends[e].m_Named )
                    {
                        nnamed++;
                        if ( dist( ends[e].m_Pnt, ends[e].m_Float ) > 1e-12 )
                        {
                            nsnapped++;
                        }
                        if ( dist( ends[e].m_Pnt, ends[e].m_Float ) > 4.0 * SNAP_TOL )
                        {
                            nfar++;
                        }
                        if ( !ends[e].m_Renamed )
                        {
                            kept = std::max( kept, dist( ends[e].m_Pnt, ends[e].m_Float ) );
                        }
                    }
                    if ( !SamePntPerName( seen, ends[e] ) )
                    {
                        nbad++;
                    }
                }
            }
        }
    }
    printf( "ISectSnap random: %d ends, %d named, %d moved, %d moved over 4 tol, %d off their name's point, "
            "%g farthest move of an end not renamed\n", nend, nnamed, nsnapped, nfar, nbad, kept );
    TEST_ASSERT( nend > 1000 );
    TEST_ASSERT( nnamed > 0.99 * nend );
    TEST_ASSERT( nsnapped > 100 );
    TEST_ASSERT( nfar == 0 );
    TEST_ASSERT( nbad == 0 );
    TEST_ASSERT( kept < 1e-9 );
}

// Triangles with a vertex of one near a vertex or an edge of the other, or with a short edge, at
// random gaps around the tolerance: every ordering of the vertices and of the triangles must give
// the same names and the same points, bit for bit.
void ISectSnapTestSuite::RandomOrderTest()
{
    std::mt19937 gen( 777 );
    std::uniform_real_distribution< double > u( -1.0, 1.0 );
    std::uniform_real_distribution< double > ex( -6.5, -4.3 );
    int ncase = 0;
    int nbad = 0;
    int nrenamed = 0;
    for ( int trial = 0 ; trial < 4000 ; trial++ )
    {
        double P[6][3];
        for ( int i = 0 ; i < 6 ; i++ )
        {
            for ( int d = 0 ; d < 3 ; d++ )
            {
                P[i][d] = u( gen );
            }
        }
        // D near A, or near a point of AB; sometimes C near A or E near D as well.
        int kind = trial % 4;
        double g = pow( 10.0, ex( gen ) );
        double off[3] = { u( gen ), u( gen ), u( gen ) };
        double s = 0.5 * ( u( gen ) + 1.0 );
        if ( kind == 0 )
        {
            s = 0.0;
        }
        for ( int d = 0 ; d < 3 ; d++ )
        {
            P[3][d] = P[0][d] + ( P[1][d] - P[0][d] ) * s + off[d] * g;
        }
        if ( kind == 2 )
        {
            double g2 = pow( 10.0, ex( gen ) );
            for ( int d = 0 ; d < 3 ; d++ )
            {
                P[2][d] = P[0][d] + u( gen ) * g2;
            }
        }
        if ( kind == 3 )
        {
            double g2 = pow( 10.0, ex( gen ) );
            for ( int d = 0 ; d < 3 ; d++ )
            {
                P[4][d] = P[3][d] + u( gen ) * g2;
            }
        }

        string ref;
        vec3d refpnt[2];
        bool have = false;
        bool bad = false;
        for ( int swap = 0 ; swap < 2 && !bad ; swap++ )
        {
            for ( int i = 0 ; i < 6 && !bad ; i++ )
            {
                for ( int j = 0 ; j < 6 && !bad ; j++ )
                {
                    vec3d p[2][3];
                    char lab[2][3];
                    for ( int k = 0 ; k < 3 ; k++ )
                    {
                        const double * a = P[ g_Perm[i][k] ];
                        const double * b = P[ 3 + g_Perm[j][k] ];
                        p[ swap ][k] = vec3d( a[0], a[1], a[2] );
                        p[ 1 - swap ][k] = vec3d( b[0], b[1], b[2] );
                        lab[ swap ][k] = ( char )( 'A' + g_Perm[i][k] );
                        lab[ 1 - swap ][k] = ( char )( 'D' + g_Perm[j][k] );
                    }
                    vector< SnapEnd > ends;
                    if ( !SnapPair( p, lab, ends ) )
                    {
                        continue;
                    }
                    if ( ends[1].m_Name < ends[0].m_Name )
                    {
                        std::swap( ends[0], ends[1] );
                    }
                    string all = ends[0].m_Name + " | " + ends[1].m_Name;
                    if ( !have )
                    {
                        have = true;
                        ref = all;
                        refpnt[0] = ends[0].m_Pnt;
                        refpnt[1] = ends[1].m_Pnt;
                        ncase++;
                        nrenamed += ends[0].m_Renamed + ends[1].m_Renamed;
                    }
                    else if ( all != ref || ( ends[0].m_Named && !SameBits( ends[0].m_Pnt, refpnt[0] ) ) ||
                              ( ends[1].m_Named && !SameBits( ends[1].m_Pnt, refpnt[1] ) ) )
                    {
                        if ( nbad < 5 )
                        {
                            printf( "ISectSnap order trial %d: [%s] vs [%s]\n", trial, all.c_str(), ref.c_str() );
                        }
                        bad = true;
                    }
                }
            }
        }
        if ( bad )
        {
            nbad++;
        }
    }
    printf( "ISectSnap order: %d crossing cases, %d renamed ends, %d cases depend on order\n", ncase, nrenamed, nbad );
    TEST_ASSERT( ncase > 1000 );
    TEST_ASSERT( nrenamed > 100 );
    TEST_ASSERT( nbad == 0 );
}

int main()
{
    exactinit();
    Test::Suite ts;
    ts.add( std::unique_ptr< Test::Suite >( new ISectSnapTestSuite ) );
    Test::TextOutput output( Test::TextOutput::Verbose );
    if ( ts.run( output, true ) )
    {
        return EXIT_SUCCESS;
    }
    return EXIT_FAILURE;
}
