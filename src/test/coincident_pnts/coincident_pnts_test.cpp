//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Unit tests of GroupCoincidentPnts against a brute force grouping of every pair, and against
// the kd-tree's IndexPntNodes, on random clouds and on the layouts a grid can get wrong.

#include "CoincidentPnts.h"
#include "PntNodeMerge.h"

#include "cpptest.h"

#include <algorithm>
#include <chrono>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>

// The groups by the definition, comparing every pair.
static void BruteGroups( const vector< vec3d > & pnts, double tol, CoincidentPntGroups & groups )
{
    long long int npt = ( long long int )pnts.size();
    groups.m_Base.assign( npt, -1 );
    groups.m_Group.assign( npt, -1 );
    groups.m_NumGroups = 0;

    double tolsq = tol * tol;
    bool search = tol > 0.0 && tolsq > 0.0;
    for ( long long int i = 0 ; i < npt ; i++ )
    {
        if ( groups.m_Base[i] != -1 )
        {
            continue;
        }
        if ( search )
        {
            for ( long long int j = 0 ; j < npt ; j++ )
            {
                double dsq = 0.0;
                for ( int k = 0 ; k < 3 ; k++ )
                {
                    const double diff = pnts[i].v[k] - pnts[j].v[k];
                    dsq += diff * diff;
                }
                if ( dsq < tolsq )
                {
                    groups.m_Base[j] = i;
                }
            }
        }
        groups.m_Base[i] = i;
        groups.m_Group[i] = groups.m_NumGroups;
        groups.m_NumGroups++;
    }
    for ( long long int j = 0 ; j < npt ; j++ )
    {
        groups.m_Group[j] = groups.m_Group[ groups.m_Base[j] ];
    }
}

// The kd-tree's groups, in the same form.
static void TreeGroups( const vector< vec3d > & pnts, double tol, CoincidentPntGroups & groups )
{
    PntNodeCloud cloud;
    cloud.AddPntNodes( pnts );
    IndexPntNodes( cloud, tol * tol );

    long long int npt = ( long long int )pnts.size();
    groups.m_Base.resize( npt );
    groups.m_Group.resize( npt );
    for ( long long int i = 0 ; i < npt ; i++ )
    {
        groups.m_Base[i] = cloud.GetNodeBaseIndex( i );
        groups.m_Group[i] = cloud.GetNodeUsedIndex( i );
    }
    groups.m_NumGroups = cloud.m_NumUsedPts;
}

static bool SameGroups( const CoincidentPntGroups & a, const CoincidentPntGroups & b )
{
    return a.m_NumGroups == b.m_NumGroups && a.m_Base == b.m_Base && a.m_Group == b.m_Group;
}

static double Seconds( std::chrono::steady_clock::time_point t0 )
{
    return std::chrono::duration< double >( std::chrono::steady_clock::now() - t0 ).count();
}

class CoincidentPntsTestSuite : public Test::Suite
{
public:
    CoincidentPntsTestSuite()
    {
        TEST_ADD( CoincidentPntsTestSuite::RandomCloudTest )
        TEST_ADD( CoincidentPntsTestSuite::FarApartTest )
        TEST_ADD( CoincidentPntsTestSuite::MagnitudeSpreadTest )
        TEST_ADD( CoincidentPntsTestSuite::DuplicateTest )
        TEST_ADD( CoincidentPntsTestSuite::DenseClusterTest )
        TEST_ADD( CoincidentPntsTestSuite::CellBoundaryTest )
        TEST_ADD( CoincidentPntsTestSuite::NotFiniteTest )
        TEST_ADD( CoincidentPntsTestSuite::ToleranceTest )
        TEST_ADD( CoincidentPntsTestSuite::LinearTimeTest )
    }

private:
    void RandomCloudTest();
    void FarApartTest();
    void MagnitudeSpreadTest();
    void DuplicateTest();
    void DenseClusterTest();
    void CellBoundaryTest();
    void NotFiniteTest();
    void ToleranceTest();
    void LinearTimeTest();

