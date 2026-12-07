//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// GeometryAnalysisMgr.h
//
// Rob McDonald
//////////////////////////////////////////////////////////////////////

#if !defined(GEOMETRYANALYSISMGR__INCLUDED_)
#define GEOMETRYANALYSISMGR__INCLUDED_

#include "ParmContainer.h"
#include "Parm.h"
#include "TMesh.h"
#include "DrawObj.h"
#include "MaterialMgr.h"
#include "GeomInterface.h"
#include "AuxiliaryGeom.h"
#include "BndBox.h"
#include "Vec3d.h"
#include <string>
#include <unordered_map>
#include <vector>

class AuxiliaryGeom;
class JointRole;

class GeometryAnalysisCase : public ParmContainer
{
public:

    GeometryAnalysisCase();
    ~GeometryAnalysisCase();

    void Update();
    void UpdateTargetTypes();
    void UpdateExtentType();
    void GetExtentTypes( vector < int > &types ) const;
    void UpdateDirection();

    void AddAzEl( double az, double el );
    void RemoveAzEl( int indx );
    void RemoveAllAzEl();
    void RenameParms();

    string GetPrimaryName() const;
    string GetSecondaryName() const;
    bool UsesSecondary() const;

    vector< TMesh* > GetPrimaryTMeshVec();
    vector< TMesh* > GetPrimaryTMeshVec( BndBox & bbox );
    vector< TetraMassProp* > GetPrimaryTetraMassPropVec();
    vector< TMesh* > GetSecondaryTMeshVec();
    vector< TMesh* > GetHingeSecondaryTMeshVec();

    BndBox GetPrimaryScaleIndependentBBox() const;

    bool GetPrimaryTwoPtSideContactPtsNormal( vec3d &p1, vec3d &p2, vec3d &normal );
    bool GetPrimaryContactPointVecNormal( vector < vec3d > &ptvec, vec3d &normal );
    bool GetPrimaryCG( vec3d &cgnom, vector < vec3d > &cgbounds );
    AuxiliaryRole* GetPrimaryAuxiliaryGeom() const;
    bool GetPrimaryPtNormalMeanContactPtPivotAxisCG( vec3d &pt, vec3d &normal, vec3d &ptaxis, vec3d &axis, bool &usepivot, double &mintheta, double &maxtheta, vec3d &cgnom, vector < vec3d > &cgbounds ) const;


    JointRole* GetSecondaryTranslatingJoint( bool &min_set, double &start, bool &max_set, double &end ) const;
    bool GetDisplacement( double dist, vec3d &dstart, vec3d &disp );
    void HandleDispersion( const vec3d &disp, vector < vec3d > & dispvec );
    bool GetSecondaryPt( vector < vec3d > &pt_vec, vector < TMesh* > & fov_vec );
    bool GetSecondaryPtNormal( vec3d &pt, vec3d &normal );
    bool GetSecondarySideContactPtRollAxisNormal( vec3d &pt, vec3d &axis, vec3d &normal, int &ysign );
    bool GetSecondaryPtNormalMeanContactPivotAxis( vec3d &pt, vec3d &normal, vec3d &ptaxis, vec3d &axis, bool &usepivot, double &mintheta, double &maxtheta );
    bool GetSecondaryPtNormalAftAxleAxis( double thetabogie, vec3d &pt, vec3d &normal, vec3d &ptaxis, vec3d &axis );
    bool GetSecondaryPtNormalFwdAxleAxis( double thetabogie, vec3d &pt, vec3d &normal, vec3d &ptaxis, vec3d &axis );
    bool GetSecondarySpreadTri( vec3d &pt, vec3d &axis, vector < vec3d > &t, int &flip );

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    string Evaluate();

    vec3d weightdist( const vec3d &cg, const vector < vec3d > &ptvec, const vec3d &normal );
    double tipback( const vec3d &cg, const vec3d &normal, const vec3d &ptaxis, const vec3d &axis, vec3d &p0, vec3d &p1 );
    double tipover( const vec3d &cg, const vec3d &normal, const vec3d &ptaxis, const vec3d &axis, vec3d &p0, vec3d &p1 );

    void ShowBoth();
    void ShowOnlyBoth();
    void ShowPrimary();
    void ShowOnlyPrimary();
    void ShowSecondary();
    void ShowOnlySecondary();

    void AssignTMeshDO( TMesh *tm, const Material & mat, const vec3d & color, int indx );
    void UpdateDrawObj_PostAnalysis();
    void UpdateDrawObj_Live();

