//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifdef WIN32
#define _HAS_STD_BYTE 0
#include <windows.h>
#endif

#include <cmath>
#include <vector>
#include <algorithm>
#include <cfloat>
#include <cstdlib>
#include <list>
#include <set>
#include <string>
#include <unordered_set>

#include "Vehicle.h"
#include "VehicleMgr.h"

#include "TMesh.h"
#include "PGMesh.h"
#include "TMeshSweptVolume.h"

#include "tri_tri_intersect.h"
#include "predicates.h"
#include "Mathematics/ConvexHull3.h"
#include "Mathematics/DistRay3Triangle3.h"
#include "Mathematics/Ray.h"
#include "Mathematics/Triangle.h"

#include "Geom.h"
#include "SubSurfaceMgr.h"
#include "MeshTagBuilder.h"

#include "triangle.h"
#include "triangle_api.h"


#include "delabella.h"
#include "StlHelper.h"
#include "DegenGeom.h"
#include "APIDefines.h"
#include "BndBox.h"
#include "Matrix4d.h"
#include "ParmContainer.h"
#include "ResultsMgr.h"
#include "SubSurface.h"
#include "Vec2d.h"
#include "Vec3d.h"


void CreateTMeshVecFromPts( const Geom * geom,
                            vector < TMesh* > & TMeshVec,
                            const vector< vector<vec3d> > & pnts,
                            const vector< vector<vec3d> > & uw_pnts,
                            int n_ref,
                            int indx, int platenum, int surftype, int cfdsurftype,
                            bool thicksurf, bool flipnormal, bool skipnegflipnormal,
                            int &iQuad, bool flatpatch )
{
    TMeshVec.push_back( new TMesh() );
    int itmesh = TMeshVec.size() - 1;
    TMeshVec[itmesh]->LoadGeomAttributes( geom );
    TMeshVec[itmesh]->m_SurfCfdType = cfdsurftype;
    TMeshVec[itmesh]->m_ThickSurf = thicksurf;
    TMeshVec[itmesh]->m_FlatPatch = flatpatch;
    TMeshVec[itmesh]->m_SurfType = surftype;
    TMeshVec[itmesh]->m_SurfNum = indx;
    TMeshVec[itmesh]->m_CopyIndex = geom->GetSurfCopyIndx( indx );
    TMeshVec[itmesh]->m_PlateNum = platenum;
    TMeshVec[itmesh]->m_UWPnts = uw_pnts;
    TMeshVec[itmesh]->m_XYZPnts = pnts;
    TMeshVec[itmesh]->m_Wmin = uw_pnts[0][0].y();
    TMeshVec[itmesh]->m_Uscale = geom->GetUMax( indx );
    TMeshVec[itmesh]->m_Wscale = geom->GetWMax( indx );;

    if ( !skipnegflipnormal && cfdsurftype == vsp::CFD_NEGATIVE )
    {
        flipnormal = !flipnormal;
    }

    if ( !BuildTMeshTris( TMeshVec[itmesh], flipnormal, geom->GetWMax( indx ), platenum, n_ref, iQuad ) )
    {
        // Nothing in this patch had any area, so there is no surface here to carry forward.
        delete TMeshVec[itmesh];
        TMeshVec.pop_back();
    }
}

void CreateTMeshVecFromPts( const Geom * geom,
                            vector < TMesh* > & TMeshVec,
                            const vector< vector<vec3d> > & pnts,
                            const vector< vector<vec3d> > & uw_pnts,
                            int n_ref,
                            int indx, int platenum, int surftype, int cfdsurftype,
                            bool thicksurf, bool flipnormal, bool skipnegflipnormal,
                            int iustart, int iuend,
                            int &iQuad, bool flatpatch )
{
    vector< vector < vec3d > > pnts_subset;
    vector< vector < vec3d > > uw_pnts_subset;

    int n = iuend - iustart + 1;

    pnts_subset.reserve( n );
    uw_pnts_subset.reserve( n );

    for ( int iu = iustart; iu <= iuend; iu++ )
    {
        pnts_subset.push_back( pnts[iu] );
        uw_pnts_subset.push_back( uw_pnts[iu] );
    }

    CreateTMeshVecFromPts( geom,
                           TMeshVec,
                           pnts_subset, uw_pnts_subset,
                           n_ref,
                           indx, platenum, surftype, cfdsurftype,
                           thicksurf, flipnormal, skipnegflipnormal,
                           iQuad, flatpatch );
}

void CreateTMeshVecFromPtsCheckFlat( const Geom * geom,
                                     vector < TMesh* > & TMeshVec,
                                     const vector< vector<vec3d> > & pnts,
                                     const vector< vector<vec3d> > & uw_pnts,
                                     int n_ref,
                                     int indx, int platenum, int surftype, int cfdsurftype,
                                     bool thicksurf, bool flipnormal, bool skipnegflipnormal, int &iQuad )
{
    // Comparing on distance squared between two normal vectors.
    double tol = 1e-12;

    int nu = pnts.size();
    if ( nu > 1 )
    {
        int nv = pnts[0].size();
        if ( nv > 1 )
        {
            // Build normal vectors.
            vector < vector < vec3d > > nvec;
            nvec.resize( nu - 1 );
            for ( int i = 0; i < nu - 1; i++ )
            {
                nvec[i].resize( nv - 1 );
                for ( int j = 0; j < nv - 1; j++ )
                {
                    vec3d u = pnts[ i + 1 ][ j + 1 ] - pnts[ i ][ j ];
                    vec3d v = pnts[ i + 1 ][ j ] - pnts[ i ][ j + 1 ];
                    vec3d n = cross( u, v );
                    n.normalize();

                    nvec[i][j] = n;
                }
            }

            // Check for planar strips.
            vector < bool > chordwise_flat( nu - 1, true );
            for ( int i = 0; i < nu - 1; i++ )
            {
                for ( int j = 1; j < nv - 1; j++ )
                {
                    if ( dist_squared( nvec[ i ][ 0 ],  nvec[ i ][ j ] ) > tol )
                    {
                        chordwise_flat[ i ] = false;
                        break;
                    }
                }
            }

            // Build spanwise extent of planar strips.
            vector < bool > spanwise_flat_match( nu - 1, false );
            spanwise_flat_match[ 0 ] = 0;
            for ( int i = 1; i < nu - 1; i++ )
            {
                if ( chordwise_flat[ i ] && chordwise_flat[ i - 1 ] &&
                     dist_squared( nvec[ i ][ 0 ], nvec[ i - 1 ][ 0 ] ) < tol )
                {
                    spanwise_flat_match[ i ] = true;
                }
            }


            int iustart = 0;
            while ( iustart < nu - 1 )
            {
                bool flatpatch = chordwise_flat[ iustart ];

                int iuend = iustart + 1;
                while ( iuend < nu - 1 && spanwise_flat_match[ iuend ] == flatpatch )
                {
                    iuend++;
                }

                size_t nbefore = TMeshVec.size();

                CreateTMeshVecFromPts( geom,
                                       TMeshVec,
                                       pnts,
                                       uw_pnts,
                                       n_ref,
                                       indx, platenum, surftype, cfdsurftype,
                                       thicksurf, flipnormal, skipnegflipnormal,
                                       iustart, iuend,
                                       iQuad, flatpatch );

                // Over-ride some variable copies to full range rather than patch subset.
                //
                // A strip whose triangles all enclose no area adds nothing at all, so there
                // is not always a new TMesh to override.  Without this check back() is
                // either an earlier, already finished TMesh -- whose points would be
                // replaced with this strip's -- or, on the first strip, the back of an
                // empty vector.
                if ( TMeshVec.size() > nbefore )
                {
                    TMeshVec.back()->m_UWPnts = uw_pnts;
                    TMeshVec.back()->m_XYZPnts = pnts;
                    TMeshVec.back()->m_Wmin = uw_pnts[0][0].y();
                }

                iustart = iuend;
            }
        }
        else
        {
            CreateTMeshVecFromPts( geom,
                                   TMeshVec,
                                   pnts,
                                   uw_pnts,
                                   n_ref,
                                   indx, platenum, surftype, cfdsurftype,
                                   thicksurf, flipnormal, skipnegflipnormal,
                                   iQuad, false );
        }
    }
    else
    {
        CreateTMeshVecFromPts( geom,
                               TMeshVec,
                               pnts,
                               uw_pnts,
                               n_ref,
                               indx, platenum, surftype, cfdsurftype,
                               thicksurf, flipnormal, skipnegflipnormal,
                               iQuad, false );
    }
}


bool BuildTMeshTris( TMesh *tmesh, bool flipnormal, double wmax, int platenum, int n_ref, int &iQuad  )
{
    // Below this a section of the patch is taken to enclose nothing.
    //
    // It is an area, in the model's own units, and it is meant to catch a patch that has
    // collapsed rather than one that is merely small.  At 1e-12 it caught only the sections
    // that had collapsed exactly; sections a hundred times larger than that -- still measuring
    // zero across two of their three dimensions -- passed, and were meshed into hundreds of
    // triangles with no area for the solver to do anything with.
    double areatol = 1.0e-9;

    // The edge length below which a triangle is not built at all.  This is a LENGTH, in the
    // model's own units, and is a different question from the area test above -- it was
    // left at its long standing value when that one was loosened, because raising it would
    // quietly raise the minimum edge length for every quad of every patch this function
    // builds, not just for the collapsed sections the area test is aimed at.
    double edgetol = 1.0e-12;

    vector< vector<vec3d> > *pnts = &(tmesh->m_XYZPnts);
    vector< vector<vec3d> > *uw_pnts = &(tmesh->m_UWPnts);

    // Two points meant to coincide can differ in the last bits of their coordinates, so far from
    // the origin the tolerance grows with them.  A fuselage 30000 long puts its tail point an
    // ULP of 3.6e-12 from where its last ring of points collapses.
    double maxcoord = 0.0;
    for ( int j = 0; j < (*pnts).size(); j++ )
    {
        for ( int k = 0; k < (*pnts)[j].size(); k++ )
        {
            vec3d p = (*pnts)[j][k];
            maxcoord = std::max( maxcoord, std::max( std::abs( p.x() ), std::max( std::abs( p.y() ), std::abs( p.z() ) ) ) );
        }
    }
    edgetol = std::max( edgetol, 64.0 * DBL_EPSILON * maxcoord );

    vec3d norm;
    vec3d v0, v1, v2, v3;
    vec3d uw0, uw1, uw2, uw3;
    vec3d d21, d01, d03, d23, d20, d31;

    // jref and kref count quads from ref_start without wrapping, so a run of them is a plain
    // interval.  ref_start is a multiple of 2^n_ref, so halving keeps every coarsening pair aligned.
    int ref_start = 1 << ( n_ref + 2 );

    int nj = (*pnts).size();
    int nk = (*pnts)[0].size();

    // Find first non-degenerate j section.
    int firstj = -1;
    for ( int j = 0; j < nj - 1; j++ )
    {
        double areaj = 0.0;

        for ( int k = 0; k < nk - 1; k++ )
        {
            v0 = (*pnts)[j][k];
            v1 = (*pnts)[j + 1][k];
            v2 = (*pnts)[j + 1][k + 1];
            v3 = (*pnts)[j][k + 1];

            areaj += area( v0, v1, v2 ) + area( v0, v2, v3 );
        }
        if ( areaj > areatol )
        {
            firstj = j;
            break;
        }
    }

    // Find last non-degenerate j section.
    int lastj = -1;
    for ( int j = nj - 2; j >= 0; j-- )
    {
        double areaj = 0.0;

        for ( int k = 0; k < nk - 1; k++ )
        {
            v0 = (*pnts)[j][k];
            v1 = (*pnts)[j + 1][k];
            v2 = (*pnts)[j + 1][k + 1];
            v3 = (*pnts)[j][k + 1];

            areaj += area( v0, v1, v2 ) + area( v0, v2, v3 );
        }
        if ( areaj > areatol )
        {
            lastj = j;
            break;
        }
    }

    // Every section of this patch is degenerate, so there is nothing here to build.
    //
    // The patch is real geometry -- it is a flat end of a body, whose plate representation
    // collapses onto a line -- but as a plate it encloses no area, and the lines below would
    // read uw_pnts[ -1 ] looking for the first section that does.  That read landed outside
    // the vector and took whatever was in front of it, which sometimes brought the export
    // down and otherwise fed a made up value into the mesh without saying so.
    //
    // Saying no here leaves the patch out.  A patch with no area contributes no triangles
    // either way; the difference is that it is now left out deliberately.
    if ( firstj < 0 || lastj < 0 )
    {
        return false;
    }

    // Use degenerate j sections to find u to set condition
    double umin = (*uw_pnts)[ firstj ][ 0 ].x();
    double umax = (*uw_pnts)[ lastj + 1 ][ nk - 1 ].x();
    double umid = 0.5 * ( umin + umax );

    // Pick the diagonal of each quad.
    vector< vector< bool > > evenvec( nj - 1, vector< bool >( nk - 1 ) );
    for ( int j = 0; j < nj - 1; j++ )
    {
        for ( int k = 0; k < nk - 1; k++ )
        {
            uw0 = (*uw_pnts)[j][k];
            uw1 = (*uw_pnts)[j + 1][k];
            uw2 = (*uw_pnts)[j + 1][k + 1];
            uw3 = (*uw_pnts)[j][k + 1];

            double quadrant = ( uw0.y() + uw1.y() + uw2.y() + uw3.y() ) / wmax; // * 4 * 0.25 canceled.
            double uave = ( uw0.x() + uw1.x() + uw2.x() + uw3.x() ) / 4.0;

            // Set up evencorners based on quadrants 0 and 2.
            bool evencorners = ( ( quadrant > 0 && quadrant < 1 ) || ( quadrant > 2 && quadrant < 3 ) );

            // Flip evencorners for second half of u.
            if ( uave > umid )
            {
                evencorners = !evencorners;
            }

            // Flip evencorners for every other degenerate plate (handles cruciform).
            if ( platenum % 2 )
            {
                evencorners = !evencorners;
            }

            evenvec[ j ][ k ] = evencorners;
        }
    }

    // Where a row collapses, two neighboring quads can split into the same triangle, wound
    // opposite ways.  Split both on their other diagonal instead.
    BndBox box;
    box.Update( *pnts );
    double ptol = 1.0e-9 * box.GetLargestDist();
    double ptol2 = ptol * ptol;

    vector< vector< bool > > swapvec( nj - 1, vector< bool >( nk - 1, false ) );
    for ( int j = 0; j < nj - 1; j++ )
    {
        for ( int ka = 0; ka < nk - 1; ka++ )
        {
            int kb = ka + 1;
            if ( kb == nk - 1 )
            {
                // Pair the last quad with the first across the seam of a closed surface.
                if ( dist_squared( (*pnts)[j][0], (*pnts)[j][nk - 1] ) > ptol2 ||
                     dist_squared( (*pnts)[j + 1][0], (*pnts)[j + 1][nk - 1] ) > ptol2 )
                {
                    continue;
                }
                kb = 0;
            }

            if ( kb == ka )
            {
                continue;
            }

            // A collapsed shared edge leaves each quad one triangle, apart from the other.
            if ( dist_squared( (*pnts)[j][ka + 1], (*pnts)[j + 1][ka + 1] ) <= ptol2 )
            {
                continue;
            }

            // Third corner of each quad's triangle on the edge the two share.
            vec3d pa = (*pnts)[j + 1][ka];
            if ( evenvec[ j ][ ka ] )
            {
                pa = (*pnts)[j][ka];
            }

            vec3d pb = (*pnts)[j][kb + 1];
            if ( evenvec[ j ][ kb ] )
            {
                pb = (*pnts)[j + 1][kb + 1];
            }

            if ( dist_squared( pa, pb ) <= ptol2 )
            {
                swapvec[ j ][ ka ] = true;
                swapvec[ j ][ kb ] = true;
            }
        }
    }

    // A fan is the run of triangles left where a row of quads collapses onto one point.  It
    // never crosses a boundary line: either end of the parameter domain, a line at an integer
    // parameter (a patch boundary), or the middle W line (wing leading edge, body top).
    vector < bool > jbound( nj, false );
    for ( int j = 0; j < nj; j++ )
    {
        double u = (*uw_pnts)[ j ][ 0 ].x();
        jbound[ j ] = ( j == 0 || j == nj - 1 || std::abs( u - std::round( u ) ) < 1.0e-9 );
    }

    vector < bool > kbound( nk, false );
    for ( int k = 0; k < nk; k++ )
    {
        double w = (*uw_pnts)[ 0 ][ k ].y();
        kbound[ k ] = ( k == 0 || k == nk - 1 || 2 * k == nk - 1 || std::abs( w - std::round( w ) ) < 1.0e-9 );
    }

    // First line of the block of quads each quad sits in, between consecutive boundary lines.
    vector < int > jblock( nj - 1, 0 );
    for ( int j = 1; j < nj - 1; j++ )
    {
        if ( jbound[ j ] )
        {
            jblock[ j ] = j;
        }
        else
        {
            jblock[ j ] = jblock[ j - 1 ];
        }
    }

    vector < int > kblock( nk - 1, 0 );
    for ( int k = 1; k < nk - 1; k++ )
    {
        if ( kbound[ k ] )
        {
            kblock[ k ] = k;
        }
        else
        {
            kblock[ k ] = kblock[ k - 1 ];
        }
    }

    int iQuad0 = iQuad;

    int jref = ref_start;
    for ( int j = 0; j < nj - 1; j++ )
    {
        int kref = ref_start;
        for ( int k = 0; k < nk - 1; k++ )
        {
            v0 = (*pnts)[j][k];
            v1 = (*pnts)[j + 1][k];
            v2 = (*pnts)[j + 1][k + 1];
            v3 = (*pnts)[j][k + 1];

            uw0 = (*uw_pnts)[j][k];
            uw1 = (*uw_pnts)[j + 1][k];
            uw2 = (*uw_pnts)[j + 1][k + 1];
            uw3 = (*uw_pnts)[j][k + 1];

            d21 = v2 - v1;
            d01 = v0 - v1;
            d03 = v0 - v3;
            d23 = v2 - v3;

            bool evencorners = evenvec[ j ][ k ];
            if ( swapvec[ j ][ k ] )
            {
                evencorners = !evencorners;
            }

            // Which of the quad's two triangles were built.
            bool built_a = false;
            bool built_b = false;

            if ( evencorners )
            {
                d20 = v2 - v0;
                if ( d21.mag() > edgetol && d01.mag() > edgetol && d20.mag() > edgetol )
                {
                    norm = cross( d21, d01 );
                    norm.normalize();
                    if ( flipnormal )
                    {
                        built_a = tmesh->AddTri( v0, v2, v1, norm * -1, uw0, uw2, uw1, iQuad, jref, kref );
                    }
                    else
                    {
                        built_a = tmesh->AddTri( v0, v1, v2, norm, uw0, uw1, uw2, iQuad, jref, kref );
                    }
                }

                // Keep a re-split quad's triangles from merging back into it.
                if ( swapvec[ j ][ k ] )
                {
                    iQuad++;
                }

                if ( d03.mag() > edgetol && d23.mag() > edgetol && d20.mag() > edgetol )
                {
                    norm = cross( d03, d23 );
                    norm.normalize();
                    if ( flipnormal )
                    {
                        built_b = tmesh->AddTri( v0, v3, v2, norm * -1, uw0, uw3, uw2, iQuad, jref, kref );
                    }
                    else
                    {
                        built_b = tmesh->AddTri( v0, v2, v3, norm, uw0, uw2, uw3, iQuad, jref, kref );
                    }
                }
            }
            else
            {
                d31 = v3 - v1;
                if ( d01.mag() > edgetol && d31.mag() > edgetol && d03.mag() > edgetol )
                {
                    norm = cross( d01, d03 );
                    norm.normalize();
                    if ( flipnormal )
                    {
                        built_a = tmesh->AddTri( v0, v3, v1, norm * -1, uw0, uw3, uw1, iQuad, jref, kref );
                    }
                    else
                    {
                        built_a = tmesh->AddTri( v0, v1, v3, norm, uw0, uw1, uw3, iQuad, jref, kref );
                    }
                }

                // Keep a re-split quad's triangles from merging back into it.
                if ( swapvec[ j ][ k ] )
                {
                    iQuad++;
                }

                if ( d21.mag() > edgetol && d23.mag() > edgetol && d31.mag() > edgetol )
                {
                    norm = cross( d23, d21 );
                    norm.normalize();
                    if ( flipnormal )
                    {
                        built_b = tmesh->AddTri( v1, v3, v2, norm * -1, uw1, uw3, uw2, iQuad, jref, kref );
                    }
                    else
                    {
                        built_b = tmesh->AddTri( v1, v2, v3, norm, uw1, uw2, uw3, iQuad, jref, kref );
                    }
                }
            }

            // A quad with exactly one zero length edge keeps one triangle: a fan triangle.
            // 0, 1: the K edge at j, j + 1 collapsed.  2, 3: the J edge at k, k + 1 collapsed.
            int collapsed = -1;
            if ( built_a != built_b )
            {
                bool c03 = d03.mag() <= edgetol;
                bool c21 = d21.mag() <= edgetol;
                bool c01 = d01.mag() <= edgetol;
                bool c23 = d23.mag() <= edgetol;
                int ncollapsed = ( int ) c03 + ( int ) c21 + ( int ) c01 + ( int ) c23;
                if ( ncollapsed == 1 )
                {
                    if ( c03 )
                    {
                        collapsed = 0;
                    }
                    else if ( c21 )
                    {
                        collapsed = 1;
                    }
                    else if ( c01 )
                    {
                        collapsed = 2;
                    }
                    else
                    {
                        collapsed = 3;
                    }
                }
            }

            // Every triangle of one fan block shares an ID: its first quad, and which edge collapsed.
            if ( collapsed >= 0 )
            {
                int jrep = j;
                int krep = k;
                if ( collapsed < 2 )
                {
                    krep = kblock[ k ];
                }
                else
                {
                    jrep = jblock[ j ];
                }
                tmesh->m_TVec.back()->m_FanID = 4 * ( iQuad0 + jrep * ( nk - 1 ) + krep ) + collapsed;
            }

            iQuad++;

            kref++;
        }

        jref++;
    }

    return true;
}

vector<TMesh*> CopyTMeshVec( const vector<TMesh*> &tmv )
{
    vector < TMesh* > tmv_out( tmv.size() );

    for ( int i = 0; i < tmv.size(); i++ )
    {
        tmv_out[i] = new TMesh();
        tmv_out[i]->CopyFlatten( tmv[i] );
    }

    return tmv_out;
}

void DeleteTMeshVec(  vector<TMesh*> &tmv )
{
    for ( int i = 0; i < tmv.size(); i++ )
    {
        delete tmv[i];
    }
    tmv.clear();
}

TMesh* MergeTMeshVec( const vector<TMesh*> &tmv )
{
    TMesh *tm = new TMesh();
    if ( !tmv.empty() )
    {
        tm->m_ModelLen = tmv[0]->m_ModelLen;
    }

    for ( int i = 0; i < tmv.size(); i++ )
    {
        tm->MergeTMeshes( tmv[i] );
    }

    return tm;
}

void LoadBndBox( vector< TMesh* > &tmv )
{
    for ( int i = 0; i < tmv.size(); i++ )
    {
        tmv[i]->LoadBndBox();
    }
}

void UpdateBBox( BndBox &bbox, vector<TMesh*> &tmv, const Matrix4d &transMat )
{
    bbox.Reset();
    if ( tmv.size() > 0 )
    {
        for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            tmv[i]->UpdateBBox( bbox, transMat );
        }
    }
    else
    {
        bbox.Update( vec3d( 0.0, 0.0, 0.0 ));
    }
}

