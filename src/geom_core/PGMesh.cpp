//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//******************************************************************************
//
//    Polygon Mesh Geometry Class
//
//
//   Rob McDonald
//
//
//******************************************************************************

#include <cmath>
#include <map>

#include "PGMesh.h"
#include "StlHelper.h"
#include "Matrix4d.h"
#include "VspUtil.h"
#include "SubSurfaceMgr.h"
#include "FileUtil.h"
#include "PntNodeMerge.h"
#include "CoincidentPnts.h"
#include "FastFormat.h"

#include "triangle.h"
#include "triangle_api.h"

#include "delabella.h"
#include "predicates.h"

#include <algorithm>
#include <cfloat>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <iterator>
#include <utility>
#include <new>

#include "StringUtil.h"
#include "HingeGeom.h"
#include "Vehicle.h"
#include "VehicleMgr.h"
#include "Geom.h"
#include "APIDefines.h"
#include "BndBox.h"
#include "SubSurface.h"
#include "TMesh.h"

//////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////

PGPoint::PGPoint()
{
    m_DeleteMeFlag = false;
    m_ID = -1;
}


PGPoint::PGPoint( const vec3d& p )
{
    m_Pnt = p;
    m_ID = -1;
    m_DeleteMeFlag = false;
}

PGPoint::~PGPoint()
{
}

void PGPoint::AddConnectNode( PGNode* n )
{
    if ( vector_contains_val( m_NodeVec, n ) )
    {
        return;
    }
    m_NodeVec.push_back( n );
}

void PGPoint::RemoveConnectNode( const PGNode* n )
{
    vector_remove_val( m_NodeVec, const_cast < PGNode* > ( n ) );
}

void PGPoint::NodeForgetPoint( PGNode* n ) const
{
    n->m_Pt = nullptr;
}

bool PGPoint::Check() const
{
    if ( m_DeleteMeFlag )
    {
        return false;
    }

    for ( int i = 0; i < m_NodeVec.size(); i++ )
    {
        if ( !m_NodeVec[i] )
        {
            return false;
        }
    }
    return true;
}


//////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////

PGNode::PGNode( PGPoint *pptr )
{
    m_Pt = pptr;
    m_DeleteMeFlag = false;
}

PGNode::~PGNode()
{
}

void PGNode::GetConnectNodes( vector< PGNode* > & cnVec ) const
{
    cnVec.resize( m_EdgeVec.size() );

    for ( int i = 0 ; i < ( int )m_EdgeVec.size() ; i++ )
    {
        cnVec[i] = m_EdgeVec[ i ]->OtherNode( this );
    }
}

void PGNode::GetConnectFaces( vector< PGFace* > & cfVec ) const
{
    cfVec.clear();
    for ( int i = 0 ; i < ( int )m_EdgeVec.size() ; i++ )
    {
        vector< PGFace* > fvec( m_EdgeVec[i]->m_FaceVec.begin(), m_EdgeVec[i]->m_FaceVec.end() );

        for ( int j = 0; j < ( int )fvec.size(); j++ )
        {
            PGFace* f = fvec[j];
            if ( f && !vector_contains_val( cfVec, f ) )
            {
                cfVec.push_back( f );
            }
        }
    }
}

void PGNode::GetTags( vector < int > & tags ) const
{
    for( std::unordered_map< int, vec2d >::const_iterator it = m_TagUWMap.begin(); it != m_TagUWMap.end(); ++it )
    {
        tags.push_back( it->first );
    }
}

bool PGNode::GetUW( const int tag, vec2d &uw ) const
{
    // Try to find uw with matching tag.
    unordered_map < int, vec2d >::const_iterator it = m_TagUWMap.find( tag );

    // If there is a match
    if ( it != m_TagUWMap.end() )
    {
        uw = it->second;
        return true;
    }

    // No match.
    uw = vec2d();
    return false;
}

PGEdge * PGNode::FindEdge( const PGNode* n ) const
{
    for ( int k = 0; k < (int)m_EdgeVec.size(); k++ )
    {
        if ( m_EdgeVec[k]->OtherNode( this ) == n )
        {
            return m_EdgeVec[k];
        }
    }
    return nullptr;
}

bool PGNode::UsedBy( const PGEdge* e ) const
{
    return vector_contains_val( m_EdgeVec, const_cast < PGEdge* > ( e ) );
}

void PGNode::AddConnectEdge( PGEdge* e )
{
    if ( vector_contains_val( m_EdgeVec, e ) )
    {
        return;
    }
    m_EdgeVec.push_back( e );
}

void PGNode::RemoveConnectEdge( const PGEdge* e )
{
    vector_remove_val( m_EdgeVec, const_cast < PGEdge* > ( e ) );
}

void PGNode::EdgeForgetNode( PGEdge* e ) const
{
    e->ReplaceNode( this, nullptr );
}

bool PGNode::FaceRemoveNodeTest( PGFace* f ) const
{
    vec3d nvec = f->m_Nvec;

    vector < PGNode* > nods;
    f->GetNodes( nods );

    vector < PGNode* > triNodeVec;
    PGFace::Triangulate( nods, nvec, triNodeVec );
    double Area1 = PGFace::ComputeArea( triNodeVec );

    if ( nods.size() > 1 )
    {
        if ( nods[0] == this )
        {
            nods.pop_back();
            nods[0] = nods.back();
        }
        else
        {
            vector_remove_val( nods, const_cast< PGNode* > ( this ) );
        }
    }


    triNodeVec.clear();
    PGFace::Triangulate( nods, nvec, triNodeVec );
    double Area2 = PGFace::ComputeArea( triNodeVec );

    if ( Area2 >= 0.9 * Area1 )
    {
        return true;
    }
    return false;
}

bool PGNode::ColinearNode() const
{
    // Node colinearity tolerance.
    double tol = 1.0e-12;

    if ( m_EdgeVec.size() == 2 )
    {
        PGEdge *e0 = m_EdgeVec[0];
        PGEdge *e1 = m_EdgeVec[1];

        if ( e0->SameFaces( e1 ) )
        {
            if ( e0->m_FaceVec.size() == 0 ) // Should be invalid
            {
                return false;
            }
            if ( e0->m_FaceVec.size() == 1 ) // Only check straightness on manifold == 1 edges.
            {
                PGFace *f = e0->m_FaceVec[0];

                return FaceRemoveNodeTest( f );
            }
            else if ( e0->m_FaceVec.size() == 2 )
            {
                PGFace *f0 = e0->m_FaceVec[0];
                PGFace *f1 = e0->m_FaceVec[1];

                // Removing a corner of a triangle would leave it with two nodes.
                if ( f0->m_EdgeVec.size() <= 3 || f1->m_EdgeVec.size() <= 3 )
                {
                    return false;
                }

                // On a boundary between tags, only a straight run may lose a node.
                if ( f0->m_Tag != f1->m_Tag )
                {
                    PGNode *n0 = e0->OtherNode( this );
                    PGNode *n1 = e1->OtherNode( this );

                    vec3d v0 = n0->m_Pt->m_Pnt - m_Pt->m_Pnt;
                    vec3d v1 = m_Pt->m_Pnt - n1->m_Pt->m_Pnt;

                    double ang = angle( v0, v1 ) * 180.0 / M_PI;

                    if ( ang < 5 )
                    {
                        return true;
                    }
                    else
                    {
                        return false;
                    }
                }
                return true;
            }
            else // For manifold >=2 edges, logical check suffices.
            {
                return true;
            }
        }
    }
    return false;
}

// Count the number of intersection edges that use this node.  Interior nodes of an
// intersection curve will have exactly two.  Other counts indicate curve end points
// or junctions between multiple intersection curves.
int PGNode::IntersectionEdgeCount() const
{
    int cnt = 0;
    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        PGEdge *e = m_EdgeVec[i];
        if ( e && e->IntersectionEdge() )
        {
            cnt++;
        }
    }
    return cnt;
}

bool PGNode::Check() const
{
    if ( m_DeleteMeFlag )
    {
        return false;
    }

    if ( !m_Pt )
    {
        return false;
    }

    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        if ( !m_EdgeVec[i] )
        {
            return false;
        }
    }
    return true;
}

bool PGNode::BodyWakeNode( const PGMesh *m, int & part ) const
{
    const double tol = 1e-12;

    std::unordered_map< int, vec2d >::const_iterator it;
    for( it = m_TagUWMap.begin(); it != m_TagUWMap.end(); ++it )
    {
        int tag = it->first;
        vec2d uw = it->second;

        part = m->m_PGMulti->m_TagTable.GetPart( tag );
        int type = m->m_PGMulti->m_TagTable.GetType( part );
        double uscale = m->m_PGMulti->m_TagTable.GetUscale( part );
        int thick = m->m_PGMulti->m_TagTable.GetThickThin( part );

        if ( type == vsp::NORMAL_SURF )
        {
            if ( uw.x() >= ( uscale - tol ) )  // this is a wake node.
            {

                for ( int ie = 0; ie < m_EdgeVec.size(); ie++ )
                {
                    PGEdge *e = m_EdgeVec[ ie ];

                    PGNode *n = e->OtherNode( this );

                    vec2d uw1;
                    if ( n->GetUW( tag, uw1 ) )
                    {
                        if ( uw1.x() >= ( uscale - tol ) )  // this is also a wake node.
                        {
                            return false;
                        }
                    }
                }
                return true;
            }
        }
    }
    return false;
}

bool PGNode::DoubleBackNode( int &i, int &j, double tol ) const
{
    for ( i = 0; i < m_EdgeVec.size() - 1; i++ )
    {
        PGEdge *ei = m_EdgeVec[i];
        PGNode *ni = ei->OtherNode( this );

        for ( j = i + 1; j < m_EdgeVec.size(); j++ )
        {
            PGEdge *ej = m_EdgeVec[j];
            PGNode *nj = ej->OtherNode( this );

            double ti, tj;
            double di, dj;
            vec3d pi, pj;
            di = sqrt( pointLineDistSquared( ni->m_Pt->m_Pnt, m_Pt->m_Pnt, nj->m_Pt->m_Pnt, ti, pi ) );
            dj = sqrt( pointLineDistSquared( nj->m_Pt->m_Pnt, m_Pt->m_Pnt, ni->m_Pt->m_Pnt, tj, pj ) );

            // if ei and ej are co-linear and in the same direction,
            // return true;
            if ( ti > 0.0 && ti < 1.0 && di < tol )
            {
                return true;
            }

            if ( tj > 0.0 && tj < 1.0 && dj < tol )
            {
                return true;
            }
        }
    }

    return false;
}

void PGNode::SealDoubleBackNode( PGMesh *pgm, double tol )
{
    int i, j;
    while ( DoubleBackNode( i, j, tol ) )
    {
        PGEdge *ei = m_EdgeVec[i];
        PGNode *ni = ei->OtherNode( this );

        PGEdge *ej = m_EdgeVec[j];
        PGNode *nj = ej->OtherNode( this );

        double ti, tj;
        vec3d pi, pj;
        pointLineDistSquared( ni->m_Pt->m_Pnt, m_Pt->m_Pnt, nj->m_Pt->m_Pnt, tj, pi );
        pointLineDistSquared( nj->m_Pt->m_Pnt, m_Pt->m_Pnt, ni->m_Pt->m_Pnt, ti, pj );

        // A split at either end of the edge would put the new node on an existing one, and the
        // two nodes would hand the double back to each other without end.
        double t = std::min( ti, tj );
        if ( t <= 1.0e-9 || t >= 1.0 - 1.0e-9 )
        {
            return;
        }

        if ( ti < tj )
        {
            PGEdge *newedge = pgm->SplitEdge( ei, ti, this );
            PGNode *newnode = newedge->SharedNode( ei );
            pgm->MergeNodes( nj, newnode );

            nj->SealDoubleBackNode( pgm, tol );
        }
        else
        {
            PGEdge *newedge = pgm->SplitEdge( ej, tj, this );
            PGNode *newnode = newedge->SharedNode( ej );
            pgm->MergeNodes( ni, newnode );

            ni->SealDoubleBackNode( pgm, tol );
        }
    }
}

void PGNode::DumpMatlab() const
{
    printf( "\nx = %.*e;\n", DBL_DIG + 3, m_Pt->m_Pnt.x() );
    printf( "\ny = %.*e;\n", DBL_DIG + 3, m_Pt->m_Pnt.y() );
    printf( "\nz = %.*e;\n", DBL_DIG + 3, m_Pt->m_Pnt.z() );

    printf( "plot3( x, y, z, 'bo' );\n" );
    printf( "hold on\n" );
}


void PGNode::Diagnostics() const
{
    printf( "Node %d\n", m_Pt->m_ID +1 );
    printf( " Edges: " );

    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        if ( m_EdgeVec[i] )
        {
            printf( "%3d ", m_EdgeVec[i]->m_ID );
        }
        else
        {
            printf( "X " );
        }
    }
    printf( "\n" );
}

bool PGNode::Validate() const
{
    bool valid = true;

    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        if ( !m_EdgeVec[i] )
        {
            printf( "Node %d has invalid edge pointer %d\n", m_Pt->m_ID, i );
            valid = false;
            continue;
        }

        if ( !m_EdgeVec[i]->ContainsNode( this ) )
        {
            printf( "Edge %d does not contain node %d\n", m_EdgeVec[i]->m_ID, m_Pt->m_ID );
            valid = false;
        }
    }

    return valid;
}

//////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////

PGEdge::PGEdge( PGNode* PGNode0, PGNode* PGNode1 )
{
    m_N0 = PGNode0;
    m_N1 = PGNode1;
    m_DeleteMeFlag = false;
    m_InLoopFlag = false;
    m_InCurrentLoopFlag = false;
    m_ID = -1;
}

PGEdge::~PGEdge()
{
}

bool PGEdge::ContainsNodes( const PGNode* in0, const PGNode* in1 ) const
{
    if ( in0 == m_N0 && in1 == m_N1 )
    {
        return true;
    }
    else if ( in0 == m_N1 && in1 == m_N0 )
    {
        return true;
    }

    return false;
}

bool PGEdge::ContainsNode( const PGNode* in ) const
{
    if ( in == m_N0 || in == m_N1 )
    {
        return true;
    }

    return false;
}

bool PGEdge::UsedBy( const PGFace* f ) const
{
    return vector_contains_val( m_FaceVec, const_cast < PGFace* > ( f ) );
}

bool PGEdge::SetNode( PGNode* n )
{
    // If node already set, return.
    if ( n == m_N0 || n == m_N1 )
    {
        return true;
    }
    // If N0 is nullptr, set that one and return.
    if ( m_N0 == nullptr )
    {
        m_N0 = n;
        return true;
    }
    // Set N1.  Will clobber non-nullptr N1.
    if ( m_N1 == nullptr )
    {
        m_N1 = n;
        return true;
    }
    return false;
}

void PGEdge::AddConnectFace( PGFace* f )
{
    if ( vector_contains_val( m_FaceVec, f ) )
    {
        return;
    }
    m_FaceVec.push_back( f );
}

void PGEdge::RemoveFace( const PGFace* f )
{
    vector_remove_val( m_FaceVec, const_cast < PGFace* > ( f ) );
}

PGNode* PGEdge::OtherNode( const PGNode* n ) const
{
    if ( n == m_N0 )
    {
        return m_N1;
    }
    else if ( n == m_N1 )
    {
        return m_N0;
    }
    else
    {
        assert( 0 );
    }

    return nullptr;
}

PGNode* PGEdge::SharedNode( const PGEdge* e ) const
{
    if ( e && e->ContainsNode( m_N0 ) )
    {
        return m_N0;
    }
    if ( e && e->ContainsNode( m_N1 ) )
    {
        return m_N1;
    }
    return nullptr;
}

PGFace* PGEdge::WindwardFace( const vec3d & v ) const
{
    for ( int i = 0; i < m_FaceVec.size(); i++ )
    {
        if ( dot( m_FaceVec[ i ]->m_Nvec, v ) <= 0 )
        {
            return m_FaceVec[ i ];
        }
    }
    return nullptr;
}

PGFace* PGEdge::OtherManifoldFace( const PGFace* f ) const
{
    if ( m_FaceVec.size() != 2 )
    {
        return nullptr;
    }

    if ( m_FaceVec[0] == f )
    {
        return m_FaceVec[1];
    }

    if ( m_FaceVec[1] == f )
    {
        return m_FaceVec[0];
    }
    return nullptr;
}

void PGEdge::ReplaceNode( const PGNode* curr_PGNode, PGNode* replace_PGNode )
{
    if ( m_N0 == curr_PGNode )
    {
        m_N0 = replace_PGNode;
    }
    else if ( m_N1 == curr_PGNode )
    {
        m_N1 = replace_PGNode;
    }
}

void PGEdge::NodesForgetEdge() const
{
    m_N0->RemoveConnectEdge( this );
    m_N1->RemoveConnectEdge( this );
}

bool PGEdge::SameFaces( const PGEdge *e2 ) const
{
    // Sorted copies, so m_FaceVec keeps the order faces were added in.
    vector < PGFace* > fv0( m_FaceVec.begin(), m_FaceVec.end() );
    vector < PGFace* > fv1( e2->m_FaceVec.begin(), e2->m_FaceVec.end() );
    sort( fv0.begin(), fv0.end() );
    sort( fv1.begin(), fv1.end() );
    return ( fv0 == fv1 );
}

bool PGEdge::Check() const
{
    if ( m_DeleteMeFlag )
    {
        return false;
    }

    if ( !m_N0 )
    {
        return false;
    }

    if ( !m_N1 )
    {
        return false;
    }

    for ( int i = 0; i < m_FaceVec.size(); i++ )
    {
        if ( !m_FaceVec[i] )
        {
            return false;
        }
    }
    return true;
}

void PGEdge::DumpMatlab() const
{
    printf( "x = [%.*e %.*e];\n", DBL_DIG + 3, m_N0->m_Pt->m_Pnt.x(), DBL_DIG + 3, m_N1->m_Pt->m_Pnt.x() );
    printf( "y = [%.*e %.*e];\n", DBL_DIG + 3, m_N0->m_Pt->m_Pnt.y(), DBL_DIG + 3, m_N1->m_Pt->m_Pnt.y() );
    printf( "z = [%.*e %.*e];\n", DBL_DIG + 3, m_N0->m_Pt->m_Pnt.z(), DBL_DIG + 3, m_N1->m_Pt->m_Pnt.z() );

    printf( "plot3( x, y, z, 'b+:' );\n" );
    printf( "hold on\n" );
}

void PGEdge::Diagnostics() const
{
    printf( "Edge %d\n", m_ID );
    printf( " Nodes: " );
    if ( m_N0 )
    {
        printf( "%3d ", m_N0->m_Pt->m_ID + 1 );
    }
    else
    {
        printf( "X " );
    }
    if ( m_N1 )
    {
        printf( "%3d\n", m_N1->m_Pt->m_ID + 1 );
    }
    else
    {
        printf( "X\n" );
    }
    printf( " Faces: " );

    for ( int i = 0; i < m_FaceVec.size(); i++ )
    {
        if ( m_FaceVec[i] )
        {
            printf( "%3d ", m_FaceVec[i]->m_ID );
        }
        else
        {
            printf( "X " );
        }
    }
    printf( "\n" );

    if ( m_N0 )
    {
        m_N0->Diagnostics();
    }
    else
    {
        printf( "Invalid Node\n" );
    }

    if ( m_N1 )
    {
        m_N1->Diagnostics();
    }
    else
    {
        printf( "Invalid Node\n" );
    }
}

bool PGEdge::Validate() const
{
    bool valid = true;

    for ( int i = 0; i < m_FaceVec.size(); i++ )
    {
        if ( !m_FaceVec[i] )
        {
            printf( "Edge %d has invalid face pointer %d\n", m_ID, i );
            valid = false;
            continue;
        }

        if ( !m_FaceVec[i]->Contains( this ) )
        {
            printf( "Face %d does not contain edge %d\n", m_FaceVec[i]->m_ID, m_ID );
            valid = false;
        }
    }

    if ( !m_N0 )
    {
        printf( "Node 0 is invalid in edge %d\n", m_ID );
        valid = false;
    }
    else if ( !m_N0->UsedBy( this ) )
    {
        printf( "Node %d is unaware it is used by edge %d\n", m_N0->m_Pt->m_ID, m_ID );
        valid = false;
    }

    if ( !m_N1 )
    {
        printf( "Node 1 is invalid in edge %d\n", m_ID );
        valid = false;
    }
    else if ( !m_N1->UsedBy( this ) )
    {
        printf( "Node %d is unaware it is used by edge %d\n", m_N1->m_Pt->m_ID, m_ID );
        valid = false;
    }

    return valid;
}

void PGEdge::PrintWingWakeEdgeData( const PGMesh *m ) const
{
    const double tol = 1e-5; // Typical wmin value TMAGIC == 0.004
    int nface = m_FaceVec.size();

    for ( int i = 0; i < nface; i++ )
    {
        PGFace *f = m_FaceVec[i];

        int tag = f->m_Tag;
        int part = m->m_PGMulti->m_TagTable.GetPart( tag );
        int type = m->m_PGMulti->m_TagTable.GetType( part );
        double wmin = m->m_PGMulti->m_TagTable.GetWmin( part );

        int thick = m->m_PGMulti->m_TagTable.GetThickThin( part );

        if ( type == vsp::WING_SURF )
        {
            if ( !thick && nface != 1 )
            {
                return;
            }

            vec2d uw0, uw1;
            if ( m_N0->GetUW( tag, uw0 ) && m_N1->GetUW( tag, uw1 ) )  // Both nodes have needed tags.
            {
                if ( uw0.y() <= wmin + tol &&
                     uw1.y() <= wmin + tol )
                {
                    printf( "tag %d part %d type %d wmin %f uw0.y() %f uw1.y() %f\n", tag, part, type, wmin, uw0.y(), uw1.y() );
                    return;
                }
            }
        }
    }
}

bool PGEdge::SilouetteEdge( const PGMesh *m, const vec3d &v ) const
{
    int nface = m_FaceVec.size();

    if ( nface == 2 )
    {
        PGFace *f0 = m_FaceVec[ 0 ];
        PGFace *f1 = m_FaceVec[ 1 ];

        if ( sgn( dot( f0->m_Nvec, v ) ) != sgn( dot( f1->m_Nvec, v ) ) )
        {
            return true;
        }
    }

    return false;
}

bool PGEdge::IntersectionEdge() const
{
    int nface = m_FaceVec.size();

    if ( nface == 2 )
    {
        PGFace *f0 = m_FaceVec[ 0 ];
        PGFace *f1 = m_FaceVec[ 1 ];

        if ( f0->m_Tag != f1->m_Tag )
        {
            return true;
        }
    }

    return false;
}

// A node of a mesh made from bare triangles, such as an STL file's, keeps the TNode default uw.
static bool UnsetUW( const vec2d &uw )
{
    return uw.x() == -1.0 && uw.y() == -1.0;
}

// A thick wing's trailing edge is where W starts and, the surface closing there, where it ends, so a
// node on it may carry either end's W.
static bool OnWingTE( const vec2d &uw, double wmin, double wscale, bool thick, double tol )
{
    if ( uw.y() <= ( wmin + tol ) )
    {
        return true;
    }
    return thick && uw.y() >= ( wscale - wmin - tol );
}

bool PGEdge::WingWakeEdge( const PGMesh *m, int &part ) const
{
    const double tol = 1e-5; // Typical wmin value TMAGIC == 0.004

    int nface = m_FaceVec.size();

    for ( int i = 0; i < nface; i++ )
    {
        PGFace *f = m_FaceVec[i];

        int tag = f->m_Tag;
        part = m->m_PGMulti->m_TagTable.GetPart( tag );
        int type = m->m_PGMulti->m_TagTable.GetType( part );
        double wmin = m->m_PGMulti->m_TagTable.GetWmin( part );
        double wscale = m->m_PGMulti->m_TagTable.GetWscale( part );

        int thick = m->m_PGMulti->m_TagTable.GetThickThin( part );

        if ( type == vsp::WING_SURF )
        {
            if ( !thick && nface != 1 )
            {
                return false;
            }

            vec2d uw0, uw1;
            if ( m_N0->GetUW( tag, uw0 ) && m_N1->GetUW( tag, uw1 ) &&  // Both nodes have needed tags.
                 !UnsetUW( uw0 ) && !UnsetUW( uw1 ) )
            {
                if ( OnWingTE( uw0, wmin, wscale, thick, tol ) &&
                     OnWingTE( uw1, wmin, wscale, thick, tol ) )
                {
                    return true;
                }
            }
        }
    }

    return false;
}

bool PGEdge::BodyWakeEdge( const PGMesh *m, int &part ) const
{
    const double tol = 1e-5;

    int nface = m_FaceVec.size();

    for ( int i = 0; i < nface; i++ )
    {
        PGFace *f = m_FaceVec[i];

        int tag = f->m_Tag;
        part = m->m_PGMulti->m_TagTable.GetPart( tag );
        int type = m->m_PGMulti->m_TagTable.GetType( part );
        double uscale = m->m_PGMulti->m_TagTable.GetUscale( part );

        int thick = m->m_PGMulti->m_TagTable.GetThickThin( part );

        if ( type == vsp::NORMAL_SURF )
        {
            vec2d uw0, uw1;
            if ( m_N0->GetUW( tag, uw0 ) && m_N1->GetUW( tag, uw1 ) &&  // Both nodes have needed tags.
                 !UnsetUW( uw0 ) && !UnsetUW( uw1 ) )
            {
                if ( uw0.x() >= ( uscale - tol ) &&
                     uw1.x() >= ( uscale - tol ) )
                {
                    return true;
                }
            }
        }
    }

    return false;
}

//////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////

PGFace::PGFace()
{
    m_DeleteMeFlag = false;
    m_ID = -1;
    m_iQuad = -1;
    m_Tag = -1;
    m_Region = -1;
    m_RegionDir = -1;
    m_kref_max = -1;
    m_jref_max = -1;
    m_jref = 0;
    m_kref = 0;
    m_FanID = -1;

    m_Parent = this;
}

PGFace::~PGFace()
{
}

