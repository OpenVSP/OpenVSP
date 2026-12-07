//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// DrawObj.h: 
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#include <cmath>
#include <cstdio>

#include "DrawObj.h"
#include "Matrix4d.h"
#include "APIDefines.h"

void MakePlane( DrawObj &dobj )
{
    double w = 0.5;
    double h = 0.5;
    vec3d n = vec3d( -1, 0, 0 );

    // Initialize DrawObj space.
    dobj.m_PntMesh.clear();
    dobj.m_PntMesh.resize( 1 );
    dobj.m_PntMesh[0] = {{{0,-w,-h},{0,w,-h}},{{0,-w,h},{0,w,h}}};

    dobj.m_NormMesh.clear();
    dobj.m_NormMesh.resize( 1 );
    dobj.m_NormMesh[0] = {{n,n},{n,n}};

    dobj.m_uTexMesh.clear();
    dobj.m_uTexMesh.resize( 1 );

    dobj.m_uTexMesh[0] = {{0,1},{0,1}};

    dobj.m_vTexMesh = dobj.m_uTexMesh;
    dobj.m_vTexMesh[0] = {{0,0},{1,1}};

    dobj.m_GeomChanged = true;
}

// Append one flat-shaded triangle and its outward face normal.  Wind the vertices
// counterclockwise as seen from outside the solid.
static void PushTri( const vec3d &p0, const vec3d &p1, const vec3d &p2,
                     vector < vec3d > &pts, vector < vec3d > &norms )
{
    vec3d n = cross( p1 - p0, p2 - p0 );
    n.normalize();

    pts.push_back( p0 );
    pts.push_back( p1 );
    pts.push_back( p2 );

    norms.push_back( n );
    norms.push_back( n );
    norms.push_back( n );
}

void MakeArrowhead( const vec3d &ptip, const vec3d &uref, double len, vector < vec3d > &pts, vector < vec3d > &norms )
{
    double fr = 0.2;

    vec3d u = uref;

    if ( u.mag() < 1e-6 )
    {
        printf("Zero direction vector in MakeArrowhead!\n");
        return;
    }

    u.normalize();

    vec3d v, w;
    v.v[ u.minor_comp() ] = 1.0;
    w = cross( u, v );
    w.normalize();
    v = cross( w, u );
    v.normalize();

    vec3d p = ptip - len * u;
    vec3d p1 = p + fr * len * v;
    vec3d p2 = p + fr * len * w;
    vec3d p3 = p - fr * len * v;
    vec3d p4 = p - fr * len * w;

    pts.reserve( pts.size() + 18 );
    norms.reserve( norms.size() + 18 );

    // Base.  Wound backwards relative to the sides so the normal points away from the
    // tip, out of the closed pyramid.
    PushTri( p1, p3, p2, pts, norms );
    PushTri( p1, p4, p3, pts, norms );

    // Sides.
    PushTri( p1, p2, ptip, pts, norms );
    PushTri( p2, p3, ptip, pts, norms );
    PushTri( p3, p4, ptip, pts, norms );
    PushTri( p4, p1, ptip, pts, norms );
}

void MakeArrowhead( const vec3d &ptip, const vec3d &uref, double len, DrawObj &dobj )
{
    MakeArrowhead( ptip, uref, len, dobj.m_PntVec, dobj.m_NormVec );

    dobj.m_LineWidth = 1.0;
    dobj.m_Type = DrawObj::VSP_SHADED_TRIS;

    for ( int i = 0; i < 4; i++ )
    {
        dobj.m_MaterialInfo.Ambient[i] = 0.2f;
        dobj.m_MaterialInfo.Diffuse[i] = 0.1f;
        dobj.m_MaterialInfo.Specular[i] = 0.7f;
        dobj.m_MaterialInfo.Emission[i] = 0.0f;
    }
    dobj.m_MaterialInfo.Diffuse[3] = 0.5;
    dobj.m_MaterialInfo.Shininess = 5.0;

    dobj.m_GeomChanged = true;
}

void MakeCircle( const vec3d &pcen, const vec3d &norm, const vec3d &pstart, vector < vec3d > &pts, int nseg )
{
    pts.reserve( pts.size() + 2 * nseg );
    for ( int i = 0; i < nseg; i++ )
    {
        double theta = i * 2.0 * M_PI / nseg;
        pts.push_back( RotateArbAxis( pstart, theta, norm ) + pcen );
        theta = ( i + 1 ) * 2.0 * M_PI / nseg;
        pts.push_back( RotateArbAxis( pstart, theta, norm ) + pcen );
    }
}

void MakeCircle( const vec3d &pcen, const vec3d &norm, double rad, vector < vec3d > &pts, int nseg )
{
    vec3d n = norm;
    n.normalize();

    vec3d ref;
    ref.v[ n.minor_comp() ] = 1.0;

    vec3d v = cross( n, ref );
    v.normalize();
    vec3d u = cross( v, n );
    u.normalize();

    vec3d pstart = u * rad;

    MakeCircle( pcen, n, pstart, pts, nseg );

}

void MakeCircle( const vec3d &pcen, const vec3d &norm, double rad, DrawObj &dobj )
{
    MakeCircle( pcen, norm, rad, dobj.m_PntVec );

    dobj.m_LineWidth = 2.0;
    dobj.m_Type = DrawObj::VSP_LINES;
    dobj.m_LineColor = vec3d( 0, 0, 0 );
    dobj.m_GeomChanged = true;
}

