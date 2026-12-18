//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// MeshCommonSettings.cpp
//
//////////////////////////////////////////////////////////////////////

#include "MeshCommonSettings.h"
#include "Vehicle.h"
#include "IDMgr.h"
#include "VehicleMgr.h"
#include "XmlUtil.h"
#include <cassert>

/////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////

MeshCommonSettings::MeshCommonSettings() : ParmContainer()
{
    m_Name = "";
}

MeshCommonSettings::~MeshCommonSettings()
{
}

void MeshCommonSettings::InitCommonParms( bool curveFlagDefault )
{
    m_DrawMeshFlag.Init( "DrawMeshFlag", "DrawMesh", this, true, 0, 1 );
    m_ColorFacesFlag.Init( "ColorTagsFlag", "DrawMesh", this, true, 0, 1 );
    // The saved name is left alone so old files still find it.
    m_ColorTagReason.Init( "ColorReasonFlag", "DrawMesh", this, vsp::TAG, vsp::TAG, vsp::QUALITY_LENGTH );

    m_ParallelMeshFlag.Init( "ParallelMeshFlag", "Global", this, true, 0, 1 );
    m_ParallelMeshFlag.SetDescript( "Mesh the surfaces on several threads" );

    m_SplitJoinSurfsFlag.Init( "SplitJoinSurfsFlag", "Global", this, false, 0, 1 );
    m_SplitJoinSurfsFlag.SetDescript( "Cut wings and bodies into patches chosen for the feature they carry" );

    m_SplitJoinAngle.Init( "SplitJoinAngle", "Global", this, CFDSharpAngle( CFD_SHARP_TOL ), 0.0, 180.0 );
    m_SplitJoinAngle.SetDescript( "Angle a surface must turn through at a patch joint for split and join to cut it there (deg)" );

    m_DrawBorderFlag.Init( "DrawBorderFlag", "DrawMesh", this, curveFlagDefault, 0, 1 );
    m_DrawIsectFlag.Init( "DrawIsectFlag", "DrawMesh", this, curveFlagDefault, 0, 1 );
    m_DrawJoinFlag.Init( "DrawJoinFlag", "DrawMesh", this, curveFlagDefault, 0, 1 );
    m_DrawJoinFlag.SetDescript( "Draw the creases left inside a patch where split and join put pieces together" );

    m_DrawCurveFlag.Init( "DrawCurveFlag", "DrawMesh", this, true, 0, 1 );
    m_DrawPntsFlag.Init( "DrawPntsFlag", "DrawMesh", this, true, 0, 1 );

    m_IntersectSubSurfs.Init( "IntersectSubSurfs", "Global", this, true, 0, 1 );
    m_IntersectSubSurfs.SetDescript( "Flag to intersect subsurfaces" );

    m_DemoteSurfsCubicFlag.Init( "DemoteSurfsCubicFlag", "Global", this, false, false, true );
    m_DemoteSurfsCubicFlag.SetDescript( "Flag to Demote All Higher Order Surfaces to Cubic Before Intersecting" );

    m_CubicSurfTolerance.Init( "CubicSurfTolerance", "Global", this, 1e-6, 1e-12, 1e12 );
    m_CubicSurfTolerance.SetDescript( "Tolerance Used When Demoting Higher Order Surfaces to Cubic" );

    m_ConvertToQuadsFlag.Init( "ConvertToQuadsFlag", "Global", this, false, false, true );
    m_ConvertToQuadsFlag.SetDescript( "Flag to convert mesh to quads" );

    m_HighOrderElementFlag.Init( "HighOrderElementFlag", "Global", this, false, false, true );
    m_HighOrderElementFlag.SetDescript( "Flag to promote to high order elements" );

    m_FarCompFlag.Init( "FarComp", "FarField", this, false, 0, 1 );
    m_FarMeshFlag.Init( "FarMesh", "FarField", this, false, 0, 1 );
    m_HalfMeshFlag.Init( "HalfMesh", "FarField", this, false, 0, 1 );

    //Symmetry Plane Splitting Default Value: OFF
    m_SymSplittingOnFlag.Init( "SymmetrySplitting", "FarField", this, false, 0, 1 );
}

/////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////

