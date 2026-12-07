//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//////////////////////////////////////////////////////////////////////
// FeaMeshMgr.h
// J.R. Gloudemans
//////////////////////////////////////////////////////////////////////

#if !defined(FeaMeshMgr_FeaMeshMgr__INCLUDED_)
#define FeaMeshMgr_FeaMeshMgr__INCLUDED_

#include "CfdMeshMgr.h"
#include "FeaStructure.h"
#include "FeaElement.h"
#include "AnalysisMgr.h"
#include "FeaMesh.h"

#include "StructureMgr.h"
#include "DrawObj.h"
#include "SimpleMeshSettings.h"
#include "Vec2d.h"

#include <unordered_map>
#include <cstdio>
#include <string>
#include <vector>

using namespace std;

enum
{
    SURFACE_FIX_POINT, BORDER_FIX_POINT, INTERSECT_FIX_POINT
};

typedef unordered_map < string, FeaMesh* > meshmaptype;

class FeaCount
{
public:
    FeaCount();
    unsigned long long int m_NumNodes;
    unsigned long long int m_NumEls;
    unsigned long long int m_NumTris;
    unsigned long long int m_NumQuads;
    unsigned long long int m_NumBeams;
};

//////////////////////////////////////////////////////////////////////
class FeaMeshMgrSingleton : public CfdMeshMgrSingleton
{
protected:
    FeaMeshMgrSingleton();
    //FeaMeshMgrSingleton( FeaMeshMgrSingleton const& copy );          // Not Implemented
    //FeaMeshMgrSingleton& operator=( FeaMeshMgrSingleton const& copy ); // Not Implemented

public:

    static FeaMeshMgrSingleton& getInstance()
    {
        static FeaMeshMgrSingleton instance;
        return instance;
    }

    virtual ~FeaMeshMgrSingleton();
    virtual void CleanUp() override;

    bool CoplanarSurfsMeshed() const override
    {
        return false;
    }

    virtual void CleanMeshMap();

    // The finished meshes are kept in a map of their own, one per structure, so emptying the
    // vehicle has to take those as well as the working state.
    void RenewMesh() override;

    virtual SimpleGridDensity* GetGridDensityPtr() override
    {
        if ( GetMeshPtr() )
        {
            return GetMeshPtr()->GetGridDensityPtr();
        }
        return nullptr;
    }

    virtual SimpleMeshCommonSettings* GetSettingsPtr() override
    {
        if ( GetMeshPtr() )
        {
            return (SimpleMeshCommonSettings* ) GetMeshPtr()->GetStructSettingsPtr();
        }
        return nullptr;
    }

    virtual SimpleAssemblySettings* GetAssemblySettingsPtr()
    {
        return &m_AssemblySettings;
    }

    virtual void SetActiveMesh( const string &struct_id );

    virtual FeaMesh* GetMeshPtr()
    {
        return m_ActiveMesh;
    }

    virtual FeaMesh* GetMeshPtr( const string &struct_id );

    virtual bool LoadSurfaces();
    virtual void LoadSkins();
    virtual void GenerateFeaMesh();

    // What the run produced, as a Results entry, in place of the CFD mesher's.
    void RecordResults() override;
    virtual void ExportFeaMesh( const string &structID );
    virtual void ExportCADFiles();
    virtual void TransferMeshSettings() override;
    virtual void IdentifyCompIDNames() override;
    virtual void TransferFeaData();
    virtual void TransferPropMatData();
    virtual void TransferSubSurfData() override;
    virtual vector < string > GetSimplePropertyIDVec();
    virtual bool CheckPropMat( vector < SimpleSubSurface > &ssvec, FeaMesh* mesh );
    virtual bool IndexAndCheckPropMat( FeaMesh* mesh );
    virtual void TransferBCData();
    virtual void MergeCoplanarParts();
    virtual void AddStructureSurfParts();
    virtual void AddStructureFixPoints();
    virtual void ForceSurfaceFixPoints( int surf_indx, vector < vec2d > &adduw ) override;
    virtual void AddStructureTrimPlanes();
    virtual void BuildMeshOrientationLookup();
    virtual void RemoveTrimTris() override;
    virtual void SetFixPointSurfaceNodes();
    virtual void SetFixPointBorderNodes() override;
    virtual void CheckFixPointIntersects() override;
    virtual void BuildFeaMesh();
    FeaElement* BuildFeaShellElement( int i, vector < SimpFace > &all_face_vec, const vector < int > &tri_surf_ind_vec, vector < vec3d > &node_vec, const vector < vec2d > &new_uw_vec, const vector < int > &new_uw_surf_ind_vec, bool highorder );
    virtual void CheckSubSurfBorderIntersect();
    virtual void CheckDuplicateSSIntersects();
    virtual void MergeFeaPartSSEdgeOverlap() override;
    virtual void RemoveSubSurfFeaTris();
    virtual void TagFeaNodes();
    void ElementNodeBases( int j, int nelem_loaded, const vector < int > &elem_node_start, PntNodeCloud &pnCloud, vector < int > &node_base );

