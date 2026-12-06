//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//******************************************************************************
//
//   Mesh Geometry Class
//
//
//   J.R. Gloudemans - 11/7/94
//   Sterling Software
//
//
//******************************************************************************

#ifndef TRI_TEST_H
#define TRI_TEST_H


#include "Vec3d.h"
#include "Matrix4d.h"
#include "BndBox.h"
#include "BlockPool.h"
#include "XmlUtil.h"
#include "MeshTagTable.h"
#include "ISectSnap.h"

#include <vector>               //jrg windows??
#include <algorithm>            //jrg windows??
#include <string>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <list>
#include <cstdio>

using std::vector;
using std::string;
using std::set;
using std::unordered_map;
using std::list;


#include "APIDefines.h"

//#ifndef DEBUG_TMESH
//#define DEBUG_TMESH
//#endif

//#ifndef COMPARE_TRIANGLE
//#define COMPARE_TRIANGLE
//#endif

class TEdge;
class TTri;
class TBndBox;
class NBndBox;
class TMesh;
class PGMesh;
struct TMeshFaceZone;

// Below this a triangle encloses nothing worth keeping.  Its area over the square of its
// longest edge, so the test does not depend on the model's size.  See TMesh::AddTri.
const double TRI_AREA_TOL = 1.0e-6;

// Whether the triangle encloses too little area to be kept, as AddTri judges it.
bool DegenerateTri( const vec3d &v0, const vec3d &v1, const vec3d &v2 );

struct dba_point
{
    double x, y;
};

struct dba_edge
{
    int a, b;
};

int dba_errlog( void* stream, const char* fmt, ...);

class MeshInfo
{
public:
    MeshInfo()
    {
        m_NumOpenMeshesMerged = m_NumOpenMeshedDeleted = m_NumDegenerateTriDeleted = 0;
    }

    int m_NumOpenMeshesMerged;
    int m_NumOpenMeshedDeleted;
    int m_NumDegenerateTriDeleted;
    vector < string > m_MergedMeshes;
    vector < string > m_DeletedMeshes;
};

class TetraMassProp
{
public:
    TetraMassProp( const string& id, double den, const vec3d& p0, const vec3d& p1, const vec3d& p2, const vec3d& p3 );
    TetraMassProp()         {
        m_Density = 0;
        m_Vol = 0;
        m_Mass = 0;

        m_Ixx = 0;
        m_Iyy = 0;
        m_Izz = 0;

        m_Ixy = 0;
        m_Ixz = 0;
        m_Iyz = 0;
    }
    ~TetraMassProp()        {}

    void SetDistributedMass( double massIn, const vec3d& cgIn, const double & IxxIn, const double & IyyIn, const double & IzzIn,
                                                               const double & IxyIn, const double & IxzIn, const double & IyzIn,
                                                               Matrix4d transMatIn );

    vec3d m_v0;
    vec3d m_v1;
    vec3d m_v2;
    vec3d m_v3;

    string m_CompId;
    string m_Name;

    vec3d m_CG;

    double m_Density;
    double m_Vol;
    double m_Mass;

    double m_Ixx;
    double m_Iyy;
    double m_Izz;

    double m_Ixy;
    double m_Ixz;
    double m_Iyz;
};



class TriShellMassProp
{
public:
    TriShellMassProp( const string& id, double mass_area_in, const vec3d& p0, const vec3d& p1, const vec3d& p2 );
    TriShellMassProp()     {
        m_MassArea = 0;
        m_TriArea = 0;
        m_Mass = 0;

        m_Ixx = 0;
        m_Iyy = 0;
        m_Izz = 0;

        m_Ixy = 0;
        m_Ixz = 0;
        m_Iyz = 0;
    }
    ~TriShellMassProp()     {}

    vec3d m_v0;
    vec3d m_v1;
    vec3d m_v2;

    vec3d m_CG;

    string m_CompId;

    double m_MassArea;
    double m_TriArea;
    double m_Mass;

    double m_Ixx;
    double m_Iyy;
    double m_Izz;

    double m_Ixy;
    double m_Ixz;
    double m_Iyz;
};

class TNode
{
public:
    /*
        TNode()         { static int cnt = 0;   cnt++;
                            printf("TNode Construct Cnt = %d \n", cnt); }
        ~TNode()        { static int cnt = 0;   cnt++;
                            printf("TNode Destruct Cnt = %d \n", cnt); }
    */
    TNode();
    virtual ~TNode();

    virtual void CopyFrom( const TNode* node);
    virtual void MakePntUW();
    virtual void MakePntXYZ();
    virtual void SetXYZFlag( bool flag )
    {
        m_XYZFlag = flag;
    }
    virtual bool GetXYZFlag() const
    {
        return m_XYZFlag;
    }
    virtual void SetCoordInfo( int flag )
    {
        m_CoordInfo = flag;
    }
    virtual int GetCoordInfo() const
    {
        return m_CoordInfo;
    }
    virtual vec3d GetXYZPnt();
    virtual vec3d GetUWPnt();
    virtual void SetXYZPnt( const vec3d & pnt );
    virtual void SetUWPnt( const vec3d & pnt );
    virtual bool OnBoundary();
    virtual vec3d CompNorm();

    vec3d m_Pnt;
    vec3d m_UWPnt;
    int m_ID;

    vector< TTri* > m_TriVec;               // For WaterTight Check
    vector< TEdge* > m_EdgeVec;         // For WaterTight Check

//  TNode* mapNode;

    int m_IsectFlag;

    enum { HAS_UNKNOWN = 0, HAS_XYZ = 1, HAS_UW = 2 };

protected:
    bool m_XYZFlag;
    int m_CoordInfo;
};

class TEdge
{
public:
    TEdge();
    TEdge( TNode* n0, TNode* n1, TTri* par_tri );
    virtual ~TEdge()        {}

