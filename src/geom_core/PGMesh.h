//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//******************************************************************************
//
//   Polygon Mesh Geometry Class
//
//
//   Rob McDonald
//
//
//******************************************************************************

#ifndef PGMesh_H
#define PGMesh_H


#include "Vec2d.h"
#include "Vec3d.h"
#include "Matrix4d.h"
#include "MeshTagTable.h"

#include <cmath>
#include <cassert>

#include <list>
#include <vector>
#include <set>
#include <map>
#include <unordered_map>
#include <algorithm>
#include <cstdio>
#include <string>

using std::list;
using std::vector;
using std::set;
using std::map;
using std::unordered_map;
using std::string;

class TNode;
class TTri;
class TMesh;

class PGMulti;
class PGMesh;
class PGFace;
class PGEdge;
class PGNode;

//////////////////////////////////////////////////////////////////////

class PGPoint
{
public:
    PGPoint();
    explicit PGPoint( const vec3d& p );
    virtual ~PGPoint();

    list< PGPoint* >::iterator m_List_it;
    vector< PGNode* > m_NodeVec;       // All PGEdges Which Use This PGNode

    bool m_DeleteMeFlag;

    vec3d m_Pnt;                   // Position
    int m_ID;

    void AddConnectNode( PGNode* n );
    void RemoveConnectNode( const PGNode* n );
    void NodeForgetPoint( PGNode* n ) const;


    bool Check() const;

};

//////////////////////////////////////////////////////////////////////
class PGNode
{
public:
    explicit PGNode( PGPoint *pptr );
    virtual ~PGNode();

    list< PGNode* >::iterator m_List_it;
    vector< PGEdge* > m_EdgeVec;       // All PGEdges Which Use This PGNode

    PGPoint *m_Pt;

    bool m_DeleteMeFlag;

    unordered_map < int, vec2d > m_TagUWMap; // Parametric on a per-tag basis.


    void GetConnectNodes( vector< PGNode* > & cnVec ) const;
    void GetConnectFaces( vector< PGFace* > & cfVec ) const;

    void GetTags( vector < int > & tags ) const;

    bool GetUW( int tag, vec2d & uw ) const;

    PGEdge *FindEdge( const PGNode* n ) const;

    bool UsedBy( const PGEdge* e ) const;

    void AddConnectEdge( PGEdge* e );
    void RemoveConnectEdge( const PGEdge* e );
    void EdgeForgetNode( PGEdge* e ) const;

    bool FaceRemoveNodeTest( PGFace* f ) const;
    bool ColinearNode() const;
    int IntersectionEdgeCount() const;
    bool Check() const;
    bool BodyWakeNode( const PGMesh *m, int &part ) const;

    bool DoubleBackNode( int &i, int &j ) const;
    void SealDoubleBackNode( PGMesh *pgm );

    void DumpMatlab() const;
    void Diagnostics() const;

    bool Validate() const;
};


//////////////////////////////////////////////////////////////////////
class PGEdge
{
public:
    PGEdge( PGNode* PGNode0, PGNode* PGNode1 );
    virtual ~PGEdge();

    list< PGEdge* >::iterator m_List_it;

    bool m_DeleteMeFlag;
    bool m_InLoopFlag;
    bool m_InCurrentLoopFlag;

    PGNode* m_N0;
    PGNode* m_N1;

    int m_ID;

    vector< PGFace* > m_FaceVec;

    bool ContainsNodes( const PGNode* in0, const PGNode* in1 ) const;
    bool ContainsNode( const PGNode* in ) const;
    bool UsedBy( const PGFace* f ) const;

    bool SetNode( PGNode* n );
    void AddConnectFace( PGFace* f );

    void RemoveFace( const PGFace* f );

    void ReplaceNode( const PGNode* curr_PGNode, PGNode* replace_PGNode );

    PGNode* OtherNode( const PGNode* n ) const;
    PGNode* SharedNode( const PGEdge* e ) const;

    PGFace* WindwardFace( const vec3d & v ) const;
    PGFace* OtherManifoldFace( const PGFace* ) const;

    void NodesForgetEdge() const;

    void SortFaces();
    bool SameFaces( const PGEdge *e2 ) const;
    bool Check() const;

    void DumpMatlab() const;
    void Diagnostics() const;

