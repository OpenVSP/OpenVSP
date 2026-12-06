//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Unit tests of where tri_tri_intersection_test_3d says each end of the segment of intersection
// lies, on constructed vertex, edge and plane coincidences, under every ordering of the vertices
// and of the two triangles; on pairs of lattice points, which meet in every kind of coincidence,
// under every ordering; and on random pairs.

#include "tri_tri_intersect.h"
#include "predicates.h"

#include "cpptest.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

using std::string;
using std::vector;

// One end as text: per triangle its location and the labels of the vertex or edge, e.g. "E:AB I".
static string EndText( const tri_tri_end & end, const char labels[2][3] )
{
    string s;
    for ( int t = 0 ; t < 2 ; t++ )
    {
        if ( t == 1 )
        {
            s += " ";
        }
        int k = end.index[t];
        if ( end.loc[t] == TRI_TRI_INTERIOR )
        {
            s += "I";
        }
        else if ( end.loc[t] == TRI_TRI_EDGE )
        {
            char a = labels[t][k];
            char b = labels[t][ ( k + 1 ) % 3 ];
            if ( b < a )
            {
                std::swap( a, b );
            }
            s += "E:";
            s += a;
            s += b;
        }
        else if ( end.loc[t] == TRI_TRI_VERTEX )
        {
            s += "V:";
            s += labels[t][k];
        }
        else
        {
            s += "U";
        }
    }
    return s;
}

struct EndsCase
{
    const char * m_Name;
    double m_P[6][3];       // A B C, then D E F
    int m_Coplanar;
    const char * m_End0;    // Expected ends, labels of A..F, in either order
    const char * m_End1;
};

// The two ends of every ordering of each triangle's vertices and of the triangles, as text.
// Returns the number of orderings whose ends differ from the expected ones.
static int CheckAllOrders( const EndsCase & c )
{
    static const int perm[6][3] = { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 0, 2, 1 }, { 2, 1, 0 }, { 1, 0, 2 } };
    int nbad = 0;
    for ( int swap = 0 ; swap < 2 ; swap++ )
    {
        for ( int i = 0 ; i < 6 ; i++ )
        {
            for ( int j = 0 ; j < 6 ; j++ )
            {
                double p[2][3][3];
                char labels[2][3];
                for ( int k = 0 ; k < 3 ; k++ )
                {
                    for ( int d = 0 ; d < 3 ; d++ )
                    {
                        p[0][k][d] = c.m_P[ perm[i][k] ][d];
                        p[1][k][d] = c.m_P[ 3 + perm[j][k] ][d];
                    }
                    labels[0][k] = ( char )( 'A' + perm[i][k] );
                    labels[1][k] = ( char )( 'D' + perm[j][k] );
                }
                int a = swap;
                int b = 1 - swap;

                int coplanar = 0;
                double source[3];
                double target[3];
                tri_tri_end ends[2];
                int iflag = tri_tri_intersection_test_3d( p[a][0], p[a][1], p[a][2], p[b][0], p[b][1], p[b][2],
                                                          &coplanar, source, target, ends );

                string got[2];
                for ( int e = 0 ; e < 2 ; e++ )
                {
                    tri_tri_end ordered;
                    ordered.loc[0] = ends[e].loc[a];
                    ordered.index[0] = ends[e].index[a];
                    ordered.loc[1] = ends[e].loc[b];
                    ordered.index[1] = ends[e].index[b];
                    got[e] = EndText( ordered, labels );
                }

                bool ok = iflag && coplanar == c.m_Coplanar;
                if ( ok && !( ( got[0] == c.m_End0 && got[1] == c.m_End1 ) || ( got[0] == c.m_End1 && got[1] == c.m_End0 ) ) )
                {
                    ok = false;
                }
                if ( !ok )
                {
                    printf( "%s: order %d %d swap %d: iflag %d coplanar %d ends [%s] [%s]\n", c.m_Name, i, j, swap,
                            iflag, coplanar, got[0].c_str(), got[1].c_str() );
                    nbad++;
                }
            }
        }
    }
    return nbad;
}

class TriTriEndsTestSuite : public Test::Suite
{
public:
    TriTriEndsTestSuite()
    {
        TEST_ADD( TriTriEndsTestSuite::ConstructedTest )
        TEST_ADD( TriTriEndsTestSuite::LatticeOrderTest )
        TEST_ADD( TriTriEndsTestSuite::RandomTest )
    }

protected:
    void ConstructedTest();
    void LatticeOrderTest();
    void RandomTest();
};

