//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include <cmath>
#include <cstdio>
#include <cstring>

#include "Matrix4d.h"

// Sine and cosine of an angle in degrees.  The angle is first reduced, exactly, to within 45
// degrees of a quarter turn, so whole and quarter turns give exact zeros and ones.
static void sincos_deg( const double &deg, double &s, double &c )
{
    double r = deg;
    if ( r > 180.0 || r < -180.0 )
    {
        r = std::remainder( deg, 360.0 );
    }

    double q = 0.0;
    double a = r;
    if ( r > 45.0 || r < -45.0 )
    {
        q = std::nearbyint( r / 90.0 );
        a = r - q * 90.0;
    }
    double rang = a * M_PI / 180.0;
    double sa = sin( rang );
    double ca = cos( rang );

    if ( q == 1.0 )
    {
        s = ca;
        c = -sa;
    }
    else if ( q == -1.0 )
    {
        s = -ca;
        c = sa;
    }
    else if ( q == 2.0 || q == -2.0 )
    {
        s = -sa;
        c = -ca;
    }
    else
    {
        s = sa;
        c = ca;
    }
}

Matrix4d::Matrix4d()
{
    loadIdentity();
}

void Matrix4d::loadIdentity()
{
    setIdentity( mat );
}

void Matrix4d::print( const std::string &header )
{
    if ( header != "" )
    {
        printf( "%s\n", header.c_str() );
    }
    for ( int i = 0 ; i < 4 ; i++ )
    {
        for ( int j = 0 ; j < 4 ; j++ )
        {
            printf( "%8f ", mat[i * 4 + j] );
        }
        printf( "\n" );
    }
}


void Matrix4d::setIdentity( double* m )
{
    for ( int i = 0 ; i < 4 ; i++ )
        for ( int j = 0 ; j < 4 ; j++ )
        {
            if ( i == j )
            {
                m[i * 4 + j] = 1.0;
            }
            else
            {
                m[i * 4 + j] = 0.0;
            }
        }
}

void Matrix4d::translatef( const double &x, const double &y, const double &z )
{
    double tmat[16];

    setIdentity( tmat );

    tmat[12] = x;
    tmat[13] = y;
    tmat[14] = z;

    matMult( tmat );

}

void Matrix4d::translatev( const vec3d &v )
{
    translatef( v.x(), v.y(), v.z() );
}

void Matrix4d::rotateX( const double &ang )
{
    double tmat[16];
    double ca, sa;
    sincos_deg( ang, sa, ca );

    setIdentity( tmat );
    tmat[5] = ca;
    tmat[6] = sa;
    tmat[9] = -sa;
    tmat[10] = ca;

    matMult( tmat );
}

void Matrix4d::rotateY( const double &ang )
{
    double tmat[16];
    double ca, sa;
    sincos_deg( ang, sa, ca );

    setIdentity( tmat );
    tmat[0] = ca;
    tmat[2] = -sa;
    tmat[8] = sa;
    tmat[10] = ca;

    matMult( tmat );
}

void Matrix4d::rotateZ( const double &ang )
{
    double tmat[16];
    double ca, sa;
    sincos_deg( ang, sa, ca );

    setIdentity( tmat );
    tmat[0] = ca;
    tmat[1] = sa;
    tmat[4] = -sa;
    tmat[5] = ca;

    matMult( tmat );
}

void Matrix4d::matMult( const double* m )
{
    double res[16];

    for ( int i = 0 ; i < 4 ; i++ )
        for ( int j = 0 ; j < 4 ; j++ )
        {
            res[j * 4 + i] = mat[i] * m[j * 4]     + mat[4 + i] * m[j * 4 + 1]
                             + mat[8 + i] * m[j * 4 + 2] + mat[12 + i] * m[j * 4 + 3];
        }

    memcpy( mat, res, 16 * sizeof( double ) );
}

void Matrix4d::postMult( const double* m )
{
    double res[16];

    for ( int i = 0 ; i < 4 ; i++ )
        for ( int j = 0 ; j < 4 ; j++ )
        {
            res[j * 4 + i] = m[i] * mat[j * 4]     + m[4 + i] * mat[j * 4 + 1]
                             + m[8 + i] * mat[j * 4 + 2] + m[12 + i] * mat[j * 4 + 3];
        }

    memcpy( mat, res, 16 * sizeof( double ) );
}