    bool Validate() const;

    void PrintWingWakeEdgeData( const PGMesh *m ) const;
    bool SilouetteEdge( const PGMesh *m, const vec3d &v ) const;
    bool IntersectionEdge() const;
    bool WingWakeEdge( const PGMesh *m, int &part ) const;
    bool BodyWakeEdge( const PGMesh *m, int &part ) const;
};

//////////////////////////////////////////////////////////////////////
class PGFace
{
public:
    PGFace();
    virtual ~PGFace();

    PGEdge* FindEdge( const PGNode* nn0, const PGNode* nn1 ) const;


    PGNode * FindPrevNode( int i ) const;

    void GetNodes( vector< PGNode* > & nodVec ) const;
    void GetOtherNodes( vector< PGNode* > & nodVec, const vector< PGNode* > & skipNodVec ) const;

    void GetNodesAsTris( vector < PGNode* > & trinodVec );
    void Triangulate();
    static void Triangulate( const vector < PGNode* > &nodVec, const vec3d & nvec, vector < PGNode* > &triNodeVec );
    static void Triangulate_triangle( const vector < PGNode* > &nodVec, const vec3d & nvec, vector < PGNode* > &triNodeVec );
    static void Triangulate_DBA( const vector < PGNode* > &nodVec, const vec3d & nvec, vector < PGNode* > &triNodeVec );
    void ClearTris();

    void AddEdge( PGEdge* e );
    void RemoveEdge( PGEdge* e );
    void ReplaceEdge( const PGEdge *eold, PGEdge *enew );

    void ExtendChain( vector < PGEdge * > & chain, PGEdge *e, const PGNode *n, const vector < PGEdge * > &evec ) const;
    vector < vector < PGEdge * > > SharedEdges( const PGFace *other ) const;

    void Reverse();

    int GetEdgeIndex( const PGEdge* e ) const;
    bool Contains( const PGEdge* e ) const;
    bool Contains( const PGNode* n ) const;
    void EdgeForgetFace() const;
    bool Check() const;

    void DumpMatlab() const;
    void PrintUWNodes() const;
    void Diagnostics() const;

    bool Validate() const;

    double ComputeArea();
    static double ComputeArea( const vector < PGNode* > &nodVec );

    vec3d ComputeCenter();

    void ListNeighbors( vector < PGFace* > &fvec ) const;

    void WalkManifoldRegion() const;
    void WalkRegion() const;

    PGNode * FindDoubleBackNode( PGEdge* & edouble ) const;

    bool SplitEdge( PGEdge *e0, PGEdge *e1 );

    void GetHullEdges( vector < PGEdge* > & evec ) const;

    double ComputeTriQual() const;
    static double ComputeTriQual( const PGNode* n0, const PGNode* n1, const PGNode* n2 );
    static void ComputeCosAngles( const PGNode* n0, const PGNode* n1, const PGNode* n2, double* ang0, double* ang1, double* ang2 );
    list< PGFace* >::iterator m_List_it;

    vec3d m_Nvec;
    int m_iQuad;
    int m_Tag;
    int m_jref;
    int m_kref;
    int m_FanID; // Collapsed-quad fan this face came from; -1 if its quad did not collapse.

    int m_ID;

    int m_Region;
    int m_RegionDir; // -1 = not a region, 0 = J-type (constant kref), 1 = K-type (constant jref)
    int m_kref_max;  // max kref of K-type region span; -1 if not a K-type region
    int m_jref_max;  // max jref of J-type region span; -1 if not a J-type region

    vector< PGEdge* > m_EdgeVec;
    vector < PGNode* > m_TriNodeVec;

    vector< PGFace* > m_ChildVec;
    PGFace* m_Parent;

    // Set to true if PGFace should be removed
    bool m_DeleteMeFlag;

};

//////////////////////////////////////////////////////////////////////

void QuadFaceMergeProps( PGFace *f0, PGFace *f1 );

void RegionMergeProps( PGFace *f0, PGFace *f1 );

void JrefMergeProps( PGFace *f0, PGFace *f1 );

void KrefMergeProps( PGFace *f0, PGFace *f1 );

bool RegionMatch( PGFace *f0, PGFace *f1 );

bool QuadTagMatch( PGFace *f0, PGFace *f1 );