void MakeCircleArrow( const vec3d &pcen, const vec3d &norm, double rad, double headlen, DrawObj &dobj, DrawObj &arrow )
{
    double lenfrac = 0.6;

    vec3d n = norm;
    n.normalize();

    vec3d ref;
    ref.v[ n.minor_comp() ] = 1.0;

    vec3d v = cross( n, ref );
    v.normalize();
    vec3d u = cross( v, n );
    u.normalize();

    vec3d pstart = u * rad;

    MakeCircle( pcen, n, pstart, dobj.m_PntVec );
    dobj.m_LineWidth = 2.0;
    dobj.m_Type = DrawObj::VSP_LINES;
    dobj.m_LineColor = vec3d( 0, 0, 0 );
    dobj.m_GeomChanged = true;


    vector < vec3d > arrowpts, arrownorms;
    MakeArrowhead( vec3d( 0, 0, 0 ), v, headlen * lenfrac, arrowpts, arrownorms );

    Matrix4d mat;
    mat.translatev( pcen + pstart );
    mat.rotate( atan( lenfrac * 0.5 ), n );
    mat.xformvec( arrowpts );
    mat.xformnormvec( arrownorms );

    arrow.m_PntVec.insert( arrow.m_PntVec.end(), arrowpts.begin(), arrowpts.end() );
    arrow.m_NormVec.insert( arrow.m_NormVec.end(), arrownorms.begin(), arrownorms.end() );

    arrow.m_LineWidth = 1.0;
    arrow.m_Type = DrawObj::VSP_SHADED_TRIS;

    for ( int i = 0; i < 4; i++ )
    {
        arrow.m_MaterialInfo.Ambient[i] = 0.2f;
        arrow.m_MaterialInfo.Diffuse[i] = 0.1f;
        arrow.m_MaterialInfo.Specular[i] = 0.7f;
        arrow.m_MaterialInfo.Emission[i] = 0.0f;
    }
    arrow.m_MaterialInfo.Diffuse[3] = 0.5f;
    arrow.m_MaterialInfo.Shininess = 5.0f;

    arrow.m_GeomChanged = true;
}

// A vector drawn at the magnitude of whatever it stands for can be shorter than the head
// that caps it, and MakeArrowhead builds the pyramid backwards from the tip -- so a head of
// fixed size on a short vector reaches past the tail and points the wrong way.  Cap the head
// at a fraction of the vector to keep it on the vector it belongs to.
void MakeArrowheads( const vector < vec3d > &pntvec, double len, DrawObj &dobj )
{
    for ( int i = 0; i < ( int )pntvec.size(); i += 2 )
    {
        const vec3d &tail = pntvec[i];
        const vec3d &tip = pntvec[i + 1];

        vec3d dir = tip - tail;
        double mag = dir.mag();

        // MakeArrowhead does not tolerate a zero direction vector.
        if ( mag < 1e-8 )
        {
            continue;
        }

        double headlen = len;
        if ( headlen > 0.3 * mag )
        {
            headlen = 0.3 * mag;
        }

        MakeArrowhead( tip, dir, headlen, dobj.m_PntVec, dobj.m_NormVec );
    }
}

void MakeDashedLine( const vec3d &pstart, const vec3d &pend, int ndash, vector < vec3d > &dashpts )
{
    int npt = 2 * ndash;
    dashpts.reserve( dashpts.size() + npt );

    vec3d dpt = ( pend - pstart ) * ( 1.0 / ( npt - 1 ) );
    for ( int i = 0; i < npt; i++ )
    {
        dashpts.push_back( pstart + static_cast < double > ( i ) * dpt );
    }
}

//====================== Constructor ======================//
DrawObj::DrawObj()
{
    m_VertexColorFlag = false;
    m_ColorScaleFlag = false;

    m_GeomID = "Default";

    m_Visible = true;
    m_VisibleDirFlag = false;
    m_VisibleDirBothFlag = true;
    m_VisibleDir = vec3d( 0, 0, 0 );
    m_VisTol = 1.0;

    m_GeomChanged = true;

    m_FlipNormals = false;

    m_Type = DrawObj::VSP_POINTS;

    m_Screen = DrawObj::VSP_MAIN_SCREEN;

    m_LineWidth = 1.0;
    m_LineColor = vec3d( 0, 0, 1 );

    m_StippleFactor = 10;
    m_StipplePattern = 0xAAAA;
    m_StippleFlag = false;

    m_PointSize = 10.0;
    m_PointColor = vec3d( 1, 0, 0 );

    m_TextSize = 0;

    m_Protractor.Step = DrawObj::VSP_PROTRACTOR_STEP_ZERO;

    m_Ruler.Step = DrawObj::VSP_RULER_STEP_ZERO;

    m_Probe.Step = DrawObj::VSP_PROBE_STEP_ZERO;

    m_MaterialInfo.Ambient[0] = m_MaterialInfo.Ambient[1] = 
        m_MaterialInfo.Ambient[2] = m_MaterialInfo.Ambient[3] = 1.0f;

    m_MaterialInfo.Diffuse[0] = m_MaterialInfo.Diffuse[1] = 
        m_MaterialInfo.Diffuse[2] = m_MaterialInfo.Diffuse[3] = 1.0f;

    m_MaterialInfo.Specular[0] = m_MaterialInfo.Specular[1] = 
        m_MaterialInfo.Specular[2] = m_MaterialInfo.Specular[3] = 1.0f;

    m_MaterialInfo.Emission[0] = m_MaterialInfo.Emission[1] = 
        m_MaterialInfo.Emission[2] = m_MaterialInfo.Emission[3] = 1.0f;

    m_MaterialInfo.Shininess = 1.0f;

    m_ClipLoc = vector< double >( 6, 0 );
    m_ClipFlag = vector< bool >( 6, false );
}

