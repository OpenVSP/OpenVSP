//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//
// APITestSuiteCFDMesh.cpp: Unit tests for cfd_mesh
//
//
//////////////////////////////////////////////////////////////////////

#include "VSP_Geom_API.h"
#include "APIErrorMgr.h"
#include "APITestSuiteCFDMesh.h"
#include "APIDefines.h"
#include "CfdMeshMgr.h"
#include "DrawObj.h"
#include "SimpleMeshSettings.h"
#include "Vec3d.h"

#include<fstream>
#include <set>

#include <chrono>
#include <cstdio>
#include <cstdlib>
using namespace std::chrono;
//=============================================================================//
//========================== APITestSuiteCFDMesh ==============================//
//=============================================================================//

void APITestSuiteCFDMesh::TestCFDHalfMesh()
{
    printf( "APITestSuiteCFDMesh::TestCFDHalfMesh()\n" );
    vsp::VSPCheckSetup();
    vsp::VSPRenew();

    //Create Geoms
    printf( "\tGenerating geometry\n" );
    //Fuselage
    string fuselage_id = vsp::AddGeom( "FUSELAGE" );
    //Wing
    string wing_id = vsp::AddGeom( "WING" );
    //Horizontal stabilizer
    string horz_tail_id = vsp::AddGeom( "WING" );
    //Vertical stabilizer
    string vert_tail_id = vsp::AddGeom( "WING" );

    //Edit fuselage
    vsp::SetParmVal( fuselage_id, "Ellipse_Height", "XSecCurve_1", 3.75 );
    vsp::SetParmVal( fuselage_id, "Ellipse_Width", "XSecCurve_1", 3.75 );

    //Edit wing
    vsp::SetParmVal( wing_id, "X_Rel_Location", "XForm", 10 );
    vsp::SetParmVal( wing_id, "Z_Rel_Location", "XForm", -0.870 );

    vsp::SetParmVal( wing_id, "Dihedral", "XSec_1", 6.95652 );
    vsp::SetParmVal( wing_id, "Sweep", "XSec_1", 34.45455 );

    vsp::SetParmVal( wing_id, "Span", "XSec_1", 14.0 );
    vsp::SetParmVal( wing_id, "Root_Chord", "XSec_1", 6 );
    vsp::SetParmVal( wing_id, "Tip_Chord", "XSec_1", 1.5 );

    //Edit Horizontal stabilizer
    vsp::SetParmVal( horz_tail_id, "X_Rel_Location", "XForm", 27.174 );
    vsp::SetParmVal( horz_tail_id, "Z_Rel_Location", "XForm", .50 );

    vsp::SetParmVal( horz_tail_id, "Dihedral", "XSec_1", 6.95652 );
    vsp::SetParmVal( horz_tail_id, "Sweep", "XSec_1", 34.45455 );

    vsp::SetParmVal( horz_tail_id, "Span", "XSec_1", 4.0 );
    vsp::SetParmVal( horz_tail_id, "Root_Chord", "XSec_1", 2.2 );
    vsp::SetParmVal( horz_tail_id, "Tip_Chord", "XSec_1", 0.65885 );

    //Edit Vertical stabilizer
    vsp::SetParmVal( vsp::FindParm(vert_tail_id, "Sym_Planar_Flag", "Sym" ), 0.0 );
    vsp::SetParmVal( vert_tail_id, "X_Rel_Rotation", "XForm", 90.0 );
    vsp::SetParmVal( vert_tail_id, "X_Rel_Location", "XForm", 27.065 );

    vsp::SetParmVal( vert_tail_id, "Span", "XSec_1", 5.0 );
    vsp::SetParmVal( vert_tail_id, "Root_Chord", "XSec_1", 2.6 );
    vsp::SetParmVal( vert_tail_id, "Tip_Chord", "XSec_1", 0.5 );

    vsp::Update();

    //Write mesh to file
    string fname = "apitest_TestCFDHalfMesh.vsp3";
    vsp::WriteVSPFile( fname );

    //Full mesh test
    vsp::SetComputationFileName( vsp::CFD_STL_TYPE, "FullMeshTest.stl" );

    vsp::SetCFDMeshVal( vsp::CFD_MIN_EDGE_LEN, 1.0 );
    vsp::SetCFDMeshVal( vsp::CFD_MAX_EDGE_LEN, 2.0 );
    vsp::SetCFDMeshVal( vsp::CFD_HALF_MESH_FLAG, 0.0 );

    printf( "\tComputing full mesh...\n" );
    seconds before_full_mesh_test = duration_cast < seconds > ( system_clock::now().time_since_epoch() );

    vsp::ComputeCFDMesh( vsp::SET_ALL, vsp::SET_NONE, vsp::CFD_STL_TYPE );

    seconds after_full_mesh_test = duration_cast < seconds > ( system_clock::now().time_since_epoch() );
    printf( "\tMesh complete\n" );

    seconds full_mesh_test_results = after_full_mesh_test - before_full_mesh_test;

    //Half mesh test
    vsp::SetComputationFileName( vsp::CFD_STL_TYPE, "HalfMeshTest.stl" );

    vsp::SetCFDMeshVal( vsp::CFD_HALF_MESH_FLAG, 1.0 );

    printf( "\tComputing half mesh...\n" );
    seconds before_half_mesh_test = duration_cast < seconds > ( system_clock::now().time_since_epoch() );

    vsp::ComputeCFDMesh( vsp::SET_ALL, vsp::SET_NONE, vsp::CFD_STL_TYPE );

    seconds after_half_mesh_test = duration_cast < seconds > ( system_clock::now().time_since_epoch() );
    printf( "\tMesh complete\n" );

    seconds half_mesh_test_results = after_half_mesh_test - before_half_mesh_test;

    //This used to assert that the full mesh took longer to build than the half
    //mesh.  That was measured with whole second resolution, and on current
    //hardware both meshes finish inside the same second, so the strictly
    //greater comparison failed at random depending on where the second
    //boundary landed.
    //
    //Comparing the two meshes says the same thing without depending on machine
    //speed or load: half meshing the model should produce about half of the
    //triangles.  Measured at 333065 bytes full against 167043 bytes half, and
    //repeatable byte for byte between runs.  The band is kept wide so that this
    //tracks the half mesh flag being honoured rather than the exact size of the
    //model, while still catching a half mesh that came back empty.
    int full_mesh_size = GetFileSize( "FullMeshTest.stl" );
    int half_mesh_size = GetFileSize( "HalfMeshTest.stl" );

    printf( "\tFull mesh %d bytes in %llds, half mesh %d bytes in %llds\n",
            full_mesh_size, ( long long )full_mesh_test_results.count(),
            half_mesh_size, ( long long )half_mesh_test_results.count() );

    TEST_ASSERT( full_mesh_size > 0 );
    TEST_ASSERT( half_mesh_size > 0 );
    TEST_ASSERT( half_mesh_size < full_mesh_size );
    TEST_ASSERT( half_mesh_size > full_mesh_size / 4 );

    // Final check for errors
    TEST_ASSERT( !vsp::ErrorMgr.PopErrorAndPrint( stdout ) );    //PopErrorAndPrint returns TRUE if there is an error we want ASSERT to check that this is FALSE
    printf( "COMPLETE\n" );
}