bool JrefTagMatch( PGFace *f0, PGFace *f1 );

bool KrefTagMatch( PGFace *f0, PGFace *f1 );

//////////////////////////////////////////////////////////////////////
class PGMesh
{
public:

    PGMesh( PGMulti* pgmulti );
    virtual ~PGMesh();

    void Clear();

    int CleanIsolatedFaces();

    void CleanUnused();

    void DumpGarbage();




    PGNode* AddNode( PGPoint *pptr );
    void  RemoveNode( PGNode* nptr );

    PGEdge* AddEdge( PGNode* n0, PGNode* n1 );
    void  RemoveEdge( PGEdge* e );
    void  RemoveEdgeMergeFaces( PGEdge* e, void ( * facemergeproperties ) ( PGFace *f0, PGFace *f1 ) );
    void  RemoveEdgesMergeFaces( vector < PGEdge* > edges, void ( * facemergeproperties ) ( PGFace *f0, PGFace *f1 ) );
    static void SwapEdge( PGEdge* e );
    void CheckQualitySwapEdges();
    static PGEdge* FindEdge( const PGNode* n0, const PGNode* n1 ) ;

    PGFace* AddFace();
    PGFace* AddFace( PGNode* n0, PGNode* n1, PGNode* n2,
                             const vec2d &uw0, const vec2d &uw1, const vec2d &uw2,
                             const vec3d & norm, int iQuad, int tag, int jref, int kref, int fanid );

    void  RemoveFace( PGFace* fptr );

    void RemoveNegativeiQuadFaces();

    void MergeNodes( PGNode* na, PGNode* nb );
    int MergeCoincidentNodes();

    void MergeEdges( PGEdge *ea, PGEdge *eb );
    int MergeDuplicateEdges();

    int RemoveDegenEdges();

    int RemoveDegenFaces();

    int GetNumFaces() const
    {
        return m_FaceList.size();
    }

    const list <PGFace*> & GetFaceList() const
    {
        return m_FaceList;
    }

    void RemoveNodeMergeEdges( PGNode* n );

    bool Check();
    void CountNonManifoldEdges( int &n_one, int &n_many, int &n_dup ) const;

    PGMulti *m_PGMulti;
    list < PGFace* > m_FaceList;
    list < PGEdge* > m_EdgeList;
    list < PGNode* > m_NodeList;

    vector < PGNode* > m_DoubleBackNode;
    vector < vector < PGEdge * > > m_EdgeLoopVec;
    vector < vector < PGEdge* > > m_WingWakeVec;
    vector < int > m_WingWakePartVec;
    vector < vector < PGEdge* > > m_BodyWakeVec;
    vector < int > m_BodyWakePartVec;
    vector < PGNode* > m_BodyNodeWakeVec;
    vector < int > m_BodyNodeWakePartVec;

    vector < PGFace* > m_Regions;

    bool m_DeleteMeFlag;


    void CopyFaces( const vector < PGFace* > &faces, const vector < PGNode* > &nvec, const int &noffset );
    void MoveFaces( const vector < PGFace* > &faces, const vector < PGNode* > &nvec, const int &noffset );

    void ExtrudeEdgeLoop( const vector < PGEdge* > &loop, const vector < PGNode* > &nvec, const int &nbaseoffset, const int &noffset, int &iQuad, const vec3d &v );
    void ExtrudeEdgeLoopVec( const vector < vector < PGEdge* > > &loopvec, const vector < PGNode* > &nvec, const int &nbaseoffset, const int &noffset, const vec3d &v );

    void FindAllDoubleBackNodes();
    void SealDoubleBackNodes();

    void ResetEdgeLoopFlags();

    void AlwaysShadow( vector < PGFace* > &shadow, const vector < vec3d > &vvec );
    void IdentifyShadow( vector < PGFace* > &shadow, const vec3d &v );
    void IdentifyForeAft( vector < PGFace* > &fore, vector < PGFace* > &aft, const vec3d &v );

    void ExtendSilhouette( vector < PGEdge * > & silhouette, PGEdge *e, const PGNode *n, const vec3d &v );
    void IdentifySilhouettes( vector < vector < PGEdge * > > &silhouetteLoopVec, const vec3d &v );