void TriTriEndsTestSuite::ConstructedTest()
{
    static const EndsCase cases[] =
    {
        // Across two edges of ABC, inside DEF.
        { "generic", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 1, -1, -1 }, { 1, -1, 1 }, { 1, 6, 0.5 } }, 0,
          "E:AB I", "E:BC I" },
        // Inside ABC, made by two edges of DEF.
        { "inside", { { -10, -10, 0 }, { 10, -10, 0 }, { 0, 10, 0 }, { 0, 0, -1 }, { 1, 0, 1 }, { -1, 0.5, 1 } }, 0,
          "I E:DE", "I E:DF" },
        // Through vertex A of ABC.
        { "vertex0", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { -1, -1, -1 }, { -1, -1, 1 }, { 5, 5, 0.5 } }, 0,
          "V:A I", "E:BC I" },
        // Through vertex D of DEF, inside ABC.
        { "vertex1", { { -10, -10, 0 }, { 10, -10, 0 }, { 0, 10, 0 }, { 0, 0, 0 }, { 1, 0, 1 }, { -1, 1, -1 } }, 0,
          "I V:D", "I E:EF" },
        // Edge DE crosses edge AB.
        { "edge-edge", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 2, -1, -1 }, { 2, 1, 1 }, { 2, 5, -1 } }, 0,
          "E:AB E:DE", "E:BC I" },
        // Vertex D on vertex A.
        { "vertex-vertex", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 0, 0, 0 }, { 1, 1, 1 }, { 1, 1, -1 } }, 0,
          "V:A V:D", "I E:EF" },
        // Vertex D on edge AB.
        { "vertex-edge", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 2, 0, 0 }, { 1, 1, 1 }, { 1, 1, -1 } }, 0,
          "E:AB V:D", "I E:EF" },
        // Along edge AB, which lies in DEF's plane, between two edges of DEF.
        { "along-edge", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 1, 0, -1 }, { 3, 0, -1 }, { 2, 0, 2 } }, 0,
          "E:AB E:DF", "E:AB E:EF" },
        // Along all of edge AB, which lies in DEF's plane, from vertex A to vertex B.
        { "along-all-edge", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { -1, 0, -1 }, { 5, 0, -1 }, { 2, 0, 5 } }, 0,
          "V:A I", "V:B I" },
        // Coplanar and overlapping: unknown.
        { "coplanar", { { 0, 0, 0 }, { 4, 0, 0 }, { 0, 4, 0 }, { 1, 1, 0 }, { 5, 1, 0 }, { 1, 5, 0 } }, 1,
          "U U", "U U" },
    };

    for ( int i = 0 ; i < ( int )( sizeof( cases ) / sizeof( cases[0] ) ) ; i++ )
    {
        int nbad = CheckAllOrders( cases[i] );
        printf( "TriTriEnds %-14s %d of 72 orderings wrong\n", cases[i].m_Name, nbad );
        TEST_ASSERT( nbad == 0 );
    }
}

// The ends of triangles p[0] and p[1], labeled lab, as text in label order, or "" when they do not
// cross or are coplanar.
static string OrderedEnds( double p[2][3][3], const char labels[2][3], int swap )
{
    int a = swap;
    int b = 1 - swap;
    int coplanar = 0;
    double source[3];
    double target[3];
    tri_tri_end ends[2];
    int iflag = tri_tri_intersection_test_3d( p[a][0], p[a][1], p[a][2], p[b][0], p[b][1], p[b][2],
                                              &coplanar, source, target, ends );
    if ( !iflag || coplanar )
    {
        return "";
    }
    string got[2];
    for ( int e = 0 ; e < 2 ; e++ )
    {
        tri_tri_end ordered;
        ordered.loc[0] = ends[e].loc[a];
        ordered.index[0] = ends[e].index[a];
        ordered.loc[1] = ends[e].loc[b];
        ordered.index[1] = ends[e].index[b];
        got[e] = EndText( ordered, labels );
    }
    if ( got[1] < got[0] )
    {
        std::swap( got[0], got[1] );
    }
    return got[0] + " | " + got[1];
}

