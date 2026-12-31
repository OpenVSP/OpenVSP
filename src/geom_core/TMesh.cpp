//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//******************************************************************************
//
//    External Geometry Class
//
//
//   J.R. Gloudemans - 11/12/03
//
//
//******************************************************************************

#ifdef WIN32
#define _HAS_STD_BYTE 0
#include <windows.h>
#endif

#include <climits>
#include <cmath>
#include <vector>
#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdarg>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <utility>
#include <new>

#include "Vehicle.h"

#include "TMesh.h"
#include "PGMesh.h"

#include "tri_tri_intersect.h"
#include "predicates.h"
#include "Mathematics/ConvexHull3.h"
#include "Mathematics/DistRay3Triangle3.h"
#include "Mathematics/DistPointTriangle.h"
#include "Mathematics/DistTriangle3Triangle3.h"
#include "Mathematics/Ray.h"
#include "Mathematics/Triangle.h"

#include "Geom.h"
#include "PntNodeMerge.h"
#include "CoincidentPnts.h"

#include "triangle.h"
#include "triangle_api.h"

#include "VspUtil.h"

#include "delabella.h"
#include "StlHelper.h"
#include "Parm.h"
#include "SubSurface.h"
#include "Vec2d.h"
#include "XmlUtil.h"


//===============================================//
//                  TNode
//===============================================//
TNode::TNode()
{
    m_ID = -1;
//  mapNode = 0;
    m_IsectFlag = 0;
    m_XYZFlag = true; // true if xyz
    m_CoordInfo = HAS_UNKNOWN;
    m_UWPnt = vec3d( -1, -1, 0 );
}

TNode::~TNode()
{


}

void TNode::CopyFrom( const TNode* node )
{
    m_Pnt = node->m_Pnt;
    m_UWPnt = node->m_UWPnt;
    m_XYZFlag = node->GetXYZFlag();
    m_CoordInfo = node->GetCoordInfo();
    m_IsectFlag = node->m_IsectFlag;
    m_ID = node->m_ID;
}

void TNode::MakePntUW()
{
    if ( m_XYZFlag )
    {
        std::swap( m_Pnt, m_UWPnt );
        m_XYZFlag = false;
    }
}

void TNode::MakePntXYZ()
{
    if( !m_XYZFlag )
    {
        std::swap( m_Pnt, m_UWPnt );
        m_XYZFlag = true;
    }
}

vec3d TNode::GetXYZPnt()
{
    if ( m_XYZFlag )
    {
        return m_Pnt;
    }
    else
    {
        return m_UWPnt;
    }
}

vec3d TNode::GetUWPnt()
{
    if ( !m_XYZFlag )
    {
        return m_Pnt;
    }
    else
    {
        return m_UWPnt;
    }
}

void TNode::SetXYZPnt( const vec3d & pnt )
{
    if ( m_XYZFlag )
    {
        m_Pnt = pnt;
    }
    else
    {
        m_UWPnt = pnt;
    }

    m_CoordInfo |= HAS_XYZ;
}

void TNode::SetUWPnt( const vec3d & pnt )
{
    if ( !m_XYZFlag )
    {
        m_Pnt = pnt;
    }
    else
    {
        m_UWPnt = pnt;
    }

    m_CoordInfo |= HAS_UW;
}

bool TNode::OnBoundary()
{
    for ( int t = 0; t < m_TriVec.size(); t++ )
    {
        if ( m_TriVec[t]->OnBoundary( this ) )
        {
            return true;
        }
    }
    return false;
}

vec3d TNode::CompNorm()
{
    vec3d nsum;
    double Asum = 0.0;
    for ( int t = 0; t < m_TriVec.size(); t++ )
    {
        double a = m_TriVec[t]->ComputeArea();
        vec3d n = m_TriVec[t]->CompNorm();

        Asum += a;
        nsum += n * a;
    }
    nsum *= 1.0/Asum;
    nsum.normalize();
    return nsum;
}

//=======================================================================//
//===================            TEdge          =========================//
//=======================================================================//

TEdge::TEdge()
{
    m_N0 = m_N1 = 0;
    m_ParTri = nullptr;
    m_Tri0 = m_Tri1 = nullptr;
}

TEdge::TEdge( TNode* n0, TNode* n1, TTri* par_tri )
{
    m_N0 = n0;
    m_N1 = n1;
    m_ParTri = par_tri;
    m_Tri0 = m_Tri1 = nullptr;
}

void TEdge::SwapEdgeDirection()
{
    TNode * ntmp = m_N1;
    m_N1 = m_N0;
    m_N0 = ntmp;
}

// Sort edges in increasing U (du > 0)
void TEdge::SortNodesByU()
{
    double du = m_N1->m_UWPnt.x() - m_N0->m_UWPnt.x();
    if ( du < 0 )
    {
        SwapEdgeDirection();
    }
}

TTri* TEdge::GetOtherTri( TTri *t )
{
    if ( t == m_Tri0 )
    {
        return m_Tri1;
    }
    else if ( t == m_Tri1 )
    {
        return m_Tri0;
    }

    return NULL;
}

TTri* TEdge::OtherTri( TTri* t )
{
    if ( t )
    {
        if ( m_Tri0 && m_Tri0 == t )
        {
            return m_Tri1;
        }

        if ( m_Tri1 && m_Tri1 == t )
        {
            return m_Tri0;
        }
    }
    return NULL;
}

bool TEdge::UsesNode( TNode *n )
{
    if ( m_N0 == n || m_N1 == n )
    {
        return true;
    }
    return false;
}

void TEdge::ReplaceTri( TTri *told, TTri *tnew )
{
    if ( m_Tri0 == told )
    {
        m_Tri0 = tnew;
    }

    if ( m_Tri1 == told )
    {
        m_Tri1 = tnew;
    }
}

bool TEdge::DuplicateEdge( TEdge * other )
{
    if ( other->UsesNode( m_N0 ) &&
         other->UsesNode( m_N1 ) )
    {
        return true;
    }
    return false;
}

TISectEdge::TISectEdge()
{
    m_OtherTri = nullptr;
    for ( int i = 0 ; i < 2 ; i++ )
    {
        m_End[i].m_OwnLoc = ISECT_UNKNOWN;
        m_End[i].m_OwnIndex = -1;
        m_End[i].m_OtherLoc = ISECT_UNKNOWN;
        m_End[i].m_OtherIndex = -1;
        m_End[i].m_OntoEdge = false;
    }
}

//=======================================================================//
//=======================================================================//
//=======================================================================//
TetraMassProp::TetraMassProp( const string& id, double denIn, const vec3d& p0, const vec3d& p1, const vec3d& p2, const vec3d& p3 )
{
    m_CompId = id;
    m_Density = denIn;

    m_v0 = vec3d( 0, 0, 0 );
    m_v1 = p1 - p0;
    m_v2 = p2 - p0;
    m_v3 = p3 - p0;

    m_CG = m_v1 + m_v2 + m_v3;
    m_CG = ( m_CG * 0.25 ) + p0;

    m_Vol  = tetra_volume( m_v1, m_v2, m_v3 );
    m_Mass = m_Density * m_Vol;

    vector < double > vx = { m_v1.x() * m_v1.x(), m_v2.x() * m_v2.x(), m_v3.x() * m_v3.x(), m_v1.x() * m_v2.x(), m_v1.x() * m_v3.x(), m_v2.x() * m_v3.x() };
    double Ix = m_Mass / 10.0 * compsum( vx );

    vector < double > vy = { m_v1.y() * m_v1.y(), m_v2.y() * m_v2.y(), m_v3.y() * m_v3.y(), m_v1.y() * m_v2.y(), m_v1.y() * m_v3.y(), m_v2.y() * m_v3.y() };
    double Iy = m_Mass / 10.0 * compsum( vy );

    vector < double > vz = { m_v1.z() * m_v1.z(), m_v2.z() * m_v2.z(), m_v3.z() * m_v3.z(), m_v1.z() * m_v2.z(), m_v1.z() * m_v3.z(), m_v2.z() * m_v3.z() };
    double Iz = m_Mass / 10.0 * compsum( vz );

    m_Ixx = Iy + Iz;
    m_Iyy = Ix + Iz;
    m_Izz = Ix + Iy;

    vector < double > vxy1 = { m_v1.x() * m_v1.y(), m_v2.x() * m_v2.y(), m_v3.x() * m_v3.y() };
    vector < double > vxy2 = { m_v1.x() * m_v2.y(), m_v2.x() * m_v1.y(), m_v1.x() * m_v3.y(), m_v3.x() * m_v1.y(), m_v2.x() * m_v3.y(), m_v3.x() * m_v2.y() };
    m_Ixy = m_Mass / 20.0 * ( 2.0 * compsum( vxy1 ) + compsum( vxy2 ) );

    vector < double > vyz1 = { m_v1.y() * m_v1.z(), m_v2.y() * m_v2.z(), m_v3.y() * m_v3.z() };
    vector < double > vyz2 = { m_v1.y() * m_v2.z(), m_v2.y() * m_v1.z(), m_v1.y() * m_v3.z(), m_v3.y() * m_v1.z(), m_v2.y() * m_v3.z(), m_v3.y() * m_v2.z() };
    m_Iyz = m_Mass / 20.0 * ( 2.0 * compsum( vyz1 ) + compsum( vyz2 ) );

    vector < double > vxz1 = { m_v1.x() * m_v1.z(), m_v2.x() * m_v2.z(), m_v3.x() * m_v3.z()};
    vector < double > vxz2 = { m_v1.x() * m_v2.z(), m_v2.x() * m_v1.z(), m_v1.x() * m_v3.z(), m_v3.x() * m_v1.z(), m_v2.x() * m_v3.z(), m_v3.x() * m_v2.z() };
    m_Ixz = m_Mass / 20.0 * ( 2.0 * compsum( vxz1 ) + compsum( vxz2 ) );

    // The integrals above are taken about p0, which is the origin of the local vectors.
    // Shift them to the centroid: that is where a parallel axis term has to start from,
    // and it is the convention every consumer uses -- TriShellMassProp below stores its
    // moments about its own centroid, and SetDistributedMass takes them that way too.
    vec3d c = ( m_v1 + m_v2 + m_v3 ) * 0.25;
    m_Ixx -= m_Mass * ( c.y() * c.y() + c.z() * c.z() );
    m_Iyy -= m_Mass * ( c.x() * c.x() + c.z() * c.z() );
    m_Izz -= m_Mass * ( c.x() * c.x() + c.y() * c.y() );
    m_Ixy -= m_Mass * c.x() * c.y();
    m_Iyz -= m_Mass * c.y() * c.z();
    m_Ixz -= m_Mass * c.x() * c.z();
}

void TetraMassProp::SetDistributedMass( double massIn, const vec3d& cgIn, const double & IxxIn, const double & IyyIn, const double & IzzIn,
                                                                          const double & IxyIn, const double & IxzIn, const double & IyzIn, Matrix4d transMatIn )
{
    m_CompId = "NONE";
    m_Density = 0.0;
    m_CG = transMatIn.xform( cgIn );
    m_Vol  = 0.0;
    m_Mass = massIn;

    double Idat[16];
    Matrix4d::setIdentity( Idat );

    Idat[0] = IxxIn;
    Idat[5] = IyyIn;
    Idat[10] = IzzIn;

    Idat[4] = Idat[1] = -IxyIn;
    Idat[8] = Idat[2] = -IxzIn;
    Idat[9] = Idat[6] = -IyzIn;

    Matrix4d Imat;
    Imat.initMat( Idat );

    transMatIn.zeroTranslations();
    transMatIn.affineInverse();

    Imat.matMult( transMatIn );
    transMatIn.affineInverse();
    Imat.postMult( transMatIn );

    Imat.getMat( Idat );

    m_Ixx = Idat[0];
    m_Iyy = Idat[5];
    m_Izz = Idat[10];

    m_Ixy = -Idat[1];
    m_Ixz = -Idat[2];
    m_Iyz = -Idat[6];
}

//=======================================================================//
//=======================================================================//
//=======================================================================//
TriShellMassProp::TriShellMassProp( const string& id, double mass_area_in, const vec3d& p0, const vec3d& p1, const vec3d& p2 )
{
    m_CompId = id;

    m_MassArea = mass_area_in;

    m_CG = ( p0 + p1 + p2 ) * ( 1.0 / 3.0 );

    m_v0 = p0 - m_CG;
    m_v1 = p1 - m_CG;
    m_v2 = p2 - m_CG;

    m_TriArea = area( m_v0, m_v1, m_v2 );

    m_Mass = m_TriArea * m_MassArea;

    // The second moments below are the exact integrals over a uniformly loaded
    // triangle, taken about the triangle's own centroid.  For a 2-simplex the
    // barycentric averages are <a*a> = 1/6 and <a*b> = 1/12, which give the 1/6
    // and 1/12 factors used here.  These constants used to be 1/10 and 1/20,
    // which are the corresponding values for a 3-simplex and belong to
    // TetraMassProp above; carrying them over to a triangle understated every
    // triangle's own inertia by a factor of 0.6.  The parallel axis terms
    // dominate, so the error was small, but it did not shrink as the mesh was
    // refined in the directions the user controls.  On the capped cylindrical
    // shell in APITestSuiteMassProp it left Iyy and Izz about 1% low.

    vector < double > vx = { m_v0.x() * m_v0.x(), m_v1.x() * m_v1.x(), m_v2.x() * m_v2.x(), m_v0.x() * m_v1.x(), m_v0.x() * m_v2.x(), m_v1.x() * m_v2.x() };
    double Ix = m_Mass / 6.0 * compsum( vx );

    vector < double > vy = { m_v0.y() * m_v0.y(), m_v1.y() * m_v1.y(), m_v2.y() * m_v2.y(), m_v0.y() * m_v1.y(), m_v0.y() * m_v2.y(), m_v1.y() * m_v2.y() };
    double Iy = m_Mass / 6.0 * compsum( vy );

    vector < double > vz = {m_v0.z() * m_v0.z(), m_v1.z() * m_v1.z(), m_v2.z() * m_v2.z(), m_v0.z() * m_v1.z(), m_v0.z() * m_v2.z(), m_v1.z() * m_v2.z() };
    double Iz = m_Mass / 6.0 * compsum( vz );

    m_Ixx = Iy + Iz;
    m_Iyy = Ix + Iz;
    m_Izz = Ix + Iy;

    vector < double > vxy1 = { m_v0.x() * m_v0.y(), m_v1.x() * m_v1.y(), m_v2.x() * m_v2.y() };
    vector < double > vxy2 = { m_v0.x() * m_v1.y(), m_v1.x() * m_v0.y(), m_v0.x() * m_v2.y(), m_v2.x() * m_v0.y(), m_v1.x() * m_v2.y(), m_v2.x() * m_v1.y() };
    m_Ixy = m_Mass / 12.0 * ( 2.0 * compsum( vxy1 ) + compsum( vxy2 ) );

    vector < double > vyz1 = { m_v0.y() * m_v0.z(), m_v1.y() * m_v1.z(), m_v2.y() * m_v2.z() };
    vector < double > vyz2 = { m_v0.y() * m_v1.z(), m_v1.y() * m_v0.z(), m_v0.y() * m_v2.z(), m_v2.y() * m_v0.z(), m_v1.y() * m_v2.z(), m_v2.y() * m_v1.z() };
    m_Iyz = m_Mass / 12.0 * ( 2.0 * compsum( vyz1 ) + compsum( vyz2 ) );

    vector < double > vxz1 = { m_v0.x() * m_v0.z(), m_v1.x() * m_v1.z(), m_v2.x() * m_v2.z() };
    vector < double > vxz2 = { m_v0.x() * m_v1.z(), m_v1.x() * m_v0.z(), m_v0.x() * m_v2.z(), m_v2.x() * m_v0.z(), m_v1.x() * m_v2.z(), m_v2.x() * m_v1.z() };
    m_Ixz = m_Mass / 12.0 * ( 2.0 * compsum( vxz1 ) + compsum( vxz2 ) );


}


//===============================================//
//===============================================//
//===============================================//
//===============================================//
//                  TTri
//===============================================//
//===============================================//
//===============================================//
//===============================================//

TTri::TTri( TMesh* tmesh )
{
    static int cnt = 0;
    cnt++;
//printf("Tri Construct Cnt = %d \n", cnt);
    m_E0 = m_E1 = m_E2 = 0;
    m_N0 = m_N1 = m_N2 = 0;
    m_IgnoreTriFlag = false;
    m_InvalidFlag  = false;
    m_ContactFlag = false;
    m_AlongISectMask = 0;
    m_Density = 1.0;
    m_TMesh = tmesh;
    m_PEArr[0] = m_PEArr[1] = m_PEArr[2] = nullptr;
    m_iQuad = -1;
    m_ID = -1;
    m_jref = 0;
    m_kref = 0;
    m_FanID = -1;
}

TTri::~TTri()
{
    static int cnt = 0;
    cnt++;
//printf("Tri Destruct Cnt = %d \n", cnt);
    int i;

    //==== Delete Split Edges ====//
    for ( i = 0 ; i < ( int )m_EVec.size() ; i++ )
    {
        delete m_EVec[i];
    }

    //==== Delete Perimeter Edges ====//
    for ( i = 0 ; i < 3 ; i++ )
    {
        delete m_PEArr[i];
    }

    //==== Delete Nodes - Not First 3 ====//
    for ( i = 3 ; i < ( int )m_NVec.size() ; i++ )
    {
        delete m_NVec[i];
    }

    //==== Delete Sub Tris ====//
    for ( i = 0 ; i < ( int )m_SplitVec.size() ; i++ )
    {
        delete m_SplitVec[i];
    }

    for ( i = 0 ; i < ( int )m_ISectEdgeVec.size() ; i++ )
    {
        delete m_ISectEdgeVec[i]->m_N0;
        delete m_ISectEdgeVec[i]->m_N1;
        delete m_ISectEdgeVec[i];
    }

}

bool TTri::CleanupEdgeVec()
{
    bool unexpected = false;
    //==== Delete Split Edges ====//
    for ( int i = 0 ; i < ( int )m_EVec.size() ; i++ )
    {
        delete m_EVec[i];
        unexpected = true;
    }
    m_EVec.clear();
    return unexpected;
}

void TTri::CopyFrom( const TTri* tri )
{
    m_N0 = new TNode();
    m_N1 = new TNode();
    m_N2 = new TNode();

    m_N0->CopyFrom( tri->m_N0 );
    m_N1->CopyFrom( tri->m_N1 );
    m_N2->CopyFrom( tri->m_N2 );

    CopyDataFrom( tri );
}

void TTri::CopyDataFrom( const TTri* tri )
{
    m_Norm = tri->m_Norm;
    m_Density = tri->m_Density;
    m_Tags = tri->m_Tags;
    m_GeomID = tri->m_GeomID;
    m_InvalidFlag = tri->m_InvalidFlag;
    m_IgnoreTriFlag = tri->m_IgnoreTriFlag;
    m_iQuad = tri->m_iQuad;
    m_jref = tri->m_jref;
    m_kref = tri->m_kref;
    m_FanID = tri->m_FanID;
    m_ID = tri->m_ID;
}

void TTri::BuildPermEdges()
{
    if ( m_PEArr[0] )
    {
        for ( int i = 0 ; i < 3 ; i++ )
        {
            delete m_PEArr[i];
            m_PEArr[i] = nullptr;
        }
    }
    if ( m_N0 != nullptr && m_N1 != nullptr && m_N2 != nullptr )
    {
        m_PEArr[0] = new TEdge( m_N0, m_N1, this );
        m_PEArr[1] = new TEdge( m_N1, m_N2, this );
        m_PEArr[2] = new TEdge( m_N2, m_N0, this );
    }
}

vec3d TTri::CompNorm()
{
    vec3d p10 = m_N1->m_Pnt - m_N0->m_Pnt;
    vec3d p20 = m_N2->m_Pnt - m_N0->m_Pnt;
    vec3d cnorm = cross( p10, p20 );
    cnorm.normalize();
    m_Norm = cnorm;
    return cnorm;
}

vec3d TTri::CompPnt( const vec3d & uw_pnt )
{
    if ( m_TMesh )
    {
        return m_TMesh->CompPnt( uw_pnt );
    }

    return vec3d();
}

vec3d TTri::CompUW( const vec3d & pnt )
{
    double len = m_TMesh->m_ModelLen;
    vec3d w = BarycentricWeights( m_N0->m_Pnt, m_N1->m_Pnt, m_N2->m_Pnt, pnt, 1.0e-12 * ( len * len ) );
    vec3d uw = w.v[0] * m_N0->m_UWPnt + w.v[1] * m_N1->m_UWPnt + w.v[2] * m_N2->m_UWPnt;

    return uw;
}

bool TTri::MergeSharedEdges( TTri* t )
{
    // Squared distance.
    double tol = 1.0e-9 * m_TMesh->m_ModelLen;
    tol = tol * tol;

    if ( MatchMergeEdge( m_N0, m_N1, t->m_N0, t->m_N1, tol ) )
    {
        return true;
    }
    if ( MatchMergeEdge( m_N0, m_N1, t->m_N1, t->m_N2, tol ) )
    {
        return true;
    }
    if ( MatchMergeEdge( m_N0, m_N1, t->m_N0, t->m_N2, tol ) )
    {
        return true;
    }
    if ( MatchMergeEdge( m_N1, m_N2, t->m_N0, t->m_N1, tol ) )
    {
        return true;
    }
    if ( MatchMergeEdge( m_N1, m_N2, t->m_N1, t->m_N2, tol ) )
    {
        return true;
    }
    if ( MatchMergeEdge( m_N1, m_N2, t->m_N0, t->m_N2, tol ) )
    {
        return true;
    }
    if ( MatchMergeEdge( m_N0, m_N2, t->m_N0, t->m_N1, tol ) )
    {
        return true;
    }
    if ( MatchMergeEdge( m_N0, m_N2, t->m_N1, t->m_N2, tol ) )
    {
        return true;
    }
    if ( MatchMergeEdge( m_N0, m_N2, t->m_N0, t->m_N2, tol ) )
    {
        return true;
    }

    return false;
}

bool TTri::MatchMergeEdge( TNode* n0, TNode* n1, TNode* nA, TNode* nB, double tol )
{
    if ( dist_squared( n0->m_Pnt, nA->m_Pnt ) < tol && dist_squared( n1->m_Pnt, nB->m_Pnt ) < tol )
    {
        n0->m_Pnt = ( n0->m_Pnt + nA->m_Pnt ) * 0.5;
        nA->m_Pnt = n0->m_Pnt;
        n1->m_Pnt = ( n1->m_Pnt + nB->m_Pnt ) * 0.5;
        nB->m_Pnt = n1->m_Pnt;
        return true;
    }
    if ( dist_squared( n0->m_Pnt, nB->m_Pnt ) < tol && dist_squared( n1->m_Pnt, nA->m_Pnt ) < tol )
    {
        n0->m_Pnt = ( n0->m_Pnt + nB->m_Pnt ) * 0.5;
        nB->m_Pnt = n0->m_Pnt;
        n1->m_Pnt = ( n1->m_Pnt + nA->m_Pnt ) * 0.5;
        nA->m_Pnt = n1->m_Pnt;
        return true;
    }

    return false;
}

bool TTri::ShareEdge( TTri* t )
{
    // Squared distance.
    double tol = 1.0e-6 * m_TMesh->m_ModelLen;
    tol = tol * tol;

    int nmatch = 0;

    if ( dist_squared( m_N0->m_Pnt, t->m_N0->m_Pnt ) < tol )
    {
        nmatch++;
    }
    else
    {
        if ( dist_squared( m_N0->m_Pnt, t->m_N1->m_Pnt ) < tol )
        {
            nmatch++;
        }
        else
        {
            if ( dist_squared( m_N0->m_Pnt, t->m_N2->m_Pnt ) < tol )
            {
                nmatch++;
            }
        }
    }

    if ( dist_squared( m_N1->m_Pnt, t->m_N0->m_Pnt ) < tol )
    {
        nmatch++;
    }
    else
    {
        if ( dist_squared( m_N1->m_Pnt, t->m_N1->m_Pnt ) < tol )
        {
            nmatch++;
        }
        else
        {
            if ( dist_squared( m_N1->m_Pnt, t->m_N2->m_Pnt ) < tol )
            {
                nmatch++;
            }
        }
    }

    if ( dist_squared( m_N2->m_Pnt, t->m_N0->m_Pnt ) < tol )
    {
        nmatch++;
    }
    else
    {
        if ( dist_squared( m_N2->m_Pnt, t->m_N1->m_Pnt ) < tol )
        {
            nmatch++;
        }
        else
        {
            if ( dist_squared( m_N2->m_Pnt, t->m_N2->m_Pnt ) < tol )
            {
                nmatch++;
            }
        }
    }

    if ( nmatch >= 2 )
    {
        return true;
    }

    return false;
}

bool TTri::MatchEdge( TNode* n0, TNode* n1, TNode* nA, TNode* nB, double tol )
{
    if ( dist_squared( n0->m_Pnt, nA->m_Pnt ) < tol && dist_squared( n1->m_Pnt, nB->m_Pnt ) < tol )
    {
        return true;
    }
    if ( dist_squared( n0->m_Pnt, nB->m_Pnt ) < tol && dist_squared( n1->m_Pnt, nA->m_Pnt ) < tol )
    {
        return true;
    }

    return false;
}

bool TTri::CheckEdge( TNode* n0, TNode* n1 )
{
    // Set up vector so we can loop through valid edges.
    vector < TEdge* > edges;
    if ( m_E0 ) edges.push_back( m_E0 );
    if ( m_E1 ) edges.push_back( m_E1 );
    if ( m_E2 ) edges.push_back( m_E2 );

    for ( int i = 0; i < edges.size(); i++ )
    {
        TEdge *e = edges[i];

        if ( e->m_N0 == n0 && e->m_N1 == n1 )
            return true;
        if ( e->m_N0 == n1 && e->m_N1 == n0 )
            return true;
    }
    return false;
}

void TTri::RemoveDuplicateEdges()
{
    vector < int > discard;
    for ( int ie = 0; ie < m_EVec.size(); ie++ )
    {
        for ( int je = ie + 1; je < m_EVec.size(); je++ )
        {
            if ( m_EVec[ ie ]->DuplicateEdge( m_EVec[ je ] ) )
            {
                discard.push_back( je );
                break;
            }
        }
    }

    vector< TEdge* > keep;

    for ( int ie = 0; ie < m_EVec.size(); ie++ )
    {
        if ( vector_contains_val( discard, ie ) )
        {
            delete m_EVec[ ie ];
        }
        else
        {
            keep.push_back( m_EVec[ ie ] );
        }
    }
    m_EVec = keep;
}

// Nodes a and b in address order.
static std::pair< TNode*, TNode* > OrderedNodePair( TNode* a, TNode* b )
{
    if ( std::less< TNode* >()( b, a ) )
    {
        return std::make_pair( b, a );
    }
    return std::make_pair( a, b );
}

// The last of the pieces sorted in from that starts at node n; the first piece when none does.
static int PieceFrom( const vector< std::pair< TNode*, int > > & from, TNode* n )
{
    vector< std::pair< TNode*, int > >::const_iterator it = std::upper_bound( from.begin(), from.end(), std::make_pair( n, INT_MAX ) );
    if ( it == from.begin() || ( it - 1 )->first != n )
    {
        return 0;
    }
    return ( it - 1 )->second;
}

// The nodes along each of tri's edges, from its first corner to its second, and the pieces between them,
// while m_EVec holds only the edges' pieces.
static void EdgeChains( TTri* tri, vector< TNode* > nodes[3], vector< int > pieces[3] )
{
    // Each piece by the node it starts from.
    vector< std::pair< TNode*, int > > from( tri->m_EVec.size() );
    for ( int j = 0 ; j < ( int )tri->m_EVec.size() ; j++ )
    {
        from[j] = std::make_pair( tri->m_EVec[j]->m_N0, j );
    }
    std::sort( from.begin(), from.end() );
    for ( int k = 0 ; k < 3 ; k++ )
    {
        nodes[k].clear();
        pieces[k].clear();
        TNode* cur = tri->GetTriNode( k );
        TNode* end = tri->GetTriNode( k + 1 );
        nodes[k].push_back( cur );
        while ( cur != end && ( int )pieces[k].size() < ( int )tri->m_EVec.size() )
        {
            int j = PieceFrom( from, cur );
            pieces[k].push_back( j );
            cur = tri->m_EVec[j]->m_N1;
            nodes[k].push_back( cur );
        }
    }
}

// Marks the pieces of one of the tri's edges between nodes a and b, both on that edge, as along an
// intersection edge.  False when no edge holds both.
static bool MarkEdgeRun( const vector< TNode* > nodes[3], const vector< int > pieces[3], TNode* a, TNode* b, vector< bool > & along )
{
    for ( int k = 0 ; k < 3 ; k++ )
    {
        int ia = -1;
        int ib = -1;
        for ( int n = 0 ; n < ( int )nodes[k].size() ; n++ )
        {
            if ( nodes[k][n] == a )
            {
                ia = n;
            }
            if ( nodes[k][n] == b )
            {
                ib = n;
            }
        }
        if ( ia >= 0 && ib >= 0 )
        {
            for ( int n = std::min( ia, ib ) ; n < std::max( ia, ib ) ; n++ )
            {
                along[ pieces[k][n] ] = true;
            }
            return true;
        }
    }
    return false;
}

// Whether the intersection named end k of intersection edge ie.
static bool ISectEndNamed( TISectEdge* ie, int k )
{
    const TISectEnd & end = ie->m_End[k];
    return end.m_OwnLoc != ISECT_UNKNOWN && end.m_OtherLoc != ISECT_UNKNOWN && ie->m_OtherTri;
}

// The name of end k of intersection edge ie of tri.  False when the intersection left it unnamed.
static bool ISectEndName( TTri* tri, TISectEdge* ie, int k, ISectName & name )
{
    const TISectEnd & end = ie->m_End[k];
    if ( !ISectEndNamed( ie, k ) )
    {
        return false;
    }
    TTri* o = ie->m_OtherTri;
    vec3d own[3] = { tri->m_N0->m_Pnt, tri->m_N1->m_Pnt, tri->m_N2->m_Pnt };
    vec3d other[3] = { o->m_N0->m_Pnt, o->m_N1->m_Pnt, o->m_N2->m_Pnt };
    return MakeISectName( own, end.m_OwnLoc, end.m_OwnIndex, other, end.m_OtherLoc, end.m_OtherIndex, name );
}

// A node of tri's split made by an intersection, at p and uw; its index in m_NVec.
static int AddISectNode( TTri* tri, const vec3d & p, const vec3d & uw )
{
    TNode* sn = new TNode();
    sn->m_IsectFlag = 1;
    tri->m_NVec.push_back( sn );
    sn->SetXYZPnt( p );
    sn->SetUWPnt( uw );
    return ( int )tri->m_NVec.size() - 1;
}

// A named end on an edge of the tri being split: its parameter along the edge, its name and its index.
struct TEdgeEnd
{
    double m_T;
    ISectName m_Name;
    int m_I;
};

static bool EdgeEndLess( const TEdgeEnd & a, const TEdgeEnd & b )
{
    if ( a.m_T != b.m_T )
    {
        return a.m_T < b.m_T;
    }
    if ( !ISectNameEqual( a.m_Name, b.m_Name ) )
    {
        return ISectNameLess( a.m_Name, b.m_Name );
    }
    return a.m_I < b.m_I;
}

// Splits the piece of the tri's edge that holds parameter t at node sn.  pieces lists the edge's pieces
// by the parameter each starts at, in order.
static void SplitEdgePiece( TTri* tri, vector< std::pair< double, TEdge* > > & pieces, double t, TNode* sn, vector< bool > & along )
{
    int j = 0;
    while ( j + 1 < ( int )pieces.size() && pieces[ j + 1 ].first <= t )
    {
        j++;
    }
    TEdge* piece = pieces[j].second;
    TEdge* se = new TEdge();
    se->m_N0 = piece->m_N0;
    se->m_N1 = sn;
    piece->m_N0 = sn;
    tri->m_EVec.push_back( se );
    along.push_back( false );
    pieces[j].second = se;
    pieces.insert( pieces.begin() + j + 1, std::make_pair( t, piece ) );
}

// Places the ends p of tri's intersection edges whose names put them at a corner or on an edge: a
// corner takes its node; the ends on an edge take one node per name, in order along it.  An end within
// tol of the node before it on the edge, or of the edge's corners, takes that node.  The nodes are made,
// and split the edge, in the order of the ends, each at the point of the end of least name that takes
// it.
static void PlaceNamedEdgeEnds( TTri* tri, const vector< vec3d > & p, const vector< vec3d > & uw, const vector< bool > & named,
                                const vector< ISectName > & names, double tol, vector< int > & match, vector< bool > & along )
{
    vector< TEdgeEnd > onEdge[3];
    for ( int i = 0 ; i < ( int )p.size() ; i++ )
    {
        if ( !named[i] )
        {
            continue;
        }
        const TISectEnd & end = tri->m_ISectEdgeVec[ i / 2 ]->m_End[ i % 2 ];
        int k = end.m_OwnIndex;
        if ( end.m_OwnLoc == ISECT_VERTEX )
        {
            match[i] = k;
        }
        else if ( end.m_OwnLoc == ISECT_EDGE )
        {
            // Along the edge from its lesser corner, as the tri across the edge measures it too.
            vec3d c0 = tri->GetTriNode( k )->m_Pnt;
            vec3d c1 = tri->GetTriNode( k + 1 )->m_Pnt;
            if ( ISectPntLess( c1, c0 ) )
            {
                std::swap( c0, c1 );
            }
            vec3d d = c1 - c0;
            TEdgeEnd ee;
            ee.m_T = dot( p[i] - c0, d ) / dot( d, d );
            ee.m_Name = names[i];
            ee.m_I = i;
            onEdge[k].push_back( ee );
        }
    }

    // The ends of one node lie together along an edge, in the order both tris on it see; first[i] is the
    // first end, in index order, that takes end i's node, side[i] and param[i] the edge and where along
    // it from the tri's own corner.
    vector< int > first( p.size(), -1 );
    vector< int > side( p.size(), -1 );
    vector< double > param( p.size(), 0.0 );
    for ( int k = 0 ; k < 3 ; k++ )
    {
        std::sort( onEdge[k].begin(), onEdge[k].end(), EdgeEndLess );
        int prev = -1;
        for ( int e = 0 ; e < ( int )onEdge[k].size() ; e++ )
        {
            int i = onEdge[k][e].m_I;
            side[i] = k;
            param[i] = onEdge[k][e].m_T;
            if ( ISectPntLess( tri->GetTriNode( k + 1 )->m_Pnt, tri->GetTriNode( k )->m_Pnt ) )
            {
                param[i] = 1.0 - param[i];
            }
            if ( prev >= 0 && ( ISectNameEqual( onEdge[k][e].m_Name, onEdge[k][ prev ].m_Name ) ||
                                dist( p[i], p[ onEdge[k][ prev ].m_I ] ) < tol ) )
            {
                int f = first[ onEdge[k][ prev ].m_I ];
                first[i] = std::min( f, i );
                for ( int q = prev ; q < e && i < f ; q++ )
                {
                    if ( first[ onEdge[k][q].m_I ] == f )
                    {
                        first[ onEdge[k][q].m_I ] = i;
                    }
                }
                continue;
            }
            if ( dist( p[i], tri->GetTriNode( k )->m_Pnt ) < tol )
            {
                match[i] = k;
                continue;
            }
            if ( dist( p[i], tri->GetTriNode( k + 1 )->m_Pnt ) < tol )
            {
                match[i] = ( k + 1 ) % 3;
                continue;
            }
            first[i] = i;
            prev = e;
        }
    }

    // The end of least name of each node, whose point the node takes, by the first end of the node.
    vector< int > least( p.size(), -1 );
    for ( int i = 0 ; i < ( int )p.size() ; i++ )
    {
        int f = first[i];
        if ( f >= 0 && ( least[f] < 0 || ISectNameLess( names[i], names[ least[f] ] ) ) )
        {
            least[f] = i;
        }
    }

    vector< std::pair< double, TEdge* > > pieces[3];
    for ( int k = 0 ; k < 3 ; k++ )
    {
        pieces[k].push_back( std::make_pair( 0.0, tri->m_EVec[k] ) );
    }
    for ( int i = 0 ; i < ( int )p.size() ; i++ )
    {
        int f = first[i];
        if ( f < 0 )
        {
            continue;
        }
        if ( f == i )
        {
            int l = least[i];
            match[i] = AddISectNode( tri, p[l], uw[l] );
            SplitEdgePiece( tri, pieces[ side[i] ], param[l], tri->m_NVec[ match[i] ], along );
        }
        else
        {
            match[i] = match[f];
        }
    }
}

