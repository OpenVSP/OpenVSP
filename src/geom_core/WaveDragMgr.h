//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//
// WaveDragMgr.h
//
// Michael Waddington
//////////////////////////////////////////////////////////////////////

#if !defined(WAVEDRAG__INCLUDED_)
#define WAVEDRAG__INCLUDED_

#include "VehicleMgr.h"
#include "Vehicle.h"
#include "Geom.h"
#include "Parm.h"
#include "DrawObj.h"
#include "ParmContainer.h"

#include <vector>
#include <string>
using std::string;
using std::vector;

class WaveDragSingleton : public ParmContainer
{
public:
    enum AREA_PLOT_TYPE { AREA_TOTAL = 0,
                          AREA_COMPONENTS = 1,
                          AREA_BUILDUP = 2
    };

    static WaveDragSingleton& getInstance()
    {
        static WaveDragSingleton instance;
        return instance;
    }

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    // Back to a new instance: the Parms, the Geoms and sub-surfaces named, and the results
    // of the last slice.
    virtual void Renew();

    void Update();

    void LoadDrawObjs( vector< DrawObj* > &draw_obj_vec );

    string SliceAndAnalyze();
    string SliceAndAnalyze( int set, int numSlices, int numRots, double Mach,
                            const vector <string> & Flow_vec, bool Symm, bool useMode, const string &modeID );

    void SetupTheta( int ntheta, bool symm );
    void Setup( int nslice, int ncomp );

    static string WaveDragSlice( int set, int numSlices, int numRots, double Mach,
                       const vector <string> & Flow_vec, bool Symm );

    double WaveDrag( int r );

    static double WaveDrag( const vector <double> & x_vec, const vector <double> & area_vec, vector <double> &coeff );

    void CalcDrag();

    void CalcVolArea( const vector < double > &x, const vector < double > &S, double length, double &volume, double &maxArea ) const;

    void FitBuildup();

    void PushSliceResults( Results* res );
    void PushDragResults( Results* res );
    void PushPartResults( Results* res );

    void EvalELCurve( const vector < double > &Spts, const vector < double > &x, vector < double > &S, double &xMaxDrag, int itheta );
    void EvalELCurve( const vector < double > &conpnts, const vector < double > &Spts, const vector < double > &x, vector < double > &S, double &xMaxDrag );

    void SearsHaack( const vector < double > &x, vector < double > & S, double Vol, double len ) const;
    void vonKarman( const vector < double > &x, vector < double > & S, double Sbase ) const;
    void Lighthill( const vector < double > &x, vector < double > & S, double Smax ) const;

    // Run Tab Parms
    IntParm m_NumSlices;
    IntParm m_NumRotSects;
    IntParm m_SelectedSetIndex;
    Parm m_MachNumber;

    BoolParm m_UseMode;
    string m_ModeID;

    string m_RefGeomID;
    IntParm m_RefFlag;
    Parm m_Sref;

    BoolParm m_SymmFlag;

    // Plot Tab Parms
    IntParm m_ThetaIndex;
    BoolParm m_PlaneFlag;
    Parm m_SlicingLoc;
    IntParm m_IdealBodyType;
    IntParm m_AreaPlotType;
    BoolParm m_PointFlag;
    IntParm m_Legend;

    // Tool
    string m_lastmeshgeomID;
    bool m_Symm;            // The run's rotation angles span half the circle

    // Viewing Plane
    DrawObj m_ShadeMeshViewPlane;
    DrawObj m_ViewPlaneLine;

    // Flow Tab
    vector<string> m_SSFlow_vec;

    // Slicing Results

    int m_NTheta;
    int m_NComp;
    int m_NSlice;

    vector < string > m_CompIDVec;

    bool m_AmbigSubSurf;

    vector < vector < vector < double > > > m_CompSliceAreaDist;
    vector < vector < double > > m_SliceAreaDist;

    vector < vector < double > > m_SliceAreaDistFlow;

    double m_InletArea;
    double m_ExitArea;

    vector < double > m_StartX;
    vector < double > m_EndX;

    vector < double > m_ThetaRad;
    vector < double > m_XNorm;

    // Area Stats

    vector < double > m_Volume;
    vector < double > m_MaxArea;
    vector < double > m_Length;
    double m_MaxMaxArea;

    unsigned int m_NumPtsFit;
    vector < double > m_XNormFit;
    vector < vector < vector < double > > > m_CompFitAreaDist;
    vector < vector < vector < double > > > m_BuildupFitAreaDist;
    vector < vector < double > > m_FitAreaDist;

    vector < vector < double > > m_FitAreaDistFlow;

    vector < vector < vector < double > > > m_BuildupAreaDist;


    vector < double > m_XMaxDrag;

    // Drag Results

    double m_CDWave;
    int m_iMaxDrag;

private:

    WaveDragSingleton();
    WaveDragSingleton( WaveDragSingleton const& copy ) = delete;            // Not Implemented
    WaveDragSingleton& operator=( WaveDragSingleton const& copy ) = delete; // Not Implemented

};

#define WaveDragMgr WaveDragSingleton::getInstance()

#endif