PGEdge* PGFace::FindEdge( const PGNode* nn0, const PGNode* nn1 ) const
{
    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        if ( m_EdgeVec[i]->ContainsNodes( nn0, nn1 ) )
        {
            return m_EdgeVec[i];
        }
    }
    return nullptr;
}

// Find 'next' node of Edge i.  Walking the face's edge loop in the 'next' direction will
// result in a properly ordered set of points.
PGNode * PGFace::FindPrevNode( int istart ) const
{
    int nedge = m_EdgeVec.size();

    if ( nedge == 0 )
    {
        return nullptr;
    }

    // Preserve input index.
    istart = clampCyclic( istart, nedge );

    // Start ithis at input index
    int ithis = istart;
    PGEdge *ethis = m_EdgeVec[ithis];

    int inext = ithis + 1;
    if ( inext >= nedge )
    {
        inext -= nedge;
    }
    PGEdge *enext = m_EdgeVec[inext];

    // Loop until ethis != enext.  I.e. we are not on a double-back edge.  This will seldom occur, but we can
    // not consistently determine the direction of the loop on a double-back edge.
    int iloop = 0;
    while ( ethis == enext && iloop < nedge )
    {
        ithis = inext;
        ethis = enext;

        inext++;
        if ( inext >= nedge )
        {
            inext -= nedge;
        }
        enext = m_EdgeVec[ inext ];

        iloop++;
    }

    // Should be imposible. Looped through all edges and they were all identical.
    if ( ethis == enext )
    {
        return nullptr;
    }

    PGNode *nprev = nullptr;
    if ( enext->ContainsNode( ethis->m_N0 ) )
    {
        nprev = ethis->m_N1;
    }
    else
    {
        nprev = ethis->m_N0;
    }

    // Un-wind earlier advancement.
    while ( ithis != istart )
    {
        ithis--;
        if ( ithis < 0 )
        {
            ithis += nedge;
        }

        ethis = m_EdgeVec[ ithis ];
        nprev = ethis->OtherNode( nprev );
    }

    return nprev;
}

void PGFace::GetNodes( vector< PGNode* > & nodVec ) const
{
    nodVec.clear();
    PGNode *nprev = FindPrevNode( 0 );

    if ( !nprev )
    {
        return;
    }

    nodVec.push_back( nprev );

    for ( int i = 0 ; i < ( int )m_EdgeVec.size() ; i++ )
    {
        PGEdge *e = m_EdgeVec[i];

        PGNode *nnext = e->OtherNode( nprev );

        nodVec.push_back( nnext );

        nprev = nnext;
    }
}

void PGFace::GetOtherNodes( vector< PGNode* > & nodVec, const vector< PGNode* > & skipNodVec ) const
{
    GetNodes( nodVec );
    vector_remove_vector( nodVec, skipNodVec );
}

void PGFace::GetNodesAsTris( vector < PGNode* > & trinodVec )
{
    if ( m_TriNodeVec.empty() )
    {
        Triangulate();
    }

    trinodVec = m_TriNodeVec;
}

void PGFace::Triangulate()
{
    // Kept from call to call, so it is not allocated for each face.
    static vector < PGNode* > nodVec;
    GetNodes(nodVec);
    Triangulate( nodVec, m_Nvec, m_TriNodeVec );
}

void PGFace::Triangulate( const vector < PGNode* > &nodVec, const vec3d & nvec, vector < PGNode* > &triNodeVec )
{
    Triangulate_DBA( nodVec, nvec, triNodeVec );
}

void PGFace::Triangulate_triangle( const vector < PGNode* > &nodVec, const vec3d & nvec, vector < PGNode* > &triNodeVec )
{
    triNodeVec.clear();

    // index to size-1 because first/last point is repeated.
    int npt = nodVec.size() - 1;

    for ( int i = 0; i < npt; i++ )
    {
        if ( !nodVec[i] )
        {
            printf( "PGFace Invalid in Triangulate_triangle\n" );
            return;
        }
    }

    if ( npt < 3 )
    {
        return;
    }

    if ( npt == 3 )
    {
        if ( nodVec[ 0 ] && nodVec[ 1 ] && nodVec[ 2 ] )
        {
            triNodeVec.push_back( nodVec[ 0 ] );
            triNodeVec.push_back( nodVec[ 1 ] );
            triNodeVec.push_back( nodVec[ 2 ] );
        }
        else
        {
            printf( "At least one of three nodes invalid in PGFace::Triangulate_triangle\n" );
        }
        return;
    }

    // Get node data into simple point vector.
    vector < vec3d > ptVec( npt );
    for ( int i = 0; i < npt; i++ )
    {
        ptVec[i] = nodVec[i]->m_Pt->m_Pnt;
    }

    // Rotate along normal.
    Matrix4d mat;
    mat.rotatealongX( nvec );
    mat.xformvec( ptVec );

    //==== Dump Into Triangle ====//
    context* ctx;
    triangleio in, out;
    int tristatus = TRI_NULL;

    // init
    ctx = triangle_context_create();

    memset( &in, 0, sizeof( in ) ); // Load Zeros
    memset( &out, 0, sizeof( out ) );

    //==== PreAllocate Data For In/Out ====//
    in.pointlist    = ( REAL * ) malloc( npt * 2 * sizeof( REAL ) );
    out.pointlist   = nullptr;

    in.segmentlist  = ( int * ) malloc( npt * 2 * sizeof( int ) );
    out.segmentlist  = nullptr;
    out.trianglelist  = nullptr;

    in.numberofpointattributes = 0;
    in.pointattributelist = nullptr;
    in.pointmarkerlist = nullptr;
    in.numberofholes = 0;
    in.numberoftriangles = 0;
    in.numberofpointattributes = 0;
    in.numberofedges = 0;
    in.trianglelist = nullptr;
    in.trianglearealist = nullptr;
    in.edgelist = nullptr;
    in.edgemarkerlist = nullptr;
    in.segmentmarkerlist = nullptr;

    //==== Load Points into Triangle Struct ====//
    in.numberofpoints = npt;
    in.numberofsegments = npt;

    int ptcnt = 0;
    int segcnt = 0;

    int firstseg = segcnt;
    for ( int j = 0 ; j < ( int )ptVec.size(); j++ )
    {
        vec3d pnt = ptVec[j];

        in.pointlist[ptcnt] = pnt.y();
        ptcnt++;
        in.pointlist[ptcnt] = pnt.z();
        ptcnt++;

        in.segmentlist[2 * segcnt] = segcnt;
        if ( j == ptVec.size() - 1 )
        {
            in.segmentlist[2 * segcnt + 1] = firstseg;
        }
        else
        {
            in.segmentlist[2 * segcnt + 1] = segcnt + 1;
        }
        segcnt++;
    }

    char cmdline[] = "zpQ";

    //==== Constrained Delaunay Trianglulation ====//
    tristatus = triangle_context_options( ctx, cmdline );
    if ( tristatus != TRI_OK ) printf( "triangle_context_options Error\n" );

    // Triangulate the polygon
    tristatus = triangle_mesh_create( ctx, &in );
    if ( tristatus != TRI_OK ) printf( "triangle_mesh_create Error\n" );

    if ( tristatus == TRI_OK )
    {
        // The points and triangles only: no edge or neighbor lists.
        triangle_mesh_copy( ctx, &out, 0, 0 );

        // Place result into node pointer vector.
        triNodeVec.resize( out.numberoftriangles * 3 );
        for ( int i = 0; i < out.numberoftriangles * 3; i++ )
        {
            triNodeVec[i] = nodVec[ out.trianglelist[i] ];
        }
    }

    for ( int i = 0; i < triNodeVec.size(); i++ )
    {
        if ( !triNodeVec[i] )
        {
            printf( "m_TriNodeVec Invalid in Triangulate_triangle\n" );
        }
    }

    //==== Free Local Memory ====//
    if ( in.pointlist )
    {
        free( in.pointlist );
    }
    if ( in.segmentlist )
    {
        free( in.segmentlist );
    }

    if ( out.pointlist )
    {
        free( out.pointlist );
    }
    if ( out.pointmarkerlist )
    {
        free( out.pointmarkerlist );
    }
    if ( out.trianglelist )
    {
        free( out.trianglelist );
    }
    if ( out.segmentlist )
    {
        free( out.segmentlist );
    }
    if ( out.segmentmarkerlist )
    {
        free( out.segmentmarkerlist );
    }

    // cleanup
    triangle_context_destroy( ctx );
}

// A triangulator kept for the life of the program, so one is not made and destroyed for every face.
struct KeptDelaBellaHolder
{
    IDelaBella2 < double > * m_Idb = nullptr;
    ~KeptDelaBellaHolder()
    {
        if ( m_Idb )
        {
            m_Idb->Destroy();
        }
    }
};

static IDelaBella2 < double > * KeptDelaBella()
{
    static KeptDelaBellaHolder holder;
    if ( !holder.m_Idb )
    {
        holder.m_Idb = IDelaBella2 < double > ::Create();
    }
    return holder.m_Idb;
}

// Split a strictly convex quad on its Delaunay diagonal, as the triangulator would.  Returns
// false, leaving the split to the triangulator, when the quad is not strictly convex or is cocircular.
static bool SplitConvexQuad( const vector < PGNode* > &nodVec, const dba_point* cloud, vector < PGNode* > &triNodeVec )
{
    double p[4][2];
    for ( int i = 0; i < 4; i++ )
    {
        p[i][0] = cloud[i].x;
        p[i][1] = cloud[i].y;
    }

    double turn[4];
    for ( int i = 0; i < 4; i++ )
    {
        turn[i] = orient2d( p[i], p[( i + 1 ) % 4], p[( i + 2 ) % 4] );
        if ( turn[i] == 0.0 )
        {
            return false;
        }
    }
    for ( int i = 1; i < 4; i++ )
    {
        if ( ( turn[i] > 0.0 ) != ( turn[0] > 0.0 ) )
        {
            return false;
        }
    }

    // Positive when node 3 is inside the circle through nodes 0, 1 and 2.
    double inside = incircle( p[0], p[1], p[2], p[3] );
    if ( turn[0] < 0.0 )
    {
        inside = -inside;
    }

    if ( inside == 0.0 )
    {
        return false;
    }

    int d = 0;
    if ( inside > 0.0 )
    {
        d = 1;
    }

    // Wound counterclockwise in the plane, as the triangulator winds them.
    int b = d + 1;
    int c = ( d + 3 ) % 4;
    if ( turn[0] < 0.0 )
    {
        b = ( d + 3 ) % 4;
        c = d + 1;
    }

    triNodeVec.push_back( nodVec[ d ] );
    triNodeVec.push_back( nodVec[ b ] );
    triNodeVec.push_back( nodVec[ d + 2 ] );
    triNodeVec.push_back( nodVec[ d ] );
    triNodeVec.push_back( nodVec[ d + 2 ] );
    triNodeVec.push_back( nodVec[ c ] );
    return true;
}

void PGFace::Triangulate_DBA( const vector < PGNode* > &nodVec, const vec3d & nvec, vector < PGNode* > &triNodeVec )
{
    triNodeVec.clear();

    // index to size-1 because first/last point is repeated.
    int npt = nodVec.size() - 1;

    for ( int i = 0; i < npt; i++ )
    {
        if ( !nodVec[i] )
        {
            printf( "PGFace Invalid in Triangulate_DBA\n" );
            return;
        }
    }

    if ( npt < 3 )
    {
        return;
    }

    if ( npt == 3 )
    {
        if ( nodVec[ 0 ] && nodVec[ 1 ] && nodVec[ 2 ] )
        {
            triNodeVec.push_back( nodVec[ 0 ] );
            triNodeVec.push_back( nodVec[ 1 ] );
            triNodeVec.push_back( nodVec[ 2 ] );
        }
        else
        {
            printf( "At least one of three nodes invalid in PGFace::Triangulate_DBA\n" );
        }
        return;
    }

    // Rotate along normal.
    Matrix4d mat;
    mat.rotatealongX( nvec );

    // Kept from call to call, so they are not allocated for each face.
    static vector < dba_point > cloudvec;
    static vector < dba_edge > boundsvec;
    cloudvec.resize( npt );
    dba_point* cloud = cloudvec.data();
    for ( int i = 0 ; i < npt; i++ )
    {
        vec3d pnt = mat.xform( nodVec[i]->m_Pt->m_Pnt );

        cloud[ i ].x = pnt.y();
        cloud[ i ].y = pnt.z();
    }

    if ( npt == 4 && SplitConvexQuad( nodVec, cloud, triNodeVec ) )
    {
        return;
    }

    int nedg = npt;
    boundsvec.resize( nedg );
    dba_edge* bounds = boundsvec.data();
    int firstseg = 0;
    for ( int i = 0 ; i < nedg; i++ )
    {
        bounds[ i ].a = i;
        if ( i == nedg - 1 )
        {
            bounds[i].b = firstseg;
        }
        else
        {
            bounds[i].b = i + 1;
        }
    }

    if ( false )
    {
        static int idump = 0;
        FILE *fpdump = nullptr;

        string fname = string( "dlbtest_" ) + std::to_string( idump ) + string( ".txt" );
        fpdump = fopen( fname.c_str(), "w" );
        idump++;

        fprintf( fpdump, "%d\n", npt );
        for ( int i = 0; i < npt; i++ )
        {
            fprintf( fpdump, "%d %.18e %.18e\n", i, cloud[ i ].x, cloud[ i ].y );
        }

        fprintf( fpdump, "%d\n", nedg );
        for ( int i = 0; i < ( int ) nedg; i++ )
        {
            fprintf( fpdump, "%d %d %d\n", i, bounds[ i ].a, bounds[ i ].b );
        }
        fclose( fpdump );
    }

    IDelaBella2 < double > * idb = KeptDelaBella();

    int verts = idb->Triangulate( npt, &cloud->x, &cloud->y, sizeof( dba_point ) );

    if ( verts > 0 )
    {
        idb->ConstrainEdges( nedg, &bounds->a, &bounds->b, sizeof( dba_edge ) );

        int tris = idb->FloodFill( false, nullptr, 1 );

        const IDelaBella2<double>::Simplex* dela = idb->GetFirstDelaunaySimplex();

        triNodeVec.reserve( tris * 3 );
        for ( int i = 0; i < tris; i++ )
        {
            // Note winding order!
            triNodeVec.push_back( nodVec[ dela->v[ 0 ]->i ] );
            triNodeVec.push_back( nodVec[ dela->v[ 2 ]->i ] );
            triNodeVec.push_back( nodVec[ dela->v[ 1 ]->i ] );

            dela = dela->next;
        }
    }
    else
    {
        printf( "DLB Error! %d\n", verts );
    }

    for ( int i = 0; i < triNodeVec.size(); i++ )
    {
        if ( !triNodeVec[i] )
        {
            printf( "m_TriNodeVec Invalid in Triangulate_DBA\n" );
        }
    }
}

void PGFace::ClearTris()
{
    m_TriNodeVec.clear();
}

void PGFace::AddEdge( PGEdge* e )
{
    m_EdgeVec.push_back( e );
}

void PGFace::RemoveEdge( PGEdge* e )
{
    vector_remove_val( m_EdgeVec, e );
}

void PGFace::ReplaceEdge( const PGEdge *eold, PGEdge *enew )
{
    for ( int i = 0 ; i < ( int )m_EdgeVec.size() ; i++ )
    {
        if ( eold == m_EdgeVec[i] )
        {
            m_EdgeVec[i] = enew;
        }
    }
}

void PGFace::ExtendChain( vector < PGEdge * > & chain, PGEdge *e, const PGNode *n, const vector < PGEdge * > &evec ) const
{
    e->m_InCurrentLoopFlag = true;

    for ( int i = 0; i < evec.size(); i++ )
    {
        PGEdge *ei = evec[ i ];
        if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag && ei->ContainsNode( n ) )
        {
            PGNode * ni = ei->OtherNode( n );

            chain.push_back( ei );
            ei->m_InLoopFlag = true;

            ExtendChain( chain, ei, ni, evec );
            return;
        }
    }

    e->m_InCurrentLoopFlag = false;
}

// The runs of edges this face shares with other, in chainvec.  The vectors are kept from call to
// call, so they are not allocated for each.
void PGFace::SharedEdges( const PGFace *other, vector < vector < PGEdge * > > &chainvec ) const
{
    static vector < PGEdge * > shared;
    shared.clear();
    for ( int i = 0 ; i < ( int )m_EdgeVec.size() ; i++ )
    {
        if ( vector_contains_val( other->m_EdgeVec, m_EdgeVec[i] ) )
        {
            shared.push_back( m_EdgeVec[i] );
        }
    }

    int nchain = 0;
    for ( int i = 0; i < ( int )shared.size() ; i++ )
    {
        PGEdge *e = shared[ i ];
        if ( !e->m_InLoopFlag )
        {
            e->m_InLoopFlag = true;

            if ( nchain == ( int )chainvec.size() )
            {
                chainvec.push_back( vector < PGEdge * > () );
            }
            vector < PGEdge * > &chain = chainvec[ nchain ];
            nchain++;
            chain.clear();
            chain.push_back( e );

            ExtendChain( chain, e, e->m_N0, shared );

            std::reverse( chain.begin(), chain.end() );

            ExtendChain( chain, e, e->m_N1, shared );
        }
    }
    chainvec.resize( nchain );

    for ( int i = 0; i < ( int )shared.size() ; i++ )
    {
        PGEdge *e = shared[ i ];
        e->m_InLoopFlag = false;
        e->m_InCurrentLoopFlag = false;
    }
}

void PGFace::Reverse()
{
    std::reverse( m_EdgeVec.begin(), m_EdgeVec.end() );
}

int PGFace::GetEdgeIndex( const PGEdge* e ) const
{
    return vector_find_val( m_EdgeVec, const_cast < PGEdge* > ( e ) );
}

bool PGFace::Contains( const PGEdge* e ) const
{
    return vector_contains_val( m_EdgeVec, const_cast < PGEdge* > ( e ) );
}

bool PGFace::Contains( const PGNode* n ) const
{
    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        if ( m_EdgeVec[i]->ContainsNode( n ) )
        {
            return true;
        }
    }
    return false;
}

/*
// Alternate form
bool PGFace::Contains( PGNode* n ) const
{
    for ( int i = 0; i < n->m_EdgeVec.size(); i++ )
    {
        if ( n->m_EdgeVec[i]->UsedBy( this ) )
        {
            return true;
        }
    }
    return false;
}
*/

void PGFace::EdgeForgetFace() const
{
    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        m_EdgeVec[i]->RemoveFace( this );
    }
}

bool PGFace::Check() const
{
    if ( m_DeleteMeFlag )
    {
        return false;
    }

    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        if ( !m_EdgeVec[i] )
        {
            return false;
        }
    }
    return true;
}

void PGFace::DumpMatlab() const
{
    vector < PGNode* > nodVec;
    GetNodes( nodVec );

    int num = nodVec.size();

    int i;
    printf( "\nx = [" );
    for ( i = 0; i < num - 1; i++ )
    {
        printf( "%.*e;\n", DBL_DIG + 3, nodVec[i]->m_Pt->m_Pnt.x() );
    }
    printf( "%.*e];\n", DBL_DIG + 3, nodVec[i]->m_Pt->m_Pnt.x() );

    printf( "\ny = [" );
    for ( i = 0; i < num - 1; i++ )
    {
        printf( "%.*e;\n", DBL_DIG + 3, nodVec[i]->m_Pt->m_Pnt.y() );
    }
    printf( "%.*e];\n", DBL_DIG + 3, nodVec[i]->m_Pt->m_Pnt.y() );

    printf( "\nz = [" );
    for ( i = 0; i < num - 1; i++ )
    {
        printf( "%.*e;\n", DBL_DIG + 3, nodVec[i]->m_Pt->m_Pnt.z() );
    }
    printf( "%.*e];\n", DBL_DIG + 3, nodVec[i]->m_Pt->m_Pnt.z() );

    printf( "plot3( x, y, z, 'kx-' );\n" );
    printf( "hold on\n" );

}

void PGFace::PrintUWNodes() const
{
    vector< PGNode* > nodVec;
    GetNodes( nodVec );

    for ( int i = 0; i + 1 < nodVec.size(); i++ )
    {
        if ( nodVec[i] )
        {
            vec2d uw;
            nodVec[i]->GetUW( m_Tag, uw );
            printf( "%d %g %g\n", i, uw.x(), uw.y() );
        }
        else
        {
            printf( "X\n" );
        }
    }
    printf( "\n" );

}

void PGFace::Diagnostics() const
{
    printf( "Face %d\n", m_ID );
    printf( " Edges: " );

    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        if ( m_EdgeVec[i] )
        {
            printf( "%3d ", m_EdgeVec[i]->m_ID );
        }
        else
        {
            printf( "X " );
        }
    }
    printf( "\n" );

    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        if ( m_EdgeVec[i] )
        {
            m_EdgeVec[i]->Diagnostics();
        }
        else
        {
            printf( "Invalid Edge\n" );
        }
    }

    vector< PGNode* > nodVec;
    GetNodes( nodVec );

    printf( "GetNodes: " );
    for ( int i = 0; i < nodVec.size(); i++ )
    {
        if ( nodVec[i] )
        {
            printf( "%d ", nodVec[i]->m_Pt->m_ID + 1 );
        }
        else
        {
            printf( "X " );
        }
    }
    printf( "\n" );

}

bool PGFace::Validate() const
{
    bool valid = true;

    if ( !m_EdgeVec.empty() )
    {
        for ( int i = 0; i < m_EdgeVec.size(); i++ )
        {
            if ( !m_EdgeVec[i] )
            {
                printf( "Face %d has invalid edge pointer %d\n", m_ID, i );
                valid = false;
                continue;
            }
            if ( !m_EdgeVec[i]->UsedBy( this ) )
            {
                printf( "Edge %d is unaware it is used by face %d\n", m_EdgeVec[i]->m_ID, m_ID );
                valid = false;
            }
        }
    }
    else
    {
        printf( "Face %d has no edges\n", m_ID );
        valid = false;
    }

    vector< PGNode* > nodVec;
    GetNodes( nodVec );

    if ( !nodVec.empty() )
    {
        for ( int i = 0; i < nodVec.size(); i++ )
        {
            if ( !nodVec[i] )
            {
                printf( "Face %d has invalid node index %d\n", m_ID, i );
                valid = false;
            }
        }
    }
    else
    {
        printf( "Face %d has no nodes\n", m_ID );
        valid = false;
    }

    if ( !valid )
    {
        Diagnostics();
    }

    return valid;
}

double PGFace::ComputeArea()
{
    vector < PGNode* > nodVec;
    GetNodesAsTris( nodVec );
    return ComputeArea( nodVec );
}

double PGFace::ComputeArea( const vector < PGNode* > &nodVec )
{
    int ntri = nodVec.size() / 3;

    double a = 0;
    for ( int i = 0; i < ntri; i++ )
    {
        int inod = 3 * i;
        vec3d v0 = nodVec[ inod ]->m_Pt->m_Pnt;
        vec3d v1 = nodVec[ inod + 1 ]->m_Pt->m_Pnt;
        vec3d v2 = nodVec[ inod + 2 ]->m_Pt->m_Pnt;

        a += area( v0, v1, v2 );
    }
    return a;
}

vec3d PGFace::ComputeCenter()
{
    vector < PGNode* > nodVec;
    GetNodesAsTris( nodVec );

    int ntri = nodVec.size() / 3;

    double a = 0;
    vec3d cen;
    for ( int i = 0; i < ntri; i++ )
    {
        int inod = 3 * i;
        vec3d v0 = nodVec[ inod ]->m_Pt->m_Pnt;
        vec3d v1 = nodVec[ inod + 1 ]->m_Pt->m_Pnt;
        vec3d v2 = nodVec[ inod + 2 ]->m_Pt->m_Pnt;

        vec3d ceni = ( v0 + v1 + v2 ) / 3.0;

        double ai = area( v0, v1, v2 );
        a += ai;
        cen += ai * ceni;
    }
    return cen / a;
}

void PGFace::ListNeighbors( vector < PGFace* > &fvec ) const
{
    fvec.clear();

    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        PGEdge *e = m_EdgeVec[i];
        PGFace* f = e->OtherManifoldFace( this );

        if ( f )
        {
            fvec.push_back( f );
        }
    }
}


void PGFace::WalkManifoldRegion() const
{
    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        PGEdge *e = m_EdgeVec[i];
        PGFace* f = e->OtherManifoldFace( this );

        if ( f )
        {
            if ( f->m_Region == -1 )
            {
                f->m_Region = m_Region;
                f->WalkManifoldRegion();
            }
        }
    }
}

void PGFace::WalkRegion() const
{
    for ( int i = 0; i < m_EdgeVec.size(); i++ )
    {
        PGEdge *e = m_EdgeVec[i];
        PGFace* f = e->OtherManifoldFace( this );

        if ( f )
        {
            if ( f->m_Region == -1 && f->m_Tag == m_Tag )
            {
                f->m_Region = m_Region;
                f->WalkRegion();
            }
        }
    }
}

PGNode * PGFace::FindDoubleBackNode( PGEdge* & edouble ) const
{
    edouble = nullptr;
    int nedge = m_EdgeVec.size();

    PGNode *nprev = FindPrevNode( 0 );
    for ( int i = 0; i < ( int )nedge; i++ )
    {
        PGEdge *e = m_EdgeVec[ i ];

        int inext = i + 1;
        if ( inext >= nedge )
        {
            inext = 0;
        }
        PGEdge *enext = m_EdgeVec[ inext ];

        PGNode *nnext = e->OtherNode( nprev );

        if ( e == enext )
        {
            // DoubleBack detected.
            edouble = e;
            return nnext;
        }

        nprev = nnext;
    }

    return nullptr;
}