    virtual void SetParTri( TTri* par_tri )
    {
        m_ParTri = par_tri;
    }
    virtual TTri* GetParTri() const
    {
        return m_ParTri;
    }

    virtual void SwapEdgeDirection();
    virtual void SortNodesByU();
    virtual TTri* GetOtherTri( TTri *t );

    virtual TTri* OtherTri( TTri* t );

    virtual bool UsesNode( TNode *n );

    virtual void ReplaceTri( TTri *told, TTri *tnew );

    virtual bool DuplicateEdge( TEdge * other );

    TNode* m_N0;
    TNode* m_N1;

    TTri* m_Tri0;                           // For WaterTight Check
    TTri* m_Tri1;

protected:
    TTri* m_ParTri; // Tri that edge is apart of

};

// Where an end of an intersection edge lies on the tri that holds the edge (own) and on the tri of
// the other mesh that made it (other), as ISectSnap locations: inside, on edge index (from node
// index to index + 1) or at node index.  Unknown where the intersection could not say exactly.
struct TISectEnd
{
    int m_OwnLoc;
    int m_OwnIndex;
    int m_OtherLoc;
    int m_OtherIndex;
    bool m_OntoEdge; // Renamed from inside the own tri onto its edge m_OwnIndex.
};

// An edge where a tri meets a tri of another mesh, and where its ends lie on both.
class TISectEdge : public TEdge
{
public:
    TISectEdge();

    TTri* m_OtherTri; // The other mesh's tri; set until DeterIntExt is done, while that mesh lives.
    TISectEnd m_End[2];
};



class TTri
{
public:
    TTri( TMesh* tmesh );
    virtual ~TTri();

    virtual bool CleanupEdgeVec();
    virtual void CopyFrom( const TTri* tri );
    // All but the nodes.
    virtual void CopyDataFrom( const TTri* tri );
    virtual bool SplitTri( bool dumpCase );              // Split Tri to Fit ISect Edges

    virtual void FlipTri();
    virtual void OrientTri( vector < int > & tri );
    virtual void OrientConnList( vector < vector < int > > & cl );
    virtual bool CompConnList( const vector < vector < int > > & cla, const vector < vector < int > > & clb );
    virtual void SortTri( vector < int > & tri );
    virtual void SortConnList( vector < vector < int > > & cl );

    virtual bool TriangulateSplit( int flattenAxis, const vector < vec3d > &ptvec, bool dumpCase );
    virtual bool TriangulateSplit_TRI( int flattenAxis, const vector < vec3d > &ptvec, bool dumpCase,
                                       vector < vector < int > > & connlist, const vector < vector < int > > & otherconnlist );
    virtual bool TriangulateSplit_DBA( int flattenAxis, const vector < vec3d > &ptvec, bool dumpCase,
                                       vector < vector < int > > & connlist, const vector < vector < int > > & otherconnlist );
    virtual vec3d ComputeCenter()
    {
        return ( m_N0->m_Pnt + m_N1->m_Pnt + m_N2->m_Pnt ) / 3.0;
    }
    virtual vec3d ComputeCenterUW()
    {
        return ( m_N0->m_UWPnt + m_N1->m_UWPnt + m_N2->m_UWPnt ) / 3.0;
    }
    virtual double ComputeArea()
    {
        return area( m_N0->m_Pnt, m_N1->m_Pnt, m_N2->m_Pnt );
    }
    virtual double ComputeYZArea()
    {
        vec3d t1, t2, t3;
        t1.set_xyz( 0.0, m_N0->m_Pnt.y(), m_N0->m_Pnt.z() );
        t2.set_xyz( 0.0, m_N1->m_Pnt.y(), m_N1->m_Pnt.z() );
        t3.set_xyz( 0.0, m_N2->m_Pnt.y(), m_N2->m_Pnt.z() );
        return area( t1, t2, t3 );
    }

    virtual TNode* GetTriNode( int i )
    {
        if ( i == -1 ) // Loop before the start to make iterating on edges easy.
            return m_N2;
        if ( i == 0 )
            return m_N0;
        if ( i == 1 )
            return m_N1;
        if ( i == 2 )
            return m_N2;
        if ( i == 3 ) // Loop back to start to make iterating on edges easy.
            return m_N0;
        return nullptr;
    }

    virtual void SetTriNode( int i, TNode * n )
    {
        if ( i == 0 )
            m_N0 = n;
        if ( i == 1 )
            m_N1 = n;
        if ( i == 2 )
            m_N2 = n;
    }

    static double ComputeTriQual( TNode* n0, TNode* n1, TNode* n2 );
    virtual double ComputeTriQual();

    static void ComputeCosAngles( TNode* n0, TNode* n1, TNode* n2, double* ang0, double* ang1, double* ang2 );
    virtual void ComputeCosAngles( double* ang0, double* ang1, double* ang2 );

    virtual void SplitEdges( TNode* n01, TNode* n12, TNode* n20 );

    virtual vec3d CompNorm();
    virtual bool MergeSharedEdges( TTri* t );
    virtual bool MatchMergeEdge( TNode* n0, TNode* n1, TNode* nA, TNode* nB, double tol );

    virtual bool ShareEdge( TTri* t );
    virtual bool MatchEdge( TNode* n0, TNode* n1, TNode* nA, TNode* nB, double tol );

    virtual bool CheckEdge( TNode* n0, TNode* n1 );

    virtual void RemoveDuplicateEdges();

    virtual TMesh* GetTMeshPtr()
    {
        return m_TMesh;
    }

    virtual void BuildPermEdges();

    virtual bool InTri( const vec3d & p );
    virtual int OnEdge( const vec3d & p, TEdge* e, double onEdgeTol, double &t );
    virtual vec3d CompPnt( const vec3d & uw_pnt );
    virtual vec3d CompUW( const vec3d & pnt );

