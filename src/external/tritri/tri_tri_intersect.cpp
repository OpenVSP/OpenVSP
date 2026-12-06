/*
*         
*  Triangle-Triangle Overlap Test Routines        
*  July, 2002                                                          
*  Updated December 2003                                                
*                                                                       
*  This file contains C implementation of algorithms for                
*  performing two and three-dimensional triangle-triangle intersection test 
*  The algorithms and underlying theory are described in                    
*                                                                           
* "Fast and Robust Triangle-Triangle Overlap Test 
*  Using Orientation Predicates"  P. Guigue - O. Devillers
*                                                 
*  Journal of Graphics Tools, 8(1), 2003                                    
*                                                                           
*  Several geometric predicates are defined.  Their parameters are all      
*  points.  Each point is an array of two or three double precision         
*  floating point numbers. The geometric predicates implemented in          
*  this file are:                                                            
*                                                                           
*    int tri_tri_overlap_test_3d(p1,q1,r1,p2,q2,r2)                         
*    int tri_tri_overlap_test_2d(p1,q1,r1,p2,q2,r2)                         
*                                                                           
*    int tri_tri_intersection_test_3d(p1,q1,r1,p2,q2,r2,
*                                     coplanar,source,target)               
*                                                                           
*       is a version that computes the segment of intersection when            
*       the triangles overlap (and are not coplanar)                        
*                                                                           
*    each function returns 1 if the triangles (including their              
*    boundary) intersect, otherwise 0                                       
*                                                                           
*                                                                           
*  Other information are available from the Web page                        
*  http://www.acm.org/jgt/papers/GuigueDevillers03/                         
*                                                                           
*/


#include "tri_tri_intersect.h"
#include "predicates.h"


/* some 3D macros */

#define CROSS(dest,v1,v2)                       \
               dest[0]=v1[1]*v2[2]-v1[2]*v2[1]; \
               dest[1]=v1[2]*v2[0]-v1[0]*v2[2]; \
               dest[2]=v1[0]*v2[1]-v1[1]*v2[0];

#define DOT(v1,v2) (v1[0]*v2[0]+v1[1]*v2[1]+v1[2]*v2[2])
 


#define SUB(dest,v1,v2) dest[0]=v1[0]-v2[0]; \
                        dest[1]=v1[1]-v2[1]; \
                        dest[2]=v1[2]-v2[2]; 


#define SCALAR(dest,alpha,v) dest[0] = alpha * v[0]; \
                             dest[1] = alpha * v[1]; \
                             dest[2] = alpha * v[2];



#define CHECK_MIN_MAX(p1,q1,r1,p2,q2,r2) {\
  SUB(v1,p2,q1)\
  SUB(v2,p1,q1)\
  CROSS(N1,v1,v2)\
  SUB(v1,q2,q1)\
  if (DOT(v1,N1) > 0.0f) return 0;\
  SUB(v1,p2,p1)\
  SUB(v2,r1,p1)\
  CROSS(N1,v1,v2)\
  SUB(v1,r2,p1) \
  if (DOT(v1,N1) > 0.0f) return 0;\
  else return 1; }



/* Permutation in a canonical form of T2's vertices */

#define TRI_TRI_3D(p1,q1,r1,p2,q2,r2,dp2,dq2,dr2) { \
  if (dp2 > 0.0f) { \
     if (dq2 > 0.0f) CHECK_MIN_MAX(p1,r1,q1,r2,p2,q2) \
     else if (dr2 > 0.0f) CHECK_MIN_MAX(p1,r1,q1,q2,r2,p2)\
     else CHECK_MIN_MAX(p1,q1,r1,p2,q2,r2) }\
  else if (dp2 < 0.0f) { \
    if (dq2 < 0.0f) CHECK_MIN_MAX(p1,q1,r1,r2,p2,q2)\
    else if (dr2 < 0.0f) CHECK_MIN_MAX(p1,q1,r1,q2,r2,p2)\
    else CHECK_MIN_MAX(p1,r1,q1,p2,q2,r2)\
  } else { \
    if (dq2 < 0.0f) { \
      if (dr2 >= 0.0f)  CHECK_MIN_MAX(p1,r1,q1,q2,r2,p2)\
      else CHECK_MIN_MAX(p1,q1,r1,p2,q2,r2)\
    } \
    else if (dq2 > 0.0f) { \
      if (dr2 > 0.0f) CHECK_MIN_MAX(p1,r1,q1,p2,q2,r2)\
      else  CHECK_MIN_MAX(p1,q1,r1,q2,r2,p2)\
    } \
    else  { \
      if (dr2 > 0.0f) CHECK_MIN_MAX(p1,q1,r1,r2,p2,q2)\
      else if (dr2 < 0.0f) CHECK_MIN_MAX(p1,r1,q1,r2,p2,q2)\
      else return coplanar_tri_tri3d(p1,q1,r1,p2,q2,r2,N1);\
     }}}
  