    // Group with cells two tolerances wide and with cells of each given width, and check every
    // grouping against the brute force one; also against the tree's when tree is set.
    void CheckGroups( const vector< vec3d > & pnts, double tol, const vector< double > & cells, bool tree );

    int m_NumChecks = 0;
};

void CoincidentPntsTestSuite::CheckGroups( const vector< vec3d > & pnts, double tol, const vector< double > & cells, bool tree )
{
    CoincidentPntGroups brute;
    BruteGroups( pnts, tol, brute );

    CoincidentPntGroups grid;
    GroupCoincidentPnts( pnts, tol, grid );
    TEST_ASSERT( SameGroups( grid, brute ) );
    m_NumChecks++;

    for ( size_t c = 0 ; c < cells.size() ; c++ )
    {
        GroupCoincidentPnts( pnts, tol, cells[c], grid );
        TEST_ASSERT( SameGroups( grid, brute ) );
        m_NumChecks++;
    }

    if ( tree )
    {
        CoincidentPntGroups kd;
        TreeGroups( pnts, tol, kd );
        TEST_ASSERT( SameGroups( kd, brute ) );
        m_NumChecks++;
    }
}

// Seeded random clouds of many kinds, with random tolerances and cell widths from two
// tolerances to many thousands.
void CoincidentPntsTestSuite::RandomCloudTest()
{
    std::mt19937_64 rng( 20261204 );
    std::uniform_real_distribution< double > unit( 0.0, 1.0 );

    int ntrial = 600;
    int nmerged = 0;
    for ( int trial = 0 ; trial < ntrial ; trial++ )
    {
        int npt = 1 + ( int )( unit( rng ) * 1500.0 );
        double scale = std::pow( 10.0, -6.0 + 18.0 * unit( rng ) );
        double offset = 0.0;
        if ( unit( rng ) < 0.5 )
        {
            offset = scale * std::pow( 10.0, 8.0 * unit( rng ) );
            if ( unit( rng ) < 0.5 )
            {
                offset = -offset;
            }
        }
        double tol = scale * std::pow( 10.0, -6.0 + 6.0 * unit( rng ) );

        vector< vec3d > pnts;
        pnts.reserve( npt );
        int layout = trial % 4;
        if ( layout == 0 )
        {
            // Uniform in a box.
            for ( int i = 0 ; i < npt ; i++ )
            {
                pnts.push_back( vec3d( offset + scale * unit( rng ), offset + scale * unit( rng ), offset + scale * unit( rng ) ) );
            }
        }
        else if ( layout == 1 )
        {
            // Clusters of points within a few tolerances, some exact copies.
            int ncenter = 1 + npt / 8;
            vector< vec3d > centers;
            for ( int c = 0 ; c < ncenter ; c++ )
            {
                centers.push_back( vec3d( offset + scale * unit( rng ), offset + scale * unit( rng ), offset + scale * unit( rng ) ) );
            }
            for ( int i = 0 ; i < npt ; i++ )
            {
                vec3d p = centers[ ( size_t )( unit( rng ) * ncenter ) % ncenter ];
                if ( unit( rng ) < 0.7 )
                {
                    double spread = 3.0 * tol * unit( rng );
                    p = p + vec3d( spread * ( unit( rng ) - 0.5 ), spread * ( unit( rng ) - 0.5 ), spread * ( unit( rng ) - 0.5 ) );
                }
                pnts.push_back( p );
            }
        }
        else if ( layout == 2 )
        {
            // A lattice spaced near the tolerance, so distances fall on both sides of it.
            double step = tol * ( 0.5 + unit( rng ) );
            int side = 1 + ( int )std::cbrt( ( double )npt );
            for ( int i = 0 ; i < npt ; i++ )
            {
                int a = i % side;
                int b = ( i / side ) % side;
                int c = i / ( side * side );
                pnts.push_back( vec3d( offset + a * step, offset + b * step, offset + c * step ) );
            }
        }
        else
        {
            // Points on a few planes and lines, the layout of mesh nodes on a symmetry plane.
            for ( int i = 0 ; i < npt ; i++ )
            {
                double x = offset + scale * unit( rng );
                double y = offset + scale * unit( rng );
                double z = offset;
                if ( unit( rng ) < 0.3 )
                {
                    y = offset;
                }
                pnts.push_back( vec3d( x, y, z ) );
                if ( unit( rng ) < 0.2 )
                {
                    pnts.push_back( vec3d( x, y, z ) );
                }
            }
        }

        // Shuffle so the bases are not in layout order.
        std::shuffle( pnts.begin(), pnts.end(), rng );

        vector< double > cells;
        cells.push_back( 2.0 * tol );
        cells.push_back( tol * ( 2.0 + 30.0 * unit( rng ) ) );
        cells.push_back( tol * std::pow( 10.0, 1.0 + 4.0 * unit( rng ) ) );
        CheckGroups( pnts, tol, cells, true );

        CoincidentPntGroups grid;
        GroupCoincidentPnts( pnts, tol, grid );
        if ( grid.m_NumGroups < ( long long int )pnts.size() )
        {
            nmerged++;
        }
    }
    printf( "CoincidentPnts random clouds: %d clouds, %d with merges, %d groupings checked\n", ntrial, nmerged, m_NumChecks );
    TEST_ASSERT( nmerged > ntrial / 4 );
}

