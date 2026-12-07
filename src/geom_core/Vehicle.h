//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Vehicle.h: interface for the Vehicle Class.
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#if !defined(VEHICLE_INCLUDED_)
#define VEHICLE_INCLUDED_

#define ATTR_WM_GROUP "_AttrWMGroup"
#define ATTR_WM_SHOW "_AttrWMShow"
#define ATTR_WM_TEXT "_AttrWMText"
#define ATTR_WM_TEXTSCALE "_AttrWMTextScale"
#define ATTR_WM_TEXTCOLOR "_AttrWMTextColor"
#define ATTR_WM_TEXTALPHA "_AttrWMTextAlpha"
#define ATTR_WM_EDGECOLOR "_AttrWMEdgeColor"
#define ATTR_WM_EDGEALPHA "_AttrWMEdgeAlpha"
#define ATTR_WM_FILLCOLOR "_AttrWMFillColor"
#define ATTR_WM_FILLALPHA "_AttrWMFillAlpha"
#define ATTR_VEH_NOTES "_AttrVehNotes"


#include "Parm.h"
#include "ParmContainer.h"
#include "ParmUndo.h"
#include "Geom.h"
#include "MessageMgr.h"
#include "DrawObj.h"
#include "LightMgr.h"
#include "DegenGeom.h"
#include "MeshCommonSettings.h"
#include "ClippingMgr.h"
#include "SnapTo.h"
#include "CADutil.h"
#include "XferSurf.h"
#include "MaterialMgr.h"
#include "WaveDragMgr.h"
#include "GroupTransformations.h"
#include "ResultsMgr.h"
#include "APIDefines.h"
#include "BndBox.h"
#include "GridDensity.h"
#include "TMesh.h"
#include "Vec3d.h"

#include <cassert>

#include <string>
#include <vector>
#include <stack>
#include <memory>
#include <cstdio>
#include <unordered_map>

// File versions must be integers.
#define MIN_FILE_VER 4 // Lowest file version number for 3.X vsp file
#define CURRENT_FILE_VER 5 // File version number for 3.X files that this executable writes

// We have not made substantial use of this flag to determine file compatibility issues.  However,
// its use will likely increase going forward.  Most parameters additions and file format changes
// can be made without incrementing the format number.  Increments should be used to ensure compatibility.
//
// 4 -- 3.0      Base 3.X file.
// 5 -- 3.17.1   Add support for scaling thickness of file-type airfoils.
//

#define DEFAULT_SET vsp::SET_TYPE::SET_SHOWN // Default set index

//==== Vehicle ====//
class Vehicle : public ParmContainer
{
public:

    Vehicle();
    virtual ~Vehicle();

    void Init();
    static void RunTestScripts();
    void Renew();

    void ParmChanged( Parm* parm_ptr, int type );
    static void UnDo();

    void Update( bool fullupdate = true );
    void UpdateManagers();
    void UpdateGeom( const string &geom_id );
    void ForceUpdate( int dirtyflag = GeomBase::NONE );
    static void UpdateGUI();
    static int RunScript( const string & file_name, const string & function_name = "main" );

    void SetGeomMapDirtyFlag( bool f )
    {
        m_GeomMapDirtyFlag = f;
    }
    bool GetGeomMapDirtyFlag()
    {
        return m_GeomMapDirtyFlag;
    }

    void ChangeGeomID( const string &oldid, const string &newid );

    Geom* FindGeom( const string & geom_id );
    vector< Geom* > FindGeomVec( const vector< string > & geom_id_vec );

    string CreateGeom( const GeomType & type );
    string AddGeom( const GeomType & type );
    string AddGeom( Geom* add_geom );
    string AddMeshGeom( int normal_set, int degen_set = vsp::SET_NONE, bool suppressdisks = false, bool skipnegflipnormal = false, int n_ref = 0, bool checkFlat = false, const string & singleGeomID = string() );
    string AddMeshGeom( BndBox & bbox, int normal_set, int degen_set = vsp::SET_NONE, bool suppressdisks = false, bool skipnegflipnormal = false, int n_ref = 0, bool checkFlat = false, const string & singleGeomID = string() );

    void SetSavedXSec( XSec * xSec );
    XSec * GetSavedXSec();
    void DeleteSavedXSec();
    void SetSavedXSecCurve( XSecCurve * xSecCurve );
    XSecCurve * GetSavedXSecCurve();
    void DeleteSavedXSecCurve();