void APITestSuiteCFDMesh::TestSurfaceIntersection()
{
    //Set up for test
    printf( "APITestSuiteCFDMesh::TestSurfaceIntersection() \n" );
    vsp::VSPCheckSetup();
    vsp::VSPRenew();

    //The test_compare_value is for when comparing file sizes by %
    //to see if the difference in size is within the test_compare_value.
    //
    //This is a smoke test that scaling the model does not change the exported
    //topology, using file size as a rough stand in.  IGES and STEP are text
    //formats whose parameter data is packed into records, so the size follows
    //the number of characters it takes to write each coordinate.  The
    //intersection curves are fit to STEPTol, a length, so the scaled model is
    //written with STEPTol scaled alike and gets the same curves.  Measured with
    //the pod and wing below: IGES +3.7% and STEP +4.2% at 0.01x, IGES +1.2% and
    //STEP -0.3% at 100x.
    double test_compare_value = 20; //20%

    //Add and edit Geometry
    string pod_id = vsp::AddGeom( "POD" );
    string wing_id = vsp::AddGeom( "WING" );
    vsp::SetParmValUpdate( wing_id, "X_Rel_Location", "XForm", 3.0 );

    //Run Tests
    printf( "\tPerforming 0.01x scale test\n" );
    RunScaleTest( .01, test_compare_value );
    printf( "\tPerforming 100x scale test\n" );
    RunScaleTest( 100, test_compare_value );

    // Final check for errors
    TEST_ASSERT( !vsp::ErrorMgr.PopErrorAndPrint( stdout ) );    //PopErrorAndPrint returns TRUE if there is an error we want ASSERT to check that this is FALSE
    printf( "COMPLETE\n" );
}