// Two clusters far apart, out to coordinates whose cell index would not fit in 64 bits.
void CoincidentPntsTestSuite::FarApartTest()
{
    double tol = 1.0e-6;
    double fars[] = { 1.0e15, 1.0e20, 1.0e300, DBL_MAX };
    for ( size_t f = 0 ; f < sizeof( fars ) / sizeof( fars[0] ) ; f++ )
    {
        double far = fars[f];
        vector< vec3d > pnts;
        for ( int s = -1 ; s <= 1 ; s += 2 )
        {
            for ( int i = 0 ; i < 50 ; i++ )
            {
                // Copies of the cluster point, and neighbors a few tolerances and a few ulps off.
                double x = s * far;
                pnts.push_back( vec3d( x, 1.0, 2.0 ) );
                pnts.push_back( vec3d( x, 1.0 + 0.3 * tol, 2.0 ) );
                pnts.push_back( vec3d( x, 1.0 + 3.0 * tol * i, 2.0 ) );
                pnts.push_back( vec3d( std::nextafter( x, 0.0 ), 1.0, 2.0 ) );
            }
        }
        pnts.push_back( vec3d( 0.0, 1.0, 2.0 ) );
        CheckGroups( pnts, tol, vector< double >{ 1.0, 1.0e6 }, f < 2 );

        CoincidentPntGroups grid;
        GroupCoincidentPnts( pnts, tol, grid );
        TEST_ASSERT( grid.m_Base[0] == 0 && grid.m_Base[1] == 0 );
    }
}

// Points over many orders of magnitude, huge coordinates with a tiny tolerance, and negative
// coordinates.
void CoincidentPntsTestSuite::MagnitudeSpreadTest()
{
    vector< vec3d > pnts;
    for ( int e = -300 ; e <= 300 ; e += 3 )
    {
        double x = std::pow( 10.0, e );
        for ( int s = -1 ; s <= 1 ; s += 2 )
        {
            pnts.push_back( vec3d( s * x, x, -x ) );
            pnts.push_back( vec3d( s * x * ( 1.0 + 1.0e-13 ), x, -x ) );
            pnts.push_back( vec3d( s * x, x, -x ) );
            pnts.push_back( vec3d( std::nextafter( s * x, 0.0 ), x, -x ) );
        }
    }
    double tols[] = { 1.0e-300, 1.0e-12, 1.0e-6, 1.0, 1.0e12, 1.0e200 };
    for ( size_t t = 0 ; t < sizeof( tols ) / sizeof( tols[0] ) ; t++ )
    {
        CheckGroups( pnts, tols[t], vector< double >{ 64.0 * tols[t], 1.0e6 * tols[t] }, false );
    }

    // Model coordinates near 1e8 with a tolerance below their spacing.
    vector< vec3d > big;
    for ( int i = 0 ; i < 1000 ; i++ )
    {
        double x = 1.0e8 + i * 1.0e-6;
        big.push_back( vec3d( x, -x, 0.5 * x ) );
        big.push_back( vec3d( x, -x, 0.5 * x ) );
        big.push_back( vec3d( std::nextafter( x, 1.0e300 ), -x, 0.5 * x ) );
    }
    CheckGroups( big, 1.0e-12, vector< double >{ 1.0e-6, 1.0 }, true );
    CheckGroups( big, 1.0e-7, vector< double >{ 1.0e-6, 1.0 }, true );
}