    virtual void SetFeaMeshStructID( const string &struct_id )
    {
        if ( m_FeaStructID == struct_id )  // Already set, do nothing.
        {
            return;
        }

        m_FeaStructID = struct_id;
        SetActiveMesh( struct_id );

        if ( struct_id != m_IntersectStructID )
        {
            CleanUp(); // Cleans intersection information, not FeaMesh
            m_IntersectStructID = struct_id;
        }
    }

    // Update the structure this mesh is for.  Must be called from the thread that owns the
    // model, before the meshing thread starts: GenerateFeaMesh no longer does it itself.
    virtual void UpdateStructure();

    virtual string GetFeaMeshStructID()
    {
        return m_FeaStructID;
    }

    virtual string GetIntersectStructID()
    {
        return m_IntersectStructID;
    }

    virtual bool GetIntersectComplete()
    {
        return m_IntersectComplete;
    }

    virtual bool GetFeaMeshInProgress()
    {
        return m_FeaMeshInProgress;
    }
    virtual void SetFeaMeshInProgress( bool progress_flag )
    {
        m_FeaMeshInProgress = progress_flag;
    }

    virtual void SetCADOnlyFlag( bool cad_only_flag )
    {
        m_CADOnlyFlag = cad_only_flag;
    }

    virtual void TransferDrawObjData();

    virtual void UpdateDrawObjs() override;
    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec ) override;

    virtual void UpdateDisplaySettings() override;
    virtual void UpdateAssemblyDisplaySettings( const string &assembly_id );

    virtual const vector < SimpleFeaProperty >& GetSimplePropertyVec()
    {
        return m_SimplePropertyVec;
    }

    virtual const vector < SimpleFeaMaterial >& GetSimpleMaterialVec()
    {
        return m_SimpleMaterialVec;
    }

    virtual void ResetPropMatUse()
    {
        for ( int i = 0; i < m_SimplePropertyVec.size(); i++ )
        {
            m_SimplePropertyVec[ i ].m_Used = false;
        }
        for ( int i = 0; i < m_SimpleMaterialVec.size(); i++ )
        {
            m_SimpleMaterialVec[ i ].m_Used = false;
        }
    }

    virtual void MarkPropMatUsed( int indx )
    {
        m_SimplePropertyVec[ indx ].m_Used = true;
        m_SimpleMaterialVec[ m_SimplePropertyVec[ indx ].GetSimpFeaMatIndex() ].m_Used = true;
    }

    virtual void RegisterAnalysis() override;

    virtual Surf* GetFeaSurf( int FeaPartID, int surf_num );

    virtual void MeshUnMeshed( const vector < string > & idvec );
    virtual void CleanupMeshes( const vector < string > & idvec );
    virtual void ExportAssemblyMesh( const string &assembly_id );

    virtual void WriteAssemblyCalculix( const string &assembly_id, const FeaCount &feacount );
    virtual void WriteAssemblyCalculix( FILE* fp, const string &assembly_id, const FeaCount &feacount );
    virtual void WriteConnectionCalculix( FILE* fp, FeaConnection* conn );
    virtual void WriteCalculixMaterials( FILE* fp );

    virtual void WriteAssemblyNASTRAN( const string &assembly_id, const FeaCount &feacount, long long int connoffset );
    virtual void WriteAssemblyNASTRAN( FILE *dat_fp, FILE *bdf_header_fp, FILE *bdf_fp, FILE *nkey_fp, const string &assembly_id, const FeaCount &feacount, long long int connoffset );
    virtual void WriteConnectionNASTRAN( FILE* bdf_fp, FeaConnection* conn, int &connid );
    virtual void WriteNASTRANProperties( FILE* bdf_fp );
    virtual void WriteNASTRANMaterials( FILE* bdf_fp );

    virtual void WriteAssemblyGmsh( const string &assembly_id );
    virtual void WriteAssemblyGmsh( FILE* fp, const string &assembly_id );

    virtual void WriteAssemblySTL( const string &assembly_id );
    virtual void WriteAssemblySTL( FILE* fp, const string &assembly_id );

    virtual double ComputeWriteAssemblyMass( const string &assembly_id );
    virtual double ComputeWriteAssemblyMass( FILE* fp, const string &assembly_id );

    virtual void DetermineConnectionNodes( FeaConnection* conn, int &startnod, int &endnod );

    virtual void ModifyConnDO( FeaConnection* conn, vector < DrawObj* > connDO );

protected:

    virtual void GetMassUnit();

    vector < SimpleFeaProperty > m_SimplePropertyVec;
    vector < SimpleFeaMaterial > m_SimpleMaterialVec;

    bool m_FeaMeshInProgress;
    bool m_CADOnlyFlag; // Indicates that only meshing should be performed, but the surfaces are still exported

    string m_FeaStructID;

    string m_IntersectStructID;
    bool m_IntersectComplete;

    meshmaptype m_MeshPtrMap;

    FeaMesh* m_ActiveMesh;


    SimpleAssemblySettings m_AssemblySettings;
};

#define FeaMeshMgr FeaMeshMgrSingleton::getInstance()

#endif