// Places the ends p of tri's intersection edges whose names put them inside it, in order: an end takes
// the node of an earlier end of its name, else the first node already made within tol of it, else a
// new node.
static void PlaceNamedInsideEnds( TTri* tri, const vector< vec3d > & p, const vector< vec3d > & uw, const vector< bool > & named,
                                  const vector< ISectName > & names, double tol, vector< int > & match )
{
    vector< TEdgeEnd > inside;
    for ( int i = 0 ; i < ( int )p.size() ; i++ )
    {
        if ( named[i] && tri->m_ISectEdgeVec[ i / 2 ]->m_End[ i % 2 ].m_OwnLoc == ISECT_INTERIOR )
        {
            TEdgeEnd ee;
            ee.m_T = 0.0;
            ee.m_Name = names[i];
            ee.m_I = i;
            inside.push_back( ee );
        }
    }
    std::sort( inside.begin(), inside.end(), EdgeEndLess );

    // The first end of each end's name.
    vector< int > first( p.size(), -1 );
    for ( int e = 0 ; e < ( int )inside.size() ; e++ )
    {
        first[ inside[e].m_I ] = inside[e].m_I;
        if ( e > 0 && ISectNameEqual( inside[e].m_Name, inside[ e - 1 ].m_Name ) )
        {
            first[ inside[e].m_I ] = first[ inside[ e - 1 ].m_I ];
        }
    }

    for ( int i = 0 ; i < ( int )p.size() ; i++ )
    {
        if ( first[i] < 0 )
        {
            continue;
        }
        if ( first[i] != i )
        {
            match[i] = match[ first[i] ];
            continue;
        }
        for ( int j = 0 ; j < ( int )tri->m_NVec.size() ; j++ )
        {
            if ( dist( p[i], tri->m_NVec[j]->m_Pnt ) < tol )
            {
                match[i] = j;
                break;
            }
        }
        if ( match[i] == -1 )
        {
            match[i] = AddISectNode( tri, p[i], uw[i] );
        }
    }
}

//==== Split A Triangle Along Edges in ISectEdges Vec =====//
bool TTri::SplitTri( bool dumpCase )
{
    bool erflag = true;
    int i, j;
    double uvMinTol  = 1e-3; // was 1e-3
    double uvMaxTol  = 1.0 - uvMinTol;

    // Detect if currently in uw space
    bool uwflag = false;
    if ( !m_N0->GetXYZFlag() )
    {
        uwflag = true;
    }

    // Distances: a point on an edge or a node, and edges that cross; and the size of segment-distance
    // terms (length to the fourth) below which they are taken as zero.  Absolute in UW space,
    // relative to the model length in XYZ.
    double onEdgeTol = 1.0e-5;
    double crossTol = onEdgeTol * onEdgeTol;
    double segSmall = 1.0e-7;
    // The margin by which edges' boxes are compared before their distance is worked out.
    double crossBoxTol = crossTol + 1.0e-9;
    if ( !uwflag )
    {
        double len = m_TMesh->m_ModelLen;
        onEdgeTol = 1.0e-8 * len;
        crossTol = 1.0e-13 * len;
        segSmall = 1.0e-19 * ( len * len ) * ( len * len );
        crossBoxTol = crossTol + 1.0e-12 * len;
    }

    //==== No Need To Split ====//
    if ( m_ISectEdgeVec.size() == 0 )
    {
        return erflag;
    }

    //==== Delete Duplicate Edges ====//
    vector< TISectEdge* > noDupVec;
    noDupVec.push_back( m_ISectEdgeVec[0] );
    for ( i = 1 ; i < ( int )m_ISectEdgeVec.size() ; i++ )
    {
        int dupFlag = 0;
        for ( j = 0 ; j < ( int )noDupVec.size() ; j++ )
        {
            if ( DupEdge( m_ISectEdgeVec[i], noDupVec[j], onEdgeTol ) )
            {
                dupFlag = 1;
                break;
            }
        }

        if ( !dupFlag )
        {
            noDupVec.push_back( m_ISectEdgeVec[i] );
        }
        else
        {
            delete m_ISectEdgeVec[i]->m_N0;
            delete m_ISectEdgeVec[i]->m_N1;
            delete m_ISectEdgeVec[i];
        }
    }
    m_ISectEdgeVec = noDupVec;

    vector< TISectEdge* > keepVec;
    for ( i = 0 ; i < ( int )m_ISectEdgeVec.size(); i++ )
    {
        bool keep = true;
        if ( !m_ISectEdgeVec[i]->m_N0->GetXYZPnt().isfinite() )
        {
            keep = false;
        }

        if ( !m_ISectEdgeVec[i]->m_N1->GetXYZPnt().isfinite() )
        {
            keep = false;
        }

        if ( keep )
        {
            keepVec.push_back( m_ISectEdgeVec[i] );
        }
        else
        {
            delete m_ISectEdgeVec[i]->m_N0;
            delete m_ISectEdgeVec[i]->m_N1;
            delete m_ISectEdgeVec[i];
        }
    }
    m_ISectEdgeVec = keepVec;

    //==== Add Corners of Triangle ====//           //jrg figure who should allocate data...
    m_NVec.push_back( m_N0 );
    m_NVec.push_back( m_N1 );
    m_NVec.push_back( m_N2 );

    if ( CleanupEdgeVec() )
    {
        printf( "Unexpected m_EVec cleared in TTri::SplitTri().\n" );
    }
    //==== Add Edges For Perimeter ====//
    for ( i = 0 ; i < 3 ; i++ )
    {
        m_EVec.push_back(  new TEdge() );
    }

    m_EVec[0]->m_N0 = m_N0;
    m_EVec[0]->m_N1 = m_N1;
    m_EVec[1]->m_N0 = m_N1;
    m_EVec[1]->m_N1 = m_N2;
    m_EVec[2]->m_N0 = m_N2;
    m_EVec[2]->m_N1 = m_N0;

    //==== Load All Possible Nodes to Add ====//
    vector< vec3d > pVec;               // Pnts to be added
    vector< vec3d > uwVec;
    pVec.resize( m_ISectEdgeVec.size() * 2 );
    uwVec.resize( m_ISectEdgeVec.size() * 2 );
    for ( i = 0 ; i < ( int )m_ISectEdgeVec.size() ; i++ )
    {
        pVec[i * 2] = m_ISectEdgeVec[i]->m_N0->GetXYZPnt();
        pVec[i * 2 + 1] = m_ISectEdgeVec[i]->m_N1->GetXYZPnt();

        uwVec[i * 2] =  m_ISectEdgeVec[i]->m_N0->GetUWPnt();
        uwVec[i * 2 + 1] =  m_ISectEdgeVec[i]->m_N1->GetUWPnt();
    }
    vector< int > matchNodeIndex;       // Nodes Index Which Correspond to pVec
    matchNodeIndex.resize( pVec.size(), -1 );
    vector< bool > alongISect( 3, false );            // Whether each m_EVec lies along an intersection edge

    // The ends the intersection named, placed by name.
    vector< bool > named( pVec.size(), false );
    vector< ISectName > names( pVec.size() );
    for ( i = 0 ; i < ( int )pVec.size() && !uwflag ; i++ )
    {
        named[i] = ISectEndNamed( m_ISectEdgeVec[ i / 2 ], i % 2 );
        if ( named[i] && m_ISectEdgeVec[ i / 2 ]->m_End[ i % 2 ].m_OwnLoc != ISECT_VERTEX )
        {
            ISectEndName( this, m_ISectEdgeVec[ i / 2 ], i % 2, names[i] );
        }
    }

    //==== Add Edge Nodes Known By Name ====//
    PlaceNamedEdgeEnds( this, pVec, uwVec, named, names, onEdgeTol, matchNodeIndex, alongISect );

    //==== Add Edge Nodes ====//
    for ( i = 0 ; i < ( int )pVec.size() ; i++ )
    {
        if ( named[i] )
        {
            continue;
        }

        vec3d p = pVec[i];
        if ( uwflag )
        {
            p = uwVec[i];
        }

        // Near a sharp corner both edges can be within tolerance, so split the nearest.
        int jnear = -1;
        double dnear = 0.0;
        for ( j = 0 ; j < ( int )m_EVec.size() ; j++ )
        {
            double t;
            if ( OnEdge( p, m_EVec[j], onEdgeTol, t ) )
            {
                vec3d pon;
                double d = pointSegDistSquared( p, m_EVec[j]->m_N0->m_Pnt, m_EVec[j]->m_N1->m_Pnt, t, pon );
                if ( jnear < 0 || d < dnear )
                {
                    jnear = j;
                    dnear = d;
                }
            }
        }

        if ( jnear >= 0 )
        {
            //==== SplitEdge ====//
            TNode* sn = new TNode();        // New node
            sn->m_IsectFlag = 1;
            m_NVec.push_back( sn );
            matchNodeIndex[i] = m_NVec.size() - 1;
            sn->SetXYZPnt( pVec[i] );

#ifdef DEBUG_TMESH
            if ( !PtInTri( m_NVec[0]->m_Pnt, m_NVec[1]->m_Pnt, m_NVec[2]->m_Pnt, sn->m_Pnt ) )
            {
                printf( "Outlier point added %s : %d.\n", __FILE__, __LINE__ );
            }
#endif

            sn->SetUWPnt( uwVec[i] );
            if ( uwflag )
            {
                sn->MakePntUW();
            }
            TEdge* se = new TEdge();        // New Edge
            se->m_N0 = m_EVec[jnear]->m_N0;
            se->m_N1 = sn;
            m_EVec[jnear]->m_N0 = sn;               // Change Split Edge
            m_EVec.push_back( se );
            alongISect.push_back( false );
        }
    }

    //==== Add Nodes Inside Known By Name ====//
    PlaceNamedInsideEnds( this, pVec, uwVec, named, names, onEdgeTol, matchNodeIndex );

    //==== Add Other Points ====//
    for ( i = 0 ; i < ( int )pVec.size() ; i++ )
    {
        //==== Look For Existing Node ====//
        if ( matchNodeIndex[i] == -1 )
        {
            for ( j = 0 ; j < ( int )m_NVec.size() ; j++ )
            {
                double d = 2 * onEdgeTol;

                if ( uwflag )
                {
                    d = dist( uwVec[i], m_NVec[j]->m_Pnt );
                }
                else
                {
                    d = dist( pVec[i], m_NVec[j]->m_Pnt );
                }

                if ( d < onEdgeTol )
                {
                    matchNodeIndex[i] = j;
                    break;
                }
            }
        }
        //==== Didn't Find One - Add New ====//
        if ( matchNodeIndex[i] == -1 )
        {
            TNode* sn = new TNode();        // New node
            sn->m_IsectFlag = 1;
            m_NVec.push_back( sn );
            matchNodeIndex[i] = m_NVec.size() - 1;
            sn->SetXYZPnt( pVec[i] );

#ifdef DEBUG_TMESH
            if ( !PtInTri( m_NVec[0]->m_Pnt, m_NVec[1]->m_Pnt, m_NVec[2]->m_Pnt, sn->m_Pnt ) )
            {
                printf( "Outlier point added %s : %d.\n", __FILE__, __LINE__ );
            }
#endif

            sn->SetUWPnt( uwVec[i] );
            if ( uwflag )
            {
                sn->MakePntUW();
            }
        }
    }

    //==== Add Edges ====//
    // An intersection edge from one node of a tri edge to another lies along it: the pieces between them
    // are marked, as a segment over them would cross the nodes between.
    vector< TNode* > chainNodes[3];
    vector< int > chainPieces[3];
    EdgeChains( this, chainNodes, chainPieces );
    for ( i = 0 ; i < ( int )matchNodeIndex.size() ; i += 2 )
    {
        int ind0 = matchNodeIndex[i];
        int ind1 = matchNodeIndex[i + 1];

        if ( ind0 != ind1 && !uwflag && MarkEdgeRun( chainNodes, chainPieces, m_NVec[ind0], m_NVec[ind1], alongISect ) )
        {
            continue;
        }

        if ( ind0 != ind1 )
        {
            int existFlag = 0;
            for ( j = 0 ; j < ( int )m_EVec.size() ; j++ )
            {
                if      ( m_EVec[j]->m_N0 == m_NVec[ind0] && m_EVec[j]->m_N1 == m_NVec[ind1] )
                {
                    existFlag = 1;
                    alongISect[j] = true;
                }
                else if ( m_EVec[j]->m_N0 == m_NVec[ind1] && m_EVec[j]->m_N1 == m_NVec[ind0] )
                {
                    existFlag = 1;
                    alongISect[j] = true;
                }
            }

            if ( !existFlag )
            {
                TEdge* se = new TEdge();        // New Edge
                se->m_N0 = m_NVec[ind0];
                se->m_N1 = m_NVec[ind1];
                m_EVec.push_back( se );
                alongISect.push_back( true );
            }
        }
    }

    //==== Look For Crossing Edges ====//
    //==== jrg - this code is suspect....
    int findCross = 1;
    double u, v;
    vec3d np0, np1;
    while ( findCross )
    {
        findCross = 0;
        for ( i = 0 ; i < ( int )m_EVec.size() ; i++ )
        {
            TNode* en0 = m_EVec[i]->m_N0;
            TNode* en1 = m_EVec[i]->m_N1;

            // Edges whose boxes are farther apart than the crossing tolerance cannot cross.
            BndBox box0;
            box0.Update( en0->m_Pnt );
            box0.Update( en1->m_Pnt );

            for ( j = i + 1 ; j < ( int )m_EVec.size() ; j++ )
            {
                TNode* en2 = m_EVec[j]->m_N0;
                TNode* en3 = m_EVec[j]->m_N1;

                BndBox box1;
                box1.Update( en2->m_Pnt );
                box1.Update( en3->m_Pnt );

                if ( en0 != en2 && en0 != en3 && en1 != en2 && en1 != en3 &&
                     Compare( box0, box1, crossBoxTol ) )
                {
                    double d = dist3D_Segment_to_Segment( en0->m_Pnt, en1->m_Pnt, en2->m_Pnt, en3->m_Pnt,
                                                          &u, &np0, &v, &np1, segSmall );

                    if ( d < crossTol )
                    {
                        findCross = 1;

                        if      (  u < uvMinTol && v < uvMinTol )
                        {
                            findCross = 0;
                        }
                        else if (  u < uvMinTol && v > uvMaxTol )
                        {
                            findCross = 0;
                        }
                        else if (  u > uvMaxTol && v < uvMinTol )
                        {
                            findCross = 0;
                        }
                        else if (  u > uvMaxTol && v > uvMaxTol )
                        {
                            findCross = 0;
                        }

                        else if ( u < uvMinTol && v >= uvMinTol && v <= uvMaxTol )
                        {
                            //==== Break Along Line Seg 2 ====//
                            TEdge* se = new TEdge();        // New Edge
                            se->m_N0 = en0;
                            se->m_N1 = en3;
                            m_EVec[j]->m_N0 = en2;
                            m_EVec[j]->m_N1 = en0;
                            m_EVec.push_back( se );
                            alongISect.push_back( alongISect[j] );
                        }
                        else if ( u > uvMaxTol && v >= uvMinTol && v <= uvMaxTol )
                        {
                            //==== Break Along Line Seg 2 ====//
                            TEdge* se = new TEdge();        // New Edge
                            se->m_N0 = en1;
                            se->m_N1 = en3;
                            m_EVec[j]->m_N0 = en2;
                            m_EVec[j]->m_N1 = en1;
                            m_EVec.push_back( se );
                            alongISect.push_back( alongISect[j] );
                        }
                        else if ( v < uvMinTol && u >= uvMinTol && u <= uvMaxTol )
                        {
                            //==== Break Along Line Seg 1 ====//
                            TEdge* se = new TEdge();        // New Edge
                            se->m_N0 = en2;
                            se->m_N1 = en1;
                            m_EVec[i]->m_N0 = en2;
                            m_EVec[i]->m_N1 = en0;
                            m_EVec.push_back( se );
                            alongISect.push_back( alongISect[i] );
                        }
                        else if ( v > uvMaxTol && u >= uvMinTol && u <= uvMaxTol )
                        {
                            //==== Break Along Line Seg 1 ====//
                            TEdge* se = new TEdge();        // New Edge
                            se->m_N0 = en3;
                            se->m_N1 = en1;
                            m_EVec[i]->m_N0 = en3;
                            m_EVec[i]->m_N1 = en0;
                            m_EVec.push_back( se );
                            alongISect.push_back( alongISect[i] );
                        }
                        else
                        {
                            //==== New Node at Crossing Point ====//
                            TNode* sn = new TNode();
                            sn->m_IsectFlag = 1;
                            m_NVec.push_back( sn );

                            vec3d crossing_node = ( np0 + np1 ) * 0.5;

                            // Interpolate other coordinate set
                            if ( uwflag )
                            {
                                vec3d cn_xyz = CompPnt( crossing_node );
                                sn->SetUWPnt( crossing_node );
                                sn->SetXYZPnt( cn_xyz );
                                sn->MakePntUW();
                            }
                            else
                            {
                                vec3d cn_uw = CompUW( crossing_node );
                                sn->SetUWPnt( cn_uw );
                                sn->SetXYZPnt( crossing_node );
                            }

#ifdef DEBUG_TMESH
                            if ( !PtInTri( m_NVec[0]->m_Pnt, m_NVec[1]->m_Pnt, m_NVec[2]->m_Pnt, sn->m_Pnt ) )
                            {
                                printf( "Outlier point added %s : %d.\n", __FILE__, __LINE__ );
                            }
#endif

                            TEdge* se0 = new TEdge();       // New Edge
                            se0->m_N0 = en0;
                            se0->m_N1 = sn;
                            m_EVec[i]->m_N0 = sn;
                            m_EVec[i]->m_N1 = en1;
                            TEdge* se1 = new TEdge();       // New Edge
                            se1->m_N0 = en2;
                            se1->m_N1 = sn;
                            m_EVec[j]->m_N0 = sn;
                            m_EVec[j]->m_N1 = en3;

                            m_EVec.push_back( se1 );
                            m_EVec.push_back( se0 );
                            alongISect.push_back( alongISect[j] );
                            alongISect.push_back( alongISect[i] );
                        }

                        if ( findCross )
                        {
                            j = m_EVec.size();
                        }
                    }
                }
                if ( findCross )
                {
                    i = m_EVec.size();
                }
            }
        }
    }

    // The edges along intersection edges, by their nodes in address order.
    vector< std::pair< TNode*, TNode* > > alongPairs;
    for ( i = 0 ; i < ( int )m_EVec.size() ; i++ )
    {
        if ( alongISect[i] )
        {
            alongPairs.push_back( OrderedNodePair( m_EVec[i]->m_N0, m_EVec[i]->m_N1 ) );
        }
    }
    std::sort( alongPairs.begin(), alongPairs.end() );

    RemoveDuplicateEdges();

    vector < vec3d > ptvec( m_NVec.size() );

    //==== Determine Which Axis to Flatten ====//
    Matrix4d rot_mat;
    int flattenAxis = 0;
    if ( uwflag )
    {
        flattenAxis = 2;

        for ( unsigned int n=0; n < m_NVec.size(); n++ )
        {
            ptvec[n] = m_NVec[n]->m_Pnt;
        }
    }
    else
    {
        // Rotate All Nodes into YZ Plane
        rot_mat.rotatealongX( m_Norm );

        for ( unsigned int n=0; n < m_NVec.size(); n++ )
        {
            ptvec[n] = rot_mat.xform(m_NVec[n]->m_Pnt);
        }
    }

    if ( m_EVec.size() <= 3 )
    {
        return erflag;
    }


    //==== Use Triangle to Split Tri ====//
    bool success = TriangulateSplit( flattenAxis, ptvec, dumpCase );

    erflag = !success;

    CleanupEdgeVec();


    //=== Orient Tris to Match Normal ====//
    for ( i = 0 ; i < ( int )m_SplitVec.size() ; i++ )
    {
        TTri* t = m_SplitVec[i];
        vec3d d01 = t->m_N0->GetXYZPnt() - t->m_N1->GetXYZPnt();
        vec3d d21 = t->m_N2->GetXYZPnt() - t->m_N1->GetXYZPnt();

        vec3d cx = cross( d21, d01 );

        if ( dot( cx, m_Norm) < 0.0 )
        {
            TNode* tmp = t->m_N1;
            t->m_N1 = t->m_N2;
            t->m_N2 = tmp;
        }
    }

    //==== Mark Split Tri Edges Along Intersection Edges ====//
    for ( i = 0 ; i < ( int )m_SplitVec.size() ; i++ )
    {
        TTri* t = m_SplitVec[i];
        for ( int e = 0 ; e < 3 ; e++ )
        {
            if ( std::binary_search( alongPairs.begin(), alongPairs.end(), OrderedNodePair( t->GetTriNode( e ), t->GetTriNode( e + 1 ) ) ) )
            {
                t->m_AlongISectMask |= 1 << e;
            }
        }
    }
    return erflag;
}

void TTri::FlipTri()
{
    std::swap( m_N0, m_N1 );

    m_Norm = -m_Norm;
}

void TTri::OrientTri( vector < int > & tri )
{
    vec3d n0 = m_NVec[ tri[0] ]->GetXYZPnt();
    vec3d n1 = m_NVec[ tri[1] ]->GetXYZPnt();
    vec3d n2 = m_NVec[ tri[2] ]->GetXYZPnt();

    vec3d d01 = n0 - n1;
    vec3d d21 = n2 - n1;

    vec3d cx = cross( d21, d01 );

    if ( dot( cx, m_Norm ) < 0.0 )
    {
        int tmp = tri[1];
        tri[1] = tri[2];
        tri[2] = tmp;
    }
}

void TTri::OrientConnList( vector < vector < int > > & cl )
{
    for ( int i = 0; i < cl.size(); i++ )
    {
        if ( cl[i].size() > 0 )
        {
            OrientTri( cl[i] );
        }
    }
}

bool TTri::CompConnList( const vector < vector < int > > & cla, const vector < vector < int > > & clb )
{
    if ( cla.size() != clb.size() )
    {
        return false;
    }

    for ( int i = 0; i < cla.size(); i++ )
    {
        if ( cla[i].size() != clb[i].size() )
        {
            return false;
        }

        for ( int j = 0; j < cla[i].size(); j++ )
        {
            if ( cla[i][j] != clb[i][j] )
            {
                return false;
            }
        }
    }
    return true;
}

void TTri::SortTri( vector < int > & tri )
{
    int imin = vector_find_minimum( tri );
    std::rotate( tri.begin(), tri.begin() + imin, tri.end() );
}

bool clcmp( const vector < int > & a, const vector < int > & b )
{
    if ( a.size() == b.size() )
    {
        for ( int i = 0; i < a.size(); i++ )
        {
            if ( a[i] != b[i] )
            {
                return a[i] < b[i];
            }
        }
    }
    else
    {
        return a.size() < b.size();
    }
    return a < b;
}

void TTri::SortConnList( vector < vector < int > > & cl )
{
    int ntri = cl.size();

    for ( int itri = 0; itri < ntri; itri++ )
    {
        SortTri( cl[itri] );
    }

    std::sort( cl.begin(), cl.end(), clcmp );

}

bool TTri::TriangulateSplit( int flattenAxis, const vector < vec3d > &ptvec, bool dumpCase )
{
    vector < vector < int > > othercl;
    vector < vector < int > > cl_DBA;
    // TriangulateSplit_DBA( flattenAxis, ptvec, false, cl_DBA, othercl );
    bool success = TriangulateSplit_DBA( flattenAxis, ptvec, dumpCase, cl_DBA, othercl );
    if ( !success )
    {
        printf( "Trying Triangle instead.\n" );
        cl_DBA.clear();
        othercl.clear();
        success = TriangulateSplit_TRI( flattenAxis, ptvec, dumpCase, cl_DBA, othercl );

        if ( success )
        {
            printf( "Triangle succeeded\n" );
        }
    }

    bool match = true;
#ifdef DEBUG_TMESH
#ifdef COMPARE_TRIANGLE
    OrientConnList( cl_DBA );
    SortConnList( cl_DBA );

    vector < vector < int > > cl_TRI;
    TriangulateSplit_TRI( flattenAxis, ptvec, false, cl_TRI );
    OrientConnList( cl_TRI );
    SortConnList( cl_TRI );

    match = CompConnList( cl_TRI, cl_DBA );

    if ( !match )
    {
        vector < vector < int > > cl_DBA2;
        TriangulateSplit_DBA( flattenAxis, ptvec, true, cl_DBA2, cl_TRI );

        bool match2 = CompConnList( cl_DBA, cl_DBA2 );
        if ( !match2 )
        {
            printf( "Subsequent calls to DBA don't match!\n" );
        }
    }
    else
    {
        // printf( "Matching result!\n" );
    }
#endif
#endif

    int ntri = cl_DBA.size();
    for ( int i = 0; i < ntri; i++ )
    {
        if ( cl_DBA[i].size() == 3 )
        {
            TTri* t = new TTri( m_TMesh );
            t->m_N0 = m_NVec[ cl_DBA[i][0] ];
            t->m_N1 = m_NVec[ cl_DBA[i][1] ];
            t->m_N2 = m_NVec[ cl_DBA[i][2] ];
            t->m_Tags = m_Tags; // Set split tri to have same tags as original triangle
            t->m_Norm = m_Norm;
            t->m_iQuad = m_iQuad;
            t->m_jref = m_jref;
            t->m_kref = m_kref;
            // m_FanID stays -1: a piece of a fan triangle is not part of the fan.
            t->m_ID = m_ID;
            m_SplitVec.push_back( t );
        }
    }

    return success;
}