IntersectSettings::IntersectSettings() : MeshCommonSettings()
{
    m_Name = "SurfaceIntersectSettings";

    m_DrawSourceWakeFlag.Init( "DrawSourceWake", "DrawMesh", this, true, 0, 1 );

    m_SelectedSetIndex.Init( "Set", "Global", this, DEFAULT_SET, vsp::SET_NONE, vsp::MAX_NUM_SETS );
    m_SelectedSetIndex.SetDescript( "Selected set for operation" );

    m_SelectedDegenSetIndex.Init( "DegenSet", "Global", this, vsp::SET_NONE, vsp::SET_NONE, vsp::MAX_NUM_SETS );
    m_SelectedDegenSetIndex.SetDescript( "Selected degen set for operation" );

    m_UseMode.Init( "UseMode", "Global", this, false, false, true );
    m_UseMode.SetDescript( "Flag to control whether modes are used instead of sets." );

    m_CADLenUnit.Init( "CADLenUnit", "ExportIntersect", this, vsp::LEN_FT, vsp::LEN_MM, vsp::LEN_YD );
    m_STEPTol.Init( "STEPTol", "ExportIntersect", this, 1e-6, 1e-12, 1e12 );
    m_STEPTol.SetDescript( "Tolerance written to STEP files, and the tolerance trimmed CAD curves are built to" );
    m_STEPMergePoints.Init( "STEPMergePoints", "ExportIntersect", this, false, 0, 1 );
    m_STEPRepresentation.Init( "STEPRepresentation", "ExportIntersect", this, vsp::STEP_BREP, vsp::STEP_SHELL, vsp::STEP_BREP );

    m_CADLabelID.Init( "CADLabelID", "ExportIntersect", this, true, 0, 1 );
    m_CADLabelName.Init( "CADLabelName", "ExportIntersect", this, true, 0, 1 );
    m_CADLabelSurfNo.Init( "CADLabelSurfNo", "ExportIntersect", this, true, 0, 1 );
    m_CADLabelDelim.Init( "CADLabelDelim", "ExportIntersect", this, vsp::DELIM_COMMA, vsp::DELIM_COMMA, vsp::DELIM_NUM_TYPES - 1 );
    m_CADLabelSplitNo.Init( "CADLabelSplitNo", "ExportIntersect", this, true, 0, 1 );

    m_ExportFileFlags.resize( vsp::INTERSECT_NUM_FILE_NAMES );
    m_ExportFileFlags[vsp::INTERSECT_IGES_FILE_NAME].Init( "IGES_Export", "ExportIntersect", this, true, 0, 1 );
    m_ExportFileFlags[vsp::INTERSECT_STEP_FILE_NAME].Init( "STEP_Export", "ExportIntersect", this, true, 0, 1 );

    m_ExportFileNames.resize( vsp::INTERSECT_NUM_FILE_NAMES );

    m_DrawRawFlag.Init( "DrawRawFlag", "DrawMesh", this, false, 0, 1 );
    m_DrawCubicFlag.Init( "DrawCubicFlag", "DrawMesh", this, true, 0, 1 );
    m_DrawCubicFlag.SetDescript( "Draw intersection curves as the cubics written to trimmed CAD files" );

    InitCommonParms( true );

}

IntersectSettings::~IntersectSettings()
{
}

void IntersectSettings::ResetToInitVals()
{
    MeshCommonSettings::ResetToInitVals();

    // The Mode this named is gone.  The export file names are left alone: they are worked
    // out from the model file name, and Vehicle::Init does that as it names the new model.
    m_ModeID = string();
}

xmlNodePtr IntersectSettings::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr structsettingnode = xmlNewChild( node, nullptr, BAD_CAST m_Name.c_str(), nullptr );

    XmlUtil::AddStringNode( structsettingnode, "ModeID", m_ModeID );

    MeshCommonSettings::EncodeXml( structsettingnode );

    return structsettingnode;
}

xmlNodePtr IntersectSettings::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr structsettingnode = XmlUtil::GetNode( node, m_Name.c_str(), 0 );
    if ( structsettingnode )
    {
        m_ModeID = IDMgr.RemapRefID( XmlUtil::FindString( structsettingnode, "ModeID", m_ModeID ) );

        MeshCommonSettings::DecodeXml( structsettingnode );
    }

    return structsettingnode;
}

