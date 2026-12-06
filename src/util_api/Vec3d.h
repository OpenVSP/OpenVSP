//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//******************************************************************************
//
//   3D Point Double Class
//
//   J.R. Gloudemans - 7/7/93
//******************************************************************************

#ifndef VSPVEC3D_H
#define VSPVEC3D_H



namespace Eigen
{
    template < typename _Scalar, int _Rows, int _Cols, int _Options, int _MaxRows, int _MaxCols >
    class Matrix;
}

typedef Eigen::Matrix< double, 1, 3, 0x1, 1, 3 > threed_point_type;


#include <iostream>
#include <vector>
#include <cstdlib>
#include <string>

class vec2d;

class vec3d;
class Matrix4d;

//==== Forward declare to get around MS Compiler bug ====//
/*!
	\ingroup vec3d
*/
  /*!
    Addition operator for two vec3d objects, performed by the addition of each corresponding component
    \forcpponly
    \code{.cpp}
    vec3d a(), b();                                // Default Constructor

    a.set_xyz( 1.0, 2.0, 3.0 );
    b.set_xyz( 4.0, 5.0, 6.0 );

    vec3d c = a + b;

    Print( "a + b = ", false );

    Print( c );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    a = vec3d()                                # Default Constructor
    b = vec3d()

    a.set_xyz( 1.0, 2.0, 3.0 )
    b.set_xyz( 4.0, 5.0, 6.0 )

    c = a + b

    print( "a + b = ", False )

    print( c )
    \endcode
    \endPythonOnly
  */