// Split edge e0 into e0,e1.  Direction indeterminte (e1 can go before or after e0).
// e0 can also appear more than once in this face.  Says whether e1 went in.
//
// It cannot always go in.  The place for it is found from the two edges either side of e0,
// and on a face whose loop doubles back on itself neither of them holds the node e1 needs to
// join.  The caller has to know that, because it is the caller that decides whether e1 is to
// count this face among its own -- and the two have to agree.
bool PGFace::SplitEdge( PGEdge *e0, PGEdge *e1 )
{
    bool inserted = false;

    PGNode* ns = e0->SharedNode( e1 );
    PGNode* n1 = e1->OtherNode( ns );


    //int i0 = vector_find_val( m_EdgeVec, e0 );
    // Kept from call to call, so it is not allocated for each.
    static vector < int > i0vec;
    vector_find_val_multiple( m_EdgeVec, e0, i0vec );

    for ( int i = i0vec.size() - 1; i >= 0; i-- )
    {
        int nedge = m_EdgeVec.size();
        int i0 = i0vec[i];
        int iprev = clampCyclic( i0 - 1, nedge );
        PGEdge * eprev = m_EdgeVec[ iprev ];
        int inext = clampCyclic( i0 + 1, nedge );
        PGEdge * enext = m_EdgeVec[ inext ];

        if ( eprev->ContainsNode( n1 ) )
        {
            // enext->ContainsNode( n0 ); Should be true.
            // Insert e1 betweeen eprev and e0.
            vector_insert_after( m_EdgeVec, iprev, e1 );
            inserted = true;
        }
        else if ( enext->ContainsNode( n1 ) )
        {
            // eprev->ContainsNode( n0 ); Should be true.
            // Insert e1 betweeen e0 and enext.
            vector_insert_after( m_EdgeVec, i0, e1 );
            inserted = true;
        }
    }

    return inserted;
}

void PGFace::GetHullEdges( vector < PGEdge* > & evec ) const
{
    // Initialize to full edge set.
    evec.assign( m_EdgeVec.begin(), m_EdgeVec.end() );

    while ( vector_remove_consecutive_duplicates( evec ) );
}

double PGFace::ComputeTriQual() const
{
    vector< PGNode* > nodVec;
    GetNodes( nodVec );

    return PGFace::ComputeTriQual( nodVec[0], nodVec[1], nodVec[2] );
}

double PGFace::ComputeTriQual( const PGNode* n0, const PGNode* n1, const PGNode* n2 )
{
    double ang0, ang1, ang2;

    PGFace::ComputeCosAngles( n0, n1, n2, &ang0, &ang1, &ang2 );

    double minang = std::max( ang0, std::max( ang1, ang2 ) );

    if ( minang > 1.0 )
    {
        return 0.0;
    }
    else if ( minang < -1.0 )
    {
        return M_PI;
    }

    return acos( minang );
}

// The area-weighted normal of a polygon whose corners nodVec lists in order, the first not
// repeated at the end.
vec3d PGFace::ComputeNormal( const vector < PGNode* > &nodVec )
{
    int npt = nodVec.size();

    vec3d cen;
    for ( int i = 0; i < npt; i++ )
    {
        cen = cen + nodVec[ i ]->m_Pt->m_Pnt;
    }
    if ( npt > 0 )
    {
        cen = cen / ( double ) npt;
    }

    vec3d area_norm;
    for ( int i = 0; i < npt; i++ )
    {
        int inext = i + 1;
        if ( inext >= npt )
        {
            inext = 0;
        }
        area_norm = area_norm + cross( nodVec[ i ]->m_Pt->m_Pnt - cen, nodVec[ inext ]->m_Pt->m_Pnt - cen );
    }

    area_norm.normalize();
    return area_norm;
}

void PGFace::ComputeCosAngles( const PGNode* n0, const PGNode* n1, const PGNode* n2, double* ang0, double* ang1, double* ang2 )
{
    double dsqr01 = dist_squared( n0->m_Pt->m_Pnt, n1->m_Pt->m_Pnt );
    double dsqr12 = dist_squared( n1->m_Pt->m_Pnt, n2->m_Pt->m_Pnt );
    double dsqr20 = dist_squared( n2->m_Pt->m_Pnt, n0->m_Pt->m_Pnt );

    double d01 = sqrt( dsqr01 );
    double d12 = sqrt( dsqr12 );
    double d20 = sqrt( dsqr20 );

    *ang0 = ( -dsqr12 + dsqr01 + dsqr20 ) / ( 2.0 * d01 * d20 );

    *ang1 = ( -dsqr20 + dsqr01 + dsqr12 ) / ( 2.0 * d01 * d12 );

    *ang2 = ( -dsqr01 + dsqr12 + dsqr20 ) / ( 2.0 * d12 * d20 );
}

//////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////

void QuadFaceMergeProps( PGFace *f0, PGFace *f1 )
{
}

void RegionMergeProps( PGFace *f0, PGFace *f1 )
{
    // Both faces lie in one fan block, so the merged face spans the union of their index ranges.
    if ( f0->m_RegionDir == 1 )
    {
        f0->m_kref_max = std::max( f0->m_kref_max, f1->m_kref_max );
    }
    else
    {
        f0->m_jref_max = std::max( f0->m_jref_max, f1->m_jref_max );
    }

    f0->m_jref = std::min( f0->m_jref, f1->m_jref );
    f0->m_kref = std::min( f0->m_kref, f1->m_kref );
}

void JrefMergeProps( PGFace *f0, PGFace *f1 )
{
    // Preserve the K-type region's own jref so JrefTagMatch keeps working across the full row.
    if ( f1->m_RegionDir == 1 )
    {
        f0->m_jref = f1->m_jref;
        f0->m_kref_max = f1->m_kref_max;
    }
    else if ( f0->m_RegionDir != 1 )
    {
        f0->m_jref = std::min( f0->m_jref, f1->m_jref );
    }
    f0->m_kref = std::min( f0->m_kref, f1->m_kref );

    if ( f1->m_RegionDir != -1 )
    {
        f0->m_Region = f1->m_Region;
        f0->m_RegionDir = f1->m_RegionDir;
    }
    f0->m_ChildVec.insert( f0->m_ChildVec.end(), f1->m_ChildVec.begin(), f1->m_ChildVec.end() );
}

void KrefMergeProps( PGFace *f0, PGFace *f1 )
{
    // Preserve the J-type region's own kref so KrefTagMatch keeps working across the full row.
    if ( f1->m_RegionDir == 0 )
    {
        f0->m_kref = f1->m_kref;
        f0->m_jref_max = f1->m_jref_max;
    }
    else if ( f0->m_RegionDir != 0 )
    {
        f0->m_kref = std::min( f0->m_kref, f1->m_kref );
    }
    f0->m_jref = std::min( f0->m_jref, f1->m_jref );

    if ( f1->m_RegionDir != -1 )
    {
        f0->m_Region = f1->m_Region;
        f0->m_RegionDir = f1->m_RegionDir;
    }
    f0->m_ChildVec.insert( f0->m_ChildVec.end(), f1->m_ChildVec.begin(), f1->m_ChildVec.end() );
}

bool RegionMatch( PGFace *f0, PGFace *f1 )
{
    return f0->m_Region != -1 &&
           f0->m_Region == f1->m_Region;
}

// The triangles of one fan, merged into a polygon before intersection and so sharing an iQuad: the
// merged face spans the union of their index ranges.
void QuadTagMergeProps( PGFace *f0, PGFace *f1 )
{
    if ( f0->m_FanID >= 0 && f0->m_FanID == f1->m_FanID )
    {
        f0->m_jref_max = std::max( std::max( f0->m_jref, f0->m_jref_max ), std::max( f1->m_jref, f1->m_jref_max ) );
        f0->m_kref_max = std::max( std::max( f0->m_kref, f0->m_kref_max ), std::max( f1->m_kref, f1->m_kref_max ) );
        f0->m_jref = std::min( f0->m_jref, f1->m_jref );
        f0->m_kref = std::min( f0->m_kref, f1->m_kref );
    }
}

bool QuadTagMatch( PGFace *f0, PGFace *f1 )
{
    return f0->m_iQuad >= 0 &&
           f0->m_iQuad == f1->m_iQuad &&
           f0->m_Tag == f1->m_Tag;
}

bool JrefTagMatch( PGFace *f0, PGFace *f1 )
{
    // K-type regions (dir=1) absorb J-row quads within their k-span; J-type regions block J merges entirely.
    bool has_k_region = ( f0->m_RegionDir == 1 ) || ( f1->m_RegionDir == 1 );
    bool has_j_region = ( f0->m_RegionDir == 0 ) || ( f1->m_RegionDir == 0 );
    bool both_region  = ( f0->m_RegionDir != -1 ) && ( f1->m_RegionDir != -1 );

    bool kref_ok;
    if ( has_k_region )
    {
        PGFace *reg;
        PGFace *quad;
        if ( f0->m_RegionDir == 1 )
        {
            reg  = f0;
            quad = f1;
        }
        else
        {
            reg  = f1;
            quad = f0;
        }
        kref_ok = ( quad->m_kref >= reg->m_kref && quad->m_kref <= reg->m_kref_max );
    }
    else
    {
        kref_ok = ( f0->m_kref == f1->m_kref );
    }

    return !has_j_region &&
           !both_region  &&
           f0->m_Tag ==       f1->m_Tag &&
           f0->m_jref >= 1 && f1->m_jref >= 1 &&
           f0->m_jref !=      f1->m_jref &&
           f0->m_jref / 2 ==  f1->m_jref / 2 &&
           kref_ok;
}

bool KrefTagMatch( PGFace *f0, PGFace *f1 )
{
    // J-type regions (dir=0) absorb K-row quads within their j-span; K-type regions block K merges entirely.
    bool has_j_region = ( f0->m_RegionDir == 0 ) || ( f1->m_RegionDir == 0 );
    bool has_k_region = ( f0->m_RegionDir == 1 ) || ( f1->m_RegionDir == 1 );
    bool both_region  = ( f0->m_RegionDir != -1 ) && ( f1->m_RegionDir != -1 );

    bool jref_ok;
    if ( has_j_region )
    {
        PGFace *reg;
        PGFace *quad;
        if ( f0->m_RegionDir == 0 )
        {
            reg  = f0;
            quad = f1;
        }
        else
        {
            reg  = f1;
            quad = f0;
        }
        jref_ok = ( quad->m_jref >= reg->m_jref && quad->m_jref <= reg->m_jref_max );
    }
    else
    {
        jref_ok = ( f0->m_jref == f1->m_jref );
    }

    return !has_k_region &&
           !both_region  &&
           f0->m_Tag ==       f1->m_Tag &&
           f0->m_kref >= 1 && f1->m_kref >= 1 &&
           f0->m_kref !=      f1->m_kref &&
           f0->m_kref / 2 ==  f1->m_kref / 2 &&
           jref_ok;
}

//////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////

PGMesh::PGMesh( PGMulti* pgmulti ) : m_FaceList( PGListAlloc < PGFace* > ( &m_ListPool ) ),
                                      m_EdgeList( PGListAlloc < PGEdge* > ( &m_ListPool ) ),
                                      m_NodeList( PGListAlloc < PGNode* > ( &m_ListPool ) ),
                                      m_NodePool( sizeof( PGNode ) ), m_EdgePool( sizeof( PGEdge ) ),
                                      m_FacePool( sizeof( PGFace ) )
{
    m_PGMulti = pgmulti;
    m_DeleteMeFlag = false;
}

void PGMesh::DestroyNode( PGNode* n )
{
    n->~PGNode();
    m_NodePool.Free( n );
}

void PGMesh::DestroyEdge( PGEdge* e )
{
    e->~PGEdge();
    m_EdgePool.Free( e );
}

void PGMesh::DestroyFace( PGFace* f )
{
    f->~PGFace();
    m_FacePool.Free( f );
}

PGMesh::~PGMesh()
{
    DumpGarbage();
    Clear();
}

void PGMesh::Clear()
{
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        DestroyFace( *f );
    }

    m_FaceList.clear();

    PGEdgeList::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        DestroyEdge( *e );
    }

    m_EdgeList.clear();

    PGNodeList::iterator n;
    for ( n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
    {
        // Points are owned by PGMulti and shared with other meshes -- they must
        // not retain pointers to this mesh's deleted nodes.
        if ( ( *n )->m_Pt )
        {
            ( *n )->m_Pt->RemoveConnectNode( *n );
        }
        DestroyNode( *n );
    }

    m_NodeList.clear();
}

int PGMesh::CleanIsolatedFaces()
{
    int cnt = 0;
    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGFace* > fVec( m_FaceList.begin(), m_FaceList.end() );
    for ( int i = 0; i < fVec.size(); i++ )
    {
        PGFace *f = fVec[ i ];

        vector < PGFace* > neighbors;

        f->ListNeighbors( neighbors );

//        printf( "neighbors: %d\n", neighbors.size() );

        if ( neighbors.size() < f->m_EdgeVec.size() - 1 )
        {
            RemoveFace( f );
            cnt++;
        }
    }
    printf( "Removed %d\n", cnt );
    return cnt;
}

void PGMesh::CleanUnused()
{
    // Each removal erases only the element removed, so the list is walked as it is, stepping
    // past an element before it is removed.
    PGFaceList::iterator f = m_FaceList.begin();
    while ( f != m_FaceList.end() )
    {
        PGFace *fc = *f;
        ++f;
        if ( fc->m_EdgeVec.empty() )
        {
            RemoveFace( fc );
        }
    }

    PGEdgeList::iterator e = m_EdgeList.begin();
    while ( e != m_EdgeList.end() )
    {
        PGEdge *ec = *e;
        ++e;
        if ( ec->m_FaceVec.empty() )
        {
            RemoveEdge( ec );
        }
    }

    PGNodeList::iterator n = m_NodeList.begin();
    while ( n != m_NodeList.end() )
    {
        PGNode *nc = *n;
        ++n;
        if ( nc->m_EdgeVec.empty() )
        {
            RemoveNode( nc );
        }
    }
}

PGNode* PGMesh::AddNode( PGPoint *pptr )
{
    PGNode* nptr = new ( m_NodePool.Alloc() ) PGNode( pptr );
    // Room for the four edges most nodes have, so they are not added one allocation at a time.
    nptr->m_EdgeVec.reserve( 4 );
    m_NodeList.push_back( nptr );
    nptr->m_List_it = --m_NodeList.end();

    pptr->AddConnectNode( nptr );

    return nptr;
}

void PGMesh::RemoveNode( PGNode* nptr )
{
    for ( int i = 0; i < nptr->m_EdgeVec.size(); i++ )
    {
        nptr->EdgeForgetNode( nptr->m_EdgeVec[i] );
    }
    nptr->m_EdgeVec.clear();

    nptr->m_TagUWMap.clear();

    nptr->m_Pt->RemoveConnectNode( nptr );
    nptr->m_Pt = nullptr;

    m_GarbageNodeVec.push_back( nptr );
    m_NodeList.erase( nptr->m_List_it );

    nptr->m_DeleteMeFlag = true;
}

PGEdge* PGMesh::AddEdge( PGNode* n0, PGNode* n1 )
{
    PGEdge* e = FindEdge( n0, n1 );
    if ( !e )
    {
        e = new ( m_EdgePool.Alloc() ) PGEdge( n0, n1 );
        // Room for the two faces of a manifold edge.
        e->m_FaceVec.reserve( 2 );

        m_EdgeList.push_back( e );
        e->m_List_it = --m_EdgeList.end();

        n0->AddConnectEdge( e );
        n1->AddConnectEdge( e );
    }

    return e;
}

void PGMesh::RemoveEdge( PGEdge* e )
{
    e->m_N0->RemoveConnectEdge( e );
    e->m_N0 = nullptr;
    e->m_N1->RemoveConnectEdge( e );
    e->m_N1 = nullptr;

    for ( int i = 0; i < e->m_FaceVec.size(); i++ )
    {
        e->m_FaceVec[i]->RemoveEdge( e );
    }
    e->m_FaceVec.clear();

    m_GarbageEdgeVec.push_back( e );
    m_EdgeList.erase( e->m_List_it );

    e->m_DeleteMeFlag = true;
}

void PGMesh::RemoveEdgeMergeFaces( PGEdge* e, void ( * facemergeproperties ) ( PGFace *f0, PGFace *f1 ) )
{
    if ( e->m_FaceVec.size() == 2 )
    {
        // Grab faces to be merged.
        PGFace *f0 = e->m_FaceVec[0];
        PGFace *f1 = e->m_FaceVec[1];

        // Grab edge loops, into vectors kept from call to call.
        static vector < PGEdge * > ev0;
        static vector < PGEdge * > ev1;
        ev0.assign( f0->m_EdgeVec.begin(), f0->m_EdgeVec.end() );
        ev1.assign( f1->m_EdgeVec.begin(), f1->m_EdgeVec.end() );

        // Find edge in each loop.
        int i0 = vector_find_val( ev0, e );
        int i1 = vector_find_val( ev1, e );

        if ( i0 >= 0 && i1 >= 0 )
        {
            // Rotate edge loop such that e is at the start.
            std::rotate( ev0.begin(), ev0.begin() + i0, ev0.end());
            std::rotate( ev1.begin(), ev1.begin() + i1, ev1.end());

            // Remove e from each edge loop.
            ev0.erase( ev0.begin() );
            ev1.erase( ev1.begin() );

            // A face whose loop was only the shared edge can not be merged.
            if ( ev0.empty() || ev1.empty() )
            {
                return;
            }

            // Check orientation of edge loops
            PGEdge * e0back = ev0.back();
            PGEdge * e1start = ev1[0];
            if ( !e0back->SharedNode( e1start ) )
            {
                std::reverse( ev1.begin(), ev1.end() );
            }

            // Concatenate edge loops.
            ev0.insert( ev0.end(), ev1.begin(), ev1.end());

            // Assign combined loop to f0.
            f0->m_EdgeVec.assign( ev0.begin(), ev0.end() );

            RemoveEdge( e );

            facemergeproperties( f0, f1 );

            for ( int i = 0; i < ev1.size(); i++ )
            {
                ev1[ i ]->AddConnectFace( f0 );
            }

            RemoveFace( f1 );
        }
    }
}

void PGMesh::RemoveEdgesMergeFaces( const vector < PGEdge* > &edges, void ( * facemergeproperties ) ( PGFace *f0, PGFace *f1 ) )
{

    bool manifoldedges = true;
    for ( int i = 0; i < edges.size(); i++ )
    {
        PGEdge *e = edges[i];

        if ( e->m_FaceVec.size() != 2 )
        {
            manifoldedges = false;
        }
    }

    if ( !edges.empty() && manifoldedges )
    {
        PGEdge *e = edges[0];

        // Grab faces to be merged.
        PGFace *f0 = e->m_FaceVec[0];
        PGFace *f1 = e->m_FaceVec[1];

        // Grab edge loops, into vectors kept from call to call.
        static vector < PGEdge * > ev0;
        static vector < PGEdge * > ev1;
        ev0.assign( f0->m_EdgeVec.begin(), f0->m_EdgeVec.end() );
        ev1.assign( f1->m_EdgeVec.begin(), f1->m_EdgeVec.end() );

        // Find edge in each loop.
        int i0 = vector_find_val( ev0, e );
        int i1 = vector_find_val( ev1, e );

        if ( i0 >= 0 && i1 >= 0 )
        {
            // Rotate edge loop such that e is at the start.
            std::rotate( ev0.begin(), ev0.begin() + i0, ev0.end());
            std::rotate( ev1.begin(), ev1.begin() + i1, ev1.end());

            // Remove all shared edges.
            vector_remove_vector( ev0, edges );
            vector_remove_vector( ev1, edges );

            // A face whose loop was entirely shared edges can not be merged.
            if ( ev0.empty() || ev1.empty() )
            {
                return;
            }

            // Check orientation of edge loops
            PGEdge * e0back = ev0.back();
            PGEdge * e1start = ev1[0];
            if ( e0back && e1start && !e0back->SharedNode( e1start ) )
            {
                std::reverse( ev1.begin(), ev1.end() );
            }

            // Concatenate edge loops.
            ev0.insert( ev0.end(), ev1.begin(), ev1.end());

            // Assign combined loop to f0.
            f0->m_EdgeVec.assign( ev0.begin(), ev0.end() );

            for ( int i = 0; i < edges.size(); i++ )
            {
                RemoveEdge( edges[i] );
            }

            facemergeproperties( f0, f1 );

            for ( int i = 0; i < ev1.size(); i++ )
            {
                ev1[ i ]->AddConnectFace( f0 );
            }

            RemoveFace( f1 );
        }
    }
}

void PGMesh::SwapEdge( PGEdge* e )
{
    if ( e->m_FaceVec.size() != 2 )
    {
        return;
    }

    PGFace *f0 = e->m_FaceVec[0];
    PGFace *f1 = e->m_FaceVec[1];

    if ( f0->m_EdgeVec.size() == 3 &&
         f1->m_EdgeVec.size() == 3 )
    {
        // Grab edge loops.
        vector < PGEdge * > ev0( f0->m_EdgeVec.begin(), f0->m_EdgeVec.end() );
        vector < PGEdge * > ev1( f1->m_EdgeVec.begin(), f1->m_EdgeVec.end() );

        // Find edge in each loop.
        int i0 = vector_find_val( ev0, e );
        int i1 = vector_find_val( ev1, e );

        if ( i0 >= 0 && i1 >= 0 )
        {
            // Rotate edge loop such that e is at the start.
            std::rotate( ev0.begin(), ev0.begin() + i0, ev0.end());
            std::rotate( ev1.begin(), ev1.begin() + i1, ev1.end());

            PGEdge * ea = ev0[1];
            PGEdge * eb = ev0[2];
            PGEdge * ec = ev1[1];
            PGEdge * ed = ev1[2];

            PGNode* na = ea->SharedNode( eb );
            PGNode* nc = ec->SharedNode( ed );

            if ( na && nc )
            {
                // Clear old edge.
                e->m_N0->RemoveConnectEdge( e );
                e->m_N1->RemoveConnectEdge( e );

                // Reconnect edge
                na->AddConnectEdge( e );
                e->m_N0 = na;
                nc->AddConnectEdge( e );
                e->m_N1 = nc;

                ea->RemoveFace( f0 );
                ea->AddConnectFace( f1 );
                // eb No change.
                ec->RemoveFace( f1 );
                ec->AddConnectFace( f0 );
                // ed No change.

                vector < PGEdge * > ev0new = { e, eb, ec };
                vector < PGEdge * > ev1new = { e, ed, ea };

                f0->m_EdgeVec.assign( ev0new.begin(), ev0new.end() );
                f1->m_EdgeVec.assign( ev1new.begin(), ev1new.end() );
            }
        }
    }
}

void PGMesh::CheckQualitySwapEdges()
{
    // Make vector copy of list so edges can be removed from list without invalidating active list iterator.
    vector< PGEdge* > eVec( m_EdgeList.begin(), m_EdgeList.end() );

    for ( int i = 0; i < eVec.size(); i++ )
    {
        PGEdge *e = eVec[ i ];

        if ( e->m_FaceVec.size() == 2 )
        {
            PGFace *f0 = e->m_FaceVec[0];
            PGFace *f1 = e->m_FaceVec[1];

            if ( f0->m_EdgeVec.size() == 3 &&
                 f1->m_EdgeVec.size() == 3 &&
                 f0->m_iQuad == f1->m_iQuad &&
                 f0->m_Tag == f1->m_Tag )
            {
                PGNode* n0 = e->m_N0;
                PGNode* n1 = e->m_N1;

                vector < PGNode* > commonNodVec = { n0, n1 };

                vector < PGNode* > t0nodVec;
                vector < PGNode* > t1nodVec;
                f0->GetOtherNodes( t0nodVec, commonNodVec );
                f1->GetOtherNodes( t1nodVec, commonNodVec );

                PGNode* na = t0nodVec[0];
                PGNode* nb = t1nodVec[0];

                double qa = f0->ComputeTriQual();
                double qb = f1->ComputeTriQual();
                double qc = PGFace::ComputeTriQual( n0, nb, na );
                double qd = PGFace::ComputeTriQual( n1, na, nb );

                // Require 5 degree improvement in minimum angle to bother flipping.  This reduces frivilous flips
                // and maintains mostly the original diagonal orientation.
                if ( std::min( qc, qd ) <= ( std::min( qa, qb ) + M_PI / 36.0 ) )
                {
                    continue;
                }

                SwapEdge( e );
            }
        }
    }

    ClearTris();
}

PGEdge* PGMesh::FindEdge( const PGNode* n0, const PGNode* n1 )
{
    PGEdge *e;
    e = n0->FindEdge( n1 );
    if ( !e )
    {
        e = n1->FindEdge( n0 );
    }
    return e;
}

PGFace* PGMesh::AddFace()
{
    PGFace* fptr = new ( m_FacePool.Alloc() ) PGFace();
    m_FaceList.push_back( fptr );
    fptr->m_List_it = --m_FaceList.end();


    return fptr;
}

PGFace* PGMesh::AddFace( PGNode* n0, PGNode* n1, PGNode* n2,
                         const vec2d &uw0, const vec2d &uw1, const vec2d &uw2,
                         const vec3d & norm, const int iQuad, const int tag, const int jref, const int kref, const int fanid )
{
    PGFace *f = AddFace( );
    f->m_EdgeVec.reserve( 3 );
    f->m_Nvec = norm;
    f->m_iQuad = iQuad;
    f->m_Tag = tag;
    f->m_jref = jref;
    f->m_kref = kref;
    f->m_FanID = fanid;

    PGEdge *e1 = AddEdge( n0, n1 );
    PGEdge *e2 = AddEdge( n1, n2 );
    PGEdge *e3 = AddEdge( n2, n0 );

    n0->m_TagUWMap[ f->m_Tag ] = uw0;
    n1->m_TagUWMap[ f->m_Tag ] = uw1;
    n2->m_TagUWMap[ f->m_Tag ] = uw2;

    e1->AddConnectFace( f );
    e2->AddConnectFace( f );
    e3->AddConnectFace( f );

    f->AddEdge( e1 );
    f->AddEdge( e2 );
    f->AddEdge( e3 );

    return f;
}

void PGMesh::RemoveFace( PGFace* fptr )
{
    for ( int i = 0; i < fptr->m_EdgeVec.size(); i++ )
    {
        fptr->m_EdgeVec[ i ]->RemoveFace( fptr );
    }

    fptr->ClearTris();

    m_GarbageFaceVec.push_back( fptr );
    m_FaceList.erase( fptr->m_List_it );

    fptr->m_DeleteMeFlag = true;
}