    virtual int WakeEdge();
    virtual TEdge* QuadEdge();

    virtual TEdge* EdgeOpposite( TNode* n );

    virtual TNode* GetOtherNode( TNode* a, TNode* b );

    virtual bool CorrectOrder( TNode* n0, TNode* n1 );

    virtual bool OnBoundary( TNode* n );

    TNode* m_N0;
    TNode* m_N1;
    TNode* m_N2;

    vec3d m_Norm;

    vector< TISectEdge* > m_ISectEdgeVec;   // List of Intersection Edges
    vector< TTri* > m_SplitVec;             // List of split tris
    vector< TNode* > m_NVec;                // Nodes for split tris
    vector< TEdge* > m_EVec;                // Edges for split tris
    TEdge* m_PEArr[3];                          // Perimeter Edge Array

    bool m_IgnoreTriFlag;
    vector< bool > m_insideSurf;
    string m_GeomID;  // Used by slice triangles for later use by Wave Drag and Mass Properties.
    vector<int> m_Tags;
    double m_Density;
    bool m_InvalidFlag;
    bool m_ContactFlag; // Touches another tri where the intersection left no edge.
    unsigned char m_AlongISectMask; // Of a split tri: bit e set when its edge e lies along an intersection edge.
    int m_iQuad;
    int m_ID;
    int m_jref;
    int m_kref;
    int m_FanID; // Collapsed-quad fan this tri belongs to; -1 if its quad did not collapse.

    TEdge* m_E0;
    TEdge* m_E1;
    TEdge* m_E2;

protected:
    TMesh* m_TMesh;

private:

    virtual int DupEdge( TEdge* e0, TEdge* e1, double tol );

};

// A tri's first corner and its box, read once for the splitting of an octree.
struct TBoxTri
{
    vec3d m_P0;
    BndBox m_Box;
};

class TBndBox
{
public:
    TBndBox();
    virtual ~TBndBox();

    virtual void Reset();

    void SplitBox();
    // As SplitBox, with data holding each of m_TriVec's tris in order.
    void SplitBox( vector < TBoxTri > & data );
    void AddTri( TTri* t );
    virtual void Intersect( TBndBox* iBox, double tol, double snapTol, bool UWFlag = false, bool checkSharedEdges = false );
    virtual void RayCast( const vec3d & orig, const vec3d & dir, double len, vector<double> & tParmVec, vector <TTri*> & triVec ) const;
    virtual void FindTrisNear( const vec3d & pnt, double tol, vector < TTri* > & triVec ) const;

    virtual bool CheckIntersect( TBndBox* iBox );
    virtual double MinDistance( TBndBox* iBox, double curr_min_dist, vec3d &p1, vec3d &p2 );

    virtual bool CheckIntersect( const vec3d &org, const vec3d &norm );
    virtual double MinDistance( const vec3d &org, const vec3d &norm, double curr_min_dist, vec3d &p1, vec3d &p2 );
    virtual double MaxDistance( const vec3d &org, const vec3d &norm, double curr_max_dist, vec3d &p1, vec3d &p2 );
    virtual double MaxDistanceRay( const vec3d &org, const vec3d &norm, double curr_max_dist, vec3d &p1, vec3d &p2 );
    virtual double MinDistanceRay( const vec3d &org, const vec3d &norm, double curr_min_dist, vec3d &p1, vec3d &p2 );

    virtual double MinDistancePt( const vec3d &org, double curr_min_dist, vec3d &p1, vec3d &p2 );

    virtual double MaxMinDistancePt( TBndBox* other_tbox, double curr_maximin, vec3d &p0, vec3d &p1 );

    virtual double MinAngle( const vec3d &org, const vec3d &norm, const vec3d& ptaxis, const vec3d& axis, double curr_min_angle, int ccw, vec3d &p1, vec3d &p2 );
    // len: the model length the degenerate-triangle tolerance is relative to.
    virtual double MinAngleTri( const vec3d &norm, const vec3d &v0, const vec3d &v1, const vec3d &v2, const vec3d &ptaxis, const vec3d &axis, double curr_min_angle, int ccw, vec3d &p1, vec3d &p2, double len );

    BndBox m_Box;
    vector< TTri* > m_TriVec;

    TBndBox* m_SBoxVec[8];      // Split Bnd Boxes
};

class Geom;

class TMesh
{
public:
    TMesh();
    virtual void Init();
    virtual ~TMesh();
    virtual void Wype();
    void ClearData();

    void copy( TMesh* m );

    // The same, placed by a matrix as it is copied.
    void copyPlaced( TMesh* m, const Matrix4d &mat, bool flipnormal );

    void copyFewerNodes( TMesh* m );
    void CopyFlatten( TMesh* m );
    void FlattenInPlace();
    bool CheckEmpty();          // True if CopyFlatten would produce no tris (every tri, or all of its split tris, is ignored).  Breaks out on the first kept tri.
    void UndoMeshIntersect();   // Restore the mesh to its pre-MeshIntersect() state: clear isect edges, ignore flags, split tris, and inside-surf classification.
    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual void DecodeXml( xmlNodePtr & node );
    virtual xmlNodePtr EncodeVertices( xmlNodePtr & node );
    virtual void DecodeVertices( xmlNodePtr & node );
    virtual void DecodeTriList( xmlNodePtr & node, int num_tris );
    virtual xmlNodePtr EncodeTagList( xmlNodePtr & node );
    virtual void DecodeTagList( xmlNodePtr & node );
    virtual xmlNodePtr EncodeQuads( xmlNodePtr & node );
    virtual void DecodeQuads( xmlNodePtr & node );