bool TTri::TriangulateSplit_TRI( int flattenAxis, const vector < vec3d > &ptvec, bool dumpCase,
                                 vector < vector < int > > & connlist, const vector < vector < int > > & otherconnlist  )
{
    int i, j;

    int npt = ptvec.size();

    //==== Dump Into Triangle ====//
    context* ctx;
    triangleio in, out;
    int tristatus = TRI_NULL;

    // init
    ctx = triangle_context_create();

    memset( &in, 0, sizeof( in ) ); // Load Zeros
    memset( &out, 0, sizeof( out ) );

    //==== PreAllocate Data For In/Out ====//
    in.pointlist    = ( REAL * ) malloc( m_NVec.size() * 2 * sizeof( REAL ) );
    out.pointlist   = nullptr;

    in.segmentlist  = ( int * ) malloc( m_EVec.size() * 2 * sizeof( int ) );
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
    in.numberofpoints = m_NVec.size();


    //==== Find Bounds of NVec ====//
    BndBox box;
    for ( j = 0 ; j < npt ; j++ )
    {
        box.Update( ptvec[j] );
    }

    vec3d center = box.GetCenter();

    // Absolute in UW space, relative to the model length in XYZ.
    double min_s = 0.0001;
    if ( m_N0->GetXYZFlag() )
    {
        min_s = 1.0e-7 * m_TMesh->m_ModelLen;
    }
    double sx = std::max( box.GetMax( 0 ) - box.GetMin( 0 ), min_s );
    double sy = std::max( box.GetMax( 1 ) - box.GetMin( 1 ), min_s );
    double sz = std::max( box.GetMax( 2 ) - box.GetMin( 2 ), min_s );

    int cnt = 0;
    for ( j = 0 ; j < npt ; j++ )
    {
        vec3d pnt = ptvec[j] - center;
        pnt.scale_x( 1.0 / sx );
        pnt.scale_y( 1.0 / sy );
        pnt.scale_z( 1.0 / sz );

        if ( flattenAxis == 0 )
        {
            in.pointlist[cnt] = pnt.y();
            cnt++;
            in.pointlist[cnt] = pnt.z();
            cnt++;
        }
        else if ( flattenAxis == 1 )
        {
            in.pointlist[cnt] = pnt.x();
            cnt++;
            in.pointlist[cnt] = pnt.z();
            cnt++;
        }
        else if ( flattenAxis == 2 )
        {
            in.pointlist[cnt] = pnt.x();
            cnt++;
            in.pointlist[cnt] = pnt.y();
            cnt++;
        }
    }
//static FILE* fp = fopen( "debug.txt", "w" );
//
//static int static_cnt = 0;
//fprintf(fp, "Triangle Cnt = %d\n", static_cnt++ );
//if ( static_cnt == 843 )
//{
//  for ( i = 0 ; i < in.numberofpoints ; i++ )
//  {
//      fprintf(fp, "%f %f \n", in.pointlist[i*2],  in.pointlist[i*2 + 1] );
//  }
//
//  for ( j = 0 ; j < (int)nVec.size() ; j++ )
//  {
//      fprintf(fp, "%f %f %f \n", nVec[j]->pnt.x(), nVec[j]->pnt.y(), nVec[j]->pnt.z() );
//  }
//
//}

    //==== Match Edge Nodes to Indices in NVec ====//
    vector< int > segIndList;
    for ( i = 0 ; i < ( int )m_EVec.size() ; i++ )
    {
        for ( j = 0 ; j < ( int )m_NVec.size() ; j++ )
        {
            if ( m_EVec[i]->m_N0 == m_NVec[j] )
            {
                segIndList.push_back( j );
                break;
            }
        }
        for ( j = 0 ; j < ( int )m_NVec.size() ; j++ )
        {
            if ( m_EVec[i]->m_N1 == m_NVec[j] )
            {
                segIndList.push_back( j );
                break;
            }
        }
    }
    cnt = 0;
    for ( j = 0 ; j < ( int )segIndList.size() ; j += 2 )
    {
        in.segmentlist[cnt] = segIndList[j];
        cnt++;
        in.segmentlist[cnt] = segIndList[j + 1];
        cnt++;
    }

    in.numberofsegments = segIndList.size() / 2;

    if ( in.numberofpoints > 3 && in.numberofsegments > 3 )
    {
        //==== Check For Duplicate Points =====//
        int dupFlag = 0;
        for ( i = 0 ; i < in.numberofpoints ; i++ )
            for ( j = i + 1 ; j < in.numberofpoints ; j++ )
            {
                double del = std::abs( in.pointlist[i * 2] - in.pointlist[j * 2] ) +
                             std::abs( in.pointlist[i * 2 + 1] - in.pointlist[j * 2 + 1] );

                if ( del < 1e-10 )
                {
                    dupFlag = 1;
                }
            }

        if ( !dupFlag )
        {
            char cmdline[] = "zpQ";

            //==== Constrained Delaunay Triangulation ====//
            tristatus = triangle_context_options( ctx, cmdline );
            if ( tristatus != TRI_OK ) printf( "triangle_context_options Error\n" );

            // Triangulate the polygon
            tristatus = triangle_mesh_create( ctx, &in );
            if ( tristatus != TRI_OK ) printf( "triangle_mesh_create Error\n" );
        }
//fprintf(fp, "Triangulate in = %d out = %d \n", in.numberofpoints, out.numberofpoints );
    }

    if ( tristatus == TRI_OK )
    {
        // The points and triangles only: no edge or neighbor lists.
        triangle_mesh_copy( ctx, &out, 0, 0 );

        connlist.reserve( out.numberoftriangles );

        //==== Load Triangles if No New Point Created ====//
        cnt = 0;
        for ( i = 0; i < out.numberoftriangles; i++ )
        {
            if ( out.trianglelist[cnt] < npt &&
                out.trianglelist[cnt + 1] < npt &&
                out.trianglelist[cnt + 2] < npt )
            {
                connlist.push_back( { out.trianglelist[ cnt ],
                                      out.trianglelist[ cnt + 1 ],
                                      out.trianglelist[ cnt + 2 ] } );
            }
            else
            {
                /* jrg problem - look into...
                            printf("\n");
                            printf("m\n");
                            printf("c red\n");
                            printf("%12.8f, %12.8f, %12.8f \n", n0->pnt.x(), n0->pnt.y(), n0->pnt.z());
                            printf("%12.8f, %12.8f, %12.8f \n", n1->pnt.x(), n1->pnt.y(), n1->pnt.z());
                            printf("%12.8f, %12.8f, %12.8f \n", n2->pnt.x(), n2->pnt.y(), n2->pnt.z());
                            printf("c blue\n");
                            for ( j = 0 ; j < iSectEdgeVec.size() ; j++ )
                            {
                                printf("m\n");
                                printf("%12.8f, %12.8f, %12.8f \n", iSectEdgeVec[j]->n0->pnt.x(), iSectEdgeVec[j]->n0->pnt.y(), iSectEdgeVec[j]->n0->pnt.z());
                                printf("%12.8f, %12.8f, %12.8f \n", iSectEdgeVec[j]->n0->pnt.x(), iSectEdgeVec[j]->n1->pnt.y(), iSectEdgeVec[j]->n1->pnt.z());
                            }
                */

            }
            cnt += 3;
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

    //free( in.pointlist );
    //free( in.pointattributelist );
    //free( in.pointmarkerlist );

    //free( in.trianglelist );
    //free( in.triangleattributelist );
    //free( in.trianglearealist );
    //free( in.neighborlist );

    //free( in.segmentlist );
    //free( in.segmentmarkerlist );

    //free( in.holelist );
    //free( in.regionlist );

    //free( in.edgelist );
    //free( in.edgemarkerlist );

    // cleanup
    triangle_context_destroy( ctx );

    if ( tristatus == TRI_OK )
    {
        return true;
    }
    return false;
}

int dba_errlog( void* stream, const char* fmt, ...)
{
    va_list arg;
    va_start(arg,fmt);
    int ret = vfprintf((FILE*)stream, fmt, arg);
    va_end(arg);
    //fflush((FILE*)stream);
    return ret;
}

// A DelaBella triangulator, destroyed with its holder.
struct DelaBellaHolder
{
    DelaBellaHolder()
    {
        m_Idb = IDelaBella2 < double > ::Create();
    }
    ~DelaBellaHolder()
    {
        m_Idb->Destroy();
    }
    IDelaBella2 < double > * m_Idb;
};

bool TTri::TriangulateSplit_DBA( int flattenAxis, const vector < vec3d > &ptvec, bool dumpCase,
                                 vector < vector < int > > & connlist, const vector < vector < int > > & otherconnlist  )
{
    static int idump = 0;

    bool success = true;

    int npt = ptvec.size();

    dba_point* cloud = new dba_point[npt];


    //==== Find Bounds of NVec ====//
    BndBox box;
    for ( int i = 0 ; i < npt ; i++ )
    {
        box.Update( ptvec[i] );
        m_NVec[i]->m_ID = i;
    }

    vec3d center = box.GetCenter();

    // Absolute in UW space, relative to the model length in XYZ.
    double min_s = 0.0001;
    if ( m_N0->GetXYZFlag() )
    {
        min_s = 1.0e-7 * m_TMesh->m_ModelLen;
    }
    double sx = std::max( box.GetMax( 0 ) - box.GetMin( 0 ), min_s );
    double sy = std::max( box.GetMax( 1 ) - box.GetMin( 1 ), min_s );
    double sz = std::max( box.GetMax( 2 ) - box.GetMin( 2 ), min_s );

    for ( int i = 0 ; i < npt ; i++ )
    {
        vec3d pnt = ptvec[i] - center;
        pnt.scale_x( 1.0 / sx );
        pnt.scale_y( 1.0 / sy );
        pnt.scale_z( 1.0 / sz );

        if ( flattenAxis == 0 )
        {
            cloud[i].x = pnt.y();
            cloud[i].y = pnt.z();
        }
        else if ( flattenAxis == 1 )
        {
            cloud[i].x = pnt.x();
            cloud[i].y = pnt.z();
        }
        else if ( flattenAxis == 2 )
        {
            cloud[i].x = pnt.x();
            cloud[i].y = pnt.y();
        }
    }

    int nedg = m_EVec.size();

    dba_edge* bounds = new dba_edge[nedg];

    for ( int i = 0 ; i < ( int )nedg ; i++ )
    {
        bounds[i].a = m_EVec[i]->m_N0->m_ID;
        bounds[i].b = m_EVec[i]->m_N1->m_ID;
    }

#ifdef DEBUG_TMESH
    FILE *fpdump = nullptr;
    if ( dumpCase )
    {
        string fname = string( "dlbtest_" ) + to_string( idump ) + string( ".txt" );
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
        // fclose( fpdump );
    }
#endif

    // One triangulator, kept from tri to tri, reuses its buffers.
    static DelaBellaHolder holder;
    IDelaBella2 < double > * idb = holder.m_Idb;
#ifdef DEBUG_TMESH
    idb->SetErrLog( dba_errlog, stdout );
#endif

    int verts = idb->Triangulate( npt, &cloud->x, &cloud->y, sizeof( dba_point ) );

    if ( verts > 0 )
    {
        idb->ConstrainEdges( nedg, &bounds->a, &bounds->b, sizeof( dba_edge ) );

        int tris = idb->FloodFill( false, 0, 1 );

        const IDelaBella2<double>::Simplex* dela = idb->GetFirstDelaunaySimplex();

        connlist.clear();
        connlist.resize( tris );
        for ( int i = 0; i < tris; i++ )
        {
            // Note winding order!
            connlist[i] = { dela->v[ 0 ]->i, dela->v[ 1 ]->i, dela->v[ 2 ]->i };

            dela = dela->next;
        }
    }
    else
    {
        printf( "DLB Error! %d\n", verts );
        success = false;
    }

    for ( int i = 0 ; i < npt; i++ )
    {
        m_NVec[i]->m_ID = -1;
    }


#ifdef DEBUG_TMESH
    if ( dumpCase )
    {
        OrientConnList( connlist );
        SortConnList( connlist );

        fprintf( fpdump, "DLB\n" );
        fprintf( fpdump, "%d\n", connlist.size() );
        for ( int i = 0; i < connlist.size(); i++ )
        {
            fprintf( fpdump, "%d %d %d %d\n", i, connlist[i][0], connlist[i][1], connlist[i][2] );
        }

        fprintf( fpdump, "TRI\n" );
        fprintf( fpdump, "%d\n", otherconnlist.size() );
        for ( int i = 0; i < otherconnlist.size(); i++ )
        {
            fprintf( fpdump, "%d %d %d %d\n", i, otherconnlist[i][0], otherconnlist[i][1], otherconnlist[i][2] );
        }


        fclose( fpdump );
    }
#endif

    delete[] cloud;
    delete[] bounds;

    return success;
}

bool TTri::InTri( const vec3d & p )
{
    double len = m_TMesh->m_ModelLen;
    return PtInTri( m_N0->m_Pnt, m_N1->m_Pnt, m_N2->m_Pnt, p, 1.0e-12 * ( len * len ) );
}

int TTri::OnEdge( const vec3d & p, TEdge* e, double onEdgeTol, double &t )
{
    //==== Make Sure Not Duplicate Points ====//
    if ( dist( p, e->m_N0->m_Pnt ) < onEdgeTol )
    {
        return 0;
    }

    if ( dist( p, e->m_N1->m_Pnt ) < onEdgeTol )
    {
        return 0;
    }

    vec3d pon;
    double d = pointSegDistSquared( p, e->m_N0->m_Pnt, e->m_N1->m_Pnt, t, pon );

    if ( d < onEdgeTol * onEdgeTol )
    {
        return 1;
    }

    return 0;
}

int TTri::DupEdge( TEdge* e0, TEdge* e1, double tol )
{
    if ( ( dist( e0->m_N0->m_Pnt, e1->m_N0->m_Pnt ) < tol ) &&
            ( dist( e0->m_N1->m_Pnt, e1->m_N1->m_Pnt ) < tol ) )
    {
        return 1;
    }

    if ( ( dist( e0->m_N0->m_Pnt, e1->m_N1->m_Pnt ) < tol ) &&
            ( dist( e0->m_N1->m_Pnt, e1->m_N0->m_Pnt ) < tol ) )
    {
        return 1;
    }

    return 0;
}

double TTri::ComputeTriQual()
{
    return ComputeTriQual( m_N0, m_N1, m_N2 );
}

double TTri::ComputeTriQual( TNode* n0, TNode* n1, TNode* n2 )
{
    double ang0, ang1, ang2;

    ComputeCosAngles( n0, n1, n2, &ang0, &ang1, &ang2 );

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

void TTri::ComputeCosAngles( TNode* n0, TNode* n1, TNode* n2, double* ang0, double* ang1, double* ang2 )
{
    double dsqr01 = dist_squared( n0->m_Pnt, n1->m_Pnt );
    double dsqr12 = dist_squared( n1->m_Pnt, n2->m_Pnt );
    double dsqr20 = dist_squared( n2->m_Pnt, n0->m_Pnt );

    double d01 = sqrt( dsqr01 );
    double d12 = sqrt( dsqr12 );
    double d20 = sqrt( dsqr20 );

    *ang0 = ( -dsqr12 + dsqr01 + dsqr20 ) / ( 2.0 * d01 * d20 );

    *ang1 = ( -dsqr20 + dsqr01 + dsqr12 ) / ( 2.0 * d01 * d12 );

    *ang2 = ( -dsqr01 + dsqr12 + dsqr20 ) / ( 2.0 * d12 * d20 );
}

void TTri::ComputeCosAngles( double* ang0, double* ang1, double* ang2 )
{
    ComputeCosAngles( m_N0, m_N1, m_N2, ang0, ang1, ang2 );
}


void TTri::SplitEdges( TNode* n01, TNode* n12, TNode* n20 )
{
    TTri* tri;
    if ( n01 && n12 && n20 )        // Three Split - Make Four Tris
    {
        tri = new TTri( m_TMesh );
        tri->m_N0 = m_N0;
        tri->m_N1 = n01;
        tri->m_N2 = n20;
        tri->m_Norm = m_Norm;
        tri->m_iQuad = m_iQuad;
        tri->m_ID = m_ID;
        tri->m_jref = m_jref;
        tri->m_kref = m_kref;
        m_SplitVec.push_back( tri );

        tri = new TTri( m_TMesh );
        tri->m_N0 = m_N1;
        tri->m_N1 = n12;
        tri->m_N2 = n01;
        tri->m_Norm = m_Norm;
        tri->m_iQuad = m_iQuad;
        tri->m_ID = m_ID;
        tri->m_jref = m_jref;
        tri->m_kref = m_kref;
        m_SplitVec.push_back( tri );

        tri = new TTri( m_TMesh );
        tri->m_N0 = m_N2;
        tri->m_N1 = n20;
        tri->m_N2 = n12;
        tri->m_Norm = m_Norm;
        tri->m_iQuad = m_iQuad;
        tri->m_ID = m_ID;
        tri->m_jref = m_jref;
        tri->m_kref = m_kref;
        m_SplitVec.push_back( tri );

        tri = new TTri( m_TMesh );
        tri->m_N0 = n01;
        tri->m_N1 = n12;
        tri->m_N2 = n20;
        tri->m_Norm = m_Norm;
        tri->m_iQuad = m_iQuad;
        tri->m_ID = m_ID;
        tri->m_jref = m_jref;
        tri->m_kref = m_kref;
        m_SplitVec.push_back( tri );

    }



}

int TTri::WakeEdge()
{
    double tol = 1e-12;
    if ( m_TMesh )
    {
        double wmin = m_TMesh->m_Wmin;
        if ( m_TMesh->m_SurfType == vsp::WING_SURF )
        {
            bool n0 = m_N0->m_UWPnt.y() <= ( wmin + tol );
            bool n1 = m_N1->m_UWPnt.y() <= ( wmin + tol );
            bool n2 = m_N2->m_UWPnt.y() <= ( wmin + tol );

            if ( n0 && n1 )
            {
                return 1;
            }
            else if ( n1 && n2 )
            {
                return 2;
            }
            else if ( n2 && n0 )
            {
                return 3;
            }
        }
    }
    return 0;
}

TEdge* TTri::QuadEdge()
{
    if ( m_iQuad != -1 )
    {
        if ( m_E0 )
        {
            TTri *t = m_E0->OtherTri( this );
            if ( t && t->m_iQuad == m_iQuad )
            {
                return m_E0;
            }
        }

        if ( m_E1 )
        {
            TTri *t = m_E1->OtherTri( this );
            if ( t && t->m_iQuad == m_iQuad )
            {
                return m_E1;
            }
        }

        if ( m_E2 )
        {
            TTri *t = m_E2->OtherTri( this );
            if ( t && t->m_iQuad == m_iQuad )
            {
                return m_E2;
            }
        }
    }
    return NULL;
}

TEdge* TTri::EdgeOpposite( TNode * n )
{
    if ( m_E0 && !m_E0->UsesNode( n ) )
    {
        return m_E0;
    }

    if ( m_E1 && !m_E1->UsesNode( n ) )
    {
        return m_E1;
    }

    if ( m_E2 && !m_E2->UsesNode( n ) )
    {
        return m_E2;
    }
    return NULL;
}

// XOR (^) of anything with itself will return zero.  So, by performing a bitwise XOR chain of all the pointers
// n0^n1^n2^a^b, a and b clobber their match among n0,n1,n2 leaving just the odd pointer out to be returned.
TNode* TTri::GetOtherNode( TNode* a, TNode* b )
{
    return (TNode *) ((uintptr_t) m_N0 ^ (uintptr_t) m_N1 ^ (uintptr_t) m_N2 ^ (uintptr_t) a ^ (uintptr_t) b);
}

bool TTri::CorrectOrder( TNode* n0, TNode* n1 )
{
    if ( n0 == m_N0 && n1 == m_N1 )
    {
        return true;
    }
    if ( n0 == m_N1 && n1 == m_N2 )
    {
        return true;
    }
    if ( n0 == m_N2 && n1 == m_N0 )
    {
        return true;
    }

    return false;
}

bool TTri::OnBoundary( TNode *n )
{
    TNode *n0;
    TNode *n1;

    if ( n == m_N0 )
    {
        n0 = m_N1;
        n1 = m_N2;
    }
    else if ( n == m_N1 )
    {
        n0 = m_N0;
        n1 = m_N2;
    }
    else
    {
        n0 = m_N0;
        n1 = m_N1;
    }

    if ( CheckEdge( n, n0 ) && CheckEdge( n, n1 ) )
    {
        return false;
    }
    return true;
}



//===============================================//
//===============================================//
//===============================================//
//===============================================//
//                  TBndBox
//===============================================//
//===============================================//
//===============================================//
//===============================================//

TBndBox::TBndBox()
{
    for ( int i = 0 ; i < 8 ; i++ )
    {
        m_SBoxVec[i] = 0;
    }
}

TBndBox::~TBndBox()
{
    for ( int i = 0 ; i < 8 ; i++ )
    {
        delete m_SBoxVec[i];
    }
}

void TBndBox::Reset()
{
    for ( int i = 0 ; i < 8 ; i++ )
    {
        delete m_SBoxVec[i];
        m_SBoxVec[i] = 0;
    }

    m_Box.Reset();
    m_TriVec.clear();
}

//==== Create Oct Tree of Overlapping BndBoxes ====//
void TBndBox::SplitBox()
{
    if ( m_TriVec.size() > 32 )
    {
        vector < TBoxTri > data( m_TriVec.size() );
        for ( size_t i = 0 ; i < m_TriVec.size() ; i++ )
        {
            TTri* t = m_TriVec[i];
            data[i].m_P0 = t->m_N0->m_Pnt;
            data[i].m_Box.Update( t->m_N0->m_Pnt );
            data[i].m_Box.Update( t->m_N1->m_Pnt );
            data[i].m_Box.Update( t->m_N2->m_Pnt );
        }
        SplitBox( data );
    }
}

// Each child's box is the union of its tris' boxes, the same as the box of their corners.
void TBndBox::SplitBox( vector < TBoxTri > & data )
{
    int i;
    if ( m_TriVec.size() > 32 )
    {
        //==== Find Split Points ====//
        double hx = 0.5 * ( m_Box.GetMax( 0 ) + m_Box.GetMin( 0 ) );
        double hy = 0.5 * ( m_Box.GetMax( 1 ) + m_Box.GetMin( 1 ) );
        double hz = 0.5 * ( m_Box.GetMax( 2 ) + m_Box.GetMin( 2 ) );

        for ( i = 0 ; i < 8 ; i++ )
        {
            m_SBoxVec[i] = new TBndBox();
        }

        vector < TBoxTri > subdata[8];
        for ( i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            int cnt = 0;
            if ( data[i].m_P0.x() > hx )
            {
                cnt += 1;
            }
            if ( data[i].m_P0.y() > hy )
            {
                cnt += 2;
            }
            if ( data[i].m_P0.z() > hz )
            {
                cnt += 4;
            }
            m_SBoxVec[cnt]->m_TriVec.push_back( m_TriVec[i] );
            m_SBoxVec[cnt]->m_Box.Update( data[i].m_Box );
            subdata[cnt].push_back( data[i] );
        }

        // The children hold the triangles now, and every search goes to them once they
        // exist, so this box's own list is never read again.
        size_t ntri = m_TriVec.size();
        vector< TTri* >().swap( m_TriVec );
        vector < TBoxTri >().swap( data );

        int contSplitFlag = 1;

        for ( i = 0 ; i < 8 ; i++ )
        {
            if ( ntri == m_SBoxVec[i]->m_TriVec.size() )
            {
                contSplitFlag = 0;
                break;
            }
        }
        if ( contSplitFlag )
        {
            for ( i = 0 ; i < 8 ; i++ )
            {
                m_SBoxVec[i]->SplitBox( subdata[i] );
            }
        }
    }
}

void TBndBox::AddTri( TTri* t )
{
    m_TriVec.push_back( t );
    m_Box.Update( t->m_N0->m_Pnt );
    m_Box.Update( t->m_N1->m_Pnt );
    m_Box.Update( t->m_N2->m_Pnt );
}

bool TBndBox::CheckIntersect( TBndBox* iBox  )
{
    if ( m_Box.IsEmpty() )
    {
        return false;
    }

    int i, j;

    //==== Compare Bounding Boxes ====//
    if ( !Compare( m_Box, iBox->m_Box ) )
    {
        return false;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( i = 0 ; i < 8 ; i++ )
        {
           if ( iBox->CheckIntersect( m_SBoxVec[i] ) )
           return true;
        }
    }
    else if ( iBox->m_SBoxVec[0] )
    {
        for ( i = 0 ; i < 8 ; i++ )
        {
            if ( iBox->m_SBoxVec[i]->CheckIntersect( this ) )
                return true;
        }
    }
    else
    {
        vec3d e0;
        vec3d e1;

        //==== Check All Tris In One Box Against The Other ====//
        for ( i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];
            for ( j = 0 ; j < ( int )iBox->m_TriVec.size() ; j++ )
            {
                TTri* t1 = iBox->m_TriVec[j];

                int coplanarFlag = 0; // Must be initialized to 0 before use in tri_tri_intersection_test_3d
                int iflag = tri_tri_intersection_test_3d(
                                t0->m_N0->m_Pnt.v, t0->m_N1->m_Pnt.v, t0->m_N2->m_Pnt.v,
                                t1->m_N0->m_Pnt.v, t1->m_N1->m_Pnt.v, t1->m_N2->m_Pnt.v,
                                &coplanarFlag, e0.v, e1.v );

                if ( iflag && !coplanarFlag )
                    return true;
            }
        }
    }
    return false;
}

double TBndBox::MinDistance( TBndBox* iBox, double curr_min_dist, vec3d &p1, vec3d &p2 )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_min_dist;
    }

    int i, j;

    //==== Compare Bounding Boxes ====//
    if ( !Compare( m_Box, iBox->m_Box, curr_min_dist ) )
    {
        return curr_min_dist;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( i = 0 ; i < 8 ; i++ )
        {
            curr_min_dist = iBox->MinDistance( m_SBoxVec[i], curr_min_dist, p1, p2 );
        }
    }
    else if ( iBox->m_SBoxVec[0] )
    {
        for ( i = 0 ; i < 8 ; i++ )
        {
            curr_min_dist = iBox->m_SBoxVec[i]->MinDistance( this, curr_min_dist, p1, p2 );
        }
    }
    //==== Check All Triangles Against Other Triangles ====//
    else
    {
        gte::DCPQuery < double, gte::Triangle3 < double >, gte::Triangle3 < double > > dcpq;

        for ( i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];

            gte::Vector3 < double > a0, a1, a2;
            for ( int k = 0; k < 3; k++ )
            {
                a0[k] = t0->m_N0->m_Pnt.v[k];
                a1[k] = t0->m_N1->m_Pnt.v[k];
                a2[k] = t0->m_N2->m_Pnt.v[k];
            }
            gte::Triangle3 < double > triA( a0, a1, a2 );

            for ( j = 0 ; j < ( int )iBox->m_TriVec.size() ; j++ )
            {
                TTri* t1 = iBox->m_TriVec[j];

                gte::Vector3 < double > b0, b1, b2;
                for ( int k = 0; k < 3; k++ )
                {
                    b0[k] = t1->m_N0->m_Pnt.v[k];
                    b1[k] = t1->m_N1->m_Pnt.v[k];
                    b2[k] = t1->m_N2->m_Pnt.v[k];
                }
                gte::Triangle3 < double > triB( b0, b1, b2 );

                auto result = dcpq( triA, triB );

                if ( result.distance < curr_min_dist )
                {
                    curr_min_dist = result.distance;

                    for ( int k = 0; k < 3; k++ )
                    {
                        p1.v[k] = result.closest[0][k];
                        p2.v[k] = result.closest[1][k];
                    }
                }
            }
        }
    }

    return curr_min_dist;
}

bool TBndBox::CheckIntersect( const vec3d &org, const vec3d &norm )
{
    if ( m_Box.IsEmpty() )
    {
        return false;
    }

    if ( !m_Box.IntersectPlane( org, norm ) )
    {
        return false;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            if ( m_SBoxVec[i]->CheckIntersect( org, norm ) )
            {
                return true;
            }
        }
    }
    else
    {
        //==== Check All Tris In Box ====//
        for ( size_t i = 0 ; i < m_TriVec.size() ; i++ )
        {
            const TTri* t0 = m_TriVec[i];

            if ( triangle_plane_intersect_test( org, norm, t0->m_N0->m_Pnt.v, t0->m_N1->m_Pnt.v, t0->m_N2->m_Pnt.v ) )
            {
                return true;
            }
        }
    }
    return false;
}

double TBndBox::MinDistance( const vec3d &org, const vec3d &norm, double curr_min_dist, vec3d &p1, vec3d &p2 )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_min_dist;
    }

    double mind, maxd;
    m_Box.MinMaxDistPlane( org, norm, mind, maxd );

    // Nearest point of box (closest possible for all items in box) is farther than already observed distance.
    if ( mind > curr_min_dist )
    {
        return curr_min_dist;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            curr_min_dist = m_SBoxVec[i]->MinDistance( org, norm, curr_min_dist, p1, p2 );
        }
    }
    //==== Check All Points Against Other Points ====//
    else
    {
        for ( size_t i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];

            vec3d p1a, p2a;
            double d = triangle_plane_minimum_dist( org, norm, t0->m_N0->m_Pnt, t0->m_N1->m_Pnt, t0->m_N2->m_Pnt, p1a, p2a );

            if ( d < curr_min_dist )
            {
                curr_min_dist = d;
                p1 = p1a;
                p2 = p2a;
            }
        }
    }

    return curr_min_dist;
}

double TBndBox::MaxDistance( const vec3d &org, const vec3d &norm, double curr_max_dist, vec3d &p1, vec3d &p2 )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_max_dist;
    }

    double mind, maxd;
    m_Box.MinMaxDistPlane( org, norm, mind, maxd );

    // Farthest point of box (farthest possible for all items in box) is closer than already observed distance.
    if ( maxd < curr_max_dist )
    {
        return curr_max_dist;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            curr_max_dist = m_SBoxVec[i]->MaxDistance( org, norm, curr_max_dist, p1, p2 );
        }
    }
    //==== Check All Points Against Other Points ====//
    else
    {
        for ( size_t i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];

            vec3d p1a, p2a;
            double d = triangle_plane_maximum_dist( org, norm, t0->m_N0->m_Pnt, t0->m_N1->m_Pnt, t0->m_N2->m_Pnt, p1a, p2a );

            if ( d > curr_max_dist )
            {
                curr_max_dist = d;
                p1 = p1a;
                p2 = p2a;
            }
        }
    }

    return curr_max_dist;
}

double TBndBox::MaxDistanceRay( const vec3d &org, const vec3d &norm, double curr_max_dist, vec3d &p1, vec3d &p2 )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_max_dist;
    }

    double maxd;
    m_Box.MaxDistRay( org, norm, maxd );

    // Farthest point of box (farthest possible for all items in box) is closer than already observed distance.
    if ( maxd < curr_max_dist )
    {
        return curr_max_dist;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            curr_max_dist = m_SBoxVec[i]->MaxDistanceRay( org, norm, curr_max_dist, p1, p2 );
        }
    }
    //==== Check All Points Against Other Points ====//
    else
    {
        for ( size_t i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];

            for ( int inode = 0; inode < 3; inode++ )
            {
                TNode *n = t0->GetTriNode( inode );

                double d = dist_pnt_2_ray( org, norm, n->m_Pnt );
                if ( d > curr_max_dist )
                {
                    curr_max_dist = d;
                    p2 = n->m_Pnt;
                    p1 = proj_pnt_on_ray( org, norm, p2 );
                }
            }
        }
    }

    return curr_max_dist;
}

double TBndBox::MinDistanceRay( const vec3d &org, const vec3d &norm, double curr_min_dist, vec3d &p1, vec3d &p2 )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_min_dist;
    }

    double mind;
    m_Box.MinDistRay( org, norm, mind );

    // Nearest point of box (closest possible for all items in box) is farther than already observed distance.
    if ( mind > curr_min_dist )
    {
        return curr_min_dist;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            curr_min_dist = m_SBoxVec[i]->MinDistanceRay( org, norm, curr_min_dist, p1, p2 );
        }
    }
    //==== Check All Points Against Other Points ====//
    else
    {
        for ( size_t i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];

            gte::DCPQuery < double, gte::Ray3 < double >, gte::Triangle3 < double > > dcpq;

            gte::Vector3 < double > inOrigin, inDirection, v0, v1, v2;

            for ( int j = 0; j < 3; j++ )
            {
                inOrigin[j] = org.v[j];
                inDirection[j] = norm.v[j];
                v0[j] = t0->m_N0->m_Pnt.v[j];
                v1[j] = t0->m_N1->m_Pnt.v[j];
                v2[j] = t0->m_N2->m_Pnt.v[j];
            }

            gte::Ray3 < double > ray( inOrigin, inDirection );

            gte::Triangle3 < double > tri( v0, v1, v2 );

            auto result = dcpq( ray, tri );

            if ( result.distance < curr_min_dist )
            {
                curr_min_dist = result.distance;

                for ( int j = 0; j < 3; j++ )
                {
                    p1.v[j] = result.closest[0][j];
                    p2.v[j] = result.closest[1][j];
                }
            }
        }
    }

    return curr_min_dist;
}

// Distance from a point to a triangle, and the triangle's nearest point.  GTE's conjugate
// gradient query also measures a triangle of zero area.
static double PtTriDistance( const vec3d &pt, const TTri* t, vec3d &cp )
{
    gte::DCPQuery < double, gte::Vector3 < double >, gte::Triangle3 < double > > dcpq;

    gte::Vector3 < double > inPnt, v0, v1, v2;

    for ( int j = 0; j < 3; j++ )
    {
        inPnt[j] = pt.v[j];
        v0[j] = t->m_N0->m_Pnt.v[j];
        v1[j] = t->m_N1->m_Pnt.v[j];
        v2[j] = t->m_N2->m_Pnt.v[j];
    }

    gte::Triangle3 < double > tri( v0, v1, v2 );

    gte::DCPQuery < double, gte::Vector3 < double >, gte::Triangle3 < double > >::Result result = dcpq.UseConjugateGradient( inPnt, tri );

    for ( int j = 0; j < 3; j++ )
    {
        cp.v[j] = result.closest[1][j];
    }

    return result.distance;
}

double TBndBox::MinDistancePt( const vec3d &org, double curr_min_dist, vec3d &p1, vec3d &p2 )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_min_dist;
    }

    double mind;
    m_Box.MinDistPt( org, mind );

    // Nearest point of box (closest possible for all items in box) is farther than already observed distance.
    if ( mind > curr_min_dist )
    {
        return curr_min_dist;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            curr_min_dist = m_SBoxVec[i]->MinDistancePt( org, curr_min_dist, p1, p2 );
        }
    }
    //==== Check All Points Against Other Points ====//
    else
    {
        for ( size_t i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];

            vec3d cp;
            double d = PtTriDistance( org, t0, cp );

            if ( d < curr_min_dist )
            {
                curr_min_dist = d;
                p1 = org;
                p2 = cp;
            }
        }
    }

    return curr_min_dist;
}

double TBndBox::MaxMinDistancePt( TBndBox* other_tbox, double curr_maximin, vec3d &p0, vec3d &p1 )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_maximin;
    }

    // Lipschitz upper bound: min_dist(p, B) is 1-Lipschitz in p, so
    //   max_{p in box} min_dist(p, B)  <=  min_dist(center, B) + radius
    vec3d center = m_Box.GetCenter();
    double radius = m_Box.DiagDist() * 0.5;

    vec3d pa, pb;
    double fcenter = other_tbox->MinDistancePt( center, 1.0e12, pa, pb );

    // No vertex in this subtree can exceed curr_maximin.
    if ( fcenter + radius <= curr_maximin )
    {
        return curr_maximin;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            curr_maximin = m_SBoxVec[i]->MaxMinDistancePt( other_tbox, curr_maximin, p0, p1 );
        }
    }
    //==== Evaluate Vertices Against Other Mesh ====//
    else
    {
        for ( size_t i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];
            TNode* nodes[3] = { t0->m_N0, t0->m_N1, t0->m_N2 };
            for ( int j = 0; j < 3; j++ )
            {
                double d = other_tbox->MinDistancePt( nodes[j]->m_Pnt, 1.0e12, pa, pb );
                if ( d > curr_maximin )
                {
                    curr_maximin = d;
                    p0 = pa;
                    p1 = pb;
                }
            }
        }
    }

    return curr_maximin;
}

double TBndBox::MinAngle( const vec3d &org, const vec3d &norm, const vec3d& ptaxis, const vec3d& axis, double curr_min_angle, int ccw, vec3d &p1, vec3d &p2 )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_min_angle;
    }

    double mina, maxa;
    m_Box.MinMaxAnglePlane( org, norm, ptaxis, axis, ccw, mina, maxa );

    // Nearest point of box (closest possible for all items in box) is farther than already observed distance.
    if ( mina > curr_min_angle )
    {
        return curr_min_angle;
    }

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            curr_min_angle = m_SBoxVec[i]->MinAngle( org, norm, ptaxis, axis, curr_min_angle, ccw, p1, p2 );
        }
    }
    //==== Check All Points Against Other Points ====//
    else
    {
        for ( size_t i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];

            vec3d p1a, p2a;

            for ( int j = 0; j < 3; j++ )
            {
                vec3d prot;
                double a = angle_pnt_2_plane( org, norm, ptaxis, axis, t0->GetTriNode( j )->m_Pnt, ccw, prot );

                if ( a < curr_min_angle )
                {
                    curr_min_angle = a;
                    p1 = t0->GetTriNode( j )->m_Pnt;
                    p2 = prot;
                }
            }
        }
    }

    return curr_min_angle;
}

double TBndBox::MinAngleTri( const vec3d &norm, const vec3d &v0, const vec3d &v1, const vec3d &v2, const vec3d &ptaxis, const vec3d &axis, double curr_min_angle, int ccw, vec3d &p1, vec3d &p2, double len )
{
    if ( m_Box.IsEmpty() )
    {
        return curr_min_angle;
    }

    if ( !m_Box.MinMaxAngleTriangle( norm, v0, v1, v2, ptaxis, axis, ccw, curr_min_angle ) )
    {
        return curr_min_angle;
    }

    // The size of a triangle's normal (twice its area) below which it is degenerate.
    double degen_tol = 1.0e-12 * ( len * len );

    const vec3d tri_verts[3] = { v0, v1, v2 };

    const int edge_a[3] = { 0, 1, 2 };
    const int edge_b[3] = { 1, 2, 0 };

    //==== Recursively Check Sub Boxes ====//
    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            curr_min_angle = m_SBoxVec[i]->MinAngleTri( norm, v0, v1, v2, ptaxis, axis, curr_min_angle, ccw, p1, p2, len );
        }
    }
    //==== Check All Triangles at Leaf ====//
    else
    {
        for ( size_t i = 0; i < m_TriVec.size(); i++ )
        {
            TTri* t0 = m_TriVec[i];

            vec3d m0 = t0->GetTriNode( 0 )->m_Pnt;
            vec3d m1 = t0->GetTriNode( 1 )->m_Pnt;
            vec3d m2 = t0->GetTriNode( 2 )->m_Pnt;
            vec3d m_norm = t0->m_Norm;

            const vec3d mesh_verts[3] = { m0, m1, m2 };

            // Precompute both solutions of angle_pnt_2_plane for each mesh vertex.
            double theta_m[3];
            vec3d m_back[3];
            double theta_m_b[3];
            vec3d m_back_b[3];

            for ( int j = 0; j < 3; j++ )
            {
                vec3d prot1, prot2;
                double theta1, theta2;
                angle_pnt_2_plane_or_nan( v0, norm, ptaxis, axis, mesh_verts[j], ccw, prot1, prot2, theta1, theta2 );

                theta_m[j] = theta1;
                m_back[j] = prot1;

                theta_m_b[j] = theta2;
                m_back_b[j] = prot2;
            }

            // Case (a): mesh vertex swept into T's plane -- check PtInTri on original T.
            for ( int j = 0; j < 3; j++ )
            {
                if ( angle_less( theta_m[j], curr_min_angle ) && PtInTri( v0, v1, v2, m_back[j], degen_tol ) )
                {
                    curr_min_angle = theta_m[j];
                    p1 = mesh_verts[j];
                    p2 = m_back[j];
                }

                if ( angle_less( theta_m_b[j], curr_min_angle ) && PtInTri( v0, v1, v2, m_back_b[j], degen_tol ) )
                {
                    curr_min_angle = theta_m_b[j];
                    p1 = mesh_verts[j];
                    p2 = m_back_b[j];
                }
            }

            // Case (b): T vertex swept into mesh triangle's plane -- check PtInTri on mesh triangle.
            for ( int j = 0; j < 3; j++ )
            {
                vec3d prot1, prot2;
                double theta1, theta2;
                angle_pnt_2_plane_or_nan( m0, m_norm, ptaxis, axis, tri_verts[j], ccw, prot1, prot2, theta1, theta2 );

                if ( angle_less( theta1, curr_min_angle ) && PtInTri( m0, m1, m2, prot1, degen_tol ) )
                {
                    curr_min_angle = theta1;
                    p1 = tri_verts[j];
                    p2 = prot1;
                }

                if ( angle_less( theta2, curr_min_angle ) && PtInTri( m0, m1, m2, prot2, degen_tol ) )
                {
                    curr_min_angle = theta2;
                    p1 = tri_verts[j];
                    p2 = prot2;
                }
            }

            // Case (c): mesh edge / T edge crossing via bisection.
            // Checked for both angle_pnt_2_plane solutions.
            const double tol = 1e-10;
            for ( int me = 0; me < 3; me++ )
            {
                int ia = edge_a[me];
                int ib = edge_b[me];

                for ( int te = 0; te < 3; te++ )
                {
                    int ja = edge_a[te];
                    int jb = edge_b[te];

                    vec3d t_edge = tri_verts[jb] - tri_verts[ja];

                    // Solution 1 straddle test.
                    double sa = dot( norm, cross( t_edge, m_back[ia] - tri_verts[ja] ) );
                    double sb = dot( norm, cross( t_edge, m_back[ib] - tri_verts[ja] ) );

                    if ( sa * sb < 0.0 )
                    {
                        double ta = 0.0, tb = 1.0;
                        for ( int iter = 0; iter < 50; iter++ )
                        {
                            if ( tb - ta < tol )
                            {
                                break;
                            }
                            double tm = 0.5 * ( ta + tb );
                            vec3d pm = mesh_verts[ia] + tm * ( mesh_verts[ib] - mesh_verts[ia] );
                            vec3d prot1, prot2;
                            double theta1, theta2;
                            angle_pnt_2_plane_or_nan( v0, norm, ptaxis, axis, pm, ccw, prot1, prot2, theta1, theta2 );
                            double sm = dot( norm, cross( t_edge, prot1 - tri_verts[ja] ) );
                            if ( sm * sa >= 0.0 )
                            {
                                ta = tm;
                            }
                            else
                            {
                                tb = tm;
                            }
                        }

                        double tm = 0.5 * ( ta + tb );
                        vec3d pm = mesh_verts[ia] + tm * ( mesh_verts[ib] - mesh_verts[ia] );
                        vec3d prot1, prot2;
                        double theta1, theta2;
                        angle_pnt_2_plane_or_nan( v0, norm, ptaxis, axis, pm, ccw, prot1, prot2, theta1, theta2 );

                        if ( angle_less( theta1, curr_min_angle ) && PtInTri( v0, v1, v2, prot1, degen_tol ) )
                        {
                            curr_min_angle = theta1;
                            p1 = pm;
                            p2 = prot1;
                        }
                    }

                    // Solution 2 straddle test.
                    double sa_b = dot( norm, cross( t_edge, m_back_b[ia] - tri_verts[ja] ) );
                    double sb_b = dot( norm, cross( t_edge, m_back_b[ib] - tri_verts[ja] ) );

                    if ( sa_b * sb_b < 0.0 )
                    {
                        double ta = 0.0, tb = 1.0;
                        for ( int iter = 0; iter < 50; iter++ )
                        {
                            if ( tb - ta < tol )
                            {
                                break;
                            }
                            double tm = 0.5 * ( ta + tb );
                            vec3d pm = mesh_verts[ia] + tm * ( mesh_verts[ib] - mesh_verts[ia] );
                            vec3d prot1, prot2;
                            double theta1, theta2;
                            angle_pnt_2_plane_or_nan( v0, norm, ptaxis, axis, pm, ccw, prot1, prot2, theta1, theta2 );
                            double sm_b = dot( norm, cross( t_edge, prot2 - tri_verts[ja] ) );
                            if ( sm_b * sa_b >= 0.0 )
                            {
                                ta = tm;
                            }
                            else
                            {
                                tb = tm;
                            }
                        }

                        double tm = 0.5 * ( ta + tb );
                        vec3d pm = mesh_verts[ia] + tm * ( mesh_verts[ib] - mesh_verts[ia] );
                        vec3d prot1, prot2;
                        double theta1, theta2;
                        angle_pnt_2_plane_or_nan( v0, norm, ptaxis, axis, pm, ccw, prot1, prot2, theta1, theta2 );

                        if ( angle_less( theta2, curr_min_angle ) && PtInTri( v0, v1, v2, prot2, degen_tol ) )
                        {
                            curr_min_angle = theta2;
                            p1 = pm;
                            p2 = prot2;
                        }
                    }
                }
            }
        }
    }

    return curr_min_angle;
}

// checkSharedEdges is a flag needed when meshes need to check for self-intersections.
// Setting this flag to true causes a check such that pairs of tris that share an edge are skipped.
// This avoids lots of pedantic intersections.
// However, this check is somewhat slow and is not needed in the normal case of intersecting independent
// meshes.
static void RecordTouch( TTri* t0, TTri* t1 );

// The location of tri_tri_intersect's loc as an ISectSnap location.
static int ISectLocOf( int loc )
{
    if ( loc == TRI_TRI_INTERIOR )
    {
        return ISECT_INTERIOR;
    }
    if ( loc == TRI_TRI_EDGE )
    {
        return ISECT_EDGE;
    }
    if ( loc == TRI_TRI_VERTEX )
    {
        return ISECT_VERTEX;
    }
    return ISECT_UNKNOWN;
}

// Where the ends of t0 and t1's intersection lie on each, from the edges that made them: end i at
// loc[i][t], index[i][t] on tri t, as ISectSnap locations.
static void ISectEndPlaces( TTri* t0, TTri* t1, const int made[6], int loc[2][2], int index[2][2] )
{
    tri_tri_end ends[2];
    tri_tri_intersection_ends( t0->m_N0->m_Pnt.v, t0->m_N1->m_Pnt.v, t0->m_N2->m_Pnt.v,
                               t1->m_N0->m_Pnt.v, t1->m_N1->m_Pnt.v, t1->m_N2->m_Pnt.v,
                               made, ends );
    for ( int i = 0 ; i < 2 ; i++ )
    {
        for ( int t = 0 ; t < 2 ; t++ )
        {
            loc[i][t] = ISectLocOf( ends[i].loc[t] );
            index[i][t] = ends[i].index[t];
        }
    }
}

// Where the ends of an intersection edge lie, from the side of tri own (0 or 1) of the intersection
// that made it with other_tri.
static void SetISectEnds( TISectEdge* ie, TTri* other_tri, const int loc[2][2], const int index[2][2], int own )
{
    ie->m_OtherTri = other_tri;
    for ( int i = 0 ; i < 2 ; i++ )
    {
        ie->m_End[i].m_OwnLoc = loc[i][ own ];
        ie->m_End[i].m_OwnIndex = index[i][ own ];
        ie->m_End[i].m_OtherLoc = loc[i][ 1 - own ];
        ie->m_End[i].m_OtherIndex = index[i][ 1 - own ];
    }
}

// The ends e0, e1 of the intersection of t0 and t1, at loc[i][t], index[i][t] on tri t, renamed by the
// features within snapTol of them and put where every pair of tris that names them the same puts
// them; an end with no name keeps its computed point and an unknown place.  pnt[i][t] is end i as
// tri t sees it.  False when both ends are one point: they have one name, or one point on each tri.
static bool SnapISectEnds( TTri* t0, TTri* t1, int loc[2][2], int index[2][2], const vec3d & e0, const vec3d & e1,
                           double snapTol, vec3d pnt[2][2] )
{
    vec3d tri[2][3] = { { t0->m_N0->m_Pnt, t0->m_N1->m_Pnt, t0->m_N2->m_Pnt },
                        { t1->m_N0->m_Pnt, t1->m_N1->m_Pnt, t1->m_N2->m_Pnt } };
    const vec3d * const tp[2] = { tri[0], tri[1] };
    vec3d e[2] = { e0, e1 };
    ISectName name[2];
    bool named[2];
    for ( int i = 0 ; i < 2 ; i++ )
    {
        vec3d p;
        named[i] = SnapISectEnd( tp, snapTol, loc[i], index[i], name[i], p );
        for ( int t = 0 ; t < 2 ; t++ )
        {
            if ( named[i] )
            {
                pnt[i][t] = ISectEndPntOn( tri[t], loc[i][t], index[i][t], p );
            }
            else
            {
                loc[i][t] = ISECT_UNKNOWN;
                index[i][t] = -1;
                pnt[i][t] = e[i];
            }
        }
    }
    if ( named[0] && named[1] &&
         ( ISectNameEqual( name[0], name[1] ) || ( pnt[0][0] == pnt[1][0] && pnt[0][1] == pnt[1][1] ) ) )
    {
        return false;
    }
    return true;
}

