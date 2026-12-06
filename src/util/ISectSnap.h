//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Names for the ends of the segment where two triangles meet, and one point for each name.
//
// An end lies at a place on each triangle: inside it, on one of its edges or at one of its
// vertices.  The two simplices those places are -- the triangle, the edge or the vertex, each as
// its vertices' coordinates in lexicographic order, a negative zero taken as positive -- name the
// end, and every pair of triangles that meets the same two simplices names its end the same.  The
// point of a name is built from the two simplices alone, in their canonical order, so every pair of
// triangles that names an end the same gets the same bits:
//   vertex and anything:  the vertex (of two vertices, the first);
//   edge and edge:        midway between where each edge passes closest to the other's line;
//   edge and triangle:    where the edge's line crosses the triangle's plane, kept on the edge.
//
// SnapISectEnd moves a name to a lower dimensional one when that feature lies within a tolerance
// of the name's point: a vertex first, then an edge of a triangle (edge and edge, vertex and edge)
// when the new name's point also lies within the tolerance.  Each test reads only the name's two
// simplices and their own vertices and edges, so every pair of triangles that starts from the same
// name ends with the same one.

#ifndef ISECTSNAP_H
#define ISECTSNAP_H

#include "Vec3d.h"

// Where an end lies on a triangle.
enum { ISECT_UNKNOWN = 0, ISECT_INTERIOR, ISECT_EDGE, ISECT_VERTEX };

// A vertex (one point), an edge (two) or a triangle (three), its points in lexicographic order.
struct ISectSimplex
{
    int m_N;
    vec3d m_P[3];
};

// The two simplices an end lies on, in canonical order: fewer points first, then lexicographic.
struct ISectName
{
    ISectSimplex m_S[2];
};

// Whether point a precedes point b, comparing x, then y, then z.
bool ISectPntLess( const vec3d & a, const vec3d & b );

// The simplex of triangle tri at loc, index: vertex index, edge index (vertex index to index + 1)
// or the triangle.  False when loc is unknown.
bool ISectSimplexOf( const vec3d tri[3], int loc, int index, ISectSimplex & s );

// The name of an end at loc0, index0 on tri0 and loc1, index1 on tri1.  False when either is
// unknown.
bool MakeISectName( const vec3d tri0[3], int loc0, int index0, const vec3d tri1[3], int loc1, int index1, ISectName & name );

// Whether simplex a precedes simplex b: fewer points first, then lexicographic.
bool ISectSimplexLess( const ISectSimplex & a, const ISectSimplex & b );

bool ISectNameLess( const ISectName & a, const ISectName & b );
bool ISectNameEqual( const ISectName & a, const ISectName & b );

// The point of a name.  False for two triangles, a degenerate edge, two parallel edges, or an edge
// parallel to the triangle's plane.
bool ISectNamePnt( const ISectName & name, vec3d & pnt );

// Rename an end at loc[t], index[t] on triangle tri[t] by the lowest dimensional features within tol
// of its point, and give that name and point.  False, with loc and index unchanged, when the end has
// no name or no point.
bool SnapISectEnd( const vec3d * const tri[2], double tol, int loc[2], int index[2], ISectName & name, vec3d & pnt );

// The end's point as triangle tri sees it: its own vertex when it lies at one, else pnt.
vec3d ISectEndPntOn( const vec3d tri[3], int loc, int index, const vec3d & pnt );

#endif