void SetModelLen( vector<TMesh*> &tmv, double len )
{
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->m_ModelLen = len;
    }
}

double SetModelLenToBox( vector<TMesh*> &tmv )
{
    BndBox bbox;
    Matrix4d mat;
    UpdateBBox( bbox, tmv, mat );

    double len = bbox.GetLargestDist();
    SetModelLen( tmv, len );
    return len;
}

double GetModelLen( const vector<TMesh*> &tmv )
{
    if ( tmv.empty() )
    {
        return 0.0;
    }
    return tmv[0]->m_ModelLen;
}

double SetModelLenToBox( vector<TMesh*> &tmv, vector<TMesh*> &tmv2 )
{
    BndBox bbox;
    Matrix4d mat;
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->UpdateBBox( bbox, mat );
    }
    for ( int i = 0 ; i < ( int )tmv2.size() ; i++ )
    {
        tmv2[i]->UpdateBBox( bbox, mat );
    }

    double len = bbox.GetLargestDist();
    SetModelLen( tmv, len );
    SetModelLen( tmv2, len );
    return len;
}

void MergeRemoveOpenMeshes( vector<TMesh*> &tmv, MeshInfo* info, bool deleteopen )
{
    int i, j;

    //==== Check If All Closed ====//
    for ( i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->CheckIfClosed();
    }

    //==== Try to Merge Non Closed Meshes ====//
    // Marks mesh un-used after merge for deletion
    for ( i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        for ( j = i + 1 ; j < ( int )tmv.size() ; j++ )
        {
            tmv[i]->MergeNonClosed( tmv[j] );
        }
    }
    // Keep track of merged meshes in info.
    for ( i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        if ( tmv[i]->m_DeleteMeFlag )
        {
            info->m_NumOpenMeshesMerged++;
            info->m_MergedMeshes.push_back( tmv[i]->m_NameStr );
        }
    }

    // Mark any still open meshes for deletion.  Perhaps make this optional.
    if ( deleteopen )
    {
        for ( i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            if ( tmv[i]->m_NonClosedTriVec.size() )
            {
                if ( !tmv[i]->m_DeleteMeFlag )
                {
                    info->m_NumOpenMeshedDeleted++;
                    info->m_DeletedMeshes.push_back( tmv[i]->m_NameStr );
                }

                tmv[i]->m_DeleteMeFlag = true;
            }
        }
    }

    DeleteMarkedMeshes( tmv );

    //==== Remove Any Degenerate Tris ====//
    for ( i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        info->m_NumDegenerateTriDeleted += tmv[i]->RemoveDegenerate();
    }

}

void DeleteMarkedMeshes( vector<TMesh*> &tmv )
{
    //==== Remove meshes marked for deletion ====//
    vector< TMesh* > newTMeshVec;
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        if ( !tmv[i]->m_DeleteMeFlag )
        {
            newTMeshVec.push_back( tmv[i] );
        }
        else
        {
            delete tmv[i];
        }
    }
    tmv = newTMeshVec;
}

void FlattenTMeshVec( vector<TMesh*> &tmv )
{
    vector<TMesh*> flatTMeshVec;
    flatTMeshVec.reserve( tmv.size() );
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        TMesh *tm = new TMesh();
        tm->CopyFlatten( tmv[ i ] );
        if ( tm->m_TVec.size() > 0 )
        {
            flatTMeshVec.push_back( tm );
        }
        else
        {
            delete tm;
        }
        delete tmv[i];
    }
    tmv.clear();
    tmv = flatTMeshVec;
}

void TransformMeshVec( vector<TMesh*> & meshVec, const Matrix4d & TransMat )
{
    // Build Map of nodes
    std::unordered_set < TNode* > nodeSet;
    for ( int i = 0 ; i < ( int )meshVec.size() ; i++ )
    {
        for ( int j = 0 ; j < ( int )meshVec[i]->m_NVec.size() ; j++ )
        {
            TNode* n = meshVec[i]->m_NVec[j];
            nodeSet.insert( n );
        }
        //==== Split Tris ====//
        for ( int j = 0 ; j < ( int )meshVec[i]->m_TVec.size() ; j++ )
        {
            TTri* t = meshVec[i]->m_TVec[j];
            for ( int k = 0 ; k < ( int )t->m_NVec.size() ; k++ )
            {
                TNode* n = t->m_NVec[k];
                nodeSet.insert( n );
            }
        }
    }

    // Apply Transformation to Nodes
    for ( const auto& n : nodeSet )
    {
        n->m_Pnt = TransMat.xform( n->m_Pnt );
    }

    vec3d zeroV = vec3d( 0.0, 0.0, 0.0 );
    zeroV = TransMat.xform( zeroV );

    // Apply Transformation to each triangle's normal vector
    for ( int i = 0 ; i < ( int )meshVec.size() ; i ++ )
    {
        for ( int j = 0 ; j < ( int )meshVec[i]->m_TVec.size() ; j++ )
        {
            if ( meshVec[i]->m_TVec[j]->m_SplitVec.size() )
            {
                for ( int t = 0 ; t < ( int ) meshVec[i]->m_TVec[j]->m_SplitVec.size() ; t++ )
                {
                    TTri* tri = meshVec[i]->m_TVec[j]->m_SplitVec[t];
                    tri->m_Norm = TransMat.xform( tri->m_Norm ) - zeroV;
                }
            }
            else
            {
                TTri* tri = meshVec[i]->m_TVec[j];
                tri->m_Norm = TransMat.xform( tri->m_Norm ) - zeroV;
            }
        }

        // Apply Transformation to Mesh's area center
        meshVec[i]->m_AreaCenter = TransMat.xform( meshVec[i]->m_AreaCenter );
    }
}

set< string > GetTMeshPtrIDs( const vector<TMesh*> &tmv )
{
    set< string > ids;
    for ( size_t i = 0; i < tmv.size(); i++ )
    {
        ids.insert( tmv[i]->m_OriginGeomID );
    }
    return ids;
}

void RefreshTagMaps( vector<TMesh*> &tmv, MeshTagTable &table )
{
    table.ClearCombos();

    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->RefreshTagMap( table );
    }

    table.BuildSingleTagMap();
}

// True when table holds every tri's part and tag combination.
bool TagMapsCover( const vector< TTri* > &trivec, const MeshTagTable &table )
{
    for ( int i = 0 ; i < ( int )trivec.size() ; i++ )
    {
        int part = table.GetPart( trivec[i]->m_Tags );
        if ( !table.ValidPart( part ) || table.GetTag( trivec[i]->m_Tags ) < 0 )
        {
            return false;
        }
    }
    return true;
}


//===== Vectors of TMeshs with Bounding Boxes Already Set Up ====//
bool CheckIntersect( const vector<TMesh*> & tmesh_vec, const vector<TMesh*> & other_tmesh_vec )
{
    for ( int i = 0 ; i < (int)tmesh_vec.size() ; i++ )
    {
        for ( int j = 0 ; j < (int)other_tmesh_vec.size() ; j++ )
        {
            if ( tmesh_vec[i]->CheckIntersect( other_tmesh_vec[j] ) )
            {
                return true;
            }
        }
    }

    return false;
}

bool CheckIntersect( const vector<TMesh*> & tmesh_vec, const vec3d &org, const vec3d &norm )
{
    for ( int i = 0 ; i < (int)tmesh_vec.size() ; i++ )
    {
        if ( tmesh_vec[i]->CheckIntersect( org, norm ) )
        {
            return true;
        }
    }

    return false;
}

//===== Vectors of TMeshs with Bounding Boxes Already Set Up ====//
bool CheckIntersect( Geom* geom_ptr, const vector<TMesh*> & other_tmesh_vec )
{
    bool intsect_flag = false;

    vector< TMesh* > tmesh_vec = geom_ptr->CreateTMeshVec( false );
    for ( int i = 0 ; i < (int)tmesh_vec.size() ; i++ )
    {
        tmesh_vec[i]->LoadBndBox();
    }

    intsect_flag = CheckIntersect( tmesh_vec, other_tmesh_vec );

    for ( int i = 0 ; i < (int)tmesh_vec.size() ; i++ )
    {
        delete tmesh_vec[i];
    }

    return intsect_flag;
}

bool CheckSelfIntersect( const vector<TMesh*> & tmesh_vec )
{
    for ( int i = 0 ; i < ( int )tmesh_vec.size() ; i++ )
    {
        tmesh_vec[i]->LoadBndBox();
    }

    for ( int i = 0 ; i < (int)tmesh_vec.size() - 1 ; i++ )
    {
        for ( int j = i + 1 ; j < (int)tmesh_vec.size() ; j++ )
        {
            if ( tmesh_vec[i]->CheckIntersect( tmesh_vec[j] ) )
            {
                return true;
            }
        }
    }

    return false;
}

//==== Returns Large Neg Number If Error and 0.0 If Collision ====//
double FindMinDistance( const vector< TMesh* > & tmesh_vec, const vector< TMesh* > & other_tmesh_vec, bool & intersect_flag )
{
    intersect_flag = false;

    if ( CheckIntersect( tmesh_vec, other_tmesh_vec ) )
    {
        intersect_flag = true;
        return 0.0;
    }

    //==== Find Min Dist ====//
    double min_dist = 1.0e12;
    vec3d p1, p2;
    for ( int i = 0 ; i < (int)tmesh_vec.size() ; i++ )
    {
        for ( int j = 0 ; j < (int)other_tmesh_vec.size() ; j++ )
        {
            vec3d p1a, p2a;
            double d =  tmesh_vec[i]->MinDistance(  other_tmesh_vec[j], min_dist, p1a, p2a );
            if ( d < min_dist )
            {
                min_dist = d;
                p1 = p1a;
                p2 = p2a;
            }
        }
    }

    return min_dist;
}

//===== Find The Min Distance For Each Point And Returns Max =====//
double FindMaxMinDistance( const vector< TMesh* > & mesh_vec_1, const vector< TMesh* > & mesh_vec_2 )
{
    double max_dist = 0.0;

    if ( mesh_vec_1.size() != mesh_vec_2.size() )
        return max_dist;

    for ( int i = 0 ; i < (int)mesh_vec_1.size() ; i++ )
    {
        TMesh* tm1 = mesh_vec_1[i];
        TMesh* tm2 = mesh_vec_2[i];

        if ( tm1->m_NVec.size() == tm2->m_NVec.size() )
        {
            for ( int m = 0 ; m < tm1->m_NVec.size() ; m++ )
            {
                double d2 = dist_squared( tm1->m_NVec[m]->m_Pnt, tm2->m_NVec[m]->m_Pnt );
                max_dist = std::max( max_dist, d2 );
            }
        }
    }
    return sqrt( max_dist );
}

void DiscreteVisibility( vector < TMesh* > & primary_tmv, const vector < double > &azvec, const vector < double > & elvec, const vector < vec3d > & cen_vec, vector <TMesh *> &fov_vec, const string & resid, const vector<string> & cutout_vec )
{
    // Fields of view take the meshes' model length.
    double len = GetModelLen( primary_tmv );

    bool intSubsFlag = !cutout_vec.empty();
    MeshTagTable table;
    CSGMesh( primary_tmv, table, intSubsFlag, cutout_vec );

    for ( int i = 0; i < ( int )primary_tmv.size(); i++ )
    {
        primary_tmv[i]->SetIgnoreSubSurface();
    }
    FlattenTMeshVec( primary_tmv );

    for ( int i = 0; i < ( int )primary_tmv.size(); i++ )
    {
        primary_tmv[i]->LoadBndBox();
    }

    vector < vec3d > dir_vec;
    vector < double > dviz_vec, dmiss_vec;
    vector < double > dfovviz_vec, dfovmiss_vec;
    vector < double > badsum_vec;
    vector < int > viz_vec;
    vector < vec3d > pts;

    double badsum_total = 0;
    for ( int icen = 0; icen < ( int )cen_vec.size(); icen++ )
    {
        const vec3d &cen = cen_vec[ icen ];

        TMesh *fov = nullptr;
        if ( fov_vec[ icen ] )
        {
            fov = fov_vec[ icen ];
            fov->m_ModelLen = len;
            fov->LoadBndBox();
        }

        for ( int i = 0; i < azvec.size(); ++i )
        {
            vec3d dir = -ToCartesian( vec3d( 1.0, -azvec[i] * M_PI / 180.0, -elvec[i] * M_PI / 180.0 ) );

            vector < double > tParmVec;
            vector < TTri* > triVec;

            int viz = 1; // Start with visible assumption.

            double dfovviz = 0;
            double dfovmiss = 0;
            double badsum = 0;

            if ( fov )
            {
                fov->m_TBox.RayCast( cen, dir, fov->m_ModelLen, tParmVec, triVec );

                if ( !tParmVec.empty() ) // Ray is within field of view.
                {
                    // Visible, do not set viz.
                    std::sort( tParmVec.begin(), tParmVec.end() );
                    dfovviz = -tParmVec[0];
                    dfovmiss = 0;

                    pts.push_back( cen );
                    pts.push_back( cen + tParmVec[0] * dir );
                }
                else
                {
                    // Discrete view direction not within FOV
                    viz = 0;

                    vector < vec3d > distpts(2);
                    dfovmiss = fov->MinDistanceRay( cen, dir, 1e12, distpts[0], distpts[1] );
                    badsum += dfovmiss;

                    dfovviz = dist( cen, distpts[0] );

                    pts.push_back( distpts[0] );
                    pts.push_back( distpts[1] );
                }

                tParmVec.clear();
                triVec.clear();
            }

            for ( int j = 0; j < ( int )primary_tmv.size(); j++ )
            {
                primary_tmv[j]->m_TBox.RayCast( cen, dir, primary_tmv[j]->m_ModelLen, tParmVec, triVec );
            }

            double dviz = 0;
            double dmiss = 1.0e12;
            if ( !tParmVec.empty() )
            {
                viz = 0;
                std::sort( tParmVec.begin(), tParmVec.end() );
                dviz = tParmVec[0];
                dmiss = 0;
                badsum += dviz;

                pts.push_back( cen );
                pts.push_back( cen + dviz * dir );
            }
            else
            {
                // Visible, do not set viz.
                vector < vec3d > closest_distpts(2);
                for ( int j = 0; j < ( int )primary_tmv.size(); j++ )
                {
                    vector < vec3d > distpts(2);
                    double dm = primary_tmv[j]->MinDistanceRay( cen, dir, 1e12, distpts[0], distpts[1] );

                    if ( dm < dmiss )
                    {
                        dmiss = dm;
                        closest_distpts[0] = distpts[0];
                        closest_distpts[1] = distpts[1];

                        dviz = -dist( cen, distpts[0] );
                    }
                }

                pts.push_back( closest_distpts[0] );
                pts.push_back( closest_distpts[1] );
            }

            dir_vec.push_back( dir );
            dviz_vec.push_back( dviz );
            dmiss_vec.push_back( dmiss );
            dfovviz_vec.push_back( dfovviz );
            dfovmiss_vec.push_back( dfovmiss );
            badsum_vec.push_back( badsum );
            viz_vec.push_back( viz );

            badsum_total += badsum;
        }
    }

    //==== Create Results ====//
    Results *res = ResultsMgr.FindResultsPtr( resid );
    if ( res )
    {
        res->Add( new NameValData( "Center", cen_vec, "Visibility center point." ) );
        res->Add( new NameValData( "Pts", pts, "Visibility test endpoints." ) );

        res->Add( new NameValData( "Dirs", dir_vec, "Directions of visibility check." ) );
        res->Add( new NameValData( "DistVisible", dviz_vec, "Visibility distance." ) );
        res->Add( new NameValData( "DistMiss", dmiss_vec, "Miss distance of visibility." ) );
        res->Add( new NameValData( "DistFOVVisible", dfovviz_vec, "FOV visibility distance." ) );
        res->Add( new NameValData( "DistFOVMiss", dfovmiss_vec, "FOV miss distance of visibility." ) );
        res->Add( new NameValData( "BadSum", badsum_vec, "Sum of badness." ) );
        res->Add( new NameValData( "Visible", viz_vec, "Visibility flag vector (0 occluded, 1 clear line of sight)." ) );

        res->Add( new NameValData( "Result", badsum_total, "Point visibility result" ) );
    }

}

void LookAtVisibility( TMesh *primary_tm, const MeshTagTable &table, const vec3d & dir, const double n2, const string & resid, vector< TMesh* > & result_tmv )
{
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        return;
    }

    BndBox bbox;
    primary_tm->UpdateBBox( bbox );

    double dist = 1.1 * bbox.DiagDist();

    vec3d disp = dir;
    disp.normalize();
    disp *= dist;


    TMesh *sv = CreateTMeshPGMeshSweptVolumeTranslate( primary_tm, disp, table );
    delete primary_tm;

    // visible from
    sv->SetIgnoreShadow( disp, 1.0e-7 * sv->m_ModelLen );
    sv->FlattenInPlace();

    sv->ComputeVisibleArea( dir, n2, table );

    int ntags = -1;
    int nss = -1;
    int nsurf = -1;

    vector < string > surfNameVec;
    vector < string > surfIDVec;

    vector < string > tagNameVec;
    vector < string > tagIDVec;
    vector < vector < string > > vecTagIDVec;

    vector < string > ssNameVec;
    vector < string > ssIDVec;

    // Subtract off dummy tag.
    ntags = table.GetNumTags() - 1;

    tagNameVec.resize( ntags );
    tagIDVec.resize( ntags );
    vecTagIDVec.resize( ntags );

    for ( int j = 0; j < ntags; j++ )
    {
        tagNameVec[j] = table.GetTagNames( j );
        tagIDVec[j] = table.GetTagIDs( j );
        vecTagIDVec[j] = table.GetVecTagIDs( j );
    }

    // populate individual subsurfs
    for ( int j = 0; j < vecTagIDVec.size(); j++ )
    {
        string gtagid = vecTagIDVec[j][0];

        // add to surf ID vec if not already in there
        if ( find( surfIDVec.begin(), surfIDVec.end(), gtagid ) == surfIDVec.end() )
        {
            int pos = gtagid.find_first_of( '_' );

            string gid = gtagid.substr( 0, pos );
            string surf = gtagid.substr( pos + 1 );

            Geom *g = veh->FindGeom( gid );
            if ( g )
            {
                surfNameVec.push_back( g->GetName() + "," + surf );
                surfIDVec.push_back( gtagid );
            }
        }

        // start at iter 1, skip the geom id since all subsurf ids are unique anyways
        for ( int k = 1; k < vecTagIDVec[j].size(); k++ )
        {
            // add to subsurf ID vec if not already in there
            if ( find( ssIDVec.begin(), ssIDVec.end(), vecTagIDVec[j][k] ) == ssIDVec.end() )
            {
                SubSurface* ss = SubSurfaceMgr.GetSubSurf( vecTagIDVec[j][k] );
                if ( ss )
                {
                    ParmContainer* pc = ss->GetParentContainerPtr();
                    if ( pc )
                    {
                        string full_name = pc->GetName() + "," + ss->GetName();
                        ssIDVec.push_back( vecTagIDVec[j][k] );
                        ssNameVec.push_back( full_name );
                    }
                }
            }
        }
    }

    nss = ssIDVec.size();
    nsurf = surfIDVec.size();

    vector < double > surfWetAreaVec;
    vector < double > surfProjAreaVec;
    vector < double > surfSolarAreaVec;

    vector < double > tagWetAreaVec;
    vector < double > tagProjAreaVec;
    vector < double > tagSolarAreaVec;

    vector < double > ssWetAreaVec;
    vector < double > ssProjAreaVec;
    vector < double > ssSolarAreaVec;

    surfWetAreaVec.resize( nsurf, 0.0 );
    surfProjAreaVec.resize( nsurf, 0.0 );
    surfSolarAreaVec.resize( nsurf, 0.0 );

    tagWetAreaVec.resize( ntags, 0.0 );
    tagProjAreaVec.resize( ntags, 0.0 );
    tagSolarAreaVec.resize( ntags, 0.0 );

    ssWetAreaVec.resize( nss, 0.0 );
    ssProjAreaVec.resize( nss, 0.0 );
    ssSolarAreaVec.resize( nss, 0.0 );

    double wet;
    double proj;
    double solar;

    for ( int j = 0; j < ntags; j++ )
    {
        wet = sv->m_TagWetAreaVec[j];
        proj = sv->m_TagProjAreaVec[j];
        solar = sv->m_TagSolarAreaVec[j];

        tagWetAreaVec[j] += wet;
        tagProjAreaVec[j] += proj;
        tagSolarAreaVec[j] += solar;

        string gtagid = vecTagIDVec[j][0];

        vector < string >::iterator surf_iter = find( surfIDVec.begin(), surfIDVec.end(), gtagid );
        int surf_index = -1;
        if ( surf_iter != surfIDVec.end() )
        {
            surf_index = surf_iter - surfIDVec.begin();
        }
        if ( surf_index > -1 )
        {
            surfWetAreaVec[surf_index] += wet;
            surfProjAreaVec[surf_index] += proj;
            surfSolarAreaVec[surf_index] += solar;
        }

        for ( int k = 1; k < vecTagIDVec[j].size(); k++ )
        {
            vector < string >::iterator ssid_iter = find( ssIDVec.begin(), ssIDVec.end(), vecTagIDVec[j][k] );
            int ss_index = -1;
            if ( ssid_iter != ssIDVec.end() )
            {
                ss_index = ssid_iter - ssIDVec.begin();
            }
            if ( ss_index > -1 )
            {
                ssWetAreaVec[ss_index] += wet;
                ssProjAreaVec[ss_index] += proj;
                ssSolarAreaVec[ss_index] += solar;
            }
        }
    }


    result_tmv.push_back( sv );

    Results *res = ResultsMgr.FindResultsPtr( resid );
    if( res )
    {
        // Populate results.
        res->Add( new NameValData( "Num_Surfs", nsurf, "Number of surfs." ) );
        res->Add( new NameValData( "Surf_Name", surfNameVec, "Surf names." ) );
        res->Add( new NameValData( "Surf_ID", surfIDVec, "Surf IDs." ) );
        res->Add( new NameValData( "Surf_Wet_Area", surfWetAreaVec, "Visible surface area for surf." ) );
        res->Add( new NameValData( "Surf_Proj_Area", surfProjAreaVec, "Projected visible area for surf." ) );
        res->Add( new NameValData( "Surf_Solar_Area", surfSolarAreaVec, "Equivalent solar area for surf." ) );

        res->Add( new NameValData( "Num_Tags", ntags, "Number of tags." ) );
        res->Add( new NameValData( "Tag_Name", tagNameVec, "Tag names." ) );
        res->Add( new NameValData( "Tag_ID", tagIDVec, "Tag IDs." ) );
        res->Add( new NameValData( "Tag_Wet_Area", tagWetAreaVec, "Visible surface area for tag." ) );
        res->Add( new NameValData( "Tag_Proj_Area", tagProjAreaVec, "Projected visible area for tag." ) );
        res->Add( new NameValData( "Tag_Solar_Area", tagSolarAreaVec, "Equivalent solar area for tag." ) );

        res->Add( new NameValData( "Num_SubSurfs", nss, "Number of SubSurfs." ) );
        res->Add( new NameValData( "SubSurf_Name", ssNameVec, "SubSurf names." ) );
        res->Add( new NameValData( "SubSurf_ID", ssIDVec, "SubSurf IDs." ) );
        res->Add( new NameValData( "SubSurf_Wet_Area", ssWetAreaVec, "Visible surface area for SubSurf." ) );
        res->Add( new NameValData( "SubSurf_Proj_Area", ssProjAreaVec, "Projected visible area for SubSurf." ) );
        res->Add( new NameValData( "SubSurf_Solar_Area", ssSolarAreaVec, "Equivalent solar area for SubSurf." ) );

        res->Add( new NameValData( "Total_Wet_Area", sv->m_WetArea, "Visible surface area." ) );
        res->Add( new NameValData( "Total_Proj_Area", sv->m_ProjArea, "Projected visible area." ) );
        res->Add( new NameValData( "Total_Solar_Area", sv->m_SolarArea, "Equivalent solar area." ) );

        res->Add( new NameValData( "Result", sv->m_ProjArea, "Interference result" ) );
    }
}