void Matrix4d::matMult( const Matrix4d &m )
{
    double tmat[16];
    m.getMat( tmat );
    matMult( tmat );
}

void Matrix4d::postMult( const Matrix4d & m )
{
    double tmat[16];
    m.getMat( tmat );
    postMult( tmat );
}

void Matrix4d::getMat( double* m ) const
{
    memcpy( m, mat, 16 * sizeof( double ) );
}

void Matrix4d::initMat( const double* m )
{
    memcpy( mat, m, 16 * sizeof( double ) );
}

void Matrix4d::initMat( const Matrix4d & m )
{
    double tmat[16];
    m.getMat( tmat );
    initMat( tmat );
}

void Matrix4d::mult( const double in[4], double out[4] ) const
{
    out[0] = mat[0] * in[0] + mat[4] * in[1] + mat[8] * in[2] + mat[12] * in[3];
    out[1] = mat[1] * in[0] + mat[5] * in[1] + mat[9] * in[2] + mat[13] * in[3];
    out[2] = mat[2] * in[0] + mat[6] * in[1] + mat[10] * in[2] + mat[14] * in[3];
    out[3] = mat[3] * in[0] + mat[7] * in[1] + mat[11] * in[2] + mat[15] * in[3];
}

void Matrix4d::rotate( const double &angle, const vec3d & axis )
{
    vec3d a( axis );
    a.normalize();
    double c  = cos( angle );
    double s  = sin( angle );
    double x = a[0];
    double y = a[1];
    double z = a[2];
    double m  = 1.0 - c;

    double tmat[16];

    setIdentity( tmat );

    tmat[0]      = x * x * ( m ) + c;
    tmat[4]      = y * x * ( m ) + z * s;
    tmat[8]      = x * z * ( m ) - y * s;

    tmat[1]      = x * y * ( m ) - z * s;
    tmat[5]      = y * y * ( m ) + c;
    tmat[9]      = y * z * ( m ) + x * s;

    tmat[2]      = x * z * ( m ) + y * s;
    tmat[6]      = y * z * ( m ) - x * s;
    tmat[10]      = z * z * ( m ) + c;

    matMult( tmat );
}

// rotate turns left-handed in radians, so turn it by the negated angle.
void Matrix4d::rotateAbout( const double &ang, const vec3d & axis, const vec3d & pnt )
{
    translatev( pnt );
    rotate( -ang * M_PI / 180.0, axis );
    translatev( pnt * -1.0 );
}

void Matrix4d::rotatealongX( const vec3d & dir )
{
    vec3d dir1, dir2, dir3;
    dir1 = dir;
    dir1.normalize();
    dir2.v[ dir1.minor_comp() ] = 1.0;
    dir3 = cross( dir1, dir2 );
    dir3.normalize();

    dir2 = cross( dir3, dir1 );
    dir2.normalize();

    double tmat[16];
    setIdentity( tmat );
    for( int i = 0; i < 3; i++ )
    {
        tmat[ i * 4 ] = dir1.v[i];
        tmat[ i * 4 + 1 ] = dir2.v[i];
        tmat[ i * 4 + 2 ] = dir3.v[i];
    }

    matMult( tmat );
}

void Matrix4d::zeroTranslations()
{
    mat[3] = 0.0;
    mat[7] = 0.0;
    mat[11] = 0.0;
    mat[12] = 0.0;
    mat[13] = 0.0;
    mat[14] = 0.0;
    mat[15] = 1.0;
}

void Matrix4d::affineInverse()
{
    /*
    !!! For Affine Transformation Matrix holding only rotations and translations, not scale or shear !!!
    */


    double res[16];
    setIdentity( res );
    // Assuming the upper left 3x3 is a rotation matrix only and is orthonormal
    // Transpose of upper left 3x3
    res[0] = mat[0];
    res[4] = mat[1];
    res[8]  = mat[2];
    res[1] = mat[4];
    res[5] = mat[5];
    res[9]  = mat[6];
    res[2] = mat[8];
    res[6] = mat[9];
    res[10] = mat[10];

    // Negative of 3x3 transpose*translations_vector
    res[12] = -res[0] * mat[12] - res[4] * mat[13] - res[8] * mat[14];
    res[13] = -res[1] * mat[12] - res[5] * mat[13] - res[9] * mat[14];
    res[14] = -res[2] * mat[12] - res[6] * mat[13] - res[10] * mat[14];

    memcpy( mat, res, 16 * sizeof( double ) );
}

