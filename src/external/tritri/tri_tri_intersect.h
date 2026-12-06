//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

/* Header for
 *
 * Triangle-Triangle Overlap Test Routines ,
 * by P. Guigue - O. Devillers, 1997.
 * See article "Fast and Robust Triangle-Triangle Overlap Test 
 *  Using Orientation Predicates",
 * Journal of Graphics Tools, 8(1), 2003
 * Updated December 2003
 *
 * Header created by Justin Gravett, ESAero (20 May, 2020)
 * 
 * Replaced Triangle/triangle intersection test routine,
 * by Tomas Moller, 1997.
 * See article "A Fast Triangle-Triangle Intersection Test",
 * Journal of Graphics Tools, 2(2), 1997
 * updated: 2001-06-20 (added line of intersection)
 *
 *
 */

#ifndef TRI_TRI_INTERSECT
#define TRI_TRI_INTERSECT

//////////////////////////////////////////////////////
//============ tri_tri_intersect.cpp ===============//
//////////////////////////////////////////////////////

// Three-dimensional Triangle-Triangle Overlap Test
int tri_tri_overlap_test_3d(double p1[3], double q1[3], double r1[3], 
          double p2[3], double q2[3], double r2[3]);


// Three-dimensional Triangle-Triangle Overlap Test
// additionaly computes the segment of intersection of the two triangles if it exists. 
// coplanar returns whether the triangles are coplanar, 
// source and target are the endpoints of the line segment of intersection 
// made, when given, holds for source then target the triangle (0 or 1) that made it and the edge
// of that triangle, as its lone vertex and the other; it is set when the triangles cross and are
// not coplanar.
int tri_tri_intersection_test_3d(double p1[3], double q1[3], double r1[3], 
								 double p2[3], double q2[3], double r2[3],
								 int * coplanar, 
								 double source[3],double target[3],
								 int made[6] = 0);

// Where an end of the segment of intersection lies on each triangle (0 is p1 q1 r1, 1 is
// p2 q2 r2): inside it, on its edge index (edge k runs from vertex k to k + 1, p q r numbered
// 0 1 2), or at its vertex index.  Found with exact predicates from the edges of either triangle
// that cross the other's plane within it, the same whatever the order of the vertices or of the
// triangles; unknown when no edge does.  Both ends are the same place where the triangles touch
// at a point.
enum { TRI_TRI_UNKNOWN = 0, TRI_TRI_INTERIOR, TRI_TRI_EDGE, TRI_TRI_VERTEX };

struct tri_tri_end
{
    int loc[2];
    int index[2];
};

// Where source and target of the triangles' crossing lie, from the made of
// tri_tri_intersection_test_3d.  Requires exactinit().
void tri_tri_intersection_ends(double p1[3], double q1[3], double r1[3],
                               double p2[3], double q2[3], double r2[3],
                               const int made[6], tri_tri_end ends[2]);

// As tri_tri_intersection_test_3d, and ends holds where source and target lie.  Requires
// exactinit().
int tri_tri_intersection_test_3d(double p1[3], double q1[3], double r1[3],
                                 double p2[3], double q2[3], double r2[3],
                                 int * coplanar,
                                 double source[3], double target[3],
                                 tri_tri_end ends[2]);


int coplanar_tri_tri3d(double  p1[3], double  q1[3], double  r1[3],
           double  p2[3], double  q2[3], double  r2[3],
           double  N1[3]);


// Two dimensional Triangle-Triangle Overlap Test
int tri_tri_overlap_test_2d(double p1[2], double q1[2], double r1[2], 
          double p2[2], double q2[2], double r2[2]);

int ccw_tri_tri_intersection_2d( double p1[2], double q1[2], double r1[2],
                                 double p2[2], double q2[2], double r2[2] );

//////////////////////////////////////////////////////
//============ intersect_triangle.cpp ==============//
//////////////////////////////////////////////////////

int intersect_triangle( const double orig[3], const double dir[3],
                        const double vert0[3], const double vert1[3], const double vert2[3],
                        double* t, double* u, double* v, double EPSILON );

//////////////////////////////////////////////////////
//============== intersect_AABB.cpp ================//
//////////////////////////////////////////////////////

bool intersectRayAABB( const double MinB[3], const double MaxB[3],
                       const double origin[3], const double dir[3],
                       double coord[3] );

bool intersectRayAABB_inside( const double MinB[3], const double MaxB[3],
                       const double origin[3], const double dir[3],
                       double coord[3] );

#endif // TRI_TRI_INTERSECT