// Many copies of one point, all in one cell.
void CoincidentPntsTestSuite::DuplicateTest()
{
    vector< vec3d > pnts( 20000, vec3d( -0.25, 3.0, 1.0e10 ) );
    pnts.push_back( vec3d( -0.25, 3.0, 1.0e10 + 1.0 ) );
    CoincidentPntGroups grid;
    GroupCoincidentPnts( pnts, 1.0e-3, grid );
    TEST_ASSERT( grid.m_NumGroups == 2 );
    TEST_ASSERT( grid.m_Base[ 19999 ] == 0 && grid.m_Base[ 20000 ] == 20000 && grid.m_Group[ 20000 ] == 1 );

    vector< vec3d > small( pnts.begin(), pnts.begin() + 2000 );
    small.push_back( pnts.back() );
    CheckGroups( small, 1.0e-3, vector< double >{ 1.0e6 }, true );
}

// Many distinct points within a few cells, closer together than the tolerance.
void CoincidentPntsTestSuite::DenseClusterTest()
{
    double tol = 1.0;
    vector< vec3d > pnts;
    for ( int a = 0 ; a < 16 ; a++ )
    {
        for ( int b = 0 ; b < 16 ; b++ )
        {
            for ( int c = 0 ; c < 16 ; c++ )
            {
                pnts.push_back( vec3d( 0.21 * a - 1.5, 0.17 * b, 0.13 * c ) );
            }
        }
    }
    std::mt19937_64 rng( 7 );
    std::shuffle( pnts.begin(), pnts.end(), rng );
    CheckGroups( pnts, tol, vector< double >{ 3.0, 100.0 }, true );
}

// Points on cell walls, a tolerance to either side of them, and exactly one tolerance apart.
void CoincidentPntsTestSuite::CellBoundaryTest()
{
    double tol = 0.25;
    double h = 2.0 * tol;

    // Exactly one tolerance apart does not match; just under it does.
    vector< vec3d > pair;
    pair.push_back( vec3d( 0.0, 0.0, 0.0 ) );
    pair.push_back( vec3d( tol, 0.0, 0.0 ) );
    pair.push_back( vec3d( 0.0, std::nextafter( tol, 0.0 ), 0.0 ) );
    pair.push_back( vec3d( 0.0, 0.0, -tol ) );
    CoincidentPntGroups grid;
    GroupCoincidentPnts( pair, tol, grid );
    TEST_ASSERT( grid.m_Base[1] == 1 && grid.m_Base[2] == 0 && grid.m_Base[3] == 3 );
    CheckGroups( pair, tol, vector< double >{ 1.0 }, true );

    // Across the walls at and around zero, on both sides.
    vector< vec3d > pnts;
    for ( int w = -4 ; w <= 4 ; w++ )
    {
        double x = w * h;
        double offs[] = { 0.0, tol, -tol, 0.5 * tol, -0.5 * tol, std::nextafter( tol, 0.0 ), -std::nextafter( tol, 0.0 ) };
        for ( size_t o = 0 ; o < sizeof( offs ) / sizeof( offs[0] ) ; o++ )
        {
            pnts.push_back( vec3d( x + offs[o], x, -x ) );
            pnts.push_back( vec3d( x, x + offs[o], -x - offs[o] ) );
            pnts.push_back( vec3d( std::nextafter( x, -1.0 ), x, offs[o] ) );
        }
    }
    pnts.push_back( vec3d( -0.0, -0.0, -0.0 ) );
    pnts.push_back( vec3d( 0.0, 0.0, 0.0 ) );
    std::mt19937_64 rng( 11 );
    for ( int s = 0 ; s < 5 ; s++ )
    {
        CheckGroups( pnts, tol, vector< double >{ h, 4.0 * h }, true );
        std::shuffle( pnts.begin(), pnts.end(), rng );
    }
}

