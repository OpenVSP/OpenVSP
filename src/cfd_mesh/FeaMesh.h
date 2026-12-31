//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//
// Created by Rob McDonald on 9/13/22.
//

#ifndef VSP_TOP_FEAMESH_H
#define VSP_TOP_FEAMESH_H

#include "FeaElement.h"
#include "SimpleMeshSettings.h"
#include "SimpleSubSurface.h"
#include "SimpleBC.h"
#include "DrawObj.h"
#include "Vec2d.h"
#include "Vec3d.h"
#include "VspSurf.h"
#include <cstdio>
#include <string>
#include <vector>

void CloseNASTRAN( FILE *dat_fp, FILE *bdf_header_fp, FILE *bdf_fp, FILE *nkey_fp );

class PartTrim
{
public:
    bool CullPtByTrimGroup( const vec3d &pt, int isymm, double tol );


    // Groups of trimming planes.
    vector < vec3d > m_TrimPt;
    vector < vec3d > m_TrimNorm;
    vector < VspSurf > m_TrimSurf;
    int m_TrimSymm;
};

class FixPoint
{
public:
    vector < vec3d > m_Pnt;              // Vector 3D coordinates for FeaFixPoints
    bool m_OnBody;
    vec2d m_UW;                          // UW coordinates for FeaFixPoints
    int m_FeaPartIndex;                  // FixPoint FeaPart index
    int m_FeaParentPartIndex;
    vector < int > m_BorderFlag;         // Indicates if the FixPoint lies on a surface, border, or intersection
    vector < vector < int > > m_SurfInd; // Vector of FeaFixPoint parent surface index, corresponding to index in m_SurfVec (Note: not the surf ID)
    bool m_PtMassFlag;
    double m_PtMass;
    vector < int > m_NodeIndex;          // Index of node in mesh.

    vector < vector < long long int > > m_SpiderIndex;
};

class FeaMesh
{
public:
    FeaMesh( const string & struct_id );
    ~FeaMesh();

    void Cleanup();

    string GetID()   { return m_ID; }

    virtual SimpleGridDensity* GetGridDensityPtr()
    {
        return &m_FeaGridDensity;
    }

    virtual SimpleFeaMeshSettings* GetStructSettingsPtr()
    {
        return &m_StructSettings;
    }