void PGMesh::RemoveNegativeiQuadFaces()
{
    int iremove = 0;
    vector< PGFace* > fVec( m_FaceList.begin(), m_FaceList.end() );

    for ( int i = 0; i < fVec.size(); i++ )
    {
        PGFace *f = fVec[i];

        if ( f->m_iQuad < 0 )
        {
            RemoveFace( f );
            iremove++;
        }
    }
    // printf( "Removed %d\n", iremove );

    CleanUnused();

    DumpGarbage();
}

void PGMesh::MergeNodes( PGNode* na, PGNode* nb )
{
    // Copy unique UW map information from nb to na.
    for ( unordered_map < int, vec2d >::iterator it0 = nb->m_TagUWMap.begin(); it0 != nb->m_TagUWMap.end(); ++it0 )
    {
        int tag = it0->first;
        vec2d uw0 = it0->second;

        // Try to find uw with matching tag in na's map.
        unordered_map < int, vec2d >::iterator it1 = na->m_TagUWMap.find( tag );

        // If there is no existing entry, add tag UW pair to node.
        if ( it1 == na->m_TagUWMap.end() )
        {
            na->m_TagUWMap[ tag ] = uw0;
        }
    }

    PGEdge *eab = na->FindEdge( nb );
    if ( eab ) // Edge between na and nb exists.
    {
        RemoveEdge( eab );
    }

    // Look for edges with common destinations.  Merging removes edges from nb, so a copy is
    // walked; it is kept from call to call, so it is not allocated for each.
    static vector < PGEdge* > evec;
    evec.assign( nb->m_EdgeVec.begin(), nb->m_EdgeVec.end() );
    for ( int i = 0; i < evec.size(); i++ )
    {
        PGEdge *e = evec[i];

        PGNode *nc = e->OtherNode( nb );

        PGEdge *e2 = na->FindEdge( nc );

        MergeEdges( e2, e );
    }

    // Every edge nb has left moves to na.
    for ( int i = 0; i < nb->m_EdgeVec.size(); i++ )
    {
        PGEdge *e = nb->m_EdgeVec[i];

        e->ReplaceNode( nb, na );
        na->AddConnectEdge( e );
    }
    nb->m_EdgeVec.clear();

    RemoveNode( nb );
}

int PGMesh::MergeCoincidentNodes( double len )
{
    vector< vec3d > allPntVec( m_NodeList.size() );

    // Make vector copy of list so nodes can be removed from list without invalidating active list iterator.
    vector< PGNode* > nVec( m_NodeList.begin(), m_NodeList.end() );

    for ( int i = 0; i < nVec.size(); i++ )
    {
        PGNode *n = nVec[ i ];
        allPntVec[ i ] = n->m_Pt->m_Pnt;
    }

    CoincidentPntGroups groups;

    // Nodes closer than this fraction of the model size are one node.
    double tol = 5.5e-7 * len;

    // Cells sixteen tolerances wide: the nodes lie much farther apart, so few searches cross a wall.
    GroupCoincidentPnts( allPntVec, tol, 16.0 * tol, groups );

    int nmerge = 0;

    vector < bool > masflag( nVec.size(), false );

    for ( int islave = 0 ; islave < ( int )nVec.size() ; islave++ )
    {
        if ( !groups.IsBase( islave ) )
        {
            int imaster = groups.m_Base[ islave ];
            masflag[imaster] = true;
            // printf( "Merge %d master: %d slave: %d\n", nmerge, imaster, islave );
            //vec3d p = nVec[imaster]->m_Pnt;
            //printf( "%f %f %f\n", p.x(), p.y(), p.z() );

            MergeNodes( nVec[imaster], nVec[islave] );

            nmerge++;
        }
    }

    // printf( "%d coincident nodes merged\n", nmerge );


//    for ( int imaster = 0 ; imaster < ( int )nVec.size() ; imaster++ )
//    {
//        if ( masflag[ imaster ] )
//        {
//            vec3d p = nVec[imaster]->m_Pnt;
//            printf( "%f %f %f\n", p.x(), p.y(), p.z() );
//        }
//    }


    CleanUnused();

    DumpGarbage();

    ClearTris();

    // Points only -- this mesh stays in the multi even if it is now empty.
    m_PGMulti->CleanUnusedPoints();
    m_PGMulti->DumpGarbage();

    return nmerge;
}

void PGMesh::MergeEdges( PGEdge *ea, PGEdge *eb )
{
    if ( ea && eb && ea != eb )
    {
        for ( int i = 0; i < eb->m_FaceVec.size(); i++ )
        {
            PGFace *f = eb->m_FaceVec[i];

            ea->AddConnectFace( f );
            f->ReplaceEdge( eb, ea );

        }
        eb->m_FaceVec.clear();

        RemoveEdge( eb );
    }
}

// Merges edges that join the same two nodes into the first of them, which takes all their faces.  A mesh built from
// triangles has none, but CleanColinearVerts() makes them: RemoveNodeMergeEdges() stretches an edge to the next node
// without looking for one already there.
int PGMesh::MergeDuplicateEdges()
{
    int nmerged = 0;

    // The first edge found between each pair of nodes, by the lower node pointer first.  Only looked up, never walked,
    // so the result does not depend on where the nodes are in memory.
    std::map< std::pair< const PGNode*, const PGNode* >, PGEdge* > first;

    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGEdge* > eVec( m_EdgeList.begin(), m_EdgeList.end() );
    for ( int i = 0; i < eVec.size(); i++ )
    {
        const PGNode* a = eVec[i]->m_N0;
        const PGNode* b = eVec[i]->m_N1;
        if ( b < a )
        {
            std::swap( a, b );
        }

        PGEdge* &e = first[ std::make_pair( a, b ) ];
        if ( e )
        {
            MergeEdges( e, eVec[i] );
            nmerged++;
        }
        else
        {
            e = eVec[i];
        }
    }

    // printf( "%d duplicate edges merged.\n", nmerged );

    CleanUnused();

    DumpGarbage();

    ClearTris();
    return nmerged;
}

int PGMesh::RemoveDegenEdges()
{
    int ndegen = 0;

    vector< PGEdge* > eVec( m_EdgeList.begin(), m_EdgeList.end() );
    for ( int i = 0; i < eVec.size(); i++ )
    {
        PGEdge *e1 = eVec[ i ];

        if ( e1->m_N0 == e1->m_N1 )
        {
            RemoveEdge( e1 );
            ndegen++;
        }
    }

    // printf( "%d degen edges removed\n", ndegen );

    CleanUnused();

    DumpGarbage();

    ClearTris();
    return ndegen;
}

int PGMesh::RemoveDegenFaces()
{
    int ndegen = 0;

    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGFace* > fVec( m_FaceList.begin(), m_FaceList.end() );
    for ( int i = 0; i < fVec.size(); i++ )
    {
        PGFace *f = fVec[ i ];

        vector < PGEdge* > evec;
        f->GetHullEdges( evec );

        if ( evec.empty() )
        {
            RemoveFace( f );
            ndegen++;
        }
    }

    // printf( "%d degen faces removed\n", ndegen );

    CleanUnused();

    DumpGarbage();

    ClearTris();
    return ndegen;
}


void PGMesh::RemoveNodeMergeEdges( PGNode* n )
{
    if ( n->m_EdgeVec.size() == 2 )
    {
        PGEdge *e0 = n->m_EdgeVec[0];
        PGEdge *e1 = n->m_EdgeVec[1];

        PGNode *n1 = e1->OtherNode( n );

        e0->ReplaceNode( n, n1 ); // Only changes node pointer, does not recurse.
        n1->AddConnectEdge( e0 ); // Adds edge to node's edge vec.

        RemoveEdge( e1 ); // Calls both nodes to RemoveConnectEdge - removes edge from node edgevec
                          // Sets nodes to nullptr
                          // Removes edge from all faces.
                          // Clears face list.
                          // Adds to garbage vec
                          // Removes from mesh edge list.
                          // Sets deleteme flag

        RemoveNode( n ); // Removes node from all edges
                          // Clears edge list
                          // Clears TagUWMap
                          // Removes node from point
                          // Null's point pointer
                          // Adds to garbage vec
                          // Removes from mesh node list.
                          // Sets deleteme flag

    }
}

// Edges with fewer than two faces, edges with more than two, and node pairs joined by more than
// one edge.  A closed mesh of thick surfaces should have none.  A duplicated edge splits the faces
// either side of it, each edge holding one, while a file written by node looks closed.
void PGMesh::CountNonManifoldEdges( int &n_one, int &n_many, int &n_dup ) const
{
    n_one = 0;
    n_many = 0;
    n_dup = 0;

    vector< std::pair< const PGNode*, const PGNode* > > ends;
    ends.reserve( m_EdgeList.size() );

    PGEdgeList::const_iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        int nface = ( *e )->m_FaceVec.size();
        if ( nface < 2 )
        {
            n_one++;
        }
        else if ( nface > 2 )
        {
            n_many++;
        }

        const PGNode* a = ( *e )->m_N0;
        const PGNode* b = ( *e )->m_N1;
        if ( b < a )
        {
            std::swap( a, b );
        }
        ends.push_back( std::make_pair( a, b ) );
    }

    // Each edge whose node pair an earlier edge has.
    std::sort( ends.begin(), ends.end() );
    for ( size_t i = 1; i < ends.size(); i++ )
    {
        if ( ends[i] == ends[i - 1] )
        {
            n_dup++;
        }
    }
}

bool PGMesh::Check()
{
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        if ( !( *f )->Check() )
        {
            return false;
        }
    }

    PGEdgeList::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        if ( !( *e )->Check() )
        {
            return false;
        }
    }

    PGNodeList::iterator n;
    for ( n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
    {
        if ( !( *n )->Check() )
        {
            return false;
        }
    }

    return true;
}

void PGMesh::CopyFaces( const vector < PGFace* > &faces, const vector < PGNode* > &nvec, const int &noffset )
{
    for ( int i = 0; i < faces.size(); i++ )
    {
        PGFace *forig = faces[ i ];

        vector < PGNode* > nv;
        forig->GetNodes( nv );

        if ( nv.size() == 4 )
        {
            int i0 = nv[0]->m_Pt->m_ID + noffset;
            int i1 = nv[1]->m_Pt->m_ID + noffset;
            int i2 = nv[2]->m_Pt->m_ID + noffset;

            PGEdge *e0 = AddEdge( nvec[ i0 ], nvec[ i1 ] );
            PGEdge *e1 = AddEdge( nvec[ i1 ], nvec[ i2 ] );
            PGEdge *e2 = AddEdge( nvec[ i2 ], nvec[ i0 ] );

            PGFace *f = AddFace();

            f->m_Nvec = forig->m_Nvec;
            f->m_iQuad = forig->m_iQuad;
            f->m_Tag = forig->m_Tag;
            f->m_jref = forig->m_jref;
            f->m_kref = forig->m_kref;
            f->m_FanID = forig->m_FanID;

            e0->AddConnectFace( f );
            e1->AddConnectFace( f );
            e2->AddConnectFace( f );

            f->AddEdge( e0 );
            f->AddEdge( e1 );
            f->AddEdge( e2 );
        }
    }
}

void PGMesh::MoveFaces( const vector < PGFace* > &faces, const vector < PGNode* > &nvec, const int &noffset )
{
    CopyFaces( faces, nvec, noffset );

    for ( int i = 0; i < faces.size(); i++ )
    {
        PGFace *forig = faces[ i ];
        RemoveFace( forig );
    }
}

void PGMesh::ExtrudeEdgeLoop( const vector < PGEdge* > &loop, const vector < PGNode* > &nvec, const int &nbaseoffset, const int &noffset, int &iQuad, const vec3d &v )
{
    for ( int j = 0; j < loop.size(); j++ )
    {
        PGEdge *ebase = loop[ j ];

        int i0 = ebase->m_N0->m_Pt->m_ID + nbaseoffset;
        int i1 = ebase->m_N1->m_Pt->m_ID + nbaseoffset;
        int i2 = ebase->m_N1->m_Pt->m_ID + noffset;
        int i3 = ebase->m_N0->m_Pt->m_ID + noffset;

        vec3d v0 = nvec[ i1 ]->m_Pt->m_Pnt - nvec[ i0 ]->m_Pt->m_Pnt;
        vec3d v1 = nvec[ i2 ]->m_Pt->m_Pnt - nvec[ i1 ]->m_Pt->m_Pnt;
        vec3d n = cross( v0, v1 );
        n.normalize();

        PGEdge *e0 = AddEdge( nvec[ i0 ], nvec[ i1 ] );
        PGEdge *e1 = AddEdge( nvec[ i1 ], nvec[ i2 ] );
        PGEdge *e2 = AddEdge( nvec[ i2 ], nvec[ i3 ] );
        PGEdge *e3 = AddEdge( nvec[ i3 ], nvec[ i0 ] );

        PGFace *f = AddFace();


        f->m_iQuad = iQuad;
        f->m_Tag = e0->m_FaceVec[0]->m_Tag;
        f->m_jref = 0;
        f->m_kref = 0;

        e0->AddConnectFace( f );
        e1->AddConnectFace( f );
        e2->AddConnectFace( f );
        e3->AddConnectFace( f );

        f->AddEdge( e0 );
        f->AddEdge( e1 );
        f->AddEdge( e2 );
        f->AddEdge( e3 );

        PGFace * fother = nullptr;

        if ( ebase == e0 )
        {
            fother = ebase->WindwardFace( v );
        }
        else
        {
            fother = e0->OtherManifoldFace( f );
        }

        if ( fother )
        {
            int ie = fother->GetEdgeIndex( e0 );
            PGNode * pn = fother->FindPrevNode( ie );
            PGNode * nnext = e0->OtherNode( pn );

            int ienew = f->GetEdgeIndex( e0 );
            PGNode *pnnew = f->FindPrevNode( ienew );

            if ( pnnew != nnext )
            {
                f->Reverse();
                n = -n;
            }
        }

        f->m_Nvec = n;

        iQuad++;
    }
}

void PGMesh::ExtrudeEdgeLoopVec( const vector < vector < PGEdge* > > &loopvec, const vector < PGNode* > &nvec, const int &nbaseoffset, const int &noffset, const vec3d &v )
{
    int iQuad = 0;
    for ( int i = 0; i < loopvec.size(); i++ )
    {
        ExtrudeEdgeLoop( loopvec[ i ], nvec, nbaseoffset, noffset, iQuad, v );
    }
}

void PGMesh::FindAllDoubleBackNodes( double tol )
{
    m_DoubleBackNode.clear();

    int i, j;

    PGNodeList::iterator n;
    for ( n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
    {
        if ( ( *n )->DoubleBackNode( i, j, tol ) )
        {
            m_DoubleBackNode.push_back( *n );
        }
    }
}

void PGMesh::SealDoubleBackNodes( double tol )
{
    for ( int i = 0; i < m_DoubleBackNode.size(); i++ )
    {
        m_DoubleBackNode[i]->SealDoubleBackNode( this, tol );
    }
    m_DoubleBackNode.clear();

    CleanUnused();

    DumpGarbage();

    ClearTris();

    // Points only -- this mesh stays in the multi even if it is now empty.
    m_PGMulti->CleanUnusedPoints();
    m_PGMulti->DumpGarbage();
}

void PGMesh::ResetEdgeLoopFlags()
{
    PGEdgeList::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        ( *e )->m_InLoopFlag = false;
        ( *e )->m_InCurrentLoopFlag = false;
    }
}

void PGMesh::IdentifyParents()
{
    for ( PGFaceList::iterator fit = m_FaceList.begin() ; fit != m_FaceList.end(); ++fit )
    {
        for ( int i = 0; i < (*fit)->m_ChildVec.size(); i++ )
        {
            (*fit)->m_ChildVec[i]->m_Parent = (*fit);
        }
    }
}

void PGMesh::AlwaysShadow( vector < PGFace* > &shadow, const vector < vec3d > &vvec )
{
    for ( PGFaceList::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        bool allshadow = true;
        for ( int iv = 0; iv < vvec.size(); iv++ )
        {
            if ( dot( ( *f )->m_Nvec, vvec[ iv ] ) <= 0 )
            {
                allshadow = false;
                break;
            }
        }
        if ( allshadow )
        {
            shadow.push_back( *f );
        }
    }
}

void PGMesh::IdentifyShadow( vector < PGFace* > &shadow, const vec3d &v )
{
    for ( PGFaceList::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        if ( dot( ( *f )->m_Nvec, v ) > 0 )
        {
            shadow.push_back( *f );
        }
    }
}

void PGMesh::IdentifyForeAft( vector < PGFace* > &fore, vector < PGFace* > &aft, const vec3d &v )
{
    for ( PGFaceList::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        if ( dot( ( *f )->m_Nvec, v ) > 0 )
        {
            aft.push_back( *f );
        }
        else
        {
            fore.push_back( *f );
        }
    }
}

void PGMesh::ExtendSilhouette( vector < PGEdge * > & silouette, PGEdge *e, const PGNode *n, const vec3d &v )
{
    // Edge by edge rather than by recursion, which a long chain would take past the stack.
    while ( true )
    {
        e->m_InCurrentLoopFlag = true;

        PGEdge *enext = nullptr;
        PGNode *nnext = nullptr;

        int nedg = n->m_EdgeVec.size();

        for ( int i = 0; i < nedg && !enext; i++ )
        {
            PGEdge * ei = n->m_EdgeVec[ i ];
            if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag )
            {
                if ( ei->SilouetteEdge( this, v ) )
                {
                    PGNode * ni = ei->OtherNode( n );

                    silouette.push_back( ei );
                    ei->m_InLoopFlag = true;

                    enext = ei;
                    nnext = ni;
                }
            }
        }

        if ( !enext )
        {
            e->m_InCurrentLoopFlag = false;
            return;
        }

        e = enext;
        n = nnext;
    }
}

void PGMesh::IdentifySilhouettes( vector < vector < PGEdge * > > &silhouetteLoopVec, const vec3d &v )
{
    PGEdgeList::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {

        if ( !( ( *e )->m_InLoopFlag ) && ( *e )->SilouetteEdge( this, v ) )
        {
            (*e)->m_InLoopFlag = true;

            vector < PGEdge * > silhouette;
            silhouette.push_back( *e );

            ExtendSilhouette( silhouette, (*e), (*e)->m_N0, v );

            std::reverse( silhouette.begin(), silhouette.end() );

            ExtendSilhouette( silhouette, (*e), (*e)->m_N1, v );

            silhouetteLoopVec.push_back( silhouette );
        }
    }

    ResetEdgeLoopFlags();
}

void PGMesh::ExtendIntersection( vector < PGEdge * > & intersection, PGEdge *e, const PGNode *n )
{
    // Edge by edge rather than by recursion, which a long chain would take past the stack.
    while ( true )
    {
        e->m_InCurrentLoopFlag = true;

        // A curve ends at a junction, so which curve it would carry on into does not matter.
        if ( n->IntersectionEdgeCount() != 2 )
        {
            e->m_InCurrentLoopFlag = false;
            return;
        }

        PGEdge *enext = nullptr;
        PGNode *nnext = nullptr;

        int nedg = n->m_EdgeVec.size();

        for ( int i = 0; i < nedg && !enext; i++ )
        {
            PGEdge * ei = n->m_EdgeVec[ i ];
            if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag )
            {
                if ( ei->IntersectionEdge() )
                {
                    PGNode * ni = ei->OtherNode( n );

                    intersection.push_back( ei );
                    ei->m_InLoopFlag = true;

                    enext = ei;
                    nnext = ni;
                }
            }
        }

        if ( !enext )
        {
            e->m_InCurrentLoopFlag = false;
            return;
        }

        e = enext;
        n = nnext;
    }
}

void PGMesh::IdentifyIntersections( vector < vector < PGEdge * > > &intersectionVec )
{
    PGEdgeList::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {

        if ( !( ( *e )->m_InLoopFlag ) && ( *e )->IntersectionEdge() )
        {
            (*e)->m_InLoopFlag = true;

            vector < PGEdge * > intersection;
            intersection.push_back( *e );

            ExtendIntersection( intersection, (*e), (*e)->m_N0 );

            std::reverse( intersection.begin(), intersection.end() );

            ExtendIntersection( intersection, (*e), (*e)->m_N1 );

            intersectionVec.push_back( intersection );
        }
    }

    ResetEdgeLoopFlags();
}

namespace
{

// Takes a wake edge into a wake, with any other edge between its two nodes, which runs along it.
void TakeWakeEdge( PGEdge *e )
{
    e->m_InLoopFlag = true;

    const PGNode *n = e->m_N0;
    for ( int i = 0; i < ( int )n->m_EdgeVec.size(); i++ )
    {
        PGEdge *ei = n->m_EdgeVec[ i ];
        if ( ei && ei->ContainsNodes( e->m_N0, e->m_N1 ) )
        {
            ei->m_InLoopFlag = true;
        }
    }
}

}

void PGMesh::ExtendWingWake( vector < PGEdge * > & wake, PGEdge *e, const PGNode *n )
{
    // Edge by edge rather than by recursion, which a long chain would take past the stack.
    while ( true )
    {
        e->m_InCurrentLoopFlag = true;

        PGEdge *enext = nullptr;
        PGNode *nnext = nullptr;

        int nedg = n->m_EdgeVec.size();

        for ( int i = 0; i < nedg && !enext; i++ )
        {
            PGEdge * ei = n->m_EdgeVec[ i ];
            if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag )
            {
                int part = -1;
                if ( ei->WingWakeEdge( this, part ) )
                {
                    PGNode * ni = ei->OtherNode( n );

                    wake.push_back( ei );
                    TakeWakeEdge( ei );

                    enext = ei;
                    nnext = ni;
                }
            }
        }

        if ( !enext )
        {
            e->m_InCurrentLoopFlag = false;
            return;
        }

        e = enext;
        n = nnext;
    }
}


void PGMesh::IdentifyWingWakes()
{
    m_WingWakeVec.clear();
    m_WingWakePartVec.clear();

    PGEdgeList::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        int part = -1;
        if ( !( ( *e )->m_InLoopFlag ) && ( *e )->WingWakeEdge( this, part) )
        {
            TakeWakeEdge( *e );

            vector < PGEdge * > wake;
            wake.push_back( *e );

            ExtendWingWake( wake, (*e), (*e)->m_N0 );

            std::reverse( wake.begin(), wake.end() );

            ExtendWingWake( wake, (*e), (*e)->m_N1 );


            m_WingWakeVec.push_back( wake );
            m_WingWakePartVec.push_back( part );
        }
    }

    // printf( "IdentifyWakes() %d wakes found.\n", m_WingWakeVec.size() );

    // m_PGMulti->Report();

    // for ( int iwake = 0; iwake < m_WingWakeVec.size(); iwake++ )
    // {
    //     vector< PGNode* > nodVec;
    //     GetNodes( m_WingWakeVec[iwake], nodVec );
    //
    //     int part = -1;
    //     for ( int j = 0; j < m_WingWakeVec[iwake].size(); j++ )
    //     {
    //         m_WingWakeVec[iwake][j]->PrintWingWakeEdgeData( this );
    //     }
    //     printf("\n");
    // }

    ResetEdgeLoopFlags();
}


void PGMesh::ExtendBodyWake( vector < PGEdge * > & wake, PGEdge *e, const PGNode *n )
{
    // Edge by edge rather than by recursion, which a long chain would take past the stack.
    while ( true )
    {
        e->m_InCurrentLoopFlag = true;

        PGEdge *enext = nullptr;
        PGNode *nnext = nullptr;

        int nedg = n->m_EdgeVec.size();

        for ( int i = 0; i < nedg && !enext; i++ )
        {
            PGEdge * ei = n->m_EdgeVec[ i ];
            if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag )
            {
                int part = -1;
                if ( ei->BodyWakeEdge( this, part ) )
                {
                    PGNode * ni = ei->OtherNode( n );

                    wake.push_back( ei );
                    TakeWakeEdge( ei );

                    enext = ei;
                    nnext = ni;
                }
            }
        }

        if ( !enext )
        {
            e->m_InCurrentLoopFlag = false;
            return;
        }

        e = enext;
        n = nnext;
    }
}


void PGMesh::IdentifyBodyWakes( )
{
    m_BodyWakeVec.clear();
    m_BodyWakePartVec.clear();

    PGEdgeList::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        int part = -1;
        if ( !( ( *e )->m_InLoopFlag ) && ( *e )->BodyWakeEdge( this, part ) )
        {
            TakeWakeEdge( *e );

            vector < PGEdge * > wake;
            wake.push_back( *e );

            ExtendBodyWake( wake, (*e), (*e)->m_N0 );

            std::reverse( wake.begin(), wake.end() );

            ExtendBodyWake( wake, (*e), (*e)->m_N1 );


            m_BodyWakeVec.push_back( wake );
            m_BodyWakePartVec.push_back( part );
        }
    }

    // printf( "IdentifyBodyWakes() %d wakes found.\n", m_BodyWakeVec.size() );

    ResetEdgeLoopFlags();
}

void PGMesh::IdentifyBodyNodeWakes( )
{
    m_BodyNodeWakeVec.clear();
    m_BodyNodeWakePartVec.clear();

    PGNodeList::iterator n;
    for ( n = m_NodeList.begin(); n != m_NodeList.end(); ++n )
    {
        int part = -1;
        if ( ( *n )->BodyWakeNode( this, part ) )
        {
            m_BodyNodeWakeVec.push_back( *n );
            m_BodyNodeWakePartVec.push_back( part );
        }
    }

    // printf( "IdentifyBodyNodeWakes() %d wakes found.\n", m_BodyNodeVec.size() );
}

void PGMesh::StartMatlab()
{
    printf( "clear all;\n" );
    printf( "close all;\n" );
    printf( "format compact;\n" );
}

PGEdge * PGMesh::SplitEdge( PGEdge *e0, PGNode *n )
{
    PGNode *n1 = e0->m_N1;

    e0->ReplaceNode( n1, n );
    n1->RemoveConnectEdge( e0 );
    n->AddConnectEdge( e0 );

    PGEdge *e1 = AddEdge( n, n1 );

    // e1 counts a face as its own only once that face has taken e1 into its edge loop.
    //
    // Every face of e0 used to be copied across before they were asked, on the assumption
    // that each would take it.  A face whose loop doubles back cannot say where e1 goes and
    // takes nothing, and one that no longer holds e0 at all has nothing to insert beside;
    // either way the face was left not knowing about an edge that claimed it.  When such a
    // face was later removed, it was unhooked from the edges in its own loop -- which did not
    // include e1 -- so e1 was left holding a pointer to a face that had been deleted.
    // Splitting a face changes only that face's loop, so e0's faces are walked as they are.
    for ( int i = 0; i < e0->m_FaceVec.size(); i++ )
    {
        PGFace *f = e0->m_FaceVec[i];

        if ( f->SplitEdge( e0, e1 ) )
        {
            e1->AddConnectFace( f );
        }
    }

    return e1;
}