/*
*
*  Three-dimensional Triangle-Triangle Overlap Test
*
*/


int tri_tri_overlap_test_3d(double p1[3], double q1[3], double r1[3], 

          double p2[3], double q2[3], double r2[3])
{
  double dp1, dq1, dr1, dp2, dq2, dr2;
  double v1[3], v2[3];
  double N1[3], N2[3]; 
  
  /* Compute distance signs  of p1, q1 and r1 to the plane of
     triangle(p2,q2,r2) */


  SUB(v1,p2,r2)
  SUB(v2,q2,r2)
  CROSS(N2,v1,v2)

  SUB(v1,p1,r2)
  dp1 = DOT(v1,N2);
  SUB(v1,q1,r2)
  dq1 = DOT(v1,N2);
  SUB(v1,r1,r2)
  dr1 = DOT(v1,N2);
  
  if (((dp1 * dq1) > 0.0f) && ((dp1 * dr1) > 0.0f))  return 0; 

  /* Compute distance signs  of p2, q2 and r2 to the plane of
     triangle(p1,q1,r1) */

  
  SUB(v1,q1,p1)
  SUB(v2,r1,p1)
  CROSS(N1,v1,v2)

  SUB(v1,p2,r1)
  dp2 = DOT(v1,N1);
  SUB(v1,q2,r1)
  dq2 = DOT(v1,N1);
  SUB(v1,r2,r1)
  dr2 = DOT(v1,N1);
  
  if (((dp2 * dq2) > 0.0f) && ((dp2 * dr2) > 0.0f)) return 0;

  /* Permutation in a canonical form of T1's vertices */


  if (dp1 > 0.0f) {
    if (dq1 > 0.0f) TRI_TRI_3D(r1,p1,q1,p2,r2,q2,dp2,dr2,dq2)
    else if (dr1 > 0.0f) TRI_TRI_3D(q1,r1,p1,p2,r2,q2,dp2,dr2,dq2)  
    else TRI_TRI_3D(p1,q1,r1,p2,q2,r2,dp2,dq2,dr2)
  } else if (dp1 < 0.0f) {
    if (dq1 < 0.0f) TRI_TRI_3D(r1,p1,q1,p2,q2,r2,dp2,dq2,dr2)
    else if (dr1 < 0.0f) TRI_TRI_3D(q1,r1,p1,p2,q2,r2,dp2,dq2,dr2)
    else TRI_TRI_3D(p1,q1,r1,p2,r2,q2,dp2,dr2,dq2)
  } else {
    if (dq1 < 0.0f) {
      if (dr1 >= 0.0f) TRI_TRI_3D(q1,r1,p1,p2,r2,q2,dp2,dr2,dq2)
      else TRI_TRI_3D(p1,q1,r1,p2,q2,r2,dp2,dq2,dr2)
    }
    else if (dq1 > 0.0f) {
      if (dr1 > 0.0f) TRI_TRI_3D(p1,q1,r1,p2,r2,q2,dp2,dr2,dq2)
      else TRI_TRI_3D(q1,r1,p1,p2,q2,r2,dp2,dq2,dr2)
    }
    else  {
      if (dr1 > 0.0f) TRI_TRI_3D(r1,p1,q1,p2,q2,r2,dp2,dq2,dr2)
      else if (dr1 < 0.0f) TRI_TRI_3D(r1,p1,q1,p2,r2,q2,dp2,dr2,dq2)
      else return coplanar_tri_tri3d(p1,q1,r1,p2,q2,r2,N1);
    }
  }
};