string IntersectSettings::GetExportFileName( int type )
{
    if ( type >= 0 && type < vsp::INTERSECT_NUM_FILE_NAMES )
    {
        return m_ExportFileNames[type];
    }

    return string();
}

void IntersectSettings::SetExportFileName( const string &fn, int type )
{
    if ( type >= 0 && type < vsp::INTERSECT_NUM_FILE_NAMES )
    {
        m_ExportFileNames[type] = fn;
    }
}

void IntersectSettings::ResetExportFileNames( const string& basename )
{
    string base = basename;

    int pos = base.find( ".vsp3" );
    if ( pos >= 0 )
    {
        base.erase( pos, base.length() - 1 );
    }

    const char *suffix[] = { ".igs", ".stp" };

    for ( int i = 0 ; i < vsp::INTERSECT_NUM_FILE_NAMES; i++ )
    {
        m_ExportFileNames[i] = base;
        m_ExportFileNames[i].append( suffix[i] );
    }
}

BoolParm* IntersectSettings::GetExportFileFlag( int type )
{
    assert( type >= 0 && type < vsp::INTERSECT_NUM_FILE_NAMES );

    return &m_ExportFileFlags[type];
}

void IntersectSettings::SetAllFileExportFlags( bool flag )
{
    for ( int i = 0 ; i < vsp::INTERSECT_NUM_FILE_NAMES; i++ )
    {
        m_ExportFileFlags[i] = flag;
    }
}

void IntersectSettings::SetFileExportFlag( int type, bool flag )
{
    if ( type >= 0 && type < vsp::INTERSECT_NUM_FILE_NAMES )
    {
        m_ExportFileFlags[type] = flag;
    }
}

vector < string > IntersectSettings::GetExportFileNames()
{
    return m_ExportFileNames;
}

/////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////