    void LoadGeomAttributes( const Geom* geomPtr );
    int  RemoveDegenerate();
    void RemoveIsectEdges();
    // tm must live until this mesh's Split() and DeterIntExt() are done: the intersection edges point at
    // tm's tris until DeterIntExt() clears them.
    // wideSnap names the ends by the features within twenty split tolerances rather than one.
    void Intersect( TMesh* tm, bool UWFlag = false, bool checkSharedEdges = false, bool wideSnap = false );
    bool CheckIntersect( TMesh* tm );
    double MinDistance( TMesh* tm, double curr_min_dist, vec3d &p1, vec3d &p2 );
    bool CheckIntersect( const vec3d &org, const vec3d &norm );
    double MinDistance( const vec3d &org, const vec3d &norm, double curr_min_dist, vec3d &p1, vec3d &p2 );
    double MaxDistance( const vec3d &org, const vec3d &norm, double curr_max_dist, vec3d &p1, vec3d &p2 );
    double MaxDistanceRay( const vec3d &org, const vec3d &norm, double curr_max_dist, vec3d &p1, vec3d &p2 );
    double MinDistanceRay( const vec3d &org, const vec3d &norm, double curr_min_dist, vec3d &p1, vec3d &p2 );
    double MinDistancePt( const vec3d &org, double curr_min_dist, vec3d &p1, vec3d &p2 );
    double MaxMinDistancePt( TMesh* other, double curr_maximin, vec3d &p0, vec3d &p1 );
    double MinAngle( const vec3d &org, const vec3d &norm, const vec3d& ptaxis, const vec3d& axis, double curr_min_angle, int ccw, vec3d &p1, vec3d &p2 );
    double MinAngleTri( const vec3d &norm, const vec3d &v0, const vec3d &v1, const vec3d &v2, const vec3d &ptaxis, const vec3d &axis, double curr_min_angle, int ccw, vec3d &p1, vec3d &p2 );
    void Split();
    // Gives each tri a point intersection edge at each end the intersection renamed from inside another
    // tri onto the edge the two share, named the same, so both split the edge there.
    void ShareOntoEdgeEnds();

    void MakeFromPGMesh( PGMesh *m );
    void SubMesh( int imesh, TMesh *tm );

    void MakeUWTMesh( TMesh & tm );

    void SetIgnoreTriFlag( const vector < int > & bTypes, const vector < bool > & thicksurf );
    void SetIgnoreSubSurface();
    void SetIgnoreInsideAny();
    void SetIgnoreInsideAll();
    void SetIgnoreInsideNotOne();
    void SetIgnoreOutsideAll();
    void SetIgnoreMatchMask( const vector < bool > & mask );
    void SetKeepMatchMask( const vector < bool > & mask );

    void SetIgnoreShadow( const vec3d & v, double tol );
    void IgnoreYLessThan( const double & ytol );
    void IgnoreULessThan ( const double & u );
    void IgnoreUGreaterThan ( const double & u );
    void SetIgnoreAbovePlane( const vector <vec3d> & threepts );
    void IgnoreAll();
    void IgnoreNone();

    void DeterIntExt( const vector< TMesh* >& meshVec, const vec3d &dir = vec3d( 1.0, 0.000001, 0.000001 ) );
    void DeterIntExtPiece( TTri* piece, int parent, const vector< TMesh* >& meshVec, const vec3d &dir, int own,
                           const vector< TMeshFaceZone > & zones, const vector < int > & cand,
                           const vector < bool > & known, const vector < bool > & coinc_parent, vector < TTri* > & decided );
    void BuildRegions( vector < TTri* > & leaves, vector < int > & leaf_parent, vector < vector < int > > & regions );

    // Record, while intersecting, which meshes touch each tri, for the next DeterIntExt.
    void RecordTouches();
    void AddTouch( TTri* tri, TMesh* tm );
    void ClearTouches();
    void DeterIntExt( TMesh* mesh, const vec3d &dir = vec3d( 1.0, 0.000001, 0.000001 ) );

    void LoadBndBox();
    void UpdateBBox( BndBox &bbox, const Matrix4d &transMat = Matrix4d() );
    void ForceSmallYZero();

    virtual double ComputeTheoArea( const MeshTagTable &table );
    virtual double ComputeWetArea( const MeshTagTable &table );
    virtual void ComputeVisibleArea( const vec3d &dir, double n2, const MeshTagTable &table );
    virtual double ComputeWaveDragArea( const std::unordered_map< string, int > &idmap );
    virtual double ComputeTheoVol();
    virtual double ComputeTrimVol();

    virtual void FlipNormals();
    virtual void Transform( const Matrix4d & TransMat );