void Matrix4d::scale( const double &scale )
{
    mat[0] *= scale;
    mat[5] *= scale;
    mat[10] *= scale;
}

void Matrix4d::scalex( const double &scalex )
{
    mat[0] *= scalex;
}

void Matrix4d::scaley( const double &scaley )
{
    mat[5] *= scaley;
}

void Matrix4d::scalez( const double &scalez )
{
    mat[10] *= scalez;
}

void Matrix4d::flipx()
{
    mat[0] *= -1.0;
}

vec3d Matrix4d::xform( const vec3d & in ) const
{
    vec3d out;
    out[0] = mat[0] * in[0] + mat[4] * in[1] + mat[8] * in[2] + mat[12];
    out[1] = mat[1] * in[0] + mat[5] * in[1] + mat[9] * in[2] + mat[13];
    out[2] = mat[2] * in[0] + mat[6] * in[1] + mat[10] * in[2] + mat[14];
    return out;
}

void Matrix4d::xformvec( std::vector < vec3d > & in ) const
{
    for ( int i = 0; i < in.size(); i++ )
    {
        in[i] = xform( in[i] );
    }
}

void Matrix4d::xformmat( std::vector < std::vector < vec3d > > & in ) const
{
    for ( int i = 0; i < in.size(); i++ )
    {
        for ( int j = 0; j < in[i].size(); j++ )
        {
            in[i][j] = xform( in[i][j] );
        }
    }
}

// Transform for normal vectors -- rotations only, no translations
vec3d Matrix4d::xformnorm( const vec3d & in ) const
{
    vec3d out;
    out[0] = mat[0] * in[0] + mat[4] * in[1] + mat[8] * in[2];
    out[1] = mat[1] * in[0] + mat[5] * in[1] + mat[9] * in[2];
    out[2] = mat[2] * in[0] + mat[6] * in[1] + mat[10] * in[2];
    return out;
}

void Matrix4d::xformnormvec( std::vector < vec3d > & in ) const
{
    for ( int i = 0; i < in.size(); i++ )
    {
        in[i] = xformnorm( in[i] );
    }
}

void Matrix4d::xformnormmat( std::vector < std::vector < vec3d > > & in ) const
{
    for ( int i = 0; i < in.size(); i++ )
    {
        for ( int j = 0; j < in[i].size(); j++ )
        {
            in[i][j] = xformnorm( in[i][j] );
        }
    }
}

vec3d Matrix4d::getAngles() const
{
    vec3d angles;

    // R = Rx Ry Rz.  Its first row is ( cos_y cos_z, -cos_y sin_z, sin_y ).
    double cos_y = sqrt( mat[0] * mat[0] + mat[4] * mat[4] );
    angles.set_y( atan2( mat[8], cos_y ) );

    if ( cos_y > 0.0 )
    {
        angles.set_z( -atan2( mat[4], mat[0] ) );
    }
    else
    {
        angles.set_z( 0.0 );
    }

    // Take X from R Rz^T = Rx Ry, whose second column is ( 0, cos_x, sin_x ), so X absorbs
    // whatever Z left over when Y is near +-90 degrees.
    double sin_z = sin( angles.z() );
    double cos_z = cos( angles.z() );
    angles.set_x( atan2( sin_z * mat[2] + cos_z * mat[6], sin_z * mat[1] + cos_z * mat[5] ) );

    return angles * ( 180.0 / M_PI );
}