    virtual bool FeaDataAvailable();
    virtual void SetAllDisplayFlags( bool flag );
    virtual void UpdateDrawObjs();
    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec, SimpleFeaMeshSettings* st_settings );

    virtual void UpdateDisplaySettings();

    virtual vector < string > GetDrawBrowserNameVec()
    {
        return m_DrawBrowserNameVec;
    }

    virtual vector < int > GetDrawBrowserIndexVec()
    {
        return m_DrawBrowserPartIndexVec;
    }

    virtual vector < bool > GetDrawElementFlagVec()
    {
        return m_DrawElementFlagVec;
    }

    virtual void SetDrawElementFlag( int index, bool flag );

    virtual vector < bool > GetDrawCapFlagVec()
    {
        return m_DrawCapFlagVec;
    }

    virtual void SetDrawCapFlag( int index, bool flag );

    // Look the parts' and subsurfaces' property IDs up in a list of property IDs.
    virtual void IndexFeaProperties( const vector < string > & prop_id_vec );

    // The indices into m_FeaElementVec of each part's elements and of each subsurface's
    // elements, in order.
    void IndexElements( vector < vector < int > > &part_elems, vector < vector < int > > &ss_elems );
    // Split a list of element indices by part surface number or by beam chain, keeping their order.
    void SplitBySurf( const vector < int > &elems, int nsurf, vector < vector < int > > &surf_elems );
    void SplitByChain( const vector < int > &elems, int nchain, vector < vector < int > > &chain_elems );

    // The indices into m_FeaNodeVec of the nodes with one tag, by tag, and of the nodes with none,
    // in order.  OnlyTagNodes merges the two into the nodes HasOnlyTag( tag ) accepts.
    void IndexNodesByTag( vector < vector < int > > &single_nodes, vector < int > &untagged_nodes );
    static void OnlyTagNodes( long long int tag, const vector < vector < int > > &single_nodes, const vector < int > &untagged_nodes, vector < int > &nodes );

    virtual void ExportFeaMesh();

    virtual void WriteCalculix();
    virtual void WriteCalculix( FILE* fp );
    virtual void WriteCalculixHeader( FILE* fp );
    virtual void WriteCalculixNodes( FILE* fp );
    virtual void WriteCalculixElements( FILE* fp );
    virtual void WriteCalculixBCs( FILE* fp );
    virtual void WriteCalculixProperties( FILE* fp );

    // Write the nodes or elements at the given indices, formatted in chunks side by side; element k
    // is numbered first_id + k.
    void WriteCalculixNodeList( FILE* fp, const vector < int > &nodes, long long int noffset );
    void WriteCalculixElementList( FILE* fp, const vector < int > &elems, int first_id, long long int noffset, long long int eoffset );

    virtual void WriteNASTRAN();
    virtual void WriteNASTRAN( FILE *dat_fp, FILE *bdf_header_fp, FILE *bdf_fp, FILE *nkey_fp );
    virtual void WriteNASTRANHeader( FILE* dat_fp );
    virtual void WriteNASTRANNodes( FILE* dat_fp, FILE* bdf_fp, FILE* nkey_fp, int &set_cnt );
    virtual void WriteNASTRANSPC1( FILE *bdf_fp );
    virtual void WriteNASTRANElements( FILE* dat_fp, FILE* bdf_fp, FILE* nkey_fp, int &set_cnt );

    // Write the nodes or elements at the given indices, formatted in chunks side by side; element k
    // is numbered first_id + k.
    void WriteNASTRANNodeList( FILE* bdf_fp, const vector < int > &nodes, long long int noffset );
    void WriteNASTRANElementList( FILE* bdf_fp, const vector < int > &elems, int first_id, int property_id, long long int noffset, long long int eoffset );

    virtual void WriteGmsh();
    virtual void WriteGmsh( FILE* fp );
    static void WriteGmshHeader( FILE* fp );
    virtual void WriteGmshNames( FILE* fp );
    virtual void WriteGmshNodes( FILE* fp );
    virtual void WriteGmshElements( FILE* fp, int & ele_cnt );

    virtual void WriteSTL();
    virtual void WriteSTL( FILE* fp );

    // Was protected.
    virtual void WriteNASTRANSet( FILE* dat_fp, FILE* nkey_fp, int & set_num, const vector < long long int > &set_ids, const string &set_name, const long long int &offset );

    virtual void ComputeWriteMass();
    virtual void ComputeWriteMass( FILE* fp );

    virtual FixPoint* GetFixPointByID( const string &id );

    // This is a duplicate of SurfaceIntersectionMgr::m_SimpleSubSurfaceVec
    // We need this to access the subsurface name and property index post-mesh generation.
    // Copying the full data structure is overkill, but it requires less maintenance.
    vector < SimpleSubSurface > m_SimpleSubSurfaceVec;

    SimpleFeaMeshSettings m_StructSettings;
    SimpleFeaGridDensity m_FeaGridDensity;

    string m_StructName;

    double m_TotalMass;
    string m_MassUnit;

    // Scale factor for OpenVSP model to FEA Output length conversion.
    double m_LenScale;

    bool m_MeshReady;

    unsigned long long int m_NumFeaParts;
    unsigned long long int m_NumFeaFixPoints;
    unsigned long long int m_NumFeaTrimParts;
    unsigned long long int m_NumFeaSubSurfs;

    vector < string > m_FeaPartNameVec;
    vector < string > m_FeaPartIDVec;
    vector < int > m_FeaPartTypeVec;
    vector < int > m_FeaPartNumSurfVec;
    vector < int > m_FeaPartKeepDelShellElementsVec;
    vector < bool > m_FeaPartCreateBeamElementsVec;
    vector < int > m_FeaPartPropertyIndexVec;
    vector < int > m_FeaPartCapPropertyIndexVec;
    vector < int > m_FeaPartNumChainsVec;
    vector < int > m_FeaSubSurfNumChainsVec;
    vector < string > m_FeaPartPropertyIDVec;
    vector < string > m_FeaPartCapPropertyIDVec;

    unsigned long long int m_NumNodes;
    unsigned long long int m_NumEls;
    unsigned long long int m_NumTris;
    unsigned long long int m_NumQuads;
    unsigned long long int m_NumBeams;

    vector < string > m_DrawBrowserNameVec;
    vector < int > m_DrawBrowserPartIndexVec;
    vector < bool > m_DrawElementFlagVec;
    vector < bool > m_FixPointFeaPartFlagVec;
    vector < bool > m_DrawCapFlagVec;

    vector< FeaElement* > m_FeaElementVec;

    vector < FeaNode* > m_FeaOffBodyFixPointNodeVec;

    vector < FeaNode* > m_FeaNodeVec;
    vector < bool > m_FeaNodeVecUsed;

    vector < FixPoint > m_FixPntVec; // Fix point data map.
    int m_FixPtOffset;

    // Groups of trimming planes.
    vector < PartTrim > m_TrimVec;

    vector < SimpleBC > m_BCVec;

    // m_PartSurfOrientation[i][j] == GetFeaSurf(i,j)->GetFeaElementOrientation()
    vector < vector < vec3d > > m_PartSurfOrientation;


// Was private.
    bool m_MeshDOUpToDate;
    vector< DrawObj > m_FeaTriElementDO;
    vector< DrawObj > m_FeaQuadElementDO;
    vector< DrawObj > m_CapFeaElementDO;
    vector< DrawObj > m_FeaNodeDO;
    vector< DrawObj > m_ElOrientationDO;
    vector< DrawObj > m_CapNormDO;
    vector< DrawObj > m_SSTriElementDO;
    vector< DrawObj > m_SSQuadElementDO;
    vector< DrawObj > m_SSCapFeaElementDO;
    vector< DrawObj > m_SSFeaNodeDO;
    vector< DrawObj > m_SSElOrientationDO;
    vector< DrawObj > m_SSCapNormDO;
    DrawObj m_BCNodeDO;

    // DrawObj m_FeaSpiderNodeDO;

private:
    string m_ID;

};



#endif //VSP_TOP_FEAMESH_H