    void ExtendIntersection( vector < PGEdge * > & intersection, PGEdge *e, const PGNode *n );
    void IdentifyIntersections( vector < vector < PGEdge * > > &intersectionVec );

    void ExtendWingWake( vector < PGEdge * > & wake, PGEdge *e, const PGNode *n );
    void IdentifyWingWakes();
    void ExtendBodyWake( vector < PGEdge * > & wake, PGEdge *e, const PGNode *n );
    void IdentifyBodyWakes();
    void IdentifyBodyNodeWakes();

    void IdentifyParents();

    static void StartMatlab();

    PGEdge * SplitEdge( PGEdge *e, PGNode *n );
    PGEdge * SplitEdge( PGEdge *e, double t, PGNode *n0 );

    void SplitFaceFromDoubleBackNode( PGFace *f, const PGEdge *e, PGNode *n );

    void SplitLEGeom();

    void SplitFace( PGFace *f0, PGEdge *e );

    void CleanIntersections( double lenratio );
    int CleanIntersectionChain( const vector < PGEdge * > &chain, double lenratio, const set < PGNode * > &junctions );
    bool CollapseKeepsFaces( const PGNode *nkeep, const PGNode *ngone, const PGEdge *e ) const;

    void MakeManifoldRegions();
    void MakeTriangleRegions();
    void MakeRegions();
    void PrintRegions();
    void DumpDiagnostic( const string & fname ) const;
    void DumpTriDiagnostic( const string & fname ) const;
    void CullOrphanThinRegions( double tol );

    void CullMinorRegions();

    void Triangulate();
    void ClearTris();

    void Coarsen1();
    void Coarsen2();

    void ResetEdgeNumbers();
    void ResetFaceNumbers();

    bool Validate();

    void MergeFaces( bool ( * facemergetest ) ( PGFace *f0, PGFace *f1 ), void ( * facemergeproperties ) ( PGFace *f0, PGFace *f1 ) = &QuadFaceMergeProps  );

    void MergeRegions();
    void PolygonizeMesh();
    void CleanColinearVerts();

    void WriteVSPGeom( const string & fname );
    void WriteVSPGeom( FILE* file_id, const Matrix4d & XFormMat );
    void WriteVSPGeomPnts( FILE* file_id, const Matrix4d & XFormMat );
    // flipnormal reverses each face's winding, for a flipped mesh.
    void WriteVSPGeomFaces( FILE* file_id, bool flipnormal = false );
    void WriteVSPGeomParts( FILE* file_id, bool flipnormal = false );
    void WriteVSPGeomEdgeWakes( FILE* file_id, const vector < vector < PGEdge* > > &ewake, const vector < int > &partvec, int wingbodyflag ) const;
    void WriteVSPGeomWakes( FILE* file_id ) const;
    void WriteVSPGeomAlternateTris( FILE* file_id, bool flipnormal = false );
    void WriteVSPGeomAlternateParts( FILE* file_id, bool flipnormal = false );

    void WriteVSPGeomParents( FILE* file_id );

    void WriteTagFile( FILE* file_id, const vector < int > &parts );
    void WriteTagFile( FILE* file_id, int part, int tag );

    void WriteSTL( const string& fname );
    void WriteTRI( const string& fname );


    void BuildFromTMesh( const TMesh* tmi, const MeshTagTable &table );
    void BuildFromTMeshVec( const vector< TMesh* > &tmv, const MeshTagTable &table );
    void BuildFromPGMesh( const PGMesh* pgm );

protected:
    vector< PGFace* > m_GarbageFaceVec;
    vector< PGEdge* > m_GarbageEdgeVec;
    vector< PGNode* > m_GarbageNodeVec;

};

PGNode* FindEndNode( const vector < PGEdge* > & eVec );
void GetNodes( const vector < PGEdge* > & eVec, vector< PGNode* > & nodVec );
bool ShortIntersectionEdge( double lprev, double l, double lnext, double lenratio );

// Degrees.  Where an intersection curve turns by more than this, its node is a corner and
// cleaning keeps it.  Intersection nodes cleaning removes turn by up to about 27.
const double CLEAN_CORNER_ANGLE = 30.0;

// Degrees.  The same for a subsurface outline, which runs straight between its corners to
// within a degree.  A control surface corner turns by 90 less the hinge sweep, or by the angle
// between hinge and side edge, so it can be well under CLEAN_CORNER_ANGLE.
const double CLEAN_SUBSURF_CORNER_ANGLE = 10.0;