//===== Use Arcball's Angle Convention Here instead of Object Angle Convention =====//
vec3d Matrix4d::getArcballAngles() const
{
    // Set in Y, X, Z order
    vec3d angles;

    // Operates transpose to ArcballCam's getRotationEulerAngles
    // R = Ry Rx Rz.  Its second row is ( cos_x sin_z, cos_x cos_z, -sin_x ).
    double cos_x = sqrt( mat[1] * mat[1] + mat[5] * mat[5] );
    angles.set_x( atan2( -mat[9], cos_x ) );

    if ( cos_x > 0.0 )
    {
        angles.set_z( atan2( mat[1], mat[5] ) );
    }
    else
    {
        angles.set_z( 0.0 );
    }

    // Take Y from R Rz^T = Ry Rx, whose first column is ( cos_y, 0, -sin_y ), so Y absorbs
    // whatever Z left over when X is near +-90 degrees.
    double sin_z = sin( angles.z() );
    double cos_z = cos( angles.z() );
    angles.set_y( atan2( sin_z * mat[6] - cos_z * mat[2], cos_z * mat[0] - sin_z * mat[4] ) );

    // Return angles in radians
    return angles;
}


vec3d Matrix4d::getTranslation() const
{
    vec3d out;
    out[0] = mat[12];
    out[1] = mat[13];
    out[2] = mat[14];
    return out;
}

void Matrix4d::loadXZRef()
{
    setIdentity( mat );
    mat[5] = -1;
}

void Matrix4d::loadXYRef()
{
    setIdentity( mat );
    mat[10] = -1;
}

void Matrix4d::loadYZRef()
{
    setIdentity( mat );
    mat[0] = -1;
}

// Term-by-term multiply transformation matrix by:
//  1      -1       1       1
// -1       1      -1      -1
//  1      -1       1       1
//  1      -1       1       1

// mat[0]       mat[4]       mat[8]       mat[12]
// mat[1]       mat[5]       mat[9]       mat[13]
// mat[2]       mat[6]       mat[10]      mat[14]
// mat[3]       mat[7]       mat[11]      mat[15]

void Matrix4d::mirrory()
{
    mat[4] *= -1.0;
    mat[1] *= -1.0;
    mat[9] *= -1.0;
    mat[13] *= -1.0;
    mat[6] *= -1.0;
    mat[7] *= -1.0;
}

void Matrix4d::buildXForm( const vec3d & pos, const vec3d & rot, const vec3d & cent_rot )
{
    Matrix4d tran_mat;
    tran_mat.translatef( pos.x(), pos.y(), pos.z() );

    Matrix4d rotate_mat;
    rotate_mat.rotateX( rot.x() );
    rotate_mat.rotateY( rot.y() );
    rotate_mat.rotateZ( rot.z() );

    Matrix4d cent_mat;
    cent_mat.translatef( -cent_rot.x(), -cent_rot.y(), -cent_rot.z() );

    Matrix4d inv_cent_mat;
    inv_cent_mat.translatef(  cent_rot.x(),  cent_rot.y(),  cent_rot.z() );

    postMult( cent_mat.data() );
    postMult( rotate_mat.data() );
    postMult( inv_cent_mat.data() );
    postMult( tran_mat.data() );
}

void Matrix4d::getBasis( vec3d &xdir, vec3d &ydir, vec3d &zdir ) const
{
    for( int i = 0; i < 3; i++ )
    {
        xdir.v[i] = mat[ i ];
        ydir.v[i] = mat[ i + 4 ];
        zdir.v[i] = mat[ i + 8 ];
    }
}

void Matrix4d::setBasis( const vec3d &xdir, const vec3d &ydir, const vec3d &zdir )
{
    for( int i = 0; i < 3; i++ )
    {
        mat[ i ] = xdir.v[i];
        mat[ i + 4 ] = ydir.v[i];
        mat[ i + 8 ] = zdir.v[i];
    }
}