    // Copying a curve replaces whatever the clipboard held.
    void SaveXSecCurve( XSecCurve * source );
    // The curve a paste takes: the copied curve, or the curve of the copied section.
    XSecCurve * GetXSecCurveToPaste();

    vector< TMesh* > CreateTMeshVec( int normal_set );
    vector< TMesh* > CreateTMeshVec( const vector < string > &geom_vec );
    vector< TMesh* > CreateTMeshVec( const string &geomid );

    vector< TMesh* > CreateTMeshVec( int normal_set, BndBox & bbox );
    vector< TMesh* > CreateTMeshVec( const vector < string > &geom_vec, BndBox & bbox );
    vector< TMesh* > CreateTMeshVec( const string &geomid, BndBox & bbox );

    vector< TetraMassProp* > CreateTetraMassPropVec( int set );
    vector< TetraMassProp* > CreateTetraMassPropVec( const string &geomid );

    virtual void AddTopContainerIDs( vector< string > & container_ids );

    //==== Get All Geoms (Does NOT Return Collapsed Geoms if check_display_flag == true) ====//
    vector< string > GetGeomVec( bool check_display_flag = false );
    vector< Geom* > GetGeomStoreVec();
    vector < int > GetDegenGeomTypeVec( int set_index );
    void AddActiveGeom( const string & id );
    void SetActiveGeom( const string & id );
    void SetActiveGeomVec( vector< string > const & geom_id_vec )    { m_ActiveGeom = geom_id_vec; }
    void ClearActiveGeom()                                           { m_ActiveGeom.clear(); }
    vector< string > GetActiveGeomVec()                              { return m_ActiveGeom; }
    vector< Geom* > GetActiveGeomPtrVec()                            { return FindGeomVec( m_ActiveGeom ); }

    bool IsGeomActive( const string & geom_id );
    void ReorderActiveGeom( int direction );
    void ReorderGeom( const string &geom_id, int action );
    void ReparentActiveGeom( int direction );

    void CutActiveGeomVec();
    void DeleteActiveGeomVec();
    void CopyActiveGeomVec();
    void DeleteGeomVec( const vector<string> & del_vec );

    // As above, first handling each Clone of the removed Geoms per clone_delete
    // (vsp::CLONE_DELETE_TYPE) while the originals still exist.
    void CutActiveGeomVec( int clone_delete );
    void DeleteActiveGeomVec( int clone_delete );
    void DeleteGeomVec( const vector<string> & del_vec, int clone_delete );

    // Clones of these Geoms that are not themselves in the list.
    vector< string > FindClonesOf( const vector<string> & geom_id_vec );

    // FindClonesOf, followed recursively through Clones of Clones.
    vector< string > FindAllClonesOf( const vector<string> & geom_id_vec );

    // A Clone of each, keeping the hierarchy among them.  Returns the new IDs.
    vector< string > CloneGeomVec( const vector<string> & geom_id_vec, const string & name_suffix = "_Clone" );

    // Swaps a Clone for a full copy of the Geom it shows, keeping the Clone's ID, name and
    // place in the tree.  Returns that ID, or an empty string on failure.
    string ReplaceCloneGeom( const string & clone_id );
    void AddTopGeomID( const string & geom_id, const string &insert_after_id = string() );
    void RemoveTopGeomID( const string & geom_id );
    void CutGeomVec( const vector<string> & cut_vec );
    void CutGeomVec( const vector<string> & cut_vec, int clone_delete );
    void RemoveGeomVecFromHierarchy( const vector<string> & cut_vec );
    void DeleteClipBoard();
    vector< string > PasteClipboard();
    bool IDinClipboard( const string & id );
    vector< string > CopyGeomVec( const vector<string> & geom_vec );

    // Replaces a Fuselage with a Stack of the same shape, in the Fuselage's place in the tree
    // and under its ID.  Returns that ID, or an empty string if it cannot be converted.
    string ConvertFuselageToStack( const string & fuse_id );

    // Makes a Stack of the same surface as an MDC_BOD, and answers its ID, or an empty string if it cannot be made.
    // Where replace_flag is set the Stack goes in the MDC_BOD's place in the model, under its name and with its
    // children, subsurfaces, structures, mesh sources, textures and attributes, and the MDC_BOD is deleted.  Where it
    // is not set the Stack is added beside the MDC_BOD, which is left as it was.  No ID is kept.
    string ConvertMdcBodToStack( const string & mdc_bod_id, bool replace_flag );