CfdMeshSettings::CfdMeshSettings() : MeshCommonSettings()
{
    m_Name = "CFDMeshSettings";

    m_DrawSourceWakeFlag.Init( "DrawSourceWake", "DrawMesh", this, true, 0, 1 );
    m_DrawFarFlag.Init( "DrawFarField", "DrawMesh", this, true, 0, 1 );
    m_DrawFarPreFlag.Init( "DrawFarFieldPreview", "DrawMesh", this, true, 0, 1 );
    m_DrawSymmFlag.Init( "DrawSymmetryPlane", "DrawMesh", this, true, 0, 1 );
    m_DrawBadFlag.Init( "DrawBadElementsFlag", "DrawMesh", this, true, 0, 1 );
    m_DrawWakeFlag.Init( "DrawWake", "DrawMesh", this, true, 0, 1 );

    m_FarManLocFlag.Init( "FarManualLoc", "FarField", this, false, 0, 1 );
    m_FarAbsSizeFlag.Init( "FarAbsSize", "FarField", this, false, 0, 1 );

    m_FarXScale.Init( "FarXScale", "FarField", this, 4.0, 1.0, 1.0e12 );
    m_FarXScale.SetDescript( "Far field X scale" );

    m_FarYScale.Init( "FarYScale", "FarField", this, 4.0, 1.0, 1.0e12 );
    m_FarYScale.SetDescript( "Far field Y scale" );

    m_FarZScale.Init( "FarZScale", "FarField", this, 4.0, 1.0, 1.0e12 );
    m_FarZScale.SetDescript( "Far field Z scale" );

    m_FarLength.Init( "FarLength", "FarField", this, 4.0, 1.1, 1.0e12 );
    m_FarLength.SetDescript( "Far field length" );
    m_FarWidth.Init( "FarWidth", "FarField", this, 4.0, 1.0, 1.0e12 );
    m_FarWidth.SetDescript( "Far field width" );
    m_FarHeight.Init( "FarHeight", "FarField", this, 4.0, 1.1, 1.0e12 );
    m_FarHeight.SetDescript( "Far field height" );

    m_FarXLocation.Init( "FarXLocation", "FarField", this, 0.0, -1.0e12, 1.0e12 );
    m_FarXLocation.SetDescript( "Far field X location" );

    m_FarYLocation.Init( "FarYLocation", "FarField", this, 0.0, -1.0e12, 1.0e12 );
    m_FarYLocation.SetDescript( "Far field Y location" );

    m_FarZLocation.Init( "FarZLocation", "FarField", this, 0.0, -1.0e12, 1.0e12 );
    m_FarZLocation.SetDescript( "Far field Z location" );

    m_POGSNRef.Init( "POGSNRef", "Global", this, 0, 0, 6 );
    m_POGSNRef.SetDescript( "Number of tessellation refinements for POGS surface output" );

    m_RelCurveTol.Init( "RelCurveTol", "Global", this, 0.005, 1e-5, 1.0 );
    m_RelCurveTol.SetDescript( "Relative tolerance on the intersection curves of POGS files, as a "
                               "fraction of a segment's length" );

    m_TopoInteriorFlag.Init( "TopoInteriorFlag", "Global", this, true, 0, 1 );
    m_TopoInteriorFlag.SetDescript( "Find the triangles inside other components from the topology of the intersection curves" );

    m_SelectedSetIndex.Init( "Set", "Global", this, DEFAULT_SET, vsp::SET_NONE, vsp::MAX_NUM_SETS );
    m_SelectedSetIndex.SetDescript( "Selected set for operation" );

    m_SelectedDegenSetIndex.Init( "DegenSet", "Global", this, vsp::SET_NONE, vsp::SET_NONE, vsp::MAX_NUM_SETS );
    m_SelectedDegenSetIndex.SetDescript( "Selected set for degen operation" );

    m_UseMode.Init( "UseMode", "Global", this, false, false, true );
    m_UseMode.SetDescript( "Flag to control whether modes are used instead of sets." );

    m_ExportFileFlags[ vsp::CFD_DAT_FILE_NAME ].Init( "DAT_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_KEY_FILE_NAME ].Init( "KEY_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_OBJ_FILE_NAME ].Init( "OBJ_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_POLY_FILE_NAME ].Init( "POLY_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_STL_FILE_NAME ].Init( "STL_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_TRI_FILE_NAME ].Init( "TRI_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_GMSH_FILE_NAME ].Init( "GMSH_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_TKEY_FILE_NAME ].Init( "TKEY_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_FACET_FILE_NAME ].Init( "FACET_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_VSPGEOM_FILE_NAME ].Init( "VSPGEOM_Export", "ExportCFD", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::CFD_POGS_FILE_NAME ].Init( "POGS_Export", "ExportCFD", this, false, 0, 1 );

    InitCommonParms( false );

    m_ExportFileNames.resize( vsp::CFD_NUM_FILE_NAMES );
}

CfdMeshSettings::~CfdMeshSettings()
{
}

void CfdMeshSettings::ResetToInitVals()
{
    MeshCommonSettings::ResetToInitVals();

    // The Geom standing in for the far field, and the Mode, are both gone.  Left behind,
    // the far field ID names a Geom that no longer exists.  The export file names are left
    // alone: they are worked out from the model file name, and Vehicle::Init does that as
    // it names the new model.
    m_FarGeomID = string();
    m_ModeID = string();
}

xmlNodePtr CfdMeshSettings::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr cfdsettingnode = xmlNewChild( node, nullptr, BAD_CAST m_Name.c_str(), nullptr );

    XmlUtil::AddStringNode( cfdsettingnode, "FarGeomID", m_FarGeomID );
    XmlUtil::AddStringNode( cfdsettingnode, "ModeID", m_ModeID );

    MeshCommonSettings::EncodeXml( cfdsettingnode );

    return cfdsettingnode;
}

xmlNodePtr CfdMeshSettings::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr cfdsettingnode = XmlUtil::GetNode( node, m_Name.c_str(), 0 );
    if ( cfdsettingnode )
    {
        m_FarGeomID = IDMgr.RemapRefID( XmlUtil::FindString( cfdsettingnode, "FarGeomID", m_FarGeomID ) );
        m_ModeID = IDMgr.RemapRefID( XmlUtil::FindString( cfdsettingnode, "ModeID", m_ModeID ) );

        MeshCommonSettings::DecodeXml( cfdsettingnode );
    }

    return cfdsettingnode;
}