void PlaneInterferenceCheck( TMesh *primary_tm, const vec3d & org, const vec3d & norm, const string & resid, vector< TMesh* > & result_tmv )
{
    bool intersect_flag = false;
    bool interference_flag = false;

    double vol_primary = primary_tm->ComputeTheoVol();

    double maximin = 0;
    double min_dist = 1.0e12;
    double max_dist = -1.0e12;
    double con_dist = 1.0e12;
    double con_vol = -1; // Not the true volume.
    double vol = 0;

    vector < vec3d > pts( 4 );

    double vref = vol_primary;

    vector < vec3d > threepts;
    MakeThreePts( org, norm, threepts );

    max_dist = primary_tm->MaxDistance( org, norm, max_dist, pts[0], pts[1] );

    bool real_intersection = false;

    if ( primary_tm->CheckIntersect( org, norm ) )
    {
        // Add origin to primary mesh bounding box.
        BndBox bb = primary_tm->m_TBox.m_Box;
        bb.Update( org );
        double len = bb.DiagDist() * 2.1;

        TMesh * slice = MakeSlice( org, norm, len );
        slice->m_ModelLen = primary_tm->m_ModelLen;

        result_tmv.push_back( slice );
        result_tmv.push_back( primary_tm );

        MeshCutAbovePlane( result_tmv, threepts );

        // A mesh exactly tangent to the cutting plane passes CheckIntersect() but the cut
        // leaves every triangle ignored, so the flattened result would be empty and the
        // result_tmv indexing below would read freed memory.  Detect that, undo the cut,
        // discard the slice, and fall through to the non-intersecting branch.
        bool empty_result = false;
        for ( int i = 0 ; i < ( int )result_tmv.size() ; i++ )
        {
            if ( result_tmv[i]->CheckEmpty() )
            {
                empty_result = true;
                break;
            }
        }

        if ( !empty_result )
        {
            real_intersection = true;

            intersect_flag = true;
            interference_flag = true;

            FlattenTMeshVec( result_tmv ); // Not required for volume calculations, do it for visualization and later use.

            result_tmv[ 0 ]->LoadBndBox();
            result_tmv[ 1 ]->LoadBndBox();

            // Hausdorff distance: the larger maximin distance of the two directions.
            maximin = result_tmv[ 0 ]->MaxMinDistancePt( result_tmv[ 1 ], maximin, pts[2], pts[3] );
            maximin = result_tmv[ 1 ]->MaxMinDistancePt( result_tmv[ 0 ], maximin, pts[2], pts[3] );

            min_dist = 0.0;
            con_dist = 1.0;

            for ( int i = 0; i < result_tmv.size(); i++ )
            {
                vol += result_tmv[i]->ComputeTrimVol();
            }
            con_vol = vol / vref;
        }
        else
        {
            primary_tm->UndoMeshIntersect();
            delete slice;
            result_tmv.clear();
        }
    }

    if ( !real_intersection )
    {
        min_dist = primary_tm->MinDistance( org, norm, min_dist, pts[2], pts[3] );
        con_dist = min_dist;

        if ( !primary_tm->m_TVec.empty() )
        {
            TTri *tri = primary_tm->m_TVec[0];
            vec3d cen = tri->ComputeCenter();


            if ( orient3d( (double*) threepts[0].v, (double*) threepts[1].v, (double*) threepts[2].v, (double*) cen.v ) > 0 )
            {
                interference_flag = true;
                result_tmv.push_back( primary_tm );
                con_vol = 1;
                con_dist += 1.0;
            }
        }
    }

    double gcon = con_dist * con_vol;
    double gcon2 = maximin + min_dist * con_vol;

    Results *res = ResultsMgr.FindResultsPtr( resid );
    if( res )
    {
        // Populate results.
        res->Add( new NameValData( "Interference", interference_flag, "Flag indicating the primary and secondary interfere." ) );
        res->Add( new NameValData( "Intersection", intersect_flag, "Flag indicating the primary and secondary intersect." ) );
        res->Add( new NameValData( "Min_Dist", min_dist, "Minimum distance between primary and secondary." ) );
        res->Add( new NameValData( "Max_Dist", max_dist, "Maximum distance between primary and secondary." ) );
        res->Add( new NameValData( "MaxMin_Dist", maximin, "Maximum minimum distance between overlapping primary and secondary." ) );
        res->Add( new NameValData( "Pts", pts, "Min/max distance line end points." ) );
        res->Add( new NameValData( "InterferenceVol", vol, "Volume of interference." ) );
        res->Add( new NameValData( "Con_Val", gcon, "Constraint value" ) );
        res->Add( new NameValData( "Con_Val2", gcon2, "Alternate constraint value" ) );
        res->Add( new NameValData( "Result", gcon, "Interference result" ) );
    }
}

void CCEInterferenceCheck(  TMesh *primary_tm, TMesh *secondary_tm, const string & resid, vector< TMesh* > & result_tmv )
{
    bool intersect_flag = false;
    bool interference_flag = false;

    double vol_primary = primary_tm->ComputeTheoVol();

    double maximin = 0;
    double min_dist = 1.0e12;
    double con_dist = 1.0e12;
    double con_vol = -1; // Not the true volume.
    double vol = 0;

    bool primary_below_secondary = false;
    vector < vec3d > pts( 2 );

    bool real_intersection = false;

    if ( primary_tm->CheckIntersect( secondary_tm ) )
    {
        result_tmv.push_back( secondary_tm );
        result_tmv.push_back( primary_tm );

        MeshCCEIntersect( result_tmv );

        // Exactly-tangent bodies pass CheckIntersect() but the boolean op leaves every
        // triangle ignored, so the flattened result would be empty and the result_tmv
        // indexing below would read freed memory.  Detect that, undo the in-place
        // intersection, and fall through to the non-intersecting branch.
        bool empty_result = false;
        for ( int i = 0 ; i < ( int )result_tmv.size() ; i++ )
        {
            if ( result_tmv[i]->CheckEmpty() )
            {
                empty_result = true;
                break;
            }
        }

        if ( !empty_result )
        {
            real_intersection = true;

            intersect_flag = true;
            interference_flag = true;

            FlattenTMeshVec( result_tmv ); // Not required for volume calculations, do it for visualization and later use.

            result_tmv[ 0 ]->LoadBndBox();
            result_tmv[ 1 ]->LoadBndBox();

            // Hausdorff distance: the larger maximin distance of the two directions.
            maximin = result_tmv[ 0 ]->MaxMinDistancePt( result_tmv[ 1 ], maximin, pts[0], pts[1] );
            maximin = result_tmv[ 1 ]->MaxMinDistancePt( result_tmv[ 0 ], maximin, pts[0], pts[1] );

            min_dist = 0.0;
            con_dist = 1.0;

            for ( int i = 0; i < result_tmv.size(); i++ )
            {
                vol += result_tmv[i]->ComputeTrimVol();
            }
            con_vol = vol / vol_primary;
        }
        else
        {
            primary_tm->UndoMeshIntersect();
            secondary_tm->UndoMeshIntersect();
            result_tmv.clear();
        }
    }

    if ( !real_intersection )
    {
        min_dist = primary_tm->MinDistance( secondary_tm, min_dist, pts[0], pts[1] );
        con_dist = min_dist;

        if ( !primary_tm->m_TVec.empty() && !secondary_tm->m_TVec.empty() )
        {
            TTri *trip = primary_tm->m_TVec[0];
            vec3d upish( 0.000001, 0.000001, 1.0 );

            if ( DeterIntExtTri( trip, secondary_tm, upish ) ) // a inside b
            {
                primary_below_secondary = true;
                interference_flag = true;
                result_tmv.push_back( primary_tm );
                con_vol = 1;
                con_dist += 1.0;
                delete secondary_tm;
            }
            else
            {
                delete primary_tm;
                delete secondary_tm;
            }
        }
        else
        {
            delete primary_tm;
            delete secondary_tm;
        }
    }

    double gcon = con_dist * con_vol;
    double gcon2 = maximin + min_dist * con_vol;

    Results *res = ResultsMgr.FindResultsPtr( resid );
    if( res )
    {
        // Populate results.
        res->Add( new NameValData( "Interference", interference_flag, "Flag indicating the primary and secondary interfere." ) );
        res->Add( new NameValData( "Intersection", intersect_flag, "Flag indicating the primary and secondary intersect." ) );
        res->Add( new NameValData( "Primary_Below_Secondary", primary_below_secondary, "Flag indicating the primary is contained below the secondary." ) );
        res->Add( new NameValData( "Min_Dist", min_dist, "Minimum distance between primary and secondary." ) );
        res->Add( new NameValData( "MaxMin_Dist", maximin, "Maximum minimum distance between overlapping primary and secondary." ) );
        res->Add( new NameValData( "Pts", pts, "Min/max distance line end points." ) );
        res->Add( new NameValData( "InterferenceVol", vol, "Volume of interference." ) );
        res->Add( new NameValData( "Vol_Primary", vol_primary, "Volume of primary." ) );
        res->Add( new NameValData( "Con_Val", gcon, "Constraint value" ) );
        res->Add( new NameValData( "Con_Val2", gcon2, "Alternate constraint value" ) );
        res->Add( new NameValData( "Result", gcon, "Interference result" ) );
    }

}

void SweptVolumeInterferenceCheck(  TMesh *primary_tm, TMesh *secondary_tm, const MeshTagTable &secondary_table, const vector < vec3d > & dispvec, const string & resid, vector< TMesh* > & result_tmv )
{
    TMesh * swept_secondary_tm = CreateTMeshPGMeshSweptVolumeTranslate( secondary_tm, dispvec, secondary_table );
    delete secondary_tm;
    swept_secondary_tm->LoadBndBox();

    TMesh * swept_secondary_tm_copy = new TMesh();
    swept_secondary_tm_copy->CopyFlatten( swept_secondary_tm );

    ExteriorInterferenceCheck( primary_tm, swept_secondary_tm, resid, result_tmv );

    // Place swept volume copy at start of result_tmv
    result_tmv.insert( result_tmv.begin(), swept_secondary_tm_copy );
}

void ExteriorInterferenceCheck( TMesh *primary_tm, TMesh *secondary_tm, const string & resid, vector< TMesh* > & result_tmv )
{
    bool intersect_flag = false;
    bool interference_flag = false;

    double vol_primary = primary_tm->ComputeTheoVol();
    double vol_secondary = secondary_tm->ComputeTheoVol();

    double maximin = 0;
    double min_dist = 1.0e12;
    double con_dist = 1.0e12;
    double con_vol = -1; // Not the true volume.
    double vol = 0;

    bool primary_in_secondary = false;
    bool secondary_in_primary = false;
    vector < vec3d > pts( 2 );

    double vref = std::min( vol_primary, vol_secondary );

    bool real_intersection = false;

    if ( primary_tm->CheckIntersect( secondary_tm ) )
    {
        result_tmv.push_back( primary_tm );
        result_tmv.push_back( secondary_tm );
        MeshIntersect( result_tmv, /* mergeopen */ false );

        // CheckIntersect() is a coarse triangle-level touch test.  Exactly-tangent
        // bodies pass it, but MeshIntersect() then ignores every triangle, so the
        // flattened result would be empty and the result_tmv indexing below would read
        // freed memory.  Detect that, undo the in-place intersection on both meshes,
        // and fall through to the non-intersecting branch (the bodies merely touch).
        bool empty_result = false;
        for ( int i = 0 ; i < ( int )result_tmv.size() ; i++ )
        {
            if ( result_tmv[i]->CheckEmpty() )
            {
                empty_result = true;
                break;
            }
        }

        if ( !empty_result )
        {
            real_intersection = true;

            intersect_flag = true;
            interference_flag = true;

            FlattenTMeshVec( result_tmv ); // Not required for volume calculations, do it for visualization and later use.

            result_tmv[ 0 ]->LoadBndBox();
            result_tmv[ 1 ]->LoadBndBox();

            // Hausdorff distance: the larger maximin distance of the two directions.
            maximin = result_tmv[ 0 ]->MaxMinDistancePt( result_tmv[ 1 ], maximin, pts[0], pts[1] );
            maximin = result_tmv[ 1 ]->MaxMinDistancePt( result_tmv[ 0 ], maximin, pts[0], pts[1] );

            TMesh *result_tm = MergeTMeshVec( result_tmv );
            DeleteTMeshVec( result_tmv );
            result_tmv.push_back( result_tm );

            min_dist = 0.0;
            con_dist = 1.0;

            for ( int i = 0; i < result_tmv.size(); i++ )
            {
                vol += result_tmv[i]->ComputeTrimVol();
            }
            con_vol = vol / vref;
        }
        else
        {
            // Restore both meshes to their pre-intersection state, then let the
            // non-intersecting branch below operate on the intact primary_tm /
            // secondary_tm.
            primary_tm->UndoMeshIntersect();
            secondary_tm->UndoMeshIntersect();
            result_tmv.clear();
        }
    }

    if ( !real_intersection )
    {
        min_dist = primary_tm->MinDistance( secondary_tm, min_dist, pts[0], pts[1] );
        con_dist = min_dist;

        if ( !primary_tm->m_TVec.empty() && !secondary_tm->m_TVec.empty() )
        {
            TTri *trip = primary_tm->m_TVec[0];
            TTri *tris = secondary_tm->m_TVec[0];


            if ( DeterIntExtTri( trip, secondary_tm ) ) // a inside b
            {
                primary_in_secondary = true;
                interference_flag = true;
                result_tmv.push_back( primary_tm );
                con_vol = 1;
                con_dist += 1.0;
                delete secondary_tm;
            }
            else if ( DeterIntExtTri( tris, primary_tm ) ) // b inside a
            {
                secondary_in_primary = true;
                interference_flag = true;
                result_tmv.push_back( secondary_tm );
                con_vol = 1;
                con_dist += 1.0;
                delete primary_tm;
            }
            else
            {
                delete primary_tm;
                delete secondary_tm;
            }
        }
        else
        {
            delete primary_tm;
            delete secondary_tm;
        }
    }

    double gcon = con_dist * con_vol;
    double gcon2 = maximin + min_dist * con_vol;

    Results *res = ResultsMgr.FindResultsPtr( resid );
    if( res )
    {
        // Populate results.
        res->Add( new NameValData( "Interference", interference_flag, "Flag indicating the primary and secondary interfere." ) );
        res->Add( new NameValData( "Intersection", intersect_flag, "Flag indicating the primary and secondary intersect." ) );
        res->Add( new NameValData( "Primary_In_Secondary", primary_in_secondary, "Flag indicating the primary is contained within the secondary." ) );
        res->Add( new NameValData( "Secondary_In_Primary", secondary_in_primary, "Flag indicating the secondary is contained within the primary." ) );
        res->Add( new NameValData( "Min_Dist", min_dist, "Minimum distance between primary and secondary." ) );
        res->Add( new NameValData( "MaxMin_Dist", maximin, "Maximum minimum distance between overlapping primary and secondary." ) );
        res->Add( new NameValData( "Pts", pts, "Minimum distance line end points." ) );
        res->Add( new NameValData( "InterferenceVol", vol, "Volume of interference." ) );
        res->Add( new NameValData( "Vol_Primary", vol_primary, "Volume of primary." ) );
        res->Add( new NameValData( "Vol_Secondary", vol_secondary, "Volume of secondary." ) );
        res->Add( new NameValData( "Con_Val", gcon, "Constraint value" ) );
        res->Add( new NameValData( "Con_Val2", gcon2, "Alternate constraint value" ) );
        res->Add( new NameValData( "Result", gcon, "Interference result" ) );
    }
}

void ExteriorInterferenceCheck( vector< TMesh* > & primary_tmv, vector< TMesh* > & secondary_tmv, const string & resid, vector< TMesh* > & result_tmv )
{
    MeshTagTable table;
    CSGMesh( primary_tmv, table );
    FlattenTMeshVec( primary_tmv );
    TMesh *primary_tm = MergeTMeshVec( primary_tmv );
    primary_tm->LoadBndBox();

    CSGMesh( secondary_tmv, table );
    FlattenTMeshVec( secondary_tmv );
    TMesh *secondary_tm = MergeTMeshVec( secondary_tmv );
    secondary_tm->LoadBndBox();

    ExteriorInterferenceCheck( primary_tm, secondary_tm, resid, result_tmv );
}

string PackagingInterferenceCheck( vector< TMesh* > & primary_tmv, vector< TMesh* > & secondary_tmv, vector< TMesh* > & result_tmv )
{
    bool intersect_flag = false;
    bool interference_flag = false;

    MeshTagTable table;
    CSGMesh( primary_tmv, table );
    FlattenTMeshVec( primary_tmv );
    TMesh *primary_tm = MergeTMeshVec( primary_tmv );
    primary_tm->LoadBndBox();
    double vol_primary = primary_tm->ComputeTheoVol();

    CSGMesh( secondary_tmv, table );
    FlattenTMeshVec( secondary_tmv );
    TMesh *secondary_tm = MergeTMeshVec( secondary_tmv );
    secondary_tm->LoadBndBox();
    double vol_secondary = secondary_tm->ComputeTheoVol();


    double maximin = 0;
    double min_dist = 1.0e12;
    double con_dist = 1.0e12;
    double con_vol = -1; // Not the true volume.
    double vol = 0;

    bool primary_in_secondary = false;
    bool secondary_in_primary = false;
    vector < vec3d > pts( 2 );


    double vref = vol_secondary; // min( vol_primary, vol_secondary );

    bool real_intersection = false;

    if ( primary_tm->CheckIntersect( secondary_tm ) )
    {
        // Notice secondary first.
        result_tmv.push_back( secondary_tm );
        result_tmv.push_back( primary_tm );

        MeshSubtract( result_tmv ); // Secondary - Primary

        // Exactly-tangent bodies pass CheckIntersect() but the boolean op leaves every
        // triangle ignored, so the flattened result would be empty and the result_tmv
        // indexing below would read freed memory.  Detect that, undo the in-place
        // intersection, and fall through to the non-intersecting branch.
        bool empty_result = false;
        for ( int i = 0 ; i < ( int )result_tmv.size() ; i++ )
        {
            if ( result_tmv[i]->CheckEmpty() )
            {
                empty_result = true;
                break;
            }
        }

        if ( !empty_result )
        {
            real_intersection = true;

            intersect_flag = true;
            interference_flag = true;

            FlattenTMeshVec( result_tmv ); // Not required for volume calculations, do it for visualization and later use.

            result_tmv[ 0 ]->LoadBndBox();
            result_tmv[ 1 ]->LoadBndBox();

            // Hausdorff distance: the larger maximin distance of the two directions.
            maximin = result_tmv[ 0 ]->MaxMinDistancePt( result_tmv[ 1 ], maximin, pts[0], pts[1] );
            maximin = result_tmv[ 1 ]->MaxMinDistancePt( result_tmv[ 0 ], maximin, pts[0], pts[1] );

            min_dist = 0.0;
            con_dist = 1.0;

            for ( int i = 0; i < result_tmv.size(); i++ )
            {
                // vol += result_tmv[i]->ComputeTrimVol();
                vol += result_tmv[i]->ComputeTheoVol();
            }
            con_vol = vol / vref;
        }
        else
        {
            // MeshSubtract flipped the primary's kept-tri normals; FlipNormals() restores
            // them (a no-op here, since every tri is ignored).  Then undo the in-place
            // intersection so the non-intersecting branch sees the original meshes.
            primary_tm->FlipNormals();
            primary_tm->UndoMeshIntersect();
            secondary_tm->UndoMeshIntersect();
            result_tmv.clear();
        }
    }

    if ( !real_intersection )
    {
        min_dist = primary_tm->MinDistance( secondary_tm, min_dist, pts[0], pts[1] );
        con_dist = min_dist;

        if ( !primary_tm->m_TVec.empty() && !secondary_tm->m_TVec.empty() )
        {
            TTri *tri = secondary_tm->m_TVec[0];
            if ( !DeterIntExtTri( tri, primary_tm ) ) // b not inside a
            {
                interference_flag = true;
                result_tmv.push_back( secondary_tm );
                con_vol = 1;
                con_dist += 1.0;
                delete primary_tm;
            }
            else
            {
                secondary_in_primary = true;
                delete primary_tm;
                delete secondary_tm;
            }
        }
        else
        {
            delete primary_tm;
            delete secondary_tm;
        }
    }

    double gcon = con_dist * con_vol;
    double gcon2 = maximin + min_dist * con_vol;

    Results *res = ResultsMgr.CreateResults( "Packaging_Interference", "Packaging interference check." );
    if( res )
    {
        // Populate results.
        res->Add( new NameValData( "Interference", interference_flag, "Flag indicating the primary and secondary interfere." ) );
        res->Add( new NameValData( "Intersection", intersect_flag, "Flag indicating the primary and secondary intersect." ) );
        res->Add( new NameValData( "Primary_In_Secondary", primary_in_secondary, "Flag indicating the primary is contained within the secondary." ) );
        res->Add( new NameValData( "Secondary_In_Primary", secondary_in_primary, "Flag indicating the secondary is contained within the primary." ) );
        res->Add( new NameValData( "Min_Dist", min_dist, "Minimum distance between primary and secondary." ) );
        res->Add( new NameValData( "MaxMin_Dist", maximin, "Maximum minimum distance between overlapping primary and secondary." ) );
        res->Add( new NameValData( "Pts", pts, "Minimum distance line end points." ) );
        res->Add( new NameValData( "InterferenceVol", vol, "Volume of interference." ) );
        res->Add( new NameValData( "Vol_Primary", vol_primary, "Volume of primary." ) );
        res->Add( new NameValData( "Vol_Secondary", vol_secondary, "Volume of secondary." ) );
        res->Add( new NameValData( "Con_Val", gcon, "Constraint value" ) );
        res->Add( new NameValData( "Con_Val2", gcon2, "Alternate constraint value" ) );
        res->Add( new NameValData( "Result", gcon, "Interference result" ) );
    }

    return res->GetID();
}