void TBndBox::Intersect( TBndBox* iBox, double tol, double snapTol, bool UWFlag, bool checkSharedEdges )
{
#ifdef DEBUG_TMESH
    static int fig = 0;
#endif

    if ( m_Box.IsEmpty() )
    {
        return;
    }

    int i;

    if ( !Compare( m_Box, iBox->m_Box ) )
    {
        return;
    }

    if ( m_SBoxVec[0] )
    {
        for ( i = 0 ; i < 8 ; i++ )
        {
            iBox->Intersect( m_SBoxVec[i], tol, snapTol, UWFlag, checkSharedEdges );
        }
    }
    else if ( iBox->m_SBoxVec[0] )
    {
        for ( i = 0 ; i < 8 ; i++ )
        {
            iBox->m_SBoxVec[i]->Intersect( this, tol, snapTol, UWFlag, checkSharedEdges );
        }
    }
    else
    {
        for ( i = 0 ; i < ( int )m_TriVec.size() ; i++ )
        {
            TTri* t0 = m_TriVec[i];
            for ( int j = 0 ; j < ( int )iBox->m_TriVec.size() ; j++ )
            {
                TTri* t1 = iBox->m_TriVec[j];

                if ( t0 == t1 )
                {
                    continue;
                }

                if ( checkSharedEdges && t0->ShareEdge( t1 ) )
                {
                    if ( !UWFlag )
                    {
                        RecordTouch( t0, t1 );
                    }
                    continue;
                }

                int coplanarFlag = 0; // Must be initialized to 0 before use in tri_tri_intersection_test_3d
                vec3d e0;
                vec3d e1;

                int made[6];

                int iflag = tri_tri_intersection_test_3d(
                                t0->m_N0->m_Pnt.v, t0->m_N1->m_Pnt.v, t0->m_N2->m_Pnt.v,
                                t1->m_N0->m_Pnt.v, t1->m_N1->m_Pnt.v, t1->m_N2->m_Pnt.v,
                                &coplanarFlag, e0.v, e1.v, made );

                if ( iflag && !UWFlag )
                {
                    RecordTouch( t0, t1 );
                }

                if ( iflag && ( coplanarFlag || dist( e0, e1 ) <= tol ) )
                {
                    t0->m_ContactFlag = true;
                    t1->m_ContactFlag = true;
                }

                if ( iflag && !coplanarFlag )
                {
                    if ( UWFlag )
                    {
                        if ( dist( e0, e1 ) > tol ) // was 1e-6
                        {
                            // Figure out which tri has xyz info
                            TTri* tri;
                            int d_info = TNode::HAS_XYZ; // desired info number
                            if ( ( t0->m_N0->GetCoordInfo() & d_info ) == d_info &&
                                 ( t0->m_N1->GetCoordInfo() & d_info ) == d_info &&
                                 ( t0->m_N2->GetCoordInfo() & d_info ) == d_info )
                            {
                                tri = t0;
                            }
                            else
                            {
                                tri = t1;
                            }
                            // Use Bilinear interpolation to convert edge uw points to xyz points
                            vec3d e0xyz = tri->CompPnt( e0 );
                            vec3d e1xyz = tri->CompPnt( e1 );

                            // Create the new edges

                            TISectEdge* ie0 = new TISectEdge();
                            int info = TNode::HAS_UW | TNode::HAS_XYZ;
                            ie0->m_N0 = new TNode();
                            ie0->m_N0->SetUWPnt( e0 );
                            ie0->m_N0->SetXYZPnt( e0xyz );
                            ie0->m_N0->MakePntUW();
                            ie0->m_N0->SetCoordInfo( info );
                            ie0->m_N1 = new TNode();
                            ie0->m_N1->SetUWPnt( e1 );
                            ie0->m_N1->SetXYZPnt( e1xyz );
                            ie0->m_N1->MakePntUW();
                            ie0->m_N1->SetCoordInfo( info );

                            TISectEdge* ie1 = new TISectEdge();
                            ie1->m_N0 = new TNode();
                            ie1->m_N0->SetUWPnt( e0 );
                            ie1->m_N0->SetXYZPnt( e0xyz );
                            ie1->m_N0->MakePntUW();
                            ie1->m_N0->SetCoordInfo( info );
                            ie1->m_N1 = new TNode();
                            ie1->m_N1->SetUWPnt( e1 );
                            ie1->m_N1->SetXYZPnt( e1xyz );
                            ie1->m_N1->MakePntUW();
                            ie1->m_N1->SetCoordInfo( info );

                            t0->m_ISectEdgeVec.push_back( ie0 );
                            t1->m_ISectEdgeVec.push_back( ie1 );

#ifdef DEBUG_TMESH
                            if ( !tri->InTri( e0xyz ) || !tri->InTri( e1xyz ) )
                            {
                                printf( "%% Outlier point created %s : %d\n", __FILE__, __LINE__ );

                                printf( "t0 = [%.24e %.24e %.24e;\n", t0->m_N0->m_Pnt.x(), t0->m_N0->m_Pnt.y(), t0->m_N0->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t0->m_N1->m_Pnt.x(), t0->m_N1->m_Pnt.y(), t0->m_N1->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t0->m_N2->m_Pnt.x(), t0->m_N2->m_Pnt.y(), t0->m_N2->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e];\n", t0->m_N0->m_Pnt.x(), t0->m_N0->m_Pnt.y(), t0->m_N0->m_Pnt.z() );

                                printf( "t1 = [%.24e %.24e %.24e;\n", t1->m_N0->m_Pnt.x(), t1->m_N0->m_Pnt.y(), t1->m_N0->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t1->m_N1->m_Pnt.x(), t1->m_N1->m_Pnt.y(), t1->m_N1->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t1->m_N2->m_Pnt.x(), t1->m_N2->m_Pnt.y(), t1->m_N2->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e];\n", t1->m_N0->m_Pnt.x(), t1->m_N0->m_Pnt.y(), t1->m_N0->m_Pnt.z() );

                                printf( "e0 = [%.24e %.24e %.24e;\n", e0.x(), e0.y(), e0.z() );
                                printf( "      %.24e %.24e %.24e];\n", e1.x(), e1.y(), e1.z() );

                                printf( "figure( %d );\n", fig + 3 );
                                printf( "plot3( t0(:,1), t0(:,2), t0(:,3) )\n" );
                                printf( "hold on;\n" );
                                printf( "plot3( t1(:,1), t1(:,2), t1(:,3) )\n" );
                                printf( "plot3( e0(:,1), e0(:,2), e0(:,3), '-o' )\n" );
                                printf( "hold off;\n\n" );

                                printf( "figure( 1 );\n" );
                                printf( "plot3( t0(:,1), t0(:,2), t0(:,3) )\n" );
                                printf( "hold on;\n" );
                                printf( "plot3( t1(:,1), t1(:,2), t1(:,3) )\n" );
                                printf( "plot3( e0(:,1), e0(:,2), e0(:,3), '-o' )\n" );


                                printf( "t0 = [%.24e %.24e %.24e;\n", t0->m_N0->m_Pnt.x(), t0->m_N0->m_UWPnt.y(), t0->m_N0->m_UWPnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t0->m_N1->m_UWPnt.x(), t0->m_N1->m_UWPnt.y(), t0->m_N1->m_UWPnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t0->m_N2->m_UWPnt.x(), t0->m_N2->m_UWPnt.y(), t0->m_N2->m_UWPnt.z() );
                                printf( "      %.24e %.24e %.24e];\n", t0->m_N0->m_UWPnt.x(), t0->m_N0->m_UWPnt.y(), t0->m_N0->m_UWPnt.z() );

                                printf( "t1 = [%.24e %.24e %.24e;\n", t1->m_N0->m_UWPnt.x(), t1->m_N0->m_UWPnt.y(), t1->m_N0->m_UWPnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t1->m_N1->m_UWPnt.x(), t1->m_N1->m_UWPnt.y(), t1->m_N1->m_UWPnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t1->m_N2->m_UWPnt.x(), t1->m_N2->m_UWPnt.y(), t1->m_N2->m_UWPnt.z() );
                                printf( "      %.24e %.24e %.24e];\n", t1->m_N0->m_UWPnt.x(), t1->m_N0->m_UWPnt.y(), t1->m_N0->m_UWPnt.z() );

                                printf( "e0 = [%.24e %.24e %.24e;\n", e0xyz.x(), e0xyz.y(), e0xyz.z() );
                                printf( "      %.24e %.24e %.24e];\n", e1xyz.x(), e1xyz.y(), e1xyz.z() );

                                printf( "figure( %d );\n", fig + 103 );
                                printf( "plot( t0(:,1), t0(:,2) )\n" );
                                printf( "hold on;\n" );
                                printf( "plot( t1(:,1), t1(:,2) )\n" );
                                printf( "plot( e0(:,1), e0(:,2), '-o' )\n" );
                                printf( "hold off;\n\n" );

                                printf( "figure( 2 );\n" );
                                printf( "plot( t0(:,1), t0(:,2) )\n" );
                                printf( "hold on;\n" );
                                printf( "plot( t1(:,1), t1(:,2) )\n" );
                                printf( "plot( e0(:,1), e0(:,2), '-o' )\n" );

                                fig++;
                            }
#endif

                            // The ISectEdges added by this code end up causing problems down the line, most frequently
                            // observed as corrupted corner meshes for subsurface control surfaces.  Removing this code
                            // appears to help and does not have any adverse effects that have bene observed.  However,
                            // This is being commented out (rather than removed) to make returning to this decision
                            // later easy.
                            //
                            // This is the only call site for SplitAliasEdges, so total removal may be possible later.
                            // if ( tri->GetTMeshPtr() )
                            // {
                            //     tri->GetTMeshPtr()->SplitAliasEdges( tri, tri->m_ISectEdgeVec.back() );
                            // }

                        }
                    }
                    else
                    {
                        if ( dist( e0, e1 ) > tol )
                        {
                            if ( !t0->InTri( e0 ) || !t0->InTri( e1 ) || !t1->InTri( e0 ) || !t1->InTri( e1 ) )
                            {
                                // tri_tri_intersection_test_3d() above gives bonkers results in situations with
                                // two triangles that share a point along a colinear edge.  The resulting intersection
                                // segment fails this InTri() test, so this code seems to filter this failure out.
                                t0->m_ContactFlag = true;
                                t1->m_ContactFlag = true;
                                continue;
                            }

                            int loc[2][2];
                            int index[2][2];
                            ISectEndPlaces( t0, t1, made, loc, index );
                            int classified[2][2] = { { loc[0][0], loc[0][1] }, { loc[1][0], loc[1][1] } };

                            // Both ends at one point touch with no edge.
                            vec3d pnt[2][2];
                            if ( !SnapISectEnds( t0, t1, loc, index, e0, e1, snapTol, pnt ) )
                            {
                                t0->m_ContactFlag = true;
                                t1->m_ContactFlag = true;
                                continue;
                            }

                            TISectEdge* ie0 = new TISectEdge();
                            int info = TNode::HAS_UW | TNode::HAS_XYZ;
                            ie0->m_N0 = new TNode();
                            ie0->m_N0->m_Pnt = pnt[0][0];
                            ie0->m_N0->m_UWPnt = t0->CompUW( pnt[0][0] );
                            ie0->m_N0->SetCoordInfo( info );
                            ie0->m_N1 = new TNode();
                            ie0->m_N1->m_Pnt = pnt[1][0];
                            ie0->m_N1->m_UWPnt = t0->CompUW( pnt[1][0] );
                            ie0->m_N1->SetCoordInfo( info );

                            TISectEdge* ie1 = new TISectEdge();
                            ie1->m_N0 = new TNode();
                            ie1->m_N0->m_Pnt = pnt[0][1];
                            ie1->m_N0->m_UWPnt = t1->CompUW( pnt[0][1] );
                            ie1->m_N0->SetCoordInfo( info );
                            ie1->m_N1 = new TNode();
                            ie1->m_N1->m_Pnt = pnt[1][1];
                            ie1->m_N1->m_UWPnt = t1->CompUW( pnt[1][1] );
                            ie1->m_N1->SetCoordInfo( info );

                            SetISectEnds( ie0, t1, loc, index, 0 );
                            SetISectEnds( ie1, t0, loc, index, 1 );
                            for ( int e = 0 ; e < 2 ; e++ )
                            {
                                ie0->m_End[e].m_OntoEdge = classified[e][0] == ISECT_INTERIOR && loc[e][0] == ISECT_EDGE;
                                ie1->m_End[e].m_OntoEdge = classified[e][1] == ISECT_INTERIOR && loc[e][1] == ISECT_EDGE;
                            }

                            t0->m_ISectEdgeVec.push_back( ie0 );
                            t1->m_ISectEdgeVec.push_back( ie1 );

#ifdef DEBUG_TMESH
                            if ( !t0->InTri( e0 ) || !t0->InTri( e1 ) || !t1->InTri( e0 ) || !t1->InTri( e1 ) && false )
                            {
                                printf( "%% Outlier point created %s : %d\n", __FILE__, __LINE__ );

                                printf( "t0 = [%.24e %.24e %.24e;\n", t0->m_N0->m_Pnt.x(), t0->m_N0->m_Pnt.y(), t0->m_N0->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t0->m_N1->m_Pnt.x(), t0->m_N1->m_Pnt.y(), t0->m_N1->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t0->m_N2->m_Pnt.x(), t0->m_N2->m_Pnt.y(), t0->m_N2->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e];\n", t0->m_N0->m_Pnt.x(), t0->m_N0->m_Pnt.y(), t0->m_N0->m_Pnt.z() );

                                printf( "t1 = [%.24e %.24e %.24e;\n", t1->m_N0->m_Pnt.x(), t1->m_N0->m_Pnt.y(), t1->m_N0->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t1->m_N1->m_Pnt.x(), t1->m_N1->m_Pnt.y(), t1->m_N1->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e;\n", t1->m_N2->m_Pnt.x(), t1->m_N2->m_Pnt.y(), t1->m_N2->m_Pnt.z() );
                                printf( "      %.24e %.24e %.24e];\n", t1->m_N0->m_Pnt.x(), t1->m_N0->m_Pnt.y(), t1->m_N0->m_Pnt.z() );

                                printf( "e0 = [%.24e %.24e %.24e;\n", e0.x(), e0.y(), e0.z() );
                                printf( "      %.24e %.24e %.24e];\n", e1.x(), e1.y(), e1.z() );

                                printf( "figure( %d );\n", fig + 2 );
                                printf( "plot3( t0(:,1), t0(:,2), t0(:,3) )\n" );
                                printf( "hold on;\n" );
                                printf( "plot3( t1(:,1), t1(:,2), t1(:,3) )\n" );
                                printf( "plot3( e0(:,1), e0(:,2), e0(:,3), '-o' )\n" );
                                printf( "hold off;\n\n" );

                                printf( "figure( 1 );\n" );
                                printf( "plot3( t0(:,1), t0(:,2), t0(:,3) )\n" );
                                printf( "hold on;\n" );
                                printf( "plot3( t1(:,1), t1(:,2), t1(:,3) )\n" );
                                printf( "plot3( e0(:,1), e0(:,2), e0(:,3), '-o' )\n" );

                                fig++;
                            }
#endif
                        }
                    }
                }
            }
        }
    }
}

//==== The tris of every leaf box within tol of pnt ====//
void TBndBox::FindTrisNear( const vec3d & pnt, double tol, vector < TTri* > & triVec ) const
{
    // An empty box has its min above its max, so no point is near it.
    const vec3d lo = m_Box.GetMin();
    const vec3d hi = m_Box.GetMax();
    if ( pnt.x() < lo.x() - tol || pnt.x() > hi.x() + tol ||
         pnt.y() < lo.y() - tol || pnt.y() > hi.y() + tol ||
         pnt.z() < lo.z() - tol || pnt.z() > hi.z() + tol )
    {
        return;
    }

    if ( m_SBoxVec[0] )
    {
        for ( int i = 0 ; i < 8 ; i++ )
        {
            m_SBoxVec[i]->FindTrisNear( pnt, tol, triVec );
        }
        return;
    }

    triVec.insert( triVec.end(), m_TriVec.begin(), m_TriVec.end() );
}

void  TBndBox::RayCast( const vec3d & orig, const vec3d & dir, double len, vector<double> & tParmVec, vector <TTri*> & triVec ) const
{
    if ( m_Box.IsEmpty() )
    {
        return;
    }

    int i;

    double coord[3];

    if( !intersectRayAABB( m_Box.GetMin().v, m_Box.GetMax().v, orig.v, dir.v, coord ) )
    {
        return;
    }

    if ( m_SBoxVec[0] )
    {
        for ( i = 0 ; i < 8 ; i++ )
        {
            m_SBoxVec[i]->RayCast( orig, dir, len, tParmVec, triVec );
        }
        return;
    }

    //==== Check All Tris In Box ====//
    double tparm, uparm, vparm;

    // The ray's determinant with a tri (length squared) below which it lies in the tri's plane, and
    // the distance within which two crossings are one.  Relative to the model length len.
    double det_tol = 1.0e-12 * ( len * len );
    double dup_tol = 1.0e-10 * len;

    for ( i = 0 ; i < ( int )m_TriVec.size() ; i++ )
    {
        TTri* tri = m_TriVec[i];
        int iFlag = intersect_triangle( orig.v, dir.v,
                                        tri->m_N0->m_Pnt.v, tri->m_N1->m_Pnt.v, tri->m_N2->m_Pnt.v, &tparm, &uparm, &vparm, det_tol );

        if ( iFlag && tparm > 0.0 )
        {
            //==== Find If T is Already Included ====//
            int dupFlag = 0;
            for ( int j = 0 ; j < ( int )tParmVec.size() ; j++ )
            {
                if ( std::abs( tparm - tParmVec[j] ) < dup_tol )
                {
                    dupFlag = 1;
                    break;
                }
            }

            if ( !dupFlag )
            {
                tParmVec.push_back( tparm );
                triVec.push_back( tri );
            }
        }
    }

}



//===============================================//
//===============================================//
//===============================================//
//===============================================//
//                  TMesh
//===============================================//
//===============================================//
//===============================================//
//===============================================//
TMesh::TMesh() : m_EdgePool( sizeof( TEdge ) )
{
    Init();
}

TEdge* TMesh::NewEdge()
{
    return new ( m_EdgePool.Alloc() ) TEdge();
}

void TMesh::DestroyEdge( TEdge* e )
{
    e->~TEdge();
    m_EdgePool.Free( e );
}

void TMesh::Init()
{
    m_MaterialID = 0;
    m_SurfCfdType = vsp::CFD_NORMAL;
    m_SurfType = vsp::NORMAL_SURF;
    m_ThickSurf = true;
    m_FlatPatch = false;
    m_MassPrior = 0;
    m_Density = 0;
    m_ShellMassArea = 0;
    m_ShellFlag = false;
    m_DeleteMeFlag = false;
    m_RecordTouches = false;
    m_TheoArea = m_WetArea = 0.0;
    m_TheoVol    = m_WetVol = 0.0;
    m_SurfNum = 0;
    m_PlateNum = -1;
    m_CopyIndex = -1;
    m_AreaCenter = vec3d(0,0,0);
    m_GuessVol = 0;
    m_Wmin = DBL_MAX;
    m_Uscale = DBL_MIN;
    m_Wscale = DBL_MIN;

    m_ModelLen = 0.0; // Set by each path that intersects the mesh.

    m_OriginGeomID = "";
    m_NameStr = "";

    m_SurfType = -1;
}

TMesh::~TMesh()
{
    Wype();
}

void TMesh::Wype()
{
    ClearData();

    Init();
}

// Frees everything the mesh holds -- tris, nodes, edges, open tris, areas, maps and points -- and
// returns the memory, keeping its attributes: name, flags, type and IDs.
void TMesh::ClearData()
{
    ClearTouches();

    for ( int i = 0 ; i < ( int )m_TVec.size() ; i++ )
    {
        delete m_TVec[i];
    }
    m_TVec.clear();
    m_TVec.shrink_to_fit();

    for ( int i = 0 ; i < ( int )m_NVec.size() ; i++ )
    {
        delete m_NVec[i];
    }
    m_NVec.clear();
    m_NVec.shrink_to_fit();

    for ( int i = 0 ; i < ( int )m_EVec.size() ; i++ )
    {
        DestroyEdge( m_EVec[i] );
    }
    m_EVec.clear();
    m_EVec.shrink_to_fit();

    m_TBox.Reset();

    m_InGroup.clear();

    m_CompAreaVec.clear();
    m_TagTheoAreaVec.clear();
    m_TagWetAreaVec.clear();

    m_NonClosedTriVec.clear();
    m_NonClosedBox.Reset();

    m_VertVec.clear();

    m_UWPnts.clear();
    m_XYZPnts.clear();

    m_NAMap.clear();
    m_NSMMap.clear();
    m_EAMap.clear();
    m_ESMMap.clear();
}

void TMesh::copy( TMesh* m )
{
    CopyAttributes( m );
    m_TVec.clear();
    m_NVec.clear();

    for ( int i = 0 ; i < ( int )m->m_TVec.size() ; i++ )
    {
        TTri* tri = new TTri( this );
        tri->m_N0   = new TNode();
        tri->m_N1   = new TNode();
        tri->m_N2   = new TNode();

        tri->m_Norm    = m->m_TVec[i]->m_Norm;
        tri->m_iQuad    = m->m_TVec[i]->m_iQuad;
        tri->m_jref     = m->m_TVec[i]->m_jref;
        tri->m_kref     = m->m_TVec[i]->m_kref;
        tri->m_FanID    = m->m_TVec[i]->m_FanID;
        tri->m_ID    = m->m_TVec[i]->m_ID;
        tri->m_Tags = m->m_TVec[i]->m_Tags;
        tri->m_GeomID = m->m_TVec[i]->m_GeomID;
        tri->m_Density = m->m_TVec[i]->m_Density;

        tri->m_N0->m_Pnt = m->m_TVec[i]->m_N0->m_Pnt;
        tri->m_N1->m_Pnt = m->m_TVec[i]->m_N1->m_Pnt;
        tri->m_N2->m_Pnt = m->m_TVec[i]->m_N2->m_Pnt;

        tri->m_N0->m_UWPnt = m->m_TVec[i]->m_N0->m_UWPnt;
        tri->m_N1->m_UWPnt = m->m_TVec[i]->m_N1->m_UWPnt;
        tri->m_N2->m_UWPnt = m->m_TVec[i]->m_N2->m_UWPnt;

        m_TVec.push_back( tri );
        m_NVec.push_back( tri->m_N0 );
        m_NVec.push_back( tri->m_N1 );
        m_NVec.push_back( tri->m_N2 );
    }
}

// A copy of another mesh with a matrix applied as it is copied.  When flipnormal is set (the
// matrix reflects), two corners of each triangle are swapped so the winding agrees with the
// outward normal.  The caller passes flipnormal rather than it being read off the determinant.
void TMesh::copyPlaced( TMesh* m, const Matrix4d &mat, bool flipnormal )
{
    CopyAttributes( m );
    m_TVec.clear();
    m_NVec.clear();

    m_AreaCenter = mat.xform( m_AreaCenter );

    for ( int i = 0 ; i < ( int )m->m_TVec.size() ; i++ )
    {
        TTri* tri = new TTri( this );
        tri->m_N0   = new TNode();
        tri->m_N1   = new TNode();
        tri->m_N2   = new TNode();

        tri->m_Norm    = mat.xformnorm( m->m_TVec[i]->m_Norm );
        tri->m_iQuad    = m->m_TVec[i]->m_iQuad;
        tri->m_jref     = m->m_TVec[i]->m_jref;
        tri->m_kref     = m->m_TVec[i]->m_kref;
        tri->m_FanID    = m->m_TVec[i]->m_FanID;
        tri->m_ID    = m->m_TVec[i]->m_ID;
        tri->m_Tags = m->m_TVec[i]->m_Tags;
        tri->m_GeomID = m->m_TVec[i]->m_GeomID;
        tri->m_Density = m->m_TVec[i]->m_Density;

        // Swap two corners when the matrix reflects; UW pairs move with their corners.
        TNode* src1 = m->m_TVec[i]->m_N1;
        TNode* src2 = m->m_TVec[i]->m_N2;
        if ( flipnormal )
        {
            std::swap( src1, src2 );
        }

        tri->m_N0->m_Pnt = mat.xform( m->m_TVec[i]->m_N0->m_Pnt );
        tri->m_N1->m_Pnt = mat.xform( src1->m_Pnt );
        tri->m_N2->m_Pnt = mat.xform( src2->m_Pnt );

        tri->m_N0->m_UWPnt = m->m_TVec[i]->m_N0->m_UWPnt;
        tri->m_N1->m_UWPnt = src1->m_UWPnt;
        tri->m_N2->m_UWPnt = src2->m_UWPnt;

        m_TVec.push_back( tri );
        m_NVec.push_back( tri->m_N0 );
        m_NVec.push_back( tri->m_N1 );
        m_NVec.push_back( tri->m_N2 );
    }
}

void TMesh::copyFewerNodes( TMesh* m )
{
    CopyAttributes( m );
    m_TVec.clear();
    m_NVec.clear();

    m_NVec.reserve( m->m_NVec.size() );
    for ( int i = 0 ; i < ( int )m->m_NVec.size() ; i++ )
    {
        m->m_NVec[i]->m_ID = i;
        m_NVec.push_back( new TNode() );
        m_NVec[i]->m_Pnt = m->m_NVec[i]->m_Pnt;
        m_NVec[i]->m_UWPnt = m->m_NVec[i]->m_UWPnt;
        m_NVec[i]->m_ID = m->m_NVec[i]->m_ID;
    }

    m_TVec.reserve( m->m_TVec.size() );
    for ( int i = 0 ; i < ( int )m->m_TVec.size() ; i++ )
    {
        TTri* tri = new TTri( this );
        tri->m_N0 = m_NVec[ m->m_TVec[i]->m_N0->m_ID ];
        tri->m_N1 = m_NVec[ m->m_TVec[i]->m_N1->m_ID ];
        tri->m_N2 = m_NVec[ m->m_TVec[i]->m_N2->m_ID ];

        tri->m_Norm = m->m_TVec[i]->m_Norm;
        tri->m_iQuad = m->m_TVec[i]->m_iQuad;
        tri->m_jref = m->m_TVec[i]->m_jref;
        tri->m_kref = m->m_TVec[i]->m_kref;
        tri->m_FanID = m->m_TVec[i]->m_FanID;
        tri->m_ID = m->m_TVec[i]->m_ID;
        tri->m_Tags = m->m_TVec[i]->m_Tags;
        tri->m_GeomID = m->m_TVec[i]->m_GeomID;
        tri->m_Density = m->m_TVec[i]->m_Density;

        m_TVec.push_back( tri );
    }
}

void TMesh::CopyFlatten( TMesh* m )
{
    CopyAttributes( m );
    m_TVec.clear();
    m_NVec.clear();

    for ( int i = 0 ; i < ( int )m->m_TVec.size() ; i++ )
    {
        TTri* orig_tri = m->m_TVec[i];

        if ( orig_tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )orig_tri->m_SplitVec.size() ; s++ )
            {
                TTri* s_tri = orig_tri->m_SplitVec[s];
                if ( !s_tri->m_IgnoreTriFlag )
                {
                    AddTri( s_tri->m_N0, s_tri->m_N1, s_tri->m_N2, s_tri->m_Norm, orig_tri->m_iQuad );
                    m_TVec.back()->m_Tags = s_tri->m_Tags;
                    m_TVec.back()->m_jref = s_tri->m_jref;
                    m_TVec.back()->m_kref = s_tri->m_kref;
                    m_TVec.back()->m_FanID = s_tri->m_FanID;
                    m_TVec.back()->m_ID = s_tri->m_ID;
                    m_TVec.back()->m_GeomID = s_tri->m_GeomID;
                    m_TVec.back()->m_Density = s_tri->m_Density;
                }
            }
        }
        else
        {
            if ( !orig_tri->m_IgnoreTriFlag )
            {
                AddTri( orig_tri->m_N0, orig_tri->m_N1, orig_tri->m_N2, orig_tri->m_Norm, orig_tri->m_iQuad );
                m_TVec.back()->m_Tags = orig_tri->m_Tags;
                m_TVec.back()->m_jref = orig_tri->m_jref;
                m_TVec.back()->m_kref = orig_tri->m_kref;
                m_TVec.back()->m_FanID = orig_tri->m_FanID;
                m_TVec.back()->m_ID = orig_tri->m_ID;
                m_TVec.back()->m_GeomID = orig_tri->m_GeomID;
                m_TVec.back()->m_Density = orig_tri->m_Density;
            }
        }
    }
}

bool TMesh::CheckEmpty()
{
    // Mirror CopyFlatten()'s triangle selection: a tri contributes a kept triangle if
    // it is not ignored -- or, when it was split, if any of its split tris is not
    // ignored.  If nothing would be kept, the flattened mesh would be empty.  Return
    // on the first kept tri so the common (non-empty) case is cheap.
    for ( int i = 0 ; i < ( int )m_TVec.size() ; i++ )
    {
        TTri* orig_tri = m_TVec[i];

        if ( orig_tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )orig_tri->m_SplitVec.size() ; s++ )
            {
                if ( !orig_tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    return false;
                }
            }
        }
        else
        {
            if ( !orig_tri->m_IgnoreTriFlag )
            {
                return false;
            }
        }
    }
    return true;
}

void TMesh::UndoMeshIntersect()
{
    RemoveIsectEdges();   // Delete the intersection edges stored on each tri.
    IgnoreNone();         // Clear m_IgnoreTriFlag on tris and their split tris.

    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        // Delete the split tris created by the intersection so the original tri is used
        // directly again.  m_GeomID / m_Density on the original are build-time data and
        // are left untouched -- the intersection only copied them onto the split tris
        // being deleted here.
        for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
        {
            delete tri->m_SplitVec[s];
        }
        tri->m_SplitVec.clear();

        // Drop the inside/outside classification computed during the intersection.
        tri->m_insideSurf.clear();
    }
}

void TMesh::FlattenInPlace()
{
    vector< TTri* > origTVec = m_TVec;
    m_TVec.clear();
    vector< TNode* > origNVec = m_NVec;
    m_NVec.clear();

    for ( int i = 0 ; i < ( int )origTVec.size() ; i++ )
    {
        TTri* orig_tri = origTVec[i];

        if ( orig_tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )orig_tri->m_SplitVec.size() ; s++ )
            {
                TTri* s_tri = orig_tri->m_SplitVec[s];
                if ( !s_tri->m_IgnoreTriFlag )
                {
                    AddTri( s_tri->m_N0, s_tri->m_N1, s_tri->m_N2, s_tri->m_Norm, orig_tri->m_iQuad );
                    m_TVec.back()->m_Tags = s_tri->m_Tags;
                    m_TVec.back()->m_jref = s_tri->m_jref;
                    m_TVec.back()->m_kref = s_tri->m_kref;
                    m_TVec.back()->m_FanID = s_tri->m_FanID;
                    m_TVec.back()->m_ID = s_tri->m_ID;
                    m_TVec.back()->m_GeomID = s_tri->m_GeomID;
                    m_TVec.back()->m_Density = s_tri->m_Density;
                }
            }
        }
        else
        {
            if ( !orig_tri->m_IgnoreTriFlag )
            {
                AddTri( orig_tri->m_N0, orig_tri->m_N1, orig_tri->m_N2, orig_tri->m_Norm, orig_tri->m_iQuad );
                m_TVec.back()->m_Tags = orig_tri->m_Tags;
                m_TVec.back()->m_jref = orig_tri->m_jref;
                m_TVec.back()->m_kref = orig_tri->m_kref;
                m_TVec.back()->m_FanID = orig_tri->m_FanID;
                m_TVec.back()->m_ID = orig_tri->m_ID;
                m_TVec.back()->m_GeomID = orig_tri->m_GeomID;
                m_TVec.back()->m_Density = orig_tri->m_Density;
            }
        }

        delete orig_tri;
    }

    for ( int i = 0 ; i < ( int )origNVec.size() ; i++ )
    {
        delete origNVec[i];
    }
}

void TMesh::CopyAttributes( TMesh* m )
{
    m_OriginGeomID     = m->m_OriginGeomID;
    m_SurfNum   = m->m_SurfNum;
    m_PlateNum = m->m_PlateNum;
    m_CopyIndex = m->m_CopyIndex;
    m_NameStr   = m->m_NameStr;
    m_MaterialID = m->m_MaterialID;
    m_SurfCfdType = m->m_SurfCfdType;
    m_ThickSurf = m->m_ThickSurf;
    m_FlatPatch = m->m_FlatPatch;
    m_InGroup = m->m_InGroup;

    m_TheoArea   = m->m_TheoArea;
    m_WetArea    = m->m_WetArea;
    m_CompAreaVec = m->m_CompAreaVec;
    m_TagTheoAreaVec = m->m_TagTheoAreaVec;
    m_TagWetAreaVec = m->m_TagWetAreaVec;
    m_TheoVol    = m->m_TheoVol;
    m_GuessVol   = m->m_GuessVol;
    m_WetVol     = m->m_WetVol;

    m_MassPrior = m->m_MassPrior;
    m_Density   = m->m_Density;
    m_ShellFlag = m->m_ShellFlag;
    m_ShellMassArea = m->m_ShellMassArea;

    m_SurfType = m->m_SurfType;
    m_Wmin = m->m_Wmin;
    m_Uscale = m->m_Uscale;
    m_Wscale = m->m_Wscale;

    m_UWPnts = m->m_UWPnts;
    m_XYZPnts = m->m_XYZPnts;

    m_ModelLen = m->m_ModelLen;

    m_AreaCenter = m->m_AreaCenter;
}

namespace
{

// A vertex as a TMesh saves it: its position, then its U and W on the surface it came from.
class TMeshVertex
{
public:
    double m_V[5];

    bool operator==( const TMeshVertex &o ) const
    {
        return memcmp( m_V, o.m_V, sizeof( m_V ) ) == 0;
    }
};

class TMeshVertexHash
{
public:
    size_t operator()( const TMeshVertex &v ) const
    {
        size_t h = 0;
        for ( int i = 0; i < 5; i++ )
        {
            uint64_t bits = 0;
            memcpy( &bits, &v.m_V[i], sizeof( bits ) );
            h ^= std::hash< uint64_t >()( bits ) + 0x9e3779b97f4a7c15ULL + ( h << 6 ) + ( h >> 2 );
        }
        return h;
    }
};

}

xmlNodePtr TMesh::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr tmesh_node = xmlNewChild( node, nullptr, BAD_CAST "TMesh", nullptr );
    EncodeVertices( tmesh_node );
    EncodeTagList( tmesh_node );
    EncodeQuads( tmesh_node );
    return tmesh_node;
}

// Each distinct vertex once, then three vertex numbers a triangle.  The normals are not
// saved; each is found from its triangle's corners when read.  The surface type and
// minimum W go with them, to find a wing's trailing edge from the vertices' W, and the
// largest U and W, which the vertices' U and W are written over.  The surface number,
// copy, plate and thickness name the part the mesh is tagged as, and the CFD surface type
// says how it is intersected again.
xmlNodePtr TMesh::EncodeVertices( xmlNodePtr & node )
{
    std::unordered_map< TMeshVertex, int, TMeshVertexHash > index;
    index.reserve( 3 * m_TVec.size() );
    vector < double > verts;
    vector < int > ids;
    ids.reserve( 3 * m_TVec.size() );

    for ( int i = 0 ; i < ( int ) m_TVec.size() ; i++ )
    {
        const TTri* t = m_TVec[i];
        const TNode* corners[] = { t->m_N0, t->m_N1, t->m_N2 };
        for ( int k = 0; k < 3; k++ )
        {
            const TNode* n = corners[k];
            TMeshVertex v = { { n->m_Pnt.x(), n->m_Pnt.y(), n->m_Pnt.z(), n->m_UWPnt.x(), n->m_UWPnt.y() } };

            int id = ( int )index.size();
            std::pair< std::unordered_map< TMeshVertex, int, TMeshVertexHash >::iterator, bool > found = index.emplace( v, id );
            if ( found.second )
            {
                verts.insert( verts.end(), v.m_V, v.m_V + 5 );
            }
            ids.push_back( found.first->second );
        }
    }

    XmlUtil::AddVectorDoubleNode( node, "Vertices", verts );
    XmlUtil::AddVectorIntNode( node, "Tri_Vertices", ids );
    XmlUtil::AddIntNode( node, "SurfType", m_SurfType );
    XmlUtil::AddDoubleNode( node, "Wmin", m_Wmin );
    XmlUtil::AddDoubleNode( node, "Uscale", m_Uscale );
    XmlUtil::AddDoubleNode( node, "Wscale", m_Wscale );
    XmlUtil::AddIntNode( node, "SurfNum", m_SurfNum );
    XmlUtil::AddIntNode( node, "CopyIndex", m_CopyIndex );
    XmlUtil::AddIntNode( node, "PlateNum", m_PlateNum );
    XmlUtil::AddIntNode( node, "ThickSurf", m_ThickSurf );
    XmlUtil::AddIntNode( node, "SurfCfdType", m_SurfCfdType );
    return node;
}

// The tags a triangle carries are what tells the parts of a mesh apart -- the component it
// came from, and any sub-surfaces it falls in -- so they are worth keeping alongside the
// triangles themselves.  A triangle may carry any number of them, so rather than a node per
// triangle they go down end to end, behind a count per triangle.
//
// The numbers only mean something next to the names the tag maps hold for them, which are
// written by whoever owns the mesh.  Nothing is written for a mesh whose triangles are
// untagged.
xmlNodePtr TMesh::EncodeTagList( xmlNodePtr & node )
{
    vector < int > ntagvec( m_TVec.size(), 0 );
    vector < int > tagvec;

    for ( int i = 0 ; i < ( int ) m_TVec.size() ; i++ )
    {
        ntagvec[i] = ( int )m_TVec[i]->m_Tags.size();
        tagvec.insert( tagvec.end(), m_TVec[i]->m_Tags.begin(), m_TVec[i]->m_Tags.end() );
    }

    if ( tagvec.empty() )
    {
        return nullptr;
    }

    xmlNodePtr tag_list_node = xmlNewChild( node, nullptr, BAD_CAST "Tag_List", nullptr );
    XmlUtil::AddVectorIntNode( tag_list_node, "Num_Tags", ntagvec );
    XmlUtil::AddVectorIntNode( tag_list_node, "Tags", tagvec );
    return tag_list_node;
}

