//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Groups of points that coincide within a tolerance, found on a uniform grid of hashed cells.
//
// Each point is hashed to the grid cell holding it.  A search around a point reads only the
// cells the ball of radius tol about it overlaps: along each axis, cells floor( ( x - tol ) / h )
// through floor( ( x + tol ) / h ) for cells h wide.  The cells are hashed by their full 64 bit
// indices, so no two cells far apart share a bucket, however the points are laid out.

#ifndef COINCIDENTPNTS_H
#define COINCIDENTPNTS_H

#include "Vec3d.h"

#include <vector>
using std::vector;

// The groups of a set of points, one entry per point.
struct CoincidentPntGroups
{
    CoincidentPntGroups()
    {
        m_NumGroups = 0;
    }

    // The index of the point's group's base point; a base point's is its own index.
    vector< long long int > m_Base;

    // The point's group's number, the groups numbered from zero in the order of their bases.
    vector< long long int > m_Group;

    long long int m_NumGroups;

    bool IsBase( long long int i ) const
    {
        return m_Base[i] == i;
    }
};

// The narrowest cell GroupCoincidentPnts takes for tol: two tolerances, so a search reads at
// most two cells along each axis.  A tolerance over 2^512, whose square overflows, counts as 2^512.
double MinCoincidentCell( double tol );

// Group the points that lie within tol of one another.
//
// The points are visited in order.  A point that no earlier base has taken starts a group and is
// its base, and every point whose squared distance from the base is less than tol * tol joins
// that group; a point within tol of two bases ends in the later one's.  The squared distance is
// summed over x, y and z as nanoflann's L2_Simple_Adaptor sums it, so the groups are those
// IndexPntNodes( cloud, tol * tol ) finds.  A tolerance that is not positive, or whose square is
// zero, groups nothing; an infinite one groups what an infinite squared tolerance does.  A point
// with a coordinate that is not finite is a group of its own.
//
// cell is the width of the grid's cells; one narrower than MinCoincidentCell( tol ), or not
// finite, is taken as that.  Any width gives the same groups.  Two tolerances suits points as
// close together as the tolerance; where the points lie far apart compared with it, wider cells
// cross fewer cell walls and so read fewer cells, as long as few points share a cell.
//
// The work is linear in the number of points for any layout: the bases are farther apart than
// about half the tolerance, so only a bounded number of them, growing as ( cell / tol )^3, read
// any one cell.  Along an axis where a coordinate is 2^62 cells or more from zero the doubles are
// spaced wider than the tolerance, so the coordinate is keyed by its own bits; no cell index
// wraps or is shared by two cells.
void GroupCoincidentPnts( const vector< vec3d > & pnts, double tol, double cell, CoincidentPntGroups & groups );

// As above with cells MinCoincidentCell( tol ) wide.
void GroupCoincidentPnts( const vector< vec3d > & pnts, double tol, CoincidentPntGroups & groups );

#endif
