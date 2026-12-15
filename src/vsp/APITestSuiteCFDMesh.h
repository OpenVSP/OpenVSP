//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// APITestSuiteCFDMesh.h: Unit tests for geom_api
//
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSPAPITESTSUITECFDMESH__INCLUDED_)
#define VSPAPITESTSUITECFDMESH__INCLUDED_

#include "cpptest.h"
#include <string>
#include <vector>

class APITestSuiteCFDMesh : public Test::Suite
{
public:

    APITestSuiteCFDMesh()
    {
        TEST_ADD( APITestSuiteCFDMesh::TestCFDHalfMesh )
        TEST_ADD( APITestSuiteCFDMesh::TestSurfaceIntersection )
        TEST_ADD( APITestSuiteCFDMesh::CFDMeshAnalysisTest)
        TEST_ADD( APITestSuiteCFDMesh::FEAMeshAnalysisTest)
        TEST_ADD( APITestSuiteCFDMesh::ThePreviewsFollowTheSettings )
        TEST_ADD( APITestSuiteCFDMesh::EachMeshFaceIsDrawnOnce )
        TEST_ADD( APITestSuiteCFDMesh::EachPatchIsDrawnInOneColor )
    }

private:

    void TestCFDHalfMesh();
    void TestSurfaceIntersection();
    int  GetFileSize( const string &file_name );
    void RunAnalysis( const vector < string > &file_1, const vector < string > &file_2, double tol_scale );
    void RunScaleTest( double scale_value, double test_compare_percent );
    void CFDMeshAnalysisTest();
    void FEAMeshAnalysisTest();
    void ThePreviewsFollowTheSettings();
    void EachMeshFaceIsDrawnOnce();
    void EachPatchIsDrawnInOneColor();
};

#endif // !defined(VSPAPITESTSUITECFDMESH__INCLUDED_)