    // The overloads returning bool answer false, having added nothing, for a triangle that
    // encloses no area.  See TMesh::AddTri.
    virtual bool AddTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const int & iQuad );
    virtual bool AddTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const int & iQuad, const int & jref, const int & kref );
    virtual bool AddTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & norm, const int & iQuad );
    virtual bool AddTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & norm, const int & iQuad, const int & jref, const int & kref );
    virtual void AddTri( TNode* node0, TNode* node1, TNode* node2, const vec3d & norm, const int & iQuad, const int & jref, const int & kref );
    virtual void AddTri( TNode * node0, TNode * node1, TNode * node2, const vec3d & norm, const int & iQuad );
    virtual bool AddTri( const vec3d & v0, const vec3d & v1, const vec3d & v2, const vec3d & norm, const vec3d & uw0,
                         const vec3d & uw1, const vec3d & uw2, const int & iQuad, const int & jref, const int & kref );
    virtual void AddTri( const TTri* tri );
    virtual void AddUWTri( const vec3d & uw0, const vec3d & uw1, const vec3d & uw2, const vec3d & norm, const int & iQuad );

    virtual void WriteIgnoredSTLTris( FILE* file_id, Matrix4d XFormMat );
    virtual void WriteSTLTris( FILE* file_id, Matrix4d XFormMat, bool flipnormal = false );
    virtual void WriteInsideMStlTris( FILE* file_id, Matrix4d XFormMat, int minside );

    virtual void WriteIgnoredSTL( string fname, double scale = 1.0 );
    virtual void WriteSTL( string fname, double scale = 1.0 );
    virtual void WriteOBJ( string fname, double scale = 1.0 );
    virtual void WriteTRI( string fname, double scale = 1.0 );

    virtual vec3d GetVertex( int index );
    virtual int   NumVerts();

    virtual void WaterTightCheck( FILE* fid, vector< TMesh* > & tMeshVec );
    virtual void FindEdge( TNode* node, TTri* tri0, TTri* tri1 );
    virtual void AddEdge( TTri* tri0, TTri* tri1, TNode* node0, TNode* node1 );
    virtual void SwapEdge( TEdge* edge );

    virtual void MergeNonClosed( TMesh* tm );
    virtual void AddTriCopies( const TMesh* tm );
    // As AddTriCopies, the copied tris sharing one copy of each node tm's tris share.
    virtual void AddTriCopiesSharingNodes( const TMesh* tm );
    virtual void MergeTMeshes( const TMesh* tm, bool sharenodes = false );
    virtual void BuildEdges();
    virtual void CheckIfClosed();
    virtual void BuildMergeMaps();
    virtual void BuildNodeMaps();
    virtual void BuildEdgeMaps();
    virtual void DeleteDupNodes();

    virtual void MatchNodes();
    virtual void CheckQualitySwapEdges();
    virtual void CheckValid( FILE* fid );
    virtual void SwapEdges( double size );
    virtual vec3d ProjectOnISectPairs( vec3d & offPnt, vector< vec3d > & pairVec );

    virtual void MeshStats( double* minEdgeLen, double* minTriAng, double* maxTriAng );
    virtual void TagNeedles( double minTriAng, double minAspectRatio, int delFlag );
    virtual void MoveNode( TNode* n0, TNode* n1 );
    virtual TTri* FindTriNodes( TTri* ignoreTri, TNode* n0, TNode* n1 );
    virtual TTri* FindTriPnts( TTri* ignoreTri, TNode* n0, TNode* n1 );

    // Add the tags of the triangles still in use to table.
    virtual void RefreshTagMap( MeshTagTable &table );

    virtual void MakeNodePntUW(); // Swaps Node->m_Pnt with Node->m_UWPnt
    virtual void MakeNodePntXYZ();

    virtual void SplitAliasEdges( TTri* orig_tri, TEdge* isect_edge );

    virtual vec3d CompPnt( const vec3d & uw_pnt );
    virtual void FindIJ( const vec3d & uw_pnt, int &start_u, int &start_v );

    static void StressTest();
    static double Rand01();

    void CopyAttributes( TMesh* m );

    vector< TTri* >  m_TVec;
    vector< TNode* > m_NVec;
    vector< TEdge* > m_EVec;

    // The edges of m_EVec are made in this pool and destroyed back into it.
    BlockPool m_EdgePool;
    TEdge* NewEdge();
    void DestroyEdge( TEdge* e );

    TBndBox m_TBox;

    //==== Stuff Copied From Geom That Created This Mesh ====//
    string m_OriginGeomID;
    //bool reflected_flag;
    string m_NameStr;
    int m_SurfNum; // To keep track of geoms with multiple surfaces
    int m_PlateNum; // To keep track of degen plate number.  -1 for normal surfaces.
    int m_CopyIndex; // To keep track of which copy (usually symmetry) of the main surface.
    int m_MaterialID;
    int m_SurfCfdType;
    int m_ThickSurf;
    bool m_FlatPatch;
    int m_MassPrior;
    double m_Density;
    double m_ShellMassArea;
    bool m_ShellFlag;
    vector < int > m_InGroup;

    double m_TheoArea;
    double m_WetArea;
    double m_ProjArea;
    double m_SolarArea;
    vector < double > m_CompAreaVec;
    vector < double > m_TagTheoAreaVec;
    vector < double > m_TagWetAreaVec;
    vector < double > m_TagProjAreaVec;
    vector < double > m_TagSolarAreaVec;
    double m_TheoVol;
    double m_GuessVol;
    double m_WetVol;
    vec3d m_AreaCenter;

    bool m_DeleteMeFlag;
    vector< TTri* > m_NonClosedTriVec;
    // Holds the nodes of every tri in m_NonClosedTriVec, wherever MergeSharedEdges moves them.
    BndBox m_NonClosedBox;

    // Which meshes touch each tri, and which meshes this one was intersected with while recording, so
    // the touches with them are complete.  Kept from Intersect to DeterIntExt.
    bool m_RecordTouches;
    std::unordered_map < TTri*, vector < TMesh* > > m_TouchMap;
    std::unordered_set < TMesh* > m_TouchKnown;

    vector< vec3d > m_VertVec;

    // Surface type of parent surface.
    int m_SurfType;

    double m_Wmin;
    double m_Uscale;
    double m_Wscale;

    // UW and XYZ points used in TMesh::CompPnt only.  This is called in Intersect and SplitTri when in UV mode.  This
    // happens while intersecting subsurface curves.
    vector< vector<vec3d> > m_UWPnts;
    vector< vector<vec3d> > m_XYZPnts;

    // The length the intersection tolerances are relative to: the largest bounding box dimension of
    // the meshes intersected together.  Tolerances in UW space do not use it.
    double m_ModelLen;