string ExteriorSelfInterferenceCheck( vector< TMesh* > & primary_tmv, vector< TMesh* > & result_tmv )
{
    bool intersect_flag = false;
    bool interference_flag = false;

    double min_dist = 1.0e12;
    double con_dist = 1.0e12;
    double con_vol = -1; // Not the true volume.
    double vol = 0;

    vector < vec3d > pts;

    double vref = 1.0e12;
    for ( int i = 0 ; i < ( int )primary_tmv.size() ; i++ )
    {
        vref = std::min( vref, primary_tmv[i]->ComputeTheoVol() );
    }

    if ( CheckSelfIntersect( primary_tmv ) )
    {
        intersect_flag = true;
        interference_flag = true;

        result_tmv = CopyTMeshVec( primary_tmv );

        MeshIntersect( result_tmv );
        FlattenTMeshVec( result_tmv ); // Not required for volume calculations, do it for visualization and later use.

        min_dist = 0.0;
        con_dist = 1.0;

        for ( int i = 0; i < result_tmv.size(); i++ )
        {
            vol += result_tmv[i]->ComputeTrimVol();
        }
        con_vol = vol / vref;
    }
    else
    {
        pts.resize( 2 );
        for ( int i = 0 ; i < (int)primary_tmv.size() - 1 ; i++ )
        {
            for ( int j = i + 1 ; j < (int)primary_tmv.size() ; j++ )
            {
                min_dist = primary_tmv[i]->MinDistance( primary_tmv[j], min_dist, pts[0], pts[1] );
            }
        }
        con_dist = min_dist;
    }

    double gcon = con_dist * con_vol;

    Results *res = ResultsMgr.CreateResults( "External_Self_Interference", "External self interference check." );
    if( res )
    {
        // Populate results.
        res->Add( new NameValData( "Interference", interference_flag, "Flag indicating the primary and secondary interfere." ) );
        res->Add( new NameValData( "Intersection", intersect_flag, "Flag indicating the primary and secondary intersect." ) );
        res->Add( new NameValData( "Min_Dist", min_dist, "Minimum distance between primary and secondary." ) );
        res->Add( new NameValData( "Pts", pts, "Minimum distance line end points." ) );
        res->Add( new NameValData( "InterferenceVol", vol, "Volume of interference." ) );
        res->Add( new NameValData( "Con_Val", gcon, "Constraint value" ) );
        res->Add( new NameValData( "Result", gcon, "Interference result" ) );
    }

    return res->GetID();
}

bool DecideIgnoreTri( int aType, const vector < int > & bTypes, const vector < bool > & thicksurf, const vector < bool > & aInB )
{
    // Always delete Stiffener tris
    if ( aType == vsp::CFD_STIFFENER )
    {
        return true;
    }

    bool aInOneNormal = false;

    // Only the meshes the tri is inside matter, so only those are visited, in order.
    for ( vector < bool >::const_iterator it = std::find( aInB.begin(), aInB.end(), true ) ; it != aInB.end() ;
          it = std::find( it + 1, aInB.end(), true ) )
    {
        int b = ( int )( it - aInB.begin() );
        bool aInThisB = aInB[b];
        int bType = bTypes[b];
        bool bThick = thicksurf[b];

        // Can make absolute decisions about deleting a triangle or not in the cases below
        if ( aInThisB && bThick )
        {
            if( bType == vsp::CFD_NORMAL )
            {
                aInOneNormal = true;
            }

            // Normal(Positive) inside another Normal, or Negative inside another Negative
            if ( aType == bType && ( aType != vsp::CFD_TRANSPARENT && aType != vsp::CFD_STRUCTURE ) )
            {
                return true;
            }
            // Always delete Normal tris inside Negative surfaces
            else if ( aType == vsp::CFD_NORMAL && bType == vsp::CFD_NEGATIVE )
            {
                return true;
            }
            // Never delete Transparent tris inside Negative surfaces
            else if ( aType == vsp::CFD_TRANSPARENT && bType == vsp::CFD_NEGATIVE )
            {
                return false;
            }
            // Always delete Structure tris inside Negative surfaces
            else if ( aType == vsp::CFD_STRUCTURE && bType == vsp::CFD_NEGATIVE )
            {
                return true;
            }
        }
    }

    // Default condition for ignoretri.
    // The default value is applied for a triangle that is not inside
    // any other object.  I.e. an isolated thing in 'free space'.
    //
    // vsp::CFD_NORMAL, vsp::CFD_TRANSPARENT
    int ignoretri = false;

    // Flip sense of default value.  These things do not exist in 'free space'.
    if ( aType == vsp::CFD_NEGATIVE ||
         aType == vsp::CFD_STRUCTURE ||
         aType == vsp::CFD_STIFFENER ||  // Stiffener is special case -- always true previously.
         aType == vsp::CFD_MEASURE_DUCT )
    {
        ignoretri = true;
    }

    // Check non-absolute cases
    for ( vector < bool >::const_iterator it = std::find( aInB.begin(), aInB.end(), true ) ; it != aInB.end() ;
          it = std::find( it + 1, aInB.end(), true ) )
    {
        int b = ( int )( it - aInB.begin() );
        bool aInThisB = aInB[b];
        int bType = bTypes[b];
        bool bThick = thicksurf[b];

        if ( aInThisB && bThick )
        {
            if ( ( aType == vsp::CFD_NEGATIVE || aType == vsp::CFD_STRUCTURE ) && bType == vsp::CFD_NORMAL )
            {
                return false;
            }
            else if ( aType == vsp::CFD_TRANSPARENT && bType == vsp::CFD_NORMAL )
            {
                return true;
            }
            if ( aType == vsp::CFD_MEASURE_DUCT && aInOneNormal && bType == vsp::CFD_NEGATIVE )
            {
                return false;
            }
        }
    }

    return ignoretri;
}

void IntersectSplit( vector < TMesh * > &tmv, MeshTagTable &table, bool intSubsFlag, const vector < string > & sub_vec, bool mergeopen )
{
    //==== Intersect Subsurfaces to make clean lines ====//
    if ( intSubsFlag )
    {
        for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            vector < double > uvec;
            vector < double > vvec;
            if ( tmv[i]->m_UWPnts.size() > 0 && tmv[i]->m_UWPnts[0].size() > 0 )
            {
                uvec.resize( tmv[i]->m_UWPnts.size() );
                for ( int j = 0 ; j < ( int )tmv[i]->m_UWPnts.size(); j++ )
                {
                    uvec[j] = tmv[i]->m_UWPnts[j][0].x();
                }
                vvec.resize( tmv[i]->m_UWPnts[0].size() );
                for ( int j = 0; j < ( int ) tmv[ i ]->m_UWPnts[ 0 ].size(); j++ )
                {
                    vvec[j] = tmv[ i ]->m_UWPnts[ 0 ][ j ].y();
                }
            }

            vector< TMesh* > sub_surf_meshes;
            vector< SubSurface* > sub_surf_vec = SubSurfaceMgr.GetSubSurfs( tmv[i]->m_OriginGeomID, tmv[i]->m_SurfNum );
            int ss;
            for ( ss = 0 ; ss < ( int )sub_surf_vec.size() ; ss++ )
            {
                string subsurf_id = sub_surf_vec[ ss ]->GetID();

                if ( sub_vec.empty() || vector_contains_val( sub_vec, subsurf_id ) )
                {
                    vector< TMesh* > tmp_vec = sub_surf_vec[ss]->CreateTMeshVec( uvec, vvec );
                    sub_surf_meshes.insert( sub_surf_meshes.end(), tmp_vec.begin(), tmp_vec.end() );
                }
            }

            if ( !sub_surf_meshes.size() )
            {
                continue;    // Skip if no sub surface meshes
            }

            // Load All surf_mesh_bboxes
            for ( ss = 0 ; ss < ( int )sub_surf_meshes.size() ; ss++ )
            {
                // Build merge maps
                tmv[i]->BuildMergeMaps();

                sub_surf_meshes[ss]->LoadBndBox();
                // Swap the tmv[i]'s nodes to be UW instead of xyz
                tmv[i]->MakeNodePntUW();
                tmv[i]->LoadBndBox();

                // Intersect TMesh with sub_surface_meshes
                tmv[i]->Intersect( sub_surf_meshes[ss], true );

                // Split the triangles
                tmv[i]->Split();

                // Make current TMesh XYZ again and reset its octtree
                tmv[i]->MakeNodePntXYZ();
                tmv[i]->m_TBox.Reset();

                // Flatten Mesh
                TMesh* f_tmesh = new TMesh();
                f_tmesh->CopyFlatten( tmv[i] );
                delete tmv[i];
                tmv[i] = f_tmesh;
            }

            DeleteTMeshVec( sub_surf_meshes );
        }
    }
    // Tag meshes before regular intersection
    SubTagTris( (bool)intSubsFlag, tmv, table, sub_vec );

    //==== Check For Open Meshes and Merge or Delete Them ====//
    if ( mergeopen )
    {
        MeshInfo info;
        MergeRemoveOpenMeshes( tmv, &info, /* deleteopen */ false );
    }
    else
    {
        // Every mesh stays in tmv, so callers may keep using their pointers.
        for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            tmv[i]->CheckIfClosed();
            tmv[i]->RemoveDegenerate();
        }
    }

    // Vertices of different meshes close enough to be one become one before they are intersected.
    WeldMeshVertices( tmv );

    //==== Create Bnd Box for  Mesh Geoms ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->LoadBndBox();
    }

    //==== Intersect All Mesh Geoms ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        for ( int j = i + 1 ; j < ( int )tmv.size() ; j++ )
        {
            tmv[i]->Intersect( tmv[j], false, false, true );
        }
    }

    // Corners of different meshes that an end names as one, which the weld left apart, become one point.
    ShareCornerPnts( tmv );

    //==== Split Intersected Tri in Mesh ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->Split();
    }
}

void IntersectSplitClassify( vector < TMesh * > &tmv, MeshTagTable &table, bool intSubsFlag, const vector < string > & sub_vec, bool mergeopen )
{
    IntersectSplit( tmv, table, intSubsFlag, sub_vec, mergeopen );

    //==== Determine Which Triangle Are Interior/Exterior ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->DeterIntExt( tmv );
    }
}

// Ensure that the first edge of the chain is oriented in increasing w order.
void NormalizeChain( vector < TEdge * > & chain )
{
    // Rotates chain such that segment with minimum w value is first.
    // A closed loop will have two such edges.  An open (in uw) will only have one.
    // It does not matter whether the wmin appears in the first or second node.
    double wmin = 1e6;
    int imin = -1;
    for ( int iedge = 0; iedge < chain.size(); iedge++ )
    {
        TEdge * e = chain[ iedge ];
        if ( e->m_N0->m_UWPnt.y() < wmin || e->m_N1->m_UWPnt.y() < wmin )
        {
            wmin = std::min( e->m_N0->m_UWPnt.y(), e->m_N1->m_UWPnt.y() );
            imin = iedge;
        }
    }

    if ( imin < 0 ) // Empty chain or no minimum found.
    {
        return;
    }

    std::rotate( chain.begin(), chain.begin() + imin, chain.end() );

    // Check to make sure that the first edge of the chain is oriented in increasing w order.
    bool flip = false;
    if ( chain.size() > 0 )
    {
        TEdge *e = chain[ 0 ];
        if ( e->m_N0->m_UWPnt.y() > e->m_N1->m_UWPnt.y() )
        {
            flip = true;
            std::reverse( chain.begin(), chain.end() );
            for ( int i = 0; i < ( int )chain.size(); i++ )
            {
                chain[i]->SwapEdgeDirection();
            }
        }
    }

    // If chain was flipped, then re-rotate to put wmin edge first
    if ( flip )
    {
        std::rotate( chain.begin(), chain.end() - 1, chain.end() );
    }
}

void BuildEdgeChains( vector< TEdge* > evec, vector < vector < TEdge* > > & echainvec )
{
    // Build chains of edges.

    // Search for first un-used edge, start new chain.
    int nedg = evec.size();
    vector < bool > usededge( nedg, false );
    for ( int iedge = 0; iedge < nedg; iedge++ )
    {
        if ( !usededge[ iedge ] )
        {
            int ichain = echainvec.size();
            echainvec.push_back( vector< TEdge* >() );
            echainvec[ ichain ].push_back( evec[iedge] );
            usededge[ iedge ] = true;

            // Start search for next edge after base edge.
            int jedge = iedge + 1;

            while ( jedge < nedg )
            {
                int jnearest = -1;
                double dmin = 1e10;
                bool flip = false;
                double l1 = 1, l2 = 1;

                // Check remaining edges.
                for ( ; jedge < nedg; jedge++ )
                {
                    TEdge *edge = echainvec[ ichain ].back();
                    l1 = dist( edge->m_N0->m_Pnt, edge->m_N1->m_Pnt );

                    if ( !usededge[ jedge ] )
                    {
                        TEdge *edge2 = evec[ jedge ];

                        double d = dist( edge->m_N1->m_Pnt, edge2->m_N0->m_Pnt );
                        if ( d < dmin )
                        {
                            jnearest = jedge;
                            dmin = d;
                            flip = false;
                            l2 = dist( edge2->m_N0->m_Pnt, edge2->m_N1->m_Pnt );
                        }

                        d = dist( edge->m_N1->m_Pnt, edge2->m_N1->m_Pnt );
                        if ( d < dmin )
                        {
                            jnearest = jedge;
                            dmin = d;
                            flip = true;
                            l2 = dist( edge2->m_N0->m_Pnt, edge2->m_N1->m_Pnt );
                        }
                    }
                }

                if ( jnearest != -1 && ( dmin / ( l1 + l2 ) ) < 1e-3 )
                {
                    TEdge *edge2 = evec[ jnearest ];

                    if ( flip )
                    {
                        edge2->SwapEdgeDirection();
                    }

                    echainvec[ ichain ].push_back( edge2 );
                    usededge[ jnearest ] = true;
                    // Reset search to base edge.
                    jedge = iedge + 1;
                }
            }
        }
    }

    for ( int ichain = 0; ichain < ( int )echainvec.size(); ichain++ )
    {
        NormalizeChain( echainvec[ ichain ] );
    }
}

void FindISectChains( TMesh *tmA, TMesh *tmB, vector < vector < TEdge* > > & echainvec )
{
    // Prep for intersection
    tmA->LoadBndBox();
    tmB->LoadBndBox();

    // Intersect meshes
    tmA->Intersect( tmB );

    // Compile list of all intersection edges in tmA
    vector< TEdge* > evec;
    for ( int itri = 0; itri < tmA->m_TVec.size(); itri++ )
    {
        TTri *tri = tmA->m_TVec[ itri ];
        evec.insert( evec.end(), tri->m_ISectEdgeVec.begin(), tri->m_ISectEdgeVec.end() );
    }

    BuildEdgeChains( evec, echainvec );

    // How to evaluate a UW point into XYZ on a mesh.
    // vec3d uw;
    // vec3d xyz = tmA->CompPnt( uw );
}

void CSGMesh( vector < TMesh * > &tmv, MeshTagTable &table, bool intSubsFlag, const vector < string > & sub_vec )
{
    IntersectSplitClassify( tmv, table, intSubsFlag, sub_vec );

    // Fill vector of cfdtypes so we don't have to pass TMeshVec all the way down.
    vector < int > bTypes( tmv.size() );
    vector < bool > thicksurf( tmv.size() );
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        bTypes[i] = tmv[i]->m_SurfCfdType;
        thicksurf[i] = tmv[i]->m_ThickSurf;
    }

    //==== Mark which triangles to ignore ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->SetIgnoreTriFlag( bTypes, thicksurf );
    }
}

void MeshUnion( vector < TMesh * > &tmv )
{
    MeshTagTable table;
    IntersectSplitClassify( tmv, table, false );

    //==== Mark which triangles to ignore ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->SetIgnoreInsideAny();
    }
}

void MeshCCEIntersect( vector < TMesh * > &tmv )
{
    MeshTagTable table;
    IntersectSplit( tmv, table, false, vector < string > (), /* mergeopen */ false );

    vec3d upish( 0.000001, 0.000001, 1.0 );

    //==== Determine Which Triangle Are Interior/Exterior ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->DeterIntExt( tmv, upish );
    }

    //==== Mark which triangles to ignore ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->SetIgnoreInsideNotOne();
    }
}

void MeshIntersect( vector < TMesh * > &tmv, bool mergeopen )
{
    MeshTagTable table;
    IntersectSplitClassify( tmv, table, false, vector < string > (), mergeopen );

    //==== Mark which triangles to ignore ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->SetIgnoreInsideNotOne();
    }
}

// Subtract meshes i != 0 from mesh j == 0.
void MeshSubtract( vector < TMesh* > & tmv )
{
    MeshTagTable table;
    IntersectSplitClassify( tmv, table, false, vector < string > (), /* mergeopen */ false );

    vector < bool > mask( tmv.size(), false );
    mask[0] = true;

    tmv[0]->SetIgnoreInsideAny();;
    //==== Mark which triangles to ignore ====//
    for ( int i = 1 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->SetKeepMatchMask( mask );
        tmv[i]->FlipNormals();
    }
}

void MeshCutAbovePlane( vector < TMesh* > & tmv, const vector <vec3d> & threepts )
{
    MeshTagTable table;
    IntersectSplitClassify( tmv, table, false, vector < string > (), /* mergeopen */ false );

    tmv[0]->SetIgnoreOutsideAll();
    tmv[1]->SetIgnoreAbovePlane( threepts );
}

TMesh* OctantSplitMesh( TMesh* tm )
{
    tm->LoadBndBox();
    BndBox bb = tm->m_TBox.m_Box;
    bb.Update( vec3d() ); // Make sure origin is in BBox
    double len = 2.1 * bb.DiagDist();

    // Slice along X, Y, Z = 0 planes to make sure all triangles lie in a single octant.  The slices
    // live until the split, as Intersect requires.
    vector < TMesh* > slices;
    for ( int idir = 0; idir < 3; idir++ )
    {
        vec3d org, norm;
        norm.v[ idir ] = 1;
        TMesh * slice = MakeSlice( org, norm, len );
        slice->m_ModelLen = tm->m_ModelLen;

        slice->LoadBndBox();

        tm->Intersect( slice );

        slices.push_back( slice );
    }
    tm->Split();
    DeleteTMeshVec( slices );

    TMesh *flat_tm = new TMesh;
    flat_tm->CopyFlatten( tm );
    delete tm;

    return flat_tm;
}

TMesh* MakeConvexHull(const vector< TMesh* > & tmesh_vec )
{
    TMesh* tMesh = nullptr;

    int npts = 0;
    for ( int i = 0; i < ( int )tmesh_vec.size() ; i++ )
    {
        npts += tmesh_vec[ i ]->m_NVec.size();
    }
    gte::Vector3 < double > *pts = new gte::Vector3 < double > [ npts ];

    int k = 0;
    for ( int i = 0; i < ( int )tmesh_vec.size() ; i++ )
    {
        for ( int j = 0; j < tmesh_vec[ i ]->m_NVec.size(); j++ )
        {
            pts[ k ][ 0 ] = tmesh_vec[ i ]->m_NVec[ j ]->m_Pnt.x();
            pts[ k ][ 1 ] = tmesh_vec[ i ]->m_NVec[ j ]->m_Pnt.y();
            pts[ k ][ 2 ] = tmesh_vec[ i ]->m_NVec[ j ]->m_Pnt.z();
            k++;
        }
    }

    gte::ConvexHull3 < double > ch;

    ch( npts, pts, 0 );

    if ( ch.GetDimension() == 3 )
    {
        tMesh = new TMesh();

        if ( tMesh )
        {
            std::vector < size_t > hull = ch.GetHull();

            vector < bool > vused( npts, false );
            for ( int i = 0; i < hull.size(); i++ )
            {
                vused[ hull[ i ] ] = true;
            }

            vector < int > vxref( npts, -1 );
            int iused = 0;
            for ( int i = 0 ; i < ( int )npts ; i++ )
            {
                if ( vused[ i ] )
                {
                    TNode *n = new TNode();
                    n->m_Pnt = vec3d( pts[ i ][ 0 ], pts[ i ][ 1 ], pts[ i ][ 2 ] );
                    n->m_ID = i;
                    tMesh->m_NVec.push_back( n );
                    vxref[ i ] = iused;
                    iused++;
                }
            }

            int nFaces = hull.size() / 3;
            tMesh->m_TVec.reserve( nFaces );

            for ( int i = 0; i < nFaces; i++ )
            {
                TTri *t = new TTri( tMesh );

                t->m_N0 = tMesh->m_NVec[ vxref[ hull[ 3 * i + 0 ] ] ];
                t->m_N1 = tMesh->m_NVec[ vxref[ hull[ 3 * i + 1 ] ] ];
                t->m_N2 = tMesh->m_NVec[ vxref[ hull[ 3 * i + 2 ] ] ];

                t->CompNorm();
                tMesh->m_TVec.push_back( t );
            }
        }
    }

    delete[] pts;
    return tMesh;
}

// Whether a tri lies on a face of meshVec[m], two normal surfaces touching or overlapping there.  A
// ray from a point on the face decides by rounding, so the faces decide instead: opposed faces are
// inside each other.  Of two that face the same way, the later mesh's copy is inside, so one copy is
// kept -- except between copies of one Geom, such as mirror halves overlapping across their plane,
// where the copy farther from its mesh's box center is inside, so the halves share the overlap alike.
static bool CoincidentInside( TTri* tri, const vec3d &cen, const vector< TMesh* >& meshVec, int own, int m,
                              const TMeshFaceZone &zone, bool &inside )
{
    // Most tris are nowhere near the mesh; its zone turns them away first.
    if ( cen.x() < zone.m_Lo.x() || cen.x() > zone.m_Hi.x() ||
         cen.y() < zone.m_Lo.y() || cen.y() > zone.m_Hi.y() ||
         cen.z() < zone.m_Lo.z() || cen.z() > zone.m_Hi.z() )
    {
        return false;
    }

    if ( own < 0 || meshVec[own]->m_SurfCfdType != vsp::CFD_NORMAL || meshVec[m]->m_SurfCfdType != vsp::CFD_NORMAL )
    {
        return false;
    }

    double tol = zone.m_Tol;

    // Kept from call to call, so it is not allocated for every tri.
    static vector < TTri* > triVec;
    triVec.clear();
    meshVec[m]->m_TBox.FindTrisNear( cen, tol, triVec );

    // The nearest face the normal through cen crosses within tol of it.  The normal is found only
    // once a face is near enough to be crossed.
    vec3d norm;
    vec3d orig;
    bool have_norm = false;
    TTri* face = nullptr;
    double best = tol;
    double len = meshVec[m]->m_ModelLen;
    double det_tol = 1.0e-12 * ( len * len );
    for ( int i = 0; i < ( int )triVec.size(); i++ )
    {
        TTri* t = triVec[i];

        // The crossing lies within tol of cen and inside the face, so cen is within tol of its box.
        const vec3d &p0 = t->m_N0->m_Pnt;
        const vec3d &p1 = t->m_N1->m_Pnt;
        const vec3d &p2 = t->m_N2->m_Pnt;
        if ( cen.x() < std::min( p0.x(), std::min( p1.x(), p2.x() ) ) - tol || cen.x() > std::max( p0.x(), std::max( p1.x(), p2.x() ) ) + tol ||
             cen.y() < std::min( p0.y(), std::min( p1.y(), p2.y() ) ) - tol || cen.y() > std::max( p0.y(), std::max( p1.y(), p2.y() ) ) + tol ||
             cen.z() < std::min( p0.z(), std::min( p1.z(), p2.z() ) ) - tol || cen.z() > std::max( p0.z(), std::max( p1.z(), p2.z() ) ) + tol )
        {
            continue;
        }

        if ( !have_norm )
        {
            norm = cross( tri->m_N1->m_Pnt - tri->m_N0->m_Pnt, tri->m_N2->m_Pnt - tri->m_N0->m_Pnt );
            if ( norm.mag() == 0.0 )
            {
                return false;
            }
            norm.normalize();
            orig = cen - tol * norm;
            have_norm = true;
        }

        double tparm, uparm, vparm;
        if ( intersect_triangle( orig.v, norm.v, p0.v, p1.v, p2.v, &tparm, &uparm, &vparm, det_tol ) )
        {
            double d = std::abs( tparm - tol );
            if ( d <= best )
            {
                best = d;
                face = t;
            }
        }
    }

    if ( !face )
    {
        return false;
    }

    vec3d fnorm = cross( face->m_N1->m_Pnt - face->m_N0->m_Pnt, face->m_N2->m_Pnt - face->m_N0->m_Pnt );
    if ( dot( norm, fnorm ) < 0.0 )
    {
        inside = true;
    }
    else
    {
        inside = own > m;
        if ( meshVec[own]->m_OriginGeomID == meshVec[m]->m_OriginGeomID )
        {
            double d_own = dist( cen, meshVec[own]->m_TBox.m_Box.GetCenter() );
            double d_m = dist( cen, meshVec[m]->m_TBox.m_Box.GetCenter() );
            if ( std::abs( d_own - d_m ) > tol )
            {
                inside = d_own > d_m;
            }
        }
    }
    return true;
}