void APITestSuiteCFDMesh::RunAnalysis( const vector < string > &file_1, const vector < string > &file_2, double tol_scale )
{
    //Get analysis type
    string analysis_name = "SurfaceIntersection";

    // Set defaults
    vsp::SetAnalysisInputDefaults( analysis_name );

    //Set these files to be generated
    vsp::SetStringAnalysisInput( analysis_name, "IGESFileName", file_1 );
    vsp::SetStringAnalysisInput( analysis_name, "STEPFileName", file_2 );

    //This sets the Geoms to be shown again after analysis
    vector < int > sets;
    sets.push_back( vsp::SET_ALL );
    vsp::SetIntAnalysisInput( analysis_name, "SelectedSetIndex", sets );

    vector < int > representation;
    representation.push_back( vsp::STEP_SHELL );

    vsp::SetIntAnalysisInput( analysis_name, "STEPRepresentation", representation, 0 );

    //Fit the intersection curves to a tolerance scaled with the model
    vector < double > tol = vsp::GetDoubleAnalysisInput( analysis_name, "STEPTol" );
    tol[0] *= tol_scale;
    vsp::SetDoubleAnalysisInput( analysis_name, "STEPTol", tol, 0 );

    // list inputs, type, and current values
    vsp::PrintAnalysisInputs( analysis_name );

    printf("Executing Analysis\n");
    string resid = vsp::ExecAnalysis( analysis_name );
}

void APITestSuiteCFDMesh::RunScaleTest( double scale_value, double test_compare_percent )
{
    //Add names for files
    vector < string > iges_name_before;
    iges_name_before.push_back( "API_Trimmed_IGES_Orig.igs" );
    vector < string > step_name_before;
    step_name_before.push_back( "API_Trimmed_STEP_Orig.stp" );

    //Run analysis before scaling Geometry
    RunAnalysis( iges_name_before, step_name_before, 1.0 );

    //Get the size of files after the first analysis
    int iges_file_size_before_scale = GetFileSize( iges_name_before[0] );

    //Check to make sure files were found and file sizes were capturedafter first analysis
    if ( iges_file_size_before_scale == -1 )
    {
        TEST_FAIL( "File not found for iges_file_size_before_scale" );
    }
    int step_file_size_before_scale = GetFileSize( step_name_before[0] );
    if ( step_file_size_before_scale == -1 )
    {
        TEST_FAIL( "File not found for step_file_size_before_scale" );
    }

    //Scale Geometry after first analysis for test 
    vsp::ScaleSet( vsp::SET_ALL, scale_value );

    //Add names for files
    vector < string > iges_name_after;
    iges_name_after.push_back( "API_Trimmed_IGES_Scaled.igs" );
    vector < string > step_name_after;
    step_name_after.push_back( "API_Trimmed_STEP_Scaled.stp" );

    //Run analysis after scaling geometry
    RunAnalysis( iges_name_after, step_name_after, scale_value );
    
    //Reset Scale to original size
    vsp::ScaleSet( vsp::SET_ALL, 1 / scale_value );

    //Get the size of files after the second analysis
    int iges_file_size_after_scale = GetFileSize( iges_name_after[0] );

    //Check to make sure files were found and file sizes were capturedafter first analysis
    if ( iges_file_size_after_scale == -1 )
    {
        TEST_FAIL( "File not found for iges_file_size_after_scale" );
    }
    int step_file_size_after_scale = GetFileSize( step_name_after[0] );
    if ( step_file_size_after_scale == -1 )
    {
        TEST_FAIL( "File not found for step_file_size_after_scale" );
    }

    //Iges files results
    printf( "Scale value: %f%% IGES before %d, IGES after %d \n", scale_value, iges_file_size_before_scale, iges_file_size_after_scale );
    double iges_dif = 100 * ( ( iges_file_size_after_scale - iges_file_size_before_scale ) / (double)iges_file_size_before_scale );
    printf( "IGES difference %f%%\n", iges_dif );

    //Step files results
    printf( "Scale value: %f%% STEP before %d, STEP after %d \n", scale_value, step_file_size_before_scale, step_file_size_after_scale );
    double step_dif = 100 * ( ( step_file_size_after_scale - step_file_size_before_scale ) / (double)step_file_size_before_scale );
    printf( "STEP difference %f%%\n", step_dif );

    //Testing if file size is within acceptable range
    TEST_ASSERT( abs( iges_dif ) <= test_compare_percent );
    TEST_ASSERT( abs( step_dif ) <= test_compare_percent );
}