    void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );

    string MakeMeshGeom();

    static bool IsFileType( int file_type );
    string GetFileName( int file_type ) const;
    void SetFileName( int file_type, const string &fname );
    string GetDefaultFileName( int file_type ) const;

    string m_GroupName;

    IntParm m_PrimarySet;
    IntParm m_PrimaryType; // Mode, Set, or Geom
    string m_PrimaryModeID;
    string m_PrimaryGeomID;

    IntParm m_SecondarySet;
    IntParm m_SecondaryType; // Set or Geom
    string m_SecondaryGeomID;
    string m_DirectionGeomID;

    Parm m_SecondaryZGround;

    BoolParm m_SecondaryCCWFlag;

    BoolParm m_PolyVisibleFlag;
    vector< string > m_CutoutVec;

    BoolParm m_DiscreteVisibilityFlag;
    vector < Parm* > m_VizAzimuthVec;
    vector < Parm* > m_VizElevationVec;

    Parm m_SecondaryX;
    Parm m_SecondaryY;
    Parm m_SecondaryZ;

    IntParm m_ExtentType;
    Parm m_DispX;
    Parm m_DispY;
    Parm m_DispZ;

    BoolParm m_SymmRotX;
    BoolParm m_SymmRotY;
    BoolParm m_SymmRotZ;

    Parm m_RotXp;
    Parm m_RotYp;
    Parm m_RotZp;

    Parm m_RotXn;
    Parm m_RotYn;
    Parm m_RotZn;

    Parm m_Azimuth;
    Parm m_Elevation;
    Parm m_N2RefractionIndex;

    // Wetted Area and Volume
    BoolParm m_HalfMeshFlag;
    BoolParm m_UseSubSurfFlag;

    // Area Slice and Mass Prop
    IntParm m_NumSlices;
    IntParm m_SliceDir;
    BoolParm m_AutoBoundsFlag;
    Parm m_PlanarStartLocation;
    Parm m_PlanarEndLocation;
    BoolParm m_PlanarMeasureDuct;

    // Projection
    BoolParm m_TargetHullFlag;
    BoolParm m_BoundaryEnableFlag;
    BoolParm m_BoundaryHullFlag;
    BoolParm m_DiskSegmentBreakdownFlag;
    IntParm m_DirectionType;

    // Legacy file output
    BoolParm m_CompGeomTxtFileFlag;
    BoolParm m_CompGeomCsvFileFlag;
    BoolParm m_SliceTxtFileFlag;
    BoolParm m_ProjAreaCsvFileFlag;
    BoolParm m_MassPropTxtFileFlag;

    IntParm m_GeometryAnalysisType;

    string m_LastResult;
    Parm m_LastResultValue;

    // File names set for the legacy files, by file type.  A type with none uses its default.
    unordered_map< int, string > m_FileNames;

    vector< TMesh* > m_TMeshVec;
    vector< TMesh* > m_SliceTMeshVec;
    vector < vec3d > m_LinePtsVec;
    vector < vec3d > m_PointsVec;


    vector < DrawObj > m_MeshResultDO_vec;
    DrawObj m_LineResultDO;
    DrawObj m_PointResultDO;

    DrawObj m_SecondaryVizPointDO;
};


class GeometryAnalysisMgrSingleton
{
protected:
    GeometryAnalysisMgrSingleton();

public:

    static GeometryAnalysisMgrSingleton& getInstance()
    {
        static GeometryAnalysisMgrSingleton instance;
        return instance;
    }

    virtual ~GeometryAnalysisMgrSingleton();

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    void Renew();
    void Wype();

    virtual void Update();

    string EvaluateAll();

    void AddTopContainerIDs( vector< string > & container_ids );


    string AddGeometryAnalysis();
    void DeleteGeometryAnalysis( const string &id );
    void DeleteGeometryAnalysis( int indx );
    void DeleteAllGeometryAnalyses();

    GeometryAnalysisCase * GetGeometryAnalysis( int indx ) const;
    GeometryAnalysisCase * GetGeometryAnalysis( const string &id ) const;
    int GetGeometryAnalysisIndex( const string &id ) const;

    vector < GeometryAnalysisCase* > GetAllGeometryAnalyses() const            { return m_GeometryAnalysisVec; };
    vector < string > GetAllGeometryAnalysesIDVec() const;

    // Active case for visualization.  This is the source of truth; the GUI browser
    // selection reflects it, and the API sets it without any GUI dependency.
    void SetActiveGeometryAnalysisID( const string &id )    { m_ActiveGeometryAnalysisID = id; }
    string GetActiveGeometryAnalysisID() const              { return m_ActiveGeometryAnalysisID; }


protected:
    vector < GeometryAnalysisCase* > m_GeometryAnalysisVec;

    string m_ActiveGeometryAnalysisID;

};

#define GeometryAnalysisMgr GeometryAnalysisMgrSingleton::getInstance()

#endif