void CfdMeshSettings::ReadV2File( xmlNodePtr &root )
{
    // TODO: Complete ReadV2File Functions

    m_FarXScale = XmlUtil::FindDouble( root, "CFD_Far_Field_Scale_X", m_FarXScale() );
    m_FarYScale = XmlUtil::FindDouble( root, "CFD_Far_Field_Scale_Y", m_FarYScale() );
    m_FarZScale = XmlUtil::FindDouble( root, "CFD_Far_Field_Scale_Z", m_FarZScale() );

    m_HalfMeshFlag = !! ( XmlUtil::FindInt( root, "CFD_Half_Mesh_Flag", m_HalfMeshFlag() ) );
    m_FarMeshFlag = !! ( XmlUtil::FindInt( root, "CFD_Far_Mesh_Flag", m_FarMeshFlag() ) );
    m_FarAbsSizeFlag = !! ( XmlUtil::FindInt( root, "CFD_Far_Abs_Size_Flag", m_FarAbsSizeFlag() ) );
    m_FarManLocFlag = !! ( XmlUtil::FindInt( root, "CFD_Far_Man_Loc_Flag", m_FarManLocFlag() ) );
    m_FarCompFlag = !! ( XmlUtil::FindInt( root, "CFD_Far_Comp_Flag", m_FarCompFlag() ) );

    string fargeom = XmlUtil::FindString( root, "CFD_Far_Geom_PtrID", m_FarGeomID );
    if ( fargeom != "0" )
    {
        m_FarGeomID = IDMgr.ForceRemapID( fargeom , 10 );
    }

    SetFileExportFlag( vsp::CFD_STL_FILE_NAME, !!XmlUtil::FindInt( root, "CFD_Stl_File_Flag", GetExportFileFlag( vsp::CFD_STL_FILE_NAME )->Get() ) );
    SetFileExportFlag( vsp::CFD_POLY_FILE_NAME, !!XmlUtil::FindInt( root, "CFD_Poly_File_Flag", GetExportFileFlag( vsp::CFD_POLY_FILE_NAME )->Get() ) );
    SetFileExportFlag( vsp::CFD_TRI_FILE_NAME, !!XmlUtil::FindInt( root, "CFD_Tri_File_Flag", GetExportFileFlag( vsp::CFD_TRI_FILE_NAME )->Get() ) );
    SetFileExportFlag( vsp::CFD_OBJ_FILE_NAME, !!XmlUtil::FindInt( root, "CFD_Obj_File_Flag", GetExportFileFlag( vsp::CFD_OBJ_FILE_NAME )->Get() ) );
    SetFileExportFlag( vsp::CFD_DAT_FILE_NAME, !!XmlUtil::FindInt( root, "CFD_Dat_File_Flag", GetExportFileFlag( vsp::CFD_DAT_FILE_NAME )->Get() ) );
    SetFileExportFlag( vsp::CFD_KEY_FILE_NAME, !!XmlUtil::FindInt( root, "CFD_Key_File_Flag", GetExportFileFlag( vsp::CFD_KEY_FILE_NAME )->Get() ) );
    SetFileExportFlag( vsp::CFD_GMSH_FILE_NAME, !!XmlUtil::FindInt( root, "CFD_Gmsh_File_Flag", GetExportFileFlag( vsp::CFD_GMSH_FILE_NAME )->Get() ) );
    SetFileExportFlag( vsp::CFD_FACET_FILE_NAME, !!XmlUtil::FindInt( root, "CFD_Facet_File_Flag", GetExportFileFlag( vsp::CFD_FACET_FILE_NAME )->Get() ) );
}

string CfdMeshSettings::GetExportFileName( int type )
{
    if ( type >= 0 && type < vsp::CFD_NUM_FILE_NAMES )
    {
        return m_ExportFileNames[type];
    }

    return string();
}

void CfdMeshSettings::SetExportFileName( const string &fn, int type )
{
    if ( type >= 0 && type < vsp::CFD_NUM_FILE_NAMES )
    {
        m_ExportFileNames[type] = fn;
    }
}

void CfdMeshSettings::ResetExportFileNames( const string& basename )
{
    string base = basename;

    int pos = base.find( ".vsp3" );
    if ( pos >= 0 )
    {
        base.erase( pos, base.length() - 1 );
    }

    const char *suffix[] = {".stl", ".poly", ".tri", ".obj", "_NASCART.dat", "_NASCART.key", ".msh", ".tkey", ".facet", ".vspgeom", ".i.tri" };

    for ( int i = 0 ; i < vsp::CFD_NUM_FILE_NAMES ; i++ )
    {
        m_ExportFileNames[i] = base;
        m_ExportFileNames[i].append( suffix[i] );
    }
}