vec3d DrawObj::ColorWheel( double angle )
{
    // Returns rgb for an angle in degrees on color wheel
    // 0 degrees is Red, 120 degrees is Green, 240 degrees is Blue
    double r, g, b;

    if ( angle >= 0 && angle < 120 )
    {
        r = 1 - angle / 120;
        g = angle / 120;
        b = 0;
    }
    else if ( angle >= 120 && angle < 240 )
    {
        r = 0;
        g = 1 - ( angle - 120.0 ) / 120;
        b = ( angle - 120.0 ) / 120;
    }
    else if ( angle >= 240 && angle < 360 )
    {
        r = ( angle - 240.0 ) / 120.0;
        g = 0;
        b = 1 - ( angle - 240.0 ) / 120.0;
    }
    else
    {
        r = g = b = 0;
    }

    return vec3d( r, g, b );

}

// Petroff 10, M. A. Petroff, "Accessible Color Sequences for Data Visualization," arXiv:2107.02270.
// Any first N colors stay apart in normal vision and in simulated color vision deficiencies.
vec3d DrawObj::SequenceColor( int i )
{
    static const unsigned char rgb[ NUM_SEQUENCE_COLORS ][ 3 ] = {
        { 0x3F, 0x90, 0xDA }, // blue
        { 0xFF, 0xA9, 0x0E }, // orange
        { 0xBD, 0x1F, 0x01 }, // red
        { 0x94, 0xA4, 0xA2 }, // gray
        { 0x83, 0x2D, 0xB6 }, // purple
        { 0xA9, 0x6B, 0x59 }, // brown
        { 0xE7, 0x63, 0x00 }, // dark orange
        { 0xB9, 0xAC, 0x70 }, // tan
        { 0x71, 0x75, 0x81 }, // dark gray
        { 0x92, 0xDA, 0xDD }, // light blue
    };

    int k = i % NUM_SEQUENCE_COLORS;
    if ( k < 0 )
    {
        k += NUM_SEQUENCE_COLORS;
    }
    return vec3d( rgb[k][0] / 255.0, rgb[k][1] / 255.0, rgb[k][2] / 255.0 );
}