// A point with a coordinate that is not finite is a group of its own and touches no other group.
void CoincidentPntsTestSuite::NotFiniteTest()
{
    double inf = std::numeric_limits< double >::infinity();
    double nan = std::numeric_limits< double >::quiet_NaN();
    vector< vec3d > pnts;
    pnts.push_back( vec3d( nan, 0.0, 0.0 ) );
    pnts.push_back( vec3d( 0.0, 0.0, 0.0 ) );
    pnts.push_back( vec3d( inf, 0.0, 0.0 ) );
    pnts.push_back( vec3d( 0.0, 0.0, 1.0e-9 ) );
    pnts.push_back( vec3d( inf, 0.0, 0.0 ) );
    pnts.push_back( vec3d( -inf, nan, inf ) );
    pnts.push_back( vec3d( nan, 0.0, 0.0 ) );
    pnts.push_back( vec3d( 1.0, 0.0, 0.0 ) );

    double tols[] = { 1.0e-6, 2.0, inf };
    for ( size_t t = 0 ; t < sizeof( tols ) / sizeof( tols[0] ) ; t++ )
    {
        CoincidentPntGroups grid;
        GroupCoincidentPnts( pnts, tols[t], grid );
        TEST_ASSERT( grid.m_Base[0] == 0 && grid.m_Base[2] == 2 && grid.m_Base[4] == 4 );
        TEST_ASSERT( grid.m_Base[5] == 5 && grid.m_Base[6] == 6 );
        TEST_ASSERT( grid.m_Base[1] == 1 && grid.m_Base[3] == 1 );
        CheckGroups( pnts, tols[t], vector< double >{ 1.0e3, nan, inf, -1.0 }, false );
    }
}

// Tolerances that are not positive, whose squares underflow or overflow, and cells narrower
// than two tolerances or not finite.
void CoincidentPntsTestSuite::ToleranceTest()
{
    double inf = std::numeric_limits< double >::infinity();
    double nan = std::numeric_limits< double >::quiet_NaN();
    std::mt19937_64 rng( 3 );
    std::uniform_real_distribution< double > unit( -1.0, 1.0 );
    vector< vec3d > pnts;
    for ( int i = 0 ; i < 300 ; i++ )
    {
        double s = std::pow( 10.0, 300.0 * unit( rng ) );
        pnts.push_back( vec3d( s * unit( rng ), s * unit( rng ), s * unit( rng ) ) );
        if ( i % 3 == 0 )
        {
            pnts.push_back( pnts.back() );
        }
    }
    pnts.push_back( vec3d( 0.0, 0.0, 0.0 ) );
    pnts.push_back( vec3d( 1.0e-170, 0.0, 0.0 ) );
    pnts.push_back( vec3d( 1.0e154, 0.0, 0.0 ) );
    pnts.push_back( vec3d( -1.0e154, 0.0, 0.0 ) );

    double tols[] = { 0.0, -1.0, nan, 1.0e-170, 1.0e-160, 1.0e150, 1.0e160, 1.0e200, DBL_MAX, inf };
    for ( size_t t = 0 ; t < sizeof( tols ) / sizeof( tols[0] ) ; t++ )
    {
        CheckGroups( pnts, tols[t], vector< double >{ 0.0, 0.1 * tols[t], 1.0e10 * tols[t], DBL_MAX, nan, inf }, false );
    }

    // Nothing is grouped with a tolerance that is not positive or squares to zero.
    CoincidentPntGroups grid;
    GroupCoincidentPnts( pnts, -1.0, grid );
    TEST_ASSERT( grid.m_NumGroups == ( long long int )pnts.size() );
    GroupCoincidentPnts( pnts, 1.0e-170, grid );
    TEST_ASSERT( grid.m_NumGroups == ( long long int )pnts.size() );
}