vector < string > CfdMeshSettings::GetExportFileNames()
{
    return m_ExportFileNames;
}

BoolParm* CfdMeshSettings::GetExportFileFlag( int type )
{
    assert( type >= 0 && type < vsp::CFD_NUM_FILE_NAMES );

    return &m_ExportFileFlags[type];
}

void CfdMeshSettings::SetAllFileExportFlags( bool flag )
{
    for ( int i = 0 ; i < vsp::CFD_NUM_FILE_NAMES ; i++ )
    {
        m_ExportFileFlags[i] = flag;
    }
}

void CfdMeshSettings::SetFileExportFlag( int type, bool flag )
{
    if ( type >= 0 && type < vsp::CFD_NUM_FILE_NAMES )
    {
        m_ExportFileFlags[type] = flag;
    }
}

/////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////

StructSettings::StructSettings() : MeshCommonSettings()
{
    m_Name = "StructSettings";

    InitCommonParms( false );
    // Convert to quads should default to ON for structures.
    m_ConvertToQuadsFlag.Set( true );
    // High order elements should default to ON for structures.
    m_HighOrderElementFlag.Set( true );

    m_ExportFileFlags[ vsp::FEA_MASS_FILE_NAME ].Init( "MASS_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_NASTRAN_FILE_NAME ].Init( "NASTRAN_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_NKEY_FILE_NAME ].Init( "NKEY_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_CALCULIX_FILE_NAME ].Init( "CALCULIX_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_STL_FILE_NAME ].Init( "STL_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_GMSH_FILE_NAME].Init( "GMSH_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[vsp::FEA_IGES_FILE_NAME].Init( "IGES_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[vsp::FEA_STEP_FILE_NAME].Init( "STEP_Export", "ExportFEA", this, true, 0, 1 );

    m_STEPTol.Init( "STEPTol", "ExportFEA", this, 1e-6, 1e-12, 1e12 );
    m_STEPTol.SetDescript( "Tolerance written to STEP files, and the tolerance trimmed CAD curves are built to" );
    m_STEPMergePoints.Init( "STEP", "ExportFEA", this, false, 0, 1 );
    m_STEPRepresentation.Init( "STEPRepresentation", "ExportFEA", this, vsp::STEP_BREP, vsp::STEP_SHELL, vsp::STEP_BREP );

    m_CADLabelID.Init( "CADLabelID", "ExportFEA", this, true, 0, 1 );
    m_CADLabelName.Init( "CADLabelName", "ExportFEA", this, true, 0, 1 );
    m_CADLabelSurfNo.Init( "CADLabelSurfNo", "ExportFEA", this, true, 0, 1 );
    m_CADLabelSplitNo.Init( "CADLabelSplitNo", "ExportFEA", this, true, 0, 1 );
    m_CADLabelDelim.Init( "CADLabelDelim", "ExportFEA", this, vsp::DELIM_COMMA, vsp::DELIM_COMMA, vsp::DELIM_NUM_TYPES - 1 );

    m_DrawBorderFlag = false;
    m_DrawIsectFlag = false;

    m_FarCompFlag = false;
    m_FarMeshFlag = false;
    m_SymSplittingOnFlag = false;
    m_IntersectSubSurfs = true;

    m_NumEvenlySpacedPart.Init( "NumEvenlySpacedPart", "StructSettings", this, 10, 0, 1000 );
    m_NumEvenlySpacedPart.SetDescript( "Number of Evenly Spaced FeaParts to Add" );

    m_MultiSliceSpacing.Init( "MultiSliceSpacing", "StructSettings", this, 20, 1e-8, 1e8 );
    m_MultiSliceSpacing.SetDescript( "Spacing Between Multiple Added Slices" );

    m_MultSliceIncludedElements.Init( "MultSliceIncludedElements", "StructSettings", this, vsp::FEA_SHELL, vsp::FEA_SHELL, vsp::FEA_SHELL_AND_BEAM );
    m_MultSliceIncludedElements.SetDescript( "Indicates the FeaElements to be Included for the Added Slices" );

    m_DrawNodesFlag.Init( "DrawNodesFlag", "StructSettings", this, false, false, true );
    m_DrawNodesFlag.SetDescript( "Flag to Draw FeaNodes" );

    m_DrawBCNodesFlag.Init( "DrawBCNodesFlag", "StructSettings", this, false, false, true );
    m_DrawBCNodesFlag.SetDescript( "Flag to Draw Boundary Condition FeaNodes" );

    m_DrawElementOrientVecFlag.Init( "DrawElementOrientVecFlag", "StructSettings", this, false, false, true );
    m_DrawElementOrientVecFlag.SetDescript( "Flag to Draw FeaElement Orientation Vectors" );

    m_NodeOffset.Init( "NodeOffset", "StructSettings", this, 0, 0, 1e12 );
    m_NodeOffset.SetDescript( "Offset to add to FEA node ID's for this structure" );

    m_ElementOffset.Init( "ElementOffset", "StructSettings", this, 0, 0, 1e12 );
    m_ElementOffset.SetDescript( "Offset to add to FEA element ID's for this structure" );

    m_BeamPerElementNormal.Init( "BeamPerElementNormal", "StructSettings", this, true, false, true );
    m_BeamPerElementNormal.SetDescript( "Flag to write per-element beam element normals instead of per-part for CalculiX." );

    m_ExportFileNames.resize( vsp::FEA_NUM_FILE_NAMES );
}

StructSettings::~StructSettings()
{
}

xmlNodePtr StructSettings::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr structsettingnode = xmlNewChild( node, nullptr, BAD_CAST m_Name.c_str(), nullptr );

    MeshCommonSettings::EncodeXml( structsettingnode );

    return structsettingnode;
}

xmlNodePtr StructSettings::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr structsettingnode = XmlUtil::GetNode( node, m_Name.c_str(), 0 );
    if ( structsettingnode )
    {
        MeshCommonSettings::DecodeXml( structsettingnode );
    }

    return structsettingnode;
}