protected:

    unordered_map< TNode*, list<TNode*> > m_NAMap; // Map from a master node to list of nodes that are aliases
    unordered_map< TNode*, TNode* > m_NSMMap;      // Map of node slave to master node
    unordered_map< TEdge*, vector<TEdge*> > m_EAMap; // Map from a master edge to a list of edges that are aliases
    unordered_map< TEdge*, TEdge* > m_ESMMap;      // Map from edge slave to master edge

};

void CreateTMeshVecFromPts( const Geom * geom,
                            vector < TMesh* > & TMeshVec,
                            const vector< vector<vec3d> > & pnts,
                            const vector< vector<vec3d> > & uw_pnts,
                            int n_ref,
                            int indx, int platenum, int surftype, int cfdsurftype,
                            bool thicksurf, bool flipnormal, bool skipnegflipnormal,
                            int &iQuad, bool flatpatch = false );

void CreateTMeshVecFromPts( const Geom * geom,
                            vector < TMesh* > & TMeshVec,
                            const vector< vector<vec3d> > & pnts,
                            const vector< vector<vec3d> > & uw_pnts,
                            int n_ref,
                            int indx, int platenum, int surftype, int cfdsurftype,
                            bool thicksurf, bool flipnormal, bool skipnegflipnormal,
                            int iustart, int iuend,
                            int &iQuad, bool flatpatch );

void CreateTMeshVecFromPtsCheckFlat( const Geom * geom,
                            vector < TMesh* > & TMeshVec,
                            const vector< vector<vec3d> > & pnts,
                            const vector< vector<vec3d> > & uw_pnts,
                            int n_ref,
                            int indx, int platenum, int surftype, int cfdsurftype,
                            bool thicksurf, bool flipnormal, bool skipnegflipnormal, int &iQuad );

// Build the triangles of one patch.  False if every section of it was degenerate, in which
// case nothing was built and the patch is not worth keeping.
bool BuildTMeshTris( TMesh *tmesh, bool f_norm, double wmax, int platenum, int n_ref, int &iQuad  );

vector<TMesh*> CopyTMeshVec( const vector<TMesh*> &tmv );
void DeleteTMeshVec(  vector<TMesh*> &tmv );
int WeldMeshVertices( const vector< TMesh* > & tmv );
int ShareCornerPnts( const vector< TMesh* > & tmv );
TMesh* MergeTMeshVec( const vector<TMesh*> &tmv );
void LoadBndBox( vector< TMesh* > &tmv );
void UpdateBBox( BndBox &bbox, vector<TMesh*> &tmv, const Matrix4d &transMat = Matrix4d() );
// Set the model length the meshes' intersection tolerances are relative to.
void SetModelLen( vector<TMesh*> &tmv, double len );
// The same, to the largest bounding box dimension of the meshes, which is returned.
double SetModelLenToBox( vector<TMesh*> &tmv );
// The same over the meshes of both vectors.
double SetModelLenToBox( vector<TMesh*> &tmv, vector<TMesh*> &tmv2 );
// The model length the meshes carry: the first one's, or zero when there are none.
double GetModelLen( const vector<TMesh*> &tmv );
void MergeRemoveOpenMeshes( vector<TMesh*> &tmv, MeshInfo* info, bool deleteopen = true );
void DeleteMarkedMeshes( vector<TMesh*> &tmv );
void FlattenTMeshVec( vector<TMesh*> &tmv );
void TransformMeshVec( vector<TMesh*> & meshVec, const Matrix4d & TransMat );
set< string > GetTMeshPtrIDs( const vector<TMesh*> &tmv );
void RefreshTagMaps( vector<TMesh*> &tmv, MeshTagTable &table );
bool TagMapsCover( const vector< TTri* > &trivec, const MeshTagTable &table );

double FindMinDistance(const vector< TMesh* > & tmesh_vec, const vector< TMesh* > & other_tmesh_vec, bool & intersect_flag );
double FindMaxMinDistance( const vector< TMesh* > & mesh_1, const vector< TMesh* > & mesh_2 );
bool CheckIntersect( const vector<TMesh*> & tmesh_vec, const vector<TMesh*> & other_tmesh_vec );
bool CheckIntersect( const vector<TMesh*> & tmesh_vec, const vec3d &org, const vec3d &norm );
bool CheckIntersect( Geom* geom_ptr, const vector<TMesh*> & other_tmesh_vec );
bool CheckSelfIntersect( const vector<TMesh*> & tmesh_vec );
void DiscreteVisibility( vector < TMesh* > & primary_tmv, const vector < double > &azvec, const vector < double > & elvec, const vector < vec3d > & cen_vec, vector < TMesh *> &fov_vec, const string & resid, const vector<string> & cutout_vec );
void LookAtVisibility( TMesh *primary_tm, const MeshTagTable &table, const vec3d & dir, double n2, const string & resid, vector< TMesh* > & result_tmv );
void PlaneInterferenceCheck(  TMesh *primary_tm, const vec3d & org, const vec3d & norm, const string & resid, vector< TMesh* > & result_tmv );
void CCEInterferenceCheck(  TMesh *primary_tm, TMesh *secondary_tm, const string & resid, vector< TMesh* > & result_tmv );
string PlaneAngleInterferenceCheck( vector< TMesh* > & primary_tmv, const vec3d & org, const vec3d & norm, const vec3d & ptaxis, const vec3d & axis, vector< TMesh* > & result_tmv );
void SweptVolumeInterferenceCheck( TMesh *primary_tm, TMesh *secondary_tm, const MeshTagTable &secondary_table, const vector < vec3d > & dispvec, const string & resid, vector< TMesh* > & result_tmv );
void ExteriorInterferenceCheck( TMesh *primary_tm, TMesh *secondary_tm, const string & resid, vector< TMesh* > & result_tmv );
void ExteriorInterferenceCheck( vector< TMesh* > & primary_tmv, vector< TMesh* > & secondary_tmv, const string & resid, vector< TMesh* > & result_tmv );
string PackagingInterferenceCheck( vector< TMesh* > & primary_tmv, vector< TMesh* > & secondary_tmv, vector< TMesh* > & result_tmv );
string ExteriorSelfInterferenceCheck( vector< TMesh* > & primary_tmv, vector< TMesh* > & result_tmv );
bool DecideIgnoreTri( int aType, const vector < int > & bTypes, const vector < bool > & thicksurf, const vector < bool > & aInB );
void IntersectSplit( vector < TMesh * > &tmv, MeshTagTable &table, bool intSubsFlag, const vector < string > & sub_vec = vector < string > (), bool mergeopen = true );
void IntersectSplitClassify( vector < TMesh * > &tmv, MeshTagTable &table, bool intSubsFlag, const vector < string > & sub_vec = vector < string > (), bool mergeopen = true );
void NormalizeChain( vector < TEdge * > & chain );
void BuildEdgeChains( vector< TEdge* > evec, vector < vector < TEdge* > > & echainvec );
void FindISectChains( TMesh *tmA, TMesh *tmB, vector < vector < TEdge* > > & echainvec );
void CSGMesh( vector < TMesh* > & tmv, MeshTagTable &table, bool intSubsFlag = false, const vector < string > & sub_vec = vector < string > () );
void MeshUnion( vector < TMesh* > & tmv );
void MeshCCEIntersect( vector < TMesh * > &tmv );
void MeshIntersect( vector < TMesh* > & tmv, bool mergeopen = true );
void MeshSubtract( vector < TMesh* > & tmv );
void MeshCutAbovePlane( vector < TMesh* > & tmv, const vector <vec3d> & threepts );
TMesh* OctantSplitMesh( TMesh* tm );