// The quad each triangle was cut from, and where, so a polygon mesh can merge them again.
xmlNodePtr TMesh::EncodeQuads( xmlNodePtr & node )
{
    vector < int > quadvec;
    quadvec.reserve( 4 * m_TVec.size() );
    for ( int i = 0 ; i < ( int ) m_TVec.size() ; i++ )
    {
        const TTri* t = m_TVec[i];
        int quad[] = { t->m_iQuad, t->m_jref, t->m_kref, t->m_FanID };
        quadvec.insert( quadvec.end(), quad, quad + 4 );
    }
    return XmlUtil::AddVectorIntNode( node, "Tri_Quads", quadvec );
}

void TMesh::DecodeTagList( xmlNodePtr & node )
{
    xmlNodePtr tag_list_node = XmlUtil::GetNode( node, "Tag_List", 0 );
    if ( !tag_list_node )
    {
        return;
    }

    vector < int > ntagvec = XmlUtil::ExtractVectorIntNode( tag_list_node, "Num_Tags" );
    vector < int > tagvec = XmlUtil::ExtractVectorIntNode( tag_list_node, "Tags" );

    if ( ntagvec.size() != m_TVec.size() )
    {
        return;
    }

    int itag = 0;
    for ( int i = 0 ; i < ( int )m_TVec.size() ; i++ )
    {
        if ( itag + ntagvec[i] > ( int )tagvec.size() )
        {
            return;
        }

        m_TVec[i]->m_Tags.assign( tagvec.begin() + itag, tagvec.begin() + itag + ntagvec[i] );
        itag += ntagvec[i];
    }
}

void TMesh::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr tri_list_node = XmlUtil::GetNode( node, "Tri_List", 0 );
    if ( tri_list_node )
    {
        int num_tris = 0;
        xmlNodePtr num_tri_node = XmlUtil::GetNode( node, "Num_Tris", 0 );
        if ( num_tri_node )
        {
            num_tris = XmlUtil::ExtractInt( num_tri_node );
        }
        else
        {
            num_tris = XmlUtil::GetNumNames( tri_list_node, "Tri" );
        }

        DecodeTriList( tri_list_node, num_tris );
    }
    else
    {
        DecodeVertices( node );
    }

    DecodeTagList( node );
    DecodeQuads( node );
}

void TMesh::DecodeTriList( xmlNodePtr & node, int num_tris )
{
    m_TVec.resize( num_tris );
    vector<vec3d> tri;
    tri.resize( 4 );

    xmlNodePtr iter_node;

    iter_node = node->xmlChildrenNode;

    int i = 0;
    while( iter_node != nullptr )
    {
        if ( !xmlStrcmp( iter_node->name, ( const xmlChar * )"Tri" ) )
        {
            tri = XmlUtil::GetVectorVec3dNode( iter_node );
            m_TVec[i] = new TTri( this );
            // Create Nodes
            m_TVec[i]->m_N0 = new TNode();
            m_TVec[i]->m_N1 = new TNode();
            m_TVec[i]->m_N2 = new TNode();

            m_NVec.push_back( m_TVec[i]->m_N0 );
            m_NVec.push_back( m_TVec[i]->m_N1 );
            m_NVec.push_back( m_TVec[i]->m_N2 );


            // Insert Data
            m_TVec[i]->m_N0->m_Pnt = tri[0];
            m_TVec[i]->m_N1->m_Pnt = tri[1];
            m_TVec[i]->m_N2->m_Pnt = tri[2];
            m_TVec[i]->m_Norm = tri[3];
            tri.clear();

            i++;
        }
        iter_node = iter_node->next;
    }
}

// Each triangle gets three nodes of its own, as a triangle read any other way, and its normal
// from its corners.  Vertex numbers that do not fit the vertices read as an empty mesh.
void TMesh::DecodeVertices( xmlNodePtr & node )
{
    vector < double > verts = XmlUtil::ExtractVectorDoubleNode( node, "Vertices" );
    vector < int > ids = XmlUtil::ExtractVectorIntNode( node, "Tri_Vertices" );

    int nvert = ( int )verts.size() / 5;
    if ( ( int )verts.size() != 5 * nvert || ids.size() % 3 != 0 )
    {
        return;
    }
    for ( int i = 0; i < ( int )ids.size(); i++ )
    {
        if ( ids[i] < 0 || ids[i] >= nvert )
        {
            return;
        }
    }

    int ntri = ( int )ids.size() / 3;
    m_TVec.reserve( ntri );
    m_NVec.reserve( 3 * ntri );
    for ( int i = 0; i < ntri; i++ )
    {
        TTri* t = new TTri( this );
        TNode* corners[3];
        for ( int k = 0; k < 3; k++ )
        {
            const double* v = &verts[ 5 * ids[ 3 * i + k ] ];
            TNode* n = new TNode();
            n->m_Pnt = vec3d( v[0], v[1], v[2] );
            n->m_UWPnt = vec3d( v[3], v[4], 0.0 );
            m_NVec.push_back( n );
            corners[k] = n;
        }
        t->m_N0 = corners[0];
        t->m_N1 = corners[1];
        t->m_N2 = corners[2];
        t->CompNorm();
        m_TVec.push_back( t );
    }

    m_SurfType = XmlUtil::FindInt( node, "SurfType", m_SurfType );
    m_Wmin = XmlUtil::FindDouble( node, "Wmin", m_Wmin );
    m_Uscale = XmlUtil::FindDouble( node, "Uscale", m_Uscale );
    m_Wscale = XmlUtil::FindDouble( node, "Wscale", m_Wscale );
    m_SurfNum = XmlUtil::FindInt( node, "SurfNum", m_SurfNum );
    m_CopyIndex = XmlUtil::FindInt( node, "CopyIndex", m_CopyIndex );
    m_PlateNum = XmlUtil::FindInt( node, "PlateNum", m_PlateNum );
    m_ThickSurf = XmlUtil::FindInt( node, "ThickSurf", m_ThickSurf );
    m_SurfCfdType = XmlUtil::FindInt( node, "SurfCfdType", m_SurfCfdType );
}

void TMesh::DecodeQuads( xmlNodePtr & node )
{
    vector < int > quadvec = XmlUtil::ExtractVectorIntNode( node, "Tri_Quads" );
    if ( quadvec.size() != 4 * m_TVec.size() )
    {
        return;
    }

    for ( int i = 0 ; i < ( int )m_TVec.size() ; i++ )
    {
        TTri* t = m_TVec[i];
        t->m_iQuad = quadvec[ 4 * i ];
        t->m_jref = quadvec[ 4 * i + 1 ];
        t->m_kref = quadvec[ 4 * i + 2 ];
        t->m_FanID = quadvec[ 4 * i + 3 ];
    }
}

void TMesh::LoadGeomAttributes( const Geom* geomPtr )
{
    /*color       = geomPtr->getColor();
    materialID    = geomPtr->getMaterialID();*/
    m_OriginGeomID        = geomPtr->GetID();

    m_MassPrior     = geomPtr->m_MassPrior();
    m_Density       = geomPtr->m_Density();
    m_ShellMassArea = geomPtr->m_MassArea();
    m_ShellFlag     = geomPtr->m_ShellFlag();

    if ( geomPtr->m_NegativeVolumeFlag() )
    {
        m_SurfCfdType = vsp::CFD_NEGATIVE;
    }

    //==== Check for Alternate Output Name ====//
    m_NameStr   = geomPtr->GetName();
}

void TMesh::RemoveIsectEdges()
{
    for ( int j = 0 ; j < ( int )m_TVec.size() ; j++ )
    {
        TTri* tri = m_TVec[j];
        for ( int e = 0 ; e < ( int )tri->m_ISectEdgeVec.size() ; e++ )
        {
            delete tri->m_ISectEdgeVec[e]->m_N0;
            delete tri->m_ISectEdgeVec[e]->m_N1;
            delete tri->m_ISectEdgeVec[e];
        }
        tri->m_ISectEdgeVec.erase( tri->m_ISectEdgeVec.begin(), tri->m_ISectEdgeVec.end() );
    }
}

int TMesh::RemoveDegenerate()
{
    vector< TTri* > degTVec;

    double tol = 1.0e-9 * m_ModelLen;

    int num_deleted = 0;
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];
        int addTriFlag = 1;

        if ( dist( tri->m_N0->m_Pnt, tri->m_N1->m_Pnt ) < tol )
        {
            addTriFlag = 0;
        }
        else if ( dist( tri->m_N0->m_Pnt, tri->m_N2->m_Pnt ) < tol )
        {
            addTriFlag = 0;
        }
        else if ( dist( tri->m_N1->m_Pnt, tri->m_N2->m_Pnt ) < tol )
        {
            addTriFlag = 0;
        }

        if ( addTriFlag )
        {
            degTVec.push_back( tri );
        }
        else
        {
            num_deleted++;
            delete tri;
        }
    }

    m_TVec = degTVec;

    return num_deleted;

}

void TMesh::BuildEdges()
{
    int n, e, s, t;

    for ( e = 0; e < (int ) m_EVec.size(); e++ )
    {
        DestroyEdge( m_EVec[e] );
    }
    m_EVec.clear();

    MatchNodes();

    //==== Clear Refs to Tris ====//
    // Room for the six tris about an interior node, so most are not grown tri by tri.
    for ( n = 0 ; n < ( int )m_NVec.size() ; n++ )
    {
        m_NVec[n]->m_TriVec.clear();
        m_NVec[n]->m_TriVec.reserve( 6 );
    }

    //==== Check If All Tris Have 3 Edges ====//
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        m_TVec[t]->m_N0->m_TriVec.push_back( m_TVec[t] );
        m_TVec[t]->m_N1->m_TriVec.push_back( m_TVec[t] );
        m_TVec[t]->m_N2->m_TriVec.push_back( m_TVec[t] );
        m_TVec[t]->m_E0 = 0;
        m_TVec[t]->m_E1 = 0;
        m_TVec[t]->m_E2 = 0;
    }

    //==== Create Edges For Adjacent Tris ====//
    for ( n = 0 ; n < ( int )m_NVec.size() ; n++ )
    {
        TNode* n0 = m_NVec[n];
        for ( t = 0 ; t < ( int )n0->m_TriVec.size() - 1 ; t++ )
        {
            for ( s = t + 1 ; s < ( int )n0->m_TriVec.size() ; s++ )
            {
                FindEdge( n0, n0->m_TriVec[t], n0->m_TriVec[s] );
            }
        }
    }
}

// The three nodes of tri, added to box.
static void AddTriNodesToBox( const TTri* tri, BndBox &box )
{
    box.Update( tri->m_N0->m_Pnt );
    box.Update( tri->m_N1->m_Pnt );
    box.Update( tri->m_N2->m_Pnt );
}

// Whether a node of tri lies within twice MergeSharedEdges' match distance of box, for tri's mesh of
// model length len.  A node farther than that from every point of the box matches none of them.
static bool TriNodeNearBox( const TTri* tri, const BndBox &box, double len )
{
    // MergeSharedEdges matches nodes nearer than 1e-9 of the model length, by their squared distance.
    BndBox near = box;
    near.Expand( 2.0e-9 * len );
    return near.CheckPnt( tri->m_N0->m_Pnt ) || near.CheckPnt( tri->m_N1->m_Pnt ) || near.CheckPnt( tri->m_N2->m_Pnt );
}

void TMesh::CheckIfClosed()
{
    int t;

    BuildEdges();

    //==== Check If All Tris Have 3 Edges ====//
    m_NonClosedTriVec.clear();
    m_NonClosedBox.Reset();
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        if ( !m_TVec[t]->m_E0 || !m_TVec[t]->m_E1 || !m_TVec[t]->m_E2 )
        {
            m_TVec[t]->m_InvalidFlag = true;
            m_NonClosedTriVec.push_back( m_TVec[t] );
            AddTriNodesToBox( m_TVec[t], m_NonClosedBox );
        }
    }
}

void TMesh::MergeNonClosed( TMesh* tm )
{
    if ( m_DeleteMeFlag || tm->m_DeleteMeFlag )     // Already Deleted
    {
        return;
    }

    if ( m_NonClosedTriVec.size() == 0 )            // No Open Tris
    {
        return;
    }

    //if ( nonClosedTriVec.size() != tm->nonClosedTriVec.size() )   // Num of Open Tris does not match
    //  return;

    bool match_flag = false;
    for ( int i = 0 ; i < ( int )m_NonClosedTriVec.size() ; i++ )
    {
        TTri* t0 = m_NonClosedTriVec[i];
        match_flag = false;

        // No tri of tm can share an edge with t0 when no node of t0 is near tm's open tris.
        if ( !TriNodeNearBox( t0, tm->m_NonClosedBox, m_ModelLen ) )
        {
            break;
        }

        for ( int j = 0 ; j < ( int )tm->m_NonClosedTriVec.size() ; j++ )
        {
            TTri* t1 = tm->m_NonClosedTriVec[j];
            if ( t0->MergeSharedEdges( t1 ) )
            {
                AddTriNodesToBox( t0, m_NonClosedBox );
                AddTriNodesToBox( t1, tm->m_NonClosedBox );
                AddTriNodesToBox( t0, tm->m_NonClosedBox );
                AddTriNodesToBox( t1, m_NonClosedBox );
                match_flag = true;
                break;
            }
        }
        if ( ! match_flag )
        {
            break;
        }
    }

    if ( match_flag )
    {
        // The recheck merges the copies' coincident nodes, so tm's shared nodes are copied once.
        MergeTMeshes( tm, true );

        CheckIfClosed();                // Recheck For NonClosed Tris

        // Kept until MergeRemoveOpenMeshes deletes it: the flag, so it is passed over and deleted,
        // and the name, for the list of meshes merged.  Its tris are copied into this one.
        tm->m_DeleteMeFlag = true;
        tm->ClearData();
    }
}

void TMesh::AddTriCopies( const TMesh* tm )
{
    for ( int t = 0 ; t < ( int )tm->m_TVec.size() ; t++ )
    {
        TTri* tri = tm->m_TVec[t];
        AddTri( tri );
        m_TVec.back()->m_InvalidFlag = false;
    }
}

// The copy of nd in copies, made on first use and added to nvec, when nd is one of nodes;
// otherwise a copy of its own, as AddTriCopies makes.  nodes are numbered by place meanwhile and
// their own numbers held in saved_id.
static TNode* SharedNodeCopy( TNode* nd, const vector < TNode* > &nodes, const vector < int > &saved_id,
                              vector < TNode* > &copies, vector < TNode* > &nvec )
{
    int id = nd->m_ID;
    if ( id >= 0 && id < ( int )nodes.size() && nodes[ id ] == nd )
    {
        if ( !copies[ id ] )
        {
            copies[ id ] = new TNode();
            copies[ id ]->CopyFrom( nd );
            copies[ id ]->m_ID = saved_id[ id ];
            nvec.push_back( copies[ id ] );
        }
        return copies[ id ];
    }
    TNode* c = new TNode();
    c->CopyFrom( nd );
    nvec.push_back( c );
    return c;
}

void TMesh::AddTriCopiesSharingNodes( const TMesh* tm )
{
    int nnode = ( int )tm->m_NVec.size();
    vector < int > saved_id( nnode );
    for ( int n = 0 ; n < nnode ; n++ )
    {
        saved_id[n] = tm->m_NVec[n]->m_ID;
    }
    // Numbered after all are saved, so a node listed twice keeps its own number.
    for ( int n = 0 ; n < nnode ; n++ )
    {
        tm->m_NVec[n]->m_ID = n;
    }

    vector < TNode* > copies( nnode, nullptr );
    for ( int t = 0 ; t < ( int )tm->m_TVec.size() ; t++ )
    {
        TTri* tri = tm->m_TVec[t];
        TTri* new_tri = new TTri( this );
        new_tri->m_N0 = SharedNodeCopy( tri->m_N0, tm->m_NVec, saved_id, copies, m_NVec );
        new_tri->m_N1 = SharedNodeCopy( tri->m_N1, tm->m_NVec, saved_id, copies, m_NVec );
        new_tri->m_N2 = SharedNodeCopy( tri->m_N2, tm->m_NVec, saved_id, copies, m_NVec );
        new_tri->CopyDataFrom( tri );
        m_TVec.push_back( new_tri );
        m_TVec.back()->m_InvalidFlag = false;
    }

    for ( int n = 0 ; n < nnode ; n++ )
    {
        tm->m_NVec[n]->m_ID = saved_id[n];
    }
}

void TMesh::MergeTMeshes( const TMesh* tm, bool sharenodes )
{
    if ( sharenodes )
    {
        AddTriCopiesSharingNodes( tm );
    }
    else
    {
        AddTriCopies( tm );
    }

    for ( int i = 0 ; i < ( int )m_NonClosedTriVec.size() ; i++ )
    {
        m_NonClosedTriVec[i]->m_InvalidFlag = false;
    }
    m_NonClosedTriVec.clear();

    m_InGroup.insert( m_InGroup.end(), tm->m_InGroup.begin(), tm->m_InGroup.end() );
    std::sort( m_InGroup.begin(), m_InGroup.end() );
    m_InGroup.erase( std::unique( m_InGroup.begin(), m_InGroup.end() ), m_InGroup.end() );
}

// Moves the vertices of different meshes that lie within the wide snap tolerance of one another (2e-7
// of the model length) to one point, the first of them in lexicographic order, so the intersection sees
// them as one vertex.  Only lone vertices are welded: a group that holds two vertices
// of one mesh at different points would collapse that mesh's tris, and a group joined by a tri edge to
// another such group is part of an edge or face the meshes share within tolerance, which welding would
// make exactly coplanar.  A tri has at most one corner in a lone group; a group whose move would turn
// one of its tris over, or leave it no area, is left alone.  The meshes are the analysis's own; the
// moves are not undone.  Returns the number of groups welded.
int WeldMeshVertices( const vector< TMesh* > & tmv )
{
    // One mesh has no other to weld to.
    if ( tmv.size() < 2 )
    {
        return 0;
    }

    // Each mesh's vertices once, in the order its tris reach them.  corner[ 3 * t + k ] is the vertex at
    // corner k of tri t, the tris of all meshes in order.
    vector< vec3d > pnts;
    vector< TNode* > nodes;
    vector< int > owner;
    vector< int > corner;
    for ( int m = 0 ; m < ( int )tmv.size() ; m++ )
    {
        std::unordered_map< TNode*, int > index;
        index.reserve( tmv[m]->m_TVec.size() );
        for ( int t = 0 ; t < ( int )tmv[m]->m_TVec.size() ; t++ )
        {
            TTri* tri = tmv[m]->m_TVec[t];
            for ( int k = 0 ; k < 3 ; k++ )
            {
                TNode* n = tri->GetTriNode( k );
                std::pair< std::unordered_map< TNode*, int >::iterator, bool > ins = index.insert( std::make_pair( n, ( int )nodes.size() ) );
                if ( ins.second )
                {
                    nodes.push_back( n );
                    pnts.push_back( n->m_Pnt );
                    owner.push_back( m );
                }
                corner.push_back( ins.first->second );
            }
        }
    }

    // Cells sixteen tolerances wide: the vertices lie much farther apart, so few searches cross a wall.
    CoincidentPntGroups groups;
    double tol = 2.0e-7 * GetModelLen( tmv );
    GroupCoincidentPnts( pnts, tol, 16.0 * tol, groups );

    // The groups that hold vertices of more than one mesh, and their members.
    vector< int > firstOwner( groups.m_NumGroups, -1 );
    vector< bool > several( groups.m_NumGroups, false );
    for ( int i = 0 ; i < ( int )pnts.size() ; i++ )
    {
        int g = groups.m_Group[i];
        if ( firstOwner[g] < 0 )
        {
            firstOwner[g] = owner[i];
        }
        else if ( owner[i] != firstOwner[g] )
        {
            several[g] = true;
        }
    }
    vector< int > slot( groups.m_NumGroups, -1 );
    vector< vector< int > > members;
    for ( int i = 0 ; i < ( int )pnts.size() ; i++ )
    {
        int g = groups.m_Group[i];
        if ( several[g] )
        {
            if ( slot[g] < 0 )
            {
                slot[g] = ( int )members.size();
                members.push_back( vector< int >() );
            }
            members[ slot[g] ].push_back( i );
        }
    }

    // Of those, the groups with one point of each mesh.
    vector< bool > weld( groups.m_NumGroups, false );
    vector< vec3d > first( members.size() );
    for ( int m = 0 ; m < ( int )members.size() ; m++ )
    {
        const vector< int > & mem = members[m];
        bool collapse = false;
        first[m] = pnts[ mem[0] ];
        for ( int a = 1 ; a < ( int )mem.size() ; a++ )
        {
            if ( ISectPntLess( pnts[ mem[a] ], first[m] ) )
            {
                first[m] = pnts[ mem[a] ];
            }
            for ( int b = 0 ; b < a ; b++ )
            {
                const vec3d & pa = pnts[ mem[a] ];
                const vec3d & pb = pnts[ mem[b] ];
                if ( owner[ mem[a] ] == owner[ mem[b] ] && ( pa.x() != pb.x() || pa.y() != pb.y() || pa.z() != pb.z() ) )
                {
                    collapse = true;
                }
            }
        }
        weld[ groups.m_Group[ mem[0] ] ] = !collapse;
    }

    // Groups joined by a tri edge are not lone.
    vector< bool > joined( groups.m_NumGroups, false );
    for ( int i = 0 ; i < ( int )corner.size() ; i += 3 )
    {
        for ( int k = 0 ; k < 3 ; k++ )
        {
            int ga = groups.m_Group[ corner[ i + k ] ];
            int gb = groups.m_Group[ corner[ i + ( k + 1 ) % 3 ] ];
            if ( ga != gb && weld[ ga ] && weld[ gb ] )
            {
                joined[ ga ] = true;
                joined[ gb ] = true;
            }
        }
    }

    // Lone groups whose move would turn a tri over.
    vector< bool > turns( groups.m_NumGroups, false );
    for ( int i = 0 ; i < ( int )corner.size() ; i += 3 )
    {
        for ( int k = 0 ; k < 3 ; k++ )
        {
            int g = groups.m_Group[ corner[ i + k ] ];
            if ( weld[g] && !joined[g] )
            {
                vec3d p[3] = { pnts[ corner[i] ], pnts[ corner[ i + 1 ] ], pnts[ corner[ i + 2 ] ] };
                vec3d before = cross( p[1] - p[0], p[2] - p[0] );
                p[k] = first[ slot[g] ];
                vec3d after = cross( p[1] - p[0], p[2] - p[0] );
                if ( dot( before, after ) <= 0.0 )
                {
                    turns[g] = true;
                }
            }
        }
    }

    int nweld = 0;
    for ( int m = 0 ; m < ( int )members.size() ; m++ )
    {
        int g = groups.m_Group[ members[m][0] ];
        if ( !weld[g] || joined[g] || turns[g] )
        {
            continue;
        }
        for ( int a = 0 ; a < ( int )members[m].size() ; a++ )
        {
            nodes[ members[m][a] ]->m_Pnt = first[m];
        }
        nweld++;
    }
    return nweld;
}

// The index of point p in pnts, added with no mesh when new.
static int CornerIndex( const vec3d & p, std::map< vec3d, int, bool ( * )( const vec3d &, const vec3d & ) > & index, vector< vec3d > & pnts )
{
    std::pair< std::map< vec3d, int, bool ( * )( const vec3d &, const vec3d & ) >::iterator, bool > ins = index.insert( std::make_pair( p, ( int )pnts.size() ) );
    if ( ins.second )
    {
        pnts.push_back( p );
    }
    return ins.first->second;
}

// The root of a in the union of corners up.
static int CornerRoot( vector< int > & up, int a )
{
    while ( up[a] != a )
    {
        up[a] = up[ up[a] ];
        a = up[a];
    }
    return a;
}

// Moves corners of different meshes that an intersection named one vertex-vertex end, and that the weld
// left apart, to one point, so both meshes hold one point there: the corners an end joins, and those
// joined to them by other ends, move to the first of them in lexicographic order.  A group that holds two
// points of one mesh would collapse that mesh's tris, and is left alone, as is a group whose move would
// turn a tri over.  Every node at a moved corner's coordinates moves, the intersection edges' too.
// Returns the number of groups moved.
int ShareCornerPnts( const vector< TMesh* > & tmv )
{
    // The corners of different points that vertex-vertex ends join, and the meshes holding each.
    std::map< vec3d, int, bool ( * )( const vec3d &, const vec3d & ) > index( ISectPntLess );
    vector< vec3d > pnts;
    vector< std::pair< int, int > > joins;
    vector< std::pair< int, TMesh* > > held;
    for ( int m = 0 ; m < ( int )tmv.size() ; m++ )
    {
        for ( int t = 0 ; t < ( int )tmv[m]->m_TVec.size() ; t++ )
        {
            TTri* tri = tmv[m]->m_TVec[t];
            for ( int i = 0 ; i < ( int )tri->m_ISectEdgeVec.size() ; i++ )
            {
                TISectEdge* ie = tri->m_ISectEdgeVec[i];
                for ( int k = 0 ; k < 2 ; k++ )
                {
                    const TISectEnd & end = ie->m_End[k];
                    if ( !ie->m_OtherTri || end.m_OwnLoc != ISECT_VERTEX || end.m_OtherLoc != ISECT_VERTEX )
                    {
                        continue;
                    }
                    const vec3d & a = tri->GetTriNode( end.m_OwnIndex )->m_Pnt;
                    const vec3d & b = ie->m_OtherTri->GetTriNode( end.m_OtherIndex )->m_Pnt;
                    if ( a == b )
                    {
                        continue;
                    }
                    int ia = CornerIndex( a, index, pnts );
                    int ib = CornerIndex( b, index, pnts );
                    joins.push_back( std::make_pair( ia, ib ) );
                    held.push_back( std::make_pair( ia, tmv[m] ) );
                    held.push_back( std::make_pair( ib, ie->m_OtherTri->GetTMeshPtr() ) );
                }
            }
        }
    }
    if ( joins.empty() )
    {
        return 0;
    }

    vector< int > up( pnts.size() );
    for ( int i = 0 ; i < ( int )pnts.size() ; i++ )
    {
        up[i] = i;
    }
    for ( int j = 0 ; j < ( int )joins.size() ; j++ )
    {
        int ra = CornerRoot( up, joins[j].first );
        int rb = CornerRoot( up, joins[j].second );
        if ( ra != rb )
        {
            up[ std::max( ra, rb ) ] = std::min( ra, rb );
        }
    }

    // Each group's point, the first of its corners; whether it holds two points of one mesh.
    vector< int > first( pnts.size(), -1 );
    for ( int i = 0 ; i < ( int )pnts.size() ; i++ )
    {
        int r = CornerRoot( up, i );
        if ( first[r] < 0 || ISectPntLess( pnts[i], pnts[ first[r] ] ) )
        {
            first[r] = i;
        }
    }
    vector< bool > keep( pnts.size(), false );
    std::sort( held.begin(), held.end() );
    held.erase( std::unique( held.begin(), held.end() ), held.end() );
    std::map< std::pair< int, TMesh* >, int > count;
    for ( int h = 0 ; h < ( int )held.size() ; h++ )
    {
        int r = CornerRoot( up, held[h].first );
        if ( ++count[ std::make_pair( r, held[h].second ) ] > 1 )
        {
            keep[r] = true;
        }
    }

    // Groups whose move would turn a tri over.
    for ( int m = 0 ; m < ( int )tmv.size() ; m++ )
    {
        for ( int t = 0 ; t < ( int )tmv[m]->m_TVec.size() ; t++ )
        {
            TTri* tri = tmv[m]->m_TVec[t];
            vec3d p[3];
            int moved[3] = { -1, -1, -1 };
            bool any = false;
            for ( int k = 0 ; k < 3 ; k++ )
            {
                p[k] = tri->GetTriNode( k )->m_Pnt;
                std::map< vec3d, int, bool ( * )( const vec3d &, const vec3d & ) >::const_iterator it = index.find( p[k] );
                if ( it != index.end() )
                {
                    moved[k] = CornerRoot( up, it->second );
                    any = true;
                }
            }
            if ( !any )
            {
                continue;
            }
            vec3d before = cross( p[1] - p[0], p[2] - p[0] );
            for ( int k = 0 ; k < 3 ; k++ )
            {
                if ( moved[k] >= 0 )
                {
                    p[k] = pnts[ first[ moved[k] ] ];
                }
            }
            vec3d after = cross( p[1] - p[0], p[2] - p[0] );
            if ( dot( before, after ) <= 0.0 )
            {
                for ( int k = 0 ; k < 3 ; k++ )
                {
                    if ( moved[k] >= 0 )
                    {
                        keep[ moved[k] ] = true;
                    }
                }
            }
        }
    }

    int nmoved = 0;
    for ( int i = 0 ; i < ( int )pnts.size() ; i++ )
    {
        if ( first[i] >= 0 && !keep[i] )
        {
            nmoved++;
        }
    }

    for ( int m = 0 ; m < ( int )tmv.size() ; m++ )
    {
        for ( int t = 0 ; t < ( int )tmv[m]->m_TVec.size() ; t++ )
        {
            TTri* tri = tmv[m]->m_TVec[t];
            vector< TNode* > nodes;
            nodes.push_back( tri->m_N0 );
            nodes.push_back( tri->m_N1 );
            nodes.push_back( tri->m_N2 );
            for ( int i = 0 ; i < ( int )tri->m_ISectEdgeVec.size() ; i++ )
            {
                nodes.push_back( tri->m_ISectEdgeVec[i]->m_N0 );
                nodes.push_back( tri->m_ISectEdgeVec[i]->m_N1 );
            }
            for ( int n = 0 ; n < ( int )nodes.size() ; n++ )
            {
                std::map< vec3d, int, bool ( * )( const vec3d &, const vec3d & ) >::const_iterator it = index.find( nodes[n]->m_Pnt );
                if ( it == index.end() )
                {
                    continue;
                }
                int r = CornerRoot( up, it->second );
                if ( !keep[r] )
                {
                    nodes[n]->m_Pnt = pnts[ first[r] ];
                }
            }
        }
    }
    return nmoved;
}

void TMesh::Intersect( TMesh* tm, bool UWFlag, bool checkSharedEdges, bool wideSnap )
{
    // Absolute in UW space, relative to the model length in XYZ.
    double tol = 1.0e-6;
    if ( !UWFlag )
    {
        tol = 1.0e-9 * m_ModelLen;
    }
    // The ends are named by the features within SplitTri's on-edge tolerance of them, or within twenty:
    // features a few split tolerances apart -- a curve end beside a tri corner, another mesh's vertex
    // beside an edge -- would otherwise leave an edge that short, against which no triangulation of the
    // split tri has good angles.
    double snapTol = 1.0e-8 * m_ModelLen;
    if ( wideSnap )
    {
        snapTol = 2.0e-7 * m_ModelLen;
    }
    m_TBox.Intersect( &tm->m_TBox, tol, snapTol, UWFlag, checkSharedEdges );

    if ( !UWFlag && m_RecordTouches && tm->m_RecordTouches )
    {
        m_TouchKnown.insert( tm );
        tm->m_TouchKnown.insert( this );
    }
}

void TMesh::RecordTouches()
{
    ClearTouches();
    m_RecordTouches = true;
}

void TMesh::AddTouch( TTri* tri, TMesh* tm )
{
    vector < TMesh* > &touch = m_TouchMap[ tri ];
    if ( std::find( touch.begin(), touch.end(), tm ) == touch.end() )
    {
        touch.push_back( tm );
    }
}

void TMesh::ClearTouches()
{
    m_RecordTouches = false;
    m_TouchMap.clear();
    m_TouchKnown.clear();
}

// Two tris of different meshes that meet: each mesh touches the other's tri.
static void RecordTouch( TTri* t0, TTri* t1 )
{
    TMesh* m0 = t0->GetTMeshPtr();
    TMesh* m1 = t1->GetTMeshPtr();
    if ( m0 && m1 && m0 != m1 && m0->m_RecordTouches && m1->m_RecordTouches )
    {
        m0->AddTouch( t0, m1 );
        m1->AddTouch( t1, m0 );
    }
}

bool TMesh::CheckIntersect( TMesh* tm )
{
    return m_TBox.CheckIntersect( &tm->m_TBox );
}

double TMesh::MinDistance( TMesh* tm, double curr_min_dist, vec3d &p1, vec3d &p2  )
{
    return m_TBox.MinDistance( &tm->m_TBox, curr_min_dist, p1, p2  );
}

bool TMesh::CheckIntersect( const vec3d &org, const vec3d &norm )
{
    return m_TBox.CheckIntersect( org, norm );
}

double TMesh::MinDistance( const vec3d &org, const vec3d &norm, double curr_min_dist, vec3d &p1, vec3d &p2 )
{
    return m_TBox.MinDistance( org, norm, curr_min_dist, p1, p2 );
}

double TMesh::MaxDistance( const vec3d &org, const vec3d &norm, double curr_max_dist, vec3d &p1, vec3d &p2 )
{
    return m_TBox.MaxDistance( org, norm, curr_max_dist, p1, p2 );
}

double TMesh::MaxDistanceRay( const vec3d &org, const vec3d &norm, double curr_max_dist, vec3d &p1, vec3d &p2 )
{
    return m_TBox.MaxDistanceRay( org, norm, curr_max_dist, p1, p2 );
}

double TMesh::MinDistanceRay( const vec3d &org, const vec3d &norm, double curr_min_dist, vec3d &p1, vec3d &p2 )
{
    return m_TBox.MinDistanceRay( org, norm, curr_min_dist, p1, p2 );
}

double TMesh::MinDistancePt( const vec3d &org, double curr_min_dist, vec3d &p1, vec3d &p2 )
{
    return m_TBox.MinDistancePt( org, curr_min_dist, p1, p2 );
}

double TMesh::MaxMinDistancePt( TMesh* other, double curr_maximin, vec3d &p0, vec3d &p1 )
{
    return m_TBox.MaxMinDistancePt( &other->m_TBox, curr_maximin, p0, p1 );
}

double TMesh::MinAngle( const vec3d &org, const vec3d &norm, const vec3d& ptaxis, const vec3d& axis, double curr_min_angle, int ccw, vec3d &p1, vec3d &p2 )
{
    return m_TBox.MinAngle( org, norm, ptaxis, axis, curr_min_angle, ccw, p1, p2 );
}

double TMesh::MinAngleTri( const vec3d &norm, const vec3d &v0, const vec3d &v1, const vec3d &v2, const vec3d &ptaxis, const vec3d &axis, double curr_min_angle, int ccw, vec3d &p1, vec3d &p2 )
{
    return m_TBox.MinAngleTri( norm, v0, v1, v2, ptaxis, axis, curr_min_angle, ccw, p1, p2, m_ModelLen );
}

// An end renamed onto an edge of its tri: end m_K of intersection edge m_Edge of m_Tri.
struct TOntoEdgeEnd
{
    TTri* m_Tri;
    TISectEdge* m_Edge;
    int m_K;
};

// Whether the tri has an end of the given name on its edge e.
static bool HasEdgeEnd( TTri* tri, int e, const ISectName & name )
{
    for ( int i = 0 ; i < ( int )tri->m_ISectEdgeVec.size() ; i++ )
    {
        TISectEdge* ie = tri->m_ISectEdgeVec[i];
        for ( int k = 0 ; k < 2 ; k++ )
        {
            ISectName n;
            if ( ie->m_End[k].m_OwnLoc == ISECT_EDGE && ie->m_End[k].m_OwnIndex == e &&
                 ISectEndName( tri, ie, k, n ) && ISectNameEqual( n, name ) )
            {
                return true;
            }
        }
    }
    return false;
}

void TMesh::ShareOntoEdgeEnds()
{
    // The renamed ends by the edge they were renamed onto, as its sorted points.
    std::map< ISectSimplex, vector< TOntoEdgeEnd >, bool ( * )( const ISectSimplex &, const ISectSimplex & ) > onto( ISectSimplexLess );
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];
        vec3d c[3] = { tri->m_N0->m_Pnt, tri->m_N1->m_Pnt, tri->m_N2->m_Pnt };
        for ( int i = 0 ; i < ( int )tri->m_ISectEdgeVec.size() ; i++ )
        {
            TISectEdge* ie = tri->m_ISectEdgeVec[i];
            for ( int k = 0 ; k < 2 ; k++ )
            {
                ISectSimplex s;
                if ( ie->m_End[k].m_OntoEdge && ie->m_OtherTri && ISectSimplexOf( c, ISECT_EDGE, ie->m_End[k].m_OwnIndex, s ) )
                {
                    TOntoEdgeEnd oe;
                    oe.m_Tri = tri;
                    oe.m_Edge = ie;
                    oe.m_K = k;
                    onto[s].push_back( oe );
                }
            }
        }
    }
    if ( onto.empty() )
    {
        return;
    }

    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];
        vec3d c[3] = { tri->m_N0->m_Pnt, tri->m_N1->m_Pnt, tri->m_N2->m_Pnt };
        for ( int e = 0 ; e < 3 ; e++ )
        {
            ISectSimplex s;
            ISectSimplexOf( c, ISECT_EDGE, e, s );
            std::map< ISectSimplex, vector< TOntoEdgeEnd >, bool ( * )( const ISectSimplex &, const ISectSimplex & ) >::const_iterator it = onto.find( s );
            if ( it == onto.end() )
            {
                continue;
            }
            for ( int j = 0 ; j < ( int )it->second.size() ; j++ )
            {
                const TOntoEdgeEnd & oe = it->second[j];
                ISectName name;
                if ( oe.m_Tri == tri || !ISectEndName( oe.m_Tri, oe.m_Edge, oe.m_K, name ) || HasEdgeEnd( tri, e, name ) )
                {
                    continue;
                }

                TNode* src = oe.m_Edge->m_N0;
                if ( oe.m_K == 1 )
                {
                    src = oe.m_Edge->m_N1;
                }
                const TISectEnd & send = oe.m_Edge->m_End[ oe.m_K ];
                TISectEdge* ie = new TISectEdge();
                ie->m_N0 = new TNode();
                ie->m_N1 = new TNode();
                TNode* n[2] = { ie->m_N0, ie->m_N1 };
                for ( int k = 0 ; k < 2 ; k++ )
                {
                    n[k]->m_Pnt = src->m_Pnt;
                    n[k]->m_UWPnt = tri->CompUW( src->m_Pnt );
                    n[k]->SetCoordInfo( TNode::HAS_UW | TNode::HAS_XYZ );
                    ie->m_End[k].m_OwnLoc = ISECT_EDGE;
                    ie->m_End[k].m_OwnIndex = e;
                    ie->m_End[k].m_OtherLoc = send.m_OtherLoc;
                    ie->m_End[k].m_OtherIndex = send.m_OtherIndex;
                }
                ie->m_OtherTri = oe.m_Edge->m_OtherTri;
                tri->m_ISectEdgeVec.push_back( ie );
            }
        }
    }
}