    // Makes a Wing of the same surfaces as an MDC_FIN, and answers its ID and the IDs of the Clones of it that make the
    // rest of the surfaces; answers none if they cannot be made.  Where replace_flag is set the Wing and its Clones go
    // in the MDC_FIN's place in the model, under its name, and it is deleted; its children, structures, mesh sources,
    // textures and attributes go to the Wing, except for those on a surface the Wing does not have.  Where it is not
    // set they are added beside the MDC_FIN, which is left as it was.  No ID is kept.
    vector< string > ConvertMdcFinToWing( const string & finset_id, bool replace_flag );

    void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );

    //==== Geom Sets ====//
    void SetNumUserSets( int nuset );
    void SetSetName( int index, const string& name );
    vector< string > GetSetNameVec( bool includeNone = false );
    void ShowOnlySet( int index );
    void NoShowSet( int index );
    void ShowSet( int index );
    vector< string > GetGeomSet( int index );
    vector< string > GetGeomsInBothSets( int set_a, int set_b );
    string GetGeomSetAttrColl( int index );

    void SetNormalDisplayType( int index );
    void SetDegenDisplayType( int index );

    void HideAllExcept( const string& id );
    void HideAll();

    void CopyPasteSet(int copyIndex, int pasteIndex);

    //==== Geom Type Data =====//
    int GetNumGeomTypes()                                    { return ( int )m_GeomTypeVec.size(); }
    int GetNumFixedGeomTypes();
    GeomType GetGeomType( int index );

    BndBox GetBndBox()                                        { return m_BBox; }
    BndBox GetScaleIndependentBndBox()                        { return m_ScaleIndependentBBox; }
    void UpdateBBox();
    bool GetVisibleBndBox( BndBox &b );
    bool GetBndBoxSet( int set, BndBox &b );
    bool GetBndBoxSet( int set, double & xmin_out, double & ymin_out, double & zmin_out, double & xlen_out, double & ylen_out, double & zlen_out );
    bool GetScaleIndependentBBoxSet( int set, BndBox &b );
    bool GetScaleIndependentBBoxSet( int set, double & xmin_out, double & ymin_out, double & zmin_out, double & xlen_out, double & ylen_out, double & zlen_out );

    xmlNodePtr EncodeXml( xmlNodePtr & node, int set );
    xmlNodePtr DecodeXml( xmlNodePtr & node );

    xmlNodePtr DecodeXmlGeomsOnly( xmlNodePtr & node );

    bool ExistMesh( int set );
    bool ExistType( int set, int geomtype );
    bool ExistGeomType( int set, int geomtype );

    vector < string > GetPtCloudGeoms();

    // replace_model: once the file is found to be a model, renew this one and take the file's name.
    int ReadXMLFile( const string & file_name, bool replace_model = false );
    int ReadXMLFileGeomsOnly( const string & file_name );

    void SetVSP3FileName( const string & f_name );
    string GetVSP3FileName()                                { return m_VSP3FileName; }
    int GetFileVersion() const                                    { return m_FileOpenVersion; }
    void MakeRelativePath( string & fname );
    void MakeAbsolutePath( string & fname );

    void SetupPaths();

    string GetExePath()                                     { return m_ExePath; }
    string GetHomePath()                                    { return m_HomePath; }
    string GetHelpPath()                                    { return m_HelpPath; }
    string GetVSPAEROPath()                                 { return m_VSPAEROPath; }
    string GetVSPAEROCmd()                                  { return m_VSPAEROCmd; }
    string GetVIEWERCmd()                                   { return m_VIEWERCmd; }
    string GetLOADSCmd()                                    { return m_LOADSCmd; }

    bool CheckForVSPAERO( const string & path );
    bool SetVSPAEROPath( const string & path );

    bool CheckForHelp( const string & path );
    bool SetHelpPath( const string & path );

    bool GetVSPAEROFound()                                  { return m_VSPAEROFound; }
    bool GetVIEWERFound()                                   { return m_VIEWERFound; }
    bool GetLOADSFound()                                    { return m_LOADSFound; } // Not yet used.

    //==== Get Script Dir to Write Scripts ====//
    string GetWriteScriptDir()                              { return m_CustomScriptDirs[0]; }
    vector < string > GetCustomScriptDirs()                 { return m_CustomScriptDirs; }

    //=== Export Files ===//
    // Return Mesh Geom ID if the export generates a mesh, otherwise return an
    // empty string. This facilitates deleting the generated mesh from the API.
    string ExportFile( const string & file_name, int write_set, int degen_set, int subsFlag, int file_type, bool useMode, const string &modeID );
    bool WriteXMLFile( const string & file_name, int set );
    void WriteXSecFile( const string & file_name, int write_set, bool useMode, const string& modeID );
    void WritePLOT3DFile( const string & file_name, int write_set, bool useMode, const string &modeID );
    string WriteSTLFile( const string & file_name, int write_set, int subsFlag, bool useMode, const string &modeID );
    string WriteTaggedMSSTLFile( const string & file_name, int write_set, int subsFlag, bool useMode, const string &modeID );
    string WriteFacetFile( const string & file_name, int write_set, int subsFlag, bool useMode, const string &modeID );
    string WriteTRIFile( const string & file_name, int write_set, int subsFlag, bool useMode, const string &modeID );
    string WriteOBJFile( const string & file_name, int write_set, int subsFlag, bool useMode, const string &modeID );
    string WriteVSPGeomFile( const string & file_name, int write_set, int degen_set, int subsFlag, bool useMode, const string &modeID, bool half_flag = false, bool hideset = true, bool suppressdisks = false );
    string WriteNascartFiles( const string & file_name, int write_set, int subsFlag, bool useMode, const string &modeID );
    string WriteGmshFile( const string & file_name, int write_set, int subsFlag, bool useMode, const string &modeID );
    void WriteX3DFile( const string & file_name, int write_set, bool useMode, const string &modeID );
    static void WriteX3DMaterial( xmlNodePtr node, const Material * material );
    void WriteX3DViewpoints( xmlNodePtr node );

    static void WriteX3DViewpointProps( xmlNodePtr node, const string &orients, const string &cents, const string &posits, const string &sfov, const string &name );
    void WritePovRayFile( const string & file_name, int write_set, bool useMode, const string &modeID );
    void WriteSTEPFile( const string & file_name, int write_set, bool useMode, const string &modeID );

    void WriteSTEPFile( const string & file_name, int write_set, bool labelID,
                        bool labelName, bool labelSurfNo, bool labelSplitNo, bool labelAirfoilPart, int delimType );
    void WriteStructureSTEPFile( const string & file_name );
    void WriteIGESFile( const string & file_name, int write_set, bool useMode, const string &modeID );
    void WriteIGESFile( const string &file_name, int write_set, int lenUnit, bool splitSubSurfs, bool splitSurfs,
                        bool toCubic, double toCubicTol, bool trimTE, bool mergeLETE, bool labelID, bool labelName,
                        bool labelSurfNo, bool labelSplitNo, bool labelAirfoilPart, int delimType );
    void WriteStructureIGESFile( const string & file_name );
    void WriteStructureIGESFile( const string & file_name, int feaMeshStructIndex, bool splitSurfs,
                        bool toCubic, double toCubicTol, bool labelID, bool labelName,
                        bool labelSurfNo, bool labelSplitNo, bool labelAirfoilPart, int delimType );

    void WriteBEMFile( const string & file_name, int write_set, bool useMode, const string &modeID );
    void WriteAirfoilFile( const string & file_name, int write_set, bool useMode, const string &modeID );
    void WriteDXFFile( const string & file_name, int write_set, bool useMode, const string &modeID );
    void WriteSVGFile( const string & file_name, int write_set, bool useMode, const string &modeID );
    void WritePMARCFile( const string & file_name, int write_set, bool useMode, const string &modeID );

    void WriteVehProjectionLinesDXF( FILE * file_name, const BndBox &dxfbox );
    void WriteVehProjectionLinesSVG( xmlNodePtr root, const BndBox &svgbox );

    vector < vec3d > ControlSurfaceHingeLine( const string & id, int isurf );
    void WriteControlSurfaceFile( const string & file_name, const vector < string > &gidvec, const vector < int > &partvec, const vector < int > &surfvec, vector < string > &all_fnames );

    vector< vector < vec3d > > GetVehProjectionLines( int view, const vec3d &offset );

    virtual void SetVehProjectVec3d( const vector < vector < vec3d > > &polyvec, int dir_index )
    {
        m_VehProjectVec3d[dir_index] = polyvec;
    }
    virtual vector < vector < vec3d > >  GetVehProjectVec3d( int dir_index )
    {
        return m_VehProjectVec3d[dir_index];
    }

    // nthread surfaces are split at once.  The list comes out the same however many there are.
    void FetchXFerSurfs( const vector < string > & geomvec, vector< XferSurf > &xfersurfs, int n_ref = 0, bool splitjoin = true, bool symcut = false, bool cfdcaps = false,
                         int nthread = 1 );
    void FetchXFerSurfs(int normal_set, int degen_set, vector< XferSurf > &xfersurfs, int n_ref = 0, bool splitjoin = true, bool symcut = false, bool cfdcaps = false,
                        int nthread = 1 );
    //==== Computation File Names ====//
    string getExportFileName( int type );
    void setExportFileName( int type, const string &f_name );
    void resetExportFileNames();

    bool getExportCompGeomTxtFile() const                    { return m_exportCompGeomTxtFile(); }
    void setExportCompGeomTxtFile( bool b )            { m_exportCompGeomTxtFile.Set( b ); }
    bool getExportCompGeomCsvFile() const                    { return m_exportCompGeomCsvFile(); }
    void setExportCompGeomCsvFile( bool b )            { m_exportCompGeomCsvFile.Set( b ); }

    bool getExportDegenGeomCsvFile( ) const                  { return m_exportDegenGeomCsvFile(); }
    bool getExportDegenGeomMFile( ) const                    { return m_exportDegenGeomMFile(); }
    void setExportDegenGeomCsvFile( bool b )           { m_exportDegenGeomCsvFile.Set( b ); }
    void setExportDegenGeomMFile( bool b )             { m_exportDegenGeomMFile.Set( b ); }

    //==== Import Files ====//
    string ImportFile( const string & file_name, int file_type );

    string ImportV2File( const string & file_name );

    //Comp Geom
    string CompGeom( int set, int degenset, int halfFlag, int intSubsFlag = 1, bool hideset = true, bool suppressdisks = false, bool useMode = false, const string &modeID = string(), int n_ref = 0, const vector < string > & sub_vec = vector < string > (), const string & singleGeomID = string() );
    string CompGeomAndFlatten( int set, int halfFlag, int intSubsFlag = 1, int degenset = vsp::SET_NONE, bool hideset = true, bool suppressdisks = false, bool useMode = false, const string &modeID = string(), int n_ref = 0, const vector < string > & sub_vec = vector < string > (), const string & singleGeomID = string() );
    string MassProps( int set, int degen_set, int numSlices, int idir = vsp::X_DIR, bool hidegeom = true, bool writefile = true, bool useMode = false, const string &modeID = string() );
    string MassPropsAndFlatten( int set, int degen_set, int numSlices, int idir = vsp::X_DIR, bool hidegeom = true, bool writefile = true, bool useMode = false, const string &modeID = string() );
    string PSlice( int set, int numSlices, const vec3d &norm, bool autoBoundsFlag, double start, double end, bool measureduct, bool useMode, const string &modeID );
    string PSliceAndFlatten( int set, int numSlices, const vec3d &norm, bool autoBoundsFlag, double start, double end, bool measureduct, bool useMode, const string &modeID );

    //==== Degenerate Geometry ====//
    void CreateDegenGeom( int set, bool useMode, const string &modeID );
    vector< DegenGeom > GetDegenGeomVec()    { return m_DegenGeomVec; }
    string WriteDegenGeomFile();
    void ClearDegenGeom()   { m_DegenGeomVec.clear(); }
    string CreateDegenGeomMesh( int set );

    //=== Surface API ===//
    string ExportSurfacePatches( int set );

    CfdMeshSettings* GetCfdSettingsPtr()
    {
        return &m_CfdSettings;
    }

    IntersectSettings* GetISectSettingsPtr()
    {
        return &m_ISectSettings;
    }

    virtual GridDensity* GetCfdGridDensityPtr()
    {
        return &m_CfdGridDensity;
    }

    ClippingMgr* GetClippinMgrPtr()
    {
        return &m_ClippingMgr;
    }

    SnapTo* GetSnapToPtr()
    {
        return &m_SnapTo;
    }

    // ==== Getter for GroupTransformations ==== //
    GroupTransformations* GetGroupTransformationsPtr()
    {
        return &m_GroupTransformations;
    }

    virtual vec3d GetXSecLineColor()                    { return m_XSecLineColor; }
    virtual void SetXSecLineColor( const vec3d &color )        { m_XSecLineColor = color; }

    double ComputeStructuresScaleFactor();

    // The length unit of the structures' analysis unit system, or -1.
    int GetStructLenUnit();

    // The length unit the structures' own geometry is in: the model's, when it is known, and
    // otherwise the analysis unit, which the structures then take the model to be in.
    int GetStructGeomLenUnit();

    // ===== Getter for Blank NameValData ==== //
    NameValData* GetBlankNvd()
    {
        return &(m_BlankNvd);
    }

    void SetExperimental( bool f )
    {
        m_ExperimentalFlag = f;
    }

    bool GetExperimental()
    {
        return m_ExperimentalFlag;
    }

    //==== Mass Properties ====//
    vec3d m_IxxIyyIzz;
    vec3d m_IxyIxzIyz;
    vec3d m_CG;
    double m_TotalMass;

    IntParm m_NumMassSlices;
    IntParm m_MassSliceDir;
    BoolParm m_DrawCgFlag;
    string m_LastMassMeshID;
    BoolParm m_UseModeMassFlag;

    IntParm m_NumPlanerSlices;
    BoolParm m_UseModePlanarSlicesFlag;
    BoolParm m_AutoBoundsFlag;
    Parm m_PlanarStartLocation;
    Parm m_PlanarEndLocation;
    IntParm m_PlanarAxisType;
    BoolParm m_PlanarMeasureDuct;

    Parm m_BbXLen;
    Parm m_BbYLen;
    Parm m_BbZLen;
    Parm m_BbXMin;
    Parm m_BbYMin;
    Parm m_BbZMin;

    Parm m_ScaleIndependentBbXLen;
    Parm m_ScaleIndependentBbYLen;
    Parm m_ScaleIndependentBbZLen;
    Parm m_ScaleIndependentBbXMin;
    Parm m_ScaleIndependentBbYMin;
    Parm m_ScaleIndependentBbZMin;

    IntParm m_STEPLenUnit;
    Parm m_STEPTol;
    BoolParm m_STEPSplitSurfs;
    BoolParm m_STEPSplitSubSurfs;
    BoolParm m_STEPMergePoints;
    BoolParm m_STEPToCubic;
    Parm m_STEPToCubicTol;
    BoolParm m_STEPTrimTE;
    BoolParm m_STEPMergeLETE;
    BoolParm m_STEPExportPropMainSurf;

    BoolParm m_STEPLabelID;
    BoolParm m_STEPLabelName;
    BoolParm m_STEPLabelSurfNo;
    BoolParm m_STEPLabelSplitNo;
    BoolParm m_STEPLabelAirfoilPart;
    IntParm m_STEPLabelDelim;

    IntParm m_STEPStructureExportIndex;
    Parm m_STEPStructureTol;
    BoolParm m_STEPStructureSplitSurfs;
    BoolParm m_STEPStructureMergePoints;
    BoolParm m_STEPStructureToCubic;
    Parm m_STEPStructureToCubicTol;

    BoolParm m_STEPStructureLabelID;
    BoolParm m_STEPStructureLabelName;
    BoolParm m_STEPStructureLabelSurfNo;
    BoolParm m_STEPStructureLabelSplitNo;
    BoolParm m_STEPStructureLabelAirfoilPart;
    IntParm m_STEPStructureLabelDelim;

    IntParm m_IGESLenUnit;
    BoolParm m_IGESSplitSurfs;
    BoolParm m_IGESSplitSubSurfs;
    BoolParm m_IGESToCubic;
    Parm m_IGESToCubicTol;
    BoolParm m_IGESTrimTE;
    BoolParm m_IGESMergeLETE;
    BoolParm m_IGESExportPropMainSurf;

    BoolParm m_IGESLabelID;
    BoolParm m_IGESLabelName;
    BoolParm m_IGESLabelSurfNo;
    BoolParm m_IGESLabelSplitNo;
    BoolParm m_IGESLabelAirfoilPart;
    IntParm m_IGESLabelDelim;

    IntParm m_IGESStructureExportIndex;
    BoolParm m_IGESStructureSplitSurfs;
    BoolParm m_IGESStructureToCubic;
    Parm m_IGESStructureToCubicTol;

    BoolParm m_IGESStructureLabelID;
    BoolParm m_IGESStructureLabelName;
    BoolParm m_IGESStructureLabelSurfNo;
    BoolParm m_IGESStructureLabelSplitNo;
    BoolParm m_IGESStructureLabelAirfoilPart;
    IntParm m_IGESStructureLabelDelim;

    //==== DXF Export ====//
    IntParm m_DXFLenUnit;
    BoolParm m_DXFProjectionFlag;
    Parm m_DXFTessFactor;
    BoolParm m_DXFAllXSecFlag;
    BoolParm m_DXFColorFlag;
    int m_ColorCount;
    IntParm m_DXF2DView;
    IntParm m_DXF2D3DFlag;
    IntParm m_DXF4View1;
    IntParm m_DXF4View2;
    IntParm m_DXF4View3;
    IntParm m_DXF4View4;
    IntParm m_DXF4View1_rot;
    IntParm m_DXF4View2_rot;
    IntParm m_DXF4View3_rot;
    IntParm m_DXF4View4_rot;

    //==== SVG Export ====//
    IntParm m_SVGLenUnit;
    IntParm m_SVGSet;
    Parm m_Scale;
    BoolParm m_SVGProjectionFlag;
    Parm m_SVGTessFactor;
    BoolParm m_SVGAllXSecFlag;
    IntParm m_SVGView;
    IntParm m_SVGView1;
    IntParm m_SVGView2;
    IntParm m_SVGView3;
    IntParm m_SVGView4;
    IntParm m_SVGView1_rot;
    IntParm m_SVGView2_rot;
    IntParm m_SVGView3_rot;
    IntParm m_SVGView4_rot;

    // DesignVarMgr
    IntParm m_WorkingXDDMType;
    Parm m_WorkingDVMin;
    Parm m_WorkingDVMax;

    // FitModelMgr
    BoolParm m_SelectOneFlag;
    BoolParm m_SelectBoxFlag;
    IntParm m_SurfIndx;
    IntParm m_UType;
    IntParm m_WType;
    Parm m_UTargetPt;
    Parm m_WTargetPt;

    // ProjectionMgr
    IntParm m_TargetType;
    BoolParm m_TargetHullFlag;
    IntParm m_BoundaryType;
    BoolParm m_BoundaryHullFlag;
    BoolParm m_DiskSegmentBreakdownFlag;
    IntParm m_DirectionType;
    Parm m_XComp;
    Parm m_YComp;
    Parm m_ZComp;

    // ManageViewScreen
    IntParm m_ViewportSizeXValue;
    IntParm m_ViewportSizeYValue;
    Parm m_CORXValue;
    Parm m_CORYValue;
    Parm m_CORZValue;
    Parm m_PanXPosValue;
    Parm m_PanYPosValue;
    Parm m_ZoomValue;
    Parm m_XRotationValue;
    Parm m_YRotationValue;
    Parm m_ZRotationValue;

    bool m_ViewDirty;

    // True while the camera writes its own state to the view Parms, which need not be sent back.
    bool m_ViewFromCamera;

    // ScreenshotScreen
    FractionParm m_NewRatioValue;
    IntParm m_NewWidthValue;
    IntParm m_NewHeightValue;
    BoolParm m_TransparentBGFlag;
    BoolParm m_AutoCropFlag;

    // VectorScreenshotScreen
    IntParm m_VecFileType;
    BoolParm m_VecAutoCropFlag;
    BoolParm m_VecScaleToPageFlag;
    Parm m_VecPageWidth;
    Parm m_VecPageHeight;
    IntParm m_VecPageUnits;

    // UserParmScreen
    Parm m_UserParmVal;
    Parm m_UserParmMin;
    Parm m_UserParmMax;

    // AdvancedLinkScreen

    BoolParm m_AdvLinkGenDefName;
    BoolParm m_AdvLinkDefNameContainer;
    BoolParm m_AdvLinkDefNameGroup;
    BoolParm m_AdvLinkDefNameAlias;

    // ManageBackgroundScreen
    FractionParm m_BGWidthScaleValue;
    FractionParm m_BGHeightScaleValue;
    FractionParm m_BGXOffsetValue;
    FractionParm m_BGYOffsetValue;

    string m_BEMPropID;

    IntParm m_AFExportType;
    Parm m_AFWTessFactor;
    BoolParm m_AFAppendGeomIDFlag;
    string m_AFFileDir;

    BoolParm m_STLMultiSolid;
    BoolParm m_STLExportPropMainSurf;

    BoolParm m_UseModeCompGeomFlag;
    BoolParm m_UseModeExportFlag;
    BoolParm m_UseModeDegenGeomFlag;

    // The Mode each of the UseMode flags selects
    string m_CompGeomModeID;
    string m_MassPropModeID;
    string m_DegenGeomModeID;
    string m_PlanarSlicesModeID;
    string m_ExportModeID;

    BoolParm m_exportCompGeomTxtFile;
    BoolParm m_exportCompGeomCsvFile;
    BoolParm m_exportDegenGeomCsvFile;
    BoolParm m_exportDegenGeomMFile;

    IntParm m_DegenGeomMeshType;

    Parm m_AxisLength;
    Parm m_TextSize;
    IntParm m_MeasureLenUnit;


    IntParm m_StructModelUnit;
    IntParm m_StructUnit;

    BoolParm m_CopySetsWithGeomsFlag;

    IntParm m_NumUserSets;

    // Attribute Explorer Screen

    BoolParm m_AttrCaseSensitivity;
    BoolParm m_AttrBoolButtonParm;

    // Vehicle Note Screen

    BoolParm m_ShowNotesScreenParm;

