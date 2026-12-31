//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "ManageMeasureScreen.h"
#include "ScreenMgr.h"
#include "MeasureMgr.h"
#include "APIDefines.h"
#include "UnitConversion.h"
#include "Geom.h"
#include "Vehicle.h"
#include "VehicleMgr.h"
#include "Measure.h"
#include "Parm.h"
#include "ResultsMgr.h"
#include "VspSurf.h"
#include <algorithm>
#include <cstdio>

ManageMeasureScreen::ManageMeasureScreen( ScreenMgr * mgr ) : TabScreen( mgr, 900, 680, "Measure" )
{
    m_FLTK_Window->callback( staticCloseCB, this );
    m_MenuTabs->callback( staticScreenCB, this );

    Fl_Group* ruler_tab = AddTab( "Rulers" );
    Fl_Group* ruler_group = AddSubGroup( ruler_tab, 5 );
    m_RulerLayout.SetGroupAndScreen( ruler_group, this );

    Fl_Group* probe_tab = AddTab( "Probe" );
    Fl_Group* probe_group = AddSubGroup( probe_tab, 5 );
    m_ProbeLayout.SetGroupAndScreen( probe_group, this );

    Fl_Group* RSTprobe_tab = AddTab( "RST Probe" );
    Fl_Group* RSTprobe_group = AddSubGroup( RSTprobe_tab, 5 );
    m_RSTProbeLayout.SetGroupAndScreen( RSTprobe_group, this );

    Fl_Group* protractor_tab = AddTab( "Protractors" );
    Fl_Group* protractor_group = AddSubGroup( protractor_tab, 5 );
    m_ProtractorLayout.SetGroupAndScreen( protractor_group, this );

    m_RulerLayout.SetInputWidth( 100 );
    m_RulerLayout.SetButtonWidth( 75 );

    m_RulerLengthUnitChoice.AddItem( "mm", vsp::LEN_MM );
    m_RulerLengthUnitChoice.AddItem( "cm", vsp::LEN_CM );
    m_RulerLengthUnitChoice.AddItem( "m", vsp::LEN_M );
    m_RulerLengthUnitChoice.AddItem( "in", vsp::LEN_IN );
    m_RulerLengthUnitChoice.AddItem( "ft", vsp::LEN_FT );
    m_RulerLengthUnitChoice.AddItem( "yd", vsp::LEN_YD );
    m_RulerLengthUnitChoice.AddItem( "Unitless", vsp::LEN_UNITLESS );

    m_RulerLayout.AddChoice( m_RulerLengthUnitChoice, "Length Unit" );

    m_RulerBrowser = m_RulerLayout.AddVspBrowser( 75 );
    m_RulerBrowser->Init( this, m_RulerLayout.GetGroup() );
    m_RulerBrowser->type( FL_MULTI_BROWSER );

    m_RulerLayout.AddYGap();

    m_RulerLayout.AddInput( m_RulerNameInput, "Name:" );

    m_RulerLayout.SetSameLineFlag( true );
    m_RulerLayout.SetButtonWidth( m_RulerLayout.GetW() / 5.0 );
    m_RulerLayout.SetFitWidthFlag( false );
    m_RulerLayout.AddButton( m_AddRulerButton, "Add", m_RulerLayout.GetX() );
    m_RulerLayout.AddButton( m_RemoveRulerButton, "Delete" );
    m_RulerLayout.AddButton( m_RemoveAllRulersButton, "Delete All" );
    m_RulerLayout.AddButton( m_ShowAllRulersButton, "Show All" );
    m_RulerLayout.AddButton( m_HideAllRulersButton, "Hide All" );

    m_RulerLayout.ForceNewLine();
    m_RulerLayout.SetSameLineFlag( false );
    m_RulerLayout.SetFitWidthFlag( true );
    m_RulerLayout.SetButtonWidth( 75 );

    m_RulerLayout.AddYGap();

    m_RulerLayout.AddDividerBox( "Ruler Control" );

    m_RulerLayout.AddYGap();

    m_RulerDirectionChoice.AddItem( "All", vsp::ALL_DIR );
    m_RulerDirectionChoice.AddItem( "X", vsp::X_DIR );
    m_RulerDirectionChoice.AddItem( "Y", vsp::Y_DIR );
    m_RulerDirectionChoice.AddItem( "Z", vsp::Z_DIR );

    m_RulerLayout.SetSameLineFlag( true );
    m_RulerLayout.AddChoice( m_RulerDirectionChoice, "Direction", m_RulerLayout.GetW() * 0.5 );
    m_RulerLayout.AddButton( m_VisibleRulerButton, "Visible", m_RulerLayout.GetW() * 0.5 );
    m_RulerLayout.ForceNewLine();


    m_RulerLayout.AddYGap();

    int colw = ( m_RulerLayout.GetW() - ( 5 * 2) ) / 3.0;


    m_RulerLayout.SetFitWidthFlag( true );
    m_RulerLayout.SetSameLineFlag( false );

    m_RulerLayout.AddSubGroupLayout( m_RulerCol1Layout, colw, 80 );
    m_RulerLayout.AddX( colw + 5 );

    m_RulerLayout.AddSubGroupLayout( m_RulerCol2Layout, colw, 80 );
    m_RulerLayout.AddX( colw + 5 );

    m_RulerLayout.AddSubGroupLayout( m_RulerCol3Layout, colw, 80 );


    m_StartGeom.AddExcludeType( PT_CLOUD_GEOM_TYPE );
    m_EndGeom.AddExcludeType( PT_CLOUD_GEOM_TYPE );

    m_RulerCol1Layout.AddGeomPicker( m_StartGeom, 0, "Start Geom" );
    m_RulerCol1Layout.AddChoice( m_StartSurfChoice, "Surface" );
    m_RulerCol1Layout.AddSlider( m_StartUSlider, "Start U", 1.0, "%5.4f" );
    m_RulerCol1Layout.AddSlider( m_StartWSlider, "Start W", 1.0, "%5.4f" );

    m_RulerCol2Layout.AddGeomPicker( m_EndGeom, 0, "End Geom" );
    m_RulerCol2Layout.AddChoice( m_EndSurfChoice, "Surface" );
    m_RulerCol2Layout.AddSlider( m_EndUSlider, "End U", 1.0, "%5.4f" );
    m_RulerCol2Layout.AddSlider( m_EndWSlider, "End W", 1.0, "%5.4f" );

    m_RulerCol3Layout.AddSlider( m_XOffsetSlider, "X Offset", 10.0, "%5.4f" );
    m_RulerCol3Layout.AddSlider( m_YOffsetSlider, "Y Offset", 10.0, "%5.4f" );
    m_RulerCol3Layout.AddSlider( m_ZOffsetSlider, "Z Offset", 10.0, "%5.4f" );
    m_RulerCol3Layout.AddSlider( m_PrecisionSlider, "Precision", 10.0, "%5.0f" );


    m_RulerLayout.ForceNewLine();
    m_RulerLayout.AddY( 60 );

    m_RulerLayout.SetFitWidthFlag( true );
    m_RulerLayout.SetSameLineFlag( false );


    m_RulerLayout.AddYGap();

    m_RulerLayout.AddButton( m_AttachRulerButton, "Re-Attach" );
    m_RulerLayout.AddYGap();


    m_RulerLayout.AddDividerBox( "Results" );

    m_RulerLayout.AddYGap();

    m_RulerLayout.AddDividerBox( "Displacement" );

    m_RulerLayout.AddOutput( m_DeltaXOutput, "Delta X", "%6.5g" );
    m_RulerLayout.AddOutput( m_DeltaYOutput, "Delta Y", "%6.5g" );
    m_RulerLayout.AddOutput( m_DeltaZOutput, "Delta Z", "%6.5g" );

    m_RulerLayout.AddYGap();

    m_RulerLayout.AddDividerBox( "Distance" );

    m_RulerLayout.AddOutput( m_DistanceOutput, "Distance", "%6.5g" );

    m_RulerLayout.AddYGap();

    m_RulerAttrEditor.Init( &m_RulerLayout, ruler_group, this, staticScreenCB, true, m_RulerLayout.GetY(), m_RulerLayout.GetRemainY() );

    /* Probe Layout  ***********************************************/

    m_ProbeLayout.SetInputWidth( 100 );
    m_ProbeLayout.SetButtonWidth( 75 );

    m_ProbeLengthUnitChoice.AddItem( "mm", vsp::LEN_MM );
    m_ProbeLengthUnitChoice.AddItem( "cm", vsp::LEN_CM );
    m_ProbeLengthUnitChoice.AddItem( "m", vsp::LEN_M );
    m_ProbeLengthUnitChoice.AddItem( "in", vsp::LEN_IN );
    m_ProbeLengthUnitChoice.AddItem( "ft", vsp::LEN_FT );
    m_ProbeLengthUnitChoice.AddItem( "yd", vsp::LEN_YD );
    m_ProbeLengthUnitChoice.AddItem( "Unitless", vsp::LEN_UNITLESS );

    m_ProbeLayout.AddChoice( m_ProbeLengthUnitChoice, "Length Unit" );

    m_ProbeBrowser = m_ProbeLayout.AddVspBrowser( 75 );
    m_ProbeBrowser->Init( this, m_ProbeLayout.GetGroup() );
    m_ProbeBrowser->type( FL_MULTI_BROWSER );

    m_ProbeLayout.AddYGap();

    m_ProbeLayout.AddInput( m_ProbeNameInput, "Name:" );

    m_ProbeLayout.SetSameLineFlag( true );
    m_ProbeLayout.SetButtonWidth( m_ProbeLayout.GetW() / 5.0 );
    m_ProbeLayout.SetFitWidthFlag( false );
    m_ProbeLayout.AddButton( m_AddProbeButton, "Add", m_ProbeLayout.GetX() );
    m_ProbeLayout.AddButton( m_RemoveProbeButton, "Delete" );
    m_ProbeLayout.AddButton( m_RemoveAllProbesButton, "Delete All" );
    m_ProbeLayout.AddButton( m_ShowAllProbesButton, "Show All" );
    m_ProbeLayout.AddButton( m_HideAllProbesButton, "Hide All" );

    m_ProbeLayout.ForceNewLine();
    m_ProbeLayout.SetSameLineFlag( false );
    m_ProbeLayout.SetFitWidthFlag( true );
    m_ProbeLayout.SetButtonWidth( 75 );

    m_ProbeLayout.AddYGap();

    m_ProbeLayout.AddDividerBox( "Probe Control" );

    m_ProbeLayout.AddYGap();

    m_ProbeGeom.AddExcludeType( PT_CLOUD_GEOM_TYPE );

    m_ProbeLayout.SetSameLineFlag( true );

    m_ProbeLayout.AddGeomPicker( m_ProbeGeom, 2.0 * m_ProbeLayout.GetW() / 3, "Geom" );
    m_ProbeLayout.AddChoice( m_ProbeSurfChoice, "Surface", 2.0 * m_ProbeLayout.GetW() / 3 );
    m_ProbeLayout.AddButton( m_VisibleProbeButton, "Visible", m_ProbeLayout.GetX() );
    m_ProbeLayout.ForceNewLine();

    m_ProbeLayout.SetSameLineFlag( false );

    m_ProbeLayout.AddSlider( m_ProbeUSlider, "U", 1.0, "%5.4f" );
    m_ProbeLayout.AddSlider( m_ProbeWSlider, "W", 1.0, "%5.4f" );
    m_ProbeLayout.AddSlider( m_ProbeLenSlider, "Len", 1.0, "%5.2f" );

    m_ProbeLayout.AddYGap();

    m_ProbeLayout.AddSlider( m_ProbePrecisionSlider, "Precision", 10.0, "%5.0f" );

    m_ProbeLayout.AddYGap();

    m_ProbeLayout.AddButton( m_AttachProbeButton, "Re-Attach" );

    m_ProbeLayout.AddYGap();

    m_ProbeLayout.AddDividerBox( "Results" );

    m_ProbeLayout.AddYGap();


    m_ProbeLayout.SetFitWidthFlag( true );
    m_ProbeLayout.SetSameLineFlag( false );

    m_ProbeLayout.AddSubGroupLayout( m_ProbeCol1Layout, colw, 95 );
    m_ProbeLayout.AddX( colw + 5 );

    m_ProbeLayout.AddSubGroupLayout( m_ProbeCol2Layout, colw, 95 );
    m_ProbeLayout.AddX( colw + 5 );

    m_ProbeLayout.AddSubGroupLayout( m_ProbeCol3Layout, colw, 95 );


    m_ProbeCol1Layout.AddDividerBox( "Position" );

    m_ProbeCol1Layout.AddOutput( m_XOutput, "X", "%6.5g" );
    m_ProbeCol1Layout.AddOutput( m_YOutput, "Y", "%6.5g" );
    m_ProbeCol1Layout.AddOutput( m_ZOutput, "Z", "%6.5g" );

    m_ProbeCol2Layout.AddDividerBox( "Normal" );

    m_ProbeCol2Layout.AddOutput( m_NXOutput, "$N_X$", "%6.5g" );
    m_ProbeCol2Layout.AddOutput( m_NYOutput, "$N_Y$", "%6.5g" );
    m_ProbeCol2Layout.AddOutput( m_NZOutput, "$N_Z$", "%6.5g" );

    m_ProbeCol3Layout.AddDividerBox( "Curvature" );

    m_ProbeCol3Layout.AddOutput( m_K1Output, "K Max", "%6.5g" );
    m_ProbeCol3Layout.AddOutput( m_K2Output, "K Min", "%6.5g" );
    m_ProbeCol3Layout.AddOutput( m_KaOutput, "K Mean", "%6.5g" );
    m_ProbeCol3Layout.AddOutput( m_KgOutput, "K Gaussian", "%6.5g" );

    m_ProbeLayout.ForceNewLine();
    m_ProbeLayout.AddY( 75 );

    m_ProbeLayout.AddYGap();

    m_ProbeAttrEditor.Init( &m_ProbeLayout, probe_group, this, staticScreenCB, true, m_ProbeLayout.GetY(), m_ProbeLayout.GetRemainY() );

    /* RSTprobe Layout  ***********************************************/

    m_RSTProbeLayout.SetInputWidth( 100 );
    m_RSTProbeLayout.SetButtonWidth( 75 );

    m_RSTProbeLengthUnitChoice.AddItem( "mm", vsp::LEN_MM );
    m_RSTProbeLengthUnitChoice.AddItem( "cm", vsp::LEN_CM );
    m_RSTProbeLengthUnitChoice.AddItem( "m", vsp::LEN_M );
    m_RSTProbeLengthUnitChoice.AddItem( "in", vsp::LEN_IN );
    m_RSTProbeLengthUnitChoice.AddItem( "ft", vsp::LEN_FT );
    m_RSTProbeLengthUnitChoice.AddItem( "yd", vsp::LEN_YD );
    m_RSTProbeLengthUnitChoice.AddItem( "Unitless", vsp::LEN_UNITLESS );

    m_RSTProbeLayout.AddChoice( m_RSTProbeLengthUnitChoice, "Length Unit" );

    m_RSTProbeBrowser = m_RSTProbeLayout.AddVspBrowser( 75 );
    m_RSTProbeBrowser->Init( this, m_RSTProbeLayout.GetGroup() );
    m_RSTProbeBrowser->type( FL_MULTI_BROWSER );

    m_RSTProbeLayout.AddYGap();

    m_RSTProbeLayout.AddInput( m_RSTProbeNameInput, "Name:" );

    m_RSTProbeLayout.SetSameLineFlag( true );
    m_RSTProbeLayout.SetButtonWidth( m_RSTProbeLayout.GetW() / 5.0 );
    m_RSTProbeLayout.SetFitWidthFlag( false );
    m_RSTProbeLayout.AddButton( m_AddRSTProbeButton, "Add", m_RSTProbeLayout.GetX() );
    m_RSTProbeLayout.AddButton( m_RemoveRSTProbeButton, "Delete" );
    m_RSTProbeLayout.AddButton( m_RemoveAllRSTProbesButton, "Delete All" );
    m_RSTProbeLayout.AddButton( m_ShowAllRSTProbesButton, "Show All" );
    m_RSTProbeLayout.AddButton( m_HideAllRSTProbesButton, "Hide All" );

    m_RSTProbeLayout.ForceNewLine();
    m_RSTProbeLayout.SetSameLineFlag( false );
    m_RSTProbeLayout.SetFitWidthFlag( true );
    m_RSTProbeLayout.SetButtonWidth( 75 );

    m_RSTProbeLayout.AddYGap();

    m_RSTProbeLayout.AddDividerBox( "Probe Control" );

    m_RSTProbeLayout.AddYGap();

    m_RSTProbeGeom.AddExcludeType( PT_CLOUD_GEOM_TYPE );

    m_RSTProbeLayout.SetSameLineFlag( true );

    m_RSTProbeLayout.AddGeomPicker( m_RSTProbeGeom, 2.0 * m_RSTProbeLayout.GetW() / 3, "Geom" );
    m_RSTProbeLayout.AddChoice( m_RSTProbeSurfChoice, "Surface", 2.0 * m_RSTProbeLayout.GetW() / 3 );
    m_RSTProbeLayout.AddButton( m_VisibleRSTProbeButton, "Visible", m_RSTProbeLayout.GetX() - m_RSTProbeLayout.GetStartX() );
    m_RSTProbeLayout.ForceNewLine();

    m_RSTProbeLayout.AddYGap();

    int col2w = ( m_RulerLayout.GetW() - 5 ) / 2.0;

    m_RSTProbeLayout.SetFitWidthFlag( true );
    m_RSTProbeLayout.SetSameLineFlag( false );

    m_RSTProbeLayout.AddSubGroupLayout( m_RSTProbeCol1Layout, col2w, 106 );
    m_RSTProbeLayout.AddX( col2w + 5 );

    m_RSTProbeLayout.AddSubGroupLayout( m_RSTProbeCol2Layout, col2w, 106 );



    m_RSTProbeCol1Layout.AddButton( m_ProbeRSTToggle, "RST" );
    m_RSTProbeCol1Layout.AddSlider( m_ProbeRSlider, "R", 1.0, "%5.4f" );
    m_RSTProbeCol1Layout.AddSlider( m_ProbeSSlider, "S", 1.0, "%5.4f" );
    m_RSTProbeCol1Layout.AddSlider( m_ProbeTSlider, "T", 1.0, "%5.4f" );
    m_RSTProbeCol1Layout.AddYGap();
    m_RSTProbeCol1Layout.AddSlider( m_RSTProbeLenSlider, "Len", 1.0, "%5.2f" );


    m_RSTProbeCol2Layout.AddButton( m_ProbeLMNToggle, "LMN" );
    m_RSTProbeCol2Layout.AddSlider( m_ProbeLSlider, "L", 1.0, "%5.4f" );
    m_RSTProbeCol2Layout.AddSlider( m_ProbeMSlider, "M", 1.0, "%5.4f" );
    m_RSTProbeCol2Layout.AddSlider( m_ProbeNSlider, "N", 1.0, "%5.4f" );
    m_RSTProbeCol2Layout.AddYGap();
    m_RSTProbeCol2Layout.AddSlider( m_RSTProbePrecisionSlider, "Precision", 10.0, "%5.0f" );

    m_ProbeRSTLMNToggle.Init( this );
    m_ProbeRSTLMNToggle.AddButton( m_ProbeRSTToggle.GetFlButton() );
    m_ProbeRSTLMNToggle.AddButton( m_ProbeLMNToggle.GetFlButton() );

    m_RSTProbeLayout.ForceNewLine();
    m_RSTProbeLayout.AddY( 86 );

    m_RSTProbeLayout.SetFitWidthFlag( true );
    m_RSTProbeLayout.SetSameLineFlag( false );

    m_RSTProbeLayout.AddYGap();

    m_RSTProbeLayout.AddButton( m_AttachRSTProbeButton, "Re-Attach" );

    m_RSTProbeLayout.AddYGap();

    m_RSTProbeLayout.AddDividerBox( "Results" );

    m_RSTProbeLayout.AddYGap();

    m_RSTProbeLayout.AddDividerBox( "Position" );

    m_RSTProbeLayout.AddOutput( m_RSTXOutput, "X", "%6.5g" );
    m_RSTProbeLayout.AddOutput( m_RSTYOutput, "Y", "%6.5g" );
    m_RSTProbeLayout.AddOutput( m_RSTZOutput, "Z", "%6.5g" );

    m_RSTProbeLayout.AddYGap();

    m_RSTAttrEditor.Init( &m_RSTProbeLayout, RSTprobe_group, this, staticScreenCB, true, m_RSTProbeLayout.GetY(), m_RSTProbeLayout.GetRemainY() );

    /* Protractor Layout  ***********************************************/

    m_ProtractorLayout.SetInputWidth( 100 );
    m_ProtractorLayout.SetButtonWidth( 75 );

    m_ProtractorLayout.AddYGap();

    m_ProtractorBrowser = m_ProtractorLayout.AddVspBrowser( 75 );
    m_ProtractorBrowser->Init( this, m_ProtractorLayout.GetGroup() );
    m_ProtractorBrowser->type( FL_MULTI_BROWSER );

    m_ProtractorLayout.AddYGap();

    m_ProtractorLayout.AddInput( m_ProtractorNameInput, "Name:" );

    m_ProtractorLayout.SetSameLineFlag( true );
    m_ProtractorLayout.SetButtonWidth( m_ProtractorLayout.GetW() / 5.0 );
    m_ProtractorLayout.SetFitWidthFlag( false );
    m_ProtractorLayout.AddButton( m_AddProtractorButton, "Add", m_ProtractorLayout.GetX() );
    m_ProtractorLayout.AddButton( m_RemoveProtractorButton, "Delete" );
    m_ProtractorLayout.AddButton( m_RemoveAllProtractorsButton, "Delete All" );
    m_ProtractorLayout.AddButton( m_ShowAllProtractorsButton, "Show All" );
    m_ProtractorLayout.AddButton( m_HideAllProtractorsButton, "Hide All" );

    m_ProtractorLayout.ForceNewLine();
    m_ProtractorLayout.SetSameLineFlag( false );
    m_ProtractorLayout.SetFitWidthFlag( true );
    m_ProtractorLayout.SetButtonWidth( 75 );

    m_ProtractorLayout.AddYGap();

    m_ProtractorLayout.AddDividerBox( "Protractor Control" );

    m_ProtractorLayout.AddYGap();

    m_ProtractorDirectionChoice.AddItem( "All", vsp::ALL_DIR );
    m_ProtractorDirectionChoice.AddItem( "X", vsp::X_DIR );
    m_ProtractorDirectionChoice.AddItem( "Y", vsp::Y_DIR );
    m_ProtractorDirectionChoice.AddItem( "Z", vsp::Z_DIR );

    m_ProtractorLayout.SetSameLineFlag( true );
    m_ProtractorLayout.AddChoice( m_ProtractorDirectionChoice, "Direction", m_ProtractorLayout.GetW() * 0.5 );
    m_ProtractorLayout.AddButton( m_VisibleProtractorButton, "Visible", m_ProtractorLayout.GetW() * 0.5 );
    m_ProtractorLayout.ForceNewLine();

    m_ProtractorLayout.AddYGap();

    m_ProtractorStartGeom.AddExcludeType( PT_CLOUD_GEOM_TYPE );
    m_ProtractorMidGeom.AddExcludeType( PT_CLOUD_GEOM_TYPE );
    m_ProtractorEndGeom.AddExcludeType( PT_CLOUD_GEOM_TYPE );

    m_ProtractorLayout.SetFitWidthFlag( true );
    m_ProtractorLayout.SetSameLineFlag( false );

    m_ProtractorLayout.AddSubGroupLayout( m_ProtractorCol1Layout, colw, 80 );
    m_ProtractorLayout.AddX( colw + 5 );

    m_ProtractorLayout.AddSubGroupLayout( m_ProtractorCol2Layout, colw, 80 );
    m_ProtractorLayout.AddX( colw + 5 );

    m_ProtractorLayout.AddSubGroupLayout( m_ProtractorCol3Layout, colw, 80 );


    m_ProtractorCol1Layout.AddGeomPicker( m_ProtractorStartGeom, 0, "Start Geom" );
    m_ProtractorCol1Layout.AddChoice( m_ProtractorStartSurfChoice, "Surface" );
    m_ProtractorCol1Layout.AddSlider( m_ProtractorStartUSlider, "Start U", 1.0, "%5.4f" );
    m_ProtractorCol1Layout.AddSlider( m_ProtractorStartWSlider, "Start W", 1.0, "%5.4f" );

    m_ProtractorCol2Layout.AddGeomPicker( m_ProtractorMidGeom, 0, "Mid Geom" );
    m_ProtractorCol2Layout.AddChoice( m_ProtractorMidSurfChoice, "Surface" );
    m_ProtractorCol2Layout.AddSlider( m_ProtractorMidUSlider, "Mid U", 1.0, "%5.4f" );
    m_ProtractorCol2Layout.AddSlider( m_ProtractorMidWSlider, "Mid W", 1.0, "%5.4f" );

    m_ProtractorCol3Layout.AddGeomPicker( m_ProtractorEndGeom, 0, "End Geom" );
    m_ProtractorCol3Layout.AddChoice( m_ProtractorEndSurfChoice, "Surface" );
    m_ProtractorCol3Layout.AddSlider( m_ProtractorEndUSlider, "End U", 1.0, "%5.4f" );
    m_ProtractorCol3Layout.AddSlider( m_ProtractorEndWSlider, "End W", 1.0, "%5.4f" );


    m_ProtractorLayout.ForceNewLine();
    m_ProtractorLayout.AddY( 60 );

    m_ProtractorLayout.SetFitWidthFlag( true );
    m_ProtractorLayout.SetSameLineFlag( false );

    m_ProtractorLayout.AddYGap();


    m_ProtractorLayout.SetSameLineFlag( true );
    m_ProtractorLayout.AddSlider( m_ProtractorOffsetSlider, "Offset", 10.0, "%5.4f", m_ProtractorLayout.GetW() * 0.5 );
    m_ProtractorLayout.AddSlider( m_ProtractorPrecisionSlider, "Precision", 10.0, "%5.0f" );
    m_ProtractorLayout.ForceNewLine();

    m_ProtractorLayout.SetSameLineFlag( false );

    m_ProtractorLayout.AddYGap();

    m_ProtractorLayout.AddButton( m_AttachProtractorButton, "Re-Attach" );

    m_ProtractorLayout.AddYGap();

    m_ProtractorLayout.AddDividerBox( "Results" );

    m_ProtractorLayout.AddYGap();

    m_ProtractorLayout.AddDividerBox( "Projected Angles" );

    m_ProtractorLayout.AddOutput( m_ThetaXOutput, "Theta X", "%6.5g" );
    m_ProtractorLayout.AddOutput( m_ThetaYOutput, "Theta Y", "%6.5g" );
    m_ProtractorLayout.AddOutput( m_ThetaZOutput, "Theta Z", "%6.5g" );

    m_ProtractorLayout.AddYGap();

    m_ProtractorLayout.AddDividerBox( "Angle" );

    m_ProtractorLayout.AddOutput( m_ThetaOutput, "Theta", "%6.5g" );

    m_ProtractorLayout.AddYGap();

    m_ProtAttrEditor.Init( &m_ProtractorLayout, protractor_group, this, staticScreenCB, true, m_ProtractorLayout.GetY(), m_ProtractorLayout.GetRemainY() );

    ruler_tab->show();
}

