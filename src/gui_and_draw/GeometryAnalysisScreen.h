//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Create Edit Geometry Analyses
// Rob McDonald
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSPTYPEGEOMETRYANALYSISSCREEN__INCLUDED_)
#define VSPTYPEGEOMETRYANALYSISSCREEN__INCLUDED_

#include "ScreenBase.h"
#include "GuiDevice.h"
#include "GeometryAnalysisMgr.h"
#include "GroupLayout.h"
#include <string>
#include <vector>

#include <FL/Fl.H>
#include <FL/Fl_Text_Buffer.H>

using std::string;
using std::vector;

class GeometryAnalysisScreen : public BasicScreen
{
public:
    GeometryAnalysisScreen( ScreenMgr* mgr );
    virtual ~GeometryAnalysisScreen();
    void Show();
    void Hide();
    bool Update();
    void UpdateGeometryAnalysisBrowser();
    void UpdateWindowSubSurfBrowser();
    void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );
    void MarkDOChanged();
    bool GetVisBndBox( BndBox &bbox );

    void CallBack( Fl_Widget *w );
    static void staticScreenCB( Fl_Widget *w, void* data )
    {
        ( static_cast <GeometryAnalysisScreen*> ( data ) )->CallBack( w );
    }

    void GuiDeviceCallBack( GuiDevice* gui_device );