int APITestSuiteCFDMesh::GetFileSize( const string &file_name )
{
    int fileSize = 0;
    std::ifstream in_file(file_name, std::ios::binary );
    if ( !in_file.is_open() )
    {
        return -1;
    }
    in_file.seekg( 0, std::ios::end );
    fileSize = int( in_file.tellg() );
    in_file.close();
    return fileSize;
}

void APITestSuiteCFDMesh::CFDMeshAnalysisTest()
{
    //Set up for test
    printf("APITestSuiteCFDMesh::CFDMeshAnalysisTest() \n");
    vsp::VSPCheckSetup();
    vsp::VSPRenew();

    //Add and edit Geometry
    printf( "\tGenerating geometry\n" );
    string pod_id = vsp::AddGeom( "POD" );
    string wing_id = vsp::AddGeom( "WING" );
    vsp::SetParmValUpdate( wing_id, "X_Rel_Location", "XForm", 3.0 );

    //Get analysis type
    string analysis_name = "CfdMeshAnalysis";

    // Set Defaults
    vsp::SetAnalysisInputDefaults( analysis_name );

    //Set Inputs
    vector < double > baseNums{ 0.5 };
    vsp::SetDoubleAnalysisInput( analysis_name, "BaseLen", baseNums, 0 );
    vector < double > minNums{ 0.1 };
    vsp::SetDoubleAnalysisInput( analysis_name, "MinLen", minNums, 0 );
    vector < double > maxGapNums{ 0.005 };
    vsp::SetDoubleAnalysisInput( analysis_name, "MaxGap", maxGapNums, 0 );
    vector < double > nCircSegNums{ 16.0 };
    vsp::SetDoubleAnalysisInput( analysis_name, "NCircSeg", nCircSegNums, 0 );
    vector < double > growthRationNums{ 1.3 };
    vsp::SetDoubleAnalysisInput( analysis_name, "GrowRatio", growthRationNums, 0 );
    vector < double > relCurveTolNums{ 0.01 };
    vsp::SetDoubleAnalysisInput( analysis_name, "RelCurveTol", relCurveTolNums, 0 );

    //Set Files to be Generated
    vector < string > stl_file_name { "Example_Test_STL.stl" };
    vsp::SetStringAnalysisInput( analysis_name, "STLFileName", stl_file_name );
    vector < string > poly_file_name{ "Example_Test_POLY.poly" };
    vsp::SetStringAnalysisInput( analysis_name, "POLYFileName", poly_file_name );
    vector < string > tri_file_name{ "Example_Test_TRI.tri" };
    vsp::SetStringAnalysisInput( analysis_name, "TRIFileName", tri_file_name );
    vector < string > facet_file_name{ "Example_Test_FACET.facet" };
    vsp::SetStringAnalysisInput( analysis_name, "FACETFileName", facet_file_name );
    vector < string > obj_file_name{ "Example_Test_OBJ.obj" };
    vsp::SetStringAnalysisInput( analysis_name, "OBJFileName", obj_file_name );
    vector < string > gmsh_file_name{ "Example_Test_GMSH.gmsh" };
    vsp::SetStringAnalysisInput( analysis_name, "GMSHFileName", gmsh_file_name );

    // list inputs, type, and current values
    vsp::PrintAnalysisInputs( analysis_name );

    printf( "\tExecuting Analysis\n" );
    string resid = vsp::ExecAnalysis( analysis_name );

    // Final check for errors
    TEST_ASSERT( !vsp::ErrorMgr.PopErrorAndPrint( stdout ) );    //PopErrorAndPrint returns TRUE if there is an error we want ASSERT to check that this is FALSE
    printf( "COMPLETE\n" );
    
}