TMesh* MakeConvexHull(const vector< TMesh* > & tmesh_vec );

// Around each mesh, the box within which a point may lie on one of its faces, and the distance
// that counts as on a face.
struct TMeshFaceZone
{
    vec3d m_Lo;
    vec3d m_Hi;
    double m_Tol;
};
void BuildFaceZones( const vector< TMesh* >& meshVec, vector< TMeshFaceZone > & zones );

void DeterIntExtTri( TTri* tri, const vector< TMesh* >& meshVec, const vec3d &dir );
void DeterIntExtTri( TTri* tri, const vector< TMesh* >& meshVec, const vec3d &dir, int own, const vector< TMeshFaceZone > & zones );
void DeterIntExtTri( TTri* tri, const vector< TMesh* >& meshVec, const vec3d &dir, int own, const vector< TMeshFaceZone > & zones,
                     const vector < int > & cand, bool offFaces = false );
bool DeterIntExtTri( TTri* tri, TMesh* mesh, const vec3d &dir = vec3d( 1.0, 0.000001, 0.000001 )  );
bool OnCoincidentFace( TTri* tri, const vector< TMesh* >& meshVec, int own, const vector< TMeshFaceZone > & zones,
                       const vector < int > & cand );

void WriteStl( const string &file_name, const vector< TMesh* >& meshVec );
void WriteInsideMStl( const string &file_name, const vector< TMesh* >& meshVec, int minside );
void WriteIgnoredSTL( const string &file_name, const vector< TMesh* >& meshVec );
void WriteStl( const string &file_name, TMesh* tm );
void WriteInsideMStl( const string &file_name, TMesh* tm, int minside );
void MakeThreePts( const vec3d & org, const vec3d & norm, vector <vec3d> &threepts );
TMesh* MakeSlice( const vec3d & org, const vec3d & norm, const double & len );
TMesh* MakeSlice( const int &swdir, const double & len );
// len: the model length the slices take.
double MakeSlices( vector<TMesh*> &tmv, const BndBox & bbox, double len, int numSlices, int swdir, vector < double > &slicevec, bool mpslice = true, bool tesselate = true, bool autoBounds = true, double start = 0, double end = 0, int slctype = vsp::CFD_STRUCTURE );

void FitPlaneToMesh( TMesh *tm, vec3d &cen, vec3d &norm );
TMesh* MakeCutter( TMesh *tm, const vec3d &norm );
void CutMesh( TMesh *target_tm, TMesh *cutter_tm );
void TrimTMeshSequence( vector < TMesh* > tmvec );
void TrimCoplanarPatches( vector < TMesh* > &tmv );
void MergeCoplanarSplitPatches( vector < TMesh* > &tmv );
void MergeCoplanarTrimGroups( vector < TMesh* > &tmv );
void MergeDegenCruciformTMeshes( vector < TMesh* > &tmv );
void MergeFanTMeshVec( vector < TMesh* > &tmv );
void ForceSymmSmallYZero( vector < TMesh* > &tmv );
TMesh* AddHalfBox( const vector < TMesh* > &tmv, const string &id );
void IgnoreYLessThan( vector < TMesh* > &tmv, const double &ytol );
TMesh* GetMeshByID( const vector < TMesh* > &tmv, const string &id );

void DumpMeshes( const vector < TMesh* > &tmv, const string &prefix );
void CreatePrism( vector< TetraMassProp* >& tetraVec, TTri* tri, double len, int idir );

void BuildTriVec( const TMesh* mesh, vector< TTri* > &trivec );
void BuildTriVec( const vector< TMesh* > &meshvec, vector< TTri* > &trivec );
void IndexTriVec( vector< TTri* > &trivec, vector< TNode* > &nodvec );
void IgnoreDegenTris( vector< TTri* > &trivec );
void BuildIndexedMesh( const vector< TMesh* > &tmv, const vector< TMesh* > &slicevec,
                       bool viewMesh, bool viewSlice,
                       vector< TTri* > &trivec, vector< TNode* > &nodvec );