protected:

    GroupLayout* m_OptionsCurrDisplayGroup;
    void OptionsDisplayGroup( GroupLayout* group );
    void UpdateAzElScrollGroup();
    void AddFileRow( GroupLayout &layout, ToggleButton &toggle, const char* label, StringOutput &output, TriggerButton &select );
    void SelectFile( int file_type, const char* title, const char* filter );

    GroupLayout m_GenLayout;
    GroupLayout m_BorderLayout;
    GroupLayout m_GCaseLayout;
    GroupLayout m_ActionLayout;

    GroupLayout m_PrimaryLayout;
    GroupLayout m_SecondaryLayout;
    GroupLayout m_OptionsLayout;

    GroupLayout m_RotateOptionsLayout;
    GroupLayout m_VisibilityOptionsLayout;

    GroupLayout m_CutoutLayout;
    GroupLayout m_AzElLayout;
    GroupLayout m_AzElScrollLayout;

    GroupLayout m_MotionOptionsLayout;
    GroupLayout m_LookAtVisibilityOptionsLayout;

    GroupLayout m_CompGeomLayout;

    GroupLayout m_PlanarSliceLayout;

    GroupLayout m_ProjectionOptionsLayout;

    GroupLayout m_ProjectionSub1Layout;
    GroupLayout m_ProjectionDirectionLayout;

    GroupLayout m_MassPropLayout;

    GroupLayout m_AeroCenterLayout;

    ColResizeBrowser* m_GeometryAnalysisBrowser;
    vector < int > m_GeometryAnalysisSelVec;


    TriggerButton m_AddGeometryAnalysis;
    TriggerButton m_DelGeometryAnalysis;
    TriggerButton m_DelAllGeometryAnalyses;

    TriggerButton m_ShowBoth;
    TriggerButton m_ShowOnlyBoth;

    TriggerButton m_EvaluateAllGeometryAnalyses;

    StringInput m_GANameInput;

    Choice m_GeometryAnalysisTypeChoice;

    ToggleRadioGroup m_PrimaryToggleGroup;
    ToggleButton m_PrimarySetToggle;
    Choice m_PrimarySetChoice;

    ToggleButton m_PrimaryModeToggle;
    Choice m_PrimaryModeChoice;
    vector < string > m_ModeIDs;

    ToggleButton m_PrimaryGeomToggle;
    GeomPicker m_PrimaryGeomPicker;

    ToggleRadioGroup m_SecondaryToggleGroup;
    ToggleButton m_SecondarySetToggle;
    Choice m_SecondarySetChoice;

    ToggleButton m_SecondaryGeomToggle;
    GeomPicker m_SecondaryGeomPicker;

    ToggleButton m_SecondaryUseZGroundToggle;
    SliderAdjRangeInput m_SecondaryZGroundSlider;

    ToggleButton m_CCWToggle;
    ToggleButton m_CWToggle;
    ToggleRadioGroup m_CCWToggleGroup;

    ToggleButton m_PolyVisibleToggle;
    ToggleButton m_PolyOccludedToggle;
    ToggleRadioGroup m_PolyVisibleToggleGroup;

    Fl_Check_Browser* m_SubSurfCutoutBrowser;

    ToggleButton m_VizContinuousToggle;
    ToggleButton m_VizDiscreteToggle;
    ToggleRadioGroup m_VizModeToggleGroup;

    Fl_Scroll* m_AzElScroll;
    vector < SliderAdjRangeInput > m_AzSliderVec;
    vector < SliderAdjRangeInput > m_ElSliderVec;
    int m_CurrentAzElScrollIndex;

    TriggerButton m_AddAzElButton;
    TriggerButton m_LookAlongAzElButton;
    TriggerButton m_DelAzElButton;
    TriggerButton m_DelAllAzElButton;

    ToggleButton m_SecondaryUsePointToggle;
    SliderAdjRangeInput m_SecondaryXSlider;
    SliderAdjRangeInput m_SecondaryYSlider;
    SliderAdjRangeInput m_SecondaryZSlider;

    Choice m_ExtentChoice;
    SliderAdjRangeInput m_DispXSlider;
    SliderAdjRangeInput m_DispYSlider;
    SliderAdjRangeInput m_DispZSlider;

    ToggleButton m_SymmRotXToggle;
    ToggleButton m_SymmRotYToggle;
    ToggleButton m_SymmRotZToggle;

    SliderAdjRangeInput m_RotXpSlider;
    SliderAdjRangeInput m_RotYpSlider;
    SliderAdjRangeInput m_RotZpSlider;

    SliderAdjRangeInput m_RotXnSlider;
    SliderAdjRangeInput m_RotYnSlider;
    SliderAdjRangeInput m_RotZnSlider;

    SliderAdjRangeInput m_AzimuthSlider;
    SliderAdjRangeInput m_ElevationSlider;
    SliderAdjRangeInput m_N2RefractionIndexSlider;

    TriggerButton m_LookAlongButton;


    // Comp Geom
    ToggleButton m_CompGeomHalfMesh;
    ToggleButton m_CompGeomSubsurfs;

    ToggleButton m_CompGeomTxtToggle;
    StringOutput m_CompGeomTxtOutput;
    TriggerButton m_CompGeomTxtSelect;

    ToggleButton m_CompGeomCsvToggle;
    StringOutput m_CompGeomCsvOutput;
    TriggerButton m_CompGeomCsvSelect;

    // Planar Slice
    Choice m_PlanarDirChoice;

    SliderAdjRangeInput m_PlanarNumSlicesSlider;
    SliderAdjRangeInput m_PlanarStartLocSlider;
    SliderAdjRangeInput m_PlanarEndLocSlider;

    ToggleButton m_PlanarAutoButton;
    ToggleButton m_PlanarMeasureDuctButton;

    ToggleButton m_SliceTxtToggle;
    StringOutput m_SliceTxtOutput;
    TriggerButton m_SliceTxtSelect;

    // Projection
    ToggleButton m_TargetHullButton;

    ToggleButton m_BoundaryEnableButton;
    ToggleButton m_BoundaryHullButton;
    ToggleButton m_DiskSegmentBreakdownButton;

    ToggleRadioGroup m_DirectionTypeGroup;

    ToggleButton m_DirectionTypeX;
    ToggleButton m_DirectionTypeY;
    ToggleButton m_DirectionTypeZ;
    ToggleButton m_DirectionTypeGeom;
    ToggleButton m_DirectionTypeVector;

    SliderAdjRangeInput m_XSlider;
    SliderAdjRangeInput m_YSlider;
    SliderAdjRangeInput m_ZSlider;

    GeomPicker m_DirectionGeomPicker;

    ToggleButton m_ProjAreaCsvToggle;
    StringOutput m_ProjAreaCsvOutput;
    TriggerButton m_ProjAreaCsvSelect;

    // Mass Prop
    SliderAdjRangeInput m_MassNumSlicesSlider;
    Choice m_MassDirChoice;

    ToggleButton m_MassPropTxtToggle;
    StringOutput m_MassPropTxtOutput;
    TriggerButton m_MassPropTxtSelect;


    TriggerButton m_Evaluate;
    TriggerButton m_ShowResultsViewer;

    TriggerButton m_ApplyRotation;
    TriggerButton m_MakeMeshGeom;

    Output m_ResultOutput;

};


#endif