void APITestSuiteCFDMesh::FEAMeshAnalysisTest()
{
    //Set up for test
    printf("APITestSuiteCFDMesh::FEAMeshAnalysisTest() \n");
    vsp::VSPCheckSetup();
    vsp::VSPRenew();

    //Add and edit Geometry
    printf( "\tGenerating geometry\n" );
    string pod_id = vsp::AddGeom( "POD" );

    double length = 15.0;

    vsp::SetParmValUpdate( pod_id, "X_Rel_Location", "XForm", 5.0 );
    vsp::SetParmValUpdate( pod_id, "X_Rel_Rotation", "XForm", 90 );
    vsp::SetParmValUpdate( pod_id, "Length", "Design", length );

    vsp::Update();

   //==== Set Structure Units ====//
    string veh_id = vsp::FindContainer( "Vehicle", 0 );
    vsp::SetParmVal( vsp::FindParm( veh_id, "StructUnit", "FeaStructure" ), vsp::BFT_UNIT );

    //==== Add FeaStructure to Pod ====//
    int struct_ind = vsp::AddFeaStruct( pod_id );
    TEST_ASSERT( struct_ind != -1 );

    vsp::SetFeaMeshStructIndex( struct_ind ); // Necessary for Analysis to identify current structure

    //==== Add Some Structural Entities ====//
    string floor_id = vsp::AddFeaPart( pod_id, struct_ind, vsp::FEA_SLICE );
    TEST_ASSERT( floor_id.c_str() != nullptr );

    vsp::SetParmVal( vsp::FindParm( floor_id, "IncludedElements", "FeaPart" ), vsp::FEA_PART_ELEMENT_TYPE::FEA_SHELL );
    vsp::SetParmVal( vsp::FindParm( floor_id, "RelCenterLocation", "FeaPart" ), 0.65 );
    vsp::SetParmVal( vsp::FindParm( floor_id, "OrientationPlane", "FeaSlice" ), vsp::FEA_SLICE_TYPE::YZ_BODY );

    //==== Add Dome ====//
    string dome_id = vsp::AddFeaPart( pod_id, struct_ind, vsp::FEA_DOME );
    TEST_ASSERT( dome_id.c_str() != nullptr );

    vsp::SetParmVal( vsp::FindParm( dome_id, "IncludedElements", "FeaPart" ), vsp::FEA_PART_ELEMENT_TYPE::FEA_SHELL );
    vsp::SetParmVal( vsp::FindParm( dome_id, "X_Location", "FeaDome" ), 0.2 * length );
    vsp::SetParmVal( vsp::FindParm( dome_id, "A_Radius", "FeaDome" ), 1.6 );

    //==== Add Stiffener ====//
    string stiffener_id = vsp::AddFeaPart( pod_id, struct_ind, vsp::FEA_SLICE );
    TEST_ASSERT( stiffener_id.c_str() != nullptr );

    vsp::SetParmVal( vsp::FindParm( stiffener_id, "IncludedElements", "FeaPart" ), vsp::FEA_PART_ELEMENT_TYPE::FEA_BEAM );
    vsp::SetParmVal( vsp::FindParm( stiffener_id, "RelCenterLocation", "FeaPart" ), 0.25 );
    vsp::SetParmVal( vsp::FindParm( stiffener_id, "OrientationPlane", "FeaSlice" ), vsp::FEA_SLICE_TYPE::SPINE_NORMAL );

    //==== Add Sub-Surfacae ====//
    string ss_id = vsp::AddFeaSubSurf( pod_id, struct_ind, vsp::SS_ELLIPSE );
    TEST_ASSERT( ss_id.c_str() != nullptr );

    vsp::SetParmVal( vsp::FindParm( ss_id, "IncludedElements", "SubSurface" ), vsp::FEA_PART_ELEMENT_TYPE::FEA_SHELL_AND_BEAM );
    vsp::SetParmVal( vsp::FindParm( ss_id, "Center_U", "SS_Ellipse" ), 0.35 );
    vsp::SetParmVal( vsp::FindParm( ss_id, "Center_W", "SS_Ellipse" ), 0.4 );

    //Get analysis type
    string analysis_name = "FeaMeshAnalysis";

    // Set Defaults
    vsp::SetAnalysisInputDefaults( analysis_name );

    //Set Inputs
    vector < double > baseNums{ 0.5 };
    vsp::SetDoubleAnalysisInput( analysis_name, "BaseLen", baseNums, 0 );
    vector < double > minNums{ 0.1 };
    vsp::SetDoubleAnalysisInput( analysis_name, "MinLen", minNums, 0 );
    vector < double > maxGapNums{ 0.005 };
    vsp::SetDoubleAnalysisInput( analysis_name, "MaxGap", maxGapNums, 0 );
    vector < double > nCircSegNums{ 16.0 };
    vsp::SetDoubleAnalysisInput( analysis_name, "NCircSeg", nCircSegNums, 0 );
    vector < double > growthRationNums{ 1.3 };
    vsp::SetDoubleAnalysisInput( analysis_name, "GrowRatio", growthRationNums, 0 );
    // list inputs, type, and current values
    vsp::PrintAnalysisInputs( analysis_name );

    printf( "\tExecuting Analysis\n" );
    string resid = vsp::ExecAnalysis( analysis_name );

    // Meshing writes nothing; the files are written by the export analysis.
    analysis_name = "FeaMeshExport";
    vsp::SetAnalysisInputDefaults( analysis_name );

    vector < double > sTEPTolNums{ 1e-06 };
    vsp::SetDoubleAnalysisInput( analysis_name, "STEPTol", sTEPTolNums, 0 );

     //Set Files to be Generated
    vector < string > stl_file_name { "Example_Test_STL.stl" };
    vsp::SetStringAnalysisInput( analysis_name, "STLFileName", stl_file_name );

    vector < string > gmsh_file_name{ "Example_Test_GMSH.gmsh" };
    vsp::SetStringAnalysisInput( analysis_name, "GMSHFileName", gmsh_file_name );

    vector < string > mass_file_name{ "Example_Test_MASS.txt" };
    vsp::SetStringAnalysisInput( analysis_name, "MASSFileName", mass_file_name );

    vector < string > nastranf_file_name{ "Example_Test_NASTRANF.dat" };
    vsp::SetStringAnalysisInput( analysis_name, "NASTRANFileName", nastranf_file_name );

    vector < string > nkey_file_name{ "Example_Test_NKEY.nkey" };
    vsp::SetStringAnalysisInput( analysis_name, "NKEYFileName", nkey_file_name );

    vector < string > calculix_file_name{ "Example_Test_CALCULIX.dat" };
    vsp::SetStringAnalysisInput( analysis_name, "CALCULIXFileName", calculix_file_name );

    vector < int > iges_file_flag{ 0 };
    vsp::SetIntAnalysisInput( analysis_name, "IGESFileFlag", iges_file_flag );

    vector < int > step_file_flag{ 0 };
    vsp::SetIntAnalysisInput( analysis_name, "STEPFileFlag", step_file_flag );

    vsp::PrintAnalysisInputs( analysis_name );

    printf( "\tExecuting Export\n" );
    resid = vsp::ExecAnalysis( analysis_name );

    // Final check for errors
    TEST_ASSERT( !vsp::ErrorMgr.PopErrorAndPrint( stdout ) );    //PopErrorAndPrint returns TRUE if there is an error we want ASSERT to check that this is FALSE
    printf( "COMPLETE\n" );

}
// What the CFD Mesh screen draws before a run comes from the settings as they are: the Sets
// whose sources and wakes are shown, and the far field box.
void APITestSuiteCFDMesh::ThePreviewsFollowTheSettings()
{
    printf( "APITestSuiteCFDMesh::ThePreviewsFollowTheSettings()\n" );
    vsp::VSPRenew();

    vsp::AddGeom( "POD" );
    vsp::Update();

    string settings = vsp::FindContainer( "CFDMeshSettings", 0 );
    vsp::SetParmVal( vsp::FindParm( settings, "Set", "Global" ), vsp::SET_NOT_SHOWN );
    vsp::SetParmVal( vsp::FindParm( settings, "FarMesh", "FarField" ), 1.0 );
    vsp::SetParmVal( vsp::FindParm( settings, "FarXScale", "FarField" ), 3.0 );

    CfdMeshMgr.Update();

    TEST_ASSERT( CfdMeshMgr.GetCfdSettingsPtr()->m_SelectedSetIndex == vsp::SET_NOT_SHOWN );
    TEST_ASSERT( CfdMeshMgr.GetCfdSettingsPtr()->m_FarMeshFlag );
    TEST_ASSERT_DELTA( CfdMeshMgr.GetCfdSettingsPtr()->m_FarXScale, 3.0, 1e-12 );

    TEST_ASSERT( !vsp::ErrorMgr.PopErrorAndPrint( stdout ) );
}