int coplanar_tri_tri3d(double p1[3], double q1[3], double r1[3],
           double p2[3], double q2[3], double r2[3],
           double normal_1[3]){
  
  double P1[2],Q1[2],R1[2];
  double P2[2],Q2[2],R2[2];

  double n_x, n_y, n_z;

  n_x = ((normal_1[0]<0)?-normal_1[0]:normal_1[0]);
  n_y = ((normal_1[1]<0)?-normal_1[1]:normal_1[1]);
  n_z = ((normal_1[2]<0)?-normal_1[2]:normal_1[2]);


  /* Projection of the triangles in 3D onto 2D such that the area of
     the projection is maximized. */


  if (( n_x > n_z ) && ( n_x >= n_y )) {
    // Project onto plane YZ

      P1[0] = q1[2]; P1[1] = q1[1];
      Q1[0] = p1[2]; Q1[1] = p1[1];
      R1[0] = r1[2]; R1[1] = r1[1]; 
    
      P2[0] = q2[2]; P2[1] = q2[1];
      Q2[0] = p2[2]; Q2[1] = p2[1];
      R2[0] = r2[2]; R2[1] = r2[1]; 

  } else if (( n_y > n_z ) && ( n_y >= n_x )) {
    // Project onto plane XZ

    P1[0] = q1[0]; P1[1] = q1[2];
    Q1[0] = p1[0]; Q1[1] = p1[2];
    R1[0] = r1[0]; R1[1] = r1[2]; 
 
    P2[0] = q2[0]; P2[1] = q2[2];
    Q2[0] = p2[0]; Q2[1] = p2[2];
    R2[0] = r2[0]; R2[1] = r2[2]; 
    
  } else {
    // Project onto plane XY

    P1[0] = p1[0]; P1[1] = p1[1]; 
    Q1[0] = q1[0]; Q1[1] = q1[1]; 
    R1[0] = r1[0]; R1[1] = r1[1]; 
    
    P2[0] = p2[0]; P2[1] = p2[1]; 
    Q2[0] = q2[0]; Q2[1] = q2[1]; 
    R2[0] = r2[0]; R2[1] = r2[1]; 
  }

  return tri_tri_overlap_test_2d(P1,Q1,R1,P2,Q2,R2);
    
};



/*
*                                                                
*  Three-dimensional Triangle-Triangle Intersection              
*
*/

/*
   This macro is called when the triangles surely intersect
   It constructs the segment of intersection of the two triangles
   if they are not coplanar.
*/

// NOTE: a faster, but possibly less precise, method of computing
// point B is described here: https://github.com/erich666/jgt-code/issues/5

/* Records, when made is given, which triangle (0 or 1) and which of its edges, as its lone
   vertex and the other, made each end of the segment. */

#define SET_ENDS(ts,as,bs,tt,at,bt) \
  if (made) { \
  made[0] = ts; made[1] = as; made[2] = bs; \
  made[3] = tt; made[4] = at; made[5] = bt; }

#define CONSTRUCT_INTERSECTION(p1,q1,r1,p2,q2,r2,ip1,iq1,ir1,ip2,iq2,ir2) { \
  SUB(v1,q1,p1) \
  SUB(v2,r2,p1) \
  CROSS(N,v1,v2) \
  SUB(v,p2,p1) \
  if (DOT(v,N) > 0.0f) {\
    SUB(v1,r1,p1) \
    CROSS(N,v1,v2) \
    if (DOT(v,N) <= 0.0f) { \
      SUB(v2,q2,p1) \
      CROSS(N,v1,v2) \
      if (DOT(v,N) > 0.0f) { \
  SUB(v1,p1,p2) \
  SUB(v2,p1,r1) \
  alpha = DOT(v1,N2) / DOT(v2,N2); \
  SCALAR(v1,alpha,v2) \
  SUB(source,p1,v1) \
  SUB(v1,p2,p1) \
  SUB(v2,p2,r2) \
  alpha = DOT(v1,N1) / DOT(v2,N1); \
  SCALAR(v1,alpha,v2) \
  SUB(target,p2,v1) \
  SET_ENDS(0,ip1,ir1,1,ip2,ir2) \
  return 1; \
      } else { \
  SUB(v1,p2,p1) \
  SUB(v2,p2,q2) \
  alpha = DOT(v1,N1) / DOT(v2,N1); \
  SCALAR(v1,alpha,v2) \
  SUB(source,p2,v1) \
  SUB(v1,p2,p1) \
  SUB(v2,p2,r2) \
  alpha = DOT(v1,N1) / DOT(v2,N1); \
  SCALAR(v1,alpha,v2) \
  SUB(target,p2,v1) \
  SET_ENDS(1,ip2,iq2,1,ip2,ir2) \
  return 1; \
      } \
    } else { \
      return 0; \
    } \
  } else { \
    SUB(v2,q2,p1) \
    CROSS(N,v1,v2) \
    if (DOT(v,N) < 0.0f) { \
      return 0; \
    } else { \
      SUB(v1,r1,p1) \
      CROSS(N,v1,v2) \
      if (DOT(v,N) >= 0.0f) { \
  SUB(v1,p1,p2) \
  SUB(v2,p1,r1) \
  alpha = DOT(v1,N2) / DOT(v2,N2); \
  SCALAR(v1,alpha,v2) \
  SUB(source,p1,v1) \
  SUB(v1,p1,p2) \
  SUB(v2,p1,q1) \
  alpha = DOT(v1,N2) / DOT(v2,N2); \
  SCALAR(v1,alpha,v2) \
  SUB(target,p1,v1) \
  SET_ENDS(0,ip1,ir1,0,ip1,iq1) \
  return 1; \
      } else { \
  SUB(v1,p2,p1) \
  SUB(v2,p2,q2) \
  alpha = DOT(v1,N1) / DOT(v2,N1); \
  SCALAR(v1,alpha,v2) \
  SUB(source,p2,v1) \
  SUB(v1,p1,p2) \
  SUB(v2,p1,q1) \
  alpha = DOT(v1,N2) / DOT(v2,N2); \
  SCALAR(v1,alpha,v2) \
  SUB(target,p1,v1) \
  SET_ENDS(1,ip2,iq2,0,ip1,iq1) \
  return 1; \
      }}}} 

                