PGEdge * PGMesh::SplitEdge( PGEdge *e, const double t, PGNode *n0 )
{
    PGNode *n1 = e->OtherNode( n0 );

    vec3d p = ( 1.0 - t ) * n0->m_Pt->m_Pnt + t * n1->m_Pt->m_Pnt;

    PGPoint *pnt = m_PGMulti->AddPoint( p );
    PGNode * newnode = AddNode( pnt );

    // Loop over all uw's in n0's map.
    for ( unordered_map < int, vec2d >::iterator it0 = n0->m_TagUWMap.begin(); it0 != n0->m_TagUWMap.end(); ++it0 )
    {
        int tag = it0->first;
        vec2d uw0 = it0->second;

        // Try to find uw with matching tag in n1's map.
        vec2d uw1;
        if ( n1->GetUW( tag, uw1 ) )
        {
            vec2d uw = ( 1.0 - t ) * uw0 + t * uw1;

            newnode->m_TagUWMap[ tag ] = uw;
        }
    }

    return SplitEdge( e, newnode );
}


void PGMesh::SplitFaceFromDoubleBackNode( PGFace *f, const PGEdge *e, PGNode *n )
{
    vector < PGEdge* > ehull;
    f->GetHullEdges( ehull );

    // Build face from hull to visualize.
    if ( false )
    {
        PGFace *fdummy = AddFace();
        for ( int i = 0; i < ehull.size(); i++ )
        {
            fdummy->AddEdge( ehull[i] );
        }
        fdummy->DumpMatlab();
        RemoveFace( fdummy );
    }

    // Find other node of double-back edge.  Will be used to establish a direction.
    PGNode *nother = e->OtherNode( n );

    vec3d dir = n->m_Pt->m_Pnt - nother->m_Pt->m_Pnt;
    dir.normalize();

    int imindist = -1;
    double mindist = DBL_MAX;
    double tmindist = 0;

    for ( int i = 0; i < ehull.size(); i++ )
    {
        PGEdge* eh = ehull[i];

        // Skip a hull edge parallel to the double-back edge, or either one of no length.
        double s = 0.0;
        double t = 0.0;
        if ( !line_line_intersect( nother->m_Pt->m_Pnt, n->m_Pt->m_Pnt, eh->m_N0->m_Pt->m_Pnt, eh->m_N1->m_Pt->m_Pnt, &s, &t ) )
        {
            continue;
        }

        vec3d p = ( 1.0 - t ) * eh->m_N0->m_Pt->m_Pnt + t * eh->m_N1->m_Pt->m_Pnt;

        double d = dist( n->m_Pt->m_Pnt, p );

        if ( d < mindist && s > 1.0 )
        {
            mindist = d;
            imindist = i;
            tmindist = t;
        }
    }

    if ( imindist >= 0 )
    {
        PGEdge * e2split = ehull[imindist];
        PGNode * n2 = e2split->m_N1;

        PGEdge * enew0 = SplitEdge( e2split, tmindist, e2split->m_N0 );

        PGNode * newnode = enew0->OtherNode( n2 );

        PGEdge * enew = AddEdge( n, newnode );

        SplitFace( f, enew );
    }
}

void PGMesh::SplitLEGeom()
{
    // Make vector copy of list so faces can be removed from list without invalidating active list iterator.
    vector< PGFace* > fVec( m_FaceList.begin(), m_FaceList.end() );

    for ( int i = 0; i < fVec.size(); i++ )
    {
        PGFace *f = fVec[i];

        PGEdge *e = NULL;
        PGNode *n = f->FindDoubleBackNode( e );
        if ( n )
        {
            SplitFaceFromDoubleBackNode( f, e, n );
        }
    }
}

// Do opposite of remove edge merge faces.
void PGMesh::SplitFace( PGFace *f0, PGEdge *e )
{
    PGNode * n0 = e->m_N0;
    PGNode * n1 = e->m_N1;

    vector < PGEdge * > ev( f0->m_EdgeVec.begin(), f0->m_EdgeVec.end() );
    int nev = ev.size();

    // Find n0 split.
    int isplit = -1;
    for ( int i = 0; i < nev; i++ )
    {
        int inext = i + 1;
        if ( inext >= nev )
        {
            inext -= nev;
        }

        if ( ev[i]->ContainsNode( n0 ) && ev[inext]->ContainsNode( n0 ) )
        {
            isplit = inext;
        }
    }

    // Split not found.
    if ( isplit == -1 )
    {
        return;
    }

    // Rotate isplit to be first in ev.
    std::rotate( ev.begin(), ev.begin() + isplit, ev.end() );


    // find n1 split.
    isplit = -1;
    for ( int i = 0; i < nev; i++ )
    {
        int inext = i + 1;
        if ( inext >= nev )
        {
            inext -= nev;
        }

        if ( ev[i]->ContainsNode( n1 ) && ev[inext]->ContainsNode( n1 ) )
        {
            isplit = inext;
        }
    }

    // Split not found.
    if ( isplit == -1 )
    {
        return;
    }

    PGFace *f1 = AddFace();
    f1->m_iQuad = f0->m_iQuad;
    f1->m_Nvec = f0->m_Nvec;
    f1->m_Tag = f0->m_Tag;
    f1->m_jref = f0->m_jref;
    f1->m_kref = f0->m_kref;
    f1->m_FanID = f0->m_FanID;

    // Build two new edge vectors.
    vector < PGEdge * > ev0;
    vector < PGEdge * > ev1;

    for ( int i = 0; i < isplit; i++ )
    {
        ev0.push_back( ev[i] );
    }
    ev0.push_back( e );
    f0->m_EdgeVec.assign( ev0.begin(), ev0.end() );

    for ( int i = isplit; i < nev; i++ )
    {
        ev1.push_back( ev[i] );
        if ( !vector_contains_val( ev0, ev[i] ) )
        {
            ev[i]->RemoveFace( f0 );
        }
        ev[i]->AddConnectFace( f1 );
    }
    ev1.push_back( e );
    f1->m_EdgeVec.assign( ev1.begin(), ev1.end() );

    e->AddConnectFace( f0 );
    e->AddConnectFace( f1 );
}

// Test whether an edge of length l is short relative to its neighbors along an
// intersection curve.  CSG intersection curves pick up sliver edges where the curve
// passes close to a vertex of the underlying structured mesh -- the curve's natural
// segment length is set by the mesh spacing, so a segment much shorter than both of
// its neighbors is a sliver.  Comparing against the shorter neighbor prevents
// cascading collapses where the mesh is legitimately fine.  A negative neighbor
// length indicates no neighbor (end of an open curve).
bool ShortIntersectionEdge( double lprev, double l, double lnext, double lenratio )
{
    double lref = DBL_MAX;
    if ( lprev >= 0 )
    {
        lref = std::min( lref, lprev );
    }
    if ( lnext >= 0 )
    {
        lref = std::min( lref, lnext );
    }

    if ( lref == DBL_MAX ) // Isolated edge, no neighbors to compare against.
    {
        return false;
    }

    return l < lenratio * lref;
}

// Find the nearest surviving chain edge before/after index i, wrapping around for
// closed loops so the loop's start/end edge pair is also checked.  Returns -1 if
// there is no surviving neighbor in that direction.
static int PrevAliveEdge( const vector < bool > &alive, int i, bool closed )
{
    int ne = alive.size();
    if ( closed )
    {
        for ( int k = 1; k < ne; k++ )
        {
            int j = ( i - k + ne ) % ne;
            if ( alive[j] )
            {
                return j;
            }
        }
    }
    else
    {
        for ( int j = i - 1; j >= 0; j-- )
        {
            if ( alive[j] )
            {
                return j;
            }
        }
    }
    return -1;
}

static int NextAliveEdge( const vector < bool > &alive, int i, bool closed )
{
    int ne = alive.size();
    if ( closed )
    {
        for ( int k = 1; k < ne; k++ )
        {
            int j = ( i + k ) % ne;
            if ( alive[j] )
            {
                return j;
            }
        }
    }
    else
    {
        for ( int j = i + 1; j < ne; j++ )
        {
            if ( alive[j] )
            {
                return j;
            }
        }
    }
    return -1;
}

// Collapse edges that are short compared to their neighbors along an intersection
// chain, shortest first, so the result does not depend on where the chain starts.
// Returns the number of edges collapsed.  Housekeeping of the degenerate topology left
// behind by MergeNodes is deferred to the caller -- deleted objects are flagged but not
// dumped, so pointers remain safe to test throughout.  junctions holds every node that
// joined more or fewer than two intersection edges before any collapse.
int PGMesh::CleanIntersectionChain( const vector < PGEdge * > &chain, double lenratio, const set < PGNode * > &junctions )
{
    int ne = chain.size();
    if ( ne < 2 ) // Single edge chain has no neighbors to compare against.
    {
        return 0;
    }

    vector < PGNode* > nodVec;
    GetNodes( chain, nodVec );

    if ( nodVec.size() != ne + 1 ) // Chain walk failed.
    {
        return 0;
    }

    bool closed = ( nodVec.front() == nodVec.back() );

    // Working copies updated as collapses modify the chain.  Edge ie spans
    // nodVec[ie] to nodVec[ie+1].
    vector < PGEdge* > eVec = chain;
    vector < double > len( ne );
    vector < bool > alive( ne, true );

    // An edge between two tags of one part is a subsurface boundary.
    vector < bool > subsurf( ne, false );

    for ( int ie = 0; ie < ne; ie++ )
    {
        len[ie] = dist( nodVec[ie]->m_Pt->m_Pnt, nodVec[ie + 1]->m_Pt->m_Pnt );
        PGEdge *e = chain[ie];
        subsurf[ie] = m_PGMulti->m_TagTable.GetPart( e->m_FaceVec[0]->m_Tag ) == m_PGMulti->m_TagTable.GetPart( e->m_FaceVec[1]->m_Tag );
    }

    int ntotal = 0;
    bool collapsed = true;
    while ( collapsed )
    {
        collapsed = false;

        // Every short edge, shortest relative to its neighbors first.
        vector < pair < double, int > > order;
        for ( int ie = 0; ie < ne; ie++ )
        {
            if ( !alive[ie] )
            {
                continue;
            }

            // An edge deleted by a collapse elsewhere (e.g. merged away through a
            // shared junction) is dead -- do not let its stale length serve as a
            // neighbor reference.
            if ( eVec[ie]->m_DeleteMeFlag )
            {
                alive[ie] = false;
                continue;
            }

            int iprev = PrevAliveEdge( alive, ie, closed );
            int inxt = NextAliveEdge( alive, ie, closed );

            double lprev = -1.0;
            double lnxt = -1.0;
            double lref = DBL_MAX;
            if ( iprev >= 0 )
            {
                lprev = len[iprev];
                lref = std::min( lref, lprev );
            }
            if ( inxt >= 0 )
            {
                lnxt = len[inxt];
                lref = std::min( lref, lnxt );
            }

            if ( ShortIntersectionEdge( lprev, len[ie], lnxt, lenratio ) )
            {
                order.push_back( make_pair( len[ie] / lref, ie ) );
            }
        }
        std::sort( order.begin(), order.end() );

        for ( int io = 0; io < order.size() && !collapsed; io++ )
        {
            int ie = order[io].second;
            int iprev = PrevAliveEdge( alive, ie, closed );
            int inxt = NextAliveEdge( alive, ie, closed );

            PGNode * na = nodVec[ie];
            PGNode * nb = nodVec[ie + 1];

            // A node must be preserved if it terminates an open intersection curve,
            // joins more or fewer than two intersection edges (a junction with
            // another intersection curve), or is a corner of the curve.  A missing
            // neighbor (defensive, should not happen here) reads as a corner.
            vec3d vab = nb->m_Pt->m_Pnt - na->m_Pt->m_Pnt;
            double cosa = -1.0;
            double cosb = -1.0;
            bool asub = subsurf[ie];
            bool bsub = subsurf[ie];
            if ( iprev >= 0 )
            {
                cosa = cos_angle( na->m_Pt->m_Pnt - nodVec[iprev]->m_Pt->m_Pnt, vab );
                asub = asub || subsurf[iprev];
            }
            if ( inxt >= 0 )
            {
                cosb = cos_angle( vab, nodVec[inxt + 1]->m_Pt->m_Pnt - nb->m_Pt->m_Pnt );
                bsub = bsub || subsurf[inxt];
            }

            double cosacorner = cos( CLEAN_CORNER_ANGLE * M_PI / 180.0 );
            if ( asub )
            {
                cosacorner = cos( CLEAN_SUBSURF_CORNER_ANGLE * M_PI / 180.0 );
            }
            double cosbcorner = cos( CLEAN_CORNER_ANGLE * M_PI / 180.0 );
            if ( bsub )
            {
                cosbcorner = cos( CLEAN_SUBSURF_CORNER_ANGLE * M_PI / 180.0 );
            }

            bool afixed = junctions.count( na ) > 0 || cosa < cosacorner;
            bool bfixed = junctions.count( nb ) > 0 || cosb < cosbcorner;
            if ( !closed )
            {
                if ( na == nodVec.front() )
                {
                    afixed = true;
                }
                if ( nb == nodVec.back() )
                {
                    bfixed = true;
                }
            }

            if ( afixed && bfixed ) // Both nodes must survive, can not collapse.
            {
                continue;
            }

            PGNode * nkeep = na;
            PGNode * ngone = nb;
            if ( bfixed )
            {
                nkeep = nb;
                ngone = na;
            }
            else if ( !afixed )
            {
                // Neither node is required.  Keep the one more edges meet at, so a node
                // that only lies on the curve drops out and no mesh line moves.  Between
                // equals, keep the node where the curve turns more sharply -- removing
                // the straighter one changes the geometry least.
                int na_edges = na->m_EdgeVec.size();
                int nb_edges = nb->m_EdgeVec.size();
                if ( na_edges < nb_edges || ( na_edges == nb_edges && cosa > cosb ) )
                {
                    nkeep = nb;
                    ngone = na;
                }
            }

            if ( !CollapseKeepsFaces( nkeep, ngone, eVec[ie] ) )
            {
                continue;
            }

            MergeNodes( nkeep, ngone );
            alive[ie] = false;
            collapsed = true;
            ntotal++;

            for ( int j = 0; j < nodVec.size(); j++ )
            {
                if ( nodVec[j] == ngone )
                {
                    nodVec[j] = nkeep;
                }
            }

            // Refresh the surviving neighbors.  The neighbor on the removed node's
            // side changed length, and was merged into the third edge of any
            // triangle it shared with the collapsed edge -- recover the surviving
            // edge from the updated node chain.
            int sides[2] = { iprev, inxt };
            for ( int is = 0; is < 2; is++ )
            {
                int j = sides[is];
                if ( j >= 0 )
                {
                    eVec[j] = FindEdge( nodVec[j], nodVec[j + 1] );
                    if ( eVec[j] )
                    {
                        len[j] = dist( nodVec[j]->m_Pt->m_Pnt, nodVec[j + 1]->m_Pt->m_Pnt );
                    }
                    else
                    {
                        alive[j] = false;
                    }
                }
            }
        }
    }

    return ntotal;
}

// Normal of a face's loop with node from replaced by node to.
static vec3d LoopNormal( const vector < PGNode* > &loop, const PGNode *from, const PGNode *to )
{
    vec3d n;
    int nn = loop.size();
    for ( int i = 0; i < nn; i++ )
    {
        const PGNode *a = loop[i];
        const PGNode *b = loop[( i + 1 ) % nn];
        if ( a == from )
        {
            a = to;
        }
        if ( b == from )
        {
            b = to;
        }
        n = n + cross( a->m_Pt->m_Pnt, b->m_Pt->m_Pnt );
    }
    return n;
}

// True when merging ngone into nkeep leaves every face a simple loop facing the way it did.
// A face holding both must hold the edge between them, or nkeep would appear in it twice.  A
// face that gains nkeep in ngone's place must not turn over.
bool PGMesh::CollapseKeepsFaces( const PGNode *nkeep, const PGNode *ngone, const PGEdge *e ) const
{
    vector < PGFace* > fvec;
    ngone->GetConnectFaces( fvec );

    for ( int i = 0; i < fvec.size(); i++ )
    {
        if ( fvec[i]->Contains( nkeep ) )
        {
            if ( !fvec[i]->Contains( e ) )
            {
                return false;
            }
        }
        else
        {
            vector < PGNode* > loop;
            fvec[i]->GetNodes( loop );
            // A face whose edges do not form a closed loop is left as it is.
            if ( loop.size() < 2 || loop.front() != loop.back() || vector_contains_val( loop, ( PGNode* ) NULL ) )
            {
                return false;
            }
            loop.pop_back();
            vec3d before = LoopNormal( loop, ngone, ngone );
            vec3d after = LoopNormal( loop, ngone, nkeep );
            if ( dot( before, after ) <= 0.0 )
            {
                return false;
            }
        }
    }
    return true;
}

void PGMesh::CleanIntersections( double lenratio )
{
    vector < vector < PGEdge * > > intersectionVec;
    IdentifyIntersections( intersectionVec );

    // Junctions are found once, before any collapse.  Part way through, a collapsed edge
    // can leave a degenerate face that hides an intersection edge from the count.
    set < PGNode * > junctions;
    PGNodeList::iterator n;
    for ( n = m_NodeList.begin(); n != m_NodeList.end(); ++n )
    {
        int cnt = ( *n )->IntersectionEdgeCount();
        if ( cnt > 0 && cnt != 2 )
        {
            junctions.insert( *n );
        }
    }

    int ncollapse = 0;
    for ( int i = 0; i < intersectionVec.size(); i++ )
    {
        ncollapse += CleanIntersectionChain( intersectionVec[ i ], lenratio, junctions );
    }

    if ( ncollapse > 0 )
    {
        // Collapses leave degenerate topology behind -- a triangle bounded by a
        // collapsed edge becomes a two-edge face with both slots holding the same
        // edge.  Housekeeping is deferred until all chains are processed.
        RemoveDegenEdges();
        RemoveDegenFaces();
    }
}

void PGMesh::MakeManifoldRegions()
{
    m_Regions.clear();

    // Initialize faces as members of no region.
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->m_Region = -1;
    }

    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        // Start new region with un-classified face.
        if ( ( *f )->m_Region == -1 )
        {
            int reg = m_Regions.size();
            m_Regions.push_back( *f );
            (*f)->m_Region = reg;
            (*f)->WalkManifoldRegion();
        }
    }
}

void PGMesh::MakeTriangleRegions()
{
    m_Regions.clear();

    // One region per fan block and tag.  Faces outside every fan are in no region.
    map < pair < int, int >, int > fanregion;

    PGFaceList::iterator fit;
    for ( fit = m_FaceList.begin() ; fit != m_FaceList.end(); ++fit )
    {
        PGFace *f = *fit;
        f->m_Region = -1;
        f->m_RegionDir = -1;

        if ( f->m_FanID >= 0 )
        {
            pair < int, int > key( f->m_FanID, f->m_Tag );
            map < pair < int, int >, int >::iterator it = fanregion.find( key );
            if ( it == fanregion.end() )
            {
                int reg = m_Regions.size();
                m_Regions.push_back( f );
                fanregion[ key ] = reg;
                f->m_Region = reg;
            }
            else
            {
                f->m_Region = it->second;
            }

            // Codes 0 and 1 collapsed a K edge, so the fan runs along K; 2 and 3 run along J.
            if ( f->m_FanID % 4 < 2 )
            {
                f->m_RegionDir = 1;
                f->m_kref_max = std::max( f->m_kref_max, f->m_kref );
                f->m_jref_max = -1;
            }
            else
            {
                f->m_RegionDir = 0;
                f->m_jref_max = std::max( f->m_jref_max, f->m_jref );
                f->m_kref_max = -1;
            }
        }
    }
}

void PGMesh::MakeRegions()
{
    m_Regions.clear();

    // Initialize faces as members of no region.
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->m_Region = -1;
    }

    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        // Start new region with un-classified face.
        if ( ( *f )->m_Region == -1 )
        {
            int reg = m_Regions.size();
            m_Regions.push_back( *f );
            (*f)->m_Region = reg;
            (*f)->WalkRegion();
        }
    }
}

void PGMesh::PrintRegions()
{
    int nreg = m_Regions.size();

    for ( int i = 0; i < nreg; i++ )
    {
        printf( "Region %d\n", i );
        PGFaceList::iterator fit;
        for ( fit = m_FaceList.begin() ; fit != m_FaceList.end(); ++fit )
        {
            if ( ( *fit )->m_Region == i )
            {
                ( *fit )->PrintUWNodes();
                printf( "\n" );
            }
        }
        printf( "\n\n" );
    }
}

void PGMesh::DumpTriDiagnostic( const string & fname ) const
{
    FILE *fp = fopen( fname.c_str(), "w" );
    if ( !fp )
    {
        return;
    }

    fprintf( fp, "tag,jref,kref,region,u0,w0,u1,w1,u2,w2\n" );

    PGFaceList::const_iterator f;
    for ( f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        if ( (*f)->m_EdgeVec.size() != 3 )
        {
            continue;
        }

        int tag = (*f)->m_Tag;

        // Gather nodes from the edge loop.
        vector< PGNode* > nodVec;
        (*f)->GetNodes( nodVec );
        if ( nodVec.size() < 3 )
        {
            continue;
        }

        vec2d uw0, uw1, uw2;
        nodVec[0]->GetUW( tag, uw0 );
        nodVec[1]->GetUW( tag, uw1 );
        nodVec[2]->GetUW( tag, uw2 );

        fprintf( fp, "%d,%d,%d,%d,%.6f,%.6f,%.6f,%.6f,%.6f,%.6f\n",
                 tag,
                 (*f)->m_jref,
                 (*f)->m_kref,
                 (*f)->m_Region,
                 uw0.x(), uw0.y(),
                 uw1.x(), uw1.y(),
                 uw2.x(), uw2.y() );
    }

    fclose( fp );
}

void PGMesh::DumpDiagnostic( const string & fname ) const
{
    FILE *fp = fopen( fname.c_str(), "w" );
    if ( !fp )
    {
        return;
    }

    fprintf( fp, "n_edges,tag,jref,kref,region,region_dir,kref_max,jref_max\n" );

    PGFaceList::const_iterator f;
    for ( f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        fprintf( fp, "%d,%d,%d,%d,%d,%d,%d,%d\n",
                 (int)(*f)->m_EdgeVec.size(),
                 (*f)->m_Tag,
                 (*f)->m_jref,
                 (*f)->m_kref,
                 (*f)->m_Region,
                 (*f)->m_RegionDir,
                 (*f)->m_kref_max,
                 (*f)->m_jref_max );
    }

    fclose( fp );
}

void PGMesh::CullOrphanThinRegions( const double tol )
{
    int nreg = m_Regions.size();
    vector < double > region_area( nreg, 0.0 );

    PGFaceList::iterator fit;
    for ( fit = m_FaceList.begin() ; fit != m_FaceList.end(); ++fit )
    {
        region_area[ ( *fit )->m_Region ] += (*fit)->ComputeArea();
    }

    vector < int > region_thick( nreg );
    vector < int > region_tag( nreg );

    map < int, double > tag_area;
    for ( int i = 0; i < nreg; i++ )
    {
        // Representative face.
        PGFace* f = m_Regions[i];

        region_tag[ i ] = f->m_Tag;
        int part = m_PGMulti->m_TagTable.GetPart( region_tag[ i ] );
        region_thick[ i ] = m_PGMulti->m_TagTable.GetThickThin( part );
        tag_area[ region_tag[ i ] ] += region_area[ i ];
    }

    vector < bool > region_cull( nreg, false );
    for ( int i = 0; i < nreg; i++ )
    {
        if ( !region_thick[i] && region_area[i] < tol * tag_area[ region_tag[i] ] )
        {
            region_cull[i] = true;
        }
    }

    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGFace* > fVec( m_FaceList.begin(), m_FaceList.end() );
    for ( int i = 0; i < fVec.size(); i++ )
    {
        PGFace *f = fVec[ i ];
        if ( region_cull[ f->m_Region ] )
        {
            RemoveFace( f );
        }
    }

    CleanUnused();

    DumpGarbage();
}

void PGMesh::CullMinorRegions()
{
    int nreg = m_Regions.size();
    vector < double > region_area( nreg, 0.0 );

    PGFaceList::iterator fit;
    for ( fit = m_FaceList.begin() ; fit != m_FaceList.end(); ++fit )
    {
        region_area[ ( *fit )->m_Region ] += (*fit)->ComputeArea();
    }

    int max_index = std::distance( region_area.begin(), std::max_element( region_area.begin(), region_area.end() ) );

    printf( "Keeping region %d of %d\n", max_index, nreg );

    vector < bool > region_cull( nreg, false );
    for ( int i = 0; i < nreg; i++ )
    {
        if ( i != max_index )
        {
            region_cull[i] = true;
        }
    }

    int cnt = 0;
    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGFace* > fVec( m_FaceList.begin(), m_FaceList.end() );
    for ( int i = 0; i < fVec.size(); i++ )
    {
        PGFace *f = fVec[ i ];
        if ( region_cull[ f->m_Region ] )
        {
            RemoveFace( f );
            cnt++;
        }
    }

    printf( "Removed %d faces\n", cnt );

    CleanUnused();

    DumpGarbage();
}

