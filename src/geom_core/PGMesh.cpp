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

#include "PGMesh.h"
#include "StlHelper.h"
#include "Matrix4d.h"
#include "VspUtil.h"
#include "SubSurfaceMgr.h"
#include "FileUtil.h"
#include "PntNodeMerge.h"
#include "FastFormat.h"

#include "triangle.h"
#include "triangle_api.h"

#include "delabella.h"

#include <algorithm>
#include <cfloat>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <functional>
#include <iterator>
#include <utility>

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
        vector< PGFace* > fvec = m_EdgeVec[i]->m_FaceVec;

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

                    double ang = angle( v0, v1 ) * 180.0 / PI;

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

        part = m->m_PGMulti->GetPart( tag );
        int type = m->m_PGMulti->GetType( part );
        double uscale = m->m_PGMulti->GetUscale( part );
        int thick = m->m_PGMulti->GetThickThin( part );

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

bool PGNode::DoubleBackNode( int &i, int &j ) const
{
    double tol = 1e-10;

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

void PGNode::SealDoubleBackNode( PGMesh *pgm )
{
    int i, j;
    while ( DoubleBackNode( i, j ) )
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

            nj->SealDoubleBackNode( pgm );
        }
        else
        {
            PGEdge *newedge = pgm->SplitEdge( ej, tj, this );
            PGNode *newnode = newedge->SharedNode( ej );
            pgm->MergeNodes( ni, newnode );

            ni->SealDoubleBackNode( pgm );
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

void PGEdge::SortFaces()
{
    sort( m_FaceVec.begin(), m_FaceVec.end() );
}

bool PGEdge::SameFaces( const PGEdge *e2 ) const
{
    // Comparison of std::vector checks size and then contents.  Since these are pointers that were previously sorted,
    // this should work.
    return ( m_FaceVec == e2->m_FaceVec );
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
        int part = m->m_PGMulti->GetPart( tag );
        int type = m->m_PGMulti->GetType( part );
        double wmin = m->m_PGMulti->GetWmin( part );

        int thick = m->m_PGMulti->GetThickThin( part );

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

bool PGEdge::WingWakeEdge( const PGMesh *m, int &part ) const
{
    const double tol = 1e-5; // Typical wmin value TMAGIC == 0.004

    int nface = m_FaceVec.size();

    for ( int i = 0; i < nface; i++ )
    {
        PGFace *f = m_FaceVec[i];

        int tag = f->m_Tag;
        part = m->m_PGMulti->GetPart( tag );
        int type = m->m_PGMulti->GetType( part );
        double wmin = m->m_PGMulti->GetWmin( part );

        int thick = m->m_PGMulti->GetThickThin( part );

        if ( type == vsp::WING_SURF )
        {
            if ( !thick && nface != 1 )
            {
                return false;
            }

            vec2d uw0, uw1;
            if ( m_N0->GetUW( tag, uw0 ) && m_N1->GetUW( tag, uw1 ) )  // Both nodes have needed tags.
            {
                if ( uw0.y() <= ( wmin + tol ) &&
                     uw1.y() <= ( wmin + tol ) )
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
        part = m->m_PGMulti->GetPart( tag );
        int type = m->m_PGMulti->GetType( part );
        double uscale = m->m_PGMulti->GetUscale( part );

        int thick = m->m_PGMulti->GetThickThin( part );

        if ( type == vsp::NORMAL_SURF )
        {
            vec2d uw0, uw1;
            if ( m_N0->GetUW( tag, uw0 ) && m_N1->GetUW( tag, uw1 ) )  // Both nodes have needed tags.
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
    vector < PGNode* > nodVec;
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

    // Get node data into simple point vector.
    vector < vec3d > ptVec( npt );
    for ( int i = 0; i < npt; i++ )
    {
        if ( nodVec[i] )
        {
            ptVec[i] = nodVec[i]->m_Pt->m_Pnt;
        }
    }

    // Rotate along normal.
    Matrix4d mat;
    mat.rotatealongX( nvec );
    mat.xformvec( ptVec );

    dba_point* cloud = new dba_point[npt];
    for ( int i = 0 ; i < npt; i++ )
    {
        vec3d pnt = ptVec[ i ];

        cloud[ i ].x = pnt.y();
        cloud[ i ].y = pnt.z();
    }

    int nedg = npt;
    dba_edge* bounds = new dba_edge[nedg];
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

    IDelaBella2 < double > * idb = IDelaBella2 < double > ::Create();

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

    delete[] cloud;
    delete[] bounds;

    idb->Destroy();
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

vector < vector < PGEdge * > > PGFace::SharedEdges( const PGFace *other ) const
{
    vector < PGEdge * > shared;
    for ( int i = 0 ; i < ( int )m_EdgeVec.size() ; i++ )
    {
        if ( vector_contains_val( other->m_EdgeVec, m_EdgeVec[i] ) )
        {
            shared.push_back( m_EdgeVec[i] );
        }
    }

    vector < vector < PGEdge * > > chainvec;
    for ( int i = 0; i < ( int )shared.size() ; i++ )
    {
        PGEdge *e = shared[ i ];
        if ( !e->m_InLoopFlag )
        {
            e->m_InLoopFlag = true;

            vector < PGEdge * > chain;
            chain.push_back( e );

            ExtendChain( chain, e, e->m_N0, shared );

            std::reverse( chain.begin(), chain.end() );

            ExtendChain( chain, e, e->m_N1, shared );

            chainvec.push_back( chain );
        }
    }

    for ( int i = 0; i < ( int )shared.size() ; i++ )
    {
        PGEdge *e = shared[ i ];
        e->m_InLoopFlag = false;
        e->m_InCurrentLoopFlag = false;
    }

    return chainvec;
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
    vector < int > i0vec;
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
    evec = m_EdgeVec;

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

PGMesh::PGMesh( PGMulti* pgmulti )
{
    m_PGMulti = pgmulti;
    m_DeleteMeFlag = false;
}

PGMesh::~PGMesh()
{
    DumpGarbage();
    Clear();
}

void PGMesh::Clear()
{
    list< PGFace* >::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        delete ( *f );
    }

    m_FaceList.clear();

    list< PGEdge* >::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        delete ( *e );
    }

    m_EdgeList.clear();

    list< PGNode* >::iterator n;
    for ( n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
    {
        // Points are owned by PGMulti and shared with other meshes -- they must
        // not retain pointers to this mesh's deleted nodes.
        if ( ( *n )->m_Pt )
        {
            ( *n )->m_Pt->RemoveConnectNode( *n );
        }
        delete ( *n );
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
    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGFace* > fVec( m_FaceList.begin(), m_FaceList.end() );
    for ( int i = 0; i < fVec.size(); i++ )
    {
        PGFace *f = fVec[ i ];
        if ( f->m_EdgeVec.empty() )
        {
            RemoveFace( f );
        }
    }

    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGEdge* > eVec( m_EdgeList.begin(), m_EdgeList.end() );
    for ( int i = 0; i < eVec.size(); i++ )
    {
        PGEdge *e = eVec[ i ];
        if ( e->m_FaceVec.empty() )
        {
            RemoveEdge( e );
        }
    }

    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGNode* > nVec( m_NodeList.begin(), m_NodeList.end() );
    for ( int i = 0; i < nVec.size(); i++ )
    {
        PGNode *n = nVec[ i ];
        if ( n->m_EdgeVec.empty() )
        {
            RemoveNode( n );
        }
    }


}

PGNode* PGMesh::AddNode( PGPoint *pptr )
{
    PGNode* nptr = new PGNode( pptr );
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
        e = new PGEdge( n0, n1 );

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

        // Grab edge loops.
        vector < PGEdge * > ev0 = f0->m_EdgeVec;
        vector < PGEdge * > ev1 = f1->m_EdgeVec;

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
            f0->m_EdgeVec = ev0;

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

void PGMesh::RemoveEdgesMergeFaces( vector < PGEdge* > edges, void ( * facemergeproperties ) ( PGFace *f0, PGFace *f1 ) )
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

        // Grab edge loops.
        vector < PGEdge * > ev0 = f0->m_EdgeVec;
        vector < PGEdge * > ev1 = f1->m_EdgeVec;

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
            f0->m_EdgeVec = ev0;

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
        vector < PGEdge * > ev0 = f0->m_EdgeVec;
        vector < PGEdge * > ev1 = f1->m_EdgeVec;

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

                f0->m_EdgeVec = ev0new;
                f1->m_EdgeVec = ev1new;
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
                if ( std::min( qc, qd ) <= ( std::min( qa, qb ) + PI / 36.0 ) )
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
    PGFace* fptr = new PGFace();
    m_FaceList.push_back( fptr );
    fptr->m_List_it = --m_FaceList.end();


    return fptr;
}

PGFace* PGMesh::AddFace( PGNode* n0, PGNode* n1, PGNode* n2,
                         const vec2d &uw0, const vec2d &uw1, const vec2d &uw2,
                         const vec3d & norm, const int iQuad, const int tag, const int jref, const int kref, const int fanid )
{
    PGFace *f = AddFace( );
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
    vector < PGEdge * > ev = fptr->m_EdgeVec;

    for ( int i = 0; i < ev.size(); i++ )
    {
        ev[ i ]->RemoveFace( fptr );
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

    // Look for edges with common destinations.
    vector < PGEdge* > evec = nb->m_EdgeVec;
    for ( int i = 0; i < evec.size(); i++ )
    {
        PGEdge *e = evec[i];

        PGNode *nc = e->OtherNode( nb );

        PGEdge *e2 = na->FindEdge( nc );

        MergeEdges( e2, e );
    }

    evec = nb->m_EdgeVec;
    for ( int i = 0; i < evec.size(); i++ )
    {
        PGEdge *e = evec[i];

        e->ReplaceNode( nb, na );
        na->AddConnectEdge( e );
        nb->RemoveConnectEdge( e );
    }

    RemoveNode( nb );
}

int PGMesh::MergeCoincidentNodes()
{
    vector< vec3d > allPntVec( m_NodeList.size() );

    // Make vector copy of list so nodes can be removed from list without invalidating active list iterator.
    vector< PGNode* > nVec( m_NodeList.begin(), m_NodeList.end() );

    BndBox box;
    for ( int i = 0; i < nVec.size(); i++ )
    {
        PGNode *n = nVec[ i ];
        allPntVec[ i ] = n->m_Pt->m_Pnt;
        box.Update( allPntVec[ i ] );
    }

    PntNodeCloud pnCloud;
    pnCloud.AddPntNodes( allPntVec );

    // Nodes closer than this fraction of the model size are one node.
    double tol = 5.5e-7 * box.GetLargestDist();

    IndexPntNodes( pnCloud, tol * tol );

    int nmerge = 0;

    vector < bool > masflag( nVec.size(), false );

    for ( int islave = 0 ; islave < ( int )nVec.size() ; islave++ )
    {
        if ( !(pnCloud.UsedNode( islave )) ) // This point is a NanoFlann slave.
        {
            int imaster = pnCloud.GetNodeBaseIndex( islave );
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

// Profiling shows this routine to be quite slow -- and in testing, it never finds a duplicate edge.
// consequently, it has been removed from the code paths, but this will remain in case something like
// this is needed later.
int PGMesh::MergeDuplicateEdges()
{
    int nmerged = 0;
    vector < bool > dupflag( m_EdgeList.size(), false );

    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGEdge* > eVec( m_EdgeList.begin(), m_EdgeList.end() );
    for ( int i = 0; i < eVec.size(); i++ )
    {
        if ( !dupflag[i] )
        {
            PGEdge *e1 = eVec[ i ];
            for ( int j = i + 1; j < eVec.size(); j++ )
            {
                if ( !dupflag[j] )
                {
                    PGEdge *e2 = eVec[ j ];
                    if ( e2->ContainsNode( e1->m_N0 ) && e2->ContainsNode( e1->m_N1 ))
                    {
                        MergeEdges( e1, e2 );
                        dupflag[ j ] = true;
                        nmerged++;
                    }
                }
            }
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

    std::set< std::pair< const PGNode*, const PGNode* > > seen;

    list< PGEdge* >::const_iterator e;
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
        if ( !seen.insert( std::make_pair( a, b ) ).second )
        {
            n_dup++;
        }
    }
}

bool PGMesh::Check()
{
    list< PGFace* >::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        if ( !( *f )->Check() )
        {
            return false;
        }
    }

    list< PGEdge* >::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        if ( !( *e )->Check() )
        {
            return false;
        }
    }

    list< PGNode* >::iterator n;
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

void PGMesh::FindAllDoubleBackNodes()
{
    m_DoubleBackNode.clear();

    int i, j;

    list< PGNode* >::iterator n;
    for ( n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
    {
        if ( ( *n )->DoubleBackNode( i, j ) )
        {
            m_DoubleBackNode.push_back( *n );
        }
    }
}

void PGMesh::SealDoubleBackNodes()
{
    for ( int i = 0; i < m_DoubleBackNode.size(); i++ )
    {
        m_DoubleBackNode[i]->SealDoubleBackNode( this );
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
    list< PGEdge* >::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        ( *e )->m_InLoopFlag = false;
        ( *e )->m_InCurrentLoopFlag = false;
    }
}

void PGMesh::IdentifyParents()
{
    for ( list< PGFace* >::iterator fit = m_FaceList.begin() ; fit != m_FaceList.end(); ++fit )
    {
        for ( int i = 0; i < (*fit)->m_ChildVec.size(); i++ )
        {
            (*fit)->m_ChildVec[i]->m_Parent = (*fit);
        }
    }
}

void PGMesh::AlwaysShadow( vector < PGFace* > &shadow, const vector < vec3d > &vvec )
{
    for ( list< PGFace* >::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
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
    for ( list< PGFace* >::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
    {
        if ( dot( ( *f )->m_Nvec, v ) > 0 )
        {
            shadow.push_back( *f );
        }
    }
}

void PGMesh::IdentifyForeAft( vector < PGFace* > &fore, vector < PGFace* > &aft, const vec3d &v )
{
    for ( list< PGFace* >::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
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
    e->m_InCurrentLoopFlag = true;

    int nedg = n->m_EdgeVec.size();

    for ( int i = 0; i < nedg; i++ )
    {
        PGEdge * ei = n->m_EdgeVec[ i ];
        if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag )
        {
            if ( ei->SilouetteEdge( this, v ) )
            {
                PGNode * ni = ei->OtherNode( n );

                silouette.push_back( ei );
                ei->m_InLoopFlag = true;

                ExtendSilhouette( silouette, ei, ni, v );
                return;
            }
        }
    }

    e->m_InCurrentLoopFlag = false;
}

void PGMesh::IdentifySilhouettes( vector < vector < PGEdge * > > &silhouetteLoopVec, const vec3d &v )
{
    list< PGEdge* >::iterator e;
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
    e->m_InCurrentLoopFlag = true;

    // A curve ends at a junction, so which curve it would carry on into does not matter.
    if ( n->IntersectionEdgeCount() != 2 )
    {
        e->m_InCurrentLoopFlag = false;
        return;
    }

    int nedg = n->m_EdgeVec.size();

    for ( int i = 0; i < nedg; i++ )
    {
        PGEdge * ei = n->m_EdgeVec[ i ];
        if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag )
        {
            if ( ei->IntersectionEdge() )
            {
                PGNode * ni = ei->OtherNode( n );

                intersection.push_back( ei );
                ei->m_InLoopFlag = true;

                ExtendIntersection( intersection, ei, ni );
                return;
            }
        }
    }

    e->m_InCurrentLoopFlag = false;
}

void PGMesh::IdentifyIntersections( vector < vector < PGEdge * > > &intersectionVec )
{
    list< PGEdge* >::iterator e;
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

void PGMesh::ExtendWingWake( vector < PGEdge * > & wake, PGEdge *e, const PGNode *n )
{
    e->m_InCurrentLoopFlag = true;

    int nedg = n->m_EdgeVec.size();

    for ( int i = 0; i < nedg; i++ )
    {
        PGEdge * ei = n->m_EdgeVec[ i ];
        if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag )
        {
            int part = -1;
            if ( ei->WingWakeEdge( this, part) )
            {
                PGNode * ni = ei->OtherNode( n );

                wake.push_back( ei );
                ei->m_InLoopFlag = true;

                ExtendWingWake( wake, ei, ni );
                return;
            }
        }
    }

    e->m_InCurrentLoopFlag = false;
}


void PGMesh::IdentifyWingWakes()
{
    m_WingWakeVec.clear();
    m_WingWakePartVec.clear();

    list< PGEdge* >::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        int part = -1;
        if ( !( ( *e )->m_InLoopFlag ) && ( *e )->WingWakeEdge( this, part) )
        {
            (*e)->m_InLoopFlag = true;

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
    e->m_InCurrentLoopFlag = true;

    int nedg = n->m_EdgeVec.size();

    for ( int i = 0; i < nedg; i++ )
    {
        PGEdge * ei = n->m_EdgeVec[ i ];
        if ( ei && ei != e && !ei->m_InLoopFlag && !ei->m_InCurrentLoopFlag )
        {
            int part = -1;
            if ( ei->BodyWakeEdge( this, part ) )
            {
                PGNode * ni = ei->OtherNode( n );

                wake.push_back( ei );
                ei->m_InLoopFlag = true;

                ExtendBodyWake( wake, ei, ni );
                return;
            }
        }
    }

    e->m_InCurrentLoopFlag = false;
}


void PGMesh::IdentifyBodyWakes( )
{
    m_BodyWakeVec.clear();
    m_BodyWakePartVec.clear();

    list< PGEdge* >::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        int part = -1;
        if ( !( ( *e )->m_InLoopFlag ) && ( *e )->BodyWakeEdge( this, part ) )
        {
            (*e)->m_InLoopFlag = true;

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

    list< PGNode* >::iterator n;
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
    vector <PGFace* > fv = e0->m_FaceVec;

    for ( int i = 0; i < fv.size(); i++ )
    {
        PGFace *f = fv[i];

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

    vector < PGEdge * > ev = f0->m_EdgeVec;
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
    f0->m_EdgeVec = ev0;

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
    f1->m_EdgeVec = ev1;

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
        subsurf[ie] = m_PGMulti->GetPart( e->m_FaceVec[0]->m_Tag ) == m_PGMulti->GetPart( e->m_FaceVec[1]->m_Tag );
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
    list< PGNode* >::iterator n;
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
    list< PGFace* >::iterator f;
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

    list< PGFace* >::iterator fit;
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
                f->m_kref_max = f->m_kref;
            }
            else
            {
                f->m_RegionDir = 0;
                f->m_jref_max = f->m_jref;
            }
        }
    }
}

void PGMesh::MakeRegions()
{
    m_Regions.clear();

    // Initialize faces as members of no region.
    list< PGFace* >::iterator f;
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
        list< PGFace* >::iterator fit;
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

    list< PGFace* >::const_iterator f;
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

    list< PGFace* >::const_iterator f;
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

    list< PGFace* >::iterator fit;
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
        int part = m_PGMulti->GetPart( region_tag[ i ] );
        region_thick[ i ] = m_PGMulti->GetThickThin( part );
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

    list< PGFace* >::iterator fit;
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
    list< PGFace* >::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->ClearTris();
    }
}

void PGMesh::ResetEdgeNumbers()
{
    int iedge = 1; // Start numbering at 1
    list< PGEdge* >::iterator e;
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
    list< PGFace* >::iterator f;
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
    for ( list< PGNode* >::iterator n = m_NodeList.begin() ; n != m_NodeList.end(); ++n )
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
    for ( list< PGEdge* >::iterator e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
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
    for ( list< PGFace* >::iterator f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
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
        delete m_GarbageNodeVec[i];
    }
    m_GarbageNodeVec.clear();

    //==== Delete Flagged PGEdges =====//
    for ( int i = 0 ; i < ( int )m_GarbageEdgeVec.size() ; i++ )
    {
        delete m_GarbageEdgeVec[i];
    }
    m_GarbageEdgeVec.clear();

    //==== Delete Flagged PGFaces =====//
    for ( int i = 0 ; i < ( int )m_GarbageFaceVec.size() ; i++ )
    {
        delete m_GarbageFaceVec[i];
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

    vector < PGNode * > runnodes;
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
                vector < vector < PGEdge * > > sharedvec = f0->SharedEdges( f1 );

                if ( !MergeMakesOneLoop( f0, f1, sharedvec ) )
                {
                    continue;
                }

                for ( int j = 0; j < sharedvec.size(); j++ )
                {
                    vector < PGEdge * > shared = sharedvec[j];

                    // Near thin intersections (particularly wing LE / TE), faces that are
                    // candidates for merging can share some mergable edges -- and other non-mergable
                    // edges.  Down-selecting to only the mergable edges allows RemoveEdgesMergeFaces
                    // to succeed, where previously it would fail to merge anything if any of the edges
                    // in the list were not mergable.
                    vector < PGEdge * > onlytwofaces;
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

    for ( list< PGFace* >::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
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

    for ( list< PGFace* >::iterator f = m_FaceList.begin(); f != m_FaceList.end(); ++f )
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

    // Coarsening takes a region to be one face.  A region left in pieces -- a degenerate face
    // inside the fan, from a row of zero width, blocks a merge -- is coarsened as plain faces.
    map < int, int > nface;
    list< PGFace* >::iterator f;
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
    MergeFaces( &QuadTagMatch );
}

void PGMesh::CleanColinearVerts()
{
    list< PGEdge* >::iterator e;
    for ( e = m_EdgeList.begin() ; e != m_EdgeList.end(); ++e )
    {
        ( *e )->SortFaces();
    }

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

// Writes lead, the values as printf's "%16.10g" would, separated by spaces, then tail, in one write.
static void WriteG16( FILE* fp, const char* lead, const double* v, int n, const char* tail )
{
    // Kept from call to call, so it is not allocated for every line.
    thread_local string line;
    line.clear();
    line += lead;
    for ( int i = 0; i < n; i++ )
    {
        if ( i > 0 )
        {
            line += ' ';
        }
        FastFormat::AppendG( line, v[i], 16, 10 );
    }
    line += tail;
    fwrite( line.data(), 1, line.size(), fp );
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

    list< PGNode* >::iterator n;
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
    list< PGFace* >::iterator f;
    // Kept from face to face, so it is not allocated for each.
    vector < PGNode* > nodVec;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        bool faceError = false;
        ( *f )->GetNodes( nodVec );
        if ( flipnormal )
        {
            ReverseFaceNodes( nodVec );
        }

        if ( nodVec.size() > 0 )
        {
            // index to size-1 because first/last point is repeated.
            int npt = nodVec.size() - 1;

            fprintf( file_id, "%d", npt );
            for ( int i = 0; i < npt; i++ )
            {
                if ( nodVec[i] )
                {
                    fprintf( file_id, " %d", nodVec[i]->m_Pt->m_ID + 1 );
                }
                else
                {
                    fprintf( file_id, " 1" );
                    faceError = true;
                }
            }
            if ( faceError )
            {
                fprintf( file_id, "                                          # FACE ERROR" );
                nFaceError++;
            }
            fprintf( file_id, "\n" );
        }
        else
        {
            fprintf( file_id, "0                                          # FACE ERROR\n" );
            nFaceError++;
        }
    }

    if ( nFaceError != 0 )
    {
        printf( "%d Faces have errors.\n", nFaceError );
    }
}

void PGMesh::WriteVSPGeomParts( FILE* file_id, bool flipnormal )
{
    //==== Write Component IDs for each Tri =====//
    int tag;

    list< PGFace* >::iterator f;
    // Kept from face to face, so it is not allocated for each.
    vector < PGNode* > nodVec;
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
        int part = m_PGMulti->GetPart( tag );

        double uscale = m_PGMulti->GetUscale( part );
        double wscale = m_PGMulti->GetWscale( part );

        fprintf( file_id, "%d %d", part, tag );

        for ( int i = 0; i < npt; i++ )
        {
            if ( nodVec[i] )
            {
                vec2d uw;
                nodVec[i]->GetUW( tag, uw );

                double uwv[2] = { uw.x() / uscale, uw.y() / wscale };
                WriteG16( file_id, " ", uwv, 2, "" );
            }
            else
            {
                fprintf( file_id, " 0.0 0.0" );
            }
        }
        fprintf( file_id, "\n" );
    }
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
    list< PGFace* >::iterator f;
    // Kept from face to face, so it is not allocated for each.
    vector < PGNode* > nodVec;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->GetNodesAsTris( nodVec );
        if ( flipnormal )
        {
            ReverseTriNodes( nodVec );
        }

        int npt = nodVec.size();

        fprintf( file_id, "%d %d", (*f)->m_ID, npt / 3 );
        for ( int i = 0; i < npt; i++ )
        {
            if ( nodVec[i] && nodVec[i]->m_Pt )
            {
                fprintf( file_id, " %d", nodVec[i]->m_Pt->m_ID + 1 );
            }
            else
            {
                fprintf( file_id, " 1" );
            }
        }
        fprintf( file_id, "\n" );
    }
}

void PGMesh::WriteVSPGeomAlternateParts( FILE* file_id, bool flipnormal )
{
    //==== Write Component IDs for each Tri =====//
    int tag;

    list< PGFace* >::iterator f;
    // Kept from face to face, so it is not allocated for each.
    vector < PGNode* > nodVec;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        ( *f )->GetNodesAsTris( nodVec );
        if ( flipnormal )
        {
            ReverseTriNodes( nodVec );
        }

        int npt = nodVec.size();

        tag = ( *f )->m_Tag;
        int part = m_PGMulti->GetPart( tag );

        double uscale = m_PGMulti->GetUscale( part );
        double wscale = m_PGMulti->GetWscale( part );

        fprintf( file_id, "%d %d %d", (*f)->m_ID, part, tag );

        for ( int i = 0; i < npt; i++ )
        {
            if ( nodVec[i] )
            {
                vec2d uw;
                nodVec[i]->GetUW( tag, uw );

                double uwv[2] = { uw.x() / uscale, uw.y() / wscale };
                WriteG16( file_id, " ", uwv, 2, "" );
            }
            else
            {
                fprintf( file_id, " 0.0 0.0" );
            }
        }
        fprintf( file_id, "\n" );
    }
}

void PGMesh::WriteVSPGeomParents( FILE* file_id )
{
    list< PGFace* >::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        fprintf( file_id, "%d %d\n", (*f)->m_ID, (*f)->m_Parent->m_ID );
    }
}

void PGMesh::WriteTagFile( FILE* file_id, const vector < int > &parts )
{
    //==== Write Tri IDs for each tag =====//

    int count = 0;
    list< PGFace* >::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        int singletag = ( *f )->m_Tag;

        if ( m_PGMulti->MatchAnyPart( singletag, parts ) )
        {
            count++;
        }
    }
    fprintf( file_id, "%d\n\n", count );

    int iface = 1;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        int singletag = ( *f )->m_Tag;

        if ( m_PGMulti->MatchAnyPart( singletag, parts ) )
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
    list< PGFace* >::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        int singletag = ( *f )->m_Tag;

        if ( m_PGMulti->MatchPartAndTag( singletag, part, tag ) )
        {
            count++;
        }
    }
    fprintf( file_id, "%d\n\n", count );

    int iface = 1;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        int singletag = ( *f )->m_Tag;

        if ( m_PGMulti->MatchPartAndTag( singletag, part, tag ) )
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

    list< PGFace* >::iterator f;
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
    list< PGFace* >::iterator f;
    for ( f = m_FaceList.begin() ; f != m_FaceList.end(); ++f )
    {
        vector < PGNode * > nodVec;
        ( *f )->GetNodesAsTris( nodVec );
        ntri += nodVec.size() / 3;
    }

    fprintf( fp, "%d\n", ntri );

    list< PGNode* >::iterator n;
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
    // Archive tag data at time of NGonMeshGeom creation.
    m_PGMulti->m_TagNames = SubSurfaceMgr.m_TagNames;
    m_PGMulti->m_TagIDs = SubSurfaceMgr.m_TagIDs;
    m_PGMulti->m_ThickVec = SubSurfaceMgr.m_CompThick;
    m_PGMulti->m_TypeVec = SubSurfaceMgr.m_CompTypes;
    m_PGMulti->m_PlateVec = SubSurfaceMgr.m_CompPlate;
    m_PGMulti->m_CopyIndxVec = SubSurfaceMgr.m_CompCopyIndex;
    m_PGMulti->m_WminVec = SubSurfaceMgr.m_CompWmin;
    m_PGMulti->m_UscaleVec = SubSurfaceMgr.m_CompUscale;
    m_PGMulti->m_WscaleVec = SubSurfaceMgr.m_CompWscale;
    m_PGMulti->m_TagKeys = SubSurfaceMgr.GetTagKeys();
    m_PGMulti->m_SingleTagMap = SubSurfaceMgr.GetSingleTagMap();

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
                    int tag = m_PGMulti->GetTag( ts->m_Tags );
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
                int tag = m_PGMulti->GetTag( tj->m_Tags );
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
    // Archive tag data at time of NGonMeshGeom creation.
    m_PGMulti->m_TagNames = SubSurfaceMgr.m_TagNames;
    m_PGMulti->m_TagIDs = SubSurfaceMgr.m_TagIDs;
    m_PGMulti->m_ThickVec = SubSurfaceMgr.m_CompThick;
    m_PGMulti->m_TypeVec = SubSurfaceMgr.m_CompTypes;
    m_PGMulti->m_PlateVec = SubSurfaceMgr.m_CompPlate;
    m_PGMulti->m_CopyIndxVec = SubSurfaceMgr.m_CompCopyIndex;
    m_PGMulti->m_WminVec = SubSurfaceMgr.m_CompWmin;
    m_PGMulti->m_UscaleVec = SubSurfaceMgr.m_CompUscale;
    m_PGMulti->m_WscaleVec = SubSurfaceMgr.m_CompWscale;
    m_PGMulti->m_TagKeys = SubSurfaceMgr.GetTagKeys();
    m_PGMulti->m_SingleTagMap = SubSurfaceMgr.GetSingleTagMap();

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
                        int tag = m_PGMulti->GetTag( ts->m_Tags );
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
                    int tag = m_PGMulti->GetTag( tj->m_Tags );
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

// Copies pgm into this, but re-using all of the basic points at the bottom level.
void PGMesh::BuildFromPGMesh( const PGMesh* pgm )
{
    // Archive tag data at time of NGonMeshGeom creation.
    m_PGMulti->m_TagNames = pgm->m_PGMulti->m_TagNames;
    m_PGMulti->m_TagIDs = pgm->m_PGMulti->m_TagIDs;
    m_PGMulti->m_ThickVec = pgm->m_PGMulti->m_ThickVec;
    m_PGMulti->m_TypeVec = pgm->m_PGMulti->m_TypeVec;
    m_PGMulti->m_PlateVec = pgm->m_PGMulti->m_PlateVec;
    m_PGMulti->m_CopyIndxVec = pgm->m_PGMulti->m_CopyIndxVec;
    m_PGMulti->m_WminVec = pgm->m_PGMulti->m_WminVec;
    m_PGMulti->m_UscaleVec = pgm->m_PGMulti->m_UscaleVec;
    m_PGMulti->m_WscaleVec = pgm->m_PGMulti->m_WscaleVec;
    m_PGMulti->m_TagKeys = pgm->m_PGMulti->m_TagKeys;
    m_PGMulti->m_SingleTagMap = pgm->m_PGMulti->m_SingleTagMap;

    // The tags the mesh was made with.
    m_PGMulti->m_TagTable = pgm->m_PGMulti->m_TagTable;

    vector < PGNode * > nods;
    nods.reserve( pgm->m_PGMulti->m_PointList.size() );
    int ipt = 0; // Number all points starting at zero.  Copy to corresponding vector.
    list< PGNode* >::const_iterator n;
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
    list< PGEdge* >::const_iterator e;
    for ( e = pgm->m_EdgeList.begin() ; e != pgm->m_EdgeList.end(); ++e )
    {
        edgs.push_back( AddEdge( nods[ (*e)->m_N0->m_Pt->m_ID ], nods[ (*e)->m_N1->m_Pt->m_ID ] ) );
        (*e)->m_ID = ie;
        ie++;
    }

    list< PGFace* >::const_iterator f;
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

        vector < PGEdge * >::iterator ei;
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

PGMulti::PGMulti()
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

    list< PGPoint* >::iterator p;
    for ( p = m_PointList.begin() ; p != m_PointList.end(); ++p )
    {
        delete ( *p );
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
    // Copy list to vector because removal from list will corrupt list in-use.
    vector< PGPoint* > pVec( m_PointList.begin(), m_PointList.end() );
    for ( int i = 0; i < pVec.size(); i++ )
    {
        PGPoint *p = pVec[ i ];
        if ( p->m_NodeVec.empty() )
        {
            RemovePoint( p );
        }
    }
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
    PGPoint *pptr = new PGPoint( p );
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
        delete m_GarbagePointVec[i];
    }
    m_GarbagePointVec.clear();
}

PGMesh* PGMulti::GetActiveMesh() const
{
    // The index can outlast the meshes: a saved NGon mesh reloads its active level, but not
    // the levels themselves.
    int i = std::min( std::max( m_ActiveMesh, 0 ), ( int ) m_MeshVec.size() - 1 );
    return m_MeshVec[ i ];
}

bool PGMulti::Check()
{
    list< PGPoint* >::iterator p;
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
    list< PGPoint* >::iterator p;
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

        pgm->WriteVSPGeomFaces( file_id, flipnormal );
        pgm->WriteVSPGeomParts( file_id, flipnormal );
        pgm->WriteVSPGeomParents( file_id );
        pgm->WriteVSPGeomWakes( file_id );
        pgm->WriteVSPGeomAlternateTris( file_id, flipnormal );
        pgm->WriteVSPGeomAlternateParts( file_id, flipnormal );

    }
}

void PGMulti::WriteVSPGeomPnts( FILE* file_id, const Matrix4d & XFormMat )
{
    // Set point ID to -1 to mark as un-written.
    for ( list< PGPoint* >::iterator p = m_PointList.begin() ; p != m_PointList.end(); ++p )
    {
        ( *p )->m_ID = -1;
    }

    // Number of nodes in finest mesh, total nodes to be written out.
    int ntot = m_MeshVec[0]->m_NodeList.size();

    // fprintf( file_id, "%d\n", ntot );

    int ipoint = 0;
    // Iterate through meshes coarse to fine.
    for ( int imesh = m_MeshVec.size() - 1; imesh >= 0; imesh-- )
    {
        PGMesh *pgm = m_MeshVec[imesh];

        pgm->ResetFaceNumbers();

        for ( list< PGNode* >::iterator n = pgm->m_NodeList.begin(); n != pgm->m_NodeList.end(); ++n )
        {
            if ( (*n)->m_Pt->m_ID < 0 )
            {
                (*n)->m_Pt->m_ID = ipoint;
                // Apply Transformations
                vec3d v = XFormMat.xform( ( *n )->m_Pt->m_Pnt );
                WriteG16( file_id, "", v.v, 3, "\n" );
                ipoint++;
            }
        }
    }

}

void PGMulti::WriteTagFiles( const string& file_name, vector < string > &all_fnames )
{
    int ntagfile = 0;
    int ncsffile = 0;

    std::vector < int > partvec;
    MakePartList( partvec );
    vector < SubSurface* > ssurfs = SubSurfaceMgr.GetSubSurfs();

    for ( int ipart = 0; ipart < partvec.size(); ipart++ )
    {
        int part = partvec[ ipart ];

        for ( int iss = 0; iss < ssurfs.size(); iss++ )
        {
            SubSurface *ssurf = ssurfs[iss];
            int tag = ssurf->m_Tag;

            if ( ExistPartAndTag( part, tag ) )
            {
                ntagfile++;

                if ( ssurf->GetType() == vsp::SS_CONTROL )
                {
                    ncsffile++;
                }
            }
        }
    }


    vector < string > gidvec;
    vector < int > gidpartvec;
    vector < int > gidsurfvec;
    GetPartData( gidvec, gidpartvec, gidsurfvec );

    int nhingefile = 0;
    vector < string > hinges;
    vector < vector < int > > hingedescendantparts;
    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        // Check all geoms, whether they are in mesh or not.
        std::vector< std::string > comps = veh->GetGeomVec();
        for ( int icomp = 0; icomp < comps.size(); icomp++ )
        {
            Geom * g = veh->FindGeom( comps[icomp] );
            if ( g )
            {
                // A Clone of a hinge articulates its children the same way, so it is a
                // control surface too.
                if ( Geom::CastTo< JointRole >( g ) )
                {
                    ntagfile++;
                    nhingefile++;

                    hinges.push_back( comps[icomp] );

                    vector < string > descendants;
                    g->BuildRigidAttachedDescendantList( descendants );

                    vector < int > descpart;
                    for ( int ides = 0; ides < descendants.size(); ides++ )
                    {
                        vector < int > indvec;
                        vector_find_val_multiple( gidvec, descendants[ ides ], indvec );

                        for ( int iind = 0; iind < indvec.size(); iind++ )
                        {
                            descpart.push_back( gidpartvec[ indvec[ iind ] ] );
                        }
                    }

                    hingedescendantparts.push_back( descpart );
                }
            }
        }
    }

    if ( ntagfile > 0 )
    {
        string base_name = GetBasename( file_name );

        string base_path, base_fname;
        GetPathFile( base_name, base_path, base_fname );

        StringUtil::change_space_to_underscore( base_fname );
        string base_path_nospace = base_path + "/" + base_fname;

        string taglist_name = base_name + ".ALL.taglist";
        string csf_taglist_name = base_name + ".ControlSurfaces.taglist";
        string hinge_taglist_name = base_name + ".Hinges.taglist";

        FILE* taglist_fid = fopen( taglist_name.c_str(), "w" );
        FILE* csf_taglist_fid = nullptr;
        if ( ncsffile > 0 )
        {
            csf_taglist_fid = fopen( csf_taglist_name.c_str(), "w" );
        }

        FILE* hinge_taglist_fid = nullptr;
        if ( nhingefile > 0 )
        {
            hinge_taglist_fid = fopen( hinge_taglist_name.c_str(), "w" );
        }

        if ( taglist_fid )
        {
            all_fnames.push_back( taglist_name );

            fprintf( taglist_fid, "%d\n", ntagfile );

            if ( csf_taglist_fid )
            {
                all_fnames.push_back( csf_taglist_name );
                fprintf( csf_taglist_fid, "%d\n", ncsffile );
            }

            for ( int ipart = 0; ipart < partvec.size(); ipart++ )
            {
                int part = partvec[ ipart ];

                for ( int iss = 0; iss < ssurfs.size(); iss++ )
                {
                    SubSurface *ssurf = ssurfs[iss];
                    int tag = ssurf->m_Tag;

                    if ( ExistPartAndTag( part, tag ) )
                    {
                        vector < int > parttag;
                        parttag.push_back( part );
                        parttag.push_back( tag );

                        string str = m_TagNames[ part ];
                        string gname;
                        string sname;
                        StringUtil::split_comp_tag_name( str, gname, sname );

                        StringUtil::change_space_to_underscore( gname );
                        StringUtil::change_space_to_underscore( sname );

                        string tname = m_TagNames[tag];
                        StringUtil::change_space_to_underscore( tname );

                        string ptagname = gname + sname + "_" + tname;

                        string tagfile_name = base_path_nospace + "." + ptagname + ".tag";
                        string tagfile_localname = base_fname + "." + ptagname;

                        fprintf( taglist_fid, "%s\n", tagfile_localname.c_str() );

                        if ( csf_taglist_fid )
                        {
                            if ( ssurf->GetType() == vsp::SS_CONTROL )
                            {
                                fprintf( csf_taglist_fid, "%s\n", tagfile_localname.c_str() );
                            }
                        }

                        FILE* fid = fopen( tagfile_name.c_str(), "w" );
                        if ( fid )
                        {
                            all_fnames.push_back( tagfile_name );

                            // Iterate through meshes coarse to fine.
                            for ( int imesh = m_MeshVec.size() - 1; imesh >= 0; imesh-- )
                            {
                                PGMesh *pgm = m_MeshVec[imesh];
                                pgm->WriteTagFile( fid, part, tag );
                            }

                            fclose( fid );
                        }
                    }
                }
            }
            if ( csf_taglist_fid )
            {
                fclose( csf_taglist_fid );
            }

            if ( hinge_taglist_fid )
            {
                all_fnames.push_back( hinge_taglist_name );
                fprintf( hinge_taglist_fid, "%d\n", nhingefile );
            }

            for ( int ihinge = 0; ihinge < nhingefile; ihinge++ )
            {
                Geom * g = veh->FindGeom( hinges[ ihinge ] );
                if ( g )
                {
                    string hingename = g->GetName() + "_Hinge";
                    // The taglist records the space-substituted name, so the file has to be
                    // written under that same name -- and under the space-substituted path --
                    // or the reader cannot find it.  This is what the part tags above do.
                    StringUtil::change_space_to_underscore( hingename );

                    string tagfile_name = base_path_nospace + "." + hingename + ".tag";
                    string tagfile_localname = base_fname + "." + hingename;

                    fprintf( taglist_fid, "%s\n", tagfile_localname.c_str() );

                    if ( hinge_taglist_fid )
                    {
                        fprintf( hinge_taglist_fid, "%s\n", tagfile_localname.c_str() );
                    }

                    FILE* fid = fopen( tagfile_name.c_str(), "w" );
                    if ( fid )
                    {
                        all_fnames.push_back( tagfile_name );

                        // Iterate through meshes coarse to fine.
                        for ( int imesh = m_MeshVec.size() - 1; imesh >= 0; imesh-- )
                        {
                            PGMesh *pgm = m_MeshVec[imesh];
                            pgm->WriteTagFile( fid, hingedescendantparts[ ihinge ] );
                        }

                        fclose( fid );
                    }
                }
            }
            if ( hinge_taglist_fid )
            {
                fclose( hinge_taglist_fid );
            }

            fclose( taglist_fid );
        }
        else
        {
            // These two were opened before the block above, so they have to be closed
            // even when the main list could not be opened and that block never ran.
            if ( csf_taglist_fid )
            {
                fclose( csf_taglist_fid );
            }
            if ( hinge_taglist_fid )
            {
                fclose( hinge_taglist_fid );
            }
        }
    }
}

//==== Write Key File ====//
void PGMulti::WriteVSPGEOMKeyFile( const string & file_name, vector < string > &all_fnames )
{
    // figure out basename
    string base_name = GetBasename( file_name );
    string key_name = base_name + ".vkey";

    FILE* fid = fopen( key_name.c_str(), "w" );
    if ( !fid )
    {
        return;
    }

    all_fnames.push_back( key_name );

    // Count the parts themselves, not the tag combos that happen to hold a single tag.  A
    // part whose subsurfaces cover it completely owns no such combo, and went uncounted and
    // undeclared while the tag section below still referred to it.
    vector < int > partvec;
    MakePartList( partvec );

    // A part indexes the component arrays as part - 1.  Anything that does not is dropped
    // here, before the count is taken, so that the number written in the header and the
    // number of lines written below cannot disagree -- the reader takes the header at its
    // word and reads exactly that many.  This is the same filter
    // SubSurfaceMgrSingleton::WriteVSPGEOMKeyFile applies; m_ThickVec and its neighbours
    // here are copies of the very arrays it is protecting.
    vector < int > goodparts;
    goodparts.reserve( partvec.size() );
    for ( int i = 0 ; i < ( int )partvec.size() ; i++ )
    {
        if ( partvec[i] >= 1 && partvec[i] <= ( int )m_ThickVec.size() )
        {
            goodparts.push_back( partvec[i] );
        }
    }
    partvec = goodparts;

    int npart = partvec.size();

    // Write Out Header Information
    fprintf( fid, "# VSPGEOM v3 Tag Key File\n" );
    fprintf( fid, "%s\n", file_name.c_str() ); // Write out the file that this key information is for

    // Build GeomID set to have unique integer index instead of GeomID.
    std::set< string, std::greater< string > > gids;

    auto pairgreaterless = []( const std::pair< string, int > &a, const std::pair< string, int > &b )
    {
        if ( a.first != b.first )
        {
            return a.first > b.first;
        }
        return a.second < b.second;
    };
    std::set < std::pair< string, int >, decltype( pairgreaterless ) >  gcset( pairgreaterless );

    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        string gid_bare = SubSurfaceMgrSingleton::BareGeomID( GetTagIDs( m_TagKeys[i] ) );
        gids.insert( gid_bare );

        int part = GetPart( m_TagKeys[i] );
        int copyindex = GetCopyIndex( part );

        // This resets copyindex for any geom with only one main surface.  This is usually the case.
        // Consequently, geomcopy# will follow geom# except when there are multiple main surfaces (propellers).
        // This provides a numbering where multiple blades of a prop are grouped together, but symmetrical propellers
        // are numbered separately.  However, symmetrical wings (and other nmain==1 geoms) are numbered together.
        // This substitution needs to be done every place we insert (here) or lookup based on copyindex.
        Geom *g = VehicleMgr.GetVehicle()->FindGeom( gid_bare );
        if ( g )
        {
            if ( g->GetNumMainSurfs() == 1 )
            {
                copyindex = 0;
            }
        }

        gcset.insert( std::pair< string, int >( gid_bare, copyindex ) );
    }

    fprintf( fid, "%d\n", npart );
    fprintf( fid, "\n" );

    fprintf( fid, "# part#,geom#,surf#,gname,gid,thick,plate,copy#,geomcopy#\n" );


    for ( int i = 0 ; i < npart ; i++ )
    {
        int part = partvec[i];

        string gname, snum;
        SubSurfaceMgrSingleton::SplitCompName( GetPartName( part ), gname, snum );

        // A part whose name carries no _Surf token has no surface number -- a CFDMesh wake,
        // the symmetry plane and the far field are all named that way.  The field is written
        // as zero rather than left empty, because the reader splits this line on commas with
        // strtok, which runs empty fields together and would shift every later field along.
        // Zero is what the reader already made of the value it used to be given here, which
        // was a fragment of the name rather than a number at all.
        if ( snum.empty() )
        {
            snum = "0";
        }

        string gid_bare = SubSurfaceMgrSingleton::BareGeomID( GetPartID( part ) );

        // Lookup Geom number
        int gnum = distance( gids.begin(), gids.find( gid_bare ) );

        int thickthin = GetThickThin( part );

        int plate = GetPlate( part ) + 1; // (-1=S, 0=V,C, 1=H) + 1
        int copyindex = GetCopyIndex( part );
        int copylookup = copyindex;

        // This resets copyindex for any geom with only one main surface.  This is usually the case.
        // Consequently, geomcopy# will follow geom# except when there are multiple main surfaces (propellers).
        // This provides a numbering where multiple blades of a prop are grouped together, but symmetrical propellers
        // are numbered separately.  However, symmetrical wings (and other nmain==1 geoms) are numbered together.
        // This substitution needs to be done every place we insert or lookup (here) based on copyindex.
        Geom *g = VehicleMgr.GetVehicle()->FindGeom( gid_bare );
        if ( g )
        {
            if ( g->GetNumMainSurfs() == 1 )
            {
                copylookup = 0;
            }
        }

        int gcnum = distance( gcset.begin(), gcset.find( std::pair< string, int > ( gid_bare, copylookup ) ) );

        int type = GetType( part );

        if ( type != vsp::NORMAL_SURF && plate != 0 )  // Not NORMAL and Not a S -- i.e. WING and C
        {
            plate = 3;
        }
        // At this point, plate = 0 = S, 1 = V, 2 = H, 3 = C

        // Write tag number and surface list to file
        fprintf( fid, "%d,%d,%s,%s,%s,%d,%d,%d,%d\n", part, gnum, snum.c_str(), gname.c_str(), gid_bare.c_str(), thickthin, plate, copyindex + 1, gcnum + 1 );
    }

    fprintf( fid, "\n" );
    fprintf( fid, "%d\n", (int)( m_SingleTagMap.size() - 1 ) ); // Total number of tags ( the minus 1 is from the dummy tags )
    fprintf( fid, "\n" );

    fprintf( fid, "# tag#,part#,ssname1,ssname2,...,ssid1,ssid2,...\n" );

    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        int tag = GetTag( m_TagKeys[i] );
        int part = GetPart( m_TagKeys[i] );

        string comp_list = GetTagNames( m_TagKeys[i] );

        string ssnames, ssids;

        // Find position of first comma
        int cpos = comp_list.find( "," );
        if ( cpos != std::string::npos )
        {
            ssnames = comp_list.substr( cpos );
        }

        string id_list = GetTagIDs( m_TagKeys[i] );

        // Find position of first comma
        cpos = id_list.find( "," );
        if ( cpos != std::string::npos )
        {
            ssids = id_list.substr( cpos );
        }

        // Write tag number and surface list to file
        fprintf( fid, "%d,%d", tag, part );

        // Write subsurface information if there is any
        if( !ssnames.empty() )
        {
            // ssnames and ssids have leading commas
            fprintf( fid, "%s%s\n", ssnames.c_str(), ssids.c_str() );
        }
        else
        {
            fprintf( fid, "\n" );
        }
    }
    fclose( fid );
}

string PGMulti::GetTagNames( const vector<int> & tags )
{
    string comp_list;
    unordered_map< int, string >::iterator si;

    int tag = GetTag( tags );

    if ( tag == -1 )
    {
        comp_list = "Error_Tag";
        return comp_list;
    }
    else
    {
        for ( int i = 0 ; i < ( int )tags.size() ; i++ )
        {
            si = m_TagNames.find( tags[i] );

            if ( si == m_TagNames.end() )
            {
                comp_list += ",Error_SubSurf";
            }
            else if ( si != m_TagNames.end() )
            {
                comp_list += "," + si->second ;
            }

            // Remove leading comma on first loop
            if ( i == 0 )
            { comp_list.erase( comp_list.begin(), comp_list.begin() + 1 ); }
        }
    }

    return comp_list;
}

string PGMulti::GetTagNames( const int indx )
{
    if ( indx < m_TagKeys.size() && indx >= 0 )
    {
        return GetTagNames( m_TagKeys[indx] );
    }
    return string( "Error_Tag" );
}

string PGMulti::GetTagIDs( const vector<int>& tags )
{
    string comp_list;
    unordered_map< int, string >::iterator si;

    int tag = GetTag( tags );

    if ( tag == -1 )
    {
        comp_list = "Error_Tag";
        return comp_list;
    }
    else
    {
        for ( int i = 0; i < (int)tags.size(); i++ )
        {
            si = m_TagIDs.find( tags[i] );

            if ( si == m_TagIDs.end() )
            {
                comp_list += ",Error_SubSurf";
            }
            else if ( si != m_TagIDs.end() )
            {
                comp_list += "," + si->second;
            }

            // Remove leading comma on first loop
            if ( i == 0 )
            {
                comp_list.erase( comp_list.begin(), comp_list.begin() + 1 );
            }
        }
    }

    return comp_list;
}

string PGMulti::GetTagIDs( const int indx )
{
    if ( indx < m_TagKeys.size() && indx >= 0 )
    {
        return GetTagIDs( m_TagKeys[indx] );
    }
    return string( "Error_Tag" );
}

string PGMulti::GetPartName( int part )
{
    unordered_map< int, string >::iterator si = m_TagNames.find( part );

    if ( si == m_TagNames.end() )
    {
        return string( "Error_Part" );
    }

    return si->second;
}

string PGMulti::GetPartID( int part )
{
    unordered_map< int, string >::iterator si = m_TagIDs.find( part );

    if ( si == m_TagIDs.end() )
    {
        return string( "Error_Part" );
    }

    return si->second;
}

string PGMulti::GetGID( const int& tag )
{
    string id_list = GetTagIDs( tag - 1 );

    // Find position of token _Surf
    int spos = id_list.find( "_Surf" );
    string gid = id_list.substr( 0, spos );
    string gid_bare = gid.substr( 0, 10 );

    return gid_bare;
}

bool PGMulti::MatchAnyPart( const vector < int > & tags, const vector < int > &parts )
{
    if ( !tags.empty() )
    {
        return vector_contains_val( parts, tags[0] );
    }
    return false;
}

bool PGMulti::MatchAnyPart( int singletag, const vector < int > &parts ) const
{
    if ( singletag >= 1 && singletag <= ( int )m_TagKeys.size() )
    {
        return MatchAnyPart( m_TagKeys[ singletag - 1 ], parts );
    }
    return false;
}

bool PGMulti::MatchPartAndTag( const vector < int > & tags, const int part, const int tag )
{
    if ( !tags.empty() )
    {
        if ( tags[0] == part )
        {
            if ( vector_contains_val( tags, tag ) )
            {
                return true;
            }
        }
    }
    return false;
}

bool PGMulti::MatchPartAndTag( const int singletag, const int part, const int tag ) const
{
    if ( singletag >= 1 && singletag <= ( int )m_TagKeys.size() )
    {
        return MatchPartAndTag( m_TagKeys[ singletag - 1 ], part, tag );
    }
    return false;
}

bool PGMulti::ExistPartAndTag( const int part, const int tag ) const
{
    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        if ( MatchPartAndTag( m_TagKeys[i], part, tag ) )
        {
            return true;
        }
    }
    return false;
}

void PGMulti::MakePartList( std::vector < int > & partvec ) const
{
    std::set< int > partset;
    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        if ( !m_TagKeys[i].empty() )
        {
            partset.insert( m_TagKeys[i][0] );
        }
    }

    partvec.clear();
    partvec.reserve( partset.size() );
    std::set< int >::iterator it;
    for ( it = partset.begin(); it != partset.end(); ++it )
    {
        partvec.push_back( *it );
    }
}

int PGMulti::GetTag( const vector<int> & tags )
{
    map< vector<int>, int >::iterator mi;
    mi = m_SingleTagMap.find( tags );

    if ( mi != m_SingleTagMap.end() )
    {
        return mi->second;
    }
    else
    {
        return -1;
    }
}

vector< int > PGMulti::GetTagVec( const int &tin )
{
    vector < int > ret;

    int t = tin;

    if ( t > 1000 )
    {
        t -= 1000;
    }

    t -= 1;

    if ( t >=0 && t < m_TagKeys.size() )
    {
        ret = m_TagKeys[ t ];
        if ( GetTag( ret ) == tin )
        {
            return ret;
        }
        printf( "Error in PGMesh::GetTagVec.  Unable to invert %d.\n", tin );
    }
    else
    {
        printf( "Error in PGMesh::GetTagVec.  Out of range %d.\n", tin );
    }

    return vector<int> { -1 };
}

int PGMulti::GetType( const int part ) const
{
    if ( part < 1 || part > ( int )m_TypeVec.size() )
    {
        return -1;
    }
    return m_TypeVec[ part - 1 ];
}

int PGMulti::GetPlate( const int part ) const
{
    if ( part < 1 || part > ( int )m_PlateVec.size() )
    {
        return -1;
    }
    return m_PlateVec[ part - 1 ];
}

int PGMulti::GetCopyIndex( int part ) const
{
    if ( part < 1 || part > ( int )m_CopyIndxVec.size() )
    {
        return -1;
    }
    return m_CopyIndxVec[ part - 1 ];
}

int PGMulti::GetThickThin( const int part ) const
{
    if ( part < 1 || part > ( int )m_ThickVec.size() )
    {
        return -1;
    }
    return m_ThickVec[ part - 1 ];
}

double PGMulti::GetWmin( const int part ) const
{
    if ( part < 1 || part > ( int )m_WminVec.size() )
    {
        return 0.0;
    }
    return m_WminVec[ part - 1 ];
}

double PGMulti::GetUscale( const int part ) const
{
    if ( part < 1 || part > ( int )m_UscaleVec.size() )
    {
        return 1.0;
    }
    return m_UscaleVec[ part - 1 ];
}

double PGMulti::GetWscale( const int part ) const
{
    if ( part < 1 || part > ( int )m_WscaleVec.size() )
    {
        return 1.0;
    }
    return m_WscaleVec[ part - 1 ];
}

int PGMulti::GetPart( const vector<int> & tags )
{
    if ( !tags.empty() )
    {
        return tags[0];
    }
    return -1;
}

int PGMulti::GetPart( int tag ) const
{
    if ( tag >= 1 && tag <= ( int )m_TagKeys.size() )
    {
        return GetPart( m_TagKeys[ tag - 1 ] );
    }
    return -1;
}

void PGMulti::GetPartData( vector < string > &gidvec, vector < int > &partvec, vector < int > &surfvec )
{
    gidvec.clear();
    partvec.clear();
    surfvec.clear();

    // Walk the parts themselves, for the same reason WriteVSPGEOMKeyFile does.
    vector < int > parts;
    MakePartList( parts );

    for ( int i = 0 ; i < ( int )parts.size() ; i++ )
    {
        int part = parts[i];

        string gname, snum;
        SubSurfaceMgrSingleton::SplitCompName( GetPartName( part ), gname, snum );

        gidvec.push_back( SubSurfaceMgrSingleton::BareGeomID( GetPartID( part ) ) );
        partvec.push_back( part );

        // SplitCompName reports no surface number for a name that does not carry the token,
        // and stoi throws on that rather than returning anything.  Nothing here is expected
        // to produce such a name -- only CFDMesh makes wakes, and CFDMesh does not build a
        // PGMulti -- but the previous code would have gone down on it, so it is answered.
        int sn = -1;

        try
        {
            sn = stoi( snum );
        }
        catch ( const std::exception &e )
        {
        }

        surfvec.push_back( sn );
    }
}

std::map< std::vector<int>, int > PGMulti::GetSingleTagMap() const
{
    return m_SingleTagMap;
}

unsigned int PGMulti::GetNumTags() const
{
    return m_SingleTagMap.size();
}

// A copy of table, numbering every tag combination tmv's triangles carry.  A table that does
// not hold them all -- an empty one, for a mesh that was never tagged -- has them added.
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
                if ( m_TagTable.GetTag( tj->m_SplitVec[s]->m_Tags ) == -1 )
                {
                    m_TagTable.AddCombo( tj->m_SplitVec[s]->m_Tags );
                    covered = false;
                }
            }
            if ( m_TagTable.GetTag( tj->m_Tags ) == -1 )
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

void PGMulti::Report()
{
    ResetPointNumbers();

    printf( "m_TagNames %d entries\n", (int)m_TagNames.size() );
    for ( auto it = m_TagNames.begin(); it != m_TagNames.end(); it++ )
    {
        printf( "%d %s\n", it->first, it->second.c_str() );
    }
    printf( "\n" );

    printf( "m_TagIDs %d entries\n", (int)m_TagIDs.size() );
    for ( auto it = m_TagIDs.begin(); it != m_TagIDs.end(); it++ )
    {
        printf( "%d %s\n", it->first, it->second.c_str() );
    }
    printf( "\n" );

    printf( "m_ThickVec %d entries\n", (int)m_ThickVec.size() );
    for ( int i = 0; i < m_ThickVec.size(); i++ )
    {
        printf( "%d %d\n", i, m_ThickVec[i] );
    }
    printf( "\n" );

    printf( "m_TypeVec %d entries\n", (int)m_TypeVec.size() );
    for ( int i = 0; i < m_TypeVec.size(); i++ )
    {
        printf( "%d %d\n", i, m_TypeVec[i] );
    }
    printf( "\n" );

    printf( "m_WminVec %d entries\n", (int)m_WminVec.size() );
    for ( int i = 0; i < m_WminVec.size(); i++ )
    {
        printf( "%d %g\n", i, m_WminVec[i] );
    }
    printf( "\n" );

    printf( "m_TagKeys %d entries\n", (int)m_TagKeys.size() );
    for ( int i = 0; i < m_TagKeys.size(); i++ )
    {
        printf( "%d     ", i + 1 );
        for ( int j = 0; j < m_TagKeys[i].size(); j++ )
        {
            printf( "%d ", m_TagKeys[i][j] );
        }
        printf( "\n" );
    }
    printf( "\n" );

    printf( "m_SingleTagMap %d entries\n", (int)m_SingleTagMap.size() );
    for ( auto it = m_SingleTagMap.begin(); it != m_SingleTagMap.end(); it++ )
    {
        printf( "%d     ", it->second );
        for ( int j = 0; j < (it->first).size(); j++ )
        {
            printf( "%d ", (it->first)[j] );
        }
        printf( "\n" );
    }
    printf( "\n" );

    printf( "GetGID( tag )\n" );
    for ( int i = 0; i < m_TagKeys.size(); i++ )
    {
        printf( "%d %s\n", i + 1, GetGID( i + 1 ).c_str() );
    }
    printf( "\n" );

    printf( "GetPart( tag )\n" );
    for ( int i = 0; i < m_TagKeys.size(); i++ )
    {
        printf( "%d %d\n", i + 1, GetPart( i + 1 ) );
    }
    printf( "\n" );


    PGMesh *pgm = GetActiveMesh();


    printf( "%10d   Nodes\n", (int)pgm->m_NodeList.size() );
    printf( "%10d   Edges\n", (int)pgm->m_EdgeList.size() );
    printf( "%10d   Faces\n", (int)pgm->m_FaceList.size() );

    int inode = 1; // Start numbering at 1
    list< PGNode* >::iterator n;
    for ( n = pgm->m_NodeList.begin() ; n != pgm->m_NodeList.end(); ++n )
    {
        inode++;
    }


    printf( "Non-manifold edges\n" );
    int iedge = 1;
    list< PGEdge* >::iterator e;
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



    list< PGFace* >::iterator f;
    for ( f = pgm->m_FaceList.begin() ; f != pgm->m_FaceList.end(); ++f )
    {

    }


    printf( "Done\n" );


}