// The time per point stays flat from a thousand points to a million, for uniform clouds and for
// layouts made to crowd a grid.
void CoincidentPntsTestSuite::LinearTimeTest()
{
    const char * names[] = { "uniform", "far clusters", "magnitudes", "huge coords", "duplicates" };
    for ( int layout = 0 ; layout < 5 ; layout++ )
    {
        double first = 0.0;
        for ( int n = 1000 ; n <= 1000000 ; n *= 10 )
        {
            std::mt19937_64 rng( 99 );
            std::uniform_real_distribution< double > unit( 0.0, 1.0 );
            double tol = 1.0e-6;
            vector< vec3d > pnts( n );
            for ( int i = 0 ; i < n ; i++ )
            {
                if ( layout == 0 )
                {
                    // About one point in ten has a copy.
                    double side = std::cbrt( ( double )n ) * 1.0e-3;
                    pnts[i] = vec3d( side * unit( rng ), side * unit( rng ), side * unit( rng ) );
                    if ( i > 0 && unit( rng ) < 0.1 )
                    {
                        pnts[i] = pnts[i - 1];
                    }
                }
                else if ( layout == 1 )
                {
                    // A dense cloud and a few points very far off, the layout that crowded the
                    // first grid's cells.
                    pnts[i] = vec3d( 1.0e-3 * unit( rng ), 1.0e-3 * unit( rng ), 1.0e-3 * unit( rng ) );
                    if ( i % 1000 == 0 )
                    {
                        pnts[i] = vec3d( 1.0e300 * ( unit( rng ) - 0.5 ), 1.0e15, -1.0e300 );
                    }
                }
                else if ( layout == 2 )
                {
                    double s = std::pow( 10.0, 600.0 * unit( rng ) - 300.0 );
                    pnts[i] = vec3d( s * unit( rng ), s * unit( rng ), s );
                }
                else if ( layout == 3 )
                {
                    pnts[i] = vec3d( 1.0e12 + 1.0e-3 * i, 1.0e12 * unit( rng ), -1.0e12 );
                }
                else
                {
                    pnts[i] = vec3d( 0.5, 0.5, 0.5 );
                }
            }

            CoincidentPntGroups grid;
            double best = 1.0e300;
            for ( int rep = 0 ; rep < 3 ; rep++ )
            {
                std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();
                GroupCoincidentPnts( pnts, tol, grid );
                best = std::min( best, Seconds( t0 ) );
            }
            double per = 1.0e9 * best / n;
            printf( "CoincidentPnts %-12s n %8d  %9.3f ms  %7.1f ns per point  %lld groups\n", names[ layout ], n, 1.0e3 * best, per, grid.m_NumGroups );
            if ( n == 1000 )
            {
                first = per;
            }

            // Quadratic work would make a point a thousand times dearer at a million points than
            // at a thousand; allow for the caches, and stop before a quadratic run gets long.
            if ( !( per < 20.0 * first + 200.0 ) )
            {
                TEST_FAIL( "time per point grows with the number of points" );
                break;
            }
        }
    }
}

int main()
{
    Test::Suite ts;
    ts.add( std::unique_ptr< Test::Suite >( new CoincidentPntsTestSuite ) );
    Test::TextOutput output( Test::TextOutput::Verbose );
    if ( ts.run( output, true ) )
    {
        return EXIT_SUCCESS;
    }
    return EXIT_FAILURE;
}