// The faces the CFD Mesh screen would draw, with each display setting as given: the visible
// triangle and quad objects' points, three to a triangle and four to a quad.
static int CountDrawnFaces( const string & settings, int colormode, bool colored, bool wake )
{
    vsp::SetParmVal( vsp::FindParm( settings, "ColorTagsFlag", "DrawMesh" ), colored );
    vsp::SetParmVal( vsp::FindParm( settings, "ColorReasonFlag", "DrawMesh" ), colormode );
    vsp::SetParmVal( vsp::FindParm( settings, "DrawWake", "DrawMesh" ), wake );
    CfdMeshMgr.UpdateDisplaySettings();

    vector< DrawObj* > dos;
    CfdMeshMgr.LoadDrawObjs( dos );

    int nface = 0;
    for ( int i = 0; i < ( int ) dos.size(); i++ )
    {
        if ( !dos[i]->m_Visible )
        {
            continue;
        }
        int type = dos[i]->m_Type;
        if ( type == DrawObj::VSP_CFD_HIDDEN_TRIS || type == DrawObj::VSP_SHADED_TRIS )
        {
            nface += ( int ) dos[i]->m_PntVec.size() / 3;
        }
        else if ( type == DrawObj::VSP_CFD_HIDDEN_QUADS || type == DrawObj::VSP_SHADED_QUADS )
        {
            nface += ( int ) dos[i]->m_PntVec.size() / 4;
        }
    }
    return nface;
}