void TMesh::Split()
{
    ShareOntoEdgeEnds();

    int t;
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        //printf( "Splitting tri %d\n", t );
        bool dumpCase = false;
        if ( false && t == 198 )
        {
            dumpCase = true;
        }
        bool erf = m_TVec[ t ]->SplitTri( dumpCase );
        if ( !erf )
        {
//            printf( "Fail in triangle %d\n", t );
        }
    }
}

void TMesh::MakeFromPGMesh( PGMesh *m )
{
    PGFaceList::iterator f;
    for ( f = m->m_FaceList.begin() ; f != m->m_FaceList.end(); ++f )
    {
        vector < PGNode* > nodVec;
        ( *f )->GetNodesAsTris( nodVec );

        int tag = ( *f )->m_Tag;
        vec3d norm = ( *f )->m_Nvec;
        vector < int > tags = m->m_PGMulti->GetTagVec( tag );
        int iQuad = ( *f )->m_iQuad;
        int jref = ( *f )->m_jref;
        int kref = ( *f )->m_kref;

        int npt = nodVec.size();
        int ntri = npt/3;

        int inod = 0;
        for ( int i = 0; i < ntri; i++ )
        {
            vec2d uw;

            vec3d v0 =  nodVec[ inod ]->m_Pt->m_Pnt;
            nodVec[ inod ]->GetUW( tag, uw );
            vec3d uw0( uw.x(), uw.y(), 0.0 );
            inod++;

            vec3d v1 =  nodVec[ inod ]->m_Pt->m_Pnt;
            nodVec[ inod ]->GetUW( tag, uw );
            vec3d uw1( uw.x(), uw.y(), 0.0 );
            inod++;

            vec3d v2 =  nodVec[ inod ]->m_Pt->m_Pnt;
            nodVec[ inod ]->GetUW( tag, uw );
            vec3d uw2( uw.x(), uw.y(), 0.0 );
            inod++;

            if ( !AddTri( v0, v1, v2, norm, uw0, uw1, uw2, iQuad, jref, kref ) )
            {
                continue;
            }
            TTri* tri = m_TVec.back();

            tri->m_Tags = tags;
            tri->m_FanID = ( *f )->m_FanID;
        }
    }
}

void TMesh::SubMesh( int imesh, TMesh *tm )
{
    int nvert = tm->m_NVec.size();

    vector < bool > copyvert( nvert, false );
    int ntri_inmesh = 0;
    int nvert_inmesh = 0;

    for ( int ivert = 0; ivert < nvert; ivert++ )
    {
        tm->m_NVec[ivert]->m_ID = ivert;
    }

    for ( int itri = 0; itri < tm->m_TVec.size(); itri++ )
    {
        TTri *torig = tm->m_TVec[ itri ];

        if ( torig->m_ID == imesh && torig->m_iQuad >= 0 )
        {
            copyvert[ torig->m_N0->m_ID ] = true;
            copyvert[ torig->m_N1->m_ID ] = true;
            copyvert[ torig->m_N2->m_ID ] = true;
            ntri_inmesh++;
        }
    }

    for ( int ivert = 0; ivert < nvert; ivert++ )
    {
        if ( copyvert[ ivert ] )
        {
            nvert_inmesh++;
        }
    }

    vector < int > vertxref( nvert, -1 );

    m_NVec.resize( nvert_inmesh );

    // Copy needed verts.
    int ivert = 0;
    for ( int i = 0; i < nvert; i++ )
    {
        if ( copyvert[i] )
        {
            m_NVec[ ivert ] = new TNode();
            m_NVec[ ivert ]->CopyFrom( tm->m_NVec[i] );
            vertxref[i] = ivert;
            ivert++;
        }
    }

    // Copy desired tris.
    m_TVec.reserve( ntri_inmesh );

    for ( int itri = 0; itri < tm->m_TVec.size(); itri++ )
    {
        TTri *torig = tm->m_TVec[ itri ];

        if ( torig->m_ID == imesh && torig->m_iQuad >= 0 )
        {
            TTri *t = new TTri( this );

            t->m_N0 = m_NVec[ vertxref[ torig->m_N0->m_ID ] ];
            t->m_N1 = m_NVec[ vertxref[ torig->m_N1->m_ID ] ];
            t->m_N2 = m_NVec[ vertxref[ torig->m_N2->m_ID ] ];

            t->m_Norm = torig->m_Norm;
            t->m_Density = torig->m_Density;
            t->m_Tags = torig->m_Tags;
            t->m_GeomID = torig->m_GeomID;
            t->m_InvalidFlag = torig->m_InvalidFlag;
            t->m_IgnoreTriFlag = torig->m_IgnoreTriFlag;
            t->m_iQuad = torig->m_iQuad;
            t->m_jref = torig->m_jref;
            t->m_kref = torig->m_kref;
            t->m_FanID = torig->m_FanID;
            t->m_ID = torig->m_ID;

            m_TVec.push_back( t );
        }
    }
}

void TMesh::MakeUWTMesh( TMesh & tm )
{
    tm.CopyAttributes( this );

    int nnod = m_NVec.size();
    tm.m_NVec.reserve( nnod );

    for ( int i = 0; i < nnod; i++ )
    {
        TNode *n = new TNode();

        m_NVec[i]->m_ID = i;
        n->m_ID = i;

        // Note swap of Pnt and UWPnt.
        n->m_Pnt = m_NVec[i]->m_UWPnt;
        n->m_UWPnt = m_NVec[i]->m_Pnt;

        tm.m_NVec.push_back( n );
    }

    int ntri = m_TVec.size();
    tm.m_TVec.reserve( ntri );

    for ( int i = 0; i < ntri; i++ )
    {
        TTri *t = new TTri( &tm );
        TTri *ti = m_TVec[ i ];

        t->m_N0 = tm.m_NVec[ ti->m_N0->m_ID ];
        t->m_N1 = tm.m_NVec[ ti->m_N1->m_ID ];
        t->m_N2 = tm.m_NVec[ ti->m_N2->m_ID ];

        // t->m_Norm = ti->m_Norm;
        // t->CompNorm();
        t->m_Norm = vec3d( 0, 0, 1.0 );
        t->m_Density = ti->m_Density;
        t->m_Tags = ti->m_Tags;
        t->m_ID = ti->m_ID;
        t->m_InvalidFlag = ti->m_InvalidFlag;
        t->m_IgnoreTriFlag = ti->m_IgnoreTriFlag;
        t->m_iQuad = ti->m_iQuad;
        t->m_jref = ti->m_jref;
        t->m_kref = ti->m_kref;
        t->m_FanID = ti->m_FanID;

        tm.m_TVec.push_back( t );
    }
}

void TMesh::SetIgnoreTriFlag( const vector < int > & bTypes, const vector < bool > & thicksurf )
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            tri->m_IgnoreTriFlag = true;
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                tri->m_SplitVec[s]->m_IgnoreTriFlag = DecideIgnoreTri( m_SurfCfdType, bTypes, thicksurf, tri->m_SplitVec[s]->m_insideSurf );
            }
        }
        else
        {
            tri->m_IgnoreTriFlag = DecideIgnoreTri( m_SurfCfdType, bTypes, thicksurf, tri->m_insideSurf );
        }
    }
}

void TMesh::SetIgnoreSubSurface()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            tri->m_IgnoreTriFlag = true;
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( tri->m_SplitVec[s]->m_Tags.size() > 1 )
                {
                    tri->m_SplitVec[s]->m_IgnoreTriFlag = true;
                }
            }
        }
        else
        {
            if ( tri->m_Tags.size() > 1 )
            {
                tri->m_IgnoreTriFlag = true;
            }
        }
    }
}

void TMesh::SetIgnoreInsideAny()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            tri->m_IgnoreTriFlag = true;
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                vector < bool > vec = tri->m_SplitVec[s]->m_insideSurf;
                tri->m_SplitVec[s]->m_IgnoreTriFlag = std::any_of(vec.begin(), vec.end(), [](bool v) { return v; });
            }
        }
        else
        {
            vector < bool > vec = tri->m_insideSurf;
            tri->m_IgnoreTriFlag = std::any_of(vec.begin(), vec.end(), [](bool v) { return v; });
        }
    }
}

void TMesh::SetIgnoreInsideAll()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            tri->m_IgnoreTriFlag = true;
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                vector < bool > vec = tri->m_SplitVec[s]->m_insideSurf;
                tri->m_SplitVec[s]->m_IgnoreTriFlag = std::all_of(vec.begin(), vec.end(), [](bool v) { return v; });
            }
        }
        else
        {
            vector < bool > vec = tri->m_insideSurf;
            tri->m_IgnoreTriFlag = std::all_of(vec.begin(), vec.end(), [](bool v) { return v; });
        }
    }
}

void TMesh::SetIgnoreInsideNotOne()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            tri->m_IgnoreTriFlag = true;
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                vector < bool > vec = tri->m_SplitVec[s]->m_insideSurf;
                int c = std::count( vec.begin(), vec.end(), true );
                tri->m_SplitVec[s]->m_IgnoreTriFlag = ( c != 1 );
            }
        }
        else
        {
            vector < bool > vec = tri->m_insideSurf;
            int c = std::count( vec.begin(), vec.end(), true );
            tri->m_IgnoreTriFlag = ( c != 1 );
        }
    }
}

void TMesh::SetIgnoreOutsideAll()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            tri->m_IgnoreTriFlag = true;
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                vector < bool > vec = tri->m_SplitVec[s]->m_insideSurf;
                tri->m_SplitVec[s]->m_IgnoreTriFlag = std::none_of(vec.begin(), vec.end(), [](bool v) { return v; });
            }
        }
        else
        {
            vector < bool > vec = tri->m_insideSurf;
            tri->m_IgnoreTriFlag = std::none_of(vec.begin(), vec.end(), [](bool v) { return v; });
        }
    }
}

void TMesh::SetIgnoreMatchMask( const vector < bool > & mask )
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            tri->m_IgnoreTriFlag = true;
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                tri->m_SplitVec[s]->m_IgnoreTriFlag = ( mask == tri->m_SplitVec[s]->m_insideSurf );
            }
        }
        else
        {
            tri->m_IgnoreTriFlag = ( mask == tri->m_insideSurf );
        }
    }
}

void TMesh::SetKeepMatchMask( const vector < bool > & mask )
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            tri->m_IgnoreTriFlag = true;
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                tri->m_SplitVec[s]->m_IgnoreTriFlag = ( mask != tri->m_SplitVec[s]->m_insideSurf );
            }
        }
        else
        {
            tri->m_IgnoreTriFlag = ( mask != tri->m_insideSurf );
        }
    }
}

void TMesh::SetIgnoreShadow( const vec3d & v, double tol )
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( dot( tri->m_SplitVec[s]->m_Norm, v ) >= -tol )
                {
                    tri->m_SplitVec[s]->m_IgnoreTriFlag = true;
                }
            }
        }
        else
        {
            if ( dot( tri->m_Norm, v ) >= -tol )
            {
                tri->m_IgnoreTriFlag = true;
            }
        }
    }
}

void TMesh::IgnoreYLessThan( const double & ytol )
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                vec3d cen = tri->m_SplitVec[s]->ComputeCenter();
                if ( cen.y() < ytol )
                {
                    tri->m_SplitVec[s]->m_IgnoreTriFlag = true;
                }
            }
        }
        else
        {
            vec3d cen = tri->ComputeCenter();
            if ( cen.y() < ytol )
            {
                tri->m_IgnoreTriFlag = true;
            }
        }
    }
}

void TMesh::IgnoreULessThan( const double & u )
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                vec3d cen = tri->m_SplitVec[s]->ComputeCenterUW();

                if ( cen.x() < u )
                {
                    tri->m_SplitVec[s]->m_IgnoreTriFlag = true;
                }
            }
        }
        else
        {
            vec3d cen = tri->ComputeCenterUW();

            if ( cen.x() < u )
            {
                tri->m_IgnoreTriFlag = true;
            }
        }
    }
}

void TMesh::IgnoreUGreaterThan( const double & u )
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                vec3d cen = tri->m_SplitVec[s]->ComputeCenterUW();

                if ( cen.x() > u )
                {
                    tri->m_SplitVec[s]->m_IgnoreTriFlag = true;
                }
            }
        }
        else
        {
            vec3d cen = tri->ComputeCenterUW();

            if ( cen.x() > u )
            {
                tri->m_IgnoreTriFlag = true;
            }
        }
    }
}

void TMesh::SetIgnoreAbovePlane( const vector <vec3d> & threepts )
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                vec3d cen = tri->m_SplitVec[s]->ComputeCenter();

                if ( orient3d( (double*) threepts[0].v, (double*) threepts[1].v, (double*) threepts[2].v, (double*) cen.v ) < 0 )
                {
                    tri->m_SplitVec[s]->m_IgnoreTriFlag = true;
                }
            }
        }
        else
        {
            vec3d cen = tri->ComputeCenter();
            if ( orient3d( (double*) threepts[0].v, (double*) threepts[1].v, (double*) threepts[2].v, (double*) cen.v ) < 0 )
            {
                tri->m_IgnoreTriFlag = true;
            }
        }
    }
}

void TMesh::IgnoreAll()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                tri->m_SplitVec[s]->m_IgnoreTriFlag = true;
            }
        }
        else
        {
            tri->m_IgnoreTriFlag = true;
        }
    }
}

void TMesh::IgnoreNone()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        tri->m_IgnoreTriFlag = false;
        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                tri->m_SplitVec[s]->m_IgnoreTriFlag = false;
            }
        }
    }
}

// Which meshes a piece of the tri m_TVec[ parent ] is inside.  The first piece decided casts rays at
// every candidate; the others take its answer for each mesh known not to touch the tri, and cast rays
// only at the rest.  Every piece of a tri with a piece on another mesh's face casts at every candidate,
// as that mesh need not touch the tri.  A piece given here is on no other mesh's face.
void TMesh::DeterIntExtPiece( TTri* piece, int parent, const vector< TMesh* >& meshVec, const vec3d &dir, int own,
                              const vector< TMeshFaceZone > & zones, const vector < int > & cand,
                              const vector < bool > & known, const vector < bool > & coinc_parent,
                              vector < TTri* > & decided )
{
    if ( coinc_parent[ parent ] )
    {
        DeterIntExtTri( piece, meshVec, dir, own, zones, cand, true );
        return;
    }

    TTri* ref = decided[ parent ];
    if ( !ref )
    {
        DeterIntExtTri( piece, meshVec, dir, own, zones, cand, true );
        decided[ parent ] = piece;
        return;
    }

    const vector < TMesh* > *touch = nullptr;
    std::unordered_map < TTri*, vector < TMesh* > >::const_iterator it = m_TouchMap.find( m_TVec[ parent ] );
    if ( it != m_TouchMap.end() )
    {
        touch = &it->second;
    }

    vector < int > cast;
    for ( int c = 0 ; c < ( int )cand.size() ; c++ )
    {
        TMesh* tm = meshVec[ cand[c] ];
        if ( !known[c] || ( touch && std::find( touch->begin(), touch->end(), tm ) != touch->end() ) )
        {
            cast.push_back( cand[c] );
        }
    }

    DeterIntExtTri( piece, meshVec, dir, own, zones, cast, true );

    // The rest as the first piece has them, then the mesh the piece takes its mass properties from.
    int prior = -1;
    for ( int m = 0 ; m < ( int )meshVec.size() ; m++ )
    {
        if ( !piece->m_insideSurf[m] && ref->m_insideSurf[m] &&
             std::find( cast.begin(), cast.end(), m ) == cast.end() )
        {
            piece->m_insideSurf[m] = true;
        }
        if ( piece->m_insideSurf[m] && meshVec[m]->m_MassPrior > prior )
        {
            piece->m_GeomID = meshVec[m]->m_OriginGeomID;
            piece->m_Density = meshVec[m]->m_Density;
            prior = meshVec[m]->m_MassPrior;
        }
    }
}

void TMesh::DeterIntExt( const vector< TMesh* >& meshVec, const vec3d &dir )
{
    vector< TMeshFaceZone > zones;
    BuildFaceZones( meshVec, zones );

    int own = -1;
    for ( int m = 0 ; m < ( int )meshVec.size() ; m++ )
    {
        if ( meshVec[m] == this )
        {
            own = m;
        }
    }

    // Only a mesh whose zone meets this mesh's box can hold one of its tris.
    BndBox box;
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];
        box.Update( tri->m_N0->m_Pnt );
        box.Update( tri->m_N1->m_Pnt );
        box.Update( tri->m_N2->m_Pnt );
    }

    vector < int > cand;
    for ( int m = 0 ; m < ( int )meshVec.size() ; m++ )
    {
        if ( meshVec[m] != this && meshVec[m]->m_ThickSurf &&
             zones[m].m_Lo.x() <= box.GetMax().x() && zones[m].m_Hi.x() >= box.GetMin().x() &&
             zones[m].m_Lo.y() <= box.GetMax().y() && zones[m].m_Hi.y() >= box.GetMin().y() &&
             zones[m].m_Lo.z() <= box.GetMax().z() && zones[m].m_Hi.z() >= box.GetMin().z() )
        {
            cand.push_back( m );
        }
    }

    // Tris of one region are inside the same meshes, as no intersection crosses it.  Rays from tris
    // spread over a region decide it; when they disagree, a curve the regions could not see crosses
    // it, and every tri of it is decided by its own rays.
    vector < TTri* > leaves;
    vector < int > leaf_parent;
    vector < vector < int > > regions;
    BuildRegions( leaves, leaf_parent, regions );

    // A piece of a split tri differs from another piece of it only in the meshes that touch the tri, so
    // once one piece is decided, the rest cast rays only at those.
    vector < bool > known( cand.size(), false );
    for ( int c = 0 ; c < ( int )cand.size() ; c++ )
    {
        known[c] = m_TouchKnown.count( meshVec[ cand[c] ] ) > 0;
    }
    vector < TTri* > decided( m_TVec.size(), nullptr );

    // A tri on another mesh's face is decided by the faces, which can differ from its neighbors'
    // answer with no intersection between them, so it is decided alone.
    vector < bool > coinc( leaves.size(), false );
    vector < bool > coinc_parent( m_TVec.size(), false );
    for ( int i = 0 ; i < ( int )leaves.size() ; i++ )
    {
        if ( OnCoincidentFace( leaves[i], meshVec, own, zones, cand ) )
        {
            coinc[i] = true;
            coinc_parent[ leaf_parent[i] ] = true;
        }
    }

    for ( int r = 0 ; r < ( int )regions.size() ; r++ )
    {
        vector < int > reg;
        reg.reserve( regions[r].size() );
        for ( int i = 0 ; i < ( int )regions[r].size() ; i++ )
        {
            int leaf = regions[r][i];
            if ( coinc[leaf] )
            {
                DeterIntExtTri( leaves[leaf], meshVec, dir, own, zones, cand );
            }
            else
            {
                reg.push_back( leaf );
            }
        }
        int n = ( int )reg.size();
        if ( n == 0 )
        {
            continue;
        }

        int k = std::max( 3, ( int )std::ceil( std::sqrt( ( double )n ) ) );
        if ( k >= n )
        {
            for ( int i = 0 ; i < n ; i++ )
            {
                DeterIntExtPiece( leaves[ reg[i] ], leaf_parent[ reg[i] ], meshVec, dir, own, zones, cand, known, coinc_parent, decided );
            }
            continue;
        }

        vector < bool > is_sample( n, false );
        TTri* first = nullptr;
        bool agree = true;
        for ( int j = 0 ; j < k ; j++ )
        {
            int i = ( int )( ( ( long long )j * n ) / k );
            is_sample[i] = true;
            TTri* tri = leaves[ reg[i] ];
            DeterIntExtTri( tri, meshVec, dir, own, zones, cand, true );
            if ( !first )
            {
                first = tri;
            }
            else if ( tri->m_insideSurf != first->m_insideSurf )
            {
                agree = false;
            }
        }

        bool any_inside = false;
        for ( int m = 0 ; m < ( int )first->m_insideSurf.size() ; m++ )
        {
            if ( first->m_insideSurf[m] )
            {
                any_inside = true;
            }
        }

        for ( int i = 0 ; i < n ; i++ )
        {
            if ( is_sample[i] )
            {
                continue;
            }

            TTri* tri = leaves[ reg[i] ];
            if ( !agree )
            {
                DeterIntExtPiece( tri, leaf_parent[ reg[i] ], meshVec, dir, own, zones, cand, known, coinc_parent, decided );
                continue;
            }

            tri->m_IgnoreTriFlag = false;
            tri->m_insideSurf = first->m_insideSurf;
            if ( any_inside )
            {
                tri->m_GeomID = first->m_GeomID;
                tri->m_Density = first->m_Density;
            }
        }
    }

    ClearTouches();

    // Nothing reads the other meshes' tris after this.
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        for ( int i = 0 ; i < ( int )m_TVec[t]->m_ISectEdgeVec.size() ; i++ )
        {
            m_TVec[t]->m_ISectEdgeVec[i]->m_OtherTri = nullptr;
        }
    }
}

// An edge of a split tri, by its nodes in address order.
struct TSubEdge
{
    TNode* m_A;
    TNode* m_B;
    int m_Leaf;
    bool m_AlongISect;
};

static bool SubEdgeLess( const TSubEdge &x, const TSubEdge &y )
{
    if ( x.m_A != y.m_A )
    {
        return std::less < TNode* >()( x.m_A, y.m_A );
    }
    return std::less < TNode* >()( x.m_B, y.m_B );
}

// A piece of a tri's edge, as a parameter range along the original tri's edge (corners in address
// order) it lies on.
struct TPerimSeg
{
    TNode* m_C0;
    TNode* m_C1;
    int m_Leaf;
    int m_Parent;
    double m_T0;
    double m_T1;
};

static bool PerimSegLess( const TPerimSeg &x, const TPerimSeg &y )
{
    if ( x.m_C0 != y.m_C0 )
    {
        return std::less < TNode* >()( x.m_C0, y.m_C0 );
    }
    return std::less < TNode* >()( x.m_C1, y.m_C1 );
}

static int RegionRoot( vector < int > & up, int i )
{
    while ( up[i] != i )
    {
        up[i] = up[ up[i] ];
        i = up[i];
    }
    return i;
}

static void RegionJoin( vector < int > & up, int a, int b )
{
    a = RegionRoot( up, a );
    b = RegionRoot( up, b );
    if ( a < b )
    {
        up[b] = a;
    }
    else if ( b < a )
    {
        up[a] = b;
    }
}

// End k of intersection edge ie.
static vec3d ISectEndPnt( TISectEdge* ie, int k )
{
    if ( k == 1 )
    {
        return ie->m_N1->GetXYZPnt();
    }
    return ie->m_N0->GetXYZPnt();
}

// Whether end i of the tri's intersection edges, end i % 2 of edge i / 2, is within tol of the tri's
// perimeter, by its corners c, or of an end of another of its intersection edges.
static bool ISectEndMet( TTri* tri, int i, const vec3d c[3], double tol2 )
{
    int n = ( int )tri->m_ISectEdgeVec.size();
    vec3d p = ISectEndPnt( tri->m_ISectEdgeVec[ i / 2 ], i % 2 );

    bool met = false;
    for ( int e = 0 ; e < 3 && !met ; e++ )
    {
        double t;
        vec3d pon;
        if ( pointSegDistSquared( p, c[e], c[ ( e + 1 ) % 3 ], t, pon ) <= tol2 )
        {
            met = true;
        }
    }
    for ( int j = 0 ; j < n && !met ; j++ )
    {
        if ( j != i / 2 &&
             ( dist_squared( p, tri->m_ISectEdgeVec[j]->m_N0->GetXYZPnt() ) <= tol2 ||
               dist_squared( p, tri->m_ISectEdgeVec[j]->m_N1->GetXYZPnt() ) <= tol2 ) )
        {
            met = true;
        }
    }
    return met;
}

// Whether every intersection edge of the tri ends on its perimeter or at another intersection edge, so
// the curves through it are unbroken.  An end anywhere else is a curve the intersection lost.  An end
// whose name puts it at a corner or on an edge is on the perimeter; one whose name puts it inside meets
// the ends of the same name.  An end with no name, or inside with no other end of its name, is measured
// against all.
static bool ISectEdgesClosed( TTri* tri, double tol )
{
    double tol2 = tol * tol;
    vec3d c[3] = { tri->m_N0->GetXYZPnt(), tri->m_N1->GetXYZPnt(), tri->m_N2->GetXYZPnt() };
    int n = ( int )tri->m_ISectEdgeVec.size();

    // The named ends; those inside, in order of name, when two or more could share one.
    vector < bool > named( 2 * n, false );
    int ninside = 0;
    for ( int i = 0 ; i < 2 * n ; i++ )
    {
        named[i] = ISectEndNamed( tri->m_ISectEdgeVec[ i / 2 ], i % 2 );
        if ( named[i] && tri->m_ISectEdgeVec[ i / 2 ]->m_End[ i % 2 ].m_OwnLoc == ISECT_INTERIOR )
        {
            ninside++;
        }
    }
    vector < TEdgeEnd > inside;
    for ( int i = 0 ; i < 2 * n && ninside > 1 ; i++ )
    {
        if ( named[i] && tri->m_ISectEdgeVec[ i / 2 ]->m_End[ i % 2 ].m_OwnLoc == ISECT_INTERIOR )
        {
            TEdgeEnd ee;
            ISectEndName( tri, tri->m_ISectEdgeVec[ i / 2 ], i % 2, ee.m_Name );
            ee.m_T = 0.0;
            ee.m_I = i;
            inside.push_back( ee );
        }
    }
    std::sort( inside.begin(), inside.end(), EdgeEndLess );

    // Inside ends that share their name with another.
    vector < bool > met( 2 * n, false );
    for ( int e = 1 ; e < ( int )inside.size() ; e++ )
    {
        if ( ISectNameEqual( inside[e].m_Name, inside[ e - 1 ].m_Name ) )
        {
            met[ inside[e].m_I ] = true;
            met[ inside[ e - 1 ].m_I ] = true;
        }
    }

    for ( int i = 0 ; i < 2 * n ; i++ )
    {
        int loc = tri->m_ISectEdgeVec[ i / 2 ]->m_End[ i % 2 ].m_OwnLoc;
        if ( met[i] || ( named[i] && ( loc == ISECT_EDGE || loc == ISECT_VERTEX ) ) )
        {
            continue;
        }
        if ( !ISectEndMet( tri, i, c, tol2 ) )
        {
            return false;
        }
    }
    return true;
}

// Where a-b lies along c0-c1, as the parameter of each end.  False when either end is off the line.
static bool OnTriEdge( const vec3d &c0, const vec3d &c1, const vec3d &a, const vec3d &b, double &ta, double &tb )
{
    vec3d d = c1 - c0;
    double len2 = dot( d, d );
    if ( len2 <= 0.0 )
    {
        return false;
    }
    ta = dot( a - c0, d ) / len2;
    tb = dot( b - c0, d ) / len2;
    double tol2 = 1e-12 * len2;
    if ( dist_squared( a, c0 + d * ta ) > tol2 || dist_squared( b, c0 + d * tb ) > tol2 )
    {
        return false;
    }
    return true;
}

// A piece of corner c0-c1 from t0 to t1, with the corners in address order.
static void AddPerimSeg( vector < TPerimSeg > & perim, TNode* c0, TNode* c1, double t0, double t1, int leaf, int parent )
{
    if ( std::less < TNode* >()( c1, c0 ) )
    {
        std::swap( c0, c1 );
        t0 = 1.0 - t0;
        t1 = 1.0 - t1;
    }
    TPerimSeg seg;
    seg.m_C0 = c0;
    seg.m_C1 = c1;
    seg.m_Leaf = leaf;
    seg.m_Parent = parent;
    seg.m_T0 = std::min( t0, t1 );
    seg.m_T1 = std::max( t0, t1 );
    perim.push_back( seg );
}

// The leaf tris (split tris, or the tri itself when unsplit) grouped into regions no intersection
// crosses: neighbors are joined across an edge unless an intersection edge lies along it.  Where it
// is unsure -- pieces of a shared edge that do not match end to end, an edge between two intersection
// points, more than two tris on an edge, an unsplit tri with intersections, a tri touching another
// where the intersection left no edge, a tri whose intersection edges stop short -- it leaves them
// apart.
void TMesh::BuildRegions( vector < TTri* > & leaves, vector < int > & leaf_parent, vector < vector < int > > & regions )
{
    leaves.clear();
    leaf_parent.clear();
    regions.clear();

    vector < int > up;
    vector < TPerimSeg > perim;
    vector < TSubEdge > edges;

    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];
        TNode* corner[3] = { tri->m_N0, tri->m_N1, tri->m_N2 };

        if ( tri->m_SplitVec.empty() )
        {
            int leaf = ( int )leaves.size();
            leaves.push_back( tri );
            leaf_parent.push_back( t );
            up.push_back( leaf );
            if ( tri->m_ISectEdgeVec.empty() && !tri->m_ContactFlag )
            {
                for ( int e = 0 ; e < 3 ; e++ )
                {
                    AddPerimSeg( perim, corner[e], corner[ ( e + 1 ) % 3 ], 0.0, 1.0, leaf, t );
                }
            }
            continue;
        }

        int first = ( int )leaves.size();
        int nsub = ( int )tri->m_SplitVec.size();
        edges.clear();
        for ( int s = 0 ; s < nsub ; s++ )
        {
            TTri* sub = tri->m_SplitVec[s];
            leaves.push_back( sub );
            leaf_parent.push_back( t );
            up.push_back( first + s );

            TNode* sn[3] = { sub->m_N0, sub->m_N1, sub->m_N2 };
            for ( int e = 0 ; e < 3 ; e++ )
            {
                TSubEdge se;
                se.m_A = sn[e];
                se.m_B = sn[ ( e + 1 ) % 3 ];
                se.m_Leaf = first + s;
                se.m_AlongISect = ( sub->m_AlongISectMask >> e ) & 1;
                if ( std::less < TNode* >()( se.m_B, se.m_A ) )
                {
                    std::swap( se.m_A, se.m_B );
                }
                edges.push_back( se );
            }
        }
        // Nodes closer than this were merged by the split.
        double tol = 1.0e-8 * m_ModelLen;
        for ( int c = 0 ; c < 3 ; c++ )
        {
            tol = std::max( tol, 1e-6 * dist( corner[c]->m_Pnt, corner[ ( c + 1 ) % 3 ]->m_Pnt ) );
        }

        if ( tri->m_ContactFlag || !ISectEdgesClosed( tri, tol ) )
        {
            continue;
        }
        std::sort( edges.begin(), edges.end(), SubEdgeLess );

        int i = 0;
        while ( i < ( int )edges.size() )
        {
            int j = i + 1;
            while ( j < ( int )edges.size() && edges[j].m_A == edges[i].m_A && edges[j].m_B == edges[i].m_B )
            {
                j++;
            }

            TNode* a = edges[i].m_A;
            TNode* b = edges[i].m_B;
            bool barrier = a->m_IsectFlag && b->m_IsectFlag;
            for ( int q = i ; q < j ; q++ )
            {
                if ( edges[q].m_AlongISect )
                {
                    barrier = true;
                }
            }

            if ( !barrier && j - i == 2 )
            {
                // Inside the tri, between two of its pieces.
                RegionJoin( up, edges[i].m_Leaf, edges[i + 1].m_Leaf );
            }
            else if ( !barrier && j - i == 1 )
            {
                // On one of the tri's own edges.
                for ( int c = 0 ; c < 3 ; c++ )
                {
                    double ta, tb;
                    if ( OnTriEdge( corner[c]->m_Pnt, corner[ ( c + 1 ) % 3 ]->m_Pnt, a->m_Pnt, b->m_Pnt, ta, tb ) )
                    {
                        AddPerimSeg( perim, corner[c], corner[ ( c + 1 ) % 3 ], ta, tb, edges[i].m_Leaf, t );
                        break;
                    }
                }
            }
            i = j;
        }
    }

    // Join pieces of a shared edge that match end to end, between the two tris that share it.
    std::sort( perim.begin(), perim.end(), PerimSegLess );
    double eps = 1e-6;
    int i = 0;
    while ( i < ( int )perim.size() )
    {
        int j = i + 1;
        while ( j < ( int )perim.size() && perim[j].m_C0 == perim[i].m_C0 && perim[j].m_C1 == perim[i].m_C1 )
        {
            j++;
        }

        int p0 = perim[i].m_Parent;
        int p1 = -1;
        bool two = true;
        for ( int k = i + 1 ; k < j ; k++ )
        {
            if ( perim[k].m_Parent != p0 )
            {
                if ( p1 < 0 )
                {
                    p1 = perim[k].m_Parent;
                }
                else if ( perim[k].m_Parent != p1 )
                {
                    two = false;
                }
            }
        }

        if ( two && p1 >= 0 )
        {
            for ( int k = i ; k < j ; k++ )
            {
                if ( perim[k].m_Parent != p0 )
                {
                    continue;
                }
                for ( int q = i ; q < j ; q++ )
                {
                    if ( perim[q].m_Parent == p1 &&
                         std::abs( perim[k].m_T0 - perim[q].m_T0 ) < eps && std::abs( perim[k].m_T1 - perim[q].m_T1 ) < eps )
                    {
                        RegionJoin( up, perim[k].m_Leaf, perim[q].m_Leaf );
                    }
                }
            }
        }
        i = j;
    }

    vector < int > index( leaves.size(), -1 );
    for ( int i = 0 ; i < ( int )leaves.size() ; i++ )
    {
        int root = RegionRoot( up, i );
        if ( index[root] < 0 )
        {
            index[root] = ( int )regions.size();
            regions.push_back( vector < int > () );
        }
        regions[ index[root] ].push_back( i );
    }
}

void TMesh::DeterIntExt( TMesh* mesh, const vec3d &dir )
{
    vector <TMesh*> tmv;
    tmv.push_back( mesh );
    DeterIntExt( tmv, dir );
}

double TMesh::ComputeTheoArea( const MeshTagTable &table )
{
    m_TheoArea = 0;
    m_TagTheoAreaVec.clear();
    unsigned int ntags = table.GetNumTags() - 1;
    if ( ntags > 0 )
    {
        m_TagTheoAreaVec.resize( ntags, 0.0);
    }

    // Neighboring tris mostly share tags, so the tag is looked up only when they change.
    const vector < int > *last_tags = nullptr;
    int itag = -1;
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        double area = m_TVec[t]->ComputeArea();
        m_TheoArea += area;
        if ( ntags > 0 )
        {
            if ( !last_tags || *last_tags != m_TVec[t]->m_Tags )
            {
                itag = table.GetTag( m_TVec[t]->m_Tags ) - 1;
                last_tags = &m_TVec[t]->m_Tags;
            }
            if ( itag >= 0 && itag < ntags )
            {
                m_TagTheoAreaVec[itag] += area;
            }
        }
    }
    return m_TheoArea;
}

double TMesh::ComputeWetArea( const MeshTagTable &table )
{
    m_WetArea = 0;
    m_AreaCenter = vec3d(0,0,0);
    m_TagWetAreaVec.clear();
    int ntags = table.GetNumTags() - 1;
    if ( ntags > 0 )
    {
        m_TagWetAreaVec.resize( ntags, 0.0);
    }

    // Neighboring tris mostly share tags, so the tag is looked up only when they change.
    const vector < int > *last_tags = nullptr;
    int itag = -1;
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        // TMesh::SubTag guarantees that split tris have same tags as normal tris.
        // So, just look up tag index once per tri.
        if ( !last_tags || *last_tags != tri->m_Tags )
        {
            itag = table.GetTag( tri->m_Tags ) - 1;
            last_tags = &tri->m_Tags;
        }

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( !tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    double area = tri->m_SplitVec[s]->ComputeArea();
                    m_AreaCenter = m_AreaCenter + tri->m_SplitVec[s]->ComputeCenter()*area;
                    vec3d center = tri->m_SplitVec[s]->ComputeCenter();
                    m_WetArea += area;
                    if ( itag >= 0 && itag < ntags )
                    {
                        m_TagWetAreaVec[itag] += area;
                    }
                }
            }
        }
        else if ( !tri->m_IgnoreTriFlag )
        {
            double area = tri->ComputeArea();
            m_AreaCenter = m_AreaCenter + tri->ComputeCenter()*area;
            vec3d center = tri->ComputeCenter();
            m_WetArea += tri->ComputeArea();
            if ( itag >= 0 && itag < ntags )
            {
                m_TagWetAreaVec[itag] += area;
            }
        }
    }
    if ( m_WetArea > 0 )
    {
        m_AreaCenter = m_AreaCenter / m_WetArea;
    }
    return m_WetArea;
}