// Triangles with corners on a lattice, some moved off it by a little, meet at shared vertices, on
// each other's edges and planes and across edges that cross exactly: every ordering of the vertices
// and of the triangles that finds them crossing must give the same places.  (Whether two triangles
// that only touch are found crossing at all is the floating point test's, and can depend on order.)
void TriTriEndsTestSuite::LatticeOrderTest()
{
    static const int perm[6][3] = { { 0, 1, 2 }, { 1, 2, 0 }, { 2, 0, 1 }, { 0, 2, 1 }, { 2, 1, 0 }, { 1, 0, 2 } };
    const double offs[4] = { 0.0, 0.0, 1e-9, 0.3 };
    std::mt19937 gen( 2468 );
    std::uniform_int_distribution< int > lat( -1, 1 );
    std::uniform_int_distribution< int > pick( 0, 3 );
    std::uniform_real_distribution< double > u( -1.0, 1.0 );
    int nconfig = 0;
    int nbad = 0;
    int ncoincide = 0;
    for ( int trial = 0 ; trial < 20000 ; trial++ )
    {
        double v[6][3];
        for ( int i = 0 ; i < 6 ; i++ )
        {
            double off = offs[ pick( gen ) ];
            for ( int d = 0 ; d < 3 ; d++ )
            {
                v[i][d] = lat( gen ) + off * u( gen );
            }
        }

        string ref;
        bool have = false;
        bool bad = false;
        for ( int swap = 0 ; swap < 2 && !bad ; swap++ )
        {
            for ( int i = 0 ; i < 6 && !bad ; i++ )
            {
                for ( int j = 0 ; j < 6 && !bad ; j++ )
                {
                    double p[2][3][3];
                    char labels[2][3];
                    for ( int k = 0 ; k < 3 ; k++ )
                    {
                        for ( int d = 0 ; d < 3 ; d++ )
                        {
                            p[0][k][d] = v[ perm[i][k] ][d];
                            p[1][k][d] = v[ 3 + perm[j][k] ][d];
                        }
                        labels[0][k] = ( char )( 'A' + perm[i][k] );
                        labels[1][k] = ( char )( 'D' + perm[j][k] );
                    }
                    string got = OrderedEnds( p, labels, swap );
                    if ( got.empty() )
                    {
                        continue;
                    }
                    if ( !have )
                    {
                        ref = got;
                        have = true;
                    }
                    else if ( got != ref )
                    {
                        if ( nbad < 5 )
                        {
                            printf( "TriTriEnds lattice trial %d: [%s] vs [%s]\n", trial, got.c_str(), ref.c_str() );
                        }
                        bad = true;
                    }
                }
            }
        }
        if ( !ref.empty() )
        {
            nconfig++;
            if ( ref.find( 'V' ) != string::npos || ref.find( "E:" ) != string::npos )
            {
                ncoincide++;
            }
        }
        if ( bad )
        {
            nbad++;
        }
    }
    printf( "TriTriEnds lattice: %d crossing configurations, %d with an end at a vertex or on an edge, %d depend on order\n",
            nconfig, ncoincide, nbad );
    TEST_ASSERT( nconfig > 1000 );
    TEST_ASSERT( ncoincide > 100 );
    TEST_ASSERT( nbad == 0 );
}

// The squared distance from p to segment a-b.
static double SegDist2( const double p[3], const double a[3], const double b[3] )
{
    double ab[3];
    double ap[3];
    double l2 = 0.0;
    double t = 0.0;
    for ( int d = 0 ; d < 3 ; d++ )
    {
        ab[d] = b[d] - a[d];
        ap[d] = p[d] - a[d];
        l2 += ab[d] * ab[d];
        t += ab[d] * ap[d];
    }
    if ( l2 > 0.0 )
    {
        t = std::max( 0.0, std::min( 1.0, t / l2 ) );
    }
    double d2 = 0.0;
    for ( int d = 0 ; d < 3 ; d++ )
    {
        double e = ap[d] - t * ab[d];
        d2 += e * e;
    }
    return d2;
}

// Random pairs crossing in general position: every end is known, lies on the boundary of one
// triangle at least, and is where it says it is.
void TriTriEndsTestSuite::RandomTest()
{
    std::mt19937 gen( 12345 );
    std::uniform_real_distribution< double > u( 0.0, 1.0 );
    int nhit = 0;
    int nbad = 0;
    for ( int trial = 0 ; trial < 200000 ; trial++ )
    {
        double p[2][3][3];
        for ( int t = 0 ; t < 2 ; t++ )
        {
            for ( int k = 0 ; k < 3 ; k++ )
            {
                for ( int d = 0 ; d < 3 ; d++ )
                {
                    p[t][k][d] = u( gen );
                }
            }
        }
        int coplanar = 0;
        double seg[2][3];
        tri_tri_end ends[2];
        int iflag = tri_tri_intersection_test_3d( p[0][0], p[0][1], p[0][2], p[1][0], p[1][1], p[1][2],
                                                  &coplanar, seg[0], seg[1], ends );
        if ( !iflag || coplanar )
        {
            continue;
        }
        nhit++;
        for ( int e = 0 ; e < 2 ; e++ )
        {
            bool ok = ends[e].loc[0] != TRI_TRI_UNKNOWN && ends[e].loc[1] != TRI_TRI_UNKNOWN &&
                      ( ends[e].loc[0] != TRI_TRI_INTERIOR || ends[e].loc[1] != TRI_TRI_INTERIOR );
            for ( int t = 0 ; t < 2 && ok ; t++ )
            {
                int k = ends[e].index[t];
                if ( ends[e].loc[t] == TRI_TRI_EDGE )
                {
                    ok = SegDist2( seg[e], p[t][k], p[t][ ( k + 1 ) % 3 ] ) < 1e-20;
                }
                else if ( ends[e].loc[t] == TRI_TRI_VERTEX )
                {
                    ok = SegDist2( seg[e], p[t][k], p[t][k] ) < 1e-20;
                }
            }
            if ( !ok )
            {
                nbad++;
            }
        }
    }
    printf( "TriTriEnds random: %d crossing pairs, %d ends wrong\n", nhit, nbad );
    TEST_ASSERT( nhit > 1000 );
    TEST_ASSERT( nbad == 0 );
}

int main()
{
    exactinit();
    Test::Suite ts;
    ts.add( std::unique_ptr< Test::Suite >( new TriTriEndsTestSuite ) );
    Test::TextOutput output( Test::TextOutput::Verbose );
    if ( ts.run( output, true ) )
    {
        return EXIT_SUCCESS;
    }
    return EXIT_FAILURE;
}