#define TRI_TRI_INTER_3D(p1,q1,r1,p2,q2,r2,ip1,iq1,ir1,ip2,iq2,ir2,dp2,dq2,dr2) { \
  if (dp2 > 0.0f) { \
     if (dq2 > 0.0f) CONSTRUCT_INTERSECTION(p1,r1,q1,r2,p2,q2,ip1,ir1,iq1,ir2,ip2,iq2) \
     else if (dr2 > 0.0f) CONSTRUCT_INTERSECTION(p1,r1,q1,q2,r2,p2,ip1,ir1,iq1,iq2,ir2,ip2)\
     else CONSTRUCT_INTERSECTION(p1,q1,r1,p2,q2,r2,ip1,iq1,ir1,ip2,iq2,ir2) }\
  else if (dp2 < 0.0f) { \
    if (dq2 < 0.0f) CONSTRUCT_INTERSECTION(p1,q1,r1,r2,p2,q2,ip1,iq1,ir1,ir2,ip2,iq2)\
    else if (dr2 < 0.0f) CONSTRUCT_INTERSECTION(p1,q1,r1,q2,r2,p2,ip1,iq1,ir1,iq2,ir2,ip2)\
    else CONSTRUCT_INTERSECTION(p1,r1,q1,p2,q2,r2,ip1,ir1,iq1,ip2,iq2,ir2)\
  } else { \
    if (dq2 < 0.0f) { \
      if (dr2 >= 0.0f)  CONSTRUCT_INTERSECTION(p1,r1,q1,q2,r2,p2,ip1,ir1,iq1,iq2,ir2,ip2)\
      else CONSTRUCT_INTERSECTION(p1,q1,r1,p2,q2,r2,ip1,iq1,ir1,ip2,iq2,ir2)\
    } \
    else if (dq2 > 0.0f) { \
      if (dr2 > 0.0f) CONSTRUCT_INTERSECTION(p1,r1,q1,p2,q2,r2,ip1,ir1,iq1,ip2,iq2,ir2)\
      else  CONSTRUCT_INTERSECTION(p1,q1,r1,q2,r2,p2,ip1,iq1,ir1,iq2,ir2,ip2)\
    } \
    else  { \
      if (dr2 > 0.0f) CONSTRUCT_INTERSECTION(p1,q1,r1,r2,p2,q2,ip1,iq1,ir1,ir2,ip2,iq2)\
      else if (dr2 < 0.0f) CONSTRUCT_INTERSECTION(p1,r1,q1,r2,p2,q2,ip1,ir1,iq1,ir2,ip2,iq2)\
      else { \
        *coplanar = 1; \
  return coplanar_tri_tri3d(p1,q1,r1,p2,q2,r2,N1);\
     } \
  }} }
  

/*
   The following version computes the segment of intersection of the
   two triangles if it exists. 
   coplanar returns whether the triangles are coplanar
   source and target are the endpoints of the line segment of intersection 
   made, when given, holds for source then target the triangle and edge that made it
*/

int tri_tri_intersection_test_3d(double p1[3], double q1[3], double r1[3], 
         double p2[3], double q2[3], double r2[3],
         int * coplanar, 
         double source[3], double target[3], int made[6] )
         