void BuildFaceZones( const vector< TMesh* >& meshVec, vector< TMeshFaceZone > & zones )
{
    zones.resize( meshVec.size() );
    for ( int m = 0 ; m < ( int )meshVec.size() ; m++ )
    {
        const BndBox &box = meshVec[m]->m_TBox.m_Box;
        if ( box.IsEmpty() )
        {
            // A zone no point is in.
            zones[m].m_Lo = vec3d( 1.0, 1.0, 1.0 );
            zones[m].m_Hi = vec3d( -1.0, -1.0, -1.0 );
            zones[m].m_Tol = 0.0;
            continue;
        }

        // Faces closer than m_Tol, against the model length, are the same face.  The zone is the
        // box grown by more than that.
        zones[m].m_Tol = 1e-10 * meshVec[m]->m_ModelLen;
        double margin = 2e-10 * meshVec[m]->m_ModelLen;
        zones[m].m_Lo = box.GetMin() - vec3d( margin, margin, margin );
        zones[m].m_Hi = box.GetMax() + vec3d( margin, margin, margin );
    }
}

void DeterIntExtTri( TTri* tri, const vector< TMesh* >& meshVec, const vec3d &dir )
{
    vector< TMeshFaceZone > zones;
    BuildFaceZones( meshVec, zones );

    int own = -1;
    for ( int m = 0 ; m < ( int )meshVec.size() ; m++ )
    {
        if ( meshVec[m] == tri->GetTMeshPtr() )
        {
            own = m;
        }
    }

    DeterIntExtTri( tri, meshVec, dir, own, zones );
}

void DeterIntExtTri( TTri* tri, const vector< TMesh* >& meshVec, const vec3d &dir, int own, const vector< TMeshFaceZone > & zones )
{
    vector < int > cand;
    for ( int m = 0 ; m < ( int )meshVec.size() ; m++ )
    {
        if ( meshVec[m] != tri->GetTMeshPtr() && meshVec[m]->m_ThickSurf )
        {
            cand.push_back( m );
        }
    }
    DeterIntExtTri( tri, meshVec, dir, own, zones, cand );
}

// As above, testing only the meshes in cand (ascending), which must hold every thick mesh other than
// the tri's own whose zone can contain the tri.  A point outside a mesh's zone is outside the mesh: a
// ray from it can cross the mesh an odd number of times only where the mesh is not closed.  offFaces
// says the tri is on no face of any mesh in cand, as OnCoincidentFace found, so only rays are cast.
void DeterIntExtTri( TTri* tri, const vector< TMesh* >& meshVec, const vec3d &dir, int own, const vector< TMeshFaceZone > & zones,
                     const vector < int > & cand, bool offFaces )
{
    vec3d orig = ( tri->m_N0->m_Pnt + tri->m_N1->m_Pnt + tri->m_N2->m_Pnt ) / 3.0;
    tri->m_IgnoreTriFlag = false;
    int prior = -1;

    int nmesh = meshVec.size();
    tri->m_insideSurf.clear();
    tri->m_insideSurf.resize( nmesh, false );

    for ( int c = 0 ; c < ( int )cand.size() ; c++ )
    {
        int m = cand[c];
        const TMeshFaceZone &zone = zones[m];
        if ( orig.x() >= zone.m_Lo.x() && orig.x() <= zone.m_Hi.x() &&
             orig.y() >= zone.m_Lo.y() && orig.y() <= zone.m_Hi.y() &&
             orig.z() >= zone.m_Lo.z() && orig.z() <= zone.m_Hi.z() )
        {
            bool inside = false;
            if ( offFaces || !CoincidentInside( tri, orig, meshVec, own, m, zone, inside ) )
            {
                vector<double > tParmVec;
                vector <TTri*> triVec;
                meshVec[m]->m_TBox.RayCast( orig, dir, meshVec[m]->m_ModelLen, tParmVec, triVec );
                inside = ( tParmVec.size() % 2 ) == 1;
            }
            if ( inside )
            {
                tri->m_insideSurf[m] = true;

                // Priority assignment for wave drag.  Mass prop may need some adjustments.
                if ( meshVec[m]->m_MassPrior > prior ) // Should possibly check that priority is only for vsp::CFD_NORMAL
                {
                    // Assigns GeomID to slice triangles for later use by Wave Drag and Mass Properties.
                    tri->m_GeomID = meshVec[m]->m_OriginGeomID;
                    tri->m_Density = meshVec[m]->m_Density;
                    prior = meshVec[m]->m_MassPrior;
                }
            }
        }
    }
}

// Whether the tri lies on a face of one of the meshes in cand, where DeterIntExtTri decides it by the
// faces and not by a ray.
bool OnCoincidentFace( TTri* tri, const vector< TMesh* >& meshVec, int own, const vector< TMeshFaceZone > & zones,
                       const vector < int > & cand )
{
    vec3d cen = ( tri->m_N0->m_Pnt + tri->m_N1->m_Pnt + tri->m_N2->m_Pnt ) / 3.0;
    for ( int c = 0 ; c < ( int )cand.size() ; c++ )
    {
        bool inside = false;
        if ( CoincidentInside( tri, cen, meshVec, own, cand[c], zones[ cand[c] ], inside ) )
        {
            return true;
        }
    }
    return false;
}

bool DeterIntExtTri( TTri* tri, TMesh* mesh, const vec3d &dir )
{
    if ( tri )
    {
        vector <TMesh*> tmv;
        tmv.push_back( mesh );
        DeterIntExtTri( tri, tmv, dir );

        if ( !tri->m_insideSurf.empty() )
        {
            return tri->m_insideSurf[0];
        }
    }
    return false;
}

void MakeThreePts( const vec3d & org, const vec3d & norm, vector <vec3d> &threepts )
{
    threepts.clear();
    threepts.reserve( 3 );

    threepts.emplace_back( 0, 1.0, 1.0 );
    threepts.emplace_back( 0, -1.0, 1.0 );
    threepts.emplace_back( 0, -1.0, -1.0 );

    Matrix4d rot, trans;
    rot.rotatealongX( norm );
    rot.affineInverse();

    trans.translatev( org );
    rot.postMult( trans );

    rot.xformvec( threepts );
}

TMesh* MakeSlice( const vec3d & org, const vec3d & norm, const double & len )
{
    TMesh* tm = MakeSlice( vsp::X_DIR, len );

    Matrix4d rot, trans;
    rot.rotatealongX( norm );
    rot.affineInverse();

    trans.translatev( org );
    rot.postMult( trans );

    tm->Transform( rot );

    return tm;
}

TMesh* MakeSlice( const int &swdir, const double & len )
{
    bool tesselate = true;
    int ntess = 10;

    int dir1, dir2;
    if ( swdir == vsp::X_DIR )
    {
        dir1 = vsp::Y_DIR;
        dir2 = vsp::Z_DIR;
    }
    else if ( swdir == vsp::Y_DIR )
    {
        dir1 = vsp::Z_DIR;
        dir2 = vsp::X_DIR;
    }
    else
    {
        dir1 = vsp::X_DIR;
        dir2 = vsp::Y_DIR;
    }

    double del1 = len;
    double s1   = -0.5 * len;
    double del2 = len;
    double s2   = -0.5 * len;

    vec3d n;
    n[ swdir ] = 1;

    TMesh* tm = new TMesh();

    tm->m_ThickSurf = false;
    tm->m_SurfCfdType = vsp::CFD_STRUCTURE;

    if ( tesselate )
    {

        double ds = 1.0 / (double) ntess;
        int iQuad = 0;
        for ( int i = 0; i < ntess; i++ )
        {
            double d10 = s1 + del1 * ds * ( double )i;
            double d11 = s1 + del1 * ds * ( double )( i + 1 );

            for ( int j = 0; j < ntess; j++ )
            {
                double d20 = s2 + del2 * ds * ( double )j;
                double d21 = s2 + del2 * ds * ( double )( j + 1 );

                vec3d p1, p2, p3, p4;
                p1[swdir] = 0;
                p1[dir1] = d10;
                p1[dir2] = d20;

                p2[swdir] = 0;
                p2[dir1] = d11;
                p2[dir2] = d20;

                p3[swdir] = 0;
                p3[dir1] = d11;
                p3[dir2] = d21;

                p4[swdir] = 0;
                p4[dir1] = d10;
                p4[dir2] = d21;

                tm->AddTri( p1, p2, p3, n, iQuad );
                tm->AddTri( p1, p3, p4, n, iQuad );
                iQuad++;
            }
        }
    }
    else
    {
        vec3d p1, p2, p3, p4;
        p1[swdir] = 0;
        p1[dir1] = s1;
        p1[dir2] = s2;

        p2[swdir] = 0;
        p2[dir1] = s1 + del1;
        p2[dir2] = s2;

        p3[swdir] = 0;
        p3[dir1] = s1 + del1;
        p3[dir2] = s2 + del2;

        p4[swdir] = 0;
        p4[dir1] = s1;
        p4[dir2] = s2 + del2;

        tm->AddTri( p1, p2, p3, n, 1 );
        tm->AddTri( p1, p3, p4, n, 1 );
    }

    return tm;
}

double MakeSlices( vector<TMesh*> &tmv, const BndBox & bbox, double len, int numSlices, int swdir, vector < double > &slicevec, bool mpslice, bool tesselate, bool autoBounds, double start, double end, int slctype )
{
    int s, i, j;
    double offset = 1.0e-5 * len; // Amount to extend slicing bounds.

    int dir1, dir2;
    if ( swdir == vsp::X_DIR )
    {
        dir1 = vsp::Y_DIR;
        dir2 = vsp::Z_DIR;
    }
    else if ( swdir == vsp::Y_DIR )
    {
        dir1 = vsp::Z_DIR;
        dir2 = vsp::X_DIR;
    }
    else
    {
        dir1 = vsp::X_DIR;
        dir2 = vsp::Y_DIR;
    }

    double swMin;
    double swMax;
    if ( autoBounds )
    {
        swMin = bbox.GetMin( swdir ) - offset;
        swMax = bbox.GetMax( swdir ) + offset;
    }
    else
    {
        swMin = start - offset;
        swMax = end + offset;
    }

    // MassProp slice always uses autobounds.  Does not need offset because slices are later shifted by width/2.
    if ( mpslice )
    {
        swMin = bbox.GetMin( swdir );
        swMax = bbox.GetMax( swdir );
    }

    double sliceW;
    if ( mpslice )
    {
        sliceW = ( swMax - swMin ) / ( double )( numSlices );
    }
    else
    {
        if ( numSlices > 1 )
        {
            sliceW = ( swMax - swMin ) / ( double )( numSlices - 1 );
        }
        else
        {
            sliceW = 0.0;
        }
    }
    slicevec.resize( numSlices );

    double del1 = 1.02 * ( bbox.GetMax( dir1 ) - bbox.GetMin( dir1 ) );
    double s1   = bbox.GetMin( dir1 ) - 0.01 * del1;
    double del2 = 1.02 * ( bbox.GetMax( dir2 ) - bbox.GetMin( dir2 ) );
    double s2   = bbox.GetMin( dir2 ) - 0.01 * del2;

    vec3d n;
    n[ swdir ] = 1;

    for ( s = 0 ; s < numSlices ; s++ )
    {
        TMesh* tm = new TMesh();
        tm->m_ModelLen = len;

        tm->m_ThickSurf = false;
        tm->m_SurfCfdType = slctype;

        tmv.push_back( tm );

        double sw;
        if ( mpslice )
        {
            sw = swMin + ( double )s * sliceW + 0.5 * sliceW;
        }
        else
        {
            sw = swMin + ( double )s * sliceW;
        }
        slicevec[s] = sw;

        if ( tesselate )
        {
            // Subdividing the slice lets the octree reject most of the model for each small
            // quad.  Eight is the cheapest: coarser defeats the culling, finer becomes the
            // work.  The loop is nested, so tying this to numSlices grew it as the cube.
            int ntess = 8;
            double ds = 1.0 / (double) ntess;
            int iQuad = 0;
            for ( i = 0 ; i < ntess ; i++ )
            {
                double d10 = s1 + del1 * ds * ( double )i;
                double d11 = s1 + del1 * ds * ( double )( i + 1 );

                for ( j = 0 ; j < ntess ; j++ )
                {
                    double d20 = s2 + del2 * ds * ( double )j;
                    double d21 = s2 + del2 * ds * ( double )( j + 1 );

                    vec3d p1, p2, p3, p4;
                    p1[swdir] = sw;
                    p1[dir1] = d10;
                    p1[dir2] = d20;

                    p2[swdir] = sw;
                    p2[dir1] = d11;
                    p2[dir2] = d20;

                    p3[swdir] = sw;
                    p3[dir1] = d11;
                    p3[dir2] = d21;

                    p4[swdir] = sw;
                    p4[dir1] = d10;
                    p4[dir2] = d21;

                    tm->AddTri( p1, p2, p3, n, iQuad );
                    tm->AddTri( p1, p3, p4, n, iQuad );
                    iQuad++;
                }
            }
        }
        else
        {
            vec3d p1, p2, p3, p4;
            p1[swdir] = sw;
            p1[dir1] = s1;
            p1[dir2] = s2;

            p2[swdir] = sw;
            p2[dir1] = s1 + del1;
            p2[dir2] = s2;

            p3[swdir] = sw;
            p3[dir1] = s1 + del1;
            p3[dir2] = s2 + del2;

            p4[swdir] = sw;
            p4[dir1] = s1;
            p4[dir2] = s2 + del2;

            tm->AddTri( p1, p2, p3, n, 1 );
            tm->AddTri( p1, p3, p4, n, 1 );
        }
    }
    return sliceW;
}

// The frame in which a point's x is its distance from the plane through cen with normal norm.
static Matrix4d PlaneFrame( const vec3d &cen, const vec3d &norm )
{
    Matrix4d mat;
    mat.rotatealongX( norm );
    mat.translatev( -cen );
    return mat;
}

// Whether every node of tm is nearer than tol to the plane of mat, as found by PlaneFrame.  The
// nodes are taken in order and the first that is not ends the search.
static bool MeshWithinPlane( const TMesh *tm, const Matrix4d &mat, double tol )
{
    int n = tm->m_NVec.size();
    for ( int i = 0; i < n; i++ )
    {
        vec3d pt = mat.xform( tm->m_NVec[i]->m_Pnt );

        if ( std::abs( pt.x() ) >= tol )
        {
            return false;
        }
    }

    return true;
}

void FitPlaneToMesh( TMesh *tm, vec3d &cen, vec3d &norm )
{
    int n = tm->m_NVec.size();
    vector < vec3d > pts;
    pts.reserve( n );
    for ( int i = 0; i < n; i++ )
    {
        pts.push_back( tm->m_NVec[i]->m_Pnt );
    }

    FitPlane( pts, cen, norm );
}

// Prioritize TMeshes by:
// 1 Wing surface type.  Wings dominate all other types.
// 2 Mass priority.  User can manually change priority.
// 3 GeomID alphabetically.  Arbitrary, but repeatable within one file.
// 4 Surface number.  Break ties repeatably from symmetry.
static bool CutterTMeshCompare( TMesh* a, TMesh* b )
{
    if ( a->m_SurfType == vsp::WING_SURF && b->m_SurfType != vsp::WING_SURF )
        return true;

    if ( b->m_SurfType == vsp::WING_SURF && a->m_SurfType != vsp::WING_SURF )
        return false;

    if ( a->m_MassPrior > b->m_MassPrior )
        return true;

    if ( b->m_MassPrior > a->m_MassPrior )
        return false;

    if ( a->m_OriginGeomID < b->m_OriginGeomID )
        return true;

    if ( b->m_OriginGeomID < a->m_OriginGeomID )
        return false;

    return ( a->m_SurfNum < b->m_SurfNum );
}

TMesh* MakeCutter( TMesh *tm, const vec3d &norm )
{
    // Convert input TMesh into PGMesh to make isolating the boundary easier.
    PGMulti pgmulti;
    PGMesh *pgm = pgmulti.GetActiveMesh();

    vector < PGNode* > nod( tm->m_NVec.size() );
    for ( int i = 0; i < tm->m_NVec.size(); i++ )
    {
        tm->m_NVec[i]->m_ID = i;
        PGPoint *pnt = pgmulti.AddPoint( tm->m_NVec[i]->m_Pnt );
        nod[i] = pgm->AddNode( pnt );
    }

    for ( int i = 0; i < tm->m_TVec.size(); i++ )
    {
        TTri *t = tm->m_TVec[i];
        pgm->AddFace( nod[t->m_N0->m_ID], nod[t->m_N1->m_ID], nod[t->m_N2->m_ID],
                     t->m_N0->m_UWPnt.as_vec2d_xy(), t->m_N1->m_UWPnt.as_vec2d_xy(), t->m_N2->m_UWPnt.as_vec2d_xy(),
                     t->m_Norm, t->m_iQuad, 0, t->m_jref, t->m_kref, t->m_FanID );
    }

    // Merge Nodes and Edges to make topologically correct.
    pgm->MergeCoincidentNodes( tm->m_ModelLen );

    // Build vector of boundary edges.
    vector < PGEdge* > boundary_edges;
    PGEdgeList::iterator e;
    for ( e = pgm->m_EdgeList.begin(); e != pgm->m_EdgeList.end(); ++e )
    {
        if ( ( *e )->m_FaceVec.size() < 2 )
        {
            boundary_edges.push_back( (*e) );
        }
    }

    // Construct new TMesh cutter volume from surfaces.
    TMesh *tm_cutter = new TMesh();
    tm_cutter->m_ModelLen = tm->m_ModelLen;

    int numnode = pgm->m_NodeList.size();
    tm_cutter->m_NVec.resize( numnode * 2 );

    int inode = 0;
    PGNodeList::iterator n;
    for ( n = pgm->m_NodeList.begin() ; n != pgm->m_NodeList.end(); ++n )
    {
        ( *n )->m_Pt->m_ID = inode;

        TNode *n1 = new TNode();
        n1->m_Pnt = ( *n )->m_Pt->m_Pnt - 10 * norm;
        n1->m_ID = inode;
        tm_cutter->m_NVec[ inode ] = n1;

        TNode *n2 = new TNode();
        n2->m_Pnt = ( *n )->m_Pt->m_Pnt + 10 * norm;
        n2->m_ID = inode + numnode;
        tm_cutter->m_NVec[ inode + numnode ] = n2;

        inode++;
    }

    PGFaceList::iterator f;
    for ( f = pgm->m_FaceList.begin() ; f != pgm->m_FaceList.end(); ++f )
    {
        vector < PGNode* > nodVec;
        ( *f )->GetNodesAsTris( nodVec );

        int npt = nodVec.size();
        int ntri = npt / 3;

        for ( int i = 0; i < ntri; i++ )
        {
            TTri *t = new TTri( tm_cutter );

            t->m_N0 = tm_cutter->m_NVec[ nodVec[ i * 3 + 0 ]->m_Pt->m_ID ];
            t->m_N1 = tm_cutter->m_NVec[ nodVec[ i * 3 + 1 ]->m_Pt->m_ID ];
            t->m_N2 = tm_cutter->m_NVec[ nodVec[ i * 3 + 2 ]->m_Pt->m_ID ];

            t->CompNorm();
            tm_cutter->m_TVec.push_back( t );

            t = new TTri( tm_cutter );

            t->m_N0 = tm_cutter->m_NVec[ nodVec[ i * 3 + 0 ]->m_Pt->m_ID + numnode ];
            t->m_N2 = tm_cutter->m_NVec[ nodVec[ i * 3 + 1 ]->m_Pt->m_ID + numnode ];
            t->m_N1 = tm_cutter->m_NVec[ nodVec[ i * 3 + 2 ]->m_Pt->m_ID + numnode ];

            t->CompNorm();
            tm_cutter->m_TVec.push_back( t );
        }
    }

    // Boundary faces are not guaranteed to be consistently oriented.  However,
    // it doesn't matter for use as a cutting volume.
    for ( int i = 0; i < boundary_edges.size(); i++ )
    {
        PGEdge* e = boundary_edges[i];

        TTri *t = new TTri( tm_cutter );

        t->m_N0 = tm_cutter->m_NVec[ e->m_N0->m_Pt->m_ID ];
        t->m_N1 = tm_cutter->m_NVec[ e->m_N0->m_Pt->m_ID + numnode ];
        t->m_N2 = tm_cutter->m_NVec[ e->m_N1->m_Pt->m_ID ];
        t->CompNorm();
        tm_cutter->m_TVec.push_back( t );

        t = new TTri( tm_cutter );

        t->m_N0 = tm_cutter->m_NVec[ e->m_N0->m_Pt->m_ID + numnode ];
        t->m_N1 = tm_cutter->m_NVec[ e->m_N1->m_Pt->m_ID + numnode ];
        t->m_N2 = tm_cutter->m_NVec[ e->m_N1->m_Pt->m_ID ];
        t->CompNorm();
        tm_cutter->m_TVec.push_back( t );
    }

    return tm_cutter;
}

void CutMesh( TMesh *target_tm, TMesh *cutter_tm )
{
    target_tm->LoadBndBox();

    target_tm->Intersect( cutter_tm );
    cutter_tm->RemoveIsectEdges();
    target_tm->Split();

    vector < TMesh* > cutter_tmvec;
    cutter_tmvec.push_back( cutter_tm );
    target_tm->DeterIntExt( cutter_tmvec );

    vector < int > bTypes;
    bTypes.push_back( vsp::CFD_NORMAL );
    vector < bool > thicksurf;
    thicksurf.push_back( true );

    target_tm->SetIgnoreTriFlag( bTypes, thicksurf );
}

void TrimTMeshSequence( vector < TMesh* > tmvec )
{
    int nMesh = tmvec.size();

    int npt = 0;
    for ( int i = 0 ; i < nMesh; i++ )
    {
        npt += tmvec[ i ]->m_NVec.size();
    }

    vector < vec3d > pts;
    pts.reserve( npt );
    for ( int i = 0 ; i < nMesh; i++ )
    {
        for ( int j = 0; j < tmvec[ i ]->m_NVec.size(); j++ )
        {
            pts.push_back( tmvec[ i ]->m_NVec[ j ]->m_Pnt );
        }
    }

    // Best fit plane to all points across all meshes.
    vec3d cen, norm;
    FitPlane( pts, cen, norm );

    // A mesh once cut and flattened, and apart from a cutter, comes out of that cutter as it went in:
    // nothing crosses it, no tri is inside, and flattening a flat mesh copies it -- when its type
    // keeps the tris that are inside nothing.
    vector < bool > flat( nMesh, false );
    vector < BndBox > box( nMesh );
    vector < int > cutter_type( 1, vsp::CFD_NORMAL );
    vector < bool > cutter_thick( 1, true );
    vector < bool > outside( 1, false );

    for ( int i = nMesh - 2 ; i >= 0; i-- ) // Iterate over cutters backwards.
    {
        TMesh *cutter_tm = MakeCutter( tmvec[i], norm );
        cutter_tm->LoadBndBox();
        BndBox cutter_box = cutter_tm->m_TBox.m_Box;
        // Wider than 1e-6 of the diagonal of any box in the model.
        double margin = 2.0e-6 * cutter_tm->m_ModelLen;
        cutter_box.Expand( margin );

        for ( int j = i + 1 ; j < nMesh; j++ ) // Apply to all later meshes.
        {
            if ( flat[j] && !Compare( cutter_box, box[j] ) &&
                 !DecideIgnoreTri( tmvec[j]->m_SurfCfdType, cutter_type, cutter_thick, outside ) )
            {
                continue;
            }

            CutMesh( tmvec[j], cutter_tm );
            tmvec[j]->FlattenInPlace();

            flat[j] = true;
            box[j].Reset();
            for ( int k = 0; k < ( int )tmvec[j]->m_NVec.size(); k++ )
            {
                box[j].Update( tmvec[j]->m_NVec[k]->m_Pnt );
            }
        }
        delete cutter_tm;
    }
}