void TMesh::ComputeVisibleArea( const vec3d &dir, const double n2, const MeshTagTable &table )
{
    m_WetArea = 0;
    m_ProjArea = 0;
    m_SolarArea = 0;
    m_TagWetAreaVec.clear();
    m_TagProjAreaVec.clear();
    m_TagSolarAreaVec.clear();
    int ntags = table.GetNumTags() - 1;
    if ( ntags > 0 )
    {
        m_TagWetAreaVec.resize( ntags, 0.0);
        m_TagProjAreaVec.resize( ntags, 0.0);
        m_TagSolarAreaVec.resize( ntags, 0.0);
    }

    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        // TMesh::SubTag guarantees that split tris have same tags as normal tris.
        // So, just look up tag index once per tri.
        const int itag = table.GetTag( tri->m_Tags ) - 1;

        const double theta = angle( tri->m_Norm, -dir );
        const double costheta = cos( theta );

        // Angle of refraction
        const double theta2 = asin( sin( theta ) / n2 );

        const double tm = tan( theta - theta2 );
        const double tp = tan( theta + theta2 );
        const double sm = sin( theta - theta2 );
        const double sp = sin( theta + theta2 );
        // Fresnel reflectance
        const double r = 0.5 * ( ( sm * sm ) / ( sp * sp ) + ( tm * tm ) / (tp * tp ) );
        // Fresnel transmittance
        const double f = 1.0 - r;

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( !tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    const double area = tri->m_SplitVec[s]->ComputeArea();
                    const double proj = area * costheta;
                    const double solar = f * proj;

                    m_WetArea += area;
                    m_ProjArea += proj;
                    m_SolarArea += solar;
                    if ( itag >= 0 && itag < ntags )
                    {
                        m_TagWetAreaVec[itag] += area;
                        m_TagProjAreaVec[itag] += proj;
                        m_TagSolarAreaVec[itag] += solar;
                    }
                }
            }
        }
        else if ( !tri->m_IgnoreTriFlag )
        {
            const double area = tri->ComputeArea();
            const double proj = area * costheta;
            const double solar = f * proj;

            m_WetArea += tri->ComputeArea();
            m_ProjArea += proj;
            m_SolarArea += solar;
            if ( itag >= 0 && itag < ntags )
            {
                m_TagWetAreaVec[itag] += area;
                m_TagProjAreaVec[itag] += proj;
                m_TagSolarAreaVec[itag] += solar;
            }
        }
    }
}

double TMesh::ComputeWaveDragArea( const std::unordered_map< string, int > &idmap )
{
    m_WetArea = 0;
    m_AreaCenter = vec3d(0,0,0);

    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        // For WaveDragArea, they should all be split tris by definition.
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( !tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    double area = tri->m_SplitVec[s]->ComputeYZArea();
                    m_AreaCenter = m_AreaCenter + tri->m_SplitVec[s]->ComputeCenter()*area;
                    m_WetArea += area;

                    std::unordered_map<string, int>::const_iterator it = idmap.find( tri->m_SplitVec[s]->m_GeomID );
                    if ( it != idmap.end() )
                    {
                        m_CompAreaVec[ it->second ] += area;
                    }
                }
            }
        }
        else if ( !tri->m_IgnoreTriFlag )
        {
            double area = tri->ComputeYZArea();
            m_AreaCenter = m_AreaCenter + tri->ComputeCenter()*area;
            m_WetArea += area;

            std::unordered_map<string, int>::const_iterator it = idmap.find( tri->m_GeomID );
            if ( it != idmap.end() )
            {
                m_CompAreaVec[ it->second ] += area;
            }
        }
    }
    if ( m_WetArea > 0 )
    {
        m_AreaCenter = m_AreaCenter / m_WetArea;
    }
    return m_WetArea;
}

double TMesh::ComputeTheoVol()
{
    m_TheoVol = 0.0;

    // A thin or transparent surface -- a propeller disk, a ground plane -- encloses nothing.
    if ( !m_ThickSurf || m_SurfCfdType == vsp::CFD_TRANSPARENT )
    {
        return m_TheoVol;
    }

    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        m_TheoVol += tetra_volume( tri->m_N0->m_Pnt, tri->m_N1->m_Pnt, tri->m_N2->m_Pnt );
    }

    return m_TheoVol;

}
double TMesh::ComputeTrimVol()
{
    double trimVol = 0;

    // A thin or transparent surface -- a propeller disk, a ground plane -- encloses nothing.
    if ( !m_ThickSurf || m_SurfCfdType == vsp::CFD_TRANSPARENT )
    {
        return trimVol;
    }

    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( !tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    trimVol += tetra_volume( tri->m_SplitVec[s]->m_N0->m_Pnt, tri->m_SplitVec[s]->m_N1->m_Pnt, tri->m_SplitVec[s]->m_N2->m_Pnt );
                }
            }
        }
        else if ( !tri->m_IgnoreTriFlag )
        {
            trimVol += tetra_volume( tri->m_N0->m_Pnt, tri->m_N1->m_Pnt, tri->m_N2->m_Pnt );
        }
    }
    return trimVol;
}

void TMesh::FlipNormals()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        //==== Do Interior Tris ====//
        if ( tri->m_SplitVec.size() )
        {
            for ( int s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( !tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    tri->m_SplitVec[s]->FlipTri();
                }
            }
        }
        else if ( !tri->m_IgnoreTriFlag )
        {
            tri->FlipTri();
        }
    }
}

void TMesh::Transform( const Matrix4d & TransMat )
{
    // Build Map of nodes
    map< TNode*, int > nodeMap;
    for ( int j = 0 ; j < ( int )m_NVec.size() ; j++ )
    {
        TNode* n = m_NVec[j];
        nodeMap[n] = 1;
    }
    //==== Split Tris ====//
    for ( int j = 0 ; j < ( int )m_TVec.size() ; j++ )
    {
        TTri* t = m_TVec[j];
        for ( int k = 0 ; k < ( int )t->m_NVec.size() ; k++ )
        {
            TNode* n = t->m_NVec[k];
            nodeMap[n] = 1;
        }
    }

    // Apply Transformation to Nodes
    map<TNode*, int >::const_iterator iter;
    for ( iter = nodeMap.begin() ; iter != nodeMap.end() ; ++iter )
    {
        TNode* n = iter->first;
        n->m_Pnt = TransMat.xform( n->m_Pnt );
    }

    // Apply Transformation to each triangle's normal vector
    for ( int j = 0 ; j < ( int )m_TVec.size() ; j++ )
    {
        if ( m_TVec[j]->m_SplitVec.size() )
        {
            for ( int t = 0 ; t < ( int ) m_TVec[j]->m_SplitVec.size() ; t++ )
            {
                TTri* tri = m_TVec[j]->m_SplitVec[t];
                tri->m_Norm = TransMat.xformnorm( tri->m_Norm );
            }
        }
        else
        {
            TTri* tri = m_TVec[j];
            tri->m_Norm = TransMat.xformnorm( tri->m_Norm );
        }
    }

    // Apply Transformation to Mesh's area center
    m_AreaCenter = TransMat.xform( m_AreaCenter );
}

// Wrapper
bool TMesh::AddTri( const vec3d &p0, const vec3d &p1, const vec3d &p2, const int &iQuad )
{
    double dist_tol = 1.0e-12;

    vec3d v01 = p1 - p0;
    vec3d v02 = p2 - p0;
    vec3d v12 = p2 - p1;

    if ( v01.mag() < dist_tol || v02.mag() < dist_tol || v12.mag() < dist_tol )
    {
        return false;
    }

    vec3d norm = cross( v01, v02 );
    norm.normalize();

    return AddTri( p0, p1, p2, norm, iQuad );
}

bool TMesh::AddTri( const vec3d &p0, const vec3d &p1, const vec3d &p2, const int &iQuad, const int & jref, const int & kref )
{
    if ( !AddTri( p0, p1, p2, iQuad ) )
    {
        return false;
    }

    TTri* tri = m_TVec.back();
    tri->m_jref = jref;
    tri->m_kref = kref;

    return true;
}

bool DegenerateTri( const vec3d &v0, const vec3d &v1, const vec3d &v2 )
{
    // A triangle enclosing no area is worse than useless further down.  It has no normal
    // worth reading, nothing can orient it, and it survives into the intersection and into
    // whatever reads the mesh afterwards.  The cheapest place to be rid of one is before it
    // exists.
    //
    // The question is put as an area rather than as any test on the coordinates, because area
    // does not care which way the geometry is turned.  The routine used measures it stably --
    // Kahan's arrangement of Heron's formula, in Vec3d.cpp -- which keeps the cancellation
    // that the naive form loses on a needle.
    //
    // The cutoff is meant to catch only triangles that are degenerate to within the precision
    // of the surface evaluation -- three corners in a line -- whatever the size of the model.
    // So it is put as the area over the square of the longest edge.  Over models from 0.001 to
    // 1000 times their default size, turned to arbitrary angles, degenerate triangles measure
    // below 1e-8 and real ones above 1e-4.
    double lmax = std::max( dist( v0, v1 ), std::max( dist( v1, v2 ), dist( v2, v0 ) ) );
    return area( v0, v1, v2 ) <= TRI_AREA_TOL * lmax * lmax;
}

// Base.  i.e. does m_TVec.push_back()
bool TMesh::AddTri( const vec3d &v0, const vec3d &v1, const vec3d &v2, const vec3d &norm, const int &iQuad )
{
    if ( DegenerateTri( v0, v1, v2 ) )
    {
        return false;
    }

    // Use For XYZ Tri
    TTri* ttri = new TTri( this );
    ttri->m_Norm = norm;

    ttri->m_iQuad = iQuad;

    ttri->m_N0 = new TNode();
    ttri->m_N1 = new TNode();
    ttri->m_N2 = new TNode();

    ttri->m_N0->m_Pnt = v0;
    ttri->m_N1->m_Pnt = v1;
    ttri->m_N2->m_Pnt = v2;

    ttri->m_N0->SetCoordInfo( TNode::HAS_XYZ );
    ttri->m_N1->SetCoordInfo( TNode::HAS_XYZ );
    ttri->m_N2->SetCoordInfo( TNode::HAS_XYZ );

    m_TVec.push_back( ttri );
    m_NVec.push_back( ttri->m_N0 );
    m_NVec.push_back( ttri->m_N1 );
    m_NVec.push_back( ttri->m_N2 );

    return true;
}

bool TMesh::AddTri( const vec3d &v0, const vec3d &v1, const vec3d &v2, const vec3d &norm, const int &iQuad, const int & jref, const int & kref )
{
    if ( !AddTri( v0, v1, v2, norm, iQuad ) )
    {
        return false;
    }

    TTri* tri = m_TVec.back();
    tri->m_jref = jref;
    tri->m_kref = kref;

    return true;
}

// Base
void TMesh::AddTri( TNode* node0, TNode* node1, TNode* node2, const vec3d & norm, const int & iQuad )
{
    TTri* ttri = new TTri( this );
    ttri->m_Norm = norm;

    ttri->m_iQuad = iQuad;

    ttri->m_N0 = new TNode();
    ttri->m_N1 = new TNode();
    ttri->m_N2 = new TNode();

    ttri->m_N0->m_Pnt = node0->m_Pnt;
    ttri->m_N1->m_Pnt = node1->m_Pnt;
    ttri->m_N2->m_Pnt = node2->m_Pnt;
    ttri->m_N0->m_UWPnt = node0->m_UWPnt;
    ttri->m_N1->m_UWPnt = node1->m_UWPnt;
    ttri->m_N2->m_UWPnt = node2->m_UWPnt;
    ttri->m_N0->SetXYZFlag( node0->GetXYZFlag() );
    ttri->m_N1->SetXYZFlag( node1->GetXYZFlag() );
    ttri->m_N2->SetXYZFlag( node2->GetXYZFlag() );
    ttri->m_N0->SetCoordInfo( node0->GetCoordInfo() );
    ttri->m_N1->SetCoordInfo( node1->GetCoordInfo() );
    ttri->m_N2->SetCoordInfo( node2->GetCoordInfo() );

    ttri->m_N0->m_IsectFlag = node0->m_IsectFlag;
    ttri->m_N1->m_IsectFlag = node1->m_IsectFlag;
    ttri->m_N2->m_IsectFlag = node2->m_IsectFlag;

    m_TVec.push_back( ttri );
    m_NVec.push_back( ttri->m_N0 );
    m_NVec.push_back( ttri->m_N1 );
    m_NVec.push_back( ttri->m_N2 );
}

void TMesh::AddTri( TNode* node0, TNode* node1, TNode* node2, const vec3d & norm, const int & iQuad, const int & jref, const int & kref )
{
    AddTri( node0, node1, node2, norm, iQuad );
    TTri* tri = m_TVec.back();
    tri->m_jref = jref;
    tri->m_kref = kref;
}

// Wrapper
bool TMesh::AddTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & norm, const vec3d & uw0,
                    const vec3d & uw1, const vec3d & uw2, const int & iQuad, const int & jref, const int & kref ){
    // AddTri with both xyz and uw info
    if ( !AddTri( v0, v1, v2, norm, iQuad ) )
    {
        return false;
    }

    TTri* tri = m_TVec.back();
    tri->m_N0->m_UWPnt = uw0;
    tri->m_N1->m_UWPnt = uw1;
    tri->m_N2->m_UWPnt = uw2;

    tri->m_N0->SetCoordInfo( TNode::HAS_XYZ | TNode::HAS_UW );
    tri->m_N1->SetCoordInfo( TNode::HAS_XYZ | TNode::HAS_UW );
    tri->m_N2->SetCoordInfo( TNode::HAS_XYZ | TNode::HAS_UW );

    tri->m_jref = jref;
    tri->m_kref = kref;

    return true;
}

// Base
void TMesh::AddTri( const TTri* tri)
{
    // Copies an existing triangle and pushes back into the existing
    TTri* new_tri = new TTri( this );

    new_tri->CopyFrom( tri );
    m_TVec.push_back( new_tri );
    m_NVec.push_back( new_tri->m_N0 );
    m_NVec.push_back( new_tri->m_N1 );
    m_NVec.push_back( new_tri->m_N2 );
}

void TMesh::AddUWTri( const vec3d & uw0, const vec3d & uw1, const vec3d & uw2, const vec3d & norm, const int & iQuad )
{
    // Use For XYZ Tri
    TTri* ttri = new TTri( this );
    ttri->m_Norm = norm;

    ttri->m_iQuad = iQuad;

    ttri->m_N0 = new TNode();
    ttri->m_N1 = new TNode();
    ttri->m_N2 = new TNode();

    ttri->m_N0->m_Pnt = uw0;
    ttri->m_N1->m_Pnt = uw1;
    ttri->m_N2->m_Pnt = uw2;

    ttri->m_N0->SetCoordInfo( TNode::HAS_UW );
    ttri->m_N1->SetCoordInfo( TNode::HAS_UW );
    ttri->m_N2->SetCoordInfo( TNode::HAS_UW );
    ttri->m_N0->SetXYZFlag( false );
    ttri->m_N1->SetXYZFlag( false );
    ttri->m_N2->SetXYZFlag( false );

    m_TVec.push_back( ttri );
    m_NVec.push_back( ttri->m_N0 );
    m_NVec.push_back( ttri->m_N1 );
    m_NVec.push_back( ttri->m_N2 );
}


void TMesh::LoadBndBox()
{
    m_TBox.Reset();
    m_TBox.m_TriVec.reserve( m_TVec.size() );

    for ( int i = 0 ; i < ( int )m_TVec.size() ; i++ )
    {
        m_TBox.AddTri( m_TVec[i] );
    }

    m_TBox.SplitBox();
}

void TMesh::UpdateBBox( BndBox &bbox, const Matrix4d &transMat )
{
    int j;

    for ( j = 0 ; j < ( int )m_TVec.size() ; j++ )
    {
        bbox.Update( transMat.xform( m_TVec[j]->m_N0->m_Pnt ) );
        bbox.Update( transMat.xform( m_TVec[j]->m_N1->m_Pnt ) );
        bbox.Update( transMat.xform( m_TVec[j]->m_N2->m_Pnt ) );
    }
}

void TMesh::ForceSmallYZero()
{
    double tol = 1.0e-13 * m_ModelLen;
    for ( int i = 0; i < m_NVec.size(); i++ )
    {
        if ( std::abs( m_NVec[i]->m_Pnt.y() ) < tol )
        {
            m_NVec[i]->m_Pnt.set_y( 0.0 );
        }
    }
}

//==== Write STL Tris =====//
void TMesh::WriteIgnoredSTLTris( FILE* file_id, Matrix4d XFormMat )
{
    int t, s;
    vec3d norm;
    vec3d v0, v1, v2;
    vec3d d30, d21;

    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        if ( tri->m_SplitVec.size() )
        {
            for ( s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    v0 = XFormMat.xform( tri->m_SplitVec[s]->m_N0->m_Pnt );
                    v1 = XFormMat.xform( tri->m_SplitVec[s]->m_N1->m_Pnt );
                    v2 = XFormMat.xform( tri->m_SplitVec[s]->m_N2->m_Pnt );

                    d21 = v2 - v1;

                    if ( d21.mag() > 0.000001 )
                    {
                        norm = cross( d21, v0 - v1 );
                        norm.normalize();

                        fprintf( file_id, " facet normal  %2.10le %2.10le %2.10le\n",  norm.x(), norm.y(), norm.z() );
                        fprintf( file_id, "   outer loop\n" );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v0.x(), v0.y(), v0.z() );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v1.x(), v1.y(), v1.z() );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v2.x(), v2.y(), v2.z() );
                        fprintf( file_id, "   endloop\n" );
                        fprintf( file_id, " endfacet\n" );
                    }
                }
            }
        }
        else
        {
            if ( tri->m_IgnoreTriFlag )
            {
                v0 = XFormMat.xform( tri->m_N0->m_Pnt );
                v1 = XFormMat.xform( tri->m_N1->m_Pnt );
                v2 = XFormMat.xform( tri->m_N2->m_Pnt );

                d21 = v2 - v1;

                if ( d21.mag() > 0.000001 )
                {
                    norm = cross( d21, v0 - v1 );
                    norm.normalize();

                    fprintf( file_id, " facet normal  %2.10le %2.10le %2.10le\n",  norm.x(), norm.y(), norm.z() );
                    fprintf( file_id, "   outer loop\n" );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v0.x(), v0.y(), v0.z() );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v1.x(), v1.y(), v1.z() );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v2.x(), v2.y(), v2.z() );
                    fprintf( file_id, "   endloop\n" );
                    fprintf( file_id, " endfacet\n" );
                }
            }
        }
    }
}

//==== Write STL Tris =====//
void TMesh::WriteSTLTris( FILE* file_id, Matrix4d XFormMat, bool flipnormal )
{
    int t, s;
    vec3d norm;
    vec3d v0, v1, v2;
    vec3d d21;

    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        if ( tri->m_SplitVec.size() )
        {
            for ( s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( !tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    v0 = XFormMat.xform( tri->m_SplitVec[s]->m_N0->m_Pnt );
                    v1 = XFormMat.xform( tri->m_SplitVec[s]->m_N1->m_Pnt );
                    v2 = XFormMat.xform( tri->m_SplitVec[s]->m_N2->m_Pnt );

                    // A reflecting matrix reverses the winding, so swap two vertices; the normal
                    // below is computed from them.
                    if ( flipnormal )
                    {
                        std::swap( v1, v2 );
                    }

                    d21 = v2 - v1;

                    if ( d21.mag() > 0.000001 )
                    {
                        norm = cross( d21, v0 - v1 );
                        norm.normalize();

                        fprintf( file_id, " facet normal  %2.10le %2.10le %2.10le\n",  norm.x(), norm.y(), norm.z() );
                        fprintf( file_id, "   outer loop\n" );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v0.x(), v0.y(), v0.z() );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v1.x(), v1.y(), v1.z() );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v2.x(), v2.y(), v2.z() );
                        fprintf( file_id, "   endloop\n" );
                        fprintf( file_id, " endfacet\n" );
                    }
                }
            }
        }
        else
        {
            if ( !tri->m_IgnoreTriFlag )
            {
                v0 = XFormMat.xform( tri->m_N0->m_Pnt );
                v1 = XFormMat.xform( tri->m_N1->m_Pnt );
                v2 = XFormMat.xform( tri->m_N2->m_Pnt );

                if ( flipnormal )
                {
                    std::swap( v1, v2 );
                }

                d21 = v2 - v1;

                if ( d21.mag() > 0.000001 )
                {
                    norm = cross( d21, v0 - v1 );
                    norm.normalize();

                    fprintf( file_id, " facet normal  %2.10le %2.10le %2.10le\n",  norm.x(), norm.y(), norm.z() );
                    fprintf( file_id, "   outer loop\n" );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v0.x(), v0.y(), v0.z() );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v1.x(), v1.y(), v1.z() );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v2.x(), v2.y(), v2.z() );
                    fprintf( file_id, "   endloop\n" );
                    fprintf( file_id, " endfacet\n" );
                }
            }
        }
    }
}
void TMesh::WriteInsideMStlTris( FILE* file_id, Matrix4d XFormMat, int minside )
{
    int t, s;
    vec3d norm;
    vec3d v0, v1, v2;
    vec3d d21;

    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        if ( tri->m_SplitVec.size() )
        {
            for ( s = 0 ; s < ( int )tri->m_SplitVec.size() ; s++ )
            {
                if ( tri->m_SplitVec[s]->m_insideSurf.size() > minside )
                {
                    if ( !tri->m_SplitVec[s]->m_insideSurf[ minside ] )
                    {
                        continue;
                    }
                }

                if ( !tri->m_SplitVec[s]->m_IgnoreTriFlag )
                {
                    v0 = XFormMat.xform( tri->m_SplitVec[s]->m_N0->m_Pnt );
                    v1 = XFormMat.xform( tri->m_SplitVec[s]->m_N1->m_Pnt );
                    v2 = XFormMat.xform( tri->m_SplitVec[s]->m_N2->m_Pnt );

                    d21 = v2 - v1;

                    if ( d21.mag() > 0.000001 )
                    {
                        norm = cross( d21, v0 - v1 );
                        norm.normalize();

                        fprintf( file_id, " facet normal  %2.10le %2.10le %2.10le\n",  norm.x(), norm.y(), norm.z() );
                        fprintf( file_id, "   outer loop\n" );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v0.x(), v0.y(), v0.z() );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v1.x(), v1.y(), v1.z() );
                        fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v2.x(), v2.y(), v2.z() );
                        fprintf( file_id, "   endloop\n" );
                        fprintf( file_id, " endfacet\n" );
                    }
                }
            }
        }
        else
        {
            if ( tri->m_insideSurf.size() > minside )
            {
                if ( !tri->m_insideSurf[ minside ] )
                {
                    continue;
                }
            }

            if ( !tri->m_IgnoreTriFlag )
            {
                v0 = XFormMat.xform( tri->m_N0->m_Pnt );
                v1 = XFormMat.xform( tri->m_N1->m_Pnt );
                v2 = XFormMat.xform( tri->m_N2->m_Pnt );

                d21 = v2 - v1;

                if ( d21.mag() > 0.000001 )
                {
                    norm = cross( d21, v0 - v1 );
                    norm.normalize();

                    fprintf( file_id, " facet normal  %2.10le %2.10le %2.10le\n",  norm.x(), norm.y(), norm.z() );
                    fprintf( file_id, "   outer loop\n" );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v0.x(), v0.y(), v0.z() );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v1.x(), v1.y(), v1.z() );
                    fprintf( file_id, "     vertex %2.10le %2.10le %2.10le\n", v2.x(), v2.y(), v2.z() );
                    fprintf( file_id, "   endloop\n" );
                    fprintf( file_id, " endfacet\n" );
                }
            }
        }
    }
}


void TMesh::WriteIgnoredSTL( string fname, double scale )
{
    FILE* fp = fopen( fname.c_str(), "w" );

    if ( !fp )
    {
        return;
    }

    fprintf( fp, "solid\n" );
    Matrix4d mScale;
    mScale.scale( scale );
    WriteIgnoredSTLTris( fp, mScale );
    fprintf( fp, "endsolid\n" );
    fclose( fp );
}

void TMesh::WriteSTL( string fname, double scale )
{
    FILE* fp = fopen( fname.c_str(), "w" );

    if ( !fp )
    {
        return;
    }

    fprintf( fp, "solid\n" );
    Matrix4d mScale;
    mScale.scale( scale );
    WriteSTLTris( fp, mScale );
    fprintf( fp, "endsolid\n" );
    fclose( fp );
}

void TMesh::WriteOBJ( string fname, double scale )
{
    FILE* fp = fopen( fname.c_str(), "w" );

    if ( !fp )
    {
        return;
    }

    int npt = m_NVec.size();
    int ntri = m_TVec.size();

    for ( int i = 0; i < npt; i++ )
    {
        m_NVec[i]->m_ID = i;

        vec3d v = m_NVec[i]->m_Pnt;
        fprintf( fp, "v %16.10g %16.10g %16.10g\n", v.x() * scale, v.y() * scale,  v.z() * scale );
    }

    fprintf( fp, "g Surface\n" );

    for ( int i = 0; i < ntri; i++ )
    {
        TTri *ttri = m_TVec[i];
        fprintf( fp, "f %d %d %d\n", ttri->m_N0->m_ID + 1,  ttri->m_N1->m_ID + 1, ttri->m_N2->m_ID + 1 );
    }
    fclose( fp );

}

void TMesh::WriteTRI( string fname, double scale )
{
    FILE* fp = fopen( fname.c_str(), "w" );

    if ( !fp )
    {
        return;
    }

    int npt = m_NVec.size();
    int ntri = m_TVec.size();

    fprintf( fp, "%d\n", npt );
    fprintf( fp, "%d\n", ntri  );

    for ( int i = 0; i < npt; i++ )
    {
        m_NVec[i]->m_ID = i;

        vec3d v = m_NVec[i]->m_Pnt;
        fprintf( fp, "%16.10g %16.10g %16.10g\n", v.x() * scale, v.y() * scale,  v.z() * scale );
    }

    for ( int i = 0; i < ntri; i++ )
    {
        TTri *ttri = m_TVec[i];
        fprintf( fp, "%d %d %d\n", ttri->m_N0->m_ID + 1,  ttri->m_N1->m_ID + 1, ttri->m_N2->m_ID + 1 );
    }
    fclose( fp );
}

// Wake edges are created such that N0.u < N1.u.
// This comparator sorts first by sgn(N0.y), abs(N0.y), then N0.u and N1.u.
static bool OrderWakeEdges( const TEdge &a, const TEdge &b )
{
    if ( sgn( a.m_N0->m_Pnt.y() ) < sgn( b.m_N0->m_Pnt.y() ) ) return true;
    if ( sgn( b.m_N0->m_Pnt.y() ) < sgn( a.m_N0->m_Pnt.y() ) ) return false;

    if ( abs( a.m_N0->m_Pnt.y() ) < abs( b.m_N0->m_Pnt.y() ) ) return true;
    if ( abs( b.m_N0->m_Pnt.y() ) < abs( a.m_N0->m_Pnt.y() ) ) return false;

    if ( a.m_N0->m_UWPnt.x() < b.m_N0->m_UWPnt.x() ) return true;
    if ( b.m_N0->m_UWPnt.x() < a.m_N0->m_UWPnt.x() ) return false;

    if ( a.m_N1->m_UWPnt.x() < b.m_N1->m_UWPnt.x() ) return true;
    if ( b.m_N1->m_UWPnt.x() < a.m_N1->m_UWPnt.x() ) return false;

    if ( a.m_N0->m_Pnt.x() < b.m_N0->m_Pnt.x() ) return true;
    if ( b.m_N0->m_Pnt.x() < a.m_N0->m_Pnt.x() ) return false;

    if ( a.m_N0->m_Pnt.z() < b.m_N0->m_Pnt.z() ) return true;
    if ( b.m_N0->m_Pnt.z() < a.m_N0->m_Pnt.z() ) return false;

    if ( sgn( a.m_N1->m_Pnt.y() ) < sgn( b.m_N1->m_Pnt.y() ) ) return true;
    if ( sgn( b.m_N1->m_Pnt.y() ) < sgn( a.m_N1->m_Pnt.y() ) ) return false;

    if ( abs( a.m_N1->m_Pnt.y() ) < abs( b.m_N1->m_Pnt.y() ) ) return true;
    if ( abs( b.m_N1->m_Pnt.y() ) < abs( a.m_N1->m_Pnt.y() ) ) return false;

    if ( a.m_N1->m_Pnt.x() < b.m_N1->m_Pnt.x() ) return true;
    if ( b.m_N1->m_Pnt.x() < a.m_N1->m_Pnt.x() ) return false;

    if ( a.m_N1->m_Pnt.z() < b.m_N1->m_Pnt.z() ) return true;
    if ( b.m_N1->m_Pnt.z() < a.m_N1->m_Pnt.z() ) return false;

    return false;
}

static bool AboutEqualWakeNodes( TNode *a, TNode *b )
{
    if ( aboutequal( a->m_Pnt.y(), b->m_Pnt.y() )
      && aboutequal( a->m_Pnt.x(), b->m_Pnt.x() )
      && aboutequal( a->m_Pnt.z(), b->m_Pnt.z() )
      && aboutequal( a->m_UWPnt.x(), b->m_UWPnt.x() )
      && aboutequal( a->m_UWPnt.y(), b->m_UWPnt.y() ) ) return true;

    return false;
}

static bool AboutEqualWakeEdges( const TEdge &a, const TEdge &b )
{
    if ( AboutEqualWakeNodes( a.m_N0, b.m_N0 )
      && AboutEqualWakeNodes( a.m_N1, b.m_N1 ) ) return true;

    return false;
}

// IdentifyWakes -- standalone version for pre-built indexed meshes (Indexed Mesh API)
//
// Differences from TMesh::IdentifyWakes above:
//   - Source triangles come from an arbitrary trivec rather than this->m_TVec.
//   - Handles four chain-assembly cases instead of two: in addition to appending
//     and prepending in the natural edge direction, it also calls SwapEdgeDirection()
//     to handle edges that arrive reversed relative to the chain being built.
//   - Populates polyvec with the XYZ vertex coordinates of each assembled wake polyline.
//
// Called by: Vehicle::WriteVSPGeomFile
void IdentifyWakes( const vector< TTri* > &trivec, vector< vector< TEdge > > &wakes, vector< vector< vec3d > > &polyvec )
{
    vector < TEdge > wakeedges;

    for ( int t = 0 ; t < ( int )trivec.size() ; t++ )
    {
        TTri *ttri = trivec[t];
        int we = ttri->WakeEdge();

        if ( we > 0 )
        {
            TEdge e;
            if ( we == 1 )
            {
                e = TEdge( ttri->m_N0, ttri->m_N1, ttri );
            }
            else if ( we == 2 )
            {
                e = TEdge( ttri->m_N1, ttri->m_N2, ttri );
            }
            else
            {
                e = TEdge( ttri->m_N2, ttri->m_N0, ttri );
            }
            e.SortNodesByU();
            wakeedges.push_back( e );
        }
    }

    sort( wakeedges.begin(), wakeedges.end(), OrderWakeEdges );

    vector < TEdge >::iterator it;
    it = unique( wakeedges.begin(), wakeedges.end(), AboutEqualWakeEdges );
    wakeedges.resize( distance( wakeedges.begin(), it ) );

    list < TEdge > wlist( wakeedges.begin(), wakeedges.end() );

    wakes.clear();

    while ( !wlist.empty() )
    {
        list < TEdge >::iterator wit = wlist.begin();

        TwoEndedVector < TEdge > wake( *wit );
        wit = wlist.erase( wit );

        while ( wit != wlist.end() )
        {
            if ( AboutEqualWakeNodes( wake.back().m_N1, (*wit).m_N0 ) )
            {
                wake.push_back( *wit );
                wlist.erase( wit );
                wit = wlist.begin();
                continue;
            }
            else if ( AboutEqualWakeNodes( wake.front().m_N0, (*wit).m_N1 ) )
            {
                wake.push_front( *wit );
                wlist.erase( wit );
                wit = wlist.begin();
                continue;
            }
            else if ( AboutEqualWakeNodes( wake.back().m_N1, (*wit).m_N1 ) )
            {
                (*wit).SwapEdgeDirection();
                wake.push_back( *wit );
                wlist.erase( wit );
                wit = wlist.begin();
                continue;
            }
            else if ( AboutEqualWakeNodes( wake.front().m_N0, (*wit).m_N0 ) )
            {
                (*wit).SwapEdgeDirection();
                wake.push_front( *wit );
                wlist.erase( wit );
                wit = wlist.begin();
                continue;
            }
            wit++;
        }

        wakes.push_back( wake.GetVector() );
    }

    int nwake = wakes.size();
    polyvec.resize( nwake );

    for ( int iwake = 0; iwake < nwake; iwake++ )
    {
        int iwe;
        int nwe = wakes[iwake].size();
        polyvec[iwake].resize( nwe + 1 );

        for ( iwe = 0; iwe < nwe; iwe++ )
        {
            polyvec[iwake][iwe] = wakes[iwake][iwe].m_N0->m_Pnt;
        }
        polyvec[iwake][iwe] = wakes[iwake][iwe - 1].m_N1->m_Pnt;
    }
}

vec3d TMesh::GetVertex( int index )
{
    if ( index < 0 )
    {
        index = 0;
    }
    if ( index >= ( int )m_VertVec.size() )
    {
        index = ( int )m_VertVec.size() - 1;
    }

    return m_VertVec[index];
}

int TMesh::NumVerts()
{
    return m_VertVec.size();
}



//===============================================//
//===============================================//
//===============================================//
//===============================================//
//                  WaterTight Check
//===============================================//
//===============================================//
//===============================================//
//===============================================//

void TMesh::WaterTightCheck( FILE* fid, vector<TMesh*> & origTMeshVec )
{
    double minE, minA, maxA;

    fprintf( fid, "\n...WaterTight Check...\n" );

    MatchNodes();

    CheckValid( 0 );

    MeshStats( &minE, &minA, &maxA );

    fprintf( fid, "  Before Edge Swap and Needle Removal\n" );
    fprintf( fid, "  Min Edge Length = %f\n", minE );
    fprintf( fid, "  Min Angle = %f\n", minA );
    fprintf( fid, "  Max Angle = %f\n", maxA );

    //==== Try To Improve Triangle Quality ====//
    for ( int i = 0 ; i < 10 ; i++ )
    {
        TagNeedles( 2.0, 0.005, 1 );
        MatchNodes();

        SwapEdges( 178.0 );

        TagNeedles( 2.0, 0.005, 1 );
        MatchNodes();
    }

    MeshStats( &minE, &minA, &maxA );

    fprintf( fid, "  After Edge Swap and Needle Removal\n" );
    fprintf( fid, "  Min Edge Length = %f\n", minE );
    fprintf( fid, "  Min Angle = %f\n", minA );
    fprintf( fid, "  Max Angle = %f\n", maxA );

    CheckValid( fid );



}

void TMesh::TagNeedles( double minTriAng, double minAspectRatio, int delFlag )
{
    int t;

    //==== Only Tag Intersection Triangle ====//
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        if ( m_TVec[t]->m_N0->m_IsectFlag ||    m_TVec[t]->m_N1->m_IsectFlag || m_TVec[t]->m_N2->m_IsectFlag )
        {
            double a0, a1, a2;
            m_TVec[t]->ComputeCosAngles( &a0, &a1, &a2 );
            a0 = acos( a0 ) * 180.0 / M_PI;
            a1 = acos( a1 ) * 180.0 / M_PI;
            a2 = acos( a2 ) * 180.0 / M_PI;

            double d01, d12, d20;
            d01 = dist_squared( m_TVec[t]->m_N0->m_Pnt, m_TVec[t]->m_N1->m_Pnt );
            d12 = dist_squared( m_TVec[t]->m_N1->m_Pnt, m_TVec[t]->m_N2->m_Pnt );
            d20 = dist_squared( m_TVec[t]->m_N2->m_Pnt, m_TVec[t]->m_N0->m_Pnt );

            if ( a0 < minTriAng && d12 / ( d20 + d01 ) < minAspectRatio )
            {
                if ( delFlag )
                {
                    MoveNode( m_TVec[t]->m_N1, m_TVec[t]->m_N2 );
                }
                else
                {
                    m_TVec[t]->m_InvalidFlag = true;
                }
            }
            else if ( a1 < minTriAng && d20 / ( d01 + d12 ) < minAspectRatio )
            {
                if ( delFlag )
                {
                    MoveNode( m_TVec[t]->m_N2, m_TVec[t]->m_N0 );
                }
                else
                {
                    m_TVec[t]->m_InvalidFlag = true;
                }
            }
            else if ( a2 < minTriAng && d01 / ( d12 + d20 ) < minAspectRatio )
            {
                if ( delFlag )
                {
                    MoveNode( m_TVec[t]->m_N0, m_TVec[t]->m_N1 );
                }
                else
                {
                    m_TVec[t]->m_InvalidFlag = true;
                }
            }
        }
    }
}