ManageMeasureScreen::~ManageMeasureScreen()
{
}

void ManageMeasureScreen::Show()
{
    m_ScreenMgr->SetUpdateFlag( true );
    TabScreen::Show();
}

void ManageMeasureScreen::Hide()
{
    VspScreen::Hide();
    m_ScreenMgr->SetUpdateFlag( true );
}

bool ManageMeasureScreen::Update()
{
    char str[255];
    TabScreen::Update();

    Vehicle* vPtr = VehicleMgr.GetVehicle();
    std::vector < Ruler * > rulers = MeasureMgr.GetRulerVec();

    m_RulerLengthUnitChoice.Update( vPtr->m_MeasureLenUnit.GetID() );
    m_ProbeLengthUnitChoice.Update( vPtr->m_MeasureLenUnit.GetID() );
    m_RSTProbeLengthUnitChoice.Update( vPtr->m_MeasureLenUnit.GetID() );

    int ruler_v_pos = m_RulerBrowser->vposition();
    m_RulerBrowser->clear();
    // Add rulers to browser.
    for( int i = 0; i < ( int )rulers.size(); i++ )
    {
        string rulerName = "";
        if ( rulers[i]->GetAttrCollection()->GetAttrDataFlag() )
        {
            rulerName = "@C" + std::to_string(FL_DARK_MAGENTA)+"@.";
        }
        rulerName += rulers[i]->GetName();

        m_RulerBrowser->add( rulerName.c_str() );
    }

    m_RulerBrowser->vposition( ruler_v_pos );

    //==== Sync selection with current ruler, which may be changed outside this browser ====//
    int index = MeasureMgr.GetCurrRulerIndex();
    if ( index >= 0 && index < ( int )rulers.size() )
    {
        if ( m_RulerSelVec.size() != 1 || m_RulerSelVec[0] != index )
        {
            m_RulerSelVec.clear();
            m_RulerSelVec.push_back( index );
        }
        m_RulerBrowser->ScrollToLine( index + 1 );
    }
    else if ( m_RulerSelVec.size() == 1 )
    {
        m_RulerSelVec.clear();
    }

    //==== Repopulate browser with existing selection ====//
    for ( int i = 0; i < ( int )m_RulerSelVec.size(); i++ )
    {
        if ( m_RulerSelVec[i] >= 0 && m_RulerSelVec[i] < ( int )rulers.size() )
        {
            // offset by +1 to convert to browser indexing
            m_RulerBrowser->select( m_RulerSelVec[i] + 1 );
        }
    }


    m_StartSurfChoice.ClearItems();
    m_EndSurfChoice.ClearItems();

    // Ruler / Text Panel.
    Ruler * ruler = MeasureMgr.GetCurrentRuler();

    if ( ruler )
    {
        m_RulerDirectionChoice.Update( ruler->m_Component.GetID() );

        m_PrecisionSlider.Update( ruler->m_Precision.GetID() );

        m_StartGeom.SetGeomChoice( ruler->m_OriginGeomID );

        m_RulerNameInput.Update( ruler->GetName() );

        m_StartUSlider.Update( ruler->m_OriginU.GetID() );
        m_StartWSlider.Update( ruler->m_OriginW.GetID() );

        m_VisibleRulerButton.Update( ruler->m_Visible.GetID() );

        m_XOffsetSlider.Update( ruler->m_XOffset.GetID() );
        m_YOffsetSlider.Update( ruler->m_YOffset.GetID() );
        m_ZOffsetSlider.Update( ruler->m_ZOffset.GetID() );

        Geom* geom_start = vPtr->FindGeom( ruler->m_OriginGeomID );

        if ( geom_start )
        {
            int nsurf = geom_start->GetNumTotalSurfs();

            for ( int i = 0; i < nsurf; ++i )
            {
                snprintf( str, sizeof( str ),  "Surf_%d", i );
                m_StartSurfChoice.AddItem( str );
            }
            m_StartSurfChoice.UpdateItems();


            if( ruler->m_OriginIndx() < 0 || ruler->m_OriginIndx() >= nsurf )
            {
                ruler->m_OriginIndx = 0;
            }
            m_StartSurfChoice.SetVal( ruler->m_OriginIndx() );
        }

        m_EndGeom.SetGeomChoice( ruler->m_EndGeomID );

        m_EndUSlider.Update( ruler->m_EndU.GetID() );
        m_EndWSlider.Update( ruler->m_EndW.GetID() );

        snprintf( str, sizeof( str ),  "%%.%df", ruler->m_Precision() );

        m_DeltaXOutput.SetFormat( str );
        m_DeltaYOutput.SetFormat( str );
        m_DeltaZOutput.SetFormat( str );
        m_DistanceOutput.SetFormat( str );

        string lenunit = LenUnitName( vPtr->m_MeasureLenUnit() );
        m_DeltaXOutput.SetSuffix( lenunit );
        m_DeltaYOutput.SetSuffix( lenunit );
        m_DeltaZOutput.SetSuffix( lenunit );
        m_DistanceOutput.SetSuffix( lenunit );

        m_DeltaXOutput.Update( ruler->m_DeltaX.GetID() );
        m_DeltaYOutput.Update( ruler->m_DeltaY.GetID() );
        m_DeltaZOutput.Update( ruler->m_DeltaZ.GetID() );
        m_DistanceOutput.Update( ruler->m_Distance.GetID() );

        Geom* geom_end = vPtr->FindGeom( ruler->m_EndGeomID );

        if ( geom_end )
        {
            int nsurf = geom_end->GetNumTotalSurfs();

            for ( int i = 0; i < nsurf; ++i )
            {
                snprintf( str, sizeof( str ),  "Surf_%d", i );
                m_EndSurfChoice.AddItem( str );
            }
            m_EndSurfChoice.UpdateItems();

            if( ruler->m_EndIndx() < 0 || ruler->m_EndIndx() >= nsurf )
            {
                ruler->m_EndIndx = 0;
            }
            m_EndSurfChoice.SetVal( ruler->m_EndIndx() );
        }

        m_RulerAttrEditor.SetEditorCollID( ruler->m_AttrCollection.GetID() );
    }
    else
    {
        m_VisibleRulerButton.Update( "" );
        m_RulerDirectionChoice.Update( "" );

        m_StartGeom.SetGeomChoice( "" );
        m_EndGeom.SetGeomChoice( "" );

        m_StartUSlider.Update( "" );
        m_StartWSlider.Update( "" );
        m_EndUSlider.Update( "" );
        m_EndWSlider.Update( "" );

        m_XOffsetSlider.Update( "" );
        m_YOffsetSlider.Update( "" );
        m_ZOffsetSlider.Update( "" );

        m_PrecisionSlider.Update("" );

        m_RulerNameInput.Update( "" );

        m_DeltaXOutput.Update( "" );
        m_DeltaYOutput.Update( "" );
        m_DeltaZOutput.Update( "" );

        m_DistanceOutput.Update( "" );

        m_RulerAttrEditor.SetEditorCollID();
    }

    m_StartGeom.Update();
    m_EndGeom.Update();

    std::vector < Probe * > probes = MeasureMgr.GetProbeVec();

    int probe_v_pos = m_ProbeBrowser->vposition();
    m_ProbeBrowser->clear();
    // Add probes to browser.
    for( int i = 0; i < ( int )probes.size(); i++ )
    {
        string probeName = "";
        if ( probes[i]->GetAttrCollection()->GetAttrDataFlag() )
        {
            probeName = "@C" + std::to_string(FL_DARK_MAGENTA)+"@.";
        }
        probeName += probes[i]->GetName();

        m_ProbeBrowser->add( probeName.c_str() );
    }

    m_ProbeBrowser->vposition( probe_v_pos );

    //==== Sync selection with current probe, which may be changed outside this browser ====//
    index = MeasureMgr.GetCurrProbeIndex();
    if ( index >= 0 && index < ( int )probes.size() )
    {
        if ( m_ProbeSelVec.size() != 1 || m_ProbeSelVec[0] != index )
        {
            m_ProbeSelVec.clear();
            m_ProbeSelVec.push_back( index );
        }
        m_ProbeBrowser->ScrollToLine( index + 1 );
    }
    else if ( m_ProbeSelVec.size() == 1 )
    {
        m_ProbeSelVec.clear();
    }

    //==== Repopulate browser with existing selection ====//
    for ( int i = 0; i < ( int )m_ProbeSelVec.size(); i++ )
    {
        if ( m_ProbeSelVec[i] >= 0 && m_ProbeSelVec[i] < ( int )probes.size() )
        {
            // offset by +1 to convert to browser indexing
            m_ProbeBrowser->select( m_ProbeSelVec[i] + 1 );
        }
    }


    m_ProbeSurfChoice.ClearItems();

    // Ruler / Text Panel.
    Probe * probe = MeasureMgr.GetCurrentProbe();

    if ( probe )
    {
        m_ProbeGeom.SetGeomChoice( probe->m_OriginGeomID );

        m_ProbeNameInput.Update( probe->GetName() );

        m_ProbeUSlider.Update( probe->m_OriginU.GetID() );
        m_ProbeWSlider.Update( probe->m_OriginW.GetID() );
        m_ProbeLenSlider.Update( probe->m_Len.GetID() );

        m_ProbePrecisionSlider.Update( probe->m_Precision.GetID() );

        m_VisibleProbeButton.Update( probe->m_Visible.GetID() );

        Geom* geom_start = vPtr->FindGeom( probe->m_OriginGeomID );

        if ( geom_start )
        {
            int nsurf = geom_start->GetNumTotalSurfs();

            for ( int i = 0; i < nsurf; ++i )
            {
                snprintf( str, sizeof( str ),  "Surf_%d", i );
                m_ProbeSurfChoice.AddItem( str );
            }
            m_ProbeSurfChoice.UpdateItems();


            if( probe->m_OriginIndx() < 0 || probe->m_OriginIndx() >= nsurf )
            {
                probe->m_OriginIndx = 0;
            }
            m_ProbeSurfChoice.SetVal( probe->m_OriginIndx() );
        }


        snprintf( str, sizeof( str ),  "%%.%df", probe->m_Precision() );

        m_XOutput.SetFormat( str );
        m_YOutput.SetFormat( str );
        m_ZOutput.SetFormat( str );

        m_NXOutput.SetFormat( str );
        m_NYOutput.SetFormat( str );
        m_NZOutput.SetFormat( str );

        m_K1Output.SetFormat( str );
        m_K2Output.SetFormat( str );
        m_KaOutput.SetFormat( str );
        m_KgOutput.SetFormat( str );

        string lenunit = LenUnitName( vPtr->m_MeasureLenUnit() );
        m_XOutput.SetSuffix( lenunit );
        m_YOutput.SetSuffix( lenunit );
        m_ZOutput.SetSuffix( lenunit );

        char curvunit[255];
        snprintf( curvunit, sizeof( curvunit ), "1/%s", lenunit.c_str() );

        m_K1Output.SetSuffix( string( curvunit ) );
        m_K2Output.SetSuffix( string( curvunit ) );
        m_KaOutput.SetSuffix( string( curvunit ) );
        m_KgOutput.SetSuffix( string( curvunit ) );

        m_XOutput.Update( probe->m_X.GetID() );
        m_YOutput.Update( probe->m_Y.GetID() );
        m_ZOutput.Update( probe->m_Z.GetID() );

        m_NXOutput.Update( probe->m_NX.GetID() );
        m_NYOutput.Update( probe->m_NY.GetID() );
        m_NZOutput.Update( probe->m_NZ.GetID() );

        m_K1Output.Update( probe->m_K1.GetID() );
        m_K2Output.Update( probe->m_K2.GetID() );
        m_KaOutput.Update( probe->m_Ka.GetID() );
        m_KgOutput.Update( probe->m_Kg.GetID() );

        m_ProbeAttrEditor.SetEditorCollID( probe->m_AttrCollection.GetID() );
    }
    else
    {
        m_ProbeGeom.SetGeomChoice( "" );
        m_ProbeSurfChoice.Update( "" );
        m_VisibleProbeButton.Update( "" );

        m_ProbeUSlider.Update( "" );
        m_ProbeWSlider.Update( "" );
        m_ProbeLenSlider.Update( "" );
        m_ProbePrecisionSlider.Update("" );

        m_ProbeNameInput.Update( "" );

        m_XOutput.Update( "" );
        m_YOutput.Update( "" );
        m_ZOutput.Update( "" );

        m_NXOutput.Update( "" );
        m_NYOutput.Update( "" );
        m_NZOutput.Update( "" );

        m_K1Output.Update( "" );
        m_K2Output.Update( "" );
        m_KaOutput.Update( "" );
        m_KgOutput.Update( "" );

        m_ProbeAttrEditor.SetEditorCollID();
    }

    m_ProbeGeom.Update();

    std::vector < RSTProbe * > RSTprobes = MeasureMgr.GetRSTProbeVec();

    int rst_v_pos = m_RSTProbeBrowser->vposition();
    m_RSTProbeBrowser->clear();
    // Add probes to browser.
    for( int i = 0; i < ( int )RSTprobes.size(); i++ )
    {
        string rstName = "";
        if ( RSTprobes[i]->GetAttrCollection()->GetAttrDataFlag() )
        {
            rstName = "@C" + std::to_string(FL_DARK_MAGENTA)+"@.";
        }
        rstName += RSTprobes[i]->GetName();

        m_RSTProbeBrowser->add( rstName.c_str() );
    }

    m_RSTProbeBrowser->vposition( rst_v_pos );

    //==== Sync selection with current RST probe, which may be changed outside this browser ====//
    index = MeasureMgr.GetCurrRSTProbeIndex();
    if ( index >= 0 && index < ( int )RSTprobes.size() )
    {
        if ( m_RSTProbeSelVec.size() != 1 || m_RSTProbeSelVec[0] != index )
        {
            m_RSTProbeSelVec.clear();
            m_RSTProbeSelVec.push_back( index );
        }
        m_RSTProbeBrowser->ScrollToLine( index + 1 );
    }
    else if ( m_RSTProbeSelVec.size() == 1 )
    {
        m_RSTProbeSelVec.clear();
    }

    //==== Repopulate browser with existing selection ====//
    for ( int i = 0; i < ( int )m_RSTProbeSelVec.size(); i++ )
    {
        if ( m_RSTProbeSelVec[i] >= 0 && m_RSTProbeSelVec[i] < ( int )RSTprobes.size() )
        {
            // offset by +1 to convert to browser indexing
            m_RSTProbeBrowser->select( m_RSTProbeSelVec[i] + 1 );
        }
    }


    m_RSTProbeSurfChoice.ClearItems();

    // Ruler / Text Panel.
    RSTProbe * RSTprobe = MeasureMgr.GetCurrentRSTProbe();

    if ( RSTprobe )
    {
        m_RSTProbeGeom.SetGeomChoice( RSTprobe->m_OriginGeomID );

        m_RSTProbeNameInput.Update( RSTprobe->GetName() );

        m_ProbeRSTLMNToggle.Update( RSTprobe->m_LMNFlag.GetID() );

        m_ProbeRSlider.Update( RSTprobe->m_OriginR.GetID() );
        m_ProbeSSlider.Update( RSTprobe->m_OriginS.GetID() );
        m_ProbeTSlider.Update( RSTprobe->m_OriginT.GetID() );

        m_ProbeLSlider.Update( RSTprobe->m_OriginL.GetID() );
        m_ProbeMSlider.Update( RSTprobe->m_OriginM.GetID() );
        m_ProbeNSlider.Update( RSTprobe->m_OriginN.GetID() );

        if ( RSTprobe->m_LMNFlag() )
        {
            m_ProbeLSlider.Activate();
            m_ProbeMSlider.Activate();
            m_ProbeNSlider.Activate();
            m_ProbeRSlider.Deactivate();
            m_ProbeSSlider.Deactivate();
            m_ProbeTSlider.Deactivate();
        }
        else
        {
            m_ProbeLSlider.Deactivate();
            m_ProbeMSlider.Deactivate();
            m_ProbeNSlider.Deactivate();
            m_ProbeRSlider.Activate();
            m_ProbeSSlider.Activate();
            m_ProbeTSlider.Activate();
        }

        m_RSTProbeLenSlider.Update( RSTprobe->m_Len.GetID() );

        m_RSTProbePrecisionSlider.Update( RSTprobe->m_Precision.GetID() );

        m_VisibleRSTProbeButton.Update( RSTprobe->m_Visible.GetID() );

        Geom* geom_start = vPtr->FindGeom( RSTprobe->m_OriginGeomID );

        if ( geom_start )
        {
            int nsurf = geom_start->GetNumTotalSurfs();

            for ( int i = 0; i < nsurf; ++i )
            {
                snprintf( str, sizeof( str ),  "Surf_%d", i );
                m_RSTProbeSurfChoice.AddItem( str );
            }
            m_RSTProbeSurfChoice.UpdateItems();


            if( RSTprobe->m_OriginIndx() < 0 || RSTprobe->m_OriginIndx() >= nsurf )
            {
                RSTprobe->m_OriginIndx = 0;
            }
            m_RSTProbeSurfChoice.SetVal( RSTprobe->m_OriginIndx() );
        }


        snprintf( str, sizeof( str ),  "%%.%df", RSTprobe->m_Precision() );

        m_RSTXOutput.SetFormat( str );
        m_RSTYOutput.SetFormat( str );
        m_RSTZOutput.SetFormat( str );

        string lenunit = LenUnitName( vPtr->m_MeasureLenUnit() );
        m_RSTXOutput.SetSuffix( lenunit );
        m_RSTYOutput.SetSuffix( lenunit );
        m_RSTZOutput.SetSuffix( lenunit );

        char curvunit[255];
        snprintf( curvunit, sizeof( curvunit ), "1/%s", lenunit.c_str() );

        m_RSTXOutput.Update( RSTprobe->m_X.GetID() );
        m_RSTYOutput.Update( RSTprobe->m_Y.GetID() );
        m_RSTZOutput.Update( RSTprobe->m_Z.GetID() );

        m_RSTAttrEditor.SetEditorCollID( RSTprobe->m_AttrCollection.GetID() );
    }
    else
    {
        m_ProbeRSTLMNToggle.Update( "" );
        m_RSTProbeGeom.SetGeomChoice("" );
        m_RSTProbeSurfChoice.Update( "" );
        m_VisibleRSTProbeButton.Update( "" );

        m_ProbeRSlider.Update( "" );
        m_ProbeSSlider.Update( "" );
        m_ProbeTSlider.Update( "" );

        m_ProbeLSlider.Update( "" );
        m_ProbeMSlider.Update( "" );
        m_ProbeNSlider.Update( "" );

        m_RSTProbeLenSlider.Update("" );
        m_RSTProbePrecisionSlider.Update("" );

        m_RSTXOutput.Update( "" );
        m_RSTYOutput.Update( "" );
        m_RSTZOutput.Update( "" );

        m_RSTAttrEditor.SetEditorCollID();
   }

    m_RSTProbeGeom.Update();

    std::vector < Protractor * > protractors = MeasureMgr.GetProtractorVec();

    int prot_v_pos = m_ProtractorBrowser->vposition();
    m_ProtractorBrowser->clear();
    // Add protractors to browser.
    for( int i = 0; i < ( int )protractors.size(); i++ )
    {
        string protName = "";
        if ( protractors[i]->GetAttrCollection()->GetAttrDataFlag() )
        {
            protName = "@C" + std::to_string(FL_DARK_MAGENTA)+"@.";
        }
        protName += protractors[i]->GetName();

        m_ProtractorBrowser->add( protName.c_str() );
    }

    m_ProtractorBrowser->vposition( prot_v_pos );

    //==== Sync selection with current protractor, which may be changed outside this browser ====//
    index = MeasureMgr.GetCurrProtractorIndex();
    if ( index >= 0 && index < ( int )protractors.size() )
    {
        if ( m_ProtractorSelVec.size() != 1 || m_ProtractorSelVec[0] != index )
        {
            m_ProtractorSelVec.clear();
            m_ProtractorSelVec.push_back( index );
        }
        m_ProtractorBrowser->ScrollToLine( index + 1 );
    }
    else if ( m_ProtractorSelVec.size() == 1 )
    {
        m_ProtractorSelVec.clear();
    }

    //==== Repopulate browser with existing selection ====//
    for ( int i = 0; i < ( int )m_ProtractorSelVec.size(); i++ )
    {
        if ( m_ProtractorSelVec[i] >= 0 && m_ProtractorSelVec[i] < ( int )protractors.size() )
        {
            // offset by +1 to convert to browser indexing
            m_ProtractorBrowser->select( m_ProtractorSelVec[i] + 1 );
        }
    }


    m_ProtractorStartSurfChoice.ClearItems();
    m_ProtractorMidSurfChoice.ClearItems();
    m_ProtractorEndSurfChoice.ClearItems();

    // Protractor / Text Panel.
    Protractor * protractor = MeasureMgr.GetCurrentProtractor();

    if ( protractor )
    {
        m_ProtractorDirectionChoice.Update( protractor->m_Component.GetID() );

        m_ProtractorStartGeom.SetGeomChoice( protractor->m_OriginGeomID );

        m_ProtractorNameInput.Update( protractor->GetName() );

        m_ProtractorStartUSlider.Update( protractor->m_OriginU.GetID() );
        m_ProtractorStartWSlider.Update( protractor->m_OriginW.GetID() );

        m_ProtractorPrecisionSlider.Update( protractor->m_Precision.GetID() );

        m_VisibleProtractorButton.Update( protractor->m_Visible.GetID() );

        m_ProtractorOffsetSlider.Update( protractor->m_Offset.GetID() );

        Geom* geom_start = vPtr->FindGeom( protractor->m_OriginGeomID );

        if ( geom_start )
        {
            int nsurf = geom_start->GetNumTotalSurfs();

            for ( int i = 0; i < nsurf; ++i )
            {
                snprintf( str, sizeof( str ),  "Surf_%d", i );
                m_ProtractorStartSurfChoice.AddItem( str );
            }
            m_ProtractorStartSurfChoice.UpdateItems();


            if( protractor->m_OriginIndx() < 0 || protractor->m_OriginIndx() >= nsurf )
            {
                protractor->m_OriginIndx = 0;
            }
            m_ProtractorStartSurfChoice.SetVal( protractor->m_OriginIndx() );
        }

        m_ProtractorMidGeom.SetGeomChoice( protractor->m_MidGeomID );

        m_ProtractorMidUSlider.Update( protractor->m_MidU.GetID() );
        m_ProtractorMidWSlider.Update( protractor->m_MidW.GetID() );


        Geom* geom_mid = vPtr->FindGeom( protractor->m_OriginGeomID );

        if ( geom_mid )
        {
            int nsurf = geom_mid->GetNumTotalSurfs();

            for ( int i = 0; i < nsurf; ++i )
            {
                snprintf( str, sizeof( str ),  "Surf_%d", i );
                m_ProtractorMidSurfChoice.AddItem( str );
            }
            m_ProtractorMidSurfChoice.UpdateItems();


            if( protractor->m_MidIndx() < 0 || protractor->m_MidIndx() >= nsurf )
            {
                protractor->m_MidIndx = 0;
            }
            m_ProtractorMidSurfChoice.SetVal( protractor->m_OriginIndx() );
        }

        m_ProtractorEndGeom.SetGeomChoice( protractor->m_EndGeomID );

        m_ProtractorEndUSlider.Update( protractor->m_EndU.GetID() );
        m_ProtractorEndWSlider.Update( protractor->m_EndW.GetID() );


        snprintf( str, sizeof( str ),  "%%.%df", protractor->m_Precision() );

        m_ThetaXOutput.SetFormat( str );
        m_ThetaYOutput.SetFormat( str );
        m_ThetaZOutput.SetFormat( str );
        m_ThetaOutput.SetFormat( str );

        const string deg = string( "deg" ); // ( 1, (char) 176 );

        m_ThetaXOutput.SetSuffix( deg );
        m_ThetaYOutput.SetSuffix( deg );
        m_ThetaZOutput.SetSuffix( deg );
        m_ThetaOutput.SetSuffix( deg );

        m_ThetaXOutput.Update( protractor->m_ThetaX.GetID() );
        m_ThetaYOutput.Update( protractor->m_ThetaY.GetID() );
        m_ThetaZOutput.Update( protractor->m_ThetaZ.GetID() );
        m_ThetaOutput.Update( protractor->m_Theta.GetID() );

        Geom* geom_end = vPtr->FindGeom( protractor->m_EndGeomID );

        if ( geom_end )
        {
            int nsurf = geom_end->GetNumTotalSurfs();

            for ( int i = 0; i < nsurf; ++i )
            {
                snprintf( str, sizeof( str ),  "Surf_%d", i );
                m_ProtractorEndSurfChoice.AddItem( str );
            }
            m_ProtractorEndSurfChoice.UpdateItems();

            if( protractor->m_EndIndx() < 0 || protractor->m_EndIndx() >= nsurf )
            {
                protractor->m_EndIndx = 0;
            }
            m_ProtractorEndSurfChoice.SetVal( protractor->m_EndIndx() );
        }

        m_ProtAttrEditor.SetEditorCollID( protractor->m_AttrCollection.GetID() );
    }
    else
    {
        m_ProtractorDirectionChoice.Update( "" );
        m_VisibleProtractorButton.Update( "" );

        m_ProtractorStartGeom.SetGeomChoice( "" );
        m_ProtractorMidGeom.SetGeomChoice( "" );
        m_ProtractorEndGeom.SetGeomChoice( "" );

        m_ProtractorStartSurfChoice.Update( "" );
        m_ProtractorMidSurfChoice.Update( "" );
        m_ProtractorEndSurfChoice.Update( "" );

        m_ProtractorStartUSlider.Update( "" );
        m_ProtractorStartWSlider.Update( "" );
        m_ProtractorMidUSlider.Update( "" );
        m_ProtractorMidWSlider.Update( "" );
        m_ProtractorEndUSlider.Update( "" );
        m_ProtractorEndWSlider.Update( "" );

        m_ProtractorOffsetSlider.Update( "" );

        m_ProtractorPrecisionSlider.Update( "" );
        m_ProtractorNameInput.Update( "" );

        m_ThetaXOutput.Update( "" );
        m_ThetaYOutput.Update( "" );
        m_ThetaZOutput.Update( "" );

        m_ThetaOutput.Update( "" );

        m_ProtAttrEditor.SetEditorCollID();
    }

    m_RulerAttrEditor.Update();
    m_ProbeAttrEditor.Update();
    m_RSTAttrEditor.Update();
    m_ProtAttrEditor.Update();

    m_ProtractorStartGeom.Update();
    m_ProtractorMidGeom.Update();
    m_ProtractorEndGeom.Update();

    m_FLTK_Window->redraw();
    return true;
}