void TrimCoplanarPatches( vector < TMesh* > &tmv )
{
    int nMesh = tmv.size();
    vector < int > root_coplanar( nMesh, -1 );

    for ( int i = 0 ; i < nMesh - 1; i++ )
    {
        TMesh *tmi = tmv[ i ];

        if ( tmi->m_FlatPatch )
        {
            vec3d cen, norm;
            FitPlaneToMesh( tmi, cen, norm );
            Matrix4d plane = PlaneFrame( cen, norm );

            for ( int j = i + 1; j < nMesh; j++ )
            {
                TMesh *tmj = tmv[ j ];

                if ( tmj->m_FlatPatch &&
                     ( root_coplanar[j] == -1 ) &&
                     !( tmi->m_OriginGeomID == tmj->m_OriginGeomID &&
                        tmi->m_SurfNum == tmj->m_SurfNum &&
                        tmi->m_PlateNum == tmj->m_PlateNum )
                   )
                {
                    if ( MeshWithinPlane( tmj, plane, 1.0e-9 * tmj->m_ModelLen ) )
                    {
                        root_coplanar[i] = i;
                        root_coplanar[j] = i;
                    }
                }
            }
        }
    }

    for ( int i = 0 ; i < nMesh - 1; i++ )
    {
        vector < TMesh* > tmgroup;
        if ( root_coplanar[i] == i )
        {
            tmgroup.push_back( tmv[ i ] );
            for ( int j = i + 1; j < nMesh; j++ )
            {
                if ( root_coplanar[j] == i )
                {
                    tmgroup.push_back( tmv[ j ] );
                }
            }
        }

        // Sort in order of priority.  First should cut all later etc.
        std::sort( tmgroup.begin(), tmgroup.end(), CutterTMeshCompare );

        TrimTMeshSequence( tmgroup );

        for ( int j = 0; j < tmgroup.size(); j++ )
        {
            tmgroup[j]->m_InGroup.push_back( i );
        }
    }
}

// When Degen plate and camber surfaces are made into TMeshs, they can be split into patches if some areas
// are planar.  This stitches those back together.
void MergeCoplanarSplitPatches( vector < TMesh* > &tmv )
{
    for ( int i = 0 ; i < ( int )tmv.size() - 1; i++ )
    {
        TMesh *tmi = tmv[ i ];
        if ( tmi->m_DeleteMeFlag == false )
        {
            for ( int j = i + 1 ; j < ( int )tmv.size(); j++ )
            {
                TMesh *tmj = tmv[ j ];
                if ( tmi->m_OriginGeomID == tmj->m_OriginGeomID &&
                     tmi->m_SurfNum == tmj->m_SurfNum &&
                     tmi->m_PlateNum == tmj->m_PlateNum &&
                     tmj->m_DeleteMeFlag == false )
                {
                    tmi->MergeTMeshes( tmj );
                    tmj->m_DeleteMeFlag = true;
                }
            }
        }
    }

    DeleteMarkedMeshes( tmv );
}

// TMeshes with coplanar patches (which have been trimmed) are stitched together here without
// running Intersect on them.  This hopefully prevents sliver hell.  However, it runs the risk
// of missing intersections if non-coplanar patches of these surfaces also intersect in a
// non-coplanar way.
void MergeCoplanarTrimGroups( vector < TMesh* > &tmv )
{
    vector < int > allGroups;
    for ( int i = 0 ; i < ( int )tmv.size(); i++ )
    {
        TMesh *tmi = tmv[ i ];
        allGroups.insert( allGroups.end(), tmi->m_InGroup.begin(), tmi->m_InGroup.end() );
    }
    std::sort( allGroups.begin(), allGroups.end() );
    allGroups.erase( std::unique( allGroups.begin(), allGroups.end() ), allGroups.end() );

    for ( int ig = 0 ; ig < ( int )allGroups.size(); ig++ )
    {
        int grp = allGroups[ig];

        for ( int i = 0 ; i < ( int )tmv.size() - 1; i++ )
        {
            TMesh *tmi = tmv[ i ];
            if ( tmi->m_DeleteMeFlag == false &&
                 vector_contains_val( tmi->m_InGroup, grp ) )
            {
                for ( int j = i + 1; j < ( int ) tmv.size(); j++ )
                {
                    TMesh *tmj = tmv[ j ];

                    if ( tmj->m_DeleteMeFlag == false &&
                         vector_contains_val( tmj->m_InGroup, grp ) )
                    {
                        tmi->MergeTMeshes( tmj );
                        tmj->m_DeleteMeFlag = true;
                    }
                }
            }
        }
    }

    DeleteMarkedMeshes( tmv );
}

// The fans of one mesh that merge into a polygon, as the panel mesh merges them, and the triangles of
// each, which take one iQuad.  A triangle of no area is left out of its fan's polygon.
static void MergeFansOfTMesh( TMesh *tm )
{
    PGMulti pgmulti;
    PGMesh *pgm = pgmulti.GetActiveMesh();
    vector < TMesh* > one( 1, tm );
    // The mesh is not tagged yet; the polygon mesh starts from an empty tag table.
    pgm->BuildFromTMeshVec( one, MeshTagTable() );

    // A face for each triangle, in order, numbered by it.
    if ( pgm->m_FaceList.size() != tm->m_TVec.size() )
    {
        return;
    }
    int itri = 0;
    for ( PGFaceList::iterator f = pgm->m_FaceList.begin(); f != pgm->m_FaceList.end(); ++f )
    {
        ( *f )->m_ID = itri;
        itri++;
    }

    pgm->MergeCoincidentNodes( tm->m_ModelLen );
    // A face a zero width tessellation row left with two nodes would split a fan.
    pgm->RemoveDegenFaces();

    vector < bool > kept( tm->m_TVec.size(), false );
    for ( PGFaceList::iterator f = pgm->m_FaceList.begin(); f != pgm->m_FaceList.end(); ++f )
    {
        kept[ ( *f )->m_ID ] = true;
    }

    pgm->MakeTriangleRegions();
    pgm->ClearTris();
    pgm->MergeRegions();

    // A fan still marked as a region merged into one face.
    set < int > merged;
    for ( PGFaceList::iterator f = pgm->m_FaceList.begin(); f != pgm->m_FaceList.end(); ++f )
    {
        if ( ( *f )->m_Region >= 0 )
        {
            merged.insert( ( *f )->m_FanID );
        }
    }

    map < int, int > fanquad;
    for ( int t = 0; t < ( int )tm->m_TVec.size(); t++ )
    {
        TTri *tri = tm->m_TVec[ t ];
        if ( kept[ t ] && merged.count( tri->m_FanID ) )
        {
            map < int, int >::iterator it = fanquad.find( tri->m_FanID );
            if ( it == fanquad.end() )
            {
                fanquad[ tri->m_FanID ] = tri->m_iQuad;
            }
            else
            {
                it->second = std::min( it->second, tri->m_iQuad );
            }
        }
    }
    for ( int t = 0; t < ( int )tm->m_TVec.size(); t++ )
    {
        TTri *tri = tm->m_TVec[ t ];
        map < int, int >::iterator it = fanquad.find( tri->m_FanID );
        if ( kept[ t ] && it != fanquad.end() )
        {
            tri->m_iQuad = it->second;
        }
    }
}

// Merge each fan of thin triangles, where a row of the tessellation closes to a point, into a
// polygon before the meshes are intersected.  Each mesh is made a polygon mesh and its fans merged
// there as the panel mesh merges them; the triangles of a fan that merged into one polygon take one
// iQuad, so the panel mesh made after intersection puts that polygon back together from whatever the
// intersection left of it.
void MergeFanTMeshVec( vector < TMesh* > &tmv )
{
    for ( int i = 0; i < ( int )tmv.size(); i++ )
    {
        TMesh *tm = tmv[ i ];

        bool fan = false;
        for ( int t = 0; t < ( int )tm->m_TVec.size(); t++ )
        {
            if ( tm->m_TVec[ t ]->m_FanID >= 0 )
            {
                fan = true;
            }
        }
        if ( !fan )
        {
            continue;
        }

        // Building the polygon mesh numbers the mesh's nodes; their own numbers are put back after.
        vector < int > nodeid( tm->m_NVec.size() );
        for ( int n = 0; n < ( int )tm->m_NVec.size(); n++ )
        {
            nodeid[ n ] = tm->m_NVec[ n ]->m_ID;
        }

        MergeFansOfTMesh( tm );

        for ( int n = 0; n < ( int )tm->m_NVec.size(); n++ )
        {
            tm->m_NVec[ n ]->m_ID = nodeid[ n ];
        }
    }
}

// tmi->m_PlateNum == tmj->m_PlateNum &&
void MergeDegenCruciformTMeshes( vector < TMesh* > &tmv )
{
    for ( int i = 0 ; i < ( int )tmv.size() - 1; i++ )
    {
        TMesh *tmi = tmv[ i ];
        if ( tmi->m_DeleteMeFlag == false )
        {
            for ( int j = i + 1 ; j < ( int )tmv.size(); j++ )
            {
                TMesh *tmj = tmv[ j ];
                if ( tmi->m_OriginGeomID == tmj->m_OriginGeomID &&
                     tmi->m_ThickSurf == false && // Degen only
                     tmj->m_ThickSurf == false &&
                     tmi->m_SurfType == vsp::NORMAL_SURF && // bodies, not wings.
                     tmj->m_SurfType == vsp::NORMAL_SURF &&
                     tmi->m_CopyIndex == tmj->m_CopyIndex && // Same symmetry copy
                     tmi->m_SurfNum == tmj->m_SurfNum && // Same surface number
                     tmj->m_DeleteMeFlag == false )
                {
                    tmi->MergeTMeshes( tmj );
                    tmj->m_DeleteMeFlag = true;
                }
            }
        }
    }

    DeleteMarkedMeshes( tmv );
}

// Look for TMesh's that correspond to symmetrical copies of a Geom, where the points along the
// center plane should be at Y==0, but are slightly off.
void ForceSymmSmallYZero( vector < TMesh* > &tmv )
{
    for ( int i = 0 ; i < ( int )tmv.size() - 1; i++ )
    {
        TMesh *tmi = tmv[ i ];
        Matrix4d mat;
        BndBox bbi;
        tmi->UpdateBBox( bbi, mat );
        double ylimi = bbi.GetMax( 1 );
        if ( bbi.GetCenter().y() > 0 )
        {
            ylimi = bbi.GetMin( 1 );
        }

        for ( int j = i + 1 ; j < ( int )tmv.size(); j++ )
        {
            TMesh *tmj = tmv[ j ];
            if ( tmi->m_OriginGeomID == tmj->m_OriginGeomID &&
                 tmi->m_PlateNum == tmj->m_PlateNum )
            {
                BndBox bbj;
                tmj->UpdateBBox( bbj, mat );
                double ylimj = bbj.GetMax( 1 );
                if ( bbj.GetCenter().y() > 0 )
                {
                    ylimj = bbj.GetMin( 1 );
                }

                if ( std::abs( ylimj - ylimi ) < 1.0e-9 * tmi->m_ModelLen )
                {
                    tmi->ForceSmallYZero();
                    tmj->ForceSmallYZero();
                }
            }
        }
    }
}

TMesh* AddHalfBox( const vector < TMesh* > &tmv, const string &id )
{
    BndBox box;
    for ( int m = 0 ; m < ( int )tmv.size() ; m++ )
    {
        for ( int t = 0 ; t < ( int )tmv[m]->m_TVec.size() ; t++ )
        {
            box.Update( tmv[m]->m_TVec[t]->m_N0->m_Pnt );
            box.Update( tmv[m]->m_TVec[t]->m_N1->m_Pnt );
            box.Update( tmv[m]->m_TVec[t]->m_N2->m_Pnt );
        }
    }

    vec3d bscale = vec3d( 2, 2, 2 );
    box.Scale( bscale );

    TMesh* tm = new TMesh();
    tm->m_SurfCfdType = vsp::CFD_NEGATIVE;
    tm->m_OriginGeomID = id;
    if ( !tmv.empty() )
    {
        tm->m_ModelLen = tmv[0]->m_ModelLen;
    }

    double xmin = box.GetMin( 0 );
    double xmax = box.GetMax( 0 );

    double zmin = box.GetMin( 2 );
    double zmax = box.GetMax( 2 );

    double ymin = box.GetMin( 1 );

    vec3d A = vec3d( xmin, 0, zmin );
    vec3d B = vec3d( xmax, 0, zmin );
    vec3d C = vec3d( xmin, 0, zmax );
    vec3d D = vec3d( xmax, 0, zmax );
    vec3d E = vec3d( xmin, ymin, zmin );
    vec3d F = vec3d( xmax, ymin, zmin );
    vec3d G = vec3d( xmin, ymin, zmax );
    vec3d H = vec3d( xmax, ymin, zmax );

    tm->AddTri( G, E, H, vec3d( 0, -1, 0 ), 1 );
    tm->AddTri( H, E, F, vec3d( 0, -1, 0 ), 1 );

    tm->AddTri( B, A, D, vec3d( 0, 1, 0 ), 2 );
    tm->AddTri( D, A, C, vec3d( 0, 1, 0 ), 2 );

    tm->AddTri( C, A, E, vec3d( -1, 0, 0 ), 3 );
    tm->AddTri( G, C, E, vec3d( -1, 0, 0 ), 3 );

    tm->AddTri( F, B, D, vec3d( 1, 0, 0 ), 4 );
    tm->AddTri( F, D, H, vec3d( 1, 0, 0 ), 4 );

    tm->AddTri( D, C, G, vec3d( 0, 0, 1 ), 5 );
    tm->AddTri( H, D, G, vec3d( 0, 0, 1 ), 5 );

    tm->AddTri( E, A, B, vec3d( 0, 0, -1 ), 6 );
    tm->AddTri( E, B, F, vec3d( 0, 0, -1 ), 6 );

    return tm;
}

void IgnoreYLessThan( vector < TMesh* > &tmv, const double &ytol )
{
    for ( int i = 0; i < tmv.size(); i++ )
    {
        tmv[i]->IgnoreYLessThan( ytol );
    }
}

TMesh* GetMeshByID( const vector < TMesh* > &tmv, const string &id )
{
    for ( int i = 0; i < tmv.size(); i++ )
    {
        if ( tmv[i]->m_OriginGeomID == id )
        {
            return tmv[i];
        }
    }
    return nullptr;
}

void IntersectTrim( vector<TMesh*> &tmv, vector<TMesh*> &subSurfVec, BndBox &bbox,
                    bool degen, int intSubsFlag, bool halfFlag, bool deleteopen,
                    const vector<string> &sub_vec, MeshTagTable &table,
                    Results *res, MeshInfo &info )
{
    TrimCoplanarPatches( tmv );

    if ( !degen )
    {
        int numTris = 0;
        //==== Count Tris ====//
        for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            numTris += tmv[i]->m_TVec.size();
        }

        //==== Count Components ====//
        vector< string > compIdVec;
        for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            string id = tmv[i]->m_OriginGeomID;
            vector<string>::iterator iter;

            iter = find( compIdVec.begin(), compIdVec.end(), id );

            if ( iter == compIdVec.end() )
            {
                compIdVec.push_back( id );
            }
        }

        res->Add( new NameValData( "Num_Comps", ( int )compIdVec.size(), "Number of starting components." ) );
        res->Add( new NameValData( "Total_Num_Meshes", ( int )tmv.size(), "Number of starting meshes." ) );
        res->Add( new NameValData( "Total_Num_Tris", numTris, "Number of starting tris." ) );
    }
    // These blocks could be merged.  However, they are kept separate to emphasize the limited scope of the variables
    // created in the above block (numTris and compIdVec).
    if ( !degen )
    {
        //==== Intersect Subsurfaces to make clean lines ====//
        if ( intSubsFlag )
        {
            for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
            {
                vector < double > uvec;
                vector < double > vvec;
                if ( tmv[i]->m_UWPnts.size() > 0 && tmv[i]->m_UWPnts[0].size() > 0 )
                {
                    uvec.resize( tmv[i]->m_UWPnts.size() );
                    for ( int j = 0 ; j < ( int )tmv[i]->m_UWPnts.size(); j++ )
                    {
                        uvec[j] = tmv[i]->m_UWPnts[j][0].x();
                    }
                    vvec.resize( tmv[i]->m_UWPnts[0].size() );
                    for ( int j = 0; j < ( int ) tmv[ i ]->m_UWPnts[ 0 ].size(); j++ )
                    {
                        vvec[j] = tmv[ i ]->m_UWPnts[ 0 ][ j ].y();
                    }
                }

                vector< TMesh* > sub_surf_meshes;
                vector< SubSurface* > sub_surf_vec = SubSurfaceMgr.GetSubSurfs( tmv[i]->m_OriginGeomID, tmv[i]->m_SurfNum );
                int ss;
                for ( ss = 0 ; ss < ( int )sub_surf_vec.size() ; ss++ )
                {
                    string subsurf_id = sub_surf_vec[ ss ]->GetID();

                    if ( sub_vec.empty() || vector_contains_val( sub_vec, subsurf_id ) )
                    {
                        vector< TMesh* > tmp_vec = sub_surf_vec[ss]->CreateTMeshVec( uvec, vvec );
                        sub_surf_meshes.insert( sub_surf_meshes.end(), tmp_vec.begin(), tmp_vec.end() );
                    }
                }
                subSurfVec.insert( subSurfVec.end(), sub_surf_meshes.begin(), sub_surf_meshes.end() );

                if ( !sub_surf_meshes.size() )
                {
                    continue;    // Skip if no sub surface meshes
                }

                // Build merge maps
                tmv[i]->BuildMergeMaps();

                // Swap the tmv[i]'s nodes to be UW instead of xyz
                tmv[i]->MakeNodePntUW();
                tmv[i]->LoadBndBox();

                // Intersect TMesh with every sub_surface_mesh, then split once
                for ( ss = 0 ; ss < ( int )sub_surf_meshes.size() ; ss++ )
                {
                    sub_surf_meshes[ss]->LoadBndBox();
                    tmv[i]->Intersect( sub_surf_meshes[ss], true );
                }

                // Split the triangles
                tmv[i]->Split();

                // Make current TMesh XYZ again and reset its octtree
                tmv[i]->MakeNodePntXYZ();
                tmv[i]->m_TBox.Reset();

                // Flatten Mesh
                TMesh* f_tmesh = new TMesh();
                f_tmesh->CopyFlatten( tmv[i] );
                delete tmv[i];
                tmv[i] = f_tmesh;

                sub_surf_meshes.clear();
            }
        }
    }

    // This needs to be before SubTagTris.
    MergeCoplanarSplitPatches( tmv );

    if ( !degen )
    {
        // Tag meshes before regular intersection
        SubTagTris(( bool ) intSubsFlag, tmv, table, sub_vec );
    }

    //==== Check For Open Meshes and Merge or Delete Them ====//
    MergeRemoveOpenMeshes( tmv, &info, deleteopen );

    MergeDegenCruciformTMeshes( tmv );

    MergeCoplanarTrimGroups( tmv );

    // Clean up Coplanar trim groups.
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        if ( !tmv[i]->m_InGroup.empty() )
        {
            PGMulti pgmulti;
            PGMesh *pgm = pgmulti.GetActiveMesh();

            pgm->BuildFromTMesh( tmv[ i ], table );

            TMesh *tm = new TMesh;
            tm->CopyAttributes( tmv[i] );
            delete tmv[ i ];

            pgm->MergeCoincidentNodes( tm->m_ModelLen );

            pgm->PolygonizeMesh();

            pgm->CleanColinearVerts();

            double dbtol = 1.0e-13 * tm->m_ModelLen;

            pgm->FindAllDoubleBackNodes( dbtol );

            pgm->SealDoubleBackNodes( dbtol );

            tmv[ i ] = tm;
            tmv[ i ]->MakeFromPGMesh( pgm );
        }
    }

    ForceSymmSmallYZero( tmv );

    if ( halfFlag )
    {
        tmv.push_back( AddHalfBox( tmv, "NEGATIVE_HALF" ) );
    }

    // Vertices of different meshes close enough to be one become one before they are intersected.
    WeldMeshVertices( tmv );

    //==== Create Bnd Box for  Mesh Geoms ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->LoadBndBox();
    }

    //==== Update Bnd Box for  Combined ====//
    BndBox b;
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        b.Update( tmv[i]->m_TBox.m_Box );
    }
    bbox = b;

    //==== Intersect All Mesh Geoms ====//
    // Which meshes touch each tri lets DeterIntExt decide split tris' pieces with fewer rays.
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->RecordTouches();
    }
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        for ( int j = i + 1 ; j < ( int )tmv.size() ; j++ )
        {
            tmv[i]->Intersect( tmv[j], false, false, true );
        }
    }

    // Corners of different meshes that an end names as one, which the weld left apart, become one point.
    ShareCornerPnts( tmv );

    //==== Split Intersected Tri in Mesh ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->Split();
    }

    //==== Determine Which Triangle Are Interior/Exterior ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->DeterIntExt( tmv );
    }

    // Fill vector of cfdtypes so we don't have to pass TMeshVec all the way down.
    vector < int > bTypes( tmv.size() );
    vector < bool > thicksurf( tmv.size() );
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        bTypes[i] = tmv[i]->m_SurfCfdType;
        thicksurf[i] = tmv[i]->m_ThickSurf;
    }

    //==== Mark which triangles to ignore ====//
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->SetIgnoreTriFlag( bTypes, thicksurf );
    }

    if ( halfFlag )
    {
        IgnoreYLessThan( tmv, 1.0e-8 * tmv[0]->m_ModelLen );
        TMesh *tm = GetMeshByID( tmv, "NEGATIVE_HALF" );
        if ( tm )
        {
            tm->IgnoreAll();
            tm->m_DeleteMeFlag = true;
        }
        DeleteMarkedMeshes( tmv );

        RefreshTagMaps( tmv, table );
    }

}