string StructSettings::GetExportFileName( int type )
{
    if ( type >= 0 && type < vsp::FEA_NUM_FILE_NAMES )
    {
        return m_ExportFileNames[type];
    }

    return string();
}

void StructSettings::SetExportFileName( const string &fn, int type )
{
    if ( type >= 0 && type < vsp::FEA_NUM_FILE_NAMES )
    {
        m_ExportFileNames[type] = fn;
    }
}

void StructSettings::ResetExportFileNames( const string& structname )
{
    Vehicle *veh = VehicleMgr.GetVehicle();

    string base = veh->GetVSP3FileName();

    int pos = base.find( ".vsp3" );
    if ( pos >= 0 )
    {
        base.erase( pos, base.length() - 1 );
    }
    base.append( "_" + structname );

    const char *suffix[] = {"_mass.txt", "_NASTRAN.dat", "_NASTRAN.nkey", "_calculix.inp", ".stl", ".msh", ".igs", ".stp" };

    for ( int i = 0 ; i < vsp::FEA_NUM_FILE_NAMES; i++ )
    {
        m_ExportFileNames[i] = base;
        m_ExportFileNames[i].append( suffix[i] );
    }
}

BoolParm* StructSettings::GetExportFileFlag( int type )
{
    assert( type >= 0 && type < vsp::FEA_NUM_FILE_NAMES );

    return &m_ExportFileFlags[type];
}

void StructSettings::SetAllFileExportFlags( bool flag )
{
    for ( int i = 0 ; i < vsp::FEA_NUM_FILE_NAMES; i++ )
    {
        m_ExportFileFlags[i] = flag;
    }
}

void StructSettings::SetFileExportFlag( int type, bool flag )
{
    if ( type >= 0 && type < vsp::FEA_NUM_FILE_NAMES )
    {
        m_ExportFileFlags[type] = flag;
    }
}

vector < string > StructSettings::GetExportFileNames()
{
    return m_ExportFileNames;
}


/////////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////////