{
  double dp1, dq1, dr1, dp2, dq2, dr2;
  double v1[3], v2[3], v[3];
  double N1[3], N2[3], N[3];
  double alpha;

  // Compute distance signs  of p1, q1 and r1 
  // to the plane of triangle(p2,q2,r2)


  SUB(v1,p2,r2)
  SUB(v2,q2,r2)
  CROSS(N2,v1,v2)

  SUB(v1,p1,r2)
  dp1 = DOT(v1,N2);
  SUB(v1,q1,r2)
  dq1 = DOT(v1,N2);
  SUB(v1,r1,r2)
  dr1 = DOT(v1,N2);
  
  if (((dp1 * dq1) > 0.0f) && ((dp1 * dr1) > 0.0f))  return 0; 

  // Compute distance signs  of p2, q2 and r2 
  // to the plane of triangle(p1,q1,r1)

  
  SUB(v1,q1,p1)
  SUB(v2,r1,p1)
  CROSS(N1,v1,v2)

  SUB(v1,p2,r1)
  dp2 = DOT(v1,N1);
  SUB(v1,q2,r1)
  dq2 = DOT(v1,N1);
  SUB(v1,r2,r1)
  dr2 = DOT(v1,N1);
  
  if (((dp2 * dq2) > 0.0f) && ((dp2 * dr2) > 0.0f)) return 0;

  // Permutation in a canonical form of T1's vertices


  if (dp1 > 0.0f) {
    if (dq1 > 0.0f) TRI_TRI_INTER_3D(r1,p1,q1,p2,r2,q2,2,0,1,0,2,1,dp2,dr2,dq2)
    else if (dr1 > 0.0f) TRI_TRI_INTER_3D(q1,r1,p1,p2,r2,q2,1,2,0,0,2,1,dp2,dr2,dq2)
  
    else TRI_TRI_INTER_3D(p1,q1,r1,p2,q2,r2,0,1,2,0,1,2,dp2,dq2,dr2)
  } else if (dp1 < 0.0f) {
    if (dq1 < 0.0f) TRI_TRI_INTER_3D(r1,p1,q1,p2,q2,r2,2,0,1,0,1,2,dp2,dq2,dr2)
    else if (dr1 < 0.0f) TRI_TRI_INTER_3D(q1,r1,p1,p2,q2,r2,1,2,0,0,1,2,dp2,dq2,dr2)
    else TRI_TRI_INTER_3D(p1,q1,r1,p2,r2,q2,0,1,2,0,2,1,dp2,dr2,dq2)
  } else {
    if (dq1 < 0.0f) {
      if (dr1 >= 0.0f) TRI_TRI_INTER_3D(q1,r1,p1,p2,r2,q2,1,2,0,0,2,1,dp2,dr2,dq2)
      else TRI_TRI_INTER_3D(p1,q1,r1,p2,q2,r2,0,1,2,0,1,2,dp2,dq2,dr2)
    }
    else if (dq1 > 0.0f) {
      if (dr1 > 0.0f) TRI_TRI_INTER_3D(p1,q1,r1,p2,r2,q2,0,1,2,0,2,1,dp2,dr2,dq2)
      else TRI_TRI_INTER_3D(q1,r1,p1,p2,q2,r2,1,2,0,0,1,2,dp2,dq2,dr2)
    }
    else  {
      if (dr1 > 0.0f) TRI_TRI_INTER_3D(r1,p1,q1,p2,q2,r2,2,0,1,0,1,2,dp2,dq2,dr2)
      else if (dr1 < 0.0f) TRI_TRI_INTER_3D(r1,p1,q1,p2,r2,q2,2,0,1,0,2,1,dp2,dr2,dq2)
      else {
  // triangles are co-planar

  *coplanar = 1;
  return coplanar_tri_tri3d(p1,q1,r1,p2,q2,r2,N1);
      }
    }
  }
};


/* The sign of an exact orientation: 1, -1 or 0. */
static int orient3d_sign( double a[3], double b[3], double c[3], double d[3] )
{
  double o = orient3d( a, b, c, d );
  if ( o > 0.0 )
  {
    return 1;
  }
  if ( o < 0.0 )
  {
    return -1;
  }
  return 0;
}

/* The edge from vertex a to vertex b, or from b to a; edge k runs from vertex k to k + 1. */
static int tri_tri_edge_index( int a, int b )
{
  if ( b == ( a + 1 ) % 3 )
  {
    return a;
  }
  return b;
}