void PostIntersectTrim( vector<TMesh*> &tmv, vector<DegenGeom> &degenGeom, bool degen, int intSubsFlag, const MeshTagTable &table, MeshInfo &info, Results *res )
{
    //==== Compute Areas ====//
    double totalTheoArea = 0.0;
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        totalTheoArea += tmv[i]->ComputeTheoArea( table );
    }

    //==== Compute Theo Vols ====//
    double totalTheoVol = 0;
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        totalTheoVol += tmv[i]->ComputeTheoVol();
    }

    //==== Compute Areas ====//
    double totalWetArea = 0.0;
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        totalWetArea  += tmv[i]->ComputeWetArea( table );
    }

    //==== Compute Total Volume ====//
    double totalWetVol = 0.0;
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        totalWetVol += tmv[i]->ComputeTrimVol();
    }

    double guessTotalWetVol = 0;
    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->m_GuessVol = 0.0;
        if ( tmv[i]->m_TheoArea > 0.0 )
        {
            tmv[i]->m_GuessVol = tmv[i]->m_TheoVol * tmv[i]->m_WetArea / tmv[i]->m_TheoArea;      // Guess
        }
        tmv[i]->m_WetVol = 0.0;
        guessTotalWetVol += tmv[i]->m_GuessVol;
    }

    // Share the trimmed volume out in proportion to the guesses, each share kept between zero and
    // the component's own theoretical volume (a negative component's lies below zero).  A component
    // whose share would leave that range gets the end it would pass and drops out, and what is
    // left, of either sign, is shared again among the rest; so this ends within one round per
    // component.  With no volume to share out, every component keeps none.
    vector < bool > full( tmv.size(), false );
    double leftOver = totalWetVol;
    bool sharing = ( guessTotalWetVol != 0.0 );
    while ( sharing )
    {
        double guessFree = 0.0;
        for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            if ( !full[i] )
            {
                guessFree += tmv[i]->m_GuessVol;
            }
        }

        if ( guessFree == 0.0 )
        {
            break;
        }

        // Every share in a round comes from the same remainder; what the full ones take comes off after.
        bool filled = false;
        double taken = 0.0;
        for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            if ( !full[i] )
            {
                double wet = tmv[i]->m_WetVol + tmv[i]->m_GuessVol / guessFree * leftOver;

                double lo = 0.0;
                double hi = tmv[i]->m_TheoVol;
                if ( hi < lo )
                {
                    lo = tmv[i]->m_TheoVol;
                    hi = 0.0;
                }

                if ( wet > hi || wet < lo )
                {
                    double end = lo;
                    if ( wet > hi )
                    {
                        end = hi;
                    }
                    taken += end - tmv[i]->m_WetVol;
                    tmv[i]->m_WetVol = end;
                    full[i] = true;
                    filled = true;
                }
            }
        }
        leftOver -= taken;

        if ( !filled )
        {
            for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
            {
                if ( !full[i] )
                {
                    tmv[i]->m_WetVol += tmv[i]->m_GuessVol / guessFree * leftOver;
                }
            }
            sharing = false;
        }
    }

    if ( degen )
    {
        bool matchFlag;
        vector< bool > matchVec( tmv.size(), false );
        // For each degenGeom
        for ( int i = 0; i < ( int )degenGeom.size(); i++ )
        {
            matchFlag = false;
            DegenPoint degenPoint = degenGeom[i].getDegenPoint();

            // Loop through tmesh vector
            for ( int j = 0; j < tmv.size(); j++ )
            {
                if ( matchVec[j] == false )
                {
                    // If its pointer id matches the current degenGeom
                    if ( degenGeom[i].getParentGeom()->GetID() == tmv[j]->m_OriginGeomID &&
                         degenGeom[i].getSurfNum() == tmv[j]->m_SurfNum )
                    {
                        degenPoint.area.push_back( tmv[j]->m_TheoArea );
                        degenPoint.areaWet.push_back( tmv[j]->m_WetArea );
                        degenPoint.vol.push_back( tmv[j]->m_TheoVol );
                        degenPoint.volWet.push_back( tmv[j]->m_WetVol );
                        matchVec[j] = true;
                        matchFlag = true;
                    }
                }
            }
            if ( !matchFlag )
            {
                degenPoint.area.push_back( 0.0 );
                degenPoint.areaWet.push_back( 0.0 );
                degenPoint.vol.push_back( 0.0 );
                degenPoint.volWet.push_back( 0.0 );
            }

            degenGeom[i].setDegenPoint( degenPoint );
        }
    }

    if ( !degen )
    {

        int ntags = -1;
        int nss = -1;

        vector < double > tagTheoAreaVec;
        vector < double > tagWetAreaVec;
        vector < string > tagNameVec;
        vector < string > tagIDVec;
        vector < vector < string > > vecTagIDVec;

        vector < double > ssTheoAreaVec;
        vector < double > ssWetAreaVec;
        vector < string > ssNameVec;
        vector < string > ssIDVec;

        if ( intSubsFlag )
        {
            // Subtract off dummy tag.
            ntags = table.GetNumTags() - 1;

            tagTheoAreaVec.resize( ntags, 0.0 );
            tagWetAreaVec.resize( ntags, 0.0 );
            tagNameVec.resize( ntags );
            tagIDVec.resize( ntags );
            vecTagIDVec.resize( ntags );

            for ( int j = 0; j < ntags; j++ )
            {
                tagNameVec[j] = table.GetTagNames( j );
                tagIDVec[j] = table.GetTagIDs( j );
                vecTagIDVec[j] = table.GetVecTagIDs( j );
            }

            // populate individual subsurfs
            for ( int j = 0; j < vecTagIDVec.size(); j++ )
            {
                // start at iter 1, skip the geom id since all subsurf ids are unique anyways
                for ( int k = 1; k < vecTagIDVec[j].size(); k++ )
                {
                    // add to subsurf ID vec if not already in there
                    if ( find( ssIDVec.begin(), ssIDVec.end(), vecTagIDVec[j][k] ) == ssIDVec.end() )
                    {
                        SubSurface* ss = SubSurfaceMgr.GetSubSurf( vecTagIDVec[j][k] );
                        if ( ss )
                        {
                            ParmContainer* pc = ss->GetParentContainerPtr();
                            if ( pc )
                            {
                                string full_name = pc->GetName() + "," + ss->GetName();
                                ssIDVec.push_back( vecTagIDVec[j][k] );
                                ssNameVec.push_back( full_name );
                            }
                        }
                    }
                }
            }

            nss = ssIDVec.size();

            ssTheoAreaVec.resize( nss, 0.0 );
            ssWetAreaVec.resize( nss, 0.0 );

            double theo;
            double wet;

            for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
            {
                for ( int j = 0; j < ntags; j++ )
                {
                    theo = tmv[i]->m_TagTheoAreaVec[j];
                    wet = tmv[i]->m_TagWetAreaVec[j];

                    tagTheoAreaVec[j] += theo;
                    tagWetAreaVec[j] += wet;

                    for ( int k = 1; k < vecTagIDVec[j].size(); k++ )
                    {
                        vector < string >::iterator ssid_iter = find( ssIDVec.begin(), ssIDVec.end(), vecTagIDVec[j][k] );
                        int ss_index = -1;
                        if ( ssid_iter != ssIDVec.end() )
                        {
                            ss_index = ssid_iter - ssIDVec.begin();
                        }
                        if ( ss_index > -1 )
                        {
                            ssTheoAreaVec[ss_index] += theo;
                            ssWetAreaVec[ss_index] += wet;
                        }
                    }
                }
            }
        }

        //==== Add Results ====//
        vector< string > name_vec;
        vector< double > theo_area_vec;
        vector< double > wet_area_vec;
        vector< double > theo_vol_vec;
        vector< double > wet_vol_vec;

        res->Add( new NameValData( "Num_Meshes", ( int )tmv.size(), "Number of components." ) );
        for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            TMesh* tmsh = tmv[i];
            name_vec.push_back( tmsh->m_NameStr );
            theo_area_vec.push_back( tmsh->m_TheoArea );
            wet_area_vec.push_back( tmsh->m_WetArea );
            theo_vol_vec.push_back( tmsh->m_TheoVol );
            wet_vol_vec.push_back( tmsh->m_WetVol );
        }

        res->Add( new NameValData( "Comp_Name", name_vec, "Component names." ) );
        res->Add( new NameValData( "Theo_Area", theo_area_vec, "Un-trimmed surface areas." ) );
        res->Add( new NameValData( "Wet_Area", wet_area_vec, "Trimmed contribution to combined surface area." ) );
        res->Add( new NameValData( "Theo_Vol", theo_vol_vec, "Un-trimmed volume." ) );
        res->Add( new NameValData( "Wet_Vol", wet_vol_vec, "Trimmed contribution to combined volume." ) );

        res->Add( new NameValData( "Num_Tags", ntags, "Number of tags." ) );
        res->Add( new NameValData( "Tag_Name", tagNameVec, "Tag names." ) );
        res->Add( new NameValData( "Tag_ID", tagIDVec, "Tag IDs." ) );
        res->Add( new NameValData( "Tag_Theo_Area", tagTheoAreaVec, "Un-trimmed surface area for tag." ) );
        res->Add( new NameValData( "Tag_Wet_Area", tagWetAreaVec, "Trimmed surface area for tag." ) );

        res->Add( new NameValData( "Num_SubSurfs", nss, "Number of SubSurfs." ) );
        res->Add( new NameValData( "SubSurf_Name", ssNameVec, "SubSurf names." ) );
        res->Add( new NameValData( "SubSurf_ID", ssIDVec, "SubSurf IDs." ) );
        res->Add( new NameValData( "SubSurf_Theo_Area", ssTheoAreaVec, "Un-trimmed surface area for SubSurf." ) );
        res->Add( new NameValData( "SubSurf_Wet_Area", ssWetAreaVec, "Trimmed surface area for SubSurf." ) );

        res->Add( new NameValData( "Total_Theo_Area", totalTheoArea, "Sum of component surface areas." ) );
        res->Add( new NameValData( "Total_Wet_Area", totalWetArea, "Trimmed combined wetted surface area." ) );
        res->Add( new NameValData( "Total_Theo_Vol", totalTheoVol, "Sum of component volumes." ) );
        res->Add( new NameValData( "Total_Wet_Vol", totalWetVol, "Trimmed combined volume." ) );

        res->Add( new NameValData( "Num_Degen_Tris_Removed", info.m_NumDegenerateTriDeleted, "Number of degenerate triangles removed during process." ) );
        res->Add( new NameValData( "Num_Open_Meshes_Removed", info.m_NumOpenMeshedDeleted, "Number of open meshes removed at start of process." ) );
        res->Add( new NameValData( "Num_Open_Meshes_Merged", info.m_NumOpenMeshesMerged, "Number of open meshes merged at start of process." ) );
        res->Add( new NameValData( "Meshes_Removed_Names", info.m_DeletedMeshes, "Names of removed meshes." ) );
        res->Add( new NameValData( "Meshes_Merged_Names", info.m_MergedMeshes, "Names of merged meshes." ) );

    }
}

void AreaSlice( vector<TMesh*> &tmv, vector<TMesh*> &slicevec, const BndBox &bbox,
                int numSlices, vec3d norm_axis, bool autoBounds, double start, double end,
                bool measureduct, Results *res )
{
    int i, j, s;

    //==== Transform mesh geoms to align with cutting plane normal vector ====//
    // Make sure the norm is not (0,0,0)
    if ( norm_axis.mag() == 0 )
    {
        return;
    }
    // Make sure norm is normalized
    norm_axis.normalize();

    // Find a point on the plane containing (0,0,0) with the norm normal vector
    vec3d pnt;
    if ( norm_axis.x() != 0 )
    {
        pnt[1] = 1;
        pnt[2] = 1;
        pnt[0] = -1 * ( norm_axis.y() * pnt.y() + norm_axis.z() * pnt.z() ) / norm_axis.x();
    }
    else if ( norm_axis.y() != 0 )
    {
        pnt[0] = 1;
        pnt[2] = 1;
        pnt[1] = -1 * ( norm_axis.x() * pnt.x() + norm_axis.z() * pnt.z() ) / norm_axis.y();
    }
    else if ( norm_axis.z() != 0 )
    {
        pnt[0] = 1;
        pnt[1] = 1;
        pnt[2] = -1 * ( norm_axis.x() * pnt.x() + norm_axis.y() * pnt.y() ) / norm_axis.z();
    }
    else
    {
        return;
    }

    pnt.normalize();
    vec3d tvec = cross( norm_axis, pnt );
    tvec.normalize();
    Matrix4d transMat;
    double tempMat[16] = {};
    tempMat[0] = norm_axis.x();
    tempMat[4] = norm_axis.y();
    tempMat[8] = norm_axis.z();
    tempMat[12] = 0;
    tempMat[1] = pnt.x();
    tempMat[5] = pnt.y();
    tempMat[9] = pnt.z();
    tempMat[13] = 0;
    tempMat[2] = tvec.x();
    tempMat[6] = tvec.y();
    tempMat[10] = tvec.z();
    tempMat[14] = 0;
    tempMat[3] = 0;
    tempMat[7] = 0;
    tempMat[11] = 0;
    tempMat[15] = 1;

    Matrix4d TransMat;
    TransMat.initMat( tempMat );

    TransformMeshVec( tmv, TransMat );
    BndBox tbbox = bbox;
    tbbox.Transform( TransMat );

    //==== Check For Open Meshes and Merge or Delete Them ====//
    MeshInfo info;
    MergeRemoveOpenMeshes( tmv, &info, false );


    res->Add( new NameValData( "Num_Degen_Triangles_Removed", info.m_NumDegenerateTriDeleted, "Number of degenerate triangles removed during process." ) );
    res->Add( new NameValData( "Num_Open_Meshes_Removed", info.m_NumOpenMeshedDeleted, "Number of open meshes removed at start of process." ) );
    res->Add( new NameValData( "Num_Open_Meshes_Merged", info.m_NumOpenMeshesMerged, "Number of open meshes merged at start of process." ) );
    res->Add( new NameValData( "Meshes_Removed_Names", info.m_DeletedMeshes, "Names of removed meshes." ) );
    res->Add( new NameValData( "Meshes_Merged_Names", info.m_MergedMeshes, "Names of merged meshes." ) );


    //==== Count Tris ====//
    int numTris = 0;
    for ( i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        numTris += tmv[i]->m_TVec.size();
    }

    //==== Count Components ====//
    vector< string > compIdVec;
    for ( i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        string id = tmv[i]->m_OriginGeomID;
        vector<string>::iterator iter;

        iter = find( compIdVec.begin(), compIdVec.end(), id );

        if ( iter == compIdVec.end() )
        {
            compIdVec.push_back( id );
        }
    }

    res->Add( new NameValData( "Num_Comps", ( int )compIdVec.size(), "Number of starting components." ) );
    res->Add( new NameValData( "Num_Meshes", ( int )tmv.size(), "Number of starting meshes." ) );
    res->Add( new NameValData( "Num_Tris", numTris, "Number of starting tris.") );
    res->Add( new NameValData( "Axis_Vector", norm_axis, "Normal vector for slice generation." ) );

    //==== Create Bnd Box for  Mesh Geoms ====//
    for ( i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        tmv[i]->LoadBndBox();
    }

    int slctype = vsp::CFD_STRUCTURE;
    if ( measureduct )
    {
        slctype = vsp::CFD_MEASURE_DUCT;
    }

    vector< double > loc_vec;
    bool mpslice = false; // Do counting for mass properties slicing.
    // Sub-tessellate the slice into smaller triangles.  The areas do not depend on it, but
    // small quads let the octree reject most of the model for each one, where a quad spanning
    // the whole section has to be tested against everything.
    bool tesselate = true;
    MakeSlices( slicevec, tbbox, GetModelLen( tmv ), numSlices, vsp::X_DIR, loc_vec, mpslice, tesselate, autoBounds, start, end, slctype );

    // Fill vector of cfdtypes so we don't have to pass TMeshVec all the way down.
    vector < int > bTypes( tmv.size() );
    vector < bool > thicksurf( tmv.size() );
    for ( i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        bTypes[i] = tmv[i]->m_SurfCfdType;
        thicksurf[i] = tmv[i]->m_ThickSurf;
    }

    //==== Load Bnding Box ====//
    for ( s = 0 ; s < ( int )slicevec.size() ; s++ )
    {
        TMesh* tm = slicevec[s];
        tm->LoadBndBox();

        //==== Intersect All Mesh Geoms ====//
        for ( i = 0 ; i < ( int )tmv.size() ; i++ )
        {
            tm->Intersect( tmv[i] );

            tmv[i]->RemoveIsectEdges();
        }

        //==== Split Intersected Tri in Mesh ====//
        tm->Split();

        //==== Determine Which Triangle Are Interior/Exterior ====//
        tm->DeterIntExt( tmv );

        //==== Mark which triangles to ignore ====//
        tm->SetIgnoreTriFlag( bTypes, thicksurf );

    }

    TransMat.affineInverse();

    vector< double > area_vec;
    vector < vec3d > AreaCenter;
    for ( s = 0 ; s < ( int )slicevec.size() ; s++ )
    {
        slicevec[s]->ComputeWetArea( MeshTagTable() );
        area_vec.push_back( slicevec[s]->m_WetArea );

        vec3d cen = slicevec[s]->m_AreaCenter;
        if ( slicevec[s]->m_WetArea <= 0 )
        {
            // An empty slice has no area to weight; use the middle of its plane.
            cen = tbbox.GetCenter();
            cen[ vsp::X_DIR ] = loc_vec[s];
        }
        AreaCenter.push_back( TransMat.xform( cen ) );
    }
    res->Add( new NameValData( "Slice_Area_Center", AreaCenter, "Slice center of area." ) );
    res->Add( new NameValData( "Num_Slices", ( int )slicevec.size(), "Number of slices." ) );
    res->Add( new NameValData( "Slice_Loc", loc_vec, "Position along slice axis." ) );
    res->Add( new NameValData( "Slice_Area", area_vec, "Area of slice." ) );



    //==== TransForm Slices and Mesh to Match Original Coord Sys ====//
    TransformMeshVec( slicevec, TransMat );
    TransformMeshVec( tmv, TransMat );
}