void ManageMeasureScreen::CallBack( Fl_Widget * w )
{
    m_RulerBrowser->HidePopupInput();
    m_ProbeBrowser->HidePopupInput();
    m_RSTProbeBrowser->HidePopupInput();
    m_ProtractorBrowser->HidePopupInput();

    if ( w == m_RulerBrowser )
    {
        // apply popup rename callback
        if ( m_RulerBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_ENTER )
        {
            Ruler * ruler = MeasureMgr.GetCurrentRuler();
            if ( ruler )
            {
                string rname = m_RulerBrowser->GetPopupValue();
                ruler->SetName( rname );
            }
        }

        // update selection
        m_RulerBrowser->GetSelected( m_RulerSelVec );
        if ( m_RulerSelVec.size() == 1 )
        {
            MeasureMgr.SetCurrRulerIndex( m_RulerSelVec[0] );
        }
        else
        {
            MeasureMgr.SetCurrRulerIndex( -1 );
        }

        // open popup if double clicked
        if ( m_RulerBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_OPEN )
        {
            Ruler * ruler = MeasureMgr.GetCurrentRuler();
            if ( ruler )
            {
                m_RulerBrowser->InsertPopupInput( ruler->GetName(), m_RulerBrowser->value() );
            }
        }
    }
    else if ( w == m_ProbeBrowser )
    {
        // apply popup rename callback
        if ( m_ProbeBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_ENTER )
        {
            Probe * probe = MeasureMgr.GetCurrentProbe();
            if ( probe )
            {
                string pname = m_ProbeBrowser->GetPopupValue();
                probe->SetName( pname );
            }
        }

        // update selection
        m_ProbeBrowser->GetSelected( m_ProbeSelVec );
        if ( m_ProbeSelVec.size() == 1 )
        {
            MeasureMgr.SetCurrProbeIndex( m_ProbeSelVec[0] );
        }
        else
        {
            MeasureMgr.SetCurrProbeIndex( -1 );
        }

        // open popup if double clicked
        if ( m_ProbeBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_OPEN )
        {
            Probe * probe = MeasureMgr.GetCurrentProbe();
            if ( probe )
            {
                m_ProbeBrowser->InsertPopupInput( probe->GetName(), m_ProbeBrowser->value() );
            }
        }
    }
    else if (w == m_RSTProbeBrowser )
    {
        // apply popup rename callback
        if ( m_RSTProbeBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_ENTER )
        {
            RSTProbe * rst = MeasureMgr.GetCurrentRSTProbe();
            if ( rst )
            {
                string rstname = m_RSTProbeBrowser->GetPopupValue();
                rst->SetName( rstname );
            }
        }

        // update selection
        m_RSTProbeBrowser->GetSelected( m_RSTProbeSelVec );
        if ( m_RSTProbeSelVec.size() == 1 )
        {
            MeasureMgr.SetCurrRSTProbeIndex( m_RSTProbeSelVec[0] );
        }
        else
        {
            MeasureMgr.SetCurrRSTProbeIndex( -1 );
        }

        // open popup if double clicked
        if ( m_RSTProbeBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_OPEN )
        {
            RSTProbe * rst = MeasureMgr.GetCurrentRSTProbe();
            if ( rst )
            {
                m_RSTProbeBrowser->InsertPopupInput( rst->GetName(), m_RSTProbeBrowser->value() );
            }
        }
    }
    else if ( w == m_ProtractorBrowser )
    {
        // apply popup rename callback
        if ( m_ProtractorBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_ENTER )
        {
            Protractor * prot = MeasureMgr.GetCurrentProtractor();
            if ( prot )
            {
                string protname = m_ProtractorBrowser->GetPopupValue();
                prot->SetName( protname );
            }
        }

        // update selection
        m_ProtractorBrowser->GetSelected( m_ProtractorSelVec );
        if ( m_ProtractorSelVec.size() == 1 )
        {
            MeasureMgr.SetCurrProtractorIndex( m_ProtractorSelVec[0] );
        }
        else
        {
            MeasureMgr.SetCurrProtractorIndex( -1 );
        }

        // open popup if double clicked
        if ( m_ProtractorBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_OPEN )
        {
            Protractor * prot = MeasureMgr.GetCurrentProtractor();
            if ( prot )
            {
                m_ProtractorBrowser->InsertPopupInput( prot->GetName(), m_ProtractorBrowser->value() );
            }
        }
    }

    m_RulerAttrEditor.DeviceCB( w );
    m_ProbeAttrEditor.DeviceCB( w );
    m_RSTAttrEditor.DeviceCB( w );
    m_ProtAttrEditor.DeviceCB( w );

    m_ScreenMgr->SetUpdateFlag( true );
}