static void tri_tri_end_unknown( tri_tri_end * end )
{
  for ( int i = 0 ; i < 2 ; i++ )
  {
    end->loc[i] = TRI_TRI_UNKNOWN;
    end->index[i] = -1;
  }
}

/*
   Classifies, exactly, the point X where edge a-b of triangle tt crosses the plane of the other
   triangle.  side[t][k] is the exact side of vertex k of triangle t of the other's plane.  X is a
   vertex of tt when that vertex is on the plane, else on edge a-b.  On the other triangle, X is on
   the inner side of each edge's line, on it, or outside: orient3d( c1, a, b, c0 ) has the sign of
   X's side of edge c0-c1 times the sign of b's distance from the plane less a's, along the other's
   normal.  An edge lying in the plane, or an X outside the other triangle, is left unknown.
*/
static void tri_tri_classify_end( double * tri[2][3], int side[2][3], int tt, int a, int b, tri_tri_end * end )
{
  tri_tri_end_unknown( end );

  int to = 1 - tt;
  int sa = side[tt][a];
  int sb = side[tt][b];
  if ( ( sa == 0 && sb == 0 ) || sa * sb > 0 )
  {
    return;
  }

  int grow = sa;
  if ( sb != 0 )
  {
    grow = -sb;
  }

  int zero[3];
  int nzero = 0;
  for ( int k = 0 ; k < 3 ; k++ )
  {
    int s = grow * orient3d_sign( tri[to][ ( k + 1 ) % 3 ], tri[tt][a], tri[tt][b], tri[to][k] );
    if ( s < 0 )
    {
      return;
    }
    zero[k] = ( s == 0 );
    nzero += zero[k];
  }

  if ( nzero == 0 )
  {
    end->loc[to] = TRI_TRI_INTERIOR;
  }
  else if ( nzero == 1 )
  {
    end->loc[to] = TRI_TRI_EDGE;
    for ( int k = 0 ; k < 3 ; k++ )
    {
      if ( zero[k] )
      {
        end->index[to] = k;
      }
    }
  }
  else if ( nzero == 2 )
  {
    end->loc[to] = TRI_TRI_VERTEX;
    for ( int k = 0 ; k < 3 ; k++ )
    {
      if ( !zero[k] )
      {
        end->index[to] = ( k + 2 ) % 3;
      }
    }
  }
  else
  {
    return;
  }

  if ( sa == 0 )
  {
    end->loc[tt] = TRI_TRI_VERTEX;
    end->index[tt] = a;
  }
  else if ( sb == 0 )
  {
    end->loc[tt] = TRI_TRI_VERTEX;
    end->index[tt] = b;
  }
  else
  {
    end->loc[tt] = TRI_TRI_EDGE;
    end->index[tt] = tri_tri_edge_index( a, b );
  }
}

/* Whether ends a and b lie at the same places on both triangles. */
static int tri_tri_end_same( const tri_tri_end * a, const tri_tri_end * b )
{
  return a->loc[0] == b->loc[0] && a->index[0] == b->index[0] &&
         a->loc[1] == b->loc[1] && a->index[1] == b->index[1];
}

/* Adds end e, made by edge a-b of triangle tt, to the n distinct known ends found, keeping at most
   two and the edge that made each; returns the number of distinct known ends. */
static int tri_tri_add_end( const tri_tri_end * e, int tt, int a, int b, tri_tri_end found[2], int edge[2][3], int n )
{
  if ( e->loc[0] == TRI_TRI_UNKNOWN )
  {
    return n;
  }
  for ( int i = 0 ; i < n && i < 2 ; i++ )
  {
    if ( tri_tri_end_same( e, &found[i] ) )
    {
      return n;
    }
  }
  if ( n < 2 )
  {
    found[n] = *e;
    edge[n][0] = tt;
    edge[n][1] = a;
    edge[n][2] = b;
  }
  return n + 1;
}

/* The squared distance between where edges e0 and e1, each a triangle and two of its vertices,
   cross the other triangle's plane. */