//=============================================================================
// Indexed Mesh API
// These functions operate on a pre-built indexed representation of a mesh
// (vector<TTri*> + vector<TNode*>).  They may eventually become part of a
// dedicated IndexedTriMesh class.
//=============================================================================

void WriteStlByTag( FILE* file_id, int tag, const vector< TTri* > &trivec, const MeshTagTable &table, const Matrix4d &trans, bool flipnormal = false );

void WriteNascartPnts( FILE* fp, const vector< TNode* > &nodvec, const Matrix4d &xfm );
void WriteCart3DPnts( FILE* fp, const vector< TNode* > &nodvec, const Matrix4d &xfm );
void WriteOBJPnts( FILE* fp, const vector< TNode* > &nodvec, const Matrix4d &xfm );
void WriteVSPGeomPnts( FILE* file_id, const vector< TNode* > &nodvec, const Matrix4d &xfm );
int  WriteGMshNodes( FILE* fp, int node_offset, const vector< TNode* > &nodvec, const Matrix4d &xfm );
void WriteFacetNodes( FILE* fp, const vector< TNode* > &nodvec, const Matrix4d &xfm );

int  WriteNascartTris( FILE* fp, int off, const vector< TTri* > &trivec, const vector< TNode* > &nodvec, const MeshTagTable &table, bool flipnormal = false );
int  WriteCart3DTris( FILE* fp, int off, const vector< TTri* > &trivec, const vector< TNode* > &nodvec, bool flipnormal = false );
int  WriteOBJTris( FILE* fp, int off, const vector< TTri* > &trivec, const vector< TNode* > &nodvec, bool flipnormal = false );
int  WriteVSPGeomTris( FILE* file_id, int offset, const vector< TTri* > &trivec, const vector< TNode* > &nodvec, bool flipnormal = false );
int  WriteVSPGeomAlternateTris( FILE* file_id, int noffset, int &tcount, const vector< TTri* > &trivec, const vector< TNode* > &nodvec, bool flipnormal = false );
int  WriteGMshTris( FILE* fp, int node_offset, int tri_offset, const vector< TTri* > &trivec, bool flipnormal = false );

void WriteFacetTriParts( FILE* fp, int &offset, int &tri_count, int &part_count,
                         const vector< TMesh* > &tmv, const vector< TTri* > &trivec, const vector< TNode* > &nodvec,
                         const MeshTagTable &table, bool flipnormal = false );
int  WriteNascartParts( FILE* fp, int off, const vector< TMesh* > &tmv );
int  WriteCart3DParts( FILE* fp, const vector< TTri* > &trivec, const MeshTagTable &table );
int  WriteVSPGeomParts( FILE* file_id, const vector< TTri* > &trivec, const MeshTagTable &table, bool flipnormal = false );
int  WriteVSPGeomAlternateParts( FILE* file_id, int &tcount, const vector< TTri* > &trivec, const MeshTagTable &table, bool flipnormal = false );

int  WriteVSPGeomPartTagTris( FILE* file_id, int tri_offset, int part, int tag, const vector< TTri* > &trivec );
int  CountVSPGeomPartTagTris( int part, int tag, const vector< TTri* > &trivec );
int  WriteVSPGeomParts( FILE* file_id, int tri_offset, const vector < int > &parts, const vector< TTri* > &trivec );
int  CountVSPGeomParts( const vector < int > &parts, const vector< TTri* > &trivec );

void WriteVSPGeomParents( FILE* file_id, int &tcount, const vector< TTri* > &trivec );

// The tag files' triangles, numbered across several indexed meshes in turn.
class TriTagFaceWriter : public MeshTagFaceWriter
{
public:
    TriTagFaceWriter( const vector< vector< TTri* > > &trivec_vec ) : m_TriVecVec( trivec_vec )   {}

    void WritePartTag( FILE* file_id, int part, int tag ) override;
    void WriteParts( FILE* file_id, const vector < int > &parts ) override;

protected:
    const vector< vector< TTri* > > &m_TriVecVec;
};

void IdentifyWakes( const vector< TTri* > &trivec, vector< vector< TEdge > > &wakes, vector< vector< vec3d > > &polyvec );
int  WriteVSPGeomWakes( FILE* file_id, int offset, const vector< vector< TEdge > > &wakes, const vector< TNode* > &nodvec );

//=============================================================================
// Mesh Analysis
// Standalone versions of MeshGeom's IntersectTrim, AreaSlice, and MassSlice
// that operate on caller-owned vectors.  MeshGeom's member functions are
// thin wrappers that handle Geom/Vehicle-specific bookkeeping (scale Parms,
// export filenames) and then delegate here.
//=============================================================================

class DegenGeom;
class Results;

void IntersectTrim( vector<TMesh*> &tmv, vector<TMesh*> &subSurfVec, BndBox &bbox,
                    bool degen, int intSubsFlag, bool halfFlag, bool deleteopen,
                    const vector<string> &sub_vec, MeshTagTable &table,
                    Results *res, MeshInfo &info );

void PostIntersectTrim( vector<TMesh*> &tmv, vector<DegenGeom> &degenGeom, bool degen, int intSubsFlag, const MeshTagTable &table, MeshInfo &info, Results *res );

void AreaSlice( vector<TMesh*> &tmv, vector<TMesh*> &slicevec, const BndBox &bbox,
                int numSlices, vec3d norm_axis, bool autoBounds, double start, double end,
                bool measureduct, Results *res );

void MassSlice( vector<TMesh*> &tmv, vector<TMesh*> &slicevec, BndBox &bbox,
                vector<DegenGeom> &degenGeom, bool degen, int numSlices, int idir,
                double &totalMass, vec3d &centerOfGrav,
                vec3d &IxxIyyIzz, vec3d &IxyIxzIyz,
                const vector<TetraMassProp*> &pointMassVec,
                Results *res );

#endif