void PGMesh::Triangulate()
{
    vector< PGFace* > fVec( m_FaceList.begin(), m_FaceList.end() );

    for ( int iface = 0; iface < fVec.size(); iface++ )
    {
        PGFace *fpoly = fVec[iface];

        if ( fpoly->m_EdgeVec.size() > 3 )
        {
            vector < PGNode * > nodVec;
            fpoly->GetNodesAsTris( nodVec );

            int npt = nodVec.size();
            int ntri = npt / 3;

            if ( ntri == 0 )
            {
                // Triangulation failed.  Keep the polygon face rather than
                // removing it and leaving a hole in the mesh.
                printf( "Triangulation failed for face %d.  Polygon retained.\n", fpoly->m_ID );
                continue;
            }

            for ( int i = 0; i < ntri; i++ )
            {
                int inod = 3 * i;

                PGFace *f = AddFace();

                f->m_Nvec = fpoly->m_Nvec;
                f->m_iQuad = fpoly->m_iQuad;
                f->m_Tag = fpoly->m_Tag;
                f->m_jref = fpoly->m_jref;
                f->m_kref = fpoly->m_kref;
                f->m_FanID = fpoly->m_FanID;

                PGEdge *e1 = AddEdge( nodVec [ inod ], nodVec[ inod + 1 ] );
                PGEdge *e2 = AddEdge( nodVec [ inod + 1 ], nodVec[ inod + 2 ] );
                PGEdge *e3 = AddEdge( nodVec [ inod + 2 ], nodVec[ inod ] );

                e1->AddConnectFace( f );
                e2->AddConnectFace( f );
                e3->AddConnectFace( f );

                f->AddEdge( e1 );
                f->AddEdge( e2 );
                f->AddEdge( e3 );
            }

            RemoveFace( fpoly );
        }
    }
}

void PGMesh::ClearTris()
{
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->ClearTris();
    }
}

void PGMesh::ResetEdgeNumbers()
{
    int iedge = 1; // Start numbering at 1
    PGEdgeList::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        // Assign ID number.
        ( *e )->m_ID = iedge;
        iedge++;
    }
}

void PGMesh::ResetFaceNumbers()
{
    int iface = 1; // Start numbering at 1
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        // Assign ID number.
        ( *f )->m_ID = iface;
        iface++;
    }
}

bool PGMesh::Validate()
{
    bool valid = true;
    for ( PGNodeList::iterator n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
    {
        if ( (*n) &&  !(*n)->Validate() )
        {
            valid = false;
        }
    }

    if ( valid )
    {
        printf( "Nodes are valid.\n" );
    }
    else
    {
        printf( "Nodes are not valid.\n" );
    }

    valid = true;
    for ( PGEdgeList::iterator e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        if ( (*e) &&  !(*e)->Validate() )
        {
            valid = false;
        }
    }

    if ( valid )
    {
        printf( "Edges are valid.\n" );
    }
    else
    {
        printf( "Edges are not valid.\n" );
    }

    valid = true;
    for ( PGFaceList::iterator f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        if ( (*f) &&  !(*f)->Validate() )
        {
            valid = false;
        }
    }

    if ( valid )
    {
        printf( "Faces are valid.\n" );
    }
    else
    {
        printf( "Faces are not valid.\n" );
    }

    return valid;
}

void PGMesh::DumpGarbage()
{
    //==== Delete Flagged PGNodes =====//
    for ( int i = 0 ; i < ( int )m_GarbageNodeVec.size() ; i++ )
    {
        DestroyNode( m_GarbageNodeVec[i] );
    }
    m_GarbageNodeVec.clear();

    //==== Delete Flagged PGEdges =====//
    for ( int i = 0 ; i < ( int )m_GarbageEdgeVec.size() ; i++ )
    {
        DestroyEdge( m_GarbageEdgeVec[i] );
    }
    m_GarbageEdgeVec.clear();

    //==== Delete Flagged PGFaces =====//
    for ( int i = 0 ; i < ( int )m_GarbageFaceVec.size() ; i++ )
    {
        DestroyFace( m_GarbageFaceVec[i] );
    }
    m_GarbageFaceVec.clear();
}

// Two faces may merge only where all they have in common is one unbroken run of edges.  Two
// disks joined along one arc make a disk.  Joined along two runs they ring whatever lies between
// them -- an intersection hole, say -- and joined at a further node they pinch there.
static bool MergeMakesOneLoop( const PGFace *f0, const PGFace *f1, const vector < vector < PGEdge * > > &sharedvec )
{
    if ( sharedvec.size() != 1 )
    {
        return false;
    }

    // Kept from call to call, so it is not allocated for each.
    static vector < PGNode * > runnodes;
    runnodes.clear();
    for ( int i = 0; i < sharedvec[0].size(); i++ )
    {
        runnodes.push_back( sharedvec[0][i]->m_N0 );
        runnodes.push_back( sharedvec[0][i]->m_N1 );
    }

    for ( int i = 0; i < f0->m_EdgeVec.size(); i++ )
    {
        PGEdge *e = f0->m_EdgeVec[i];
        PGNode *ends[2] = { e->m_N0, e->m_N1 };
        for ( int j = 0; j < 2; j++ )
        {
            if ( f1->Contains( ends[j] ) && !vector_contains_val( runnodes, ends[j] ) )
            {
                return false;
            }
        }
    }
    return true;
}

void PGMesh::MergeFaces( bool ( * facemergetest ) ( PGFace *f0, PGFace *f1 ), void ( * facemergeproperties ) ( PGFace *f0, PGFace *f1 )  )
{
    // Make vector copy of list so edges can be removed from list without invalidating active list iterator.
    vector< PGEdge* > eVec( m_EdgeList.begin(), m_EdgeList.end() );

    // Kept from edge to edge, so they are not allocated for each.
    vector < vector < PGEdge * > > sharedvec;
    vector < PGEdge * > onlytwofaces;

    for ( int i = 0; i < eVec.size(); i++ )
    {
        PGEdge* e = eVec[i];

        // Verify removal of (*e) is OK.
        if ( e->m_FaceVec.size() == 2 )
        {
            PGFace *f0 = e->m_FaceVec[0];
            PGFace *f1 = e->m_FaceVec[1];

            if ( facemergetest( f0, f1 ) )
            {
                f0->SharedEdges( f1, sharedvec );

                if ( !MergeMakesOneLoop( f0, f1, sharedvec ) )
                {
                    continue;
                }

                for ( int j = 0; j < sharedvec.size(); j++ )
                {
                    const vector < PGEdge * > &shared = sharedvec[j];

                    // Near thin intersections (particularly wing LE / TE), faces that are
                    // candidates for merging can share some mergable edges -- and other non-mergable
                    // edges.  Down-selecting to only the mergable edges allows RemoveEdgesMergeFaces
                    // to succeed, where previously it would fail to merge anything if any of the edges
                    // in the list were not mergable.
                    onlytwofaces.clear();
                    for ( int k = 0; k < shared.size(); k++ )
                    {
                        if ( shared[k]->m_FaceVec.size() == 2 )
                        {
                            onlytwofaces.push_back( shared[k] );
                        }
                    }

                    if ( onlytwofaces.size() == 1 )
                    {
                        RemoveEdgeMergeFaces( onlytwofaces[0], facemergeproperties );
                    }
                    else
                    {
                        RemoveEdgesMergeFaces( onlytwofaces, facemergeproperties );
                    }
                }
            }
        }
    }

    CleanUnused();

    DumpGarbage();

    ClearTris();

    // Points only -- this mesh stays in the multi even if it is now empty.
    m_PGMulti->CleanUnusedPoints();
    m_PGMulti->DumpGarbage();
}

void PGMesh::Coarsen1()
{
    MergeFaces( &JrefTagMatch, &JrefMergeProps );

    for ( PGFaceList::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        ( *f )->m_jref = ( *f )->m_jref / 2;
        if ( ( *f )->m_jref_max >= 0 )
        {
            ( *f )->m_jref_max = ( *f )->m_jref_max / 2;
        }
    }

    CleanColinearVerts();
    DumpGarbage();
}

void PGMesh::Coarsen2()
{
    MergeFaces( &KrefTagMatch, &KrefMergeProps );

    for ( PGFaceList::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        ( *f )->m_kref = ( *f )->m_kref / 2;
        if ( ( *f )->m_kref_max >= 0 )
        {
            ( *f )->m_kref_max = ( *f )->m_kref_max / 2;
        }
    }

    CleanColinearVerts();
    DumpGarbage();
}

void PGMesh::MergeRegions()
{
    MergeFaces( &RegionMatch, &RegionMergeProps );

    UnmarkSplitRegions();
}

void PGMesh::UnmarkSplitRegions()
{
    // Coarsening takes a region to be one face.  A region left in pieces -- a degenerate face
    // inside the fan, from a row of zero width, blocks a merge -- is coarsened as plain faces.
    map < int, int > nface;
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        if ( ( *f )->m_Region >= 0 )
        {
            nface[ ( *f )->m_Region ]++;
        }
    }
    for ( f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        if ( ( *f )->m_Region >= 0 && nface[ ( *f )->m_Region ] > 1 )
        {
            ( *f )->m_Region = -1;
            ( *f )->m_RegionDir = -1;
            ( *f )->m_jref_max = -1;
            ( *f )->m_kref_max = -1;
        }
    }
}

void PGMesh::PolygonizeMesh()
{
    MergeFaces( &QuadTagMatch, &QuadTagMergeProps );
}

void PGMesh::CleanColinearVerts()
{
    // Make vector copy of list so nodes can be removed from list without invalidating active list iterator.
    vector< PGNode* > nVec( m_NodeList.begin(), m_NodeList.end() );

    int ncolinear = 0;
    for ( int i = 0; i < nVec.size(); i++ )
    {
        PGNode *n = nVec[ i ];

        if ( n->ColinearNode() )
        {
            RemoveNodeMergeEdges( n );
            ncolinear++;
        }
    }

    // printf( "%d colinear verts removed\n", ncolinear );
    CleanUnused();
    DumpGarbage();

    ClearTris();

    // Points only -- this mesh stays in the multi even if it is now empty.
    m_PGMulti->CleanUnusedPoints();
    m_PGMulti->DumpGarbage();
}

// Appends lead, then the values as printf's "%16.10g" would, separated by spaces.
static void AppendG16( string &line, const char* lead, const double* v, int n )
{
    line += lead;
    for ( int i = 0; i < n; i++ )
    {
        if ( i > 0 )
        {
            line += ' ';
        }
        FastFormat::AppendG( line, v[i], 16, 10 );
    }
}

// Writes lead, the values as printf's "%16.10g" would, separated by spaces, then tail, in one write.
static void WriteG16( FILE* fp, const char* lead, const double* v, int n, const char* tail )
{
    // Kept from call to call, so it is not allocated for every line.
    static string line;
    line.clear();
    AppendG16( line, lead, v, n );
    line += tail;
    fwrite( line.data(), 1, line.size(), fp );
}

// Appends " " and the node's uw on tag, scaled, as printf's "%16.10g" would, or " 0.0 0.0" for no node.
static void AppendNodeUW( string &line, const PGNode* n, int tag, double uscale, double wscale )
{
    if ( n )
    {
        vec2d uw;
        n->GetUW( tag, uw );

        double uwv[2] = { uw.x() / uscale, uw.y() / wscale };
        AppendG16( line, " ", uwv, 2 );
    }
    else
    {
        line += " 0.0 0.0";
    }
}

// The text AppendNodeUW makes for a node on a tag, made once and kept at the node's point's m_ID.
struct UWTextCache
{
    vector < const PGNode* > m_Node;
    vector < int > m_Tag;
    vector < int > m_Start;
    vector < int > m_Len;
    string m_Text;
};

static void InitUWTextCache( UWTextCache &cache, int npt )
{
    cache.m_Node.assign( npt, nullptr );
    cache.m_Tag.assign( npt, 0 );
    cache.m_Start.assign( npt, 0 );
    cache.m_Len.assign( npt, 0 );
    cache.m_Text.clear();
}

// As AppendNodeUW, taking the text from cache when this node on this tag has been written before.
static void AppendNodeUWCached( string &line, const PGNode* n, int tag, double uscale, double wscale, UWTextCache &cache )
{
    int id = -1;
    if ( n && n->m_Pt )
    {
        id = n->m_Pt->m_ID;
    }
    if ( id < 0 || id >= ( int )cache.m_Node.size() )
    {
        AppendNodeUW( line, n, tag, uscale, wscale );
        return;
    }

    if ( cache.m_Node[ id ] == n && cache.m_Tag[ id ] == tag )
    {
        line.append( cache.m_Text, cache.m_Start[ id ], cache.m_Len[ id ] );
        return;
    }

    int start = line.size();
    AppendNodeUW( line, n, tag, uscale, wscale );
    cache.m_Node[ id ] = n;
    cache.m_Tag[ id ] = tag;
    cache.m_Start[ id ] = cache.m_Text.size();
    cache.m_Len[ id ] = ( int )line.size() - start;
    cache.m_Text.append( line, start, std::string::npos );
}

// Writes line in one write.
static void WriteLine( FILE* fp, const string &line )
{
    fwrite( line.data(), 1, line.size(), fp );
}

// Adds line to text, writing text out once it passes a megabyte, so lines go out in few writes.
static void AddLine( FILE* fp, string &text, const string &line )
{
    text += line;
    if ( text.size() > ( 1 << 20 ) )
    {
        WriteLine( fp, text );
        text.clear();
    }
}

void PGMesh::WriteVSPGeom( const string & fname )
{
    Matrix4d mat;
    FILE *file_id = nullptr;

    file_id = fopen( fname.c_str(), "w" );
    WriteVSPGeom( file_id, mat );
    fclose( file_id );
}

void PGMesh::WriteVSPGeom( FILE* file_id, const Matrix4d & XFormMat  )
{
    ResetFaceNumbers(); // Not sure if this is required.

    fprintf( file_id, "# vspgeom v3\n" );
    fprintf( file_id, "1\n" );  // Number of meshes.
    fprintf( file_id, "%d %d %d\n", (int)m_NodeList.size(),
                                    (int)m_FaceList.size(),
                                    (int)( m_WingWakeVec.size() + m_BodyWakeVec.size() + m_BodyNodeWakeVec.size() ) );
    WriteVSPGeomPnts( file_id, XFormMat );
    WriteVSPGeomFaces( file_id );
    WriteVSPGeomParts( file_id );
    WriteVSPGeomParents( file_id );
    WriteVSPGeomWakes( file_id );
    WriteVSPGeomAlternateTris( file_id );
    WriteVSPGeomAlternateParts( file_id );
}

void PGMesh::WriteVSPGeomPnts( FILE* file_id, const Matrix4d & XFormMat )
{
    m_PGMulti->ResetPointNumbers();

    //==== Write Out Nodes ====//
    vec3d v;

    PGNodeList::iterator n;
    for ( n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
    {
        // Apply Transformations
        v = XFormMat.xform( ( *n )->m_Pt->m_Pnt );
        WriteG16( file_id, "", v.v, 3, "\n" );
    }
}

// A face's nodes in reverse order, keeping the first node (and its repeat at the end) in place.
static void ReverseFaceNodes( vector < PGNode* > &nodVec )
{
    if ( nodVec.size() > 2 )
    {
        std::reverse( nodVec.begin() + 1, nodVec.end() - 1 );
    }
}

// A face's triangles, each with reversed winding.
static void ReverseTriNodes( vector < PGNode* > &nodVec )
{
    for ( int i = 0; i + 2 < ( int )nodVec.size(); i += 3 )
    {
        std::swap( nodVec[ i + 1 ], nodVec[ i + 2 ] );
    }
}

void PGMesh::WriteVSPGeomFaces( FILE* file_id, bool flipnormal )
{
    fprintf( file_id, "%d\n", (int)m_FaceList.size() );

    //==== Write Out Tris ====//
    int nFaceError = 0;
    PGFaceList::iterator f;
    // Kept from face to face, so they are not allocated for each.
    vector < PGNode* > nodVec;
    string line;
    string text;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        bool faceError = false;
        ( *f )->GetNodes( nodVec );
        if ( flipnormal )
        {
            ReverseFaceNodes( nodVec );
        }

        line.clear();
        if ( nodVec.size() > 0 )
        {
            // index to size-1 because first/last point is repeated.
            int npt = nodVec.size() - 1;

            FastFormat::AppendInt( line, npt );
            for ( int i = 0; i < npt; i++ )
            {
                if ( nodVec[i] )
                {
                    line += ' ';
                    FastFormat::AppendInt( line, nodVec[i]->m_Pt->m_ID + 1 );
                }
                else
                {
                    line += " 1";
                    faceError = true;
                }
            }
            if ( faceError )
            {
                line += "                                          # FACE ERROR";
                nFaceError++;
            }
            line += '\n';
        }
        else
        {
            line += "0                                          # FACE ERROR\n";
            nFaceError++;
        }
        AddLine( file_id, text, line );
    }
    WriteLine( file_id, text );

    if ( nFaceError != 0 )
    {
        printf( "%d Faces have errors.\n", nFaceError );
    }
}

void PGMesh::WriteVSPGeomParts( FILE* file_id, bool flipnormal )
{
    UWTextCache cache;
    InitUWTextCache( cache, m_PGMulti->m_PointList.size() );
    WriteVSPGeomParts( file_id, flipnormal, cache );
}

void PGMesh::WriteVSPGeomParts( FILE* file_id, bool flipnormal, UWTextCache &cache )
{
    //==== Write Component IDs for each Tri =====//
    int tag;

    PGFaceList::iterator f;
    // Kept from face to face, so they are not allocated for each.
    vector < PGNode* > nodVec;
    string line;
    string text;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->GetNodes( nodVec );
        if ( flipnormal )
        {
            ReverseFaceNodes( nodVec );
        }

        // index to size-1 because first/last point is repeated.
        int npt = nodVec.size() - 1;

        tag = ( *f )->m_Tag;
        int part = m_PGMulti->m_TagTable.GetPart( tag );

        double uscale = m_PGMulti->m_TagTable.GetUscale( part );
        double wscale = m_PGMulti->m_TagTable.GetWscale( part );

        line.clear();
        FastFormat::AppendInt( line, part );
        line += ' ';
        FastFormat::AppendInt( line, tag );

        for ( int i = 0; i < npt; i++ )
        {
            AppendNodeUWCached( line, nodVec[i], tag, uscale, wscale, cache );
        }
        line += '\n';
        AddLine( file_id, text, line );
    }
    WriteLine( file_id, text );
}

void PGMesh::WriteVSPGeomEdgeWakes( FILE* file_id, const vector < vector < PGEdge* > > &ewake, const vector < int > &partvec, int wingbodyflag ) const
{
    int nWakeError = 0;
    int nwake = ewake.size();

    for ( int iwake = 0; iwake < nwake; iwake++ )
    {
        vector< PGNode* > nodVec;
        GetNodes( ewake[iwake], nodVec );

        int nwn = nodVec.size();
        fprintf( file_id, "%d %d ", nwn * wingbodyflag, partvec[iwake] );

        int iprt = 0;
        bool wakeError = false;
        for ( int i = 0; i < nwn; i++ )
        {
            if ( nodVec[i] )
            {
                fprintf( file_id, "%d", nodVec[i]->m_Pt->m_ID + 1 );
            }
            else
            {
                fprintf( file_id, "1" );
                wakeError = true;
            }

            if ( i == nwn - 1 )
            {
                if ( wakeError )
                {
                    fprintf( file_id, "                                          # WAKE ERROR" );
                    nWakeError++;
                }
                fprintf( file_id, "\n" );
                iprt = 0;
            }
            else if ( iprt >= 9 )
            {
                fprintf( file_id, "\n" );
                iprt = 0;
            }
            else
            {
                fprintf( file_id, " " );
                iprt++;
            }
        }
    }

    if ( nWakeError != 0 )
    {
        printf( "%d Wakes have errors.\n", nWakeError );
    }
}

void PGMesh::WriteVSPGeomWakes( FILE* file_id ) const
{
    int nwwake = m_WingWakeVec.size();
    int nbwake = m_BodyWakeVec.size();
    int nbpwake = m_BodyNodeWakeVec.size();

    int nwake = nwwake + nbwake + nbpwake;

    fprintf( file_id, "%d\n", nwake );

    WriteVSPGeomEdgeWakes( file_id, m_WingWakeVec, m_WingWakePartVec, 1 );
    WriteVSPGeomEdgeWakes( file_id, m_BodyWakeVec, m_BodyWakePartVec, -1 );

    for ( int iwake = 0; iwake < nbpwake; iwake++ )
    {
        fprintf( file_id, "-1 %d %d\n", m_BodyNodeWakePartVec[iwake], m_BodyNodeWakeVec[iwake]->m_Pt->m_ID + 1 );
    }
}

void PGMesh::WriteVSPGeomAlternateTris( FILE* file_id, bool flipnormal )
{
    //==== Write Out Tris ====//
    PGFaceList::iterator f;
    // Kept from face to face, so they are not allocated for each.
    vector < PGNode* > nodVec;
    string line;
    string text;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->GetNodesAsTris( nodVec );
        if ( flipnormal )
        {
            ReverseTriNodes( nodVec );
        }

        int npt = nodVec.size();

        line.clear();
        FastFormat::AppendInt( line, (*f)->m_ID );
        line += ' ';
        FastFormat::AppendInt( line, npt / 3 );
        for ( int i = 0; i < npt; i++ )
        {
            if ( nodVec[i] && nodVec[i]->m_Pt )
            {
                line += ' ';
                FastFormat::AppendInt( line, nodVec[i]->m_Pt->m_ID + 1 );
            }
            else
            {
                line += " 1";
            }
        }
        line += '\n';
        AddLine( file_id, text, line );
    }
    WriteLine( file_id, text );
}

void PGMesh::WriteVSPGeomAlternateParts( FILE* file_id, bool flipnormal )
{
    UWTextCache cache;
    InitUWTextCache( cache, m_PGMulti->m_PointList.size() );
    WriteVSPGeomAlternateParts( file_id, flipnormal, cache );
}

void PGMesh::WriteVSPGeomAlternateParts( FILE* file_id, bool flipnormal, UWTextCache &cache )
{
    //==== Write Component IDs for each Tri =====//
    int tag;

    PGFaceList::iterator f;
    // Kept from face to face, so they are not allocated for each.
    vector < PGNode* > nodVec;
    string line;
    string text;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->GetNodesAsTris( nodVec );
        if ( flipnormal )
        {
            ReverseTriNodes( nodVec );
        }

        int npt = nodVec.size();

        tag = ( *f )->m_Tag;
        int part = m_PGMulti->m_TagTable.GetPart( tag );

        double uscale = m_PGMulti->m_TagTable.GetUscale( part );
        double wscale = m_PGMulti->m_TagTable.GetWscale( part );

        line.clear();
        FastFormat::AppendInt( line, (*f)->m_ID );
        line += ' ';
        FastFormat::AppendInt( line, part );
        line += ' ';
        FastFormat::AppendInt( line, tag );

        for ( int i = 0; i < npt; i++ )
        {
            AppendNodeUWCached( line, nodVec[i], tag, uscale, wscale, cache );
        }
        line += '\n';
        AddLine( file_id, text, line );
    }
    WriteLine( file_id, text );
}

void PGMesh::WriteVSPGeomParents( FILE* file_id )
{
    PGFaceList::iterator f;
    // Kept from face to face, so it is not allocated for each.
    string line;
    string text;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        line.clear();
        FastFormat::AppendInt( line, (*f)->m_ID );
        line += ' ';
        FastFormat::AppendInt( line, (*f)->m_Parent->m_ID );
        line += '\n';
        AddLine( file_id, text, line );
    }
    WriteLine( file_id, text );
}

void PGMesh::WriteTagFile( FILE* file_id, const vector < int > &parts )
{
    //==== Write Tri IDs for each tag =====//

    int count = 0;
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        int singletag = ( *f )->m_Tag;

        if ( m_PGMulti->m_TagTable.MatchAnyPart( singletag, parts ) )
        {
            count++;
        }
    }
    fprintf( file_id, "%d\n\n", count );

    int iface = 1;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        int singletag = ( *f )->m_Tag;

        if ( m_PGMulti->m_TagTable.MatchAnyPart( singletag, parts ) )
        {
            fprintf( file_id, "%d\n", iface );
        }
        iface++;
    }
    fprintf( file_id, "\n" );
}

void PGMesh::WriteTagFile( FILE* file_id, const int part, const int tag )
{
    //==== Write Tri IDs for each tag =====//

    int count = 0;
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        int singletag = ( *f )->m_Tag;

        if ( m_PGMulti->m_TagTable.MatchPartAndTag( singletag, part, tag ) )
        {
            count++;
        }
    }
    fprintf( file_id, "%d\n\n", count );

    int iface = 1;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        int singletag = ( *f )->m_Tag;

        if ( m_PGMulti->m_TagTable.MatchPartAndTag( singletag, part, tag ) )
        {
            fprintf( file_id, "%d\n", iface );
        }
        iface++;
    }
    fprintf( file_id, "\n" );
}

void PGMesh::WriteSTL( const string& fname )
{
    FILE* fp = fopen( fname.c_str(), "w" );

    if ( !fp )
    {
        return;
    }

    fprintf( fp, "solid\n" );

    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        vector < PGNode* > nodVec;
        ( *f )->GetNodesAsTris( nodVec );

        vec3d norm = (*f)->m_Nvec;

        int ntri = nodVec.size() / 3;
        int inod = 0;
        for ( int i = 0; i < ntri; i++ )
        {
            fprintf( fp, " facet normal  %2.10le %2.10le %2.10le\n",  norm.x(), norm.y(), norm.z() );
            fprintf( fp, "   outer loop\n" );
            for ( int j = 0; j < 3; j++ )
            {
                vec3d v = nodVec[ inod ]->m_Pt->m_Pnt;
                fprintf( fp, "     vertex %2.10le %2.10le %2.10le\n", v.x(), v.y(), v.z() );
                inod++;
            }
            fprintf( fp, "   endloop\n" );
            fprintf( fp, " endfacet\n" );
        }
    }
    fprintf( fp, "endsolid\n" );
    fclose( fp );
}