// The "glasbey_dark" set (glasbey_bw_minc_20_maxl_70) of colorcet 3.1.0: Glasbey et al.'s
// method (Color Research & Application 32(4), 2007) avoiding black and white, chroma at least
// 20 and lightness at most 70.  Colorcet, by P. Kovesi and others, is under CC-BY 4.0.
vec3d DrawObj::TagColor( int i )
{
    static const unsigned char rgb[ NUM_TAG_COLORS ][ 3 ] = {
        { 0xD6, 0x00, 0x00 }, { 0x8C, 0x3B, 0xFF }, { 0x01, 0x87, 0x00 }, { 0x00, 0xAC, 0xC6 },
        { 0xE6, 0xA5, 0x00 }, { 0xFF, 0x7E, 0xD1 }, { 0x6B, 0x00, 0x4F }, { 0x57, 0x3B, 0x00 },
        { 0x00, 0x56, 0x59 }, { 0x15, 0xE1, 0x8C }, { 0x00, 0x00, 0xDD }, { 0xA1, 0x75, 0x69 },
        { 0xBC, 0xB6, 0xFF }, { 0xBF, 0x03, 0xB8 }, { 0x64, 0x54, 0x72 }, { 0x79, 0x00, 0x00 },
        { 0x07, 0x74, 0xD8 }, { 0x72, 0x9A, 0x7C }, { 0xFF, 0x77, 0x52 }, { 0x00, 0x4B, 0x00 },
        { 0x8E, 0x7B, 0x01 }, { 0xF2, 0x00, 0x7B }, { 0x8E, 0xBA, 0x00 }, { 0xA5, 0x7B, 0xB8 },
        { 0x59, 0x01, 0xA3 }, { 0xE2, 0xAF, 0xAF }, { 0xA0, 0x3A, 0x52 }, { 0xA1, 0xC8, 0xC8 },
        { 0x9E, 0x4B, 0x00 }, { 0x54, 0x67, 0x44 }, { 0xBA, 0xC3, 0x89 }, { 0x5E, 0x7B, 0x87 },
        { 0x60, 0x38, 0x3B }, { 0x82, 0x87, 0xFF }, { 0x38, 0x00, 0x00 }, { 0xE2, 0x52, 0xFF },
        { 0x2F, 0x52, 0x82 }, { 0x7E, 0xCA, 0xFF }, { 0xC4, 0x66, 0x8E }, { 0x00, 0x80, 0x69 },
        { 0x91, 0x9E, 0xB6 }, { 0xCC, 0x74, 0x07 }, { 0x7E, 0x2A, 0x8E }, { 0x00, 0xBD, 0xA3 },
        { 0x2D, 0xB1, 0x52 }, { 0x4D, 0x33, 0xFF }, { 0x00, 0xE4, 0x00 }, { 0xFF, 0x00, 0xCD },
        { 0xC8, 0x57, 0x48 }, { 0xE4, 0x9C, 0xFF }, { 0x1C, 0xA1, 0xFF }, { 0x6E, 0x70, 0xAA },
        { 0xC8, 0x9A, 0x69 }, { 0x77, 0x56, 0x3B }, { 0x03, 0xDA, 0xE6 }, { 0xC1, 0xA3, 0xC3 },
        { 0xFF, 0x69, 0x89 }, { 0xBA, 0x00, 0xFD }, { 0x91, 0x52, 0x80 }, { 0x9E, 0x01, 0x74 },
        { 0x93, 0xA1, 0x4F }, { 0x36, 0x44, 0x24 }, { 0xAF, 0x6D, 0xFF }, { 0x59, 0x6D, 0x00 },
        { 0xFF, 0x31, 0x46 }, { 0x82, 0x80, 0x56 }, { 0x00, 0x6D, 0x2D }, { 0x89, 0x56, 0xAF },
        { 0x59, 0x49, 0xA3 }, { 0x77, 0x34, 0x16 }, { 0x85, 0xC3, 0x9A }, { 0x5E, 0x11, 0x23 },
        { 0xD4, 0x85, 0x80 }, { 0xA3, 0x28, 0x18 }, { 0x00, 0x87, 0xB1 }, { 0xCA, 0x00, 0x44 },
        { 0xFF, 0xA0, 0x56 }, { 0xEB, 0x4D, 0x00 }, { 0x6B, 0x97, 0x00 }, { 0x52, 0x85, 0x49 },
        { 0x75, 0x59, 0x00 }, { 0xC8, 0xC3, 0x3F }, { 0x91, 0xD3, 0x70 }, { 0x4B, 0x97, 0x93 },
        { 0x4D, 0x23, 0x0C }, { 0x60, 0x34, 0x5B }, { 0x83, 0x00, 0xCF }, { 0x8A, 0x00, 0x31 },
        { 0x9E, 0x6E, 0x31 }, { 0xAC, 0x83, 0x99 }, { 0xC6, 0x31, 0x89 }, { 0x01, 0x54, 0x38 },
        { 0x08, 0x6B, 0x83 }, { 0x87, 0xA8, 0xEB }, { 0x64, 0x66, 0xEF }, { 0xC3, 0x5D, 0xBA },
        { 0x01, 0x9E, 0x70 }, { 0x80, 0x50, 0x59 }, { 0x82, 0x6E, 0x8C }, { 0xB3, 0xBF, 0xDA },
        { 0xB8, 0x90, 0x28 }, { 0xFF, 0x97, 0xB1 }, { 0xA7, 0x93, 0xE1 }, { 0x69, 0x8C, 0xBD },
        { 0x4B, 0x4F, 0x01 }, { 0x48, 0x01, 0xCC }, { 0x60, 0x00, 0x6E }, { 0x44, 0x69, 0x66 },
        { 0x9C, 0x56, 0x42 }, { 0x7B, 0xAC, 0xB5 }, { 0xCD, 0x83, 0xBC }, { 0x00, 0x54, 0xC1 },
        { 0x7B, 0x2F, 0x4F }, { 0xFB, 0x7C, 0x00 }, { 0x34, 0xBF, 0x00 }, { 0xFF, 0x9C, 0x87 },
        { 0xE1, 0xB6, 0x69 }, { 0x52, 0x60, 0x77 }, { 0x5B, 0x3A, 0x7C }, { 0xED, 0xA5, 0xDA },
        { 0xEF, 0x52, 0xA3 }, { 0x5D, 0x7E, 0x69 }, { 0xC3, 0x77, 0x4F }, { 0xD1, 0x48, 0x67 },
        { 0x6E, 0x00, 0xEB }, { 0x1F, 0x34, 0x00 }, { 0xC1, 0x41, 0x03 }, { 0x6D, 0xD4, 0xC1 },
        { 0x46, 0x70, 0x9E }, { 0xA1, 0x01, 0xC3 }, { 0x0A, 0x82, 0x89 }, { 0xAF, 0xA5, 0x01 },
        { 0xA5, 0x5B, 0x6B }, { 0xFD, 0x77, 0xFF }, { 0x8A, 0x85, 0xAE }, { 0xC6, 0x7E, 0xE8 },
        { 0x9A, 0xAA, 0x85 }, { 0x87, 0x6B, 0xD8 }, { 0x01, 0xBA, 0xF6 }, { 0xAF, 0x5D, 0xD1 },
        { 0x59, 0x50, 0x2A }, { 0xB5, 0x00, 0x5E }, { 0x7C, 0xB5, 0x69 }, { 0x49, 0x85, 0xFF },
        { 0x00, 0xC1, 0x82 }, { 0xD1, 0x95, 0xAA }, { 0xA3, 0x4B, 0xA8 }, { 0xE2, 0x05, 0xE2 },
        { 0x16, 0xA3, 0x00 }, { 0x38, 0x2D, 0x00 }, { 0x83, 0x2F, 0x33 }, { 0x5D, 0x95, 0xAA },
        { 0x59, 0x0F, 0x00 }, { 0x7B, 0x46, 0x00 }, { 0x6E, 0x6E, 0x31 }, { 0x33, 0x57, 0x26 },
        { 0x4D, 0x60, 0xB5 }, { 0xA1, 0x95, 0x64 }, { 0x62, 0x3F, 0x28 }, { 0x44, 0xD4, 0x57 },
        { 0x70, 0xAA, 0xCF }, { 0x2D, 0x6B, 0x4D }, { 0x72, 0xAF, 0x9E }, { 0xFD, 0x15, 0x00 },
        { 0xD8, 0xB3, 0x91 }, { 0x79, 0x89, 0x3B }, { 0x7C, 0xC6, 0xD8 }, { 0xDB, 0x90, 0x36 },
        { 0xEB, 0x60, 0x5D }, { 0xEB, 0x5E, 0xD4 }, { 0xE4, 0x7B, 0xA7 }, { 0xA5, 0x6B, 0x97 },
        { 0x00, 0x97, 0x44 }, { 0xBA, 0x5E, 0x21 }, { 0xBC, 0xAC, 0x52 }, { 0x87, 0xD8, 0x2F },
        { 0x87, 0x34, 0x72 }, { 0xAE, 0xA8, 0xD1 }, { 0xE2, 0x8C, 0x62 }, { 0xD1, 0xB1, 0xEB },
        { 0x36, 0x42, 0x9E }, { 0x3A, 0xBD, 0xC1 }, { 0x66, 0x9C, 0x4D }, { 0x9E, 0x03, 0x99 },
        { 0x4D, 0x4D, 0x79 }, { 0x7B, 0x4B, 0x85 }, { 0xC3, 0x34, 0x31 }, { 0x8C, 0x66, 0x77 },
        { 0xAA, 0x00, 0x2D }, { 0x7E, 0x01, 0x75 }, { 0x01, 0x82, 0x4D }, { 0x72, 0x49, 0x67 },
        { 0x72, 0x77, 0x90 }, { 0x6E, 0x00, 0x99 }, { 0xA0, 0xBA, 0x52 }, { 0xE1, 0x6E, 0x31 },
        { 0xC4, 0x69, 0x70 }, { 0x6D, 0x5B, 0x95 }, { 0xA3, 0x3B, 0x74 }, { 0x31, 0x62, 0x00 },
        { 0x87, 0x00, 0x4F }, { 0x33, 0x57, 0x69 }, { 0xBA, 0x8C, 0x7C }, { 0x18, 0x59, 0xFF },
        { 0x90, 0x91, 0x01 }, { 0x2B, 0x8A, 0xD4 }, { 0x16, 0x26, 0xFF }, { 0x21, 0xD3, 0xFF },
        { 0xA3, 0x90, 0xAF }, { 0x8A, 0x6D, 0x4F }, { 0x5D, 0x21, 0x3D }, { 0xDB, 0x03, 0xB3 },
        { 0x6E, 0x56, 0xCA }, { 0x64, 0x28, 0x21 }, { 0xAC, 0x77, 0x00 }, { 0xA3, 0xBF, 0xF6 },
        { 0xB5, 0x83, 0x46 }, { 0x97, 0x38, 0xDB }, { 0xB1, 0x50, 0x93 }, { 0x72, 0x42, 0xA3 },
        { 0x87, 0x8E, 0xD1 }, { 0x89, 0x70, 0xB1 }, { 0x6B, 0xAF, 0x36 }, { 0x59, 0x79, 0xC8 },
        { 0xC6, 0x9E, 0xFF }, { 0x56, 0x83, 0x1A }, { 0x00, 0xD6, 0xA7 }, { 0x82, 0x46, 0x38 },
        { 0x11, 0x42, 0x1C }, { 0x59, 0xAA, 0x75 }, { 0x90, 0x5B, 0x01 }, { 0xF6, 0x44, 0x70 },
        { 0xFF, 0x97, 0x03 }, { 0xE1, 0x42, 0x31 }, { 0xBA, 0x91, 0xCF }, { 0x34, 0x57, 0x4D },
        { 0xF7, 0x80, 0x7C }, { 0x90, 0x34, 0x00 }, { 0xB3, 0xCD, 0x00 }, { 0x2D, 0x9E, 0xD3 },
        { 0x79, 0x8A, 0x9E }, { 0x50, 0x80, 0x7C }, { 0xC1, 0x36, 0xD6 }, { 0xEB, 0x05, 0x52 },
        { 0xB8, 0xAC, 0x7E }, { 0x48, 0x70, 0x31 }, { 0x83, 0x95, 0x64 }, { 0xD8, 0x9C, 0x89 },
        { 0x00, 0x64, 0xA3 }, { 0x4B, 0x90, 0x77 }, { 0x8E, 0x60, 0x97 }, { 0xFF, 0x52, 0x38 },
        { 0xA7, 0x42, 0x3B }, { 0x00, 0x6E, 0x70 }, { 0x97, 0x83, 0x3D }, { 0xDB, 0xAF, 0xC8 },
    };

    int k = i % NUM_TAG_COLORS;
    if ( k < 0 )
    {
        k += NUM_TAG_COLORS;
    }
    return vec3d( rgb[k][0] / 255.0, rgb[k][1] / 255.0, rgb[k][2] / 255.0 );
}