//////////////////////////////////////////////////////////////////////


class PGMulti
{
public:

    PGMulti();
    virtual ~PGMulti();

    void Clear();

    void CleanUnused();
    void CleanUnusedPoints();

    void DumpGarbage();

    PGMesh* AddMesh();
    void  RemoveMesh( PGMesh* m );

    PGPoint* AddPoint( const vec3d& p );
    void  RemovePoint( PGPoint* pptr );

    PGMesh* GetActiveMesh() const;

    bool Check();
    void ResetPointNumbers();

    void WriteVSPGeom( FILE* file_id, const Matrix4d & XFormMat, bool flipnormal = false );
    void WriteVSPGeomPnts( FILE* file_id, const Matrix4d & XFormMat );
    // The combination a single tag numbers.
    vector< int > GetTagVec( const int &t ) const;
    void WriteTagFiles( const string& file_name, vector < string > &all_fnames );
    void WriteVSPGEOMKeyFile(const string & file_name, vector < string > &all_fnames );

    // A part's own name and ID.  The tag maps are keyed by tag and a part is itself a tag --
    // the first one in every tag combo -- so these are plain lookups.  GetTagNames and
    // GetTagIDs return these same strings with the combo's subsurfaces appended.
    std::string GetPartName( int part );
    std::string GetPartID( int part );

    // Get Comma Delimited list of names for a set of tags
    std::string GetTagNames( const std::vector<int> & tags );
    std::string GetTagNames( int indx );

    std::string GetTagIDs( const std::vector<int>& tags );
    std::string GetTagIDs( int indx );

    string GetGID( const int& tag );

    static bool MatchAnyPart( const vector < int > & tags, const vector < int > &parts );
    bool MatchAnyPart( int singletag, const vector < int > &parts ) const;
    static bool MatchPartAndTag( const vector < int > & tags, int part, int tag );
    bool MatchPartAndTag( int singletag, int part, int tag ) const;
    bool ExistPartAndTag( int part, int tag ) const;
    void MakePartList( std::vector < int > & partvec ) const;

    int GetTag( const std::vector<int> & tags );
    int GetType( int part ) const;
    int GetPlate( int part ) const;
    int GetCopyIndex( int part ) const;
    int GetThickThin( int part ) const;
    double GetWmin( int part ) const;
    double GetUscale( int part ) const;
    double GetWscale( int part ) const;
    static int GetPart( const std::vector<int> & tags );
    int GetPart( int tag ) const;
    void GetPartData( vector < string > &gidvec, vector < int > &partvec, vector < int > &surfvec );

    std::map< std::vector<int>, int > GetSingleTagMap() const;
    unsigned int GetNumTags() const;

    void SetTagTable( const MeshTagTable &table, const vector< TMesh* > &tmv );

    void Report();

    vector < PGMesh* > m_MeshVec;
    list < PGPoint* > m_PointList;

    int m_ActiveMesh;


    // The parts, subsurfaces and tags of the mesh, as it was made.
    MeshTagTable m_TagTable;

    std::unordered_map< int, std::string > m_TagNames;
    std::unordered_map< int, std::string > m_TagIDs;
    std::vector< int > m_ThickVec;
    std::vector< int > m_TypeVec;
    std::vector< int > m_PlateVec;
    std::vector< int > m_CopyIndxVec;
    std::vector< double > m_WminVec;
    std::vector< double > m_UscaleVec;
    std::vector< double > m_WscaleVec;

    std::vector< std::vector<int> > m_TagKeys;
    std::map< std::vector<int>, int > m_SingleTagMap;

protected:

    vector< PGMesh* > m_GarbageMeshVec;
    vector< PGPoint* > m_GarbagePointVec;

};


// The tag files' faces of a PGMulti, coarse mesh first.
class PGTagFaceWriter : public MeshTagFaceWriter
{
public:
    PGTagFaceWriter( PGMulti &pgmulti ) : m_PGMulti( pgmulti )  {}

    void WritePartTag( FILE* file_id, int part, int tag ) override;
    void WriteParts( FILE* file_id, const vector < int > &parts ) override;

protected:
    PGMulti &m_PGMulti;
};


#endif