void Matrix4d::getRotationAxis( vec3d &axis_dir, vec3d &axis_pnt, double &angle ) const
{
    // 1. Extract rotation angle and direction from the 3x3 part
    // The skew part of R is 2 sin( theta ) axis, and tr( R ) = 1 + 2 cos( theta ).
    vec3d skew( mat[6] - mat[9], mat[8] - mat[2], mat[1] - mat[4] );
    double sin_theta = 0.5 * skew.mag();
    double cos_theta = 0.5 * ( mat[0] + mat[5] + mat[10] - 1.0 );

    angle = atan2( sin_theta, cos_theta );

    if ( angle < 1e-12 )
    {
        // No rotation
        axis_dir.set_xyz( 0, 0, 1 );
        axis_pnt = getTranslation();
        angle = 0.0;
        return;
    }

    if ( cos_theta < 0.0 )
    {
        // Past 90 degrees the skew part shrinks to nothing.  The symmetric part less cos( theta ) I
        // is ( 1 - cos( theta ) ) axis axis^T; take its column on the largest diagonal and sign it
        // by the skew part.
        int imax = 0;
        if ( mat[5] > mat[0] )
        {
            imax = 1;
        }
        if ( mat[10] > mat[imax * 5] )
        {
            imax = 2;
        }

        for ( int i = 0; i < 3; i++ )
        {
            axis_dir[i] = 0.5 * ( mat[imax * 4 + i] + mat[i * 4 + imax] );
        }
        axis_dir[imax] -= cos_theta;

        if ( dot( axis_dir, skew ) < 0.0 )
        {
            axis_dir = -1.0 * axis_dir;
        }
    }
    else
    {
        // Standard case
        axis_dir = skew;
    }
    axis_dir.normalize();

    // 2. Find the point on the axis nearest the origin
    // For a transformation M = T * R, the fixed point P satisfies ( I - R ) P = T_perp
    // where T_perp is the component of translation perpendicular to the axis.
    vec3d t = getTranslation();
    vec3d parallel_t = axis_dir * dot( t, axis_dir );
    vec3d perp_t = t - parallel_t;

    double tan_half = tan( angle * 0.5 );
    axis_pnt = cross( axis_dir, perp_t ) * ( 0.5 / tan_half ) + perp_t * 0.5;
}

void Matrix4d::toQuat( double &qw, double &qx, double &qy, double &qz, double &tx, double &ty, double &tz ) const
{
    // Copy out translations.
    tx = mat[12];
    ty = mat[13];
    tz = mat[14];

    // Divide by a part of the quaternion that is at least 1/2: qw when the trace is positive, else
    // the part on the largest diagonal entry.
    double trace = mat[0] + mat[5] + mat[10];
    if( trace > 0 )
    {
        double s = 0.5 / sqrt( trace + 1.0 );
        qw = 0.25 / s;
        qx = ( mat[6] - mat[9] ) * s;
        qy = ( mat[8] - mat[2] ) * s;
        qz = ( mat[1] - mat[4] ) * s;
    }
    else
    {
        if ( mat[0] > mat[5] && mat[0] > mat[10] )
        {
            double s = 2.0 * sqrt( 1.0 + mat[0] - mat[5] - mat[10] );
            qw = ( mat[6] - mat[9] ) / s;
            qx = 0.25 * s;
            qy = ( mat[4] + mat[1] ) / s;
            qz = ( mat[8] + mat[2] ) / s;
        }
        else if ( mat[5] > mat[10])
        {
            double s = 2.0 * sqrt( 1.0 + mat[5] - mat[0] - mat[10] );
            qw = ( mat[8] - mat[2] ) / s;
            qx = ( mat[4] + mat[1] ) / s;
            qy = 0.25 * s;
            qz = ( mat[9] + mat[6] ) / s;
        }
        else
        {
            double s = 2.0 * sqrt( 1.0 + mat[10] - mat[0] - mat[5] );
            qw = ( mat[1] - mat[4] ) / s;
            qx = ( mat[8] + mat[2] ) / s;
            qy = ( mat[9] + mat[6] ) / s;
            qz = 0.25 * s;
        }
    }
}

/*
 [0][0]       [0][1]       [0][2]     [0][3]
 [1][0]       [1][1]       [1][2]     [1][3]
 [2][0]       [2][1]       [2][2]     [2][3]
 [3][0]       [3][1]       [3][2]     [3][3]

 mat[0]       mat[4]       mat[8]       mat[12]
 mat[1]       mat[5]       mat[9]       mat[13]
 mat[2]       mat[6]       mat[10]      mat[14]
 mat[3]       mat[7]       mat[11]      mat[15]
 */