void DrawObj::SetTagMaterial( const vec3d & rgb )
{
    for ( int i = 0; i < 3; i++ )
    {
        m_MaterialInfo.Ambient[i] = 0.35f * ( float ) rgb.v[i];
        m_MaterialInfo.Diffuse[i] = 0.75f * ( float ) rgb.v[i];
        m_MaterialInfo.Specular[i] = 0.15f;
        m_MaterialInfo.Emission[i] = 0.0f;
    }
    m_MaterialInfo.Ambient[3] = 1.0f;
    m_MaterialInfo.Diffuse[3] = 1.0f;
    m_MaterialInfo.Specular[3] = 1.0f;
    m_MaterialInfo.Emission[3] = 1.0f;

    m_MaterialInfo.Shininess = 32.0f;
}

vec3d DrawObj::Color( int color )
{
    switch( color ) {
        case AQUA:
            return vec3d( 0.0, 1.0, 1.0 );
            break;
        case BLACK:
            return vec3d( 0.0, 0.0, 0.0 );
            break;
        case BLUE:
            return vec3d( 0.0, 0.0, 1.0 );
            break;
        case FUCHSIA:
            return vec3d( 1.0, 0.0, 1.0 );
            break;
        case GRAY:
            return vec3d( 0.5, 0.5, 0.5 );
            break;
        case GREEN:
            return vec3d( 0.0, 0.5, 0.0 );
            break;
        case LIME:
            return vec3d( 0.0, 1.0, 0.0 );
            break;
        case MAROON:
            return vec3d( 0.5, 0.0, 0.0 );
            break;
        case NAVY:
            return vec3d( 0.0, 0.0, 0.5 );
            break;
        case OLIVE:
            return vec3d( 0.5, 0.5, 0.0 );
            break;
        case PURPLE:
            return vec3d( 0.5, 0.0, 0.5 );
            break;
        case RED:
            return vec3d( 1.0, 0.0, 0.0 );
            break;
        case SILVER:
            return vec3d( 0.75, 0.75, 0.75 );
            break;
        case TEAL:
            return vec3d( 0.0, 0.5, 0.5 );
            break;
        case WHITE:
            return vec3d( 1.0, 1.0, 1.0 );
            break;
        case YELLOW:
            return vec3d( 1.0, 1.0, 0.0 );
            break;
        case ALICE_BLUE:
            return vec3d( 240, 248, 255 ) / 255.0;
            break;
        case ANTIQUE_WHITE:
            return vec3d( 250, 235, 215 ) / 255.0;
            break;
        case AQUA_MARINE:
            return vec3d( 127, 255, 212 ) / 255.0;
            break;
        case AZURE:
            return vec3d( 240, 255, 255 ) / 255.0;
            break;
        case BEIGE:
            return vec3d( 245, 245, 220 ) / 255.0;
            break;
        case BISQUE:
            return vec3d( 255, 228, 196 ) / 255.0;
            break;
        case BLANCHED_ALMOND:
            return vec3d( 255, 235, 205 ) / 255.0;
            break;
        case BLUE_VIOLET:
            return vec3d( 138, 43, 226 ) / 255.0;
            break;
        case BROWN:
            return vec3d( 165, 42, 42 ) / 255.0;
            break;
        case BURLY_WOOD:
            return vec3d( 222, 184, 135 ) / 255.0;
            break;
        case CADET_BLUE:
            return vec3d( 95, 158, 160 ) / 255.0;
            break;
        case CHARTREUSE:
            return vec3d( 127, 255, 0 ) / 255.0;
            break;
        case CHOCOLATE:
            return vec3d( 210, 105, 30 ) / 255.0;
            break;
        case CORAL:
            return vec3d( 255, 127, 80 ) / 255.0;
            break;
        case CORN_FLOWER_BLUE:
            return vec3d( 100, 149, 237 ) / 255.0;
            break;
        case CORN_SILK:
            return vec3d( 255, 248, 220 ) / 255.0;
            break;
        case CRIMSON:
            return vec3d( 220, 20, 60 ) / 255.0;
            break;
        case DARK_BLUE:
            return vec3d( 0, 0, 139 ) / 255.0;
            break;
        case DARK_CYAN:
            return vec3d( 0, 139, 139 ) / 255.0;
            break;
        case DARK_GOLDEN_ROD:
            return vec3d( 184, 134, 11 ) / 255.0;
            break;
        case DARK_GRAY:
            return vec3d( 169, 169, 169 ) / 255.0;
            break;
        case DARK_GREEN:
            return vec3d( 0, 100, 0 ) / 255.0;
            break;
        case DARK_KHAKI:
            return vec3d( 189, 183, 107 ) / 255.0;
            break;
        case DARK_MAGENTA:
            return vec3d( 139, 0, 139 ) / 255.0;
            break;
        case DARK_OLIVE_GREEN:
            return vec3d( 85, 107, 47 ) / 255.0;
            break;
        case DARK_ORANGE:
            return vec3d( 255, 140, 0 ) / 255.0;
            break;
        case DARK_ORCHID:
            return vec3d( 153, 50, 204 ) / 255.0;
            break;
        case DARK_RED:
            return vec3d( 139, 0, 0 ) / 255.0;
            break;
        case DARK_SALMON:
            return vec3d( 233, 150, 122 ) / 255.0;
            break;
        case DARK_SEA_GREEN:
            return vec3d( 143, 188, 143 ) / 255.0;
            break;
        case DARK_SLATE_BLUE:
            return vec3d( 72, 61, 139 ) / 255.0;
            break;
        case DARK_SLATE_GRAY:
            return vec3d( 47, 79, 79 ) / 255.0;
            break;
        case DARK_TURQUOISE:
            return vec3d( 0, 206, 209 ) / 255.0;
            break;
        case DARK_VIOLET:
            return vec3d( 148, 0, 211 ) / 255.0;
            break;
        case DEEP_PINK:
            return vec3d( 255, 20, 147 ) / 255.0;
            break;
        case DEEP_SKY_BLUE:
            return vec3d( 0, 191, 255 ) / 255.0;
            break;
        case DIM_GRAY:
            return vec3d( 105, 105, 105 ) / 255.0;
            break;
        case DODGER_BLUE:
            return vec3d( 30, 144, 255 ) / 255.0;
            break;
        case FIREBRICK:
            return vec3d( 178, 34, 34 ) / 255.0;
            break;
        case FLORAL_WHITE:
            return vec3d( 255, 250, 240 ) / 255.0;
            break;
        case FOREST_GREEN:
            return vec3d( 34, 139, 34 ) / 255.0;
            break;
        case GAINSBORO:
            return vec3d( 220, 220, 220 ) / 255.0;
            break;
        case GHOST_WHITE:
            return vec3d( 248, 248, 255 ) / 255.0;
            break;
        case GOLD:
            return vec3d( 255, 215, 0 ) / 255.0;
            break;
        case GOLDEN_ROD:
            return vec3d( 218, 165, 32 ) / 255.0;
            break;
        case GREEN_YELLOW:
            return vec3d( 173, 255, 47 ) / 255.0;
            break;
        case HONEYDEW:
            return vec3d( 240, 255, 240 ) / 255.0;
            break;
        case HOT_PINK:
            return vec3d( 255, 105, 180 ) / 255.0;
            break;
        case INDIAN_RED:
            return vec3d( 205, 92, 92 ) / 255.0;
            break;
        case INDIGO:
            return vec3d( 75, 0, 130 ) / 255.0;
            break;
        case IVORY:
            return vec3d( 255, 255, 240 ) / 255.0;
            break;
        case KHAKI:
            return vec3d( 240, 230, 140 ) / 255.0;
            break;
        case LAVENDER:
            return vec3d( 230, 230, 250 ) / 255.0;
            break;
        case LAVENDER_BLUSH:
            return vec3d( 255, 240, 245 ) / 255.0;
            break;
        case LAWN_GREEN:
            return vec3d( 124, 252, 0 ) / 255.0;
            break;
        case LEMON_CHIFFON:
            return vec3d( 255, 250, 205 ) / 255.0;
            break;
        case LIGHT_BLUE:
            return vec3d( 173, 216, 230 ) / 255.0;
            break;
        case LIGHT_CORAL:
            return vec3d( 240, 128, 128 ) / 255.0;
            break;
        case LIGHT_CYAN:
            return vec3d( 224, 255, 255 ) / 255.0;
            break;
        case LIGHT_GOLDEN_ROD_YELLOW:
            return vec3d( 250, 250, 210 ) / 255.0;
            break;
        case LIGHT_GRAY:
            return vec3d( 211, 211, 211 ) / 255.0;
            break;
        case LIGHT_GREEN:
            return vec3d( 144, 238, 144 ) / 255.0;
            break;
        case LIGHT_PINK:
            return vec3d( 255, 182, 193 ) / 255.0;
            break;
        case LIGHT_SALMON:
            return vec3d( 255, 160, 122 ) / 255.0;
            break;
        case LIGHT_SEA_GREEN:
            return vec3d( 32, 178, 170 ) / 255.0;
            break;
        case LIGHT_SKY_BLUE:
            return vec3d( 135, 206, 250 ) / 255.0;
            break;
        case LIGHT_SLATE_GRAY:
            return vec3d( 119, 136, 153 ) / 255.0;
            break;
        case LIGHT_STEEL_BLUE:
            return vec3d( 176, 196, 222 ) / 255.0;
            break;
        case LIGHT_YELLOW:
            return vec3d( 255, 255, 224 ) / 255.0;
            break;
        case LIME_GREEN:
            return vec3d( 50, 205, 50 ) / 255.0;
            break;
        case LINEN:
            return vec3d( 250, 240, 230 ) / 255.0;
            break;
        case MEDIUM_AQUA_MARINE:
            return vec3d( 102, 205, 170 ) / 255.0;
            break;
        case MEDIUM_BLUE:
            return vec3d( 0, 0, 205 ) / 255.0;
            break;
        case MEDIUM_ORCHID:
            return vec3d( 186, 85, 211 ) / 255.0;
            break;
        case MEDIUM_PURPLE:
            return vec3d( 147, 112, 219 ) / 255.0;
            break;
        case MEDIUM_SEA_GREEN:
            return vec3d( 60, 179, 113 ) / 255.0;
            break;
        case MEDIUM_SLATE_BLUE:
            return vec3d( 123, 104, 238 ) / 255.0;
            break;
        case MEDIUM_SPRING_GREEN:
            return vec3d( 0, 250, 154 ) / 255.0;
            break;
        case MEDIUM_TURQUOISE:
            return vec3d( 72, 209, 204 ) / 255.0;
            break;
        case MEDIUM_VIOLET_RED:
            return vec3d( 199, 21, 133 ) / 255.0;
            break;
        case MIDNIGHT_BLUE:
            return vec3d( 25, 25, 112 ) / 255.0;
            break;
        case MINT_CREAM:
            return vec3d( 245, 255, 250 ) / 255.0;
            break;
        case MISTY_ROSE:
            return vec3d( 255, 228, 225 ) / 255.0;
            break;
        case MOCCASIN:
            return vec3d( 255, 228, 181 ) / 255.0;
            break;
        case NAVAJO_WHITE:
            return vec3d( 255, 222, 173 ) / 255.0;
            break;
        case OLD_LACE:
            return vec3d( 253, 245, 230 ) / 255.0;
            break;
        case OLIVE_DRAB:
            return vec3d( 107, 142, 35 ) / 255.0;
            break;
        case ORANGE:
            return vec3d( 255, 165, 0 ) / 255.0;
            break;
        case ORANGE_RED:
            return vec3d( 255, 69, 0 ) / 255.0;
            break;
        case ORCHID:
            return vec3d( 218, 112, 214 ) / 255.0;
            break;
        case PALE_GOLDEN_ROD:
            return vec3d( 238, 232, 170 ) / 255.0;
            break;
        case PALE_GREEN:
            return vec3d( 152, 251, 152 ) / 255.0;
            break;
        case PALE_TURQUOISE:
            return vec3d( 175, 238, 238 ) / 255.0;
            break;
        case PALE_VIOLET_RED:
            return vec3d( 219, 112, 147 ) / 255.0;
            break;
        case PAPAYA_WHIP:
            return vec3d( 255, 239, 213 ) / 255.0;
            break;
        case PEACH_PUFF:
            return vec3d( 255, 218, 185 ) / 255.0;
            break;
        case PERU:
            return vec3d( 205, 133, 63 ) / 255.0;
            break;
        case PINK:
            return vec3d( 255, 192, 203 ) / 255.0;
            break;
        case PLUM:
            return vec3d( 221, 160, 221 ) / 255.0;
            break;
        case POWDER_BLUE:
            return vec3d( 176, 224, 230 ) / 255.0;
            break;
        case ROSY_BROWN:
            return vec3d( 188, 143, 143 ) / 255.0;
            break;
        case ROYAL_BLUE:
            return vec3d( 65, 105, 225 ) / 255.0;
            break;
        case SADDLE_BROWN:
            return vec3d( 139, 69, 19 ) / 255.0;
            break;
        case SALMON:
            return vec3d( 250, 128, 114 ) / 255.0;
            break;
        case SANDY_BROWN:
            return vec3d( 244, 164, 96 ) / 255.0;
            break;
        case SEA_GREEN:
            return vec3d( 46, 139, 87 ) / 255.0;
            break;
        case SEA_SHELL:
            return vec3d( 255, 245, 238 ) / 255.0;
            break;
        case SIENNA:
            return vec3d( 160, 82, 45 ) / 255.0;
            break;
        case SKY_BLUE:
            return vec3d( 135, 206, 235 ) / 255.0;
            break;
        case SLATE_BLUE:
            return vec3d( 106, 90, 205 ) / 255.0;
            break;
        case SLATE_GRAY:
            return vec3d( 112, 128, 144 ) / 255.0;
            break;
        case SNOW:
            return vec3d( 255, 250, 250 ) / 255.0;
            break;
        case SPRING_GREEN:
            return vec3d( 0, 255, 127 ) / 255.0;
            break;
        case STEEL_BLUE:
            return vec3d( 70, 130, 180 ) / 255.0;
            break;
        case TAN:
            return vec3d( 210, 180, 140 ) / 255.0;
            break;
        case THISTLE:
            return vec3d( 216, 191, 216 ) / 255.0;
            break;
        case TOMATO:
            return vec3d( 255, 99, 71 ) / 255.0;
            break;
        case TURQUOISE:
            return vec3d( 64, 224, 208 ) / 255.0;
            break;
        case VIOLET:
            return vec3d( 238, 130, 238 ) / 255.0;
            break;
        case WHEAT:
            return vec3d( 245, 222, 179 ) / 255.0;
            break;
        case WHITE_SMOKE:
            return vec3d( 245, 245, 245 ) / 255.0;
            break;
        case YELLOW_GREEN:
            return vec3d( 154, 205, 50 ) / 255.0;
            break;
        default:
            return vec3d( 0.0, 0.0, 0.0 );
            break;
    }
}