void ManageMeasureScreen::CloseCallBack( Fl_Widget *w )
{
    m_ScreenMgr->SetUpdateFlag( true );
    Hide();
}

void ManageMeasureScreen::GuiDeviceCallBack( GuiDevice* device )
{
    m_RulerBrowser->HidePopupInput();
    m_ProbeBrowser->HidePopupInput();
    m_RSTProbeBrowser->HidePopupInput();
    m_ProtractorBrowser->HidePopupInput();

    if ( device == &m_AddRulerButton )
    {
        MeasureMgr.CreateAndAddRuler();
    }
    else if ( device == &m_RemoveRulerButton )
    {
        if ( !m_RulerSelVec.empty() )
        {
            // delete in descending index order so remaining selected indices stay valid
            for ( int i = ( int )m_RulerSelVec.size() - 1; i >= 0; i-- )
            {
                MeasureMgr.DelRuler( m_RulerSelVec[i] );
            }

            // select the ruler that shifts into the first deleted slot, or the new last ruler
            int index = min( m_RulerSelVec[0], ( int )MeasureMgr.GetRulerVec().size() - 1 );
            MeasureMgr.SetCurrRulerIndex( index );
            m_RulerSelVec.clear();
            if ( index > -1 )
            {
                m_RulerSelVec.push_back( index );
            }
        }
    }
    else if ( device == &m_RemoveAllRulersButton )
    {
        MeasureMgr.DelAllRulers();
        m_RulerSelVec.clear();
    }
    else if ( device == &m_ShowAllRulersButton )
    {
        MeasureMgr.ShowAllRulers();
    }
    else if ( device == &m_HideAllRulersButton )
    {
        MeasureMgr.HideAllRulers();
    }
    else if ( device == &m_RulerNameInput )
    {
        Ruler * ruler = MeasureMgr.GetCurrentRuler();
        if ( ruler )
        {
            ruler->SetName( m_RulerNameInput.GetString() );
        }
    }
    else if ( device == &m_AttachRulerButton )
    {
        Ruler * ruler = MeasureMgr.GetCurrentRuler();
        if ( ruler )
        {
            ruler->Reset();
        }
    }
    else if ( device == & m_StartGeom )
    {
        Ruler * ruler = MeasureMgr.GetCurrentRuler();
        if ( ruler )
        {
            ruler->m_OriginGeomID = m_StartGeom.GetGeomChoice();
        }
    }
    else if ( device == & m_EndGeom )
    {
        Ruler * ruler = MeasureMgr.GetCurrentRuler();
        if ( ruler )
        {
            ruler->m_EndGeomID = m_EndGeom.GetGeomChoice();
        }
    }
    else if ( device == &m_StartSurfChoice )
    {
        Ruler * ruler = MeasureMgr.GetCurrentRuler();
        if ( ruler )
        {
            ruler->m_OriginIndx = m_StartSurfChoice.GetVal();
        }
    }
    else if ( device == &m_EndSurfChoice )
    {
        Ruler * ruler = MeasureMgr.GetCurrentRuler();
        if ( ruler )
        {
            ruler->m_EndIndx = m_EndSurfChoice.GetVal();
        }
    }
    else if ( device == &m_AddProbeButton )
    {
        MeasureMgr.CreateAndAddProbe();
    }
    else if ( device == &m_RemoveProbeButton )
    {
        if ( !m_ProbeSelVec.empty() )
        {
            // delete in descending index order so remaining selected indices stay valid
            for ( int i = ( int )m_ProbeSelVec.size() - 1; i >= 0; i-- )
            {
                MeasureMgr.DelProbe( m_ProbeSelVec[i] );
            }

            // select the probe that shifts into the first deleted slot, or the new last probe
            int index = min( m_ProbeSelVec[0], ( int )MeasureMgr.GetProbeVec().size() - 1 );
            MeasureMgr.SetCurrProbeIndex( index );
            m_ProbeSelVec.clear();
            if ( index > -1 )
            {
                m_ProbeSelVec.push_back( index );
            }
        }
    }
    else if ( device == &m_RemoveAllProbesButton )
    {
        MeasureMgr.DelAllProbes();
        m_ProbeSelVec.clear();
    }
    else if ( device == &m_ShowAllProbesButton )
    {
        MeasureMgr.ShowAllProbes();
    }
    else if ( device == &m_HideAllProbesButton )
    {
        MeasureMgr.HideAllProbes();
    }
    else if ( device == &m_ProbeNameInput )
    {
        Probe * probe = MeasureMgr.GetCurrentProbe();
        if ( probe )
        {
            probe->SetName( m_ProbeNameInput.GetString() );
        }
    }
    else if ( device == &m_AttachProbeButton )
    {
        Probe * probe = MeasureMgr.GetCurrentProbe();
        if ( probe )
        {
            probe->Reset();
        }
    }
    else if ( device == & m_ProbeGeom )
    {
        Probe * probe = MeasureMgr.GetCurrentProbe();
        if ( probe )
        {
            probe->m_OriginGeomID = m_ProbeGeom.GetGeomChoice();
        }
    }
    else if ( device == &m_ProbeSurfChoice )
    {
        Probe * probe = MeasureMgr.GetCurrentProbe();
        if ( probe )
        {
            probe->m_OriginIndx = m_ProbeSurfChoice.GetVal();
        }
    }
    else if ( device == &m_AddRSTProbeButton )
    {
        MeasureMgr.CreateAndAddRSTProbe();
    }
    else if ( device == &m_RemoveRSTProbeButton )
    {
        if ( !m_RSTProbeSelVec.empty() )
        {
            // delete in descending index order so remaining selected indices stay valid
            for ( int i = ( int )m_RSTProbeSelVec.size() - 1; i >= 0; i-- )
            {
                MeasureMgr.DelRSTProbe( m_RSTProbeSelVec[i] );
            }

            // select the RST probe that shifts into the first deleted slot, or the new last RST probe
            int index = min( m_RSTProbeSelVec[0], ( int )MeasureMgr.GetRSTProbeVec().size() - 1 );
            MeasureMgr.SetCurrRSTProbeIndex( index );
            m_RSTProbeSelVec.clear();
            if ( index > -1 )
            {
                m_RSTProbeSelVec.push_back( index );
            }
        }
    }
    else if ( device == &m_RemoveAllRSTProbesButton )
    {
        MeasureMgr.DelAllRSTProbes();
        m_RSTProbeSelVec.clear();
    }
    else if ( device == &m_ShowAllRSTProbesButton )
    {
        MeasureMgr.ShowAllRSTProbes();
    }
    else if ( device == &m_HideAllRSTProbesButton )
    {
        MeasureMgr.HideAllRSTProbes();
    }
    else if ( device == &m_RSTProbeNameInput )
    {
        RSTProbe * RSTprobe = MeasureMgr.GetCurrentRSTProbe();
        if ( RSTprobe )
        {
            RSTprobe->SetName(m_RSTProbeNameInput.GetString() );
        }
    }
    else if ( device == &m_AttachRSTProbeButton )
    {
        RSTProbe * RSTprobe = MeasureMgr.GetCurrentRSTProbe();
        if ( RSTprobe )
        {
            RSTprobe->Reset();
        }
    }
    else if ( device == & m_RSTProbeGeom )
    {
        RSTProbe * RSTprobe = MeasureMgr.GetCurrentRSTProbe();
        if ( RSTprobe )
        {
            RSTprobe->m_OriginGeomID = m_RSTProbeGeom.GetGeomChoice();
        }
    }
    else if ( device == &m_RSTProbeSurfChoice )
    {
        RSTProbe * RSTprobe = MeasureMgr.GetCurrentRSTProbe();
        if ( RSTprobe )
        {
            RSTprobe->m_OriginIndx = m_RSTProbeSurfChoice.GetVal();
        }
    }
    if ( device == &m_AddProtractorButton )
    {
        MeasureMgr.CreateAndAddProtractor();
    }
    else if ( device == &m_RemoveProtractorButton )
    {
        if ( !m_ProtractorSelVec.empty() )
        {
            // delete in descending index order so remaining selected indices stay valid
            for ( int i = ( int )m_ProtractorSelVec.size() - 1; i >= 0; i-- )
            {
                MeasureMgr.DelProtractor( m_ProtractorSelVec[i] );
            }

            // select the protractor that shifts into the first deleted slot, or the new last protractor
            int index = min( m_ProtractorSelVec[0], ( int )MeasureMgr.GetProtractorVec().size() - 1 );
            MeasureMgr.SetCurrProtractorIndex( index );
            m_ProtractorSelVec.clear();
            if ( index > -1 )
            {
                m_ProtractorSelVec.push_back( index );
            }
        }
    }
    else if ( device == &m_RemoveAllProtractorsButton )
    {
        MeasureMgr.DelAllProtractors();
        m_ProtractorSelVec.clear();
    }
    else if ( device == &m_ShowAllProtractorsButton )
    {
        MeasureMgr.ShowAllProtractors();
    }
    else if ( device == &m_HideAllProtractorsButton )
    {
        MeasureMgr.HideAllProtractors();
    }
    else if ( device == &m_ProtractorNameInput )
    {
        Protractor * protractor = MeasureMgr.GetCurrentProtractor();
        if ( protractor )
        {
            protractor->SetName( m_ProtractorNameInput.GetString() );
        }
    }
    else if ( device == &m_AttachProtractorButton )
    {
        Protractor * protractor = MeasureMgr.GetCurrentProtractor();
        if ( protractor )
        {
            protractor->Reset();
        }
    }
    else if ( device == & m_ProtractorStartGeom )
    {
        Protractor * protractor = MeasureMgr.GetCurrentProtractor();
        if ( protractor )
        {
            protractor->m_OriginGeomID = m_ProtractorStartGeom.GetGeomChoice();
        }
    }
    else if ( device == & m_ProtractorMidGeom )
    {
        Protractor * protractor = MeasureMgr.GetCurrentProtractor();
        if ( protractor )
        {
            protractor->m_MidGeomID = m_ProtractorMidGeom.GetGeomChoice();
        }
    }
    else if ( device == & m_ProtractorEndGeom )
    {
        Protractor * protractor = MeasureMgr.GetCurrentProtractor();
        if ( protractor )
        {
            protractor->m_EndGeomID = m_ProtractorEndGeom.GetGeomChoice();
        }
    }
    else if ( device == &m_ProtractorStartSurfChoice )
    {
        Protractor * protractor = MeasureMgr.GetCurrentProtractor();
        if ( protractor )
        {
            protractor->m_OriginIndx = m_ProtractorStartSurfChoice.GetVal();
        }
    }
    else if ( device == &m_ProtractorMidSurfChoice )
    {
        Protractor * protractor = MeasureMgr.GetCurrentProtractor();
        if ( protractor )
        {
            protractor->m_MidIndx = m_ProtractorMidSurfChoice.GetVal();
        }
    }

    m_RulerAttrEditor.GuiDeviceCallBack( device );
    m_ProbeAttrEditor.GuiDeviceCallBack( device );
    m_RSTAttrEditor.GuiDeviceCallBack( device );
    m_ProtAttrEditor.GuiDeviceCallBack( device );

    m_ScreenMgr->SetUpdateFlag( true );
}

