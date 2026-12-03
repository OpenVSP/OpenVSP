//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "CoincidentPnts.h"

#include <cmath>
#include <cstring>

// A tolerance whose square would overflow is searched as this one: a squared distance that
// overflows matches nothing, so no match lies this far apart.
static const double MAX_SEARCH_TOL = 1.3407807929942597e154;   // 2^512

// Cell indices along an axis reach this far; a coordinate farther out, in cells, is keyed by its
// own bits.
static const double MAX_CELL_INDEX = 4611686018427387904.0;    // 2^62

// The cell of a point: along each axis either the index of the cell holding the coordinate or,
// where that index would be out of reach, the coordinate's bits, with bit k of m_Bits set.
struct CellKey
{
    long long int m_I[3];
    int m_Bits;
};

static bool SameCell( const CellKey & a, const CellKey & b )
{
    return a.m_I[0] == b.m_I[0] && a.m_I[1] == b.m_I[1] && a.m_I[2] == b.m_I[2] && a.m_Bits == b.m_Bits;
}

// Whether coordinate x is keyed by its bits.  There the cells are narrower than the spacing of
// the doubles by 2^10 or more, so a coordinate within the tolerance of x is x itself.
static bool KeyByBits( double x, double h )
{
    return !( std::fabs( x / h ) < MAX_CELL_INDEX );
}

static long long int CellIndex( double x, double h )
{
    double c = std::floor( x / h );
    if ( c < -MAX_CELL_INDEX )
    {
        c = -MAX_CELL_INDEX;
    }
    else if ( c > MAX_CELL_INDEX )
    {
        c = MAX_CELL_INDEX;
    }
    return ( long long int )c;
}

static long long int CoordBits( double x )
{
    long long int bits;
    std::memcpy( &bits, &x, sizeof( bits ) );
    return bits;
}

static CellKey PntCell( const vec3d & p, double h )
{
    CellKey key;
    key.m_Bits = 0;
    for ( int k = 0 ; k < 3 ; k++ )
    {
        if ( KeyByBits( p.v[k], h ) )
        {
            key.m_I[k] = CoordBits( p.v[k] );
            key.m_Bits |= 1 << k;
        }
        else
        {
            key.m_I[k] = CellIndex( p.v[k], h );
        }
    }
    return key;
}

// Each index folded in and spread by the splitmix64 finalizer.
static unsigned long long int HashCell( const CellKey & key )
{
    unsigned long long int x = ( unsigned long long int )key.m_Bits;
    for ( int k = 0 ; k < 3 ; k++ )
    {
        x = ( x ^ ( unsigned long long int )key.m_I[k] ) * 0x9e3779b97f4a7c15ULL;
        x = ( x ^ ( x >> 30 ) ) * 0xbf58476d1ce4e5b9ULL;
        x = ( x ^ ( x >> 27 ) ) * 0x94d049bb133111ebULL;
        x = x ^ ( x >> 31 );
    }
    return x;
}

// An open addressed hash table of grid cells.  A slot holds its cell's first point, or -1 when
// empty; the cell is that point's.
struct CellTable
{
    vector< long long int > m_Head;
    unsigned long long int m_Mask;
};

// The slot that holds key, or the empty slot where it goes.
static unsigned long long int CellSlot( const CellTable & table, const vector< CellKey > & keys, const CellKey & key )
{
    unsigned long long int slot = HashCell( key ) & table.m_Mask;
    while ( table.m_Head[ slot ] >= 0 && !SameCell( keys[ table.m_Head[ slot ] ], key ) )
    {
        slot = ( slot + 1 ) & table.m_Mask;
    }
    return slot;
}

static bool FinitePnt( const vec3d & p )
{
    return std::isfinite( p.x() ) && std::isfinite( p.y() ) && std::isfinite( p.z() );
}

double MinCoincidentCell( double tol )
{
    if ( tol > MAX_SEARCH_TOL )
    {
        return 2.0 * MAX_SEARCH_TOL;
    }
    return 2.0 * tol;
}