vec3d DrawObj::qualityColorRamp( double t )
{
    if ( t < 0.0 )
    {
        t = 0.0;
    }
    if ( t > 1.0 )
    {
        t = 1.0;
    }

    // Red to yellow over the first half, yellow to green over the second.
    if ( t < 0.5 )
    {
        return vec3d( 1.0, 2.0 * t, 0.0 );
    }

    return vec3d( 2.0 - 2.0 * t, 1.0, 0.0 );
}

int DrawObj::reasonColorMap( int reason )
{
    switch( reason ) {
        case vsp::NO_REASON:
            return DrawObj::WHITE;
            break;
        case vsp::MAX_LEN_CONSTRAINT:
            return DrawObj::TOMATO;
            break;
        case vsp::CURV_GAP:
            return DrawObj::LIME_GREEN;
            break;
        case vsp::CURV_NCIRCSEG:
            return DrawObj::DODGER_BLUE;
            break;
        case vsp::SOURCES:
            return DrawObj::MAGENTA;
            break;
        case vsp::SURF_WIDTH:
            return DrawObj::DARK_ORANGE;
            break;
        case vsp::MIN_LEN_CONSTRAINT:
            return DrawObj::BLACK;
            break;
        case vsp::MIN_LEN_CONSTRAINT_CURV_GAP:
            return DrawObj::GREEN;
            break;
        case vsp::MIN_LEN_CONSTRAINT_CURV_NCIRCSEG:
            return DrawObj::DARK_BLUE;
            break;
        case vsp::MIN_LEN_CONSTRAINT_SOURCES:
            return DrawObj::BLACK;
            break;
        case vsp::MIN_LEN_CONSTRAINT_SURF_WIDTH:
            return DrawObj::BROWN;
            break;
        case vsp::GROW_LIMIT_MAX_LEN_CONSTRAINT:
            return DrawObj::TOMATO;
            break;
        case vsp::GROW_LIMIT_CURV_GAP:
            return DrawObj::LIGHT_GREEN;
            break;
        case vsp::GROW_LIMIT_CURV_NCIRCSEG:
            return DrawObj::LIGHT_SKY_BLUE;
            break;
        case vsp::GROW_LIMIT_SOURCES:
            return DrawObj::VIOLET;
            break;
        case vsp::GROW_LIMIT_SURF_WIDTH:
            return DrawObj::GOLD;
            break;
        case vsp::GROW_LIMIT_MIN_LEN_CONSTRAINT:
            return DrawObj::LIGHT_SALMON;
            break;
        case vsp::GROW_LIMIT_MIN_LEN_CONSTRAINT_CURV_GAP:
            return DrawObj::LIGHT_GREEN;
            break;
        case vsp::GROW_LIMIT_MIN_LEN_CONSTRAINT_CURV_NCIRCSEG:
            return DrawObj::LIGHT_SKY_BLUE;
            break;
        case vsp::GROW_LIMIT_MIN_LEN_CONSTRAINT_SOURCES:
            return DrawObj::VIOLET;
            break;
        case vsp::GROW_LIMIT_MIN_LEN_CONSTRAINT_SURF_WIDTH:
            return DrawObj::GOLD;
            break;
        default:
            return DrawObj::BLACK;
            break;
    }
}

#include <type_traits>
// Guard the rule-of-zero cleanup: a user-declared destructor or copy operation would silently
// suppress the implicit move operations that vector<DrawObj> relies on to avoid deep copies.
static_assert( std::is_nothrow_move_constructible< DrawObj >::value, "DrawObj must be nothrow move constructible" );
static_assert( std::is_nothrow_move_assignable< DrawObj >::value, "DrawObj must be nothrow move assignable" );