vec3d operator+( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
  /*!
    Subtraction operator for two vec3d objects, performed by the subtraction of each corresponding component
    \forcpponly
    \code{.cpp}
    vec3d a(), b();                                // Default Constructor

    a.set_xyz( 1.0, 2.0, 3.0 );
    b.set_xyz( 4.0, 5.0, 6.0 );

    vec3d c = a - b;

    Print( "a - b = ", false );

    Print( c );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    a = vec3d()                                # Default Constructor
    b = vec3d()

    a.set_xyz( 1.0, 2.0, 3.0 )
    b.set_xyz( 4.0, 5.0, 6.0 )

    c = a - b

    print( "a - b = ", False )

    print( c )
    \endcode
    \endPythonOnly
  */

vec3d operator-( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
  /*!
    Scalar multiplication operator for a vec3d, performed by the multiplication of each vec3d component and the scalar
    \forcpponly
    \code{.cpp}
    vec3d a();                                // Default Constructor

    a.set_xyz( 1.0, 2.0, 3.0 );

    double b = 1.5;

    vec3d c = a * b;

    Print( "a * b = ", false );

    Print( c );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    a = vec3d()                                # Default Constructor

    a.set_xyz( 1.0, 2.0, 3.0 )

    b = 1.5

    c = a * b

    print( "a * b = ", False )

    print( c )
    \endcode
    \endPythonOnly
  */

vec3d operator*( const vec3d& a, double b );

/*!
	\ingroup vec3d
*/
  /*!
    Scalar multiplication operator for a vec3d, performed by the multiplication of each vec3d component and the scalar
    \forcpponly
    \code{.cpp}
    vec3d a();                                // Default Constructor

    a.set_xyz( 1.0, 2.0, 3.0 );

    double b = 1.5;

    vec3d c = a * b;

    Print( "a * b = ", false );

    Print( c );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    a = vec3d()                                # Default Constructor

    a.set_xyz( 1.0, 2.0, 3.0 )

    b = 1.5

    c = a * b

    print( "a * b = ", False )

    print( c )
    \endcode
    \endPythonOnly
  */

vec3d operator*( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
  /*!
    Scalar division operator for a vec3d, performed by the division of of each vec3d component by the scalar
    \forcpponly
    \code{.cpp}
    vec3d a();                                // Default Constructor

    a.set_xyz( 1.0, 2.0, 3.0 );

    double b = 1.5;

    vec3d c = a / b;

    Print( "a / b = ", false );

    Print( c );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    a = vec3d()                                # Default Constructor

    a.set_xyz( 1.0, 2.0, 3.0 )

    b = 1.5

    c = a / b

    print( "a / b = ", False )

    print( c )
    \endcode
    \endPythonOnly
  */

vec3d operator/( const vec3d& a, double b );


/*!
    \ingroup vec3d
*/
/*!
    vec3d is typically used to describe coordinate points and vectors in 3D space.
    All 3 elements in the vector are of type double.
*/
class vec3d
{
private:


public:
    double v[3];

    vec3d();           // vec3d x or new vec3d

    // The copy constructor, copy assignment operator, and destructor are intentionally left implicit.
    // This keeps vec3d trivially copyable, so vector<vec3d> copies can use the memmove fast path
    // instead of calling an out-of-line function per element.
#ifdef SWIG
    vec3d( const vec3d& a ); // vec3d x = y -- implicit in C++, declared so SWIG wraps it for the bindings.
#endif

    vec3d( double xx, double yy, double zz );

    vec3d( const threed_point_type &a );

    vec3d( const double a[3] );
    vec3d( const float a[3] );
    vec3d( const std::vector<double> &a );

    vec3d& operator=( const vec2d& a );
    vec3d& operator=( double a );      // x = 35.
    vec3d& operator=( const threed_point_type &a );

    double& operator [] ( int i )
    {
        return v[i];
    }
    const double& operator [] ( int i ) const
    {
        return v[i];
    }

    vec2d as_vec2d_xy();

    // Set Point Values
  /*!
    Set all three elements of the vec3d vector
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    a.set_xyz( 2.0, 4.0, 6.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    a.set_xyz( 2.0, 4.0, 6.0 )
    \endcode
    \endPythonOnly
    \param [in] xx New X value
    \param [in] yy New Y value
    \param [in] zz New Z value
    \return Updated vec3d
  */

    vec3d& set_xyz( double xx, double yy, double zz );

/*!
    \ingroup vec3d
*/
/*!
    Set all three coordinates from a vector of three doubles.
    \beginPythonOnly
    \code{.py}
    a = vec3d()

    a.set_vec( [ 1.0, 2.0, 3.0 ] )

    assert abs( a.x() - 1.0 ) < 1e-12, "set_vec did not set x"

    assert abs( a.z() - 3.0 ) < 1e-12, "set_vec did not set z"
    \endcode
    \endPythonOnly
    \sa set_xyz
    \param [in] a vector<double> Three coordinates, X, Y and Z
    \return vec3d Updated vec3d
*/

    vec3d& set_vec( const std::vector<double> &a );
/*!
    \internal
    Set the coordinates from a raw double[3] or float[3].  set_vec and set_xyz are the ones to use
    from a script.
*/
/*!
    \internal
    Set the coordinates from a raw double[3] or float[3].  The bindings cannot carry a C array;
    set_vec and set_xyz are the ones to use from a script.
*/
    vec3d& set_arr( const double a[] );
    vec3d& set_arr( const float a[] );
  /*!
    Set the X coordinate (index 0) of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    a.set_x( 2.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    a.set_x( 2.0 )
    \endcode
    \endPythonOnly
    \param [in] xx New X value
    \return Updated vec3d
  */

    vec3d& set_x( double xx );

  /*!
    Set the Y coordinate (index 1) of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    a.set_y( 4.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    a.set_y( 4.0 )
    \endcode
    \endPythonOnly
    \param [in] yy New Y value
    \return Updated vec3d
  */

    vec3d& set_y( double yy );

  /*!
    Set the z coordinate (index 2) of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    a.set_z( 6.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    a.set_z( 6.0 )
    \endcode
    \endPythonOnly
    \param [in] zz in double new z value
    \return vec3d result
  */

    vec3d& set_z( double zz );


/*!
    \ingroup vec3d
*/
/*!
    Set this vec3d to another reflected about the YZ plane, negating X.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    b = vec3d()

    b.set_refx( a )

    assert abs( b.x() + 1.0 ) < 1e-12, "set_refx did not negate x"

    assert abs( b.y() - 2.0 ) < 1e-12, "set_refx disturbed y"
    \endcode
    \endPythonOnly
    \sa set_refy, set_refz, reflect_yz
    \param [in] a vec3d Point to reflect
    \return vec3d Updated vec3d
*/

    vec3d& set_refx( const vec3d &a );
/*!
    \ingroup vec3d
*/
/*!
    Set this vec3d to another reflected about the XZ plane, negating Y.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    b = vec3d()

    b.set_refy( a )

    assert abs( b.y() + 2.0 ) < 1e-12, "set_refy did not negate y"

    assert abs( b.x() - 1.0 ) < 1e-12, "set_refy disturbed x"
    \endcode
    \endPythonOnly
    \sa set_refx, set_refz, reflect_xz
    \param [in] a vec3d Point to reflect
    \return vec3d Updated vec3d
*/

    vec3d& set_refy( const vec3d &a );
/*!
    \ingroup vec3d
*/
/*!
    Set this vec3d to another reflected about the XY plane, negating Z.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    b = vec3d()

    b.set_refz( a )

    assert abs( b.z() + 3.0 ) < 1e-12, "set_refz did not negate z"

    assert abs( b.x() - 1.0 ) < 1e-12, "set_refz disturbed x"
    \endcode
    \endPythonOnly
    \sa set_refx, set_refy, reflect_xy
    \param [in] a vec3d Point to reflect
    \return vec3d Updated vec3d
*/

    vec3d& set_refz( const vec3d &a );

    // Get Point Values
/*!
    \internal
    Copy the coordinates into a raw array or an Eigen point.  Of no use from a script, which should
    use x(), y() and z().
*/
    void get_pnt( double pnt[3] ) const
    {
        pnt[0] = v[0];
        pnt[1] = v[1];
        pnt[2] = v[2];
    }
    void get_pnt( float  pnt[3] ) const
    {
        pnt[0] = ( float )v[0];
        pnt[1] = ( float )v[1];
        pnt[2] = ( float )v[2];
    }
    void get_pnt( threed_point_type &pnt ) const;

  /*!
    Get the X coordinate (index 0) of the vec3d
    \forcpponly
    \code{.cpp}
    vec3d a();                                // Default Constructor

    a.set_xyz( 2.0, 4.0, 6.0 );

    if ( abs( a.x() - 2.0 ) > 1e-12 )                    { Print( "ERROR: x" ); __failure++; }

    if ( abs( a[0] - 2.0 ) > 1e-12 )                     { Print( "ERROR: x" ); __failure++; }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    a = vec3d()                                # Default Constructor

    a.set_xyz( 2.0, 4.0, 6.0 )

    assert abs( a.x() - 2.0 ) < 1e-12, "x did not return the coordinate"

    assert abs( a[0] - 2.0 ) < 1e-12, "indexing disagrees with x()"
    \endcode
    \endPythonOnly
    \return X value
  */

    double x() const

    {
        return( v[0] );
    }
  /*!
    Get the Y coordinate (index 1) of the vec3d
    \forcpponly
    \code{.cpp}
    vec3d a();                                // Default Constructor

    a.set_xyz( 2.0, 4.0, 6.0 );

    if ( abs( a.y() - 4.0 ) > 1e-12 )                    { Print( "ERROR: y" ); __failure++; }

    if ( abs( a[1] - 4.0 ) > 1e-12 )                     { Print( "ERROR: y" ); __failure++; }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    a = vec3d()                                # Default Constructor

    a.set_xyz( 2.0, 4.0, 6.0 )

    assert abs( a.y() - 4.0 ) < 1e-12, "y did not return the coordinate"

    assert abs( a[1] - 4.0 ) < 1e-12, "indexing disagrees with y()"
    \endcode
    \endPythonOnly
    \return Y value
  */

    double y() const

    {
        return( v[1] );
    }
  /*!
    Get the Z coordinate (index 2) of the vec3d
    \forcpponly
    \code{.cpp}
    vec3d a();                                // Default Constructor

    a.set_xyz( 2.0, 4.0, 6.0 );

    if ( abs( a.z() - 6.0 ) > 1e-12 )                    { Print( "ERROR: z" ); __failure++; }

    if ( abs( a[2] - 6.0 ) > 1e-12 )                     { Print( "ERROR: z" ); __failure++; }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    a = vec3d()                                # Default Constructor

    a.set_xyz( 2.0, 4.0, 6.0 )

    assert abs( a.z() - 6.0 ) < 1e-12, "z did not return the coordinate"

    assert abs( a[2] - 6.0 ) < 1e-12, "indexing disagrees with z()"
    \endcode
    \endPythonOnly
    \return Z value
  */

    double z() const

    {
        return( v[2] );
    }

    double* data()
    {
        return( v );
    }

    void Transform( const Matrix4d &m );
/*!
    \internal
    Does nothing.  vec3d and BndBox both carry an empty FlipNormal so generic code can call it on
    either without caring which it has; there is no normal to flip on a point.
*/
    void FlipNormal()                          {};

    // Rotate About Axis --> Change Internal Values
  /*!
    Rotate the vec3d about the X axis. 
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor
    float PI = 3.14;

    a.set_xyz( 1.0, 0.0, 0.0 );

    a.rotate_x( 0.5 * PI );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    import math
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    PI = 3.14

    a.set_xyz( 1.0, 0.0, 0.0 )

    a.rotate_x( 0.5 * PI )
    \endcode
    \endPythonOnly
    \param [in] theta double Rotation angle in radians
  */

    void rotate_x( double theta );

  /*!
    Rotate the vec3d about the Y axis. 
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor
    float PI = 3.14;

    a.set_xyz( 1.0, 0.0, 0.0 );

    a.rotate_y( 0.5 * PI );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    import math
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    PI = 3.14

    a.set_xyz( 1.0, 0.0, 0.0 )

    a.rotate_y( 0.5 * PI )
    \endcode
    \endPythonOnly
    \param [in] theta double Rotation angle in radians
  */

    void rotate_y( double theta );

  /*!
    Rotate the vec3d about the Z axis.
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor
    float PI = 3.14;

    a.set_xyz( 1.0, 0.0, 0.0 );

    a.rotate_z( 0.5 * PI );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    import math
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    PI = 3.14

    a.set_xyz( 1.0, 0.0, 0.0 )

    a.rotate_z( 0.5 * PI )
    \endcode
    \endPythonOnly
    \param [in] theta double Rotation angle in radians
  */

    void rotate_z( double theta );

    // Scale Up Single Coord  --> Change Internal Values
/*!
    Scale the X coordinate of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    //===== Test Scale ====//
    a.set_xyz( 2.0, 2.0, 2.0 );

    a.scale_x( 2.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    #===== Test Scale ====
    a.set_xyz( 2.0, 2.0, 2.0 )

    a.scale_x( 2.0 )
    \endcode
    \endPythonOnly
    \param [in] scale Scaling factor for the X value
*/

    void scale_x( double scale )

    {
        v[0] *= scale;
    };
/*!
    Scale the Y coordinate of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    //===== Test Scale ====//
    a.set_xyz( 2.0, 2.0, 2.0 );

    a.scale_y( 2.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    #===== Test Scale ====
    a.set_xyz( 2.0, 2.0, 2.0 )

    a.scale_y( 2.0 )
    \endcode
    \endPythonOnly
    \param [in] scale Scaling factor for the Y value
*/

    void scale_y( double scale )

    {
        v[1] *= scale;
    };
/*!
    Scale the Z coordinate of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    //===== Test Scale ====//
    a.set_xyz( 2.0, 2.0, 2.0 );

    a.scale_z( 2.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    #===== Test Scale ====
    a.set_xyz( 2.0, 2.0, 2.0 )

    a.scale_z( 2.0 )
    \endcode
    \endPythonOnly
    \param [in] scale Scaling factor for the Z value
*/

    void scale_z( double scale )

    {
        v[2] *= scale;
    };

/*!
    Offset the X coordinate of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    //===== Test Offset ====//
    a.set_xyz( 2.0, 2.0, 2.0 );

    a.offset_x( 10.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    #===== Test Offset ====
    a.set_xyz( 2.0, 2.0, 2.0 )

    a.offset_x( 10.0 )
    \endcode
    \endPythonOnly
    \param [in] offset Offset for the X value
*/

    void offset_x( double offset )

    {
        v[0] += offset;
    };
/*!
    Offset the Y coordinate of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    //===== Test Offset ====//
    a.set_xyz( 2.0, 2.0, 2.0 );

    a.offset_y( 10.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    #===== Test Offset ====
    a.set_xyz( 2.0, 2.0, 2.0 )

    a.offset_y( 10.0 )
    \endcode
    \endPythonOnly
    \param [in] offset Offset for the Y value
*/

    void offset_y( double offset )

    {
        v[1] += offset;
    };
/*!
    Offset the Z coordinate of the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    //===== Test Offset ====//
    a.set_xyz( 2.0, 2.0, 2.0 );

    a.offset_z( 10.0 );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    #===== Test Offset ====
    a.set_xyz( 2.0, 2.0, 2.0 )

    a.offset_z( 10.0 )
    \endcode
    \endPythonOnly
    \param [in] offset Offset for the Z value
*/

    void offset_z( double offset )

    {
        v[2] += offset;
    };
/*!
    \ingroup vec3d
*/
/*!
    Offset one coordinate, chosen by index: 0 for X, 1 for Y, 2 for Z.  The indexed counterpart of
    offset_x, offset_y and offset_z.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    a.offset_i( 0.5, 1 )

    assert abs( a.y() - 2.5 ) < 1e-12, "offset_i did not offset the Y coordinate"

    assert abs( a.x() - 1.0 ) < 1e-12, "offset_i disturbed a coordinate it should not have"

    \endcode
    \endPythonOnly
    \sa offset_x, offset_y, offset_z
    \param [in] offset double Amount to offset by
    \param [in] idir int Coordinate index, 0 for X, 1 for Y, 2 for Z
*/

    void offset_i( double offset, int idir )
    {
        v[idir] += offset;
    };

/*!
    Reflect the vec3d across the XY plane
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b();                                // Default Constructor

    //===== Test Reflect ====//
    a.set_xyz( 1.0, 2.0, 3.0 );

    b = a.reflect_xy();
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()

    #===== Test Reflect ====
    a.set_xyz( 1.0, 2.0, 3.0 )

    b = a.reflect_xy()
    \endcode
    \endPythonOnly
    \return Reflected vec3d
*/

    vec3d reflect_xy() const

    {
        return( vec3d( v[0],  v[1], -v[2] ) );
    }
/*!
    Reflect the vec3d across the XZ plane
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b();                                // Default Constructor

    //===== Test Reflect ====//
    a.set_xyz( 1.0, 2.0, 3.0 );

    b = a.reflect_xz();
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()

    #===== Test Reflect ====
    a.set_xyz( 1.0, 2.0, 3.0 )

    b = a.reflect_xz()
    \endcode
    \endPythonOnly
    \return Reflected vec3d
*/

    vec3d reflect_xz() const

    {
        return( vec3d( v[0], -v[1],  v[2] ) );
    }
/*!
    Reflect the vec3d across the YZ plane
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b();                                // Default Constructor

    //===== Test Reflect ====//
    a.set_xyz( 1.0, 2.0, 3.0 );

    b = a.reflect_yz();
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()

    #===== Test Reflect ====
    a.set_xyz( 1.0, 2.0, 3.0 )

    b = a.reflect_yz()
    \endcode
    \endPythonOnly
    \return Reflected vec3d
*/

    vec3d reflect_yz() const

    {
        return( vec3d( -v[0],  v[1],  v[2] ) );
    }

    vec3d swap_xy() const
    {
        return( vec3d( v[1],  v[0],  v[2] ) );
    }
    vec3d swap_xz() const
    {
        return( vec3d( v[2],  v[1],  v[0] ) );
    }
    vec3d swap_yz() const
    {
        return( vec3d( v[0],  v[2],  v[1] ) );
    }

    // x = a + b, x = a - b, a*scale, a/scale
    friend vec3d operator+( const vec3d& a, const vec3d& b );
    friend vec3d operator-( const vec3d& a, const vec3d& b );
    friend vec3d operator*( const vec3d& a, double b );
    friend vec3d operator*( double b, const vec3d& a );
    friend vec3d operator*( const vec3d& a, const vec3d& b );
    friend vec3d operator/( const vec3d& a, double b );
    vec3d& operator+=( const vec3d& b );
    vec3d& operator-=( const vec3d& b );
    vec3d& operator*=( double b );
    vec3d& operator+=( double b[] );
    vec3d& operator-=( double b[] );
    vec3d& operator+=( float b[] );
    vec3d& operator-=( float b[] );

    friend vec3d operator-( const vec3d & in );

    friend bool operator==( const vec3d &a, const vec3d& b );
    friend bool operator!=( const vec3d &a, const vec3d& b );

    // cout << a
//    friend ostream& operator<< (ostream& out, const vec3d& a);

    friend double dist( const vec3d& a, const vec3d& b );
    friend double dist_squared( const vec3d& a, const vec3d& b );

/*!
    Get the magnitude of a vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a();                                // Default Constructor

    //==== Test Mag ====//
    a.set_xyz( 1.0, 2.0, 3.0 );

    if ( abs( a.mag() - sqrt( 14 ) ) > 1e-6 )                        { Print( "---> Error: Vec3d Mag " ); }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    import math
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor

    #==== Test Mag ====
    a.set_xyz( 1.0, 2.0, 3.0 )

    assert not ( abs( a.mag() - math.sqrt( 14 ) ) > 1e-6 ), "Vec3d Mag"
    \endcode
    \endPythonOnly
    \return Magnitude
*/

    double mag() const;                // x = a.mag()

/*!
    \ingroup vec3d
*/
/*!
    Get the square of the magnitude.  Cheaper than mag, which has to take a square root, and enough on its own when magnitudes are only being compared.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    assert abs( a.magsq() - 14.0 ) < 1e-12, "magsq did not return the squared magnitude"
    \endcode
    \endPythonOnly
    \sa mag
    \return double Squared magnitude
*/

    double magsq() const;

/*!
    Normalize the vec3d
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b(), c();                                // Default Constructor

    //==== Test Cross ====//
    a.set_xyz( 4.0, 0.0, 0.0 );
    b.set_xyz( 0.0, 3.0, 0.0 );

    c = cross( a, b );

    c.normalize();
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()
    c = vec3d()

    #==== Test Cross ====
    a.set_xyz( 4.0, 0.0, 0.0 )
    b.set_xyz( 0.0, 3.0, 0.0 )

    c = cross( a, b )

    c.normalize()
    \endcode
    \endPythonOnly
*/

    void normalize();           // a.normalize()


/*!
    \ingroup vec3d
*/
/*!
    Get the index of the largest coordinate: 0 for X, 1 for Y, 2 for Z.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 5.0, 3.0 )

    assert a.major_comp() == 1, "major_comp did not find the largest coordinate"
    \endcode
    \endPythonOnly
    \sa minor_comp
    \return int Index of the largest coordinate
*/

    int major_comp() const;
/*!
    \ingroup vec3d
*/
/*!
    Get the index of the smallest coordinate: 0 for X, 1 for Y, 2 for Z.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 5.0, 3.0 )

    assert a.minor_comp() == 0, "minor_comp did not find the smallest coordinate"
    \endcode
    \endPythonOnly
    \sa major_comp
    \return int Index of the smallest coordinate
*/

    int minor_comp() const;

/*!
    \ingroup vec3d
*/
/*!
    Test whether any coordinate is NaN.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    assert not a.isnan(), "isnan reported a NaN in an ordinary point"
    \endcode
    \endPythonOnly
    \sa isinf, isfinite
    \return bool True if any coordinate is NaN
*/

    bool isnan() const;
/*!
    \ingroup vec3d
*/
/*!
    Test whether any coordinate is infinite.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    assert not a.isinf(), "isinf reported an infinity in an ordinary point"
    \endcode
    \endPythonOnly
    \sa isnan, isfinite
    \return bool True if any coordinate is infinite
*/

    bool isinf() const;
/*!
    \ingroup vec3d
*/
/*!
    Test whether every coordinate is finite -- neither infinite nor NaN.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    assert a.isfinite(), "isfinite rejected an ordinary point"
    \endcode
    \endPythonOnly
    \sa isnan, isinf
    \return bool True if all three coordinates are finite
*/

    bool isfinite() const;

/*!
    \ingroup vec3d
*/
/*!
    Print the vec3d to stdout, for debugging.  Writes to the console rather than returning anything, so there is nothing for an example to check.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    a.print( "a" )

    assert abs( a.x() - 1.0 ) < 1e-12, "print changed the point"
    \endcode
    \endPythonOnly
    \param [in] label string Label to print in front of the coordinates
*/

    void print( const char* label = "" ) const;

    friend double dot( const vec3d& a, const vec3d& b ); // x = dot(a,b)
    friend vec3d cross( const vec3d& a, const vec3d& b ); // a = cross(b,c)
    friend double angle( const vec3d& a, const vec3d& b );
    friend double signed_angle( const vec3d& a, const vec3d& b, const vec3d& ref );
    friend double cos_angle( const vec3d& a, const vec3d& b );
    friend double radius_of_circle( const vec3d& p1, const vec3d& p2, const vec3d& p3 );
    friend void center_of_circle( const vec3d& p1, const vec3d& p2, const vec3d& p3, vec3d& center );
    friend bool triangle_plane_intersect_test( const vec3d& org, const vec3d& norm, const vec3d& p1, const vec3d& p2, const vec3d& p3 );
    friend double triangle_plane_minimum_dist( const vec3d& org, const vec3d& norm, const vec3d& p1, const vec3d& p2, const vec3d& p3, vec3d &pa, vec3d &pb );
    friend double triangle_plane_maximum_dist( const vec3d& org, const vec3d& norm, const vec3d& p1, const vec3d& p2, const vec3d& p3, vec3d &pa, vec3d &pb );
    friend bool plane_plane_intersection( const vec3d &p0, const vec3d &n0, const vec3d &p1, const vec3d &n1, vec3d &p, vec3d &v );
    friend double angle_pnt_2_plane( const vec3d& ptplane, vec3d norm, const vec3d& ptaxis, vec3d axis, const vec3d &pt, int ccw, vec3d &prot );
    friend void angle_pnt_2_plane( const vec3d& ptplane, vec3d norm, const vec3d& ptaxis, vec3d axis, const vec3d &pt, int ccw, vec3d &prot1, vec3d &prot2, double &theta1, double &theta2 );
    friend double signed_dist_pnt_2_plane( const vec3d& org, const vec3d& norm, const vec3d& pnt );
    friend double dist_pnt_2_plane( const vec3d& org, const vec3d& norm, const vec3d& pnt );
    friend double dist_pnt_2_line( const vec3d& line_pt1, const vec3d& line_pt2, const vec3d& pnt );
    friend double dist_pnt_2_ray( const vec3d& line_pt1, const vec3d& dir_unit_vec, const vec3d& pnt );
//   friend double dist_pnt_2_line_seg( vec3d& line_pt1,  vec3d& line_pt2,  vec3d& pnt);
    friend vec3d proj_u_on_v( const vec3d& u, const vec3d& v );
    friend vec3d proj_pnt_on_line_seg( const vec3d& line_pt1, const vec3d& line_pt2, const vec3d& pnt );
    friend vec3d proj_pnt_on_ray( const vec3d& line_pt1, const vec3d& line_dir, const vec3d& pnt );
    friend vec3d proj_pnt_on_ray( const vec3d& line_pt1, const vec3d& line_dir, const vec3d& pnt, double &t );
    friend vec3d proj_pnt_on_line( const vec3d& line_pt1, const vec3d& line_pt2, const vec3d& pnt );
    friend vec3d proj_pnt_to_plane( const vec3d& org, const vec3d& plane_ln1, const vec3d& plane_ln2, const vec3d& pnt );
    friend vec3d proj_vec_to_plane( const vec3d& vec, const vec3d& norm );
    friend int tri_seg_intersect( const vec3d& A, const vec3d& B, const vec3d& C, const vec3d& D, const vec3d& E,
                                  double& u, double& w, double& t );
    friend int tri_ray_intersect( const vec3d& A, const vec3d& B, const vec3d& C, const vec3d& D, const vec3d& E,
                                  double& u, double& w, double& t );
    friend int plane_ray_intersect( const vec3d& A, const vec3d& B, const vec3d& C, const vec3d& D, const vec3d& E, double& t );
    friend int plane_ray_intersect( const vec3d& orig, const vec3d& norm, const vec3d& D, const vec3d& E, double& t );
    friend int ray_ray_intersect( const vec3d& A, const vec3d& B, const vec3d& C, const vec3d& D, vec3d& int_pnt1, vec3d& int_pnt2 );
    friend double tetra_volume( const vec3d& A, const vec3d& B, const vec3d& C );
    friend double area( const vec3d& A, const vec3d& B, const vec3d& C );
    friend double poly_area( const std::vector< vec3d > & pnt_vec );
    friend double dist3D_Segment_to_Segment( const vec3d& S1P0, const vec3d& S1P1, const vec3d& S2P0, const vec3d& S2P1 );
    friend double dist3D_Segment_to_Segment( const vec3d& S1P0, const vec3d& S1P1, const vec3d& S2P0, const vec3d& S2P1,
            double* Lt, vec3d* Ln, double* St, vec3d* Sn );
    friend double dist3D_Segment_to_Segment( const vec3d& S1P0, const vec3d& S1P1, const vec3d& S2P0, const vec3d& S2P1,
            double* Lt, vec3d* Ln, double* St, vec3d* Sn, double SMALL_NUM );
    friend double nearSegSeg( const vec3d& L0, const vec3d& L1, const vec3d& S0, const vec3d& S1, double* Lt, vec3d* Ln, double* St,  vec3d* Sn );
    friend double pointLineDistSquared( const vec3d & p, const vec3d& lp0, const vec3d& lp1, double &t, vec3d &pon );
    friend double pointSegDistSquared( const vec3d& p, const vec3d& sp0, const vec3d& sp1, double &t, vec3d &pon );
    friend vec3d  point_on_line( const vec3d & lp0, const vec3d & lp1, const double & t );

    friend vec2d MapToPlane( const vec3d & p, const vec3d & planeOrig, const vec3d & planeVec1, const vec3d & planeVec2 );
    friend vec3d MapFromPlane( const vec2d & uw, const vec3d & planeOrig, const vec3d & planeVec1, const vec3d & planeVec2 );

    friend int plane_half_space( const vec3d & planeOrig, const vec3d & planeNorm, const vec3d & pnt );

    friend bool line_line_intersect( const vec3d & p1, const vec3d & p2, const vec3d & p3, const vec3d & p4, double* s, double* t );

    friend vec3d RotateArbAxis( const vec3d & p, double theta, const vec3d & r );

    friend bool PtInTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & p );
    friend bool PtInTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & p, double degen_tol );
    friend vec3d BarycentricWeights( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & p );
    friend vec3d BarycentricWeights( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & p, double degen_tol );
    friend void BilinearWeights( const vec3d & p0, const vec3d & p1, const vec3d & p, std::vector< double > & weights );
    friend double tri_tri_min_dist( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & v3, const vec3d & v4, const vec3d & v5, vec3d &p1, vec3d &p2 );
    friend double pnt_tri_min_dist( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & pnt, vec3d &pnearest );

    friend vec3d slerp( const vec3d& a, const vec3d& b, const double &t );
    friend void printpt( const vec3d & v );
    friend vec3d ToSpherical( const vec3d & v );
    friend vec3d ToSpherical2( const vec3d & v, const vec3d & vdet );
    friend vec3d ToCartesian( const vec3d & v );

    friend void FitPlane( const std::vector < vec3d > & pts, vec3d & cen, vec3d & norm );
};

/*!
	\ingroup vec3d
*/
/*!
    Calculate the distance between two vec3d inputs
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b();                                // Default Constructor

    //==== Test Dist ====//
    a.set_xyz( 2.0, 2.0, 2.0 );
    b.set_xyz( 3.0, 4.0, 5.0 );

    double d = dist( a, b );

    if ( abs( d - sqrt( 14 ) ) > 1e-6 )    { Print( "---> Error: Vec3d Dist " ); }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    import math
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()

    #==== Test Dist ====
    a.set_xyz( 2.0, 2.0, 2.0 )
    b.set_xyz( 3.0, 4.0, 5.0 )

    d = dist( a, b )

    assert not ( abs( d - math.sqrt( 14 ) ) > 1e-6 ), "Vec3d Dist"
    \endcode
    \endPythonOnly
    \sa dist_squared
    \param [in] a First vec3d
    \param [in] b Second vec3d
    \return Distance
*/

double dist( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
/*!
    Calculate distance squared between two vec3d inputs
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b();                                // Default Constructor

    //==== Test Dist ====//
    a.set_xyz( 2.0, 2.0, 2.0 );
    b.set_xyz( 3.0, 4.0, 5.0 );

    double d2 = dist_squared( a, b );

    if ( abs( d2 - 14 ) > 1e-6 )    { Print( "---> Error: Vec3d Dist " ); }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()

    #==== Test Dist ====
    a.set_xyz( 2.0, 2.0, 2.0 )
    b.set_xyz( 3.0, 4.0, 5.0 )

    d2 = dist_squared( a, b )

    assert not ( abs( d2 - 14 ) > 1e-6 ), "Vec3d Dist"
    \endcode
    \endPythonOnly
    \sa dist
    \param [in] a First vec3d
    \param [in] b Second vec3d
    \return Distance squared
*/

double dist_squared( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
/*!
    Calculate the dot product between two vec3d inputs
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b();                                // Default Constructor

    //==== Test Dot ====//
    a.set_xyz( 1.0, 2.0, 3.0 );
    b.set_xyz( 2.0, 3.0, 4.0 );

    if ( abs( dot( a, b ) - 20 ) > 1e-6 )                            { Print( "---> Error: Vec3d Dot " ); }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()

    #==== Test Dot ====
    a.set_xyz( 1.0, 2.0, 3.0 )
    b.set_xyz( 2.0, 3.0, 4.0 )

    assert not ( abs( dot( a, b ) - 20 ) > 1e-6 ), "Vec3d Dot"
    \endcode
    \endPythonOnly
    \param [in] a First vec3d
    \param [in] b Second vec3d
    \return Dot product
*/

double dot( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
/*!
    Calculate the cross product between two vec3d inputs
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b(), c();                                // Default Constructor

    //==== Test Cross ====//
    a.set_xyz( 4.0, 0.0, 0.0 );
    b.set_xyz( 0.0, 3.0, 0.0 );

    c = cross( a, b );

    c.normalize();
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()
    c = vec3d()

    #==== Test Cross ====
    a.set_xyz( 4.0, 0.0, 0.0 )
    b.set_xyz( 0.0, 3.0, 0.0 )

    c = cross( a, b )

    c.normalize()
    \endcode
    \endPythonOnly
    \param [in] a First vec3d
    \param [in] b Second vec3d
    \return Cross product
*/

vec3d cross( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
/*!
    Calculate the angle between two vec3d inputs, from 0 to pi (the arctangent of their cross product's magnitude over their dot product)
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b();                                // Default Constructor
    float PI = 3.14159265359;

    //==== Test Angle ====//
    a.set_xyz( 1.0, 1.0, 0.0 );
    b.set_xyz( 1.0, 0.0, 0.0 );

    if ( abs( angle( a, b ) - PI / 4 ) > 1e-6 )                    { Print( "---> Error: Vec3d Angle " ); }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()
    PI = 3.14159265359

    #==== Test Angle ====
    a.set_xyz( 1.0, 1.0, 0.0 )
    b.set_xyz( 1.0, 0.0, 0.0 )

    assert not ( abs( angle( a, b ) - PI / 4 ) > 1e-6 ), "Vec3d Angle"
    \endcode
    \endPythonOnly
    \param [in] a First vec3d
    \param [in] b Second vec3d
    \return Angle in Radians
*/

double angle( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
/*!
    Calculate the signed angle between two vec3d inputs, from -pi to pi, positive when their cross product points along an input reference axis
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b(), c();                                // Default Constructor
    float PI = 3.14159265359;

    //==== Test Angle ====//
    a.set_xyz( 1.0, 1.0, 0.0 );
    b.set_xyz( 1.0, 0.0, 0.0 );
    c.set_xyz( 0.0, 0.0, 1.0 );

    if ( abs( signed_angle( a, b, c ) - -PI / 4 ) > 1e-6 )            { Print( "---> Error: Vec3d SignedAngle " ); }
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()
    c = vec3d()
    PI = 3.14159265359

    #==== Test Angle ====
    a.set_xyz( 1.0, 1.0, 0.0 )
    b.set_xyz( 1.0, 0.0, 0.0 )
    c.set_xyz( 0.0, 0.0, 1.0 )

    assert not ( abs( signed_angle( a, b, c ) - -PI / 4 ) > 1e-6 ), "Vec3d SignedAngle"
    \endcode
    \endPythonOnly
    \param [in] a First vec3d
    \param [in] b Second vec3d
    \param [in] ref Reference axis
    \return Angle in Radians
*/

double signed_angle( const vec3d& a, const vec3d& b, const vec3d& ref );

/*!
	\ingroup vec3d
*/
/*!
    Calculate the cosine of angle between two vec3d inputs
    \forcpponly
    \code{.cpp}
    vec3d pnt = vec3d( 2, 4, 6);

    vec3d line_pt1(), line_pt2();

    line_pt1.set_z( 4 );
    line_pt2.set_y( 3 );

    vec3d p_ln1 = pnt - line_pt1;

    vec3d ln2_ln1 = line_pt2 - line_pt1;

    double numer =  cos_angle( p_ln1, ln2_ln1 ) * p_ln1.mag();
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    pnt = vec3d( 2, 4, 6)

    line_pt1 = vec3d()
    line_pt2 = vec3d()

    line_pt1.set_z( 4 )
    line_pt2.set_y( 3 )

    p_ln1 = pnt - line_pt1

    ln2_ln1 = line_pt2 - line_pt1

    numer =  cos_angle( p_ln1, ln2_ln1 ) * p_ln1.mag()
    \endcode
    \endPythonOnly
    \sa angle
    \param [in] a First vec3d
    \param [in] b Second vec3d
    \return Angle in Radians
*/ // TODO: verify description

double cos_angle( const vec3d& a, const vec3d& b );

/*!
	\ingroup vec3d
*/
/*!
    Rotate a input point by specified angle around an arbitrary axis. Assume right hand coordinate system
    \forcpponly
    \code{.cpp}
    //==== Test Vec3d ====//
    vec3d a(), b(), c();                                // Default Constructor
    float PI = 3.14;

    //==== Test Rotate ====//
    a.set_xyz( 1.0, 1.0, 0.0 );
    b.set_xyz( 1.0, 0.0, 0.0 );
    c.set_xyz( 0.0, 0.0, 1.0 );

    c = RotateArbAxis( b, PI, a );
    \endcode
    \endforcpponly
    \beginPythonOnly
    \code{.py}
    #==== Test Vec3d ====
    a = vec3d()                                # Default Constructor
    b = vec3d()
    c = vec3d()
    PI = 3.14

    #==== Test Rotate ====
    a.set_xyz( 1.0, 1.0, 0.0 )
    b.set_xyz( 1.0, 0.0, 0.0 )
    c.set_xyz( 0.0, 0.0, 1.0 )

    c = RotateArbAxis( b, PI, a )
    \endcode
    \endPythonOnly
    \param [in] p Coordinate point to rotate
    \param [in] theta Angle of rotation in Radians
    \param [in] r Reference axis for rotation
    \return Coordinates of rotated point
*/

vec3d RotateArbAxis( const vec3d & p, double theta, const vec3d & r );


namespace std
{
/*!
    \ingroup vec3d
*/
/*!
    Format a vec3d as a string, for printing or writing to a file.
    \beginPythonOnly
    \code{.py}
    a = vec3d( 1.0, 2.0, 3.0 )

    s = to_string( a )

    assert len( s ) > 0, "to_string returned nothing"
    \endcode
    \endPythonOnly
    \param [in] v vec3d Point to format
    \return string The formatted point
*/

string to_string( const vec3d &v);
}

vec3d slerp( const vec3d& a, const vec3d& b, const double &t );

/*!
    \ingroup vec3d
*/
/*!
    Fit a plane through a set of points by least squares, reporting a point on the plane and its
    normal.
    \beginPythonOnly
    \code{.py}
    pts = Vec3dVec( [ vec3d( 0.0, 0.0, 0.0 ), vec3d( 1.0, 0.0, 0.0 ), vec3d( 0.0, 1.0, 0.0 ), vec3d( 1.0, 1.0, 0.0 ) ] )

    cen = vec3d()
    norm = vec3d()

    FitPlane( pts, cen, norm )

    assert abs( cen.z() ) < 1e-9, "FitPlane put the centre off the plane"

    assert abs( abs( norm.z() ) - 1.0 ) < 1e-9, "FitPlane did not find the plane normal"

    \endcode
    \endPythonOnly
    \param [in] pts vector<vec3d> Points to fit the plane through
    \param [out] cen vec3d A point on the fitted plane
    \param [out] norm vec3d Normal of the fitted plane
*/

void FitPlane( const std::vector < vec3d > & pts, vec3d & cen, vec3d & norm );

/*!
    \ingroup vec3d
*/
/*!
    Test whether a point lies in a triangle, by its barycentric weights.  The point is taken to be
    in the plane of the triangle.  A triangle whose normal (twice its area) is smaller than degen_tol
    is degenerate and every point is in it.  The overload without degen_tol uses 1e-6.
    \beginPythonOnly
    \code{.py}
    v0 = vec3d( 0.0, 0.0, 0.0 )
    v1 = vec3d( 1.0e-4, 0.0, 0.0 )
    v2 = vec3d( 0.0, 1.0e-4, 0.0 )

    inside = PtInTri( v0, v1, v2, vec3d( 0.25e-4, 0.25e-4, 0.0 ), 1.0e-14 )

    outside = PtInTri( v0, v1, v2, vec3d( 1.0e-4, 1.0e-4, 0.0 ), 1.0e-14 )

    assert inside, "PtInTri missed a point in a small triangle"

    assert not outside, "PtInTri found a point outside a small triangle"
    \endcode
    \endPythonOnly
    \sa BarycentricWeights
    \param [in] v0 vec3d First corner of the triangle
    \param [in] v1 vec3d Second corner of the triangle
    \param [in] v2 vec3d Third corner of the triangle
    \param [in] p vec3d Point to test
    \param [in] degen_tol double Size of the triangle's normal below which the triangle is degenerate
    \return bool True if the point is in the triangle
*/

bool PtInTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & p, double degen_tol );

/*!
    \ingroup vec3d
*/
/*!
    Barycentric weights of a point with respect to a triangle; the weights of v0, v1 and v2 are the
    x, y and z of the result.  A triangle whose normal (twice its area) is smaller than degen_tol is
    degenerate and the weights are all zero.  The overload without degen_tol uses 1e-6.
    \beginPythonOnly
    \code{.py}
    v0 = vec3d( 0.0, 0.0, 0.0 )
    v1 = vec3d( 1.0e-4, 0.0, 0.0 )
    v2 = vec3d( 0.0, 1.0e-4, 0.0 )
    p = vec3d( 0.25e-4, 0.5e-4, 0.0 )

    w = BarycentricWeights( v0, v1, v2, p, 1.0e-14 )

    assert abs( w.x() - 0.25 ) < 1e-12, "BarycentricWeights is wrong for v0"

    assert abs( w.y() - 0.25 ) < 1e-12, "BarycentricWeights is wrong for v1"

    assert abs( w.z() - 0.5 ) < 1e-12, "BarycentricWeights is wrong for v2"

    wdegen = BarycentricWeights( v0, v1, v2, p )

    assert wdegen.mag() == 0.0, "BarycentricWeights did not take the small triangle as degenerate at 1e-6"
    \endcode
    \endPythonOnly
    \sa PtInTri
    \param [in] v0 vec3d First corner of the triangle
    \param [in] v1 vec3d Second corner of the triangle
    \param [in] v2 vec3d Third corner of the triangle
    \param [in] p vec3d Point to weight
    \param [in] degen_tol double Size of the triangle's normal below which the triangle is degenerate
    \return vec3d Weights of v0, v1 and v2
*/

vec3d BarycentricWeights( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & p, double degen_tol );

/*!
    \ingroup vec3d
*/
/*!
    Shortest distance between two line segments, with the parameter and the point of each end of it
    on its segment.  SMALL_NUM is the size (a length to the fourth power) below which the segments are
    taken as parallel and a parameter's numerator as zero; the overload without it uses 1e-7.  Lt and
    St are written through pointers, which Python cannot pass, so there is no Python example.
    \param [in] S1P0 vec3d Start of the first segment
    \param [in] S1P1 vec3d End of the first segment
    \param [in] S2P0 vec3d Start of the second segment
    \param [in] S2P1 vec3d End of the second segment
    \param [out] Lt double Parameter of the nearest point on the first segment
    \param [out] Ln vec3d Nearest point on the first segment
    \param [out] St double Parameter of the nearest point on the second segment
    \param [out] Sn vec3d Nearest point on the second segment
    \param [in] SMALL_NUM double Size below which the parallel test and the numerators are zero
    \return double Distance between the segments
*/

double dist3D_Segment_to_Segment( const vec3d& S1P0, const vec3d& S1P1, const vec3d& S2P0, const vec3d& S2P1,
                                  double* Lt, vec3d* Ln, double* St, vec3d* Sn, double SMALL_NUM );

// Vector version that does not branch on magnitude of values.
/*!
    \ingroup vec3d
*/
/*!
    Sum a vector of vec3d using compensated summation, which keeps the rounding error down over a long list.
    \beginPythonOnly
    \code{.py}
    pts = Vec3dVec( [ vec3d( 1.0, 0.0, 0.0 ), vec3d( 0.0, 2.0, 0.0 ), vec3d( 0.0, 0.0, 3.0 ) ] )

    s = compsum( pts )

    assert abs( s.x() - 1.0 ) < 1e-12, "compsum is wrong in x"

    assert abs( s.z() - 3.0 ) < 1e-12, "compsum is wrong in z"
    \endcode
    \endPythonOnly
    \param [in] x vector<vec3d> Points to sum
    \return vec3d Sum of the points
*/

vec3d compsum( const std::vector < vec3d > &x );

// Perform compensated summation of a vector of values.  Should be robust to rounding errors when some elements of x
// are substantially smaller than the running sum.  And vis-versa.
template < typename T >
T compsum( const std::vector < T > &x )
{
    T e(0.0); // constructor must set to zero
    T sum(0.0);

    for ( int i = 0; i < x.size(); i++ )
    {
        T t = sum + x[i];
        if ( std::abs( sum ) >= std::abs( x[i] ) )
        {
            e += ( sum - t ) + x[i];
        }
        else
        {
            e += ( x[i] - t ) + sum;
        }
        sum = t;
    }
    sum += e;

    return sum;
}

bool raySphereIntersectionFromInside ( const vec3d &p, const vec3d &v, const vec3d &c, double r, vec3d &x );

#endif