void GroupCoincidentPnts( const vector< vec3d > & pnts, double tol, CoincidentPntGroups & groups )
{
    GroupCoincidentPnts( pnts, tol, MinCoincidentCell( tol ), groups );
}

void GroupCoincidentPnts( const vector< vec3d > & pnts, double tol, double cell, CoincidentPntGroups & groups )
{
    long long int npt = ( long long int )pnts.size();

    groups.m_Base.assign( npt, -1 );
    groups.m_Group.assign( npt, -1 );
    groups.m_NumGroups = 0;

    // Nothing is within a tolerance that is not positive, or whose square is zero.
    double tolsq = tol * tol;
    bool search = tol > 0.0 && tolsq > 0.0;

    double r = tol;
    if ( r > MAX_SEARCH_TOL )
    {
        r = MAX_SEARCH_TOL;
    }
    double h = MinCoincidentCell( tol );
    if ( cell > h && std::isfinite( cell ) )
    {
        h = cell;
    }

    // The finite points hashed by cell: next[ j ] is the point after j in its cell, -1 ending
    // each.
    vector< CellKey > keys;
    vector< long long int > next;
    CellTable table;
    table.m_Mask = 0;
    if ( search )
    {
        // Room for every point in a cell of its own with the table at most half full.
        unsigned long long int size = 16;
        while ( size < 2 * ( unsigned long long int )npt )
        {
            size *= 2;
        }
        table.m_Head.assign( size, -1 );
        table.m_Mask = size - 1;

        keys.resize( npt );
        next.assign( npt, -1 );
        for ( long long int i = 0 ; i < npt ; i++ )
        {
            if ( FinitePnt( pnts[i] ) )
            {
                keys[i] = PntCell( pnts[i], h );
                unsigned long long int slot = CellSlot( table, keys, keys[i] );
                next[i] = table.m_Head[ slot ];
                table.m_Head[ slot ] = i;
            }
        }
    }

    for ( long long int i = 0 ; i < npt ; i++ )
    {
        if ( groups.m_Base[i] != -1 )
        {
            continue;
        }

        const vec3d & p = pnts[i];
        if ( search && FinitePnt( p ) )
        {
            // The cells the ball of radius r about p overlaps; along an axis keyed by bits, p's.
            long long int c0[3], c1[3];
            for ( int k = 0 ; k < 3 ; k++ )
            {
                if ( keys[i].m_Bits & ( 1 << k ) )
                {
                    c0[k] = keys[i].m_I[k];
                    c1[k] = keys[i].m_I[k];
                }
                else
                {
                    c0[k] = CellIndex( p.v[k] - r, h );
                    c1[k] = CellIndex( p.v[k] + r, h );
                }
            }

            CellKey key;
            key.m_Bits = keys[i].m_Bits;
            for ( key.m_I[0] = c0[0] ; key.m_I[0] <= c1[0] ; key.m_I[0]++ )
            {
                for ( key.m_I[1] = c0[1] ; key.m_I[1] <= c1[1] ; key.m_I[1]++ )
                {
                    for ( key.m_I[2] = c0[2] ; key.m_I[2] <= c1[2] ; key.m_I[2]++ )
                    {
                        unsigned long long int slot = CellSlot( table, keys, key );
                        for ( long long int j = table.m_Head[ slot ] ; j >= 0 ; j = next[j] )
                        {
                            // Summed as L2_Simple_Adaptor::evalMetric sums it.
                            double dsq = 0.0;
                            for ( int k = 0 ; k < 3 ; k++ )
                            {
                                const double diff = p.v[k] - pnts[j].v[k];
                                dsq += diff * diff;
                            }
                            if ( dsq < tolsq )
                            {
                                groups.m_Base[j] = i;
                            }
                        }
                    }
                }
            }
        }

        // A point with nothing within the tolerance, or not finite, is a group of one.
        groups.m_Base[i] = i;
        groups.m_Group[i] = groups.m_NumGroups;
        groups.m_NumGroups++;
    }

    for ( long long int j = 0 ; j < npt ; j++ )
    {
        groups.m_Group[j] = groups.m_Group[ groups.m_Base[j] ];
    }
}