static double tri_tri_cross_dist2( double * tri[2][3], const int e0[3], const int e1[3] )
{
  double x[2][3];
  const int * e[2] = { e0, e1 };
  for ( int i = 0 ; i < 2 ; i++ )
  {
    int tt = e[i][0];
    int to = 1 - tt;
    double * a = tri[tt][ e[i][1] ];
    double * b = tri[tt][ e[i][2] ];
    double v1[3], v2[3], n[3];
    SUB(v1,tri[to][1],tri[to][0])
    SUB(v2,tri[to][2],tri[to][0])
    CROSS(n,v1,v2)
    SUB(v1,a,tri[to][0])
    SUB(v2,b,tri[to][0])
    double da = DOT(v1,n);
    double db = DOT(v2,n);
    double s = 0.0;
    if ( da != db )
    {
      s = da / ( da - db );
    }
    for ( int d = 0 ; d < 3 ; d++ )
    {
      x[i][d] = a[d] + s * ( b[d] - a[d] );
    }
  }
  double v[3];
  SUB(v,x[0],x[1])
  return DOT(v,v);
}

void tri_tri_intersection_ends(double p1[3], double q1[3], double r1[3],
         double p2[3], double q2[3], double r2[3],
         const int made[6], tri_tri_end ends[2] )
{
  double * tri[2][3] = { { p1, q1, r1 }, { p2, q2, r2 } };
  int side[2][3];
  for ( int t = 0 ; t < 2 ; t++ )
  {
    for ( int k = 0 ; k < 3 ; k++ )
    {
      side[t][k] = orient3d_sign( tri[1 - t][0], tri[1 - t][1], tri[1 - t][2], tri[t][k] );
    }
  }

  tri_tri_end_unknown( &ends[0] );
  tri_tri_end_unknown( &ends[1] );

  /* The ends are the distinct places where an edge of either triangle crosses the other's plane
     within it; there are at most two.  The edges that made source and target are tried first, then,
     unless they gave two, every edge, so the places found do not depend on the order of the
     vertices or of the triangles. */
  tri_tri_end bymade[2];
  tri_tri_end found[2];
  int edge[2][3];
  int n = 0;
  for ( int i = 0 ; i < 2 ; i++ )
  {
    tri_tri_classify_end( tri, side, made[3 * i], made[3 * i + 1], made[3 * i + 2], &bymade[i] );
    n = tri_tri_add_end( &bymade[i], made[3 * i], made[3 * i + 1], made[3 * i + 2], found, edge, n );
  }
  for ( int t = 0 ; t < 2 && n < 2 ; t++ )
  {
    for ( int k = 0 ; k < 3 ; k++ )
    {
      tri_tri_end e;
      tri_tri_classify_end( tri, side, t, k, ( k + 1 ) % 3, &e );
      n = tri_tri_add_end( &e, t, k, ( k + 1 ) % 3, found, edge, n );
    }
  }

  if ( n == 1 )
  {
    ends[0] = found[0];
    ends[1] = found[0];
  }
  else if ( n == 2 )
  {
    /* Source takes the end its own edge made, else the one nearer the crossing of that edge. */
    int first = 0;
    if ( bymade[0].loc[0] != TRI_TRI_UNKNOWN )
    {
      if ( tri_tri_end_same( &bymade[0], &found[1] ) )
      {
        first = 1;
      }
    }
    else if ( bymade[1].loc[0] != TRI_TRI_UNKNOWN )
    {
      if ( tri_tri_end_same( &bymade[1], &found[0] ) )
      {
        first = 1;
      }
    }
    else if ( tri_tri_cross_dist2( tri, made, edge[1] ) < tri_tri_cross_dist2( tri, made, edge[0] ) )
    {
      first = 1;
    }
    ends[0] = found[first];
    ends[1] = found[1 - first];
  }
}

int tri_tri_intersection_test_3d(double p1[3], double q1[3], double r1[3], 
         double p2[3], double q2[3], double r2[3],
         int * coplanar, 
         double source[3], double target[3],
         tri_tri_end ends[2] )
{
  int made[6];
  int iflag = tri_tri_intersection_test_3d( p1, q1, r1, p2, q2, r2, coplanar, source, target, made );

  if ( !iflag || *coplanar )
  {
    tri_tri_end_unknown( &ends[0] );
    tri_tri_end_unknown( &ends[1] );
    return iflag;
  }

  tri_tri_intersection_ends( p1, q1, r1, p2, q2, r2, made, ends );
  return iflag;
}





/*
*
*  Two dimensional Triangle-Triangle Overlap Test    
*
*/


/* some 2D macros */

#define ORIENT_2D(a, b, c)  ((a[0]-c[0])*(b[1]-c[1])-(a[1]-c[1])*(b[0]-c[0]))