// Every face of a mesh is drawn once in each way of coloring it, and a wake that is hidden is
// hidden in each of them.
void APITestSuiteCFDMesh::EachMeshFaceIsDrawnOnce()
{
    printf( "APITestSuiteCFDMesh::EachMeshFaceIsDrawnOnce()\n" );
    vsp::VSPRenew();

    string wid = vsp::AddGeom( "WING" );
    vsp::SetCFDWakeFlag( wid, true );
    vsp::Update();

    string analysis_name = "CfdMeshAnalysis";
    vsp::SetAnalysisInputDefaults( analysis_name );
    vsp::SetDoubleAnalysisInput( analysis_name, "BaseLen", { 0.5 } );
    vsp::SetDoubleAnalysisInput( analysis_name, "MinLen", { 0.05 } );
    vector < int > off = { 0 };
    vsp::SetIntAnalysisInput( analysis_name, "STLFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "POLYFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "TRIFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "FACETFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "OBJFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "GMSHFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "VSPGEOMFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "POGSFileFlag", off );
    vsp::ExecAnalysis( analysis_name );

    string settings = vsp::FindContainer( "CFDMeshSettings", 0 );

    int all = CountDrawnFaces( settings, vsp::TAG, true, true );
    int body = CountDrawnFaces( settings, vsp::TAG, true, false );
    printf( "\tfaces drawn %d, without the wake %d\n", all, body );
    TEST_ASSERT( all > 0 );
    TEST_ASSERT( body > 0 );
    TEST_ASSERT( body < all );

    TEST_ASSERT_EQUALS( CountDrawnFaces( settings, vsp::TAG, false, true ), all );
    TEST_ASSERT_EQUALS( CountDrawnFaces( settings, vsp::REASON, true, true ), all );
    TEST_ASSERT_EQUALS( CountDrawnFaces( settings, vsp::QUALITY_ANGLE, true, true ), all );
    TEST_ASSERT_EQUALS( CountDrawnFaces( settings, vsp::PATCH, true, true ), all );

    TEST_ASSERT_EQUALS( CountDrawnFaces( settings, vsp::TAG, false, false ), body );
    TEST_ASSERT_EQUALS( CountDrawnFaces( settings, vsp::REASON, true, false ), body );
    TEST_ASSERT_EQUALS( CountDrawnFaces( settings, vsp::QUALITY_ANGLE, true, false ), body );
    TEST_ASSERT_EQUALS( CountDrawnFaces( settings, vsp::PATCH, true, false ), body );

    TEST_ASSERT( !vsp::ErrorMgr.PopErrorAndPrint( stdout ) );
}

// The colors of the faces drawn colored one by one, each face's taken once, and whether any of
// those objects asks for a color scale.
static std::set< vector< double > > DrawnFaceColors( const string & settings, int colormode, bool & scale )
{
    vsp::SetParmVal( vsp::FindParm( settings, "ColorTagsFlag", "DrawMesh" ), true );
    vsp::SetParmVal( vsp::FindParm( settings, "ColorReasonFlag", "DrawMesh" ), colormode );
    CfdMeshMgr.UpdateDisplaySettings();

    vector< DrawObj* > dos;
    CfdMeshMgr.LoadDrawObjs( dos );

    std::set< vector< double > > colors;
    scale = false;
    for ( int i = 0; i < ( int ) dos.size(); i++ )
    {
        if ( !dos[i]->m_Visible || !dos[i]->m_VertexColorFlag )
        {
            continue;
        }
        if ( dos[i]->m_ColorScaleFlag )
        {
            scale = true;
        }
        for ( int k = 0; k < ( int ) dos[i]->m_FaceColorVec.size(); k++ )
        {
            const vec3d & c = dos[i]->m_FaceColorVec[k];
            colors.insert( { c.x(), c.y(), c.z() } );
        }
    }
    return colors;
}

// Colored by patch, every patch the mesher was handed is drawn in a color of its own, and with no
// color scale, since the colors are only labels.
void APITestSuiteCFDMesh::EachPatchIsDrawnInOneColor()
{
    printf( "APITestSuiteCFDMesh::EachPatchIsDrawnInOneColor()\n" );
    vsp::VSPRenew();

    vsp::AddGeom( "WING" );
    vsp::Update();

    string analysis_name = "CfdMeshAnalysis";
    vsp::SetAnalysisInputDefaults( analysis_name );
    vsp::SetDoubleAnalysisInput( analysis_name, "BaseLen", { 0.5 } );
    vsp::SetDoubleAnalysisInput( analysis_name, "MinLen", { 0.05 } );
    vsp::SetIntAnalysisInput( analysis_name, "SplitJoinSurfs", { 1 } );
    vector < int > off = { 0 };
    vsp::SetIntAnalysisInput( analysis_name, "STLFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "POLYFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "TRIFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "FACETFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "OBJFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "GMSHFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "VSPGEOMFileFlag", off );
    vsp::SetIntAnalysisInput( analysis_name, "POGSFileFlag", off );
    string rid = vsp::ExecAnalysis( analysis_name );
    int npatch = vsp::GetIntResults( rid, "Num_Surfs" )[0];

    string settings = vsp::FindContainer( "CFDMeshSettings", 0 );

    bool scale = false;
    std::set< vector< double > > colors = DrawnFaceColors( settings, vsp::PATCH, scale );
    printf( "\tpatches %d, colors drawn %d\n", npatch, ( int ) colors.size() );
    TEST_ASSERT( npatch > 1 );
    TEST_ASSERT_EQUALS( ( int ) colors.size(), npatch );
    TEST_ASSERT( !scale );

    DrawnFaceColors( settings, vsp::QUALITY_ANGLE, scale );
    TEST_ASSERT( scale );

    TEST_ASSERT( !vsp::ErrorMgr.PopErrorAndPrint( stdout ) );
}