protected:

    virtual void SetExportPropMainSurf( bool b );

    unordered_map < string, Geom* > m_GeomStoreMap;                 // All Geom Ptrs
    bool m_GeomMapDirtyFlag;

    vector< DegenGeom > m_DegenGeomVec;         // Vector of components in degenerate representation
    vector< DegenPtMass > m_DegenPtMassVec;

    vector < vector < vector < vec3d > > > m_VehProjectVec3d; // Vector of projection lines for each view direction (x, y, or z)

    vector< string > m_ActiveGeom;              // Currently Active Geoms
    vector< string > m_TopGeom;                 // Top (no Parent) Geom IDs
    vector< string > m_ClipBoard;               // Clipboard IDs

    XSec * m_SavedXSec;
    XSecCurve * m_SavedXSecCurve;

    vector< string > m_SetNameVec;

    vector< AttributeCollection* > m_SetAttrCollVec;

    NameValData m_BlankNvd;

    vector< GeomType > m_GeomTypeVec;

    bool m_UpdatingBBox;
    BndBox m_BBox;                              // Bounding Box Around All Geometries
    BndBox m_ScaleIndependentBBox;

    void SetApplyAbsIgnoreFlag( const vector< string > &g_vec, bool val );

    //==== Primary file name ====//
    string m_VSP3FileName;

    //==== Export Files ====//
    unordered_map< int, string > m_ExportFileNames;

    // File Version Number
    int m_FileOpenVersion;

    string m_ExePath;
    string m_HomePath;
    string m_HelpPath;
    string m_VSPAEROPath;
    string m_VSPAEROCmd;
    string m_VIEWERCmd;
    string m_LOADSCmd;
    vector< string > m_CustomScriptDirs;

    bool m_VSPAEROFound;
    bool m_VIEWERFound;
    bool m_LOADSFound;

    IntersectSettings m_ISectSettings;

    CfdMeshSettings m_CfdSettings;
    CfdGridDensity m_CfdGridDensity;

    ClippingMgr m_ClippingMgr;
    SnapTo m_SnapTo;

    // Class to handle group transformations
    GroupTransformations m_GroupTransformations;

    // Color of lines in XSecViewScreen
    vec3d m_XSecLineColor;

    // Flag to enable experimetnal options from command line.
    bool m_ExperimentalFlag;

    // Default Vehicle Attributes
    void AddDefaultAttributes();

private:

    // Erase and free a Geom without touching the hierarchy.  Only DeleteGeomVec calls this,
    // after RemoveGeomVecFromHierarchy has detached it.
    void DeleteGeom( const string & geom_id );

    // Handles each Clone of these Geoms per clone_delete.  Returns these plus any Clones to
    // delete with them.
    vector< string > SettleClonesOf( const vector<string> & geom_id_vec, int clone_delete );


    void Wype();
};


#endif // !defined(VEHICLE_INCLUDED_)