void ManageMeasureScreen::GetCollIDs( vector < string > &collIDVec )
{
    Fl_Group* tab_grp = dynamic_cast<Fl_Group*>( GetTabs()->value() );
    Fl_Group* rul_group = m_RulerLayout.GetGroup();
    Fl_Group* prb_group = m_ProbeLayout.GetGroup();
    Fl_Group* rst_group = m_RSTProbeLayout.GetGroup();
    Fl_Group* prt_group = m_ProtractorLayout.GetGroup();

    if ( tab_grp == rul_group->parent() )
    {
        m_RulerAttrEditor.GetCollIDs( collIDVec );
    }
    if ( tab_grp == prb_group->parent() )
    {
        m_ProbeAttrEditor.GetCollIDs( collIDVec );
    }
    if ( tab_grp == rst_group->parent() )
    {
        m_RSTAttrEditor.GetCollIDs( collIDVec );
    }
    if ( tab_grp == prt_group->parent() )
    {
        m_ProtAttrEditor.GetCollIDs( collIDVec );
    }
}

void ManageMeasureScreen::Set( const vec3d &placement, const std::string &targetGeomId )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    Geom * geom = nullptr;

    if ( veh )
    {
        geom = veh->FindGeom( targetGeomId );
    }

    Ruler * ruler = MeasureMgr.GetCurrentRuler();
    if ( ruler )
    {
        if( ruler->m_Stage == STAGE_TWO )
        {
            ruler->m_Stage = STAGE_COMPLETE;

            ruler->m_XOffset = placement.x();
            ruler->m_YOffset = placement.y();
            ruler->m_ZOffset = placement.z();
        }
    }

    if( ruler && geom )
    {
        if ( ruler->m_Stage == STAGE_ZERO )
        {
            ruler->m_Stage = STAGE_ONE;
            ruler->m_OriginGeomID = targetGeomId;

            if ( geom->GetNumTotalSurfs() > 0 )
            {
                int index;
                double u, w;
                geom->ProjPnt01I( placement, index, u, w );

                const VspSurf * surf = geom->GetSurfPtr( index );

                double umapmax = surf->GetUMapMax();
                double umax = surf->GetUMax();

                double uprm = surf->EvalUMapping( u * umax ) / umapmax;

                if ( uprm < 0 )
                {
                    uprm = u;
                }

                ruler->m_OriginU = uprm;
                ruler->m_OriginW = w;
                ruler->m_OriginIndx = index;
            }
            else
            {
                ruler->m_OriginU = 1; // Set to dummy value to trigger update.
                ruler->m_OriginU = 0;
                ruler->m_OriginW = 0;
                ruler->m_OriginIndx = 0;
            }
        }
        else if ( ruler->m_Stage == STAGE_ONE )
        {
            ruler->m_Stage = STAGE_TWO;
            ruler->m_EndGeomID = targetGeomId;

            if ( geom->GetNumTotalSurfs() > 0 )
            {
                int index;
                double u, w;
                geom->ProjPnt01I( placement, index, u, w );

                const VspSurf * surf = geom->GetSurfPtr( index );

                double umapmax = surf->GetUMapMax();
                double umax = surf->GetUMax();

                double uprm = surf->EvalUMapping( u * umax ) / umapmax;

                if ( uprm < 0 )
                {
                    uprm = u;
                }

                ruler->m_EndU = uprm;
                ruler->m_EndW = w;
                ruler->m_EndIndx = index;
            }
            else
            {
                ruler->m_EndU = 1; // Set to dummy value to trigger update.
                ruler->m_EndU = 0;
                ruler->m_EndW = 0;
                ruler->m_EndIndx = 0;
            }
        }
    }

    Probe * probe = MeasureMgr.GetCurrentProbe();
    if ( probe )
    {
        if( probe->m_Stage == STAGE_ONE )
        {
            probe->m_Stage = STAGE_COMPLETE;

            probe->SetLenFromPlacement( placement );
        }
    }

    if( probe && geom )
    {
        if ( probe->m_Stage == STAGE_ZERO )
        {
            probe->m_Stage = STAGE_ONE;
            probe->m_OriginGeomID = targetGeomId;

            if ( geom->GetNumTotalSurfs() > 0 )
            {
                int index;
                double u, w;
                geom->ProjPnt01I( placement, index, u, w );

                const VspSurf * surf = geom->GetSurfPtr( index );

                double umapmax = surf->GetUMapMax();
                double umax = surf->GetUMax();

                double uprm = surf->EvalUMapping( u * umax ) / umapmax;

                if ( uprm < 0 )
                {
                    uprm = u;
                }

                probe->m_OriginU = uprm;
                probe->m_OriginW = w;
                probe->m_OriginIndx = index;
            }
            else
            {
                probe->m_OriginU = 1; // Set to dummy value to trigger update.
                probe->m_OriginU = 0;
                probe->m_OriginW = 0;
                probe->m_OriginIndx = 0;
            }
        }
    }

    RSTProbe * RSTprobe = MeasureMgr.GetCurrentRSTProbe();
    if ( RSTprobe )
    {
        if( RSTprobe->m_Stage == STAGE_ONE )
        {
            RSTprobe->m_Stage = STAGE_COMPLETE;

            RSTprobe->SetLenFromPlacement( placement );
        }
    }

    if( RSTprobe && geom )
    {
        if ( RSTprobe->m_Stage == STAGE_ZERO )
        {
            RSTprobe->m_Stage = STAGE_ONE;
            RSTprobe->m_OriginGeomID = targetGeomId;

            if ( geom->GetNumTotalSurfs() > 0 )
            {
                int index;
                double u, w;
                geom->ProjPnt01I( placement, index, u, w );

                const VspSurf * surf = geom->GetSurfPtr( index );

                double umapmax = surf->GetUMapMax();
                double umax = surf->GetUMax();

                double uprm = surf->EvalUMapping( u * umax ) / umapmax;

                if ( uprm < 0 )
                {
                    uprm = u;
                }

                double r, s, t;
                r = uprm;
                s = 2.0 * w;
                t = 0.0;
                if ( w > 0.5 )
                {
                    s = 2.0 * ( 1.0 - w );
                    t = 1.0;
                }

                RSTprobe->m_OriginR = r;
                RSTprobe->m_OriginS = s;
                RSTprobe->m_OriginT = t;
                RSTprobe->m_OriginIndx = index;
            }
            else
            {
                RSTprobe->m_OriginR = 1; // Set to dummy value to trigger update.
                RSTprobe->m_OriginR = 0;
                RSTprobe->m_OriginS = 0;
                RSTprobe->m_OriginT = 0;
                RSTprobe->m_OriginIndx = 0;
            }
        }
    }

    Protractor * protractor = MeasureMgr.GetCurrentProtractor();
    if ( protractor )
    {
        if( protractor->m_Stage == STAGE_THREE )
        {
            protractor->m_Stage = STAGE_COMPLETE;

            protractor->m_Offset = ( placement - protractor->GetMidPt() ).mag();
        }
    }

    if( protractor && geom )
    {
        if ( protractor->m_Stage == STAGE_ZERO )
        {
            protractor->m_Stage = STAGE_ONE;
            protractor->m_OriginGeomID = targetGeomId;

            if ( geom->GetNumTotalSurfs() > 0 )
            {
                int index;
                double u, w;
                geom->ProjPnt01I( placement, index, u, w );

                const VspSurf * surf = geom->GetSurfPtr( index );

                double umapmax = surf->GetUMapMax();
                double umax = surf->GetUMax();

                double uprm = surf->EvalUMapping( u * umax ) / umapmax;

                if ( uprm < 0 )
                {
                    uprm = u;
                }

                protractor->m_OriginU = uprm;
                protractor->m_OriginW = w;
                protractor->m_OriginIndx = index;
            }
            else
            {
                protractor->m_OriginU = 1; // Set to dummy value to trigger update.
                protractor->m_OriginU = 0;
                protractor->m_OriginW = 0;
                protractor->m_OriginIndx = 0;
            }
        }
        else if ( protractor->m_Stage == STAGE_ONE )
        {
            protractor->m_Stage = STAGE_TWO;
            protractor->m_MidGeomID = targetGeomId;

            if ( geom->GetNumTotalSurfs() > 0 )
            {
                int index;
                double u, w;
                geom->ProjPnt01I( placement, index, u, w );

                const VspSurf * surf = geom->GetSurfPtr( index );

                double umapmax = surf->GetUMapMax();
                double umax = surf->GetUMax();

                double uprm = surf->EvalUMapping( u * umax ) / umapmax;

                if ( uprm < 0 )
                {
                    uprm = u;
                }

                protractor->m_MidU = uprm;
                protractor->m_MidW = w;
                protractor->m_MidIndx = index;
            }
            else
            {
                protractor->m_MidU = 1; // Set to dummy value to trigger update.
                protractor->m_MidU = 0;
                protractor->m_MidW = 0;
                protractor->m_MidIndx = 0;
            }
        }
        else if ( protractor->m_Stage == STAGE_TWO )
        {
            protractor->m_Stage = STAGE_THREE;
            protractor->m_EndGeomID = targetGeomId;

            if ( geom->GetNumTotalSurfs() > 0 )
            {
                int index;
                double u, w;
                geom->ProjPnt01I( placement, index, u, w );

                const VspSurf * surf = geom->GetSurfPtr( index );

                double umapmax = surf->GetUMapMax();
                double umax = surf->GetUMax();

                double uprm = surf->EvalUMapping( u * umax ) / umapmax;

                if ( uprm < 0 )
                {
                    uprm = u;
                }

                protractor->m_EndU = uprm;
                protractor->m_EndW = w;
                protractor->m_EndIndx = index;
            }
            else
            {
                protractor->m_EndU = 1; // Set to dummy value to trigger update.
                protractor->m_EndU = 0;
                protractor->m_EndW = 0;
                protractor->m_EndIndx = 0;
            }
        }
    }
}