void TMesh::MoveNode( TNode* n0, TNode* n1 )
{
    if ( n0->m_IsectFlag && n1->m_IsectFlag )
    {
        vec3d p = ( n0->m_Pnt + n1->m_Pnt ) * 0.5;
        n0->m_Pnt = p;
        n1->m_Pnt = p;
    }
    else if ( n0->m_IsectFlag )
    {
        n1->m_Pnt = n0->m_Pnt;
    }
    else if ( n1->m_IsectFlag )
    {
        n0->m_Pnt = n1->m_Pnt;
    }
    else
    {
        vec3d p = ( n0->m_Pnt + n1->m_Pnt ) * 0.5;
        n0->m_Pnt = p;
        n1->m_Pnt = p;
    }
}

void TMesh::FindEdge( TNode* node, TTri* tri0, TTri* tri1 )
{
    TNode* t0n0;
    TNode* t0n1;
    TNode* t1n0;
    TNode* t1n1;

    t0n0 = t0n1 = t1n0 = t1n1 = nullptr;

    if ( tri0->m_N0 == node )
    {
        t0n0 = tri0->m_N1;
        t0n1 = tri0->m_N2;
    }
    else if ( tri0->m_N1 == node )
    {
        t0n0 = tri0->m_N0;
        t0n1 = tri0->m_N2;
    }
    else if ( tri0->m_N2 == node )
    {
        t0n0 = tri0->m_N0;
        t0n1 = tri0->m_N1;
    }
    if ( tri1->m_N0 == node )
    {
        t1n0 = tri1->m_N1;
        t1n1 = tri1->m_N2;
    }
    else if ( tri1->m_N1 == node )
    {
        t1n0 = tri1->m_N0;
        t1n1 = tri1->m_N2;
    }
    else if ( tri1->m_N2 == node )
    {
        t1n0 = tri1->m_N0;
        t1n1 = tri1->m_N1;
    }

    if ( t0n0 == t1n0 || t0n0 == t1n1 )
    {
        AddEdge( tri0, tri1, node, t0n0 );
    }
    else if ( t0n1 == t1n0 || t0n1 == t1n1 )
    {
        AddEdge( tri0, tri1, node, t0n1 );
    }
}

void TMesh::AddEdge( TTri* tri0, TTri* tri1, TNode* node0, TNode* node1 )
{
    if ( tri0->m_E0 && ( tri0->m_E0->m_Tri0 == tri1 || tri0->m_E0->m_Tri1 == tri1 ) )   // Check If Edge Already There
    {
        return;
    }

    if ( tri0->m_E1 && ( tri0->m_E1->m_Tri0 == tri1 || tri0->m_E1->m_Tri1 == tri1 ) )
    {
        return;
    }

    if ( tri0->m_E2 && ( tri0->m_E2->m_Tri0 == tri1 || tri0->m_E2->m_Tri1 == tri1 ) )
    {
        return;
    }

    //==== Create Edge ====//
    TEdge* edge = NewEdge();

    edge->m_N0 = node0;
    edge->m_N1 = node1;
    edge->m_Tri0 = tri0;
    edge->m_Tri1 = tri1;

    if ( !tri0->m_E0 )
    {
        tri0->m_E0 = edge;
    }
    else if ( !tri0->m_E1 )
    {
        tri0->m_E1 = edge;
    }
    else if ( !tri0->m_E2 )
    {
        tri0->m_E2 = edge;
    }

    if ( !tri1->m_E0 )
    {
        tri1->m_E0 = edge;
    }
    else if ( !tri1->m_E1 )
    {
        tri1->m_E1 = edge;
    }
    else if ( !tri1->m_E2 )
    {
        tri1->m_E2 = edge;
    }

    if ( node0 )
    {
        node0->m_EdgeVec.push_back( edge );
    }
    if ( node1 )
    {
        node1->m_EdgeVec.push_back( edge );
    }

    m_EVec.push_back( edge );

}

void TMesh::SwapEdge( TEdge* edge )
{
    TTri *t0 = edge->m_Tri0;
    TTri *t1 = edge->m_Tri1;

    if ( !t0 || !t1 )
    {
        return;
    }

    TNode *n0, *n1, *n2, *n3;
    n0 = edge->m_N0;
    n2 = edge->m_N1;

    n1 = t0->GetOtherNode( n0, n2 );
    n3 = t1->GetOtherNode( n0, n2 );

    TEdge *e0, *e1, *e2, *e3;

    e0 = t0->EdgeOpposite( n0 );
    e1 = t0->EdgeOpposite( n2 );
    e2 = t1->EdgeOpposite( n0 );
    e3 = t1->EdgeOpposite( n2 );

    edge->m_N0 = n1;
    edge->m_N1 = n3;

    if ( t0->CorrectOrder( n0, n2 ) )
    {
        t0->m_N0 = n0;
        t0->m_N1 = n3;
        t0->m_N2 = n1;
    }
    else
    {
        t0->m_N0 = n0;
        t0->m_N1 = n1;
        t0->m_N2 = n3;
    }

    if ( t1->CorrectOrder( n0, n2 ) )
    {
        t1->m_N0 = n1;
        t1->m_N1 = n2;
        t1->m_N2 = n3;
    }
    else
    {
        t1->m_N0 = n1;
        t1->m_N1 = n3;
        t1->m_N2 = n2;
    }

    t0->m_E0 = edge;
    t0->m_E1 = e1;
    t0->m_E2 = e3;

    t1->m_E0 = edge;
    t1->m_E1 = e0;
    t1->m_E2 = e2;

    if ( e0 )
    {
        e0->ReplaceTri( t0, t1 );
    }
    if ( e3 )
    {
        e3->ReplaceTri( t1, t0 );
    }

    vector_remove_val( n0->m_TriVec, t1 );
    vector_remove_val( n2->m_TriVec, t0 );
    n1->m_TriVec.push_back( t1 );
    n3->m_TriVec.push_back( t0 );
}

void TMesh::BuildMergeMaps()
{
    BuildNodeMaps();
    BuildEdgeMaps();
}

void TMesh::BuildEdgeMaps()
{
    // Build maps between shared edges using node maps
    // Make sure BuildNodeMaps has already been called before calling this method

    // Build Perimeter Edges of Each Tri and push back tri onto master nodes
    for ( int t = 0 ; t < ( int )m_TVec.size(); t++ )
    {
        m_TVec[t]->BuildPermEdges();
        m_NSMMap[m_TVec[t]->m_N0]->m_TriVec.push_back( m_TVec[t] );
        m_NSMMap[m_TVec[t]->m_N1]->m_TriVec.push_back( m_TVec[t] );
        m_NSMMap[m_TVec[t]->m_N2]->m_TriVec.push_back( m_TVec[t] );
    }

    // Loop through triangles sharing nodes to find alias edges
    unordered_map< TNode*, list<TNode*> >::iterator mit; // map iterator

    for ( mit = m_NAMap.begin(); mit != m_NAMap.end() ; ++mit ) // Loop over all master nodes
    {
        TNode* n = mit->first;
        for ( int t = 0 ; t < ( int )n->m_TriVec.size() ; t++ ) // Loop over triangles sharing the master node
        {
            TTri* tri1 = n->m_TriVec[t];

            for ( int pei = 0 ; pei < 3 ; pei++ ) // Loop over the perimeter edges of first triangle
            {
                TEdge* e1 = tri1->m_PEArr[pei];
                if ( m_ESMMap.find( e1 ) == m_ESMMap.end() // only continue if this edge isn't already a master
                        && ( m_NSMMap[e1->m_N0] == n || m_NSMMap[e1->m_N1] == n ) ) // only continue if this edge contains to common node
                {

                    for ( int t2 = t + 1 ; t2 < ( int )n->m_TriVec.size(); t2++ ) // Loop over the next triangle in list sharing the master node
                    {
                        TTri* tri2 = n->m_TriVec[t2];

                        for ( int pei2 = 0 ; pei2 < 3; pei2++ ) // Loop over the next triangle's perimeter edges
                        {
                            TEdge* e2 = tri2->m_PEArr[pei2];
                            if ( ( m_NSMMap[e1->m_N0] == m_NSMMap[e2->m_N0] && m_NSMMap[e1->m_N1] == m_NSMMap[e2->m_N1] ) ||
                                    ( m_NSMMap[e1->m_N1] == m_NSMMap[e2->m_N0] && m_NSMMap[e1->m_N0] == m_NSMMap[e2->m_N1] ) )
                            {
                                m_ESMMap[e2] = e1;
                                m_EAMap[e1].push_back( e2 );
                            }
                        }
                    }

                    m_ESMMap[e1] = e1; // Set first edge to be its own master
                }
            }
        }
    }

    // Brute Force Check
//  vector<TEdge*> edges;
//  for (int t = 0 ; t < (int) m_TVec.size(); t++ )
//  {
//      for ( int pi = 0; pi < 3 ; pi++)
//          edges.push_back( m_TVec[t]->m_PEArr[pi] );
//  }
//
//  for ( int ei = 0 ; ei < (int) edges.size(); ei++ )
//  {
//      TEdge* e1 = edges[ei];
//
//      if ( m_ESMMap.find(e1) == m_ESMMap.end() ) // continue if edge doesn't already have master
//      {
//          for ( int ei2 = ei+1 ; ei2 < (int)edges.size(); ei2++)
//          {
//              TEdge* e2 = edges[ei2];
//              if ( e1 != e2 )
//              {
//                  if ( ( m_NSMMap[e1->m_N0] == m_NSMMap[e2->m_N0] && m_NSMMap[e1->m_N1] == m_NSMMap[e2->m_N1] ) ||
//                       ( m_NSMMap[e1->m_N1] == m_NSMMap[e2->m_N0] && m_NSMMap[e1->m_N0] == m_NSMMap[e2->m_N1] ) )
//                  {
//                      m_ESMMap[e2] = e1;
//                      m_EAMap[e1].push_back(e2);
//                  }
//              }
//          }
//          m_ESMMap[e1] = e1;
//      }
//
//  }
}

void TMesh::BuildNodeMaps()
{
    // This method builds the map between a node and its aliases and a map between
    // each node to its master node

    int n;

    // Squared distance.
    double tol = 1.0e-9 * m_ModelLen;
    tol = tol * tol;

    //==== Build Map ====//
    PntNodeCloud pnCloud;
    pnCloud.ReserveMorePntNodes( m_NVec.size() );

    for ( n = 0 ; n < ( int )m_NVec.size() ; n++ )
    {
        pnCloud.AddPntNode( m_NVec[n]->m_Pnt );
    }

    //==== Use NanoFlann to Find Close Points and Group ====//
    IndexPntNodes( pnCloud, tol );

    for ( n = 0 ; n < ( int )m_NVec.size() ; n++ )
    {
        if ( pnCloud.UsedNode( n ) ) // This point is a NanoFlann master.
        {
            // Set n to be its own master
            m_NSMMap[ m_NVec[n] ] = m_NVec[n];

            // Add n to its own set of aliases
            m_NAMap[ m_NVec[n] ].push_front( m_NVec[n] );
        }
    }

    for ( int islave = 0 ; islave < ( int )m_NVec.size() ; islave++ )
    {
        if ( !(pnCloud.UsedNode( islave )) ) // This point is a NanoFlann slave.
        {
            int imaster = pnCloud.GetNodeBaseIndex( islave );
            m_NAMap[m_NVec[imaster]].push_back( m_NVec[islave] ); // Add node islave to imaster's list of aliases
            m_NSMMap[m_NVec[islave]] = m_NVec[imaster]; // Set islave's master to be imaster
        }
    }
}

void TMesh::DeleteDupNodes()
{
    // Build Merge Maps should have been called before this method is called
    // After this method is called Build Merge Maps will need to be called before this
    // method can be called again

    if ( m_NAMap.size() == 0 || m_NSMMap.size() == 0 )
    {
        return;
    }

    int t;
    unordered_map< TNode*, list< TNode* > >::iterator mit;
    list< TNode* >::iterator lit;

    //==== Go Thru All Tri And Set All Nodes to their Master ====//
    for ( t = 0 ; t < (int)m_TVec.size(); t++ )
    {
        m_TVec[t]->m_N0 = m_NSMMap[m_TVec[t]->m_N0];
        m_TVec[t]->m_N1 = m_NSMMap[m_TVec[t]->m_N1];
        m_TVec[t]->m_N2 = m_NSMMap[m_TVec[t]->m_N2];
    }

    //==== Nuke Degenerate Tris ====//
    vector< TTri* > tempTVec;
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        if ( m_TVec[t]->m_N0 != m_TVec[t]->m_N1 &&
                m_TVec[t]->m_N0 != m_TVec[t]->m_N2 &&
                m_TVec[t]->m_N1 != m_TVec[t]->m_N2 )
        {
            tempTVec.push_back( m_TVec[t] );
        }
        else
        {
            delete m_TVec[t];
        }
    }
    m_TVec = tempTVec;

    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        m_TVec[t]->m_N0->m_TriVec.push_back( m_TVec[t] );
        m_TVec[t]->m_N1->m_TriVec.push_back( m_TVec[t] );
        m_TVec[t]->m_N2->m_TriVec.push_back( m_TVec[t] );
    }

    //==== Nuke Redundant Nodes And Update NVec ====//
    m_NVec.clear();
    for ( mit = m_NAMap.begin() ; mit != m_NAMap.end() ; ++mit )
    {
        TNode* nk = mit->first;
        list< TNode* >& dnodes =  mit->second;

        for ( lit = ++dnodes.begin() ; lit != dnodes.end() ; ++lit ) // Start at second element since first is the master node itself
        {
            delete *lit;
        }

        nk->m_TriVec.clear();
        m_NVec.push_back( nk );
    }

    // Clear out Node and Edge maps since they are now useless
    m_NAMap.clear();
    m_NSMMap.clear();
    m_EAMap.clear();
    m_ESMMap.clear();

}

// The master of a node indexed by its m_ID, or the node itself when it is not one of nodes.
static TNode* MasterNode( TNode* nd, const vector < TNode* > & nodes, const vector < TNode* > & master )
{
    int id = nd->m_ID;
    if ( id >= 0 && id < ( int )nodes.size() && nodes[id] == nd )
    {
        return master[id];
    }
    return nd;
}

// Merge coincident nodes, as BuildNodeMaps and DeleteDupNodes do, by each node's index: tris take their
// nodes' masters, tris left degenerate are deleted, and the masters, in order, become the nodes.
void TMesh::MatchNodes()
{
    int nnode = ( int )m_NVec.size();
    if ( nnode == 0 )
    {
        return;
    }

    vector < vec3d > pnts( nnode );
    for ( int n = 0 ; n < nnode ; n++ )
    {
        pnts[n] = m_NVec[n]->m_Pnt;
    }
    double tol = 1.0e-9 * m_ModelLen;
    // Cells sixteen tolerances wide: the nodes lie much farther apart, so few searches cross a wall.
    CoincidentPntGroups groups;
    GroupCoincidentPnts( pnts, tol, 16.0 * tol, groups );

    // Each node's master, found through its index, held in m_ID meanwhile.
    vector < int > saved_id( nnode );
    for ( int n = 0 ; n < nnode ; n++ )
    {
        saved_id[n] = m_NVec[n]->m_ID;
        m_NVec[n]->m_ID = n;
    }
    vector < TNode* > master( nnode );
    for ( int n = 0 ; n < nnode ; n++ )
    {
        master[n] = m_NVec[ groups.m_Base[n] ];
    }

    vector< TTri* > tempTVec;
    tempTVec.reserve( m_TVec.size() );
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];
        tri->m_N0 = MasterNode( tri->m_N0, m_NVec, master );
        tri->m_N1 = MasterNode( tri->m_N1, m_NVec, master );
        tri->m_N2 = MasterNode( tri->m_N2, m_NVec, master );
        if ( tri->m_N0 != tri->m_N1 && tri->m_N0 != tri->m_N2 && tri->m_N1 != tri->m_N2 )
        {
            tempTVec.push_back( tri );
        }
        else
        {
            delete tri;
        }
    }
    m_TVec = tempTVec;

    vector < TNode* > keep;
    keep.reserve( nnode );
    for ( int n = 0 ; n < nnode ; n++ )
    {
        TNode* nd = m_NVec[n];
        nd->m_ID = saved_id[n];
        if ( master[n] == nd )
        {
            nd->m_TriVec.clear();
            keep.push_back( nd );
        }
        else
        {
            delete nd;
        }
    }
    m_NVec = keep;

    m_NAMap.clear();
    m_NSMMap.clear();
    m_EAMap.clear();
    m_ESMMap.clear();
}

void TMesh::CheckQualitySwapEdges()
{
    // Make vector copy of list so edges can be removed from list without invalidating active list iterator.
    vector< TEdge* > eVec( m_EVec.begin(), m_EVec.end() );

    for ( int i = 0; i < eVec.size(); i++ )
    {
        TEdge *e = eVec[ i ];

        if ( e->m_Tri0 && e->m_Tri1 )
        {
            TTri *t0 = e->m_Tri0;
            TTri *t1 = e->m_Tri1;

            if ( t0->m_iQuad == t1->m_iQuad &&
                 t0->m_Tags == t1->m_Tags )
            {
                TNode* n0 = e->m_N0;
                TNode* n1 = e->m_N1;

                TNode* na = t0->GetOtherNode( n0, n1 );
                TNode* nb = t1->GetOtherNode( n0, n1 );

                double qa = t0->ComputeTriQual();
                double qb = t1->ComputeTriQual();
                double qc = TTri::ComputeTriQual( n0, nb, na );
                double qd = TTri::ComputeTriQual( n1, na, nb );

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
}

void TMesh::SwapEdges( double ang )
{
    int t, ot;

    //==== Remove Really Thin Triangles ====//
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {

        double a0, a1, a2;
        m_TVec[t]->ComputeCosAngles( &a0, &a1, &a2 );

        a0 = acos( a0 ) * 180.0 / M_PI;
        a1 = acos( a1 ) * 180.0 / M_PI;
        a2 = acos( a2 ) * 180.0 / M_PI;

        TEdge* edge = 0;
        if ( a0 > ang )
        {
            edge = NewEdge();
            edge->m_N0 = m_TVec[t]->m_N1;
            edge->m_N1 = m_TVec[t]->m_N2;
        }
        else if ( a1 > ang  )
        {
            edge = NewEdge();
            edge->m_N0 = m_TVec[t]->m_N0;
            edge->m_N1 = m_TVec[t]->m_N2;
        }
        else if ( a2 > ang  )
        {
            edge = NewEdge();
            edge->m_N0 = m_TVec[t]->m_N0;
            edge->m_N1 = m_TVec[t]->m_N1;
        }

        if ( edge )
        {
            edge->m_Tri0 = m_TVec[t];
            edge->m_Tri1 = 0;

            //==== Find Other Tri ====//
            for ( ot = 0 ; ot < ( int )edge->m_N0->m_TriVec.size() ; ot++ )
            {
                TTri* tri = edge->m_N0->m_TriVec[ot];
                if ( tri != edge->m_Tri0 )
                {
                    int match = 0;
                    if      ( tri->m_N0 == edge->m_N0 )
                    {
                        match++;
                    }
                    else if ( tri->m_N1 == edge->m_N0 )
                    {
                        match++;
                    }
                    else if ( tri->m_N2 == edge->m_N0 )
                    {
                        match++;
                    }
                    if      ( tri->m_N0 == edge->m_N1 )
                    {
                        match++;
                    }
                    else if ( tri->m_N1 == edge->m_N1 )
                    {
                        match++;
                    }
                    else if ( tri->m_N2 == edge->m_N1 )
                    {
                        match++;
                    }

                    if ( match == 2 )
                    {
                        edge->m_Tri1 = tri;
                    }
                }
                if ( edge->m_Tri1 )
                {
                    break;
                }
            }
            //==== Swap It ====//
            if ( edge->m_Tri1 )
            {
                SwapEdge( edge );

                // SwapEdge wires the new edge into the triangles' edge pointers.
                // Give the mesh ownership so it is freed with the rest of m_EVec.
                m_EVec.push_back( edge );
            }
            else
            {
                DestroyEdge( edge );
            }
        }
    }
}


void TMesh::CheckValid( FILE* fid )
{
    int t;

    BuildEdges();

    //==== Check If All Tris Have 3 Edges ====//
    vector< TTri* > ivTriVec;
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        if ( !m_TVec[t]->m_E0 || !m_TVec[t]->m_E1 || !m_TVec[t]->m_E2 )
        {
            m_TVec[t]->m_InvalidFlag = true;
            ivTriVec.push_back( m_TVec[t] );
        }
    }

    /**************************
        for ( it = 0 ; it < ivTriVec.size() ; it++ )
        {

            TTri* t0 = findTriPnts( ivTriVec[it], ivTriVec[it]->n0,  ivTriVec[it]->n1 );
            TTri* t1 = findTriPnts( ivTriVec[it], ivTriVec[it]->n1,  ivTriVec[it]->n2 );
            TTri* t2 = findTriPnts( ivTriVec[it], ivTriVec[it]->n2,  ivTriVec[it]->n0 );

            printf( "Invalid Tri: %d \n", ivTriVec[it] );
            printf( "   Tris: %d %d %d\n", t0, t1, t2 );
            printf( "   Edges: %d %d %d\n", ivTriVec[it]->e0, ivTriVec[it]->e1, ivTriVec[it]->e2 );
            printf( "   Nodes: %d %d %d\n", ivTriVec[it]->n0, ivTriVec[it]->n1, ivTriVec[it]->n2 );
        }
    **************************/

    if ( fid )
    {
        if ( ivTriVec.size() == 0 )
        {
            fprintf( fid, "Mesh IS WaterTight\n" );
        }
        else
        {
            fprintf( fid, "There are %d Invalid Triangles\n", ( int )ivTriVec.size() );
        }
    }

}


void TMesh::MeshStats( double* minEdgeLen, double* minTriAng, double* maxTriAng )
{
    int t;
    double d, a0, a1, a2;

    double minLenSq = 1.0e06;
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        d = dist_squared( m_TVec[t]->m_N0->m_Pnt, m_TVec[t]->m_N1->m_Pnt );
        if ( d < minLenSq )
        {
            minLenSq = d;
        }

        d = dist_squared( m_TVec[t]->m_N1->m_Pnt, m_TVec[t]->m_N2->m_Pnt );
        if ( d < minLenSq )
        {
            minLenSq = d;
        }

        d = dist_squared( m_TVec[t]->m_N2->m_Pnt, m_TVec[t]->m_N0->m_Pnt );
        if ( d < minLenSq )
        {
            minLenSq = d;
        }
    }
    *minEdgeLen = sqrt( minLenSq );

//  printf("Mesh Stats:\n");
//  printf("  Num Tris = %d\n", tVec.size() );
//  printf("  Min Edge Length = %f\n", *minEdgeLen );

    int minTri = 0;
    int maxTri = 0;
    double minAng = 1.0e06;
    double maxAng = -1.0e06;
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        m_TVec[t]->ComputeCosAngles( &a0, &a1, &a2 );

        a0 = acos( a0 ) * 180.0 / M_PI;
        a1 = acos( a1 ) * 180.0 / M_PI;
        a2 = acos( a2 ) * 180.0 / M_PI;

        if ( a0 < minAng )
        {
            minAng = a0;
            minTri = t;
        }
        if ( a0 > maxAng )
        {
            maxAng = a0;
            maxTri = t;
        }
        if ( a1 < minAng )
        {
            minAng = a1;
            minTri = t;
        }
        if ( a1 > maxAng )
        {
            maxAng = a1;
            maxTri = t;
        }
        if ( a2 < minAng )
        {
            minAng = a2;
            minTri = t;
        }
        if ( a2 > maxAng )
        {
            maxAng = a2;
            maxTri = t;
        }

    }

    *minTriAng = minAng;
    *maxTriAng = maxAng;

//  printf("  Min Angle = %f\n", minAng);
//  printf("  Max Angle = %f\n", maxAng);
}

TTri* TMesh::FindTriNodes( TTri* ignoreTri, TNode* n0, TNode* n1 )
{
    int t;
    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        if ( m_TVec[t] != ignoreTri )
        {
            if ( m_TVec[t]->m_N0 == n0 && m_TVec[t]->m_N1 == n1 )
            {
                return m_TVec[t];
            }
            if ( m_TVec[t]->m_N1 == n0 && m_TVec[t]->m_N0 == n1 )
            {
                return m_TVec[t];
            }
            if ( m_TVec[t]->m_N1 == n0 && m_TVec[t]->m_N2 == n1 )
            {
                return m_TVec[t];
            }
            if ( m_TVec[t]->m_N2 == n0 && m_TVec[t]->m_N1 == n1 )
            {
                return m_TVec[t];
            }
            if ( m_TVec[t]->m_N2 == n0 && m_TVec[t]->m_N0 == n1 )
            {
                return m_TVec[t];
            }
            if ( m_TVec[t]->m_N0 == n0 && m_TVec[t]->m_N2 == n1 )
            {
                return m_TVec[t];
            }
        }
    }
    return 0;
}

TTri* TMesh::FindTriPnts( TTri* ignoreTri, TNode* n0, TNode* n1 )
{
    int t;
    double tol = 0.0000001;
    vec3d p0 = n0->m_Pnt;
    vec3d p1 = n1->m_Pnt;

    for ( t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        if ( m_TVec[t] != ignoreTri )
        {
            vec3d pA = m_TVec[t]->m_N0->m_Pnt;
            vec3d pB = m_TVec[t]->m_N1->m_Pnt;
            vec3d pC = m_TVec[t]->m_N2->m_Pnt;

            if ( dist_squared( p0, pA ) < tol &&   dist_squared( p1, pB ) < tol )
            {
                return m_TVec[t];
            }
            if ( dist_squared( p0, pB ) < tol &&   dist_squared( p1, pA ) < tol )
            {
                return m_TVec[t];
            }
            if ( dist_squared( p0, pB ) < tol &&   dist_squared( p1, pC ) < tol )
            {
                return m_TVec[t];
            }
            if ( dist_squared( p0, pC ) < tol &&   dist_squared( p1, pB ) < tol )
            {
                return m_TVec[t];
            }
            if ( dist_squared( p0, pC ) < tol &&   dist_squared( p1, pA ) < tol )
            {
                return m_TVec[t];
            }
            if ( dist_squared( p0, pA ) < tol &&   dist_squared( p1, pC ) < tol )
            {
                return m_TVec[t];
            }
        }
    }
    return 0;
}

vec3d TMesh::ProjectOnISectPairs( vec3d & offPnt, vector< vec3d > & pairVec )
{
    int i;
    double t;
    double closeDist = 1e06;
    vec3d closePnt;

    for ( i = 0 ; i < ( int )pairVec.size() ; i += 2 )
    {
        vec3d pon;
        double d = pointSegDistSquared( offPnt, pairVec[i], pairVec[i + 1], t, pon );
        if ( d < closeDist )
        {
            closeDist = d;
            closePnt = pon;
        }

    }

    return closePnt;
}

double TMesh::Rand01()
{
    double val = ( double )rand() / ( double )RAND_MAX;
    return val;
}

void TMesh::StressTest()
{
    srand ( 2 );

    // Holds the model length the split tris' tolerances are relative to.
    TMesh tm;

    for ( int i = 0 ; i < 10000000 ; i++ )
    {
        if ( i % 10000 == 0 )
        {
            printf( "Stress Test Iter = %d\n", i );
        }
        TTri* t0 = new TTri( &tm );
        t0->m_N0   = new TNode();
        t0->m_N1   = new TNode();
        t0->m_N2   = new TNode();
        TTri* t1 = new TTri( &tm );
        t1->m_N0   = new TNode();
        t1->m_N1   = new TNode();
        t1->m_N2   = new TNode();

        t0->m_N0->m_Pnt = vec3d( Rand01(), Rand01(), Rand01() );
        t0->m_N1->m_Pnt = vec3d( Rand01(), Rand01(), Rand01() );
        t0->m_N2->m_Pnt = vec3d( Rand01(), Rand01(), Rand01() );
        t1->m_N0->m_Pnt = vec3d( Rand01(), Rand01(), Rand01() );
        t1->m_N1->m_Pnt = vec3d( Rand01(), Rand01(), Rand01() );
        t1->m_N2->m_Pnt = vec3d( Rand01(), Rand01(), Rand01() );

        vec3d e0;
        vec3d e1;
        int coplanarFlag = 0; // Must be initialized to 0 before use in tri_tri_intersection_test_3d
        int iflag = tri_tri_intersection_test_3d(
                        t0->m_N0->m_Pnt.v, t0->m_N1->m_Pnt.v, t0->m_N2->m_Pnt.v,
                        t1->m_N0->m_Pnt.v, t1->m_N1->m_Pnt.v, t1->m_N2->m_Pnt.v,
                        &coplanarFlag, e0.v, e1.v );

        if ( iflag && !coplanarFlag )
        {
            TISectEdge* ie0 = new TISectEdge();
            ie0->m_N0 = new TNode();
            ie0->m_N0->m_Pnt = e0;
            ie0->m_N1 = new TNode();
            ie0->m_N1->m_Pnt = e1;

            TISectEdge* ie1 = new TISectEdge();
            ie1->m_N0 = new TNode();
            ie1->m_N0->m_Pnt = e0;
            ie1->m_N1 = new TNode();
            ie1->m_N1->m_Pnt = e1;

            if ( dist( e0, e1 ) > 0.000001 )
            {
                t0->m_ISectEdgeVec.push_back( ie0 );
                t1->m_ISectEdgeVec.push_back( ie1 );
            }
        }
        t0->SplitTri( false );
        t1->SplitTri( false );

        delete t0->m_N0;
        delete t0->m_N1;
        delete t0->m_N2;
        delete t0;
        delete t1->m_N0;
        delete t1->m_N1;
        delete t1->m_N2;
        delete t1;

    }
}

void TMesh::MakeNodePntUW()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        if ( tri->m_SplitVec.size() )
        {
            for ( int st = 0 ; st < ( int )tri->m_SplitVec.size() ; st++ )
            {
                TTri* stri = tri->m_SplitVec[st];
                stri->m_N0->MakePntUW();
                stri->m_N1->MakePntUW();
                stri->m_N2->MakePntUW();
            }
        }
        else
        {
            tri->m_N0->MakePntUW();
            tri->m_N1->MakePntUW();
            tri->m_N2->MakePntUW();
        }

        for ( int e = 0 ; e < ( int )tri->m_ISectEdgeVec.size() ; e++ )
        {
            tri->m_ISectEdgeVec[e]->m_N0->MakePntUW();
            tri->m_ISectEdgeVec[e]->m_N1->MakePntUW();
        }
    }
}

void TMesh::MakeNodePntXYZ()
{
    for ( int t = 0 ; t < ( int )m_TVec.size() ; t++ )
    {
        TTri* tri = m_TVec[t];

        if ( tri->m_SplitVec.size() )
        {
            for ( int st = 0 ; st < ( int )tri->m_SplitVec.size() ; st++ )
            {
                TTri* stri = tri->m_SplitVec[st];
                stri->m_N0->MakePntXYZ();
                stri->m_N1->MakePntXYZ();
                stri->m_N2->MakePntXYZ();
            }
        }
        else
        {
            tri->m_N0->MakePntXYZ();
            tri->m_N1->MakePntXYZ();
            tri->m_N2->MakePntXYZ();
        }

        for ( int e = 0 ; e < ( int )tri->m_ISectEdgeVec.size() ; e++ )
        {
            tri->m_ISectEdgeVec[e]->m_N0->MakePntXYZ();
            tri->m_ISectEdgeVec[e]->m_N1->MakePntXYZ();
        }
    }
}

void TMesh::SplitAliasEdges( TTri* orig_tri, TEdge* isect_edge )
{
    // Check to see if either of the new nodes are on the existing perimeter edges,
    // and if so add an edge to alias edges' triangle that will cause a split to occur
    vector < vec3d > es(2);
    vector < vec3d > exyzs(2);

    es[0] = isect_edge->m_N0->GetUWPnt();
    es[1] = isect_edge->m_N1->GetUWPnt();
    exyzs[0] = isect_edge->m_N0->GetXYZPnt();
    exyzs[1] = isect_edge->m_N1->GetXYZPnt();

    if ( orig_tri->m_PEArr[0] != nullptr )
    {
        double edgeTol = 1.0e-5;

        vec3d * nn;
        TEdge * orig_e = nullptr;
        double t;
        for ( int pei = 0 ; pei < 3 ; pei++ )
        {
            nn = nullptr;
            orig_e = orig_tri->m_PEArr[pei];

            for( int ei = 0; ei < 2; ei++ )
            {

                if ( orig_tri->OnEdge( es[ei], orig_e, edgeTol, t ) == 1 )
                {
                    nn = &exyzs[ei];

                    if ( t > 0.0 && t < 1.0 )
                    {
                        // Get alias vector
                        TEdge *master = m_ESMMap[orig_e];
                        vector<TEdge *> a_edges = m_EAMap[master];

                        a_edges.push_back(master);
                        a_edges.erase(find(a_edges.begin(), a_edges.end(), orig_e));
                        // Get vector of tris
                        vector<TTri *> a_tris;
                        vector<TEdge *>::iterator vit; //vector iterator
                        for (vit = a_edges.begin(); vit != a_edges.end(); ++vit)
                        {
                            TEdge *e = *vit;
                            a_tris.push_back(e->GetParTri());
                        }

                        // Loop over each tri and split appropriate edge
                        for (int ti = 0; ti < (int) a_tris.size(); ti++)
                        {
                            // Compute UW of xyz point on alias triangle
                            TTri *ta = a_tris[ti]; // alias triangle
                            if (!ta)
                            {
                                printf("Warning: Edge is missing parent triangle\n");
                                continue;
                            }

                            TEdge *ea = a_edges[ti]; // alias edge

                            vec3d uwn;
                            if (m_NSMMap[orig_e->m_N0] == m_NSMMap[ea->m_N0]) // Make sure edges are aligned the same way for the parametric line parameter
                            {
                                uwn = point_on_line(ea->m_N0->GetUWPnt(), ea->m_N1->GetUWPnt(), t);
                            }
                            else
                            {
                                uwn = point_on_line(ea->m_N1->GetUWPnt(), ea->m_N0->GetUWPnt(), t);
                            }

                            // Create Fake Edge
                            TISectEdge *n_edge = new TISectEdge();
                            n_edge->m_N0 = new TNode();
                            n_edge->m_N1 = new TNode();
                            n_edge->SetParTri(ta);
                            n_edge->m_N0->SetUWPnt(uwn);
                            n_edge->m_N0->SetXYZPnt(*nn);
                            n_edge->m_N0->MakePntUW();
                            n_edge->m_N1->SetUWPnt(ea->m_N1->GetUWPnt());
                            n_edge->m_N1->SetXYZPnt(ea->m_N1->GetXYZPnt());
                            n_edge->m_N1->MakePntUW();
                            ta->m_ISectEdgeVec.push_back(n_edge);
                        }
                    }
                }
            }
        }
    }
}

void TMesh::RefreshTagMap( MeshTagTable &table )
{
    for ( int t = 0 ; t < ( int )m_TVec.size(); t ++ )
    {
        TTri* tri = m_TVec[t];

        for ( int st = 0; st < ( int )tri->m_SplitVec.size() ; st++ )
        {
            if ( !tri->m_SplitVec[st]->m_IgnoreTriFlag )
            {
                table.AddCombo( tri->m_SplitVec[st]->m_Tags );
            }
        }

        if ( !tri->m_IgnoreTriFlag )
        {
            table.AddCombo( tri->m_Tags );
        }
    }
}

vec3d TMesh::CompPnt( const vec3d & uw_pnt )
{
    // Search through uw pnts to figure out which quad the uw_pnt is in

    if ( m_UWPnts.size() == 0 || m_XYZPnts.size() == 0 )
    {
        return vec3d();
    }

    int start_u, start_v;

    FindIJ( uw_pnt, start_u, start_v );

    vec3d p0, p1, p2, p3;

    p0 = m_XYZPnts[start_u][start_v];
    p1 = m_XYZPnts[start_u + 1][start_v];
    p2 = m_XYZPnts[start_u + 1][start_v + 1];
    p3 = m_XYZPnts[start_u][start_v + 1];

    vector<double> weights;

    BilinearWeights( m_UWPnts[start_u][start_v], m_UWPnts[start_u + 1][start_v + 1], uw_pnt, weights );

    if ( weights.size() != 4 )
    {
        return vec3d();
    }

    return ( p0 * weights[0] + p1 * weights[1] + p2 * weights[2] + p3 * weights[3] );

}

void TMesh::FindIJ( const vec3d & uw_pnt, int &start_u, int &start_v )
{
    // Search through uw pnts to figure out which quad the uw_pnt is in
    start_u = start_v = 0;

    if ( m_UWPnts.size() == 0 )
    {
        return;
    }

    // Find Starting U pnt
    for ( int i = 0 ; i < ( int )m_UWPnts.size() - 1 ; i++ )
    {
        if ( uw_pnt.x() > m_UWPnts[i][0].x() )
        {
            start_u = i;
        }
        else
        {
            break;
        }
    }

    // Find Starting V pnt
    for ( int j = 0 ; j < ( int )m_UWPnts[start_u].size() - 1; j++ )
    {
        if ( uw_pnt.y() > m_UWPnts[start_u][j].y() )
        {
            start_v = j;
        }
        else
        {
            break;
        }
    }
}