#define INTERSECTION_TEST_VERTEX(P1, Q1, R1, P2, Q2, R2) {\
  if (ORIENT_2D(R2,P2,Q1) >= 0.0f)\
    if (ORIENT_2D(R2,Q2,Q1) <= 0.0f)\
      if (ORIENT_2D(P1,P2,Q1) > 0.0f) {\
  if (ORIENT_2D(P1,Q2,Q1) <= 0.0f) return 1; \
  else return 0;} else {\
  if (ORIENT_2D(P1,P2,R1) >= 0.0f)\
    if (ORIENT_2D(Q1,R1,P2) >= 0.0f) return 1; \
    else return 0;\
  else return 0;}\
    else \
      if (ORIENT_2D(P1,Q2,Q1) <= 0.0f)\
  if (ORIENT_2D(R2,Q2,R1) <= 0.0f)\
    if (ORIENT_2D(Q1,R1,Q2) >= 0.0f) return 1; \
    else return 0;\
  else return 0;\
      else return 0;\
  else\
    if (ORIENT_2D(R2,P2,R1) >= 0.0f) \
      if (ORIENT_2D(Q1,R1,R2) >= 0.0f)\
  if (ORIENT_2D(P1,P2,R1) >= 0.0f) return 1;\
  else return 0;\
      else \
  if (ORIENT_2D(Q1,R1,Q2) >= 0.0f) {\
    if (ORIENT_2D(R2,R1,Q2) >= 0.0f) return 1; \
    else return 0; }\
  else return 0; \
    else  return 0; \
 };



#define INTERSECTION_TEST_EDGE(P1, Q1, R1, P2, Q2, R2) { \
  if (ORIENT_2D(R2,P2,Q1) >= 0.0f) {\
    if (ORIENT_2D(P1,P2,Q1) >= 0.0f) { \
        if (ORIENT_2D(P1,Q1,R2) >= 0.0f) return 1; \
        else return 0;} else { \
      if (ORIENT_2D(Q1,R1,P2) >= 0.0f){ \
  if (ORIENT_2D(R1,P1,P2) >= 0.0f) return 1; else return 0;} \
      else return 0; } \
  } else {\
    if (ORIENT_2D(R2,P2,R1) >= 0.0f) {\
      if (ORIENT_2D(P1,P2,R1) >= 0.0f) {\
  if (ORIENT_2D(P1,R1,R2) >= 0.0f) return 1;  \
  else {\
    if (ORIENT_2D(Q1,R1,R2) >= 0.0f) return 1; else return 0;}}\
      else  return 0; }\
    else return 0; }}



int ccw_tri_tri_intersection_2d(double p1[2], double q1[2], double r1[2], 
        double p2[2], double q2[2], double r2[2]) {
  if ( ORIENT_2D(p2,q2,p1) >= 0.0f ) {
    if ( ORIENT_2D(q2,r2,p1) >= 0.0f ) {
      if ( ORIENT_2D(r2,p2,p1) >= 0.0f ) return 1;
      else INTERSECTION_TEST_EDGE(p1,q1,r1,p2,q2,r2)
    } else {  
      if ( ORIENT_2D(r2,p2,p1) >= 0.0f ) 
  INTERSECTION_TEST_EDGE(p1,q1,r1,r2,p2,q2)
      else INTERSECTION_TEST_VERTEX(p1,q1,r1,p2,q2,r2)}}
  else {
    if ( ORIENT_2D(q2,r2,p1) >= 0.0f ) {
      if ( ORIENT_2D(r2,p2,p1) >= 0.0f ) 
  INTERSECTION_TEST_EDGE(p1,q1,r1,q2,r2,p2)
      else  INTERSECTION_TEST_VERTEX(p1,q1,r1,q2,r2,p2)}
    else INTERSECTION_TEST_VERTEX(p1,q1,r1,r2,p2,q2)}
};


int tri_tri_overlap_test_2d(double p1[2], double q1[2], double r1[2], 
          double p2[2], double q2[2], double r2[2]) {
  if ( ORIENT_2D(p1,q1,r1) < 0.0f )
    if ( ORIENT_2D(p2,q2,r2) < 0.0f )
      return ccw_tri_tri_intersection_2d(p1,r1,q1,p2,r2,q2);
    else
      return ccw_tri_tri_intersection_2d(p1,r1,q1,p2,q2,r2);
  else
    if ( ORIENT_2D(p2,q2,r2) < 0.0f )
      return ccw_tri_tri_intersection_2d(p1,q1,r1,p2,r2,q2);
    else
      return ccw_tri_tri_intersection_2d(p1,q1,r1,p2,q2,r2);

};