std::string ManageMeasureScreen::getFeedbackGroupName()
{
    return std::string( "MeasureGUIGroup" );
}

void ManageMeasureScreen::LoadDrawObjs( vector< DrawObj* > & draw_obj_vec )
{
    MeasureMgr.LoadDrawObjs( draw_obj_vec );

    UpdatePickList();

    for( int i = 0; i < ( int )m_PickList.size(); i++ )
    {
        draw_obj_vec.push_back( &m_PickList[i] );
    }
}

void ManageMeasureScreen::UpdatePickList()
{
    // Load all geom.

    Vehicle* veh = VehicleMgr.GetVehicle();
    vector< Geom* > geom_vec = veh->FindGeomVec( veh->GetGeomVec() );

    m_PickList.clear();

    Ruler * ruler = MeasureMgr.GetCurrentRuler();

    if ( ruler )
    {
        vector < DrawObj *> drawobj;
        ruler->LoadDrawObjs( drawobj );

        if( drawobj.size() > 0 )
        {
            DrawObj * currDrawObj = drawobj[0];
            if( currDrawObj && currDrawObj->m_Ruler.Step == DrawObj::VSP_RULER_STEP_COMPLETE )
            {
                // Do nothing.
            }
            else if( currDrawObj && currDrawObj->m_Ruler.Step == DrawObj::VSP_RULER_STEP_TWO )
            {
                DrawObj pickDO;
                pickDO.m_Type = DrawObj::VSP_PICK_LOCATION;
                pickDO.m_GeomID = PICKLOCHEADER + currDrawObj->m_GeomID;
                pickDO.m_PickSourceID = "";
                pickDO.m_FeedbackGroup = getFeedbackGroupName();

                m_PickList.push_back( pickDO );
            }
            else if( currDrawObj )
            {
                for ( int i = 0; i < ( int ) geom_vec.size(); i++ )
                {
                    vector<DrawObj *> geom_drawObj_vec;
                    geom_vec[i]->LoadMainDrawObjs( geom_drawObj_vec );

                    for ( int j = 0; j < ( int ) geom_drawObj_vec.size(); j++ )
                    {
                        if ( geom_drawObj_vec[j]->m_Visible )
                        {
                            // Ignore bounding boxes.
                            if ( geom_drawObj_vec[j]->m_GeomID.compare( 0, string( BBOXHEADER ).size(), BBOXHEADER ) != 0 )
                            {
                                DrawObj pickDO;
                                pickDO.m_Type = DrawObj::VSP_PICK_VERTEX;
                                pickDO.m_GeomID = PICKVERTEXHEADER + geom_drawObj_vec[j]->m_GeomID;
                                pickDO.m_PickSourceID = geom_drawObj_vec[j]->m_GeomID;
                                pickDO.m_FeedbackGroup = getFeedbackGroupName();

                                m_PickList.push_back( pickDO );
                            }
                        }
                    }
                }
            }
        }
    }

    Probe * probe = MeasureMgr.GetCurrentProbe();

    if ( probe )
    {
        vector < DrawObj *> drawobj;
        probe->LoadDrawObjs( drawobj );

        if( drawobj.size() > 0 )
        {
            DrawObj * currDrawObj = drawobj[0];
            if( currDrawObj && currDrawObj->m_Probe.Step == DrawObj::VSP_PROBE_STEP_COMPLETE )
            {
                // Do nothing.
            }
            else if( currDrawObj && currDrawObj->m_Probe.Step == DrawObj::VSP_PROBE_STEP_ONE )
            {
                DrawObj pickDO;
                pickDO.m_Type = DrawObj::VSP_PICK_LOCATION;
                pickDO.m_GeomID = PICKLOCHEADER + currDrawObj->m_GeomID;
                pickDO.m_PickSourceID = "";
                pickDO.m_FeedbackGroup = getFeedbackGroupName();

                m_PickList.push_back( pickDO );
            }
            else if( currDrawObj )
            {
                for ( int i = 0; i < ( int ) geom_vec.size(); i++ )
                {
                    vector<DrawObj *> geom_drawObj_vec;
                    geom_vec[i]->LoadMainDrawObjs( geom_drawObj_vec );

                    for ( int j = 0; j < ( int ) geom_drawObj_vec.size(); j++ )
                    {
                        if ( geom_drawObj_vec[j]->m_Visible )
                        {
                            // Ignore bounding boxes.
                            if ( geom_drawObj_vec[j]->m_GeomID.compare( 0, string( BBOXHEADER ).size(), BBOXHEADER ) != 0 )
                            {
                                DrawObj pickDO;
                                pickDO.m_Type = DrawObj::VSP_PICK_VERTEX;
                                pickDO.m_GeomID = PICKVERTEXHEADER + geom_drawObj_vec[j]->m_GeomID;
                                pickDO.m_PickSourceID = geom_drawObj_vec[j]->m_GeomID;
                                pickDO.m_FeedbackGroup = getFeedbackGroupName();

                                m_PickList.push_back( pickDO );
                            }
                        }
                    }
                }
            }
        }
    }

    RSTProbe * RSTprobe = MeasureMgr.GetCurrentRSTProbe();

    if ( RSTprobe )
    {
        vector < DrawObj *> drawobj;
        RSTprobe->LoadDrawObjs( drawobj );

        if( drawobj.size() > 0 )
        {
            DrawObj * currDrawObj = drawobj[0];
            if( currDrawObj && currDrawObj->m_Probe.Step == DrawObj::VSP_PROBE_STEP_COMPLETE )
            {
                // Do nothing.
            }
            else if( currDrawObj && currDrawObj->m_Probe.Step == DrawObj::VSP_PROBE_STEP_ONE )
            {
                DrawObj pickDO;
                pickDO.m_Type = DrawObj::VSP_PICK_LOCATION;
                pickDO.m_GeomID = PICKLOCHEADER + currDrawObj->m_GeomID;
                pickDO.m_PickSourceID = "";
                pickDO.m_FeedbackGroup = getFeedbackGroupName();

                m_PickList.push_back( pickDO );
            }
            else if( currDrawObj )
            {
                for ( int i = 0; i < ( int ) geom_vec.size(); i++ )
                {
                    vector<DrawObj *> geom_drawObj_vec;
                    geom_vec[i]->LoadMainDrawObjs( geom_drawObj_vec );

                    for ( int j = 0; j < ( int ) geom_drawObj_vec.size(); j++ )
                    {
                        if ( geom_drawObj_vec[j]->m_Visible )
                        {
                            // Ignore bounding boxes.
                            if ( geom_drawObj_vec[j]->m_GeomID.compare( 0, string( BBOXHEADER ).size(), BBOXHEADER ) != 0 )
                            {
                                DrawObj pickDO;
                                pickDO.m_Type = DrawObj::VSP_PICK_VERTEX;
                                pickDO.m_GeomID = PICKVERTEXHEADER + geom_drawObj_vec[j]->m_GeomID;
                                pickDO.m_PickSourceID = geom_drawObj_vec[j]->m_GeomID;
                                pickDO.m_FeedbackGroup = getFeedbackGroupName();

                                m_PickList.push_back( pickDO );
                            }
                        }
                    }
                }
            }
        }
    }

    Protractor * protractor = MeasureMgr.GetCurrentProtractor();

    if ( protractor )
    {
        vector < DrawObj *> drawobj;
        protractor->LoadDrawObjs( drawobj );

        if( drawobj.size() > 0 )
        {
            DrawObj * currDrawObj = drawobj[0];
            if( currDrawObj && currDrawObj->m_Protractor.Step == DrawObj::VSP_PROTRACTOR_STEP_COMPLETE )
            {
                // Do nothing.
            }
            else if( currDrawObj && currDrawObj->m_Protractor.Step == DrawObj::VSP_PROTRACTOR_STEP_THREE )
            {
                DrawObj pickDO;
                pickDO.m_Type = DrawObj::VSP_PICK_LOCATION;
                pickDO.m_GeomID = PICKLOCHEADER + currDrawObj->m_GeomID;
                pickDO.m_PickSourceID = "";
                pickDO.m_FeedbackGroup = getFeedbackGroupName();

                m_PickList.push_back( pickDO );
            }
            else if( currDrawObj )
            {
                for ( int i = 0; i < ( int ) geom_vec.size(); i++ )
                {
                    vector<DrawObj *> geom_drawObj_vec;
                    geom_vec[i]->LoadMainDrawObjs( geom_drawObj_vec );

                    for ( int j = 0; j < ( int ) geom_drawObj_vec.size(); j++ )
                    {
                        if ( geom_drawObj_vec[j]->m_Visible )
                        {
                            // Ignore bounding boxes.
                            if ( geom_drawObj_vec[j]->m_GeomID.compare( 0, string( BBOXHEADER ).size(), BBOXHEADER ) != 0 )
                            {
                                DrawObj pickDO;
                                pickDO.m_Type = DrawObj::VSP_PICK_VERTEX;
                                pickDO.m_GeomID = PICKVERTEXHEADER + geom_drawObj_vec[j]->m_GeomID;
                                pickDO.m_PickSourceID = geom_drawObj_vec[j]->m_GeomID;
                                pickDO.m_FeedbackGroup = getFeedbackGroupName();

                                m_PickList.push_back( pickDO );
                            }
                        }
                    }
                }
            }
        }
    }
}