void PGMesh::WriteTRI( const string& fname )
{
    FILE* fp = fopen( fname.c_str(), "w" );

    if ( !fp )
    {
        return;
    }

    m_PGMulti->ResetPointNumbers();

    fprintf( fp, "%d\n", (int)m_NodeList.size() );

    int ntri = 0;
    PGFaceList::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        vector < PGNode * > nodVec;
        ( *f )->GetNodesAsTris( nodVec );
        ntri += nodVec.size() / 3;
    }

    fprintf( fp, "%d\n", ntri );

    PGNodeList::iterator n;
    for ( n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
    {
        vec3d v = ( *n )->m_Pt->m_Pnt;
        fprintf( fp, "%16.10g %16.10g %16.10g\n", v.x(), v.y(), v.z() );
    }

    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        vector < PGNode* > nodVec;
        ( *f )->GetNodesAsTris( nodVec );

        int nt = nodVec.size() / 3;

        int inod = 0;
        for ( int i = 0; i < nt; i++ )
        {
            fprintf( fp, "%d ", nodVec[ inod ]->m_Pt->m_ID + 1 );
            inod++;
            fprintf( fp, "%d ", nodVec[ inod ]->m_Pt->m_ID + 1 );
            inod++;
            fprintf( fp, "%d\n", nodVec[ inod ]->m_Pt->m_ID + 1 );
            inod++;
        }
    }
    fclose( fp );
}

void PGMesh::BuildFromTMesh( const TMesh* tmi, const MeshTagTable &table )
{
    // The tags the mesh was made with.
    m_PGMulti->SetTagTable( table, vector< TMesh* > { ( TMesh* ) tmi } );

    vector < PGNode* > nod;

    for ( int j = 0; j < tmi->m_NVec.size(); j++ )
    {
        TNode *nj = tmi->m_NVec[j];
        PGPoint *pnt = m_PGMulti->AddPoint( nj->m_Pnt );
        nj->m_ID = nod.size();
        nod.push_back( AddNode( pnt ) );
    }

    for ( int j = 0; j < tmi->m_TVec.size(); j++ )
    {
        TTri *tj = tmi->m_TVec[j];

        if ( !tj->m_SplitVec.empty() )
        {
            for ( int s = 0; s < ( int ) tj->m_SplitVec.size(); s++ )
            {
                TTri *ts = tj->m_SplitVec[ s ];
                if ( !ts->m_IgnoreTriFlag )
                {
                    int tag = m_PGMulti->m_TagTable.GetTag( ts->m_Tags );
                    AddFace( nod[ ts->m_N0->m_ID ],
                             nod[ ts->m_N1->m_ID ],
                             nod[ ts->m_N2->m_ID ],
                             ts->m_N0->m_UWPnt.as_vec2d_xy(),
                             ts->m_N1->m_UWPnt.as_vec2d_xy(),
                             ts->m_N2->m_UWPnt.as_vec2d_xy(),
                             ts->m_Norm,
                             ts->m_iQuad,
                             tag,
                             ts->m_jref,
                             ts->m_kref,
                             ts->m_FanID );
                }
            }
        }
        else
        {
            if ( !tj->m_IgnoreTriFlag )
            {
                int tag = m_PGMulti->m_TagTable.GetTag( tj->m_Tags );
                AddFace( nod[ tj->m_N0->m_ID ],
                         nod[ tj->m_N1->m_ID ],
                         nod[ tj->m_N2->m_ID ],
                         tj->m_N0->m_UWPnt.as_vec2d_xy(),
                         tj->m_N1->m_UWPnt.as_vec2d_xy(),
                         tj->m_N2->m_UWPnt.as_vec2d_xy(),
                         tj->m_Norm,
                         tj->m_iQuad,
                         tag,
                         tj->m_jref,
                         tj->m_kref,
                         tj->m_FanID );
            }
        }
    }

}

void PGMesh::BuildFromTMeshVec( const vector< TMesh* > &tmv, const MeshTagTable &table )
{
    // The tags the mesh was made with.
    m_PGMulti->SetTagTable( table, tmv );

    vector < PGNode* > nod;
    for ( int i = 0; i < tmv.size(); i++ )
    {
        TMesh *tmi = tmv[ i ];

        for ( int j = 0; j < tmi->m_NVec.size(); j++ )
        {
            TNode *nj = tmi->m_NVec[j];
            PGPoint *pnt = m_PGMulti->AddPoint( nj->m_Pnt );
            nj->m_ID = nod.size();
            nod.push_back( AddNode( pnt ) );
        }
    }

    for ( int i = 0; i < tmv.size(); i++ )
    {
        TMesh *tmi = tmv[ i ];

        for ( int j = 0; j < tmi->m_TVec.size(); j++ )
        {
            TTri *tj = tmi->m_TVec[j];

            if ( !tj->m_SplitVec.empty() )
            {
                for ( int s = 0; s < ( int ) tj->m_SplitVec.size(); s++ )
                {
                    TTri *ts = tj->m_SplitVec[ s ];
                    if ( !ts->m_IgnoreTriFlag )
                    {
                        int tag = m_PGMulti->m_TagTable.GetTag( ts->m_Tags );
                        AddFace( nod[ ts->m_N0->m_ID ],
                                 nod[ ts->m_N1->m_ID ],
                                 nod[ ts->m_N2->m_ID ],
                                 ts->m_N0->m_UWPnt.as_vec2d_xy(),
                                 ts->m_N1->m_UWPnt.as_vec2d_xy(),
                                 ts->m_N2->m_UWPnt.as_vec2d_xy(),
                                 ts->m_Norm,
                                 ts->m_iQuad,
                                 tag,
                                 ts->m_jref,
                                 ts->m_kref,
                                 ts->m_FanID );
                    }
                }
            }
            else
            {
                if ( !tj->m_IgnoreTriFlag )
                {
                    int tag = m_PGMulti->m_TagTable.GetTag( tj->m_Tags );
                    AddFace( nod[ tj->m_N0->m_ID ],
                             nod[ tj->m_N1->m_ID ],
                             nod[ tj->m_N2->m_ID ],
                             tj->m_N0->m_UWPnt.as_vec2d_xy(),
                             tj->m_N1->m_UWPnt.as_vec2d_xy(),
                             tj->m_N2->m_UWPnt.as_vec2d_xy(),
                             tj->m_Norm,
                             tj->m_iQuad,
                             tag,
                             tj->m_jref,
                             tj->m_kref,
                             tj->m_FanID );
                }
            }
        }
    }
}

// The triangle a face is made from: its nodes' numbers, the uw at each, and what the face takes
// from it, so the tri can go before the face is made.
struct WeldFace
{
    int m_N[3];
    vec2d m_UW[3];
    int m_Tag;
    int m_IQuad;
    vec3d m_Norm;
    int m_jref;
    int m_kref;
    int m_FanID;
};

// A face from tri t, its corners numbered from n0 on.
static WeldFace MakeWeldFace( PGMulti* pgmulti, const TTri* t, int iquad, int n0, int n1, int n2 )
{
    WeldFace wf;
    wf.m_N[0] = n0;
    wf.m_N[1] = n1;
    wf.m_N[2] = n2;
    wf.m_UW[0] = t->m_N0->m_UWPnt.as_vec2d_xy();
    wf.m_UW[1] = t->m_N1->m_UWPnt.as_vec2d_xy();
    wf.m_UW[2] = t->m_N2->m_UWPnt.as_vec2d_xy();
    wf.m_Tag = pgmulti->m_TagTable.GetTag( t->m_Tags );
    wf.m_IQuad = iquad;
    wf.m_Norm = t->m_Norm;
    wf.m_jref = t->m_jref;
    wf.m_kref = t->m_kref;
    wf.m_FanID = t->m_FanID;
    return wf;
}

// A face from tri t with the nodes it has.
static WeldFace TriWeldFace( PGMulti* pgmulti, const TTri* t, int iquad )
{
    return MakeWeldFace( pgmulti, t, iquad, t->m_N0->m_ID, t->m_N1->m_ID, t->m_N2->m_ID );
}

// A face from tri t with three nodes of its own, at its corners, as CopyFlatten makes it.
static WeldFace FlatWeldFace( PGMulti* pgmulti, const TTri* t, int iquad, const Matrix4d &XFormMat, vector < vec3d > &pnts )
{
    int n0 = ( int )pnts.size();
    pnts.push_back( XFormMat.xform( t->m_N0->m_Pnt ) );
    pnts.push_back( XFormMat.xform( t->m_N1->m_Pnt ) );
    pnts.push_back( XFormMat.xform( t->m_N2->m_Pnt ) );
    return MakeWeldFace( pgmulti, t, iquad, n0, n0 + 1, n0 + 2 );
}

// One entry of a point's own uw map; a point's entries are linked from first[ point ] by m_Next.
struct WeldUW
{
    int m_Tag;
    vec2d m_UW;
    int m_Next;
};

// Sets point n's uw on tag, replacing any it has.
static void SetWeldUW( vector < int > &first, vector < WeldUW > &uws, int n, int tag, const vec2d &uw )
{
    for ( int i = first[ n ]; i >= 0; i = uws[ i ].m_Next )
    {
        if ( uws[ i ].m_Tag == tag )
        {
            uws[ i ].m_UW = uw;
            return;
        }
    }
    WeldUW w;
    w.m_Tag = tag;
    w.m_UW = uw;
    w.m_Next = first[ n ];
    first[ n ] = ( int )uws.size();
    uws.push_back( w );
}

// Adds point n's uw map to node nod's, on the tags nod has none on.
static void AddWeldUW( const vector < int > &first, const vector < WeldUW > &uws, int n, PGNode* nod )
{
    for ( int i = first[ n ]; i >= 0; i = uws[ i ].m_Next )
    {
        nod->m_TagUWMap.emplace( uws[ i ].m_Tag, uws[ i ].m_UW );
    }
}

// When MergeCoincidentNodes merges point n into its group's base: in the order of the points, and
// never for the base itself.
static long long int WeldMergeOrder( const CoincidentPntGroups &groups, int n )
{
    if ( groups.IsBase( n ) )
    {
        return -1;
    }
    return n;
}

// As BuildFromTMeshVec, placing the points by XFormMat, then MergeCoincidentNodes.  The coincident
// points are grouped first, and each group is made one point and one node, which the faces share.
// This mesh and its multi must be empty.  flatten takes the meshes as FlattenTMeshVec would leave
// them.  len is the model length the merge tolerance is relative to.  release deletes the meshes, and
// empties tmv, once the faces have what they need from them.
void PGMesh::BuildMergedFromTMeshVec( vector< TMesh* > &tmv, const MeshTagTable &table, const Matrix4d &XFormMat, bool flatten, double len, bool release )
{
    // The tags the mesh was made with.
    m_PGMulti->SetTagTable( table, tmv );

    // The points, and the faces with their points' numbers.  Flattened, each kept tri, split or
    // not, is a face with points of its own and its unsplit tri's iQuad, as FlattenTMeshVec leaves
    // it; otherwise the points are the meshes' nodes.
    vector < vec3d > pnts;
    vector < WeldFace > faces;
    if ( !flatten )
    {
        for ( int i = 0; i < tmv.size(); i++ )
        {
            TMesh *tmi = tmv[ i ];

            for ( int j = 0; j < tmi->m_NVec.size(); j++ )
            {
                TNode *nj = tmi->m_NVec[j];
                nj->m_ID = pnts.size();
                pnts.push_back( XFormMat.xform( nj->m_Pnt ) );
            }
        }
    }
    for ( int i = 0; i < tmv.size(); i++ )
    {
        TMesh *tmi = tmv[ i ];

        for ( int j = 0; j < tmi->m_TVec.size(); j++ )
        {
            TTri *tj = tmi->m_TVec[j];

            if ( !tj->m_SplitVec.empty() )
            {
                for ( int s = 0; s < ( int ) tj->m_SplitVec.size(); s++ )
                {
                    TTri *ts = tj->m_SplitVec[ s ];
                    if ( !ts->m_IgnoreTriFlag )
                    {
                        if ( flatten )
                        {
                            faces.push_back( FlatWeldFace( m_PGMulti, ts, tj->m_iQuad, XFormMat, pnts ) );
                        }
                        else
                        {
                            faces.push_back( TriWeldFace( m_PGMulti, ts, ts->m_iQuad ) );
                        }
                    }
                }
            }
            else
            {
                if ( !tj->m_IgnoreTriFlag )
                {
                    if ( flatten )
                    {
                        faces.push_back( FlatWeldFace( m_PGMulti, tj, tj->m_iQuad, XFormMat, pnts ) );
                    }
                    else
                    {
                        faces.push_back( TriWeldFace( m_PGMulti, tj, tj->m_iQuad ) );
                    }
                }
            }
        }
    }

    if ( release )
    {
        DeleteTMeshVec( tmv );
    }

    int npnt = ( int )pnts.size();
    int nface = ( int )faces.size();

    // Nodes closer than this fraction of the model size are one node.
    double tol = 5.5e-7 * len;

    // Cells sixteen tolerances wide: the points lie much farther apart, so few searches cross a wall.
    CoincidentPntGroups groups;
    GroupCoincidentPnts( pnts, tol, 16.0 * tol, groups );

    // Each point's own uw map: the uw of the last face to set each tag on it.  A face whose
    // corners are all in one group adds no edges, but sets the uw of its corners too.
    vector < int > uwfirst( npnt, -1 );
    vector < WeldUW > uws;
    uws.reserve( npnt );
    vector < bool > used( groups.m_NumGroups, false );
    for ( int f = 0; f < nface; f++ )
    {
        const WeldFace &wf = faces[ f ];
        for ( int c = 0; c < 3; c++ )
        {
            SetWeldUW( uwfirst, uws, wf.m_N[ c ], wf.m_Tag, wf.m_UW[ c ] );
        }

        long long int g0 = groups.m_Group[ wf.m_N[ 0 ] ];
        long long int g1 = groups.m_Group[ wf.m_N[ 1 ] ];
        long long int g2 = groups.m_Group[ wf.m_N[ 2 ] ];
        if ( g0 != g1 || g1 != g2 )
        {
            used[ g0 ] = true;
            used[ g1 ] = true;
            used[ g2 ] = true;
        }
    }

    // A point and a node for each group a face uses, at its base point, in the order of the bases.
    vector < PGNode* > gnod( groups.m_NumGroups, nullptr );
    for ( int n = 0; n < npnt; n++ )
    {
        long long int g = groups.m_Group[ n ];
        if ( groups.IsBase( n ) && used[ g ] )
        {
            gnod[ g ] = AddNode( m_PGMulti->AddPoint( pnts[ n ] ) );
        }
    }

    // A group node's uw map is its base point's, then each other point's in turn on the tags the
    // map has none on yet.
    for ( int n = 0; n < npnt; n++ )
    {
        PGNode *nod = gnod[ groups.m_Group[ n ] ];
        if ( nod && groups.IsBase( n ) )
        {
            AddWeldUW( uwfirst, uws, n, nod );
        }
    }
    for ( int n = 0; n < npnt; n++ )
    {
        PGNode *nod = gnod[ groups.m_Group[ n ] ];
        if ( nod && !groups.IsBase( n ) )
        {
            AddWeldUW( uwfirst, uws, n, nod );
        }
    }

    // The faces on the group nodes.  A side whose ends are in one group has no edge; a face with
    // two corners in one group keeps its other two sides, both the one edge between the groups.
    // An edge runs the way of the side between its two groups that MergeCoincidentNodes keeps: the
    // side whose later end to be merged is merged first, then whose earlier end is.  An edge's m_ID
    // is its place in sidelate and sideearly.
    vector < long long int > sidelate;
    vector < long long int > sideearly;
    sidelate.reserve( 3 * nface );
    sideearly.reserve( 3 * nface );
    for ( int f = 0; f < nface; f++ )
    {
        const WeldFace &wf = faces[ f ];
        PGNode *nod[3];
        for ( int c = 0; c < 3; c++ )
        {
            nod[ c ] = gnod[ groups.m_Group[ wf.m_N[ c ] ] ];
        }

        if ( nod[0] == nod[1] && nod[1] == nod[2] )
        {
            continue;
        }

        PGFace *fp = AddFace();
        fp->m_Nvec = wf.m_Norm;
        fp->m_iQuad = wf.m_IQuad;
        fp->m_Tag = wf.m_Tag;
        fp->m_jref = wf.m_jref;
        fp->m_kref = wf.m_kref;
        fp->m_FanID = wf.m_FanID;

        for ( int c = 0; c < 3; c++ )
        {
            PGNode *na = nod[ c ];
            PGNode *nb = nod[ ( c + 1 ) % 3 ];
            if ( na != nb )
            {
                long long int t0 = WeldMergeOrder( groups, wf.m_N[ c ] );
                long long int t1 = WeldMergeOrder( groups, wf.m_N[ ( c + 1 ) % 3 ] );
                long long int late = std::max( t0, t1 );
                long long int early = std::min( t0, t1 );

                PGEdge *e = FindEdge( na, nb );
                if ( !e )
                {
                    e = AddEdge( na, nb );
                    e->m_ID = ( int )sidelate.size();
                    sidelate.push_back( late );
                    sideearly.push_back( early );
                }
                else if ( late < sidelate[ e->m_ID ] || ( late == sidelate[ e->m_ID ] && early < sideearly[ e->m_ID ] ) )
                {
                    e->m_N0 = na;
                    e->m_N1 = nb;
                    sidelate[ e->m_ID ] = late;
                    sideearly[ e->m_ID ] = early;
                }
                e->AddConnectFace( fp );
                fp->AddEdge( e );
            }
        }
    }
}

// Copies pgm into this, but re-using all of the basic points at the bottom level.
void PGMesh::BuildFromPGMesh( const PGMesh* pgm )
{
    // The tags the mesh was made with.
    m_PGMulti->m_TagTable = pgm->m_PGMulti->m_TagTable;

    vector < PGNode * > nods;
    nods.reserve( pgm->m_PGMulti->m_PointList.size() );
    int ipt = 0; // Number all points starting at zero.  Copy to corresponding vector.
    PGNodeList::const_iterator n;
    for ( n = pgm->m_NodeList.begin() ; n != pgm->m_NodeList.end(); ++n )
    {
        PGPoint *p = (*n)->m_Pt;
        PGNode *nnew = AddNode( p );
        nnew->m_TagUWMap = (*n)->m_TagUWMap;
        nods.push_back( nnew );
        p->m_ID = ipt;
        ipt++;
    }

    vector < PGEdge * > edgs;
    edgs.reserve( pgm->m_EdgeList.size() );
    int ie = 0;
    PGEdgeList::const_iterator e;
    for ( e = pgm->m_EdgeList.begin() ; e != pgm->m_EdgeList.end(); ++e )
    {
        edgs.push_back( AddEdge( nods[ (*e)->m_N0->m_Pt->m_ID ], nods[ (*e)->m_N1->m_Pt->m_ID ] ) );
        (*e)->m_ID = ie;
        ie++;
    }

    PGFaceList::const_iterator f;
    for ( f = pgm->m_FaceList.begin(); f != pgm->m_FaceList.end(); ++f )
    {
        PGFace *fnew = AddFace();

        fnew->m_Nvec = (*f)->m_Nvec;
        fnew->m_iQuad = (*f)->m_iQuad;
        fnew->m_Tag = (*f)->m_Tag;
        fnew->m_jref = (*f)->m_jref;
        fnew->m_kref = (*f)->m_kref;
        fnew->m_FanID = (*f)->m_FanID;
        fnew->m_Region = (*f)->m_Region;
        fnew->m_RegionDir = (*f)->m_RegionDir;
        fnew->m_kref_max = (*f)->m_kref_max;
        fnew->m_jref_max = (*f)->m_jref_max;
        fnew->m_ChildVec.push_back( (*f) );

        fnew->m_EdgeVec.reserve( (*f)->m_EdgeVec.size() );
        SmallVec< PGEdge *, 6 >::iterator ei;
        for( ei = (*f)->m_EdgeVec.begin(); ei != (*f)->m_EdgeVec.end(); ++ei )
        {
            PGEdge *eadd = edgs[ (*ei)->m_ID ];
            fnew->AddEdge( eadd );
            eadd->AddConnectFace( fnew );
        }
    }

    CleanUnused();
}

PGNode* FindEndNode( const vector < PGEdge* > & eVec )
{
    if ( eVec.empty() )
    {
        return nullptr;
    }

    if ( eVec.size() == 1 )
    {
        if ( eVec[0] )
        {
            return eVec[0]->m_N0;
        }
        return nullptr;
    }

    PGEdge* e0 = eVec[0];
    PGEdge* e1 = eVec[1];

    if ( !e0 || !e1 )
    {
        return nullptr;
    }

    if ( e1->ContainsNode( e0->m_N0 ) )
    {
        return e0->m_N1;
    }

    return e0->m_N0;
}

void GetNodes( const vector < PGEdge* > & eVec, vector< PGNode* > & nodVec )
{
    nodVec.clear();
    PGNode *nprev = FindEndNode( eVec );

    if ( !nprev )
    {
        printf( "No prev node.\n" );
        return;
    }

    nodVec.push_back( nprev );

    for ( int i = 0 ; i < ( int )eVec.size() ; i++ )
    {
        PGEdge *e = eVec[i];

        if ( e )
        {
            PGNode *nnext = e->OtherNode( nprev );

            if ( nnext )
            {
                nodVec.push_back( nnext );
            }
            else
            {
                printf( "No next node.\n" );
            }

            nprev = nnext;
        }
        else
        {
            printf( "Invalid node.\n" );
        }
    }
}

//////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////

PGMulti::PGMulti() : m_PointList( PGListAlloc < PGPoint* > ( &m_ListPool ) ), m_PointPool( sizeof( PGPoint ) )
{
    AddMesh();
    m_ActiveMesh = 0;
}

PGMulti::~PGMulti()
{
    DumpGarbage();
    Clear();
}

void PGMulti::Clear()
{
    vector< PGMesh* >::iterator m;
    for ( m = m_MeshVec.begin() ; m != m_MeshVec.end(); ++m )
    {
        delete ( *m );
    }

    m_MeshVec.clear();

    PGPointList::iterator p;
    for ( p = m_PointList.begin() ; p != m_PointList.end(); ++p )
    {
        DestroyPoint( *p );
    }

    m_PointList.clear();
}

void PGMulti::CleanUnused()
{
    // Copy vector to vector because removal from vector will corrupt vector in-use.
    vector< PGMesh* > mVec( m_MeshVec.begin(), m_MeshVec.end() );
    for ( int i = 0; i < mVec.size(); i++ )
    {
        PGMesh *m = mVec[ i ];
        if ( m->m_FaceList.empty() )
        {
            RemoveMesh( m );
        }
    }

    CleanUnusedPoints();
}

void PGMulti::CleanUnusedPoints()
{
    // Each removal erases only the point removed, so the list is walked as it is, stepping
    // past a point before it is removed.
    PGPointList::iterator p = m_PointList.begin();
    while ( p != m_PointList.end() )
    {
        PGPoint *pc = *p;
        ++p;
        if ( pc->m_NodeVec.empty() )
        {
            RemovePoint( pc );
        }
    }
}

void PGMulti::DestroyPoint( PGPoint* p )
{
    p->~PGPoint();
    m_PointPool.Free( p );
}

PGMesh* PGMulti::AddMesh()
{
    PGMesh *m = new PGMesh( this );
    m_MeshVec.push_back( m );
    return m;
}

void PGMulti::RemoveMesh( PGMesh* m )
{
    m_GarbageMeshVec.push_back( m );
    vector_remove_val( m_MeshVec, m );

    m->m_DeleteMeFlag = true;
}


PGPoint* PGMulti::AddPoint( const vec3d& p )
{
    PGPoint *pptr = new ( AllocPoint() ) PGPoint( p );
    m_PointList.push_back( pptr );
    pptr->m_List_it = --m_PointList.end();
    return pptr;
}

void PGMulti::RemovePoint( PGPoint* pptr )
{
    for ( int i = 0; i < pptr->m_NodeVec.size(); i++ )
    {
        pptr->NodeForgetPoint( pptr->m_NodeVec[i] );
    }
    pptr->m_NodeVec.clear();

    m_GarbagePointVec.push_back( pptr );
    m_PointList.erase( pptr->m_List_it );

    pptr->m_DeleteMeFlag = true;
}

void PGMulti::DumpGarbage()
{
    //==== Delete Flagged PGMesh =====//
    for ( int i = 0 ; i < ( int )m_GarbageMeshVec.size() ; i++ )
    {
        delete m_GarbageMeshVec[i];
    }
    m_GarbageMeshVec.clear();

    //==== Delete Flagged PGPoint =====//
    for ( int i = 0 ; i < ( int )m_GarbagePointVec.size() ; i++ )
    {
        DestroyPoint( m_GarbagePointVec[i] );
    }
    m_GarbagePointVec.clear();
}

PGMesh* PGMulti::GetActiveMesh() const
{
    // The index can outlast the meshes: an NGon mesh read from a file saved without them reloads
    // its active level, but not the levels themselves.
    int i = std::min( std::max( m_ActiveMesh, 0 ), ( int ) m_MeshVec.size() - 1 );
    return m_MeshVec[ i ];
}

bool PGMulti::Check()
{
    PGPointList::iterator p;
    for ( p = m_PointList.begin() ; p != m_PointList.end(); ++p )
    {
        if ( !( *p )->Check() )
        {
            return false;
        }
    }

    return true;
}

void PGMulti::ResetPointNumbers()
{
    int inode = 0; // Start numbering at 0
    PGPointList::iterator p;
    for ( p = m_PointList.begin() ; p != m_PointList.end(); ++p )
    {
        // Assign ID number.
        ( *p )->m_ID = inode;
        inode++;
    }
}