void MassSlice( vector<TMesh*> &tmv, vector<TMesh*> &slicevec, BndBox &bbox,
                vector<DegenGeom> &degenGeom, bool degen, int numSlices, int idir,
                double &totalMass, vec3d &centerOfGrav,
                vec3d &IxxIyyIzz, vec3d &IxyIxzIyz,
                const vector<TetraMassProp*> &pointMassVec,
                Results *res )
{
    double totalIxx = 0.0;
    double totalIyy = 0.0;
    double totalIzz = 0.0;
    double totalIxy = 0.0;
    double totalIxz = 0.0;
    double totalIyz = 0.0;

    int i, j, s;
    bool deleteopen = false;

    //==== Check For Open Meshes and Merge or Delete Them ====//
    MeshInfo info;
    MergeRemoveOpenMeshes( tmv, &info, deleteopen );

    int numTris = 0;

    if ( !degen )
    {
        res->Add( new NameValData( "Num_Degen_Triangles_Removed", info.m_NumDegenerateTriDeleted, "Number of degenerate triangles removed during process." ) );
        res->Add( new NameValData( "Num_Open_Meshes_Removed", info.m_NumOpenMeshedDeleted, "Number of open meshes removed at start of process."  ) );
        res->Add( new NameValData( "Num_Open_Meshes_Merged", info.m_NumOpenMeshesMerged, "Number of open meshes merged at start of process." ) );
        res->Add( new NameValData( "Meshes_Removed_Names", info.m_DeletedMeshes, "Names of removed meshes." ) );
        res->Add( new NameValData( "Meshes_Merged_Names", info.m_MergedMeshes, "Names of merged meshes." ) );
        res->Add( new NameValData( "Num_Total_Meshes", ( int )tmv.size(), "Number of starting meshes." ) );

        //==== Count Tris ====//
        for ( i = 0; i < ( int ) tmv.size(); i++ )
        {
            numTris += tmv[ i ]->m_TVec.size();
        }
        res->Add( new NameValData( "Num_Total_Tris", numTris, "Number of starting tris." ) );

    }

    //==== Augment ID with index to make symmetric copies unique. ====//
    for ( i = 0; i < ( int ) tmv.size(); i++ )
    {
        tmv[ i ]->m_OriginGeomID.append( std::to_string(( long long ) i ));
    }

    //==== Create Bnd Box for  Mesh Geoms ====//
    for ( i = 0; i < ( int ) tmv.size(); i++ )
    {
        tmv[ i ]->LoadBndBox();
    }

    //==== Update Bnd Box for  Combined ====//
    BndBox b;
    for ( i = 0; i < ( int ) tmv.size(); i++ )
    {
        b.Update( tmv[ i ]->m_TBox.m_Box );
    }
    bbox = b;

    //==== Build Slice Mesh Object =====//
    if ( numSlices < 3 )
    {
        numSlices = 3;
    }

    vector < double > slice_fill_vec;

    double sliceW = MakeSlices( slicevec, bbox, GetModelLen( tmv ), numSlices, idir, slice_fill_vec );

    // Fill vector of cfdtypes so we don't have to pass TMeshVec all the way down.
    vector < int > bTypes( tmv.size());
    vector < bool > thicksurf( tmv.size());
    for ( i = 0; i < ( int ) tmv.size(); i++ )
    {
        bTypes[ i ] = tmv[ i ]->m_SurfCfdType;
        thicksurf[ i ] = tmv[ i ]->m_ThickSurf;
    }

    //==== Load Bounding Box ====//
    for ( s = 0; s < ( int ) slicevec.size(); s++ )
    {
        TMesh *tm = slicevec[ s ];
        tm->LoadBndBox();

        //==== Intersect All Mesh Geoms ====//
        for ( i = 0; i < ( int ) tmv.size(); i++ )
        {
            // Only intersect mass slice with thick surfaces.
            if ( tmv[ i ]->m_ThickSurf )
            {
                tm->Intersect( tmv[ i ] );

                tmv[ i ]->RemoveIsectEdges();
            }
        }

        //==== Split Intersected Tri in Mesh ====//
        tm->Split();

        //==== Determine Which Triangle Are Interior/Exterior ====//
        tm->DeterIntExt( tmv );

        //==== Mark which triangles to ignore ====//
        tm->SetIgnoreTriFlag( bTypes, thicksurf );

    }

    //==== Intersect All Mesh Geoms ====//
    for ( i = 0; i < ( int ) tmv.size(); i++ )
    {
        for ( j = i + 1; j < ( int ) tmv.size(); j++ )
        {
            tmv[ i ]->Intersect( tmv[ j ] );
        }
    }

    //==== Split Intersected Tri in Mesh ====//
    for ( i = 0; i < ( int ) tmv.size(); i++ )
    {
        tmv[ i ]->Split();
    }

    //==== Determine Which Triangle Are Interior/Exterior ====//
    for ( i = 0; i < ( int ) tmv.size(); i++ )
    {
        tmv[ i ]->DeterIntExt( tmv );
    }

    //==== Mark which triangles to ignore ====//
    for ( i = 0; i < ( int ) tmv.size(); i++ )
    {
        tmv[ i ]->SetIgnoreTriFlag( bTypes, thicksurf );
    }

    //==== Do Shell Calcs ====//
    vector < TriShellMassProp * > triShellVec;
    for ( s = 0; s < ( int ) tmv.size(); s++ )
    {
        TMesh *tm = tmv[ s ];
        if ( tm->m_ShellFlag || degen )
        {
            if ( degen )
            {
                tm->m_ShellMassArea = 1.0;
            }
            for ( i = 0; i < ( int ) tm->m_TVec.size(); i++ )
            {
                TTri *tri = tm->m_TVec[ i ];
                if ( tri->m_SplitVec.size())
                {
                    for ( j = 0; j < ( int ) tri->m_SplitVec.size(); j++ )
                    {
                        if ( !tri->m_SplitVec[ j ]->m_IgnoreTriFlag )
                        {
                            TriShellMassProp *tsmp = new TriShellMassProp( tm->m_OriginGeomID, tm->m_ShellMassArea,
                                                                           tri->m_SplitVec[ j ]->m_N0->m_Pnt,
                                                                           tri->m_SplitVec[ j ]->m_N1->m_Pnt,
                                                                           tri->m_SplitVec[ j ]->m_N2->m_Pnt );
                            triShellVec.push_back( tsmp );
                        }
                    }
                }
                else if ( !tri->m_IgnoreTriFlag )
                {
                    TriShellMassProp *tsmp = new TriShellMassProp( tm->m_OriginGeomID, tm->m_ShellMassArea,
                                                                   tri->m_N0->m_Pnt, tri->m_N1->m_Pnt,
                                                                   tri->m_N2->m_Pnt );
                    triShellVec.push_back( tsmp );
                }
            }
        }
    }

    //==== Build Tetrahedrons ====//
    double prismLength = sliceW;
    vector < vector < TetraMassProp * > > tetraVecVec( slicevec.size());

    for ( s = 0; s < ( int ) slicevec.size(); s++ )
    {
        TMesh *tm = slicevec[ s ];
        for ( i = 0; i < ( int ) tm->m_TVec.size(); i++ )
        {
            TTri *tri = tm->m_TVec[ i ];

            if ( tri->m_SplitVec.size())
            {
                for ( j = 0; j < ( int ) tri->m_SplitVec.size(); j++ )
                {
                    if ( !tri->m_SplitVec[ j ]->m_IgnoreTriFlag )
                    {
                        if ( degen )
                        {
                            tri->m_SplitVec[ j ]->m_Density = 1.0;
                        }
                        CreatePrism( tetraVecVec[ s ], tri->m_SplitVec[ j ], prismLength, idir );
                    }
                }
            }
            else if ( !tri->m_IgnoreTriFlag )
            {
                if ( degen )
                {
                    tri->m_Density = 1.0;
                }
                CreatePrism( tetraVecVec[ s ], tri, prismLength, idir );
            }
        }
    }

    double totalVol = 0.0;

    vector < double > mass_fill_vec;
    vector < vec3d > cg_fill_vec;
    vector < double > ixx_fill_vec;
    vector < double > iyy_fill_vec;
    vector < double > izz_fill_vec;
    vector < double > ixy_fill_vec;
    vector < double > ixz_fill_vec;
    vector < double > iyz_fill_vec;
    vector < double > vol_fill_vec;

    if ( !degen )
    {

        // Filling mass calcs
        double fillVol = 0.0;
        vec3d fillMoment( 0, 0, 0 );
        vec3d fillCG( 0, 0, 0 );
        double fillMass = 0.0;
        double fillIxx, fillIyy, fillIzz;
        double fillIxy, fillIxz, fillIyz;
        fillIxx = fillIyy = fillIzz = 0.0;
        fillIxy = fillIxz = fillIyz = 0.0;

        for ( j = 0; j < tetraVecVec.size(); j++ )
        {
            double sliceVol = 0.0;
            vec3d sliceMoment( 0, 0, 0 );
            vec3d sliceCG( 0, 0, 0 );
            double sliceMass = 0.0;

            vec3d oldCG = fillCG;
            double oldMass = fillMass;

            for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
            {
                sliceVol += tetraVecVec[ j ][ i ]->m_Vol;
            }
            fillVol += sliceVol;

            for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
            {
                sliceMass += tetraVecVec[ j ][ i ]->m_Mass;
                sliceMoment = sliceMoment + tetraVecVec[ j ][ i ]->m_CG * tetraVecVec[ j ][ i ]->m_Mass;
            }

            if ( sliceMass )
            {
                sliceCG = sliceMoment * ( 1.0 / sliceMass );
            }

            fillMoment = fillMoment + sliceMoment;
            fillMass += sliceMass;

            if ( fillMass )
            {
                fillCG = fillMoment * ( 1.0 / fillMass );
            }

            double x = fillCG.x() - oldCG.x();
            double y = fillCG.y() - oldCG.y();
            double z = fillCG.z() - oldCG.z();

            // Transform running total to new CG location
            fillIxx = fillIxx + oldMass * ((y * y) + (z * z));
            fillIyy = fillIyy + oldMass * ((x * x) + (z * z));
            fillIzz = fillIzz + oldMass * ((x * x) + (y * y));

            fillIxy = fillIxy + oldMass * (x * y);
            fillIxz = fillIxz + oldMass * (x * z);
            fillIyz = fillIyz + oldMass * (y * z);

            // Add in all tets, no need to form slice subtotal.
            for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
            {
                TetraMassProp *tet = tetraVecVec[ j ][ i ];
                x = fillCG.x() - tet->m_CG.x();
                y = fillCG.y() - tet->m_CG.y();
                z = fillCG.z() - tet->m_CG.z();
                fillIxx += tet->m_Ixx + tet->m_Mass * ((y * y) + (z * z));
                fillIyy += tet->m_Iyy + tet->m_Mass * ((x * x) + (z * z));
                fillIzz += tet->m_Izz + tet->m_Mass * ((x * x) + (y * y));

                fillIxy += tet->m_Ixy + tet->m_Mass * x * y;
                fillIxz += tet->m_Ixz + tet->m_Mass * x * z;
                fillIyz += tet->m_Iyz + tet->m_Mass * y * z;
            }

            vol_fill_vec.push_back( fillVol );
            mass_fill_vec.push_back( fillMass );
            cg_fill_vec.push_back( fillCG );
            ixx_fill_vec.push_back( fillIxx );
            iyy_fill_vec.push_back( fillIyy );
            izz_fill_vec.push_back( fillIzz );
            ixy_fill_vec.push_back( fillIxy );
            ixz_fill_vec.push_back( fillIxz );
            iyz_fill_vec.push_back( fillIyz );
        }

        // Normal mass calcs below.

        int jpointmass = tetraVecVec.size();
        tetraVecVec.resize( jpointmass + 1 );

        //==== Add in Point Masses ====//
        for ( i = 0; i < ( int ) pointMassVec.size(); i++ )
        {
            tetraVecVec[ jpointmass ].push_back( pointMassVec[ i ] );
        }

        int ntet = 0;
        for ( j = 0; j < tetraVecVec.size(); j++ )
        {
            ntet += tetraVecVec[ j ].size();
        }
        int nshell = triShellVec.size();

        vector < double > dv( ntet );
        int k = 0;
        for ( j = 0; j < tetraVecVec.size(); j++ )
        {
            for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
            {
                dv[k] = tetraVecVec[ j ][ i ]->m_Vol;
                k++;
            }
        }
        totalVol = compsum( dv );
        dv.clear();

        totalMass = 0.0;
        vector < double > dm( ntet + nshell );
        vec3d cg( 0, 0, 0 );
        vector < vec3d > dcg( ntet + nshell );
        k = 0;
        for ( j = 0; j < tetraVecVec.size(); j++ )
        {
            for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
            {
                dm[k] = tetraVecVec[ j ][ i ]->m_Mass;

                dcg[k] = tetraVecVec[ j ][ i ]->m_CG * tetraVecVec[ j ][ i ]->m_Mass;
                k++;
            }
        }
        for ( i = 0; i < ( int ) triShellVec.size(); i++ )
        {
            dm[k] = triShellVec[ i ]->m_Mass;

            dcg[k] = triShellVec[ i ]->m_CG * triShellVec[ i ]->m_Mass;
            k++;
        }
        totalMass = compsum( dm );
        dm.clear();
        cg = compsum( dcg );
        dcg.clear();

        if ( totalMass )
        {
            cg = cg * ( 1.0 / totalMass );
        }

        centerOfGrav = cg;

        totalIxx = totalIyy = totalIzz = 0.0;
        totalIxy = totalIxz = totalIyz = 0.0;
        vector < double > dIxx( ntet + nshell );
        vector < double > dIyy( ntet + nshell );
        vector < double > dIzz( ntet + nshell );
        vector < double > dIxy( ntet + nshell );
        vector < double > dIxz( ntet + nshell );
        vector < double > dIyz( ntet + nshell );
        k = 0;
        for ( j = 0; j < tetraVecVec.size(); j++ )
        {
            for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
            {
                TetraMassProp *tet = tetraVecVec[ j ][ i ];
                double x = cg.x() - tet->m_CG.x();
                double y = cg.y() - tet->m_CG.y();
                double z = cg.z() - tet->m_CG.z();

                dIxx[k] = tet->m_Ixx + tet->m_Mass * ((y * y) + (z * z));
                dIyy[k] = tet->m_Iyy + tet->m_Mass * ((x * x) + (z * z));
                dIzz[k] = tet->m_Izz + tet->m_Mass * ((x * x) + (y * y));

                dIxy[k] = tet->m_Ixy + tet->m_Mass * x * y;
                dIxz[k] = tet->m_Ixz + tet->m_Mass * x * z;
                dIyz[k] = tet->m_Iyz + tet->m_Mass * y * z;
                k++;
            }
        }
        for ( i = 0; i < ( int ) triShellVec.size(); i++ )
        {
            TriShellMassProp *trs = triShellVec[ i ];
            double x = cg.x() - trs->m_CG.x();
            double y = cg.y() - trs->m_CG.y();
            double z = cg.z() - trs->m_CG.z();

            dIxx[k] = trs->m_Ixx + trs->m_Mass * ((y * y) + (z * z));
            dIyy[k] = trs->m_Iyy + trs->m_Mass * ((x * x) + (z * z));
            dIzz[k] = trs->m_Izz + trs->m_Mass * ((x * x) + (y * y));

            dIxy[k] = trs->m_Ixy + trs->m_Mass * x * y;
            dIxz[k] = trs->m_Ixz + trs->m_Mass * x * z;
            dIyz[k] = trs->m_Iyz + trs->m_Mass * y * z;
            k++;
        }
        totalIxx = compsum( dIxx );
        totalIyy = compsum( dIyy );
        totalIzz = compsum( dIzz );
        totalIxy = compsum( dIxy );
        totalIxz = compsum( dIxz );
        totalIyz = compsum( dIyz );

        dIxx.clear();
        dIyy.clear();
        dIzz.clear();
        dIxy.clear();
        dIxz.clear();
        dIyz.clear();
    }

    // Pack up inertias for output.
    IxxIyyIzz = vec3d( totalIxx, totalIyy, totalIzz );
    IxyIxzIyz = vec3d( totalIxy, totalIxz, totalIyz );

    vector < string > name_vec;
    vector < string > id_vec;
    vector < double > mass_vec;
    vector < vec3d > cg_vec;
    vector < double > ixx_vec;
    vector < double > iyy_vec;
    vector < double > izz_vec;
    vector < double > ixy_vec;
    vector < double > ixz_vec;
    vector < double > iyz_vec;
    vector < double > vol_vec;

    //==== Calculate Properties on a Per Component Basis ====//
    vector < vec3d > compSolidCg, compShellCg;
    vector < vector < double > > compSolidI, compShellI;

    for ( s = 0; s < ( int ) tmv.size(); s++ )
    {
        TMesh *tm = tmv[ s ];
        string id = tm->m_OriginGeomID;
        id_vec.push_back( id );

        double compVol = 0.0;
        vec3d cg = vec3d( 0, 0, 0 );
        double compMass = 0.0;
        vec3d cgSolid( 0, 0, 0 ), cgShell( 0, 0, 0 );
        double compVolSolid = 0.0, compAreaShell = 0.0;

        for ( j = 0; j < tetraVecVec.size(); j++ )
        {
            for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
            {
                if ( !tetraVecVec[ j ][ i ]->m_CompId.compare( id ))
                {
                    compVol += tetraVecVec[ j ][ i ]->m_Vol;
                    compMass += tetraVecVec[ j ][ i ]->m_Mass;
                    cg = cg + tetraVecVec[ j ][ i ]->m_CG * tetraVecVec[ j ][ i ]->m_Mass;

                    compVolSolid += tetraVecVec[ j ][ i ]->m_Vol;
                    cgSolid = cgSolid + tetraVecVec[ j ][ i ]->m_CG * tetraVecVec[ j ][ i ]->m_Vol;
                }
            }
        }

        for ( i = 0; i < ( int ) triShellVec.size(); i++ )
        {
            if ( !triShellVec[ i ]->m_CompId.compare( id ))
            {
                compMass += triShellVec[ i ]->m_Mass;
                cg = cg + triShellVec[ i ]->m_CG * triShellVec[ i ]->m_Mass;

                compAreaShell += triShellVec[ i ]->m_TriArea;
                cgShell = cgShell + triShellVec[ i ]->m_CG * triShellVec[ i ]->m_TriArea;
            }
        }

        if ( compMass )
        {
            cg = cg * ( 1.0 / compMass );
        }
        if ( compVolSolid )
        {
            cgSolid = cgSolid * ( 1.0 / compVolSolid );
        }
        if ( compAreaShell )
        {
            cgShell = cgShell * ( 1.0 / compAreaShell );
        }

        compSolidCg.push_back( cgSolid );
        compShellCg.push_back( cgShell );



        double compIxx = 0.0;
        double compIyy = 0.0;
        double compIzz = 0.0;
        double compIxy = 0.0;
        double compIxz = 0.0;
        double compIyz = 0.0;

        double compSolidIxx = 0.0;
        double compSolidIyy = 0.0;
        double compSolidIzz = 0.0;
        double compSolidIxy = 0.0;
        double compSolidIxz = 0.0;
        double compSolidIyz = 0.0;

        double compShellIxx = 0.0;
        double compShellIyy = 0.0;
        double compShellIzz = 0.0;
        double compShellIxy = 0.0;
        double compShellIxz = 0.0;
        double compShellIyz = 0.0;

        for ( j = 0; j < tetraVecVec.size(); j++ )
        {
            for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
            {
                TetraMassProp *tet = tetraVecVec[ j ][ i ];
                if ( !tet->m_CompId.compare( id ))
                {
                    double x = cg.x() - tet->m_CG.x();
                    double y = cg.y() - tet->m_CG.y();
                    double z = cg.z() - tet->m_CG.z();
                    compIxx += tet->m_Ixx + tet->m_Mass * ((y * y) + (z * z));
                    compIyy += tet->m_Iyy + tet->m_Mass * ((x * x) + (z * z));
                    compIzz += tet->m_Izz + tet->m_Mass * ((x * x) + (y * y));

                    compIxy += tet->m_Ixy + tet->m_Mass * x * y;
                    compIxz += tet->m_Ixz + tet->m_Mass * x * z;
                    compIyz += tet->m_Iyz + tet->m_Mass * y * z;

                    if ( tet->m_Vol > 0.0 )
                    {
                        compSolidIxx += tet->m_Ixx + tet->m_Vol * ((y * y) + (z * z));
                        compSolidIyy += tet->m_Iyy + tet->m_Vol * ((x * x) + (z * z));
                        compSolidIzz += tet->m_Izz + tet->m_Vol * ((x * x) + (y * y));

                        compSolidIxy += tet->m_Ixy + tet->m_Vol * x * y;
                        compSolidIxz += tet->m_Ixz + tet->m_Vol * x * z;
                        compSolidIyz += tet->m_Iyz + tet->m_Vol * y * z;
                    }
                }
            }
        }
        for ( i = 0; i < ( int ) triShellVec.size(); i++ )
        {
            TriShellMassProp *trs = triShellVec[ i ];
            if ( !trs->m_CompId.compare( id ))
            {
                double x = cg.x() - trs->m_CG.x();
                double y = cg.y() - trs->m_CG.y();
                double z = cg.z() - trs->m_CG.z();
                compIxx += trs->m_Ixx + trs->m_Mass * ((y * y) + (z * z));
                compIyy += trs->m_Iyy + trs->m_Mass * ((x * x) + (z * z));
                compIzz += trs->m_Izz + trs->m_Mass * ((x * x) + (y * y));

                compIxy += trs->m_Ixy + trs->m_Mass * x * y;
                compIxz += trs->m_Ixz + trs->m_Mass * x * z;
                compIyz += trs->m_Iyz + trs->m_Mass * y * z;

                compShellIxx += trs->m_Ixx + trs->m_TriArea * ((y * y) + (z * z));
                compShellIyy += trs->m_Iyy + trs->m_TriArea * ((x * x) + (z * z));
                compShellIzz += trs->m_Izz + trs->m_TriArea * ((x * x) + (y * y));

                compShellIxy += trs->m_Ixy + trs->m_TriArea * x * y;
                compShellIxz += trs->m_Ixz + trs->m_TriArea * x * z;
                compShellIyz += trs->m_Iyz + trs->m_TriArea * y * z;
            }
        }

        //==== Load Component Results ====//
        name_vec.push_back( tm->m_NameStr );
        mass_vec.push_back( compMass );
        cg_vec.push_back( cg );
        ixx_vec.push_back( compIxx );
        iyy_vec.push_back( compIyy );
        izz_vec.push_back( compIzz );
        ixy_vec.push_back( compIxy );
        ixz_vec.push_back( compIxz );
        iyz_vec.push_back( compIyz );
        vol_vec.push_back( compVol );

        vector < double > tempSolidI;
        tempSolidI.push_back( compSolidIxx );
        tempSolidI.push_back( compSolidIyy );
        tempSolidI.push_back( compSolidIzz );
        tempSolidI.push_back( compSolidIxy );
        tempSolidI.push_back( compSolidIxz );
        tempSolidI.push_back( compSolidIyz );

        compSolidI.push_back( tempSolidI );

        vector < double > tempShellI;
        tempShellI.push_back( compShellIxx );
        tempShellI.push_back( compShellIyy );
        tempShellI.push_back( compShellIzz );
        tempShellI.push_back( compShellIxy );
        tempShellI.push_back( compShellIxz );
        tempShellI.push_back( compShellIyz );

        compShellI.push_back( tempShellI );

    }

    if ( !degen )
    {

        for ( i = 0; i < pointMassVec.size(); i++ )
        {
            id_vec.push_back( pointMassVec[ i ]->m_CompId );
            name_vec.push_back( pointMassVec[ i ]->m_Name );
            mass_vec.push_back( pointMassVec[ i ]->m_Mass );
            cg_vec.push_back( pointMassVec[ i ]->m_CG );
            ixx_vec.push_back( pointMassVec[ i ]->m_Ixx );
            iyy_vec.push_back( pointMassVec[ i ]->m_Iyy );
            izz_vec.push_back( pointMassVec[ i ]->m_Izz );
            ixy_vec.push_back( pointMassVec[ i ]->m_Ixy );
            ixz_vec.push_back( pointMassVec[ i ]->m_Ixz );
            iyz_vec.push_back( pointMassVec[ i ]->m_Iyz );
            vol_vec.push_back( pointMassVec[ i ]->m_Vol );
        }

        res->Add( new NameValData( "Num_Comps", (int)name_vec.size(), "Number of components." ) );
        res->Add( new NameValData( "Comp_Name", name_vec, "Component names." ) );
        res->Add( new NameValData( "Comp_ID", id_vec, "Component IDs." ) );
        res->Add( new NameValData( "Comp_Mass", mass_vec, "Component contribution to mass." ) );
        res->Add( new NameValData( "Comp_CG", cg_vec, "CG of component contribution to mass." ) );
        res->Add( new NameValData( "Comp_Ixx", ixx_vec, "Component contribution to Ixx." ) );
        res->Add( new NameValData( "Comp_Iyy", iyy_vec, "Component contribution to Iyy." ) );
        res->Add( new NameValData( "Comp_Izz", izz_vec, "Component contribution to Izz." ) );
        res->Add( new NameValData( "Comp_Ixy", ixy_vec, "Component contribution to Ixy." ) );
        res->Add( new NameValData( "Comp_Ixz", ixz_vec, "Component contribution to Ixx." ) );
        res->Add( new NameValData( "Comp_Iyz", iyz_vec, "Component contribution to Iyz." ) );
        res->Add( new NameValData( "Comp_Vol", vol_vec, "Component contribution to volume." ) );

        res->Add( new NameValData( "Num_Fill_Slice", ( int )slice_fill_vec.size(), "Number of filling slices." ) );
        res->Add( new NameValData( "Fill_Slice", slice_fill_vec, "Fill slice coordinate." ) );
        res->Add( new NameValData( "Fill_Mass", mass_fill_vec, "Progressive filling mass." ) );
        res->Add( new NameValData( "Fill_CG", cg_fill_vec, "Progressive filling CG." ) );
        res->Add( new NameValData( "Fill_Ixx", ixx_fill_vec, "Progressive filling Ixx." ) );
        res->Add( new NameValData( "Fill_Iyy", iyy_fill_vec, "Progressive filling Iyy." ) );
        res->Add( new NameValData( "Fill_Izz", izz_fill_vec, "Progressive filling Izz." ) );
        res->Add( new NameValData( "Fill_Ixy", ixy_fill_vec, "Progressive filling Ixy." ) );
        res->Add( new NameValData( "Fill_Ixz", ixz_fill_vec, "Progressive filling Ixz." ) );
        res->Add( new NameValData( "Fill_Iyz", iyz_fill_vec, "Progressive filling Iyz." ) );
        res->Add( new NameValData( "Fill_Vol", vol_fill_vec, "Progressive filling volume." ) );

        //==== Totals ====//
        res->Add( new NameValData( "Total_Mass", totalMass, "Combined mass." ) );
        res->Add( new NameValData( "Total_CG", centerOfGrav, "Combined CG." ) );
        res->Add( new NameValData( "Total_Ixx", totalIxx, "Combined Ixx." ) );
        res->Add( new NameValData( "Total_Iyy", totalIyy, "Combined Iyy." ) );
        res->Add( new NameValData( "Total_Izz", totalIzz, "Combined Izz." ) );
        res->Add( new NameValData( "Total_Ixy", totalIxy, "Combined Ixy." ) );
        res->Add( new NameValData( "Total_Ixz", totalIxz, "Combined Ixz." ) );
        res->Add( new NameValData( "Total_Iyz", totalIyz, "Combined Iyz." ) );
        res->Add( new NameValData( "Total_Volume", totalVol, "Combined volume." ) );
    }
    else
    {
        bool matchFlag;
        vector < bool > matchVec( tmv.size(), false );
        // For each degenGeom
        for ( i = 0; i < ( int ) degenGeom.size(); i++ )
        {
            matchFlag = false;
            DegenPoint degenPoint = degenGeom[ i ].getDegenPoint();

            // Loop through tmesh vector
            for ( j = 0; j < tmv.size(); j++ )
            {
                if ( matchVec[ j ] == false )
                {
                    // If its pointer id matches the current degenGeom
                    string geomid = degenGeom[ i ].getParentGeom()->GetID();
                    if ( geomid.compare( 0, geomid.size(), tmv[ j ]->m_OriginGeomID, 0, geomid.size()) == 0 &&
                         degenGeom[ i ].getSurfNum() == tmv[ j ]->m_SurfNum )
                    {
                        degenPoint.Isolid.push_back( compSolidI[ j ] );
                        degenPoint.Ishell.push_back( compShellI[ j ] );
                        degenPoint.xcgSolid.push_back( compSolidCg[ j ] );
                        degenPoint.xcgShell.push_back( compShellCg[ j ] );
                        matchVec[ j ] = true;

                        matchFlag = true;
                    }
                }
            }
            if ( !matchFlag )
            {
                degenPoint.Isolid.push_back( vector < double >( 6, 0.0 ));
                degenPoint.Ishell.push_back( vector < double >( 6, 0.0 ));
                degenPoint.xcgSolid.push_back( vec3d( 0.0, 0.0, 0.0 ));
                degenPoint.xcgShell.push_back( vec3d( 0.0, 0.0, 0.0 ));
            }

            degenGeom[ i ].setDegenPoint( degenPoint );
        }
    }

    //==== Clean Up Mess ====//
    for ( j = 0; j < tetraVecVec.size(); j++ )
    {
        for ( i = 0; i < ( int ) tetraVecVec[ j ].size(); i++ )
        {
            delete tetraVecVec[ j ][ i ];
        }
    }

    for ( i = 0; i < ( int ) triShellVec.size(); i++ )
    {
        delete triShellVec[ i ];
    }

    if ( !degen )
    {
        //==== Get Rid of TMeshes  that are not shells ====//
        vector < TMesh * > newTMeshVec;
        for ( i = 0; i < ( int ) tmv.size(); i++ )
        {
            if ( tmv[ i ]->m_ShellFlag )
            {
                newTMeshVec.push_back( tmv[ i ] );
            }
            else
            {
                delete tmv[ i ];
            }
        }
        tmv = newTMeshVec;
    }
}