AssemblySettings::AssemblySettings() : ParmContainer()
{
    m_Name = "AssemblySettings";

    m_ExportFileFlags[ vsp::FEA_MASS_FILE_NAME ].Init( "MASS_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_NASTRAN_FILE_NAME ].Init( "NASTRAN_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_NKEY_FILE_NAME ].Init( "NKEY_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_CALCULIX_FILE_NAME ].Init( "CALCULIX_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_STL_FILE_NAME ].Init( "STL_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[ vsp::FEA_GMSH_FILE_NAME].Init( "GMSH_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[vsp::FEA_IGES_FILE_NAME].Init( "IGES_Export", "ExportFEA", this, true, 0, 1 );
    m_ExportFileFlags[vsp::FEA_STEP_FILE_NAME].Init( "STEP_Export", "ExportFEA", this, true, 0, 1 );

    m_DrawAsMeshFlag.Init( "DrawAsPartsFlag", "DrawMesh", this, true, false, true );

    m_DrawMeshFlag.Init( "DrawMeshFlag", "DrawMesh", this, true, 0, 1 );
    m_ColorFacesFlag.Init( "ColorTagsFlag", "DrawMesh", this, true, 0, 1 );
    m_ColorTagReason.Init( "ColorTagReason", "DrawMesh", this, vsp::TAG, vsp::TAG, vsp::REASON );

    m_DrawNodesFlag.Init( "DrawNodesFlag", "StructSettings", this, false, false, true );
    m_DrawNodesFlag.SetDescript( "Flag to Draw FeaNodes" );

    m_DrawBCNodesFlag.Init( "DrawBCNodesFlag", "StructSettings", this, false, false, true );
    m_DrawBCNodesFlag.SetDescript( "Flag to Draw Boundary Condition FeaNodes" );

    m_DrawElementOrientVecFlag.Init( "DrawElementOrientVecFlag", "StructSettings", this, false, false, true );
    m_DrawElementOrientVecFlag.SetDescript( "Flag to Draw FeaElement Orientation Vectors" );

    m_ExportFileNames.resize( vsp::FEA_NUM_FILE_NAMES );
}

AssemblySettings::~AssemblySettings()
{
}

xmlNodePtr AssemblySettings::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr assemblysettingnode = xmlNewChild( node, nullptr, BAD_CAST m_Name.c_str(), nullptr );

    ParmContainer::EncodeXml( assemblysettingnode );

    return assemblysettingnode;
}

xmlNodePtr AssemblySettings::DecodeXml( xmlNodePtr & node )
{
    xmlNodePtr assemblysettingnode = XmlUtil::GetNode( node, m_Name.c_str(), 0 );
    if ( assemblysettingnode )
    {
        ParmContainer::DecodeXml( assemblysettingnode );
    }

    return assemblysettingnode;
}

string AssemblySettings::GetExportFileName( int type )
{
    if ( type >= 0 && type < vsp::FEA_NUM_FILE_NAMES )
    {
        return m_ExportFileNames[type];
    }

    return string();
}

void AssemblySettings::SetExportFileName( const string &fn, int type )
{
    if ( type >= 0 && type < vsp::FEA_NUM_FILE_NAMES )
    {
        m_ExportFileNames[type] = fn;
    }
}

void AssemblySettings::ResetExportFileNames( const string& structname )
{
    Vehicle *veh = VehicleMgr.GetVehicle();

    string base = veh->GetVSP3FileName();

    int pos = base.find( ".vsp3" );
    if ( pos >= 0 )
    {
        base.erase( pos, base.length() - 1 );
    }
    base.append( "_" + structname );

    const char *suffix[] = {"_mass.txt", "_NASTRAN.dat", "_NASTRAN.nkey", "_calculix.inp", ".stl", ".msh", ".igs", ".stp" };

    for ( int i = 0 ; i < vsp::FEA_NUM_FILE_NAMES; i++ )
    {
        m_ExportFileNames[i] = base;
        m_ExportFileNames[i].append( suffix[i] );
    }
}

BoolParm* AssemblySettings::GetExportFileFlag( int type )
{
    assert( type >= 0 && type < vsp::FEA_NUM_FILE_NAMES );

    return &m_ExportFileFlags[type];
}

void AssemblySettings::SetAllFileExportFlags( bool flag )
{
    for ( int i = 0 ; i < vsp::FEA_NUM_FILE_NAMES; i++ )
    {
        m_ExportFileFlags[i] = flag;
    }
}

void AssemblySettings::SetFileExportFlag( int type, bool flag )
{
    if ( type >= 0 && type < vsp::FEA_NUM_FILE_NAMES )
    {
        m_ExportFileFlags[type] = flag;
    }
}

vector < string > AssemblySettings::GetExportFileNames()
{
    return m_ExportFileNames;
}