/*
# vspgeom v3                                  // Header marking file version number -- added with v2.
nmesh                                         // Number of meshes in multi-mesh file
nnode1 nface1 nwake1                          // Number of nodes, faces, and wakes in coarsest mesh
nnode2 nface2 nwake2                          // Number of nodes, faces, and wakes
...
nnodenmesh nfacenmesh nwakenmesh              // Number of nodes, faces, and wakes in finest mesh
x1 y1 z1                                      // Nodal position across all meshes, nodes used in coarsest mesh written first, then additional nodes used by each refined mesh in order.
x2 y2 z2
...
xnnodenmesh ynnodenmesh znnodenmesh           // Last node
                                              // The remainder of the file is repeated for each mesh, coarsest first.
nfacei                                           // Number of faces in mesh_i
n1 i11 i12 i13...i1n                             // Number of points, index 1, 2, ... n for each face, right hand rule ordering for normals facing out.
n2 i21 i22 i23...i2n
...
nnfacei in1 in2... inn                           // Last polygon face in mesh_i
p1 t1 u11 v11 u12 v12...u1n v1n                  // Part number then tag number for face 1 followed by parametric UV coordinate -- multi-valued nodal data
p2 t2 u21 v21 u22 v22...u2n v2n
...
pnfacei tnfacei un1 vn2...unn vnn                // Last part then tag and UV coordinate
f1 iparent1                                      // Face index and parent face index.  Parent is the corresponding face in the immediately coarser mesh.
f2 iparent2                                      // For single-mesh files and coarsest mesh, a face's parent is itself.
...
fnfacei iparentnfacei
nwakei                                           // Number of wakes
n1 p1 i11 i12 i13 i14...i1n                      // Number of points in wake line, part number of component hosting wake, wake node indices in chain-order.  Typically line wrapped at ten indices per line.
n2 p2 i21 i22 i13 i24...i2n                      // Number of points is positive for wing wakes and negative for body wakes.
...
nnwakei pnwakei in1 in2 in3 in4...inn            // Last wake line
f1 n1 i11 i12 i13...i1n                          // Alternate triangulation of faces.
f2 n2 i21 i22 i23...i2n                          // Face number, number of triangles, node-list of triangles for face
...
nfacei nn in1 in2 in3...inn                      // Last alternate triangulation line
f1 p1 t1 u11 v11 u12 v12...u1n v1n               // Face number then part number then tag number for alternate tri's for face 1 followed by parametric UV coordinate -- multi-valued nodal data
f2 p2 t2 u21 v21 u22 v22...u2n v2n
...
fnalt pnalt tnalt un1 vn2...unn vnn              // Last face then part then tag and UV coordinate
                                              // Loop to next mesh
*/

void PGTagFaceWriter::WritePartTag( FILE* file_id, int part, int tag )
{
    // Iterate through meshes coarse to fine.
    for ( int imesh = m_PGMulti.m_MeshVec.size() - 1; imesh >= 0; imesh-- )
    {
        m_PGMulti.m_MeshVec[imesh]->WriteTagFile( file_id, part, tag );
    }
}

void PGTagFaceWriter::WriteParts( FILE* file_id, const vector < int > &parts )
{
    // Iterate through meshes coarse to fine.
    for ( int imesh = m_PGMulti.m_MeshVec.size() - 1; imesh >= 0; imesh-- )
    {
        m_PGMulti.m_MeshVec[imesh]->WriteTagFile( file_id, parts );
    }
}

void PGMulti::WriteVSPGeom( FILE* file_id, const Matrix4d & XFormMat, bool flipnormal )
{
    fprintf( file_id, "# vspgeom v3\n" );

    fprintf( file_id, "%d\n", (int)m_MeshVec.size() );
    for ( int imesh = m_MeshVec.size() - 1; imesh >= 0; imesh-- )
    {
        PGMesh *pgm = m_MeshVec[imesh];
        fprintf( file_id, "%d %d %d\n", (int)pgm->m_NodeList.size(),
                                        (int)pgm->m_FaceList.size(),
                                        (int)( pgm->m_WingWakeVec.size() + pgm->m_BodyWakeVec.size() + pgm->m_BodyNodeWakeVec.size() ) );
    }

    WriteVSPGeomPnts( file_id, XFormMat );

    // Iterate through meshes coarse to fine.
    for ( int imesh = m_MeshVec.size() - 1; imesh >= 0; imesh-- )
    {
        PGMesh *pgm = m_MeshVec[imesh];

        UWTextCache cache;
        InitUWTextCache( cache, m_PointList.size() );

        pgm->WriteVSPGeomFaces( file_id, flipnormal );
        pgm->WriteVSPGeomParts( file_id, flipnormal, cache );
        pgm->WriteVSPGeomParents( file_id );
        pgm->WriteVSPGeomWakes( file_id );
        pgm->WriteVSPGeomAlternateTris( file_id, flipnormal );
        pgm->WriteVSPGeomAlternateParts( file_id, flipnormal, cache );

    }
}

void PGMulti::WriteVSPGeomPnts( FILE* file_id, const Matrix4d & XFormMat )
{
    // Set point ID to -1 to mark as un-written.
    for ( PGPointList::iterator p = m_PointList.begin() ; p != m_PointList.end(); ++p )
    {
        ( *p )->m_ID = -1;
    }

    // Number of nodes in finest mesh, total nodes to be written out.
    int ntot = m_MeshVec[0]->m_NodeList.size();

    // fprintf( file_id, "%d\n", ntot );

    int ipoint = 0;
    // Kept from point to point, so they are not allocated for each.
    string line;
    string text;
    // Iterate through meshes coarse to fine.
    for ( int imesh = m_MeshVec.size() - 1; imesh >= 0; imesh-- )
    {
        PGMesh *pgm = m_MeshVec[imesh];

        pgm->ResetFaceNumbers();

        for ( PGNodeList::iterator n = pgm->m_NodeList.begin(); n != pgm->m_NodeList.end(); ++n )
        {
            if ( (*n)->m_Pt->m_ID < 0 )
            {
                (*n)->m_Pt->m_ID = ipoint;
                // Apply Transformations
                vec3d v = XFormMat.xform( ( *n )->m_Pt->m_Pnt );
                line.clear();
                AppendG16( line, "", v.v, 3 );
                line += '\n';
                AddLine( file_id, text, line );
                ipoint++;
            }
        }
    }
    WriteLine( file_id, text );
}

vector< int > PGMulti::GetTagVec( const int &tin ) const
{
    vector < int > ret = m_TagTable.GetTagKey( tin );
    if ( ret.size() == 1 && ret[0] == -1 )
    {
        printf( "Error in PGMesh::GetTagVec.  Out of range %d.\n", tin );
    }
    return ret;
}

// A copy of table, numbering every tag combination the kept triangles of tmv carry.  A table
// that does not hold them all -- an empty one, for a mesh that was never tagged -- has them added.
// Ignored triangles make no faces, so their combinations are left out.
void PGMulti::SetTagTable( const MeshTagTable &table, const vector< TMesh* > &tmv )
{
    m_TagTable = table;

    bool covered = true;
    for ( int i = 0; i < ( int )tmv.size(); i++ )
    {
        for ( int j = 0; j < ( int )tmv[i]->m_TVec.size(); j++ )
        {
            const TTri *tj = tmv[i]->m_TVec[j];
            for ( int s = 0; s < ( int ) tj->m_SplitVec.size(); s++ )
            {
                if ( !tj->m_SplitVec[s]->m_IgnoreTriFlag && m_TagTable.GetTag( tj->m_SplitVec[s]->m_Tags ) == -1 )
                {
                    m_TagTable.AddCombo( tj->m_SplitVec[s]->m_Tags );
                    covered = false;
                }
            }
            if ( tj->m_SplitVec.empty() && !tj->m_IgnoreTriFlag && m_TagTable.GetTag( tj->m_Tags ) == -1 )
            {
                m_TagTable.AddCombo( tj->m_Tags );
                covered = false;
            }
        }
    }

    if ( !covered )
    {
        m_TagTable.BuildSingleTagMap();
    }
}

//==== Save and load ====//

namespace
{

// A vector of index lists, as a count per list and the lists end to end.
void EncodeIndexLists( xmlNodePtr node, const char * count_name, const char * index_name, const vector < vector < int > > &lists )
{
    vector < int > counts;
    vector < int > indices;
    counts.reserve( lists.size() );
    for ( int i = 0; i < ( int )lists.size(); i++ )
    {
        counts.push_back( ( int )lists[i].size() );
        indices.insert( indices.end(), lists[i].begin(), lists[i].end() );
    }
    XmlUtil::AddVectorIntNode( node, count_name, counts );
    XmlUtil::AddVectorIntNode( node, index_name, indices );
}

// The lists, or false when the counts do not fit the indices.
bool DecodeIndexLists( xmlNodePtr node, const char * count_name, const char * index_name, vector < vector < int > > &lists )
{
    vector < int > counts = XmlUtil::ExtractVectorIntNode( node, count_name );
    vector < int > indices = XmlUtil::ExtractVectorIntNode( node, index_name );

    lists.clear();
    lists.reserve( counts.size() );
    int k = 0;
    for ( int i = 0; i < ( int )counts.size(); i++ )
    {
        if ( counts[i] < 0 || k + counts[i] > ( int )indices.size() )
        {
            return false;
        }
        lists.push_back( vector < int >( indices.begin() + k, indices.begin() + k + counts[i] ) );
        k += counts[i];
    }
    return k == ( int )indices.size();
}

// Whether every index in lists is in [0, n).
bool IndicesBelow( const vector < vector < int > > &lists, int n )
{
    for ( int i = 0; i < ( int )lists.size(); i++ )
    {
        for ( int j = 0; j < ( int )lists[i].size(); j++ )
        {
            if ( lists[i][j] < 0 || lists[i][j] >= n )
            {
                return false;
            }
        }
    }
    return true;
}

// Numbers the points as the VSPGEOM writer does -- the coarsest level's, in the order of its
// nodes, then those each finer level adds -- and lists them in that order.  A point no node
// uses is numbered -1.
vector < PGPoint* > NumberPoints( const PGMulti* pgmulti )
{
    PGPointList::const_iterator p;
    for ( p = pgmulti->m_PointList.begin(); p != pgmulti->m_PointList.end(); ++p )
    {
        ( *p )->m_ID = -1;
    }

    vector < PGPoint* > pvec;
    for ( int im = ( int )pgmulti->m_MeshVec.size() - 1; im >= 0; im-- )
    {
        const PGMesh* m = pgmulti->m_MeshVec[ im ];
        PGNodeList::const_iterator n;
        for ( n = m->m_NodeList.begin(); n != m->m_NodeList.end(); ++n )
        {
            PGPoint* pt = ( *n )->m_Pt;
            if ( pt && pt->m_ID < 0 )
            {
                pt->m_ID = ( int )pvec.size();
                pvec.push_back( pt );
            }
        }
    }
    return pvec;
}

// One level: each face's corners by point number, its tag, and the face over it in the next
// coarser level, -1 for none.
xmlNodePtr EncodePGMesh( xmlNodePtr node, const PGMesh* m, const PGMesh* coarser )
{
    xmlNodePtr mesh_node = xmlNewChild( node, nullptr, BAD_CAST "PGMesh", nullptr );

    std::unordered_map < const PGFace*, int > coarse_index;
    if ( coarser )
    {
        int i = 0;
        PGFaceList::const_iterator f;
        for ( f = coarser->m_FaceList.begin(); f != coarser->m_FaceList.end(); ++f )
        {
            coarse_index[ *f ] = i;
            i++;
        }
    }

    vector < vector < int > > loops;
    vector < int > tags;
    vector < int > parents;
    loops.reserve( m->m_FaceList.size() );
    tags.reserve( m->m_FaceList.size() );
    parents.reserve( m->m_FaceList.size() );

    vector < PGNode* > nodVec;
    PGFaceList::const_iterator f;
    for ( f = m->m_FaceList.begin(); f != m->m_FaceList.end(); ++f )
    {
        ( *f )->GetNodes( nodVec );

        // The first node is repeated at the end.  A face whose edges do not make a loop has
        // gaps in it, which are left out.
        vector < int > loop;
        for ( int i = 0; i + 1 < ( int )nodVec.size(); i++ )
        {
            if ( nodVec[i] && nodVec[i]->m_Pt && nodVec[i]->m_Pt->m_ID >= 0 )
            {
                loop.push_back( nodVec[i]->m_Pt->m_ID );
            }
        }
        loops.push_back( loop );
        tags.push_back( ( *f )->m_Tag );

        int parent = -1;
        const PGFace* fp = ( *f )->m_Parent;
        if ( fp && fp != *f )
        {
            std::unordered_map < const PGFace*, int >::const_iterator it = coarse_index.find( fp );
            if ( it != coarse_index.end() )
            {
                parent = it->second;
            }
        }
        parents.push_back( parent );
    }

    EncodeIndexLists( mesh_node, "FaceNumNode", "FaceNode", loops );
    XmlUtil::AddVectorIntNode( mesh_node, "FaceTag", tags );
    XmlUtil::AddVectorIntNode( mesh_node, "FaceParent", parents );
    return mesh_node;
}

// The U and W of each node a level's faces use, per tag, nodes in order of their points.  The
// nodes are those EncodePGMesh saves: each face's but the last, which repeats the first.
void EncodeNodeUW( xmlNodePtr mesh_node, const PGMesh* m, int npt )
{
    vector < const PGNode* > nodes( npt, nullptr );
    vector < PGNode* > nodVec;
    PGFaceList::const_iterator f;
    for ( f = m->m_FaceList.begin(); f != m->m_FaceList.end(); ++f )
    {
        ( *f )->GetNodes( nodVec );
        for ( int i = 0; i + 1 < ( int )nodVec.size(); i++ )
        {
            if ( nodVec[i] && nodVec[i]->m_Pt && nodVec[i]->m_Pt->m_ID >= 0 )
            {
                nodes[ nodVec[i]->m_Pt->m_ID ] = nodVec[i];
            }
        }
    }

    vector < vector < int > > node_tags;
    vector < double > node_uw;
    for ( int i = 0; i < npt; i++ )
    {
        if ( !nodes[i] )
        {
            continue;
        }
        vector < int > tags;
        nodes[i]->GetTags( tags );
        std::sort( tags.begin(), tags.end() );
        for ( int j = 0; j < ( int )tags.size(); j++ )
        {
            vec2d uw;
            nodes[i]->GetUW( tags[j], uw );
            node_uw.push_back( uw.x() );
            node_uw.push_back( uw.y() );
        }
        node_tags.push_back( tags );
    }
    EncodeIndexLists( mesh_node, "NodeNumUW", "NodeUWTag", node_tags );
    XmlUtil::AddVectorDoubleNode( mesh_node, "NodeUW", node_uw );
}

// One level's faces as EncodePGMesh saved them: each face's corners by point, its tag and its
// parent.  False when they do not hang together.
bool DecodeFaces( xmlNodePtr mesh_node, int npt, vector < vector < int > > &loops, vector < int > &tags,
                  vector < int > &parents )
{
    if ( !DecodeIndexLists( mesh_node, "FaceNumNode", "FaceNode", loops ) )
    {
        return false;
    }
    tags = XmlUtil::ExtractVectorIntNode( mesh_node, "FaceTag" );
    parents = XmlUtil::ExtractVectorIntNode( mesh_node, "FaceParent" );

    int nface = ( int )loops.size();
    return IndicesBelow( loops, npt ) && ( int )tags.size() == nface && ( int )parents.size() == nface;
}

// Which points each level, finest first, has a node at.  The points are numbered as the VSPGEOM
// writer numbers them: the coarsest level's nodes, then those each finer level adds.  So a level
// has a node at each point the next coarser level has one at, at each point its faces use, and at
// each point numbered after the coarser levels' up to the last its faces use; the finest level
// has one at every point.
vector < vector < bool > > HeldPoints( const vector < vector < vector < int > > > &loops, int npt )
{
    int nlevel = ( int )loops.size();
    vector < vector < bool > > held( nlevel );
    int first = 0;
    for ( int im = nlevel - 1; im >= 0; im-- )
    {
        if ( im + 1 < nlevel )
        {
            held[ im ] = held[ im + 1 ];
        }
        else
        {
            held[ im ].assign( npt, false );
        }

        int last = first - 1;
        for ( int i = 0; i < ( int )loops[ im ].size(); i++ )
        {
            for ( int j = 0; j < ( int )loops[ im ][ i ].size(); j++ )
            {
                int p = loops[ im ][ i ][ j ];
                held[ im ][ p ] = true;
                if ( p > last )
                {
                    last = p;
                }
            }
        }
        if ( im == 0 )
        {
            last = npt - 1;
        }

        for ( int p = first; p <= last; p++ )
        {
            held[ im ][ p ] = true;
        }
        if ( last >= first )
        {
            first = last + 1;
        }
    }
    return held;
}

// Makes one level read by DecodeFaces in m: a node at each point it holds, made in the order of
// the points, and the edges and faces around them.
void DecodePGMesh( PGMesh* m, const vector < PGPoint* > &pvec, const vector < bool > &held,
                   const vector < vector < int > > &loops, const vector < int > &tags, vector < PGNode* > &nodes,
                   vector < PGFace* > &faces )
{
    int npt = ( int )pvec.size();
    int nface = ( int )loops.size();
    nodes.assign( npt, nullptr );
    for ( int i = 0; i < npt; i++ )
    {
        if ( held[i] )
        {
            nodes[i] = m->AddNode( pvec[i] );
        }
    }

    faces.clear();
    faces.reserve( nface );
    vector < PGNode* > nodVec;
    for ( int i = 0; i < nface; i++ )
    {
        PGFace* f = m->AddFace();
        f->m_Tag = tags[i];

        const vector < int > &loop = loops[i];
        int k = loop.size();
        nodVec.clear();
        for ( int j = 0; j < k; j++ )
        {
            int jnext = j + 1;
            if ( jnext >= k )
            {
                jnext = 0;
            }
            PGEdge* e = m->AddEdge( nodes[ loop[j] ], nodes[ loop[ jnext ] ] );
            f->AddEdge( e );
            e->AddConnectFace( f );
            nodVec.push_back( nodes[ loop[j] ] );
        }
        f->m_Nvec = PGFace::ComputeNormal( nodVec );
        faces.push_back( f );
    }
}

// The U and W saved by EncodeNodeUW, for the nodes, as DecodePGMesh made them, that the faces use.
bool DecodeNodeUW( xmlNodePtr mesh_node, const vector < PGNode* > &nodes, const vector < vector < int > > &loops )
{
    vector < vector < int > > node_tags;
    if ( !DecodeIndexLists( mesh_node, "NodeNumUW", "NodeUWTag", node_tags ) )
    {
        return false;
    }
    vector < double > node_uw = XmlUtil::ExtractVectorDoubleNode( mesh_node, "NodeUW" );

    vector < bool > used( nodes.size(), false );
    for ( int i = 0; i < ( int )loops.size(); i++ )
    {
        for ( int j = 0; j < ( int )loops[i].size(); j++ )
        {
            used[ loops[i][j] ] = true;
        }
    }

    int inode = 0;
    int iuw = 0;
    for ( int i = 0; i < ( int )nodes.size(); i++ )
    {
        if ( !used[i] )
        {
            continue;
        }
        if ( inode >= ( int )node_tags.size() )
        {
            return false;
        }
        const vector < int > &tags = node_tags[ inode ];
        if ( 2 * ( iuw + ( int )tags.size() ) > ( int )node_uw.size() )
        {
            return false;
        }
        for ( int j = 0; j < ( int )tags.size(); j++ )
        {
            nodes[i]->m_TagUWMap[ tags[j] ] = vec2d( node_uw[ 2 * iuw ], node_uw[ 2 * iuw + 1 ] );
            iuw++;
        }
        inode++;
    }
    return inode == ( int )node_tags.size();
}

}

// The points, then each level from the finest, then the tag table.  The finest level saves its
// nodes' U and W, which the coarser levels' nodes share.  Edges, normals, triangulations and
// wakes are not saved; they are found again when the mesh is read.
xmlNodePtr PGMulti::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr multi_node = xmlNewChild( node, nullptr, BAD_CAST "PGMulti", nullptr );

    vector < PGPoint* > pvec = NumberPoints( this );
    vector < vec3d > pnts;
    pnts.reserve( pvec.size() );
    for ( int i = 0; i < ( int )pvec.size(); i++ )
    {
        pnts.push_back( pvec[i]->m_Pnt );
    }
    XmlUtil::AddVectorVec3dNode( multi_node, "Points", pnts );

    bool body_wakes = false;
    for ( int i = 0; i < ( int )m_MeshVec.size(); i++ )
    {
        const PGMesh* coarser = nullptr;
        if ( i + 1 < ( int )m_MeshVec.size() )
        {
            coarser = m_MeshVec[ i + 1 ];
        }
        xmlNodePtr mesh_node = EncodePGMesh( multi_node, m_MeshVec[i], coarser );
        if ( i == 0 )
        {
            EncodeNodeUW( mesh_node, m_MeshVec[i], ( int )pvec.size() );
        }

        if ( !m_MeshVec[i]->m_BodyWakeVec.empty() || !m_MeshVec[i]->m_BodyNodeWakeVec.empty() )
        {
            body_wakes = true;
        }
    }
    XmlUtil::AddIntNode( multi_node, "BodyWakes", ( int )body_wakes );

    m_TagTable.EncodeXml( multi_node );

    return multi_node;
}

// Replaces the meshes with those saved under node.  Returns false, leaving one empty mesh, when the
// saved meshes do not hang together.
bool PGMulti::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr multi_node = XmlUtil::GetNode( node, "PGMulti", 0 );
    if ( !multi_node )
    {
        return false;
    }

    Clear();

    vector < vec3d > pnts = XmlUtil::ExtractVectorVec3dNode( multi_node, "Points" );
    vector < PGPoint* > pvec;
    pvec.reserve( pnts.size() );
    for ( int i = 0; i < ( int )pnts.size(); i++ )
    {
        pvec.push_back( AddPoint( pnts[i] ) );
    }

    vector< xmlNodePtr > mesh_nodes = XmlUtil::GetNodes( multi_node, "PGMesh" );
    vector < vector < vector < int > > > loops( mesh_nodes.size() );
    vector < vector < int > > tags( mesh_nodes.size() );
    vector < vector < PGFace* > > faces( mesh_nodes.size() );
    vector < vector < int > > parents( mesh_nodes.size() );
    vector < PGNode* > finest;

    bool ok = !mesh_nodes.empty();
    for ( int im = 0; im < ( int )mesh_nodes.size() && ok; im++ )
    {
        ok = DecodeFaces( mesh_nodes[ im ], ( int )pvec.size(), loops[ im ], tags[ im ], parents[ im ] );
    }

    vector < vector < bool > > held;
    if ( ok )
    {
        held = HeldPoints( loops, ( int )pvec.size() );
    }

    for ( int im = 0; im < ( int )mesh_nodes.size() && ok; im++ )
    {
        PGMesh* m = AddMesh();
        vector < PGNode* > nodes;
        DecodePGMesh( m, pvec, held[ im ], loops[ im ], tags[ im ], nodes, faces[ im ] );

        // The coarser levels' nodes share the U and W of the finest level's.
        if ( im == 0 )
        {
            ok = DecodeNodeUW( mesh_nodes[ im ], nodes, loops[ im ] );
            finest = nodes;
        }
        else if ( ok )
        {
            for ( int i = 0; i < ( int )nodes.size(); i++ )
            {
                if ( nodes[i] && finest[i] )
                {
                    nodes[i]->m_TagUWMap = finest[i]->m_TagUWMap;
                }
            }
        }
    }

    // Each face names the face over it in the next coarser level, which takes it as a child.
    for ( int im = 0; im < ( int )faces.size() && ok; im++ )
    {
        for ( int i = 0; i < ( int )faces[ im ].size(); i++ )
        {
            int parent = parents[ im ][ i ];
            if ( parent < 0 )
            {
                continue;
            }
            if ( im + 1 >= ( int )faces.size() || parent >= ( int )faces[ im + 1 ].size() )
            {
                ok = false;
                break;
            }
            PGFace* f = faces[ im ][ i ];
            f->m_Parent = faces[ im + 1 ][ parent ];
            f->m_Parent->m_ChildVec.push_back( f );
        }
    }

    if ( !ok )
    {
        Clear();
        AddMesh();
        m_TagTable.Clear();
        return false;
    }

    // The wakes are found from the tags, so the table comes first.
    m_TagTable.DecodeXml( multi_node );

    bool body_wakes = XmlUtil::FindInt( multi_node, "BodyWakes", 0 ) != 0;
    for ( int im = 0; im < ( int )m_MeshVec.size(); im++ )
    {
        m_MeshVec[ im ]->IdentifyWingWakes();
        if ( body_wakes )
        {
            m_MeshVec[ im ]->IdentifyBodyWakes();
            m_MeshVec[ im ]->IdentifyBodyNodeWakes();
        }
    }

    return true;
}

void PGMulti::Report()
{
    ResetPointNumbers();

    const vector< vector< int > > &keys = m_TagTable.GetTagKeys();
    printf( "%d tags\n", (int)keys.size() );
    for ( int i = 0; i < ( int )keys.size(); i++ )
    {
        printf( "%d %s\n", m_TagTable.GetTag( keys[i] ), m_TagTable.GetTagNames( keys[i] ).c_str() );
    }
    printf( "\n" );

    PGMesh *pgm = GetActiveMesh();


    printf( "%10d   Nodes\n", (int)pgm->m_NodeList.size() );
    printf( "%10d   Edges\n", (int)pgm->m_EdgeList.size() );
    printf( "%10d   Faces\n", (int)pgm->m_FaceList.size() );

    int inode = 1; // Start numbering at 1
    PGNodeList::iterator n;
    for ( n = pgm->m_NodeList.begin() ; n != pgm->m_NodeList.end(); ++n )
    {
        inode++;
    }


    printf( "Non-manifold edges\n" );
    int iedge = 1;
    PGEdgeList::iterator e;
    for ( e = pgm->m_EdgeList.begin() ; e != pgm->m_EdgeList.end(); ++e )
    {
        if ( ( *e )->m_FaceVec.size() != 2 )
        {
            printf( "Edge %d has %d faces\n", iedge, (int)( *e )->m_FaceVec.size() );
            printf( "    Node %d %f %f %f\n", ( *e )->m_N0->m_Pt->m_ID + 1, ( *e )->m_N0->m_Pt->m_Pnt.x(), ( *e )->m_N0->m_Pt->m_Pnt.y(), ( *e )->m_N0->m_Pt->m_Pnt.z() );
            printf( "    Node %d %f %f %f\n", ( *e )->m_N1->m_Pt->m_ID + 1, ( *e )->m_N1->m_Pt->m_Pnt.x(), ( *e )->m_N1->m_Pt->m_Pnt.y(), ( *e )->m_N1->m_Pt->m_Pnt.z() );
        }

        iedge++;
    }



    PGFaceList::iterator f;
    for ( f = pgm->m_FaceList.begin() ; f != pgm->m_FaceList.end(); ++f )
    {

    }


    printf( "Done\n" );


}
