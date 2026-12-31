//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// ParasiteDragScreen.cpp: implementation of the ParasiteDragScreen class.
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#undef _HAS_STD_BYTE
#define _HAS_STD_BYTE 0
#include <windows.h>
#endif

#include "ParasiteDragScreen.h"
#include "MathLabel.h"
#include "ParasiteDragMgr.h"
#include "ModeMgr.h"
#include "Geom.h"
#include "Vehicle.h"
#include "VehicleMgr.h"
#include "APIDefines.h"
#include "Parm.h"
#include "SubSurface.h"

#include <numeric>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <exception>
#include <iomanip>
#include <sstream>
#include <unordered_map>
using namespace std;

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
#define DRAG_TAB_WIDTH 310          // width of the tab group
#define DRAG_TABLE_WIDTH 470        // width of the drag build-up table
#define DRAG_TABLE_PERSISTENT_WIDTH 180 // width of persistent sectino of drag table
#define TOTAL_WINDOW_HEIGHT 640     // Entire Window Height
#define EXECUTE_LAYOUT_HEIGHT 65    // height needed for dividerbox and two buttons
#define TYPICAL_INPUT_WIDTH 70      // input width for most table cells

#define OUT                         // Used to designate which variables are out variables in methods

ParasiteDragScreen::ParasiteDragScreen( ScreenMgr* mgr ) : TabScreen( mgr,
            DRAG_TAB_WIDTH + DRAG_TABLE_WIDTH + DRAG_TABLE_PERSISTENT_WIDTH + 10, TOTAL_WINDOW_HEIGHT,
            "Parasite Drag", "ParasiteDrag.html", EXECUTE_LAYOUT_HEIGHT + 5, DRAG_TABLE_WIDTH + DRAG_TABLE_PERSISTENT_WIDTH + 10 )
{
    // Used for Unit Labels
    string deg( 1, (char) 176 );
    string squared( 1, (char) 178 );
    string cubed( 1, (char) 179 );
    string temp;

    // Other Size Variables
    int drag_table_height = TOTAL_WINDOW_HEIGHT - 160;
    int documentation_display_height = TOTAL_WINDOW_HEIGHT - 165;
    int excrescence_browser_height = TOTAL_WINDOW_HEIGHT - 285;

    // Inputs
    int layoutHeight = TOTAL_WINDOW_HEIGHT;

    m_AddTableDevices = false;

    // Add Tabs
    Fl_Group* overview_tab = AddTab( "Overview" );
    Fl_Group* excrescence_tab = AddTab( "Excrescence" );
    Fl_Group* documentation_tab = AddTab( "Documentation" );

    overview_tab->show();

    //==== Draw Out Outputs Tab ====//
    Fl_Group* outputs_group = AddSubGroup( overview_tab, 5 );
    m_OutputsLayout.SetGroupAndScreen( outputs_group, this );

    // Set up Options Layout on Left Side of GUI
    m_OutputsLayout.AddSubGroupLayout( m_OptionsLayout, DRAG_TAB_WIDTH - 10, layoutHeight - EXECUTE_LAYOUT_HEIGHT );

    // Setup persistent (always shown) sub-groups
    m_PersistenceLayout.SetGroupAndScreen( m_FLTK_Window, this );

    m_PersistenceLayout.AddX( m_OptionsLayout.GetW() + 15 );
    m_PersistenceLayout.AddY( m_OptionsLayout.GetY() );

    // Set up Slot for Component Label Layout in top left corner of Persistent Space to the Right
    m_PersistenceLayout.AddSubGroupLayout( m_ComponentLabelLayout, TYPICAL_INPUT_WIDTH * 2 + 20, m_PersistenceLayout.GetStdHeight() * 2 );

    // Create Scroll Group for Component Label
    m_ComponentLabelScrollGroup = m_ComponentLabelLayout.AddFlScroll( m_PersistenceLayout.GetStdHeight() * 2 );

    m_PersistenceLayout.AddX( m_ComponentLabelLayout.GetW() );

    // Set up Table Labels Layout in Persistent Space to the Right
    m_PersistenceLayout.AddSubGroupLayout( m_MainTableLabelsLayout, DRAG_TABLE_WIDTH - m_ComponentLabelLayout.GetW(), layoutHeight - EXECUTE_LAYOUT_HEIGHT );

    // Create Scroll Group for Table Labels
    m_MainTableLabelsScrollGroup = m_MainTableLabelsLayout.AddFlScroll( m_PersistenceLayout.GetStdHeight() * 2 );

    m_PersistenceLayout.AddX( m_MainTableLabelsLayout.GetW() );

    // Set up Const Table Labels Layout in Persistnet Space to the Right
    m_PersistenceLayout.AddSubGroupLayout( m_ConstantTableLabelsLayout, DRAG_TABLE_PERSISTENT_WIDTH, layoutHeight - EXECUTE_LAYOUT_HEIGHT );

    // Create Scroll Group for Const Labels
    m_ConstTableLabelsScrollGroup = m_ConstantTableLabelsLayout.AddFlScroll( m_PersistenceLayout.GetStdHeight() * 2 );

    m_PersistenceLayout.AddY( m_PersistenceLayout.GetStdHeight() + 2 );
    m_PersistenceLayout.AddX( -( m_MainTableLabelsLayout.GetW() + m_ComponentLabelLayout.GetW() ) );

    // Set up Table Labels Layout in Persistent Space to the Right
    m_PersistenceLayout.AddSubGroupLayout( m_TableCompNamesLayout, TYPICAL_INPUT_WIDTH * 2 + 20, layoutHeight - EXECUTE_LAYOUT_HEIGHT );

    // Create Scroll Group for Table Labels
    m_MainTableCompNamesScrollGroup = m_TableCompNamesLayout.AddFlScroll( drag_table_height - 15 );
    m_MainTableCompNamesScrollGroup->type( Fl_Scroll::VERTICAL );

    m_LabelScrollbarCB = m_MainTableCompNamesScrollGroup->scrollbar.callback();
    m_MainTableCompNamesScrollGroup->scrollbar.callback( staticScreenCB, this );

    m_PersistenceLayout.AddX( m_TableCompNamesLayout.GetW() );

    // Set up Table Layout in Persistent Space to the Right
    m_PersistenceLayout.AddSubGroupLayout( m_TableLayout, DRAG_TABLE_WIDTH - m_TableCompNamesLayout.GetW(), layoutHeight );

    m_FLTK_Window->size_range( m_FLTK_Window->w(), m_FLTK_Window->h() );
    m_TableLayout.SetSameLineFlag( false );

    // Create Scroll Group for Table Rows
    m_MainTableScrollGroup = m_TableLayout.AddFlScroll( drag_table_height );
    m_MainTableScrollGroup->type( Fl_Scroll::BOTH );


    m_TableLayout.SetFitWidthFlag( false );

    // Save Callbacks to Perform Update on Slide Event
    m_MainScrollbarCB = m_MainTableScrollGroup->scrollbar.callback();
    m_MainTableScrollGroup->scrollbar.callback( staticScreenCB, this );
    m_MainTableScrollGroup->scrollbar.when( FL_WHEN_CHANGED );
    m_HScrollbarCB = m_MainTableScrollGroup->hscrollbar.callback();
    m_MainTableScrollGroup->hscrollbar.callback( staticScreenCB, this );
    m_MainTableScrollGroup->hscrollbar.when( FL_WHEN_CHANGED );

    m_PersistenceLayout.AddX( m_TableLayout.GetW() );

    // Set up Constant View Layout
    m_PersistenceLayout.AddSubGroupLayout( m_ConstantViewLayout, DRAG_TABLE_PERSISTENT_WIDTH, layoutHeight - EXECUTE_LAYOUT_HEIGHT );

    // Create Scroll Group for Constant Table Rows
    m_ConstantTableScrollGroup = m_ConstantViewLayout.AddFlScroll( drag_table_height - 15 );
    m_ConstantTableScrollGroup->type( Fl_Scroll::VERTICAL );

    // Save Callback for Vertical Scrollbar to Perform Update on Slide Event
    m_ConstantScrollbarCB = m_ConstantTableScrollGroup->scrollbar.callback();
    m_ConstantTableScrollGroup->scrollbar.callback( staticScreenCB, this );
    m_ConstantTableScrollGroup->scrollbar.when( FL_WHEN_CHANGED );

    m_ConstantViewLayout.AddYGap();

    // Lower left execute and export area
    m_PersistenceLayout.SetY( TOTAL_WINDOW_HEIGHT - EXECUTE_LAYOUT_HEIGHT );
    m_PersistenceLayout.SetX( 5 );
    m_PersistenceLayout.AddSubGroupLayout( m_ExecuteLayout, DRAG_TAB_WIDTH, EXECUTE_LAYOUT_HEIGHT );

    //---- Execute ----//
    m_ExecuteLayout.SetSameLineFlag( false );
    m_ExecuteLayout.SetFitWidthFlag( true );
    m_ExecuteLayout.AddDividerBox( "Execute" );
    m_ExecuteLayout.AddButton( m_calc, "Calculate CD0" );
    m_ExecuteLayout.SetSameLineFlag( true );
    m_ExecuteLayout.SetFitWidthFlag( false );
    m_ExecuteLayout.SetButtonWidth( m_ExecuteLayout.GetW() / 2 );
    m_ExecuteLayout.AddButton( m_SubCompExportToggle, "Export Sub-Components" );
    m_ExecuteLayout.AddButton( m_export, "Export to *.csv" );
    m_ExecuteLayout.ForceNewLine();

    // Add Final Outputs
    m_ConstantViewLayout.SetSameLineFlag( true );
    m_ConstantViewLayout.SetFitWidthFlag( false );
    m_ConstantViewLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH - 10 );
    m_ConstantViewLayout.AddButton( m_fTotalLabel, "" );
    m_fTotalLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_fTotalLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_ConstantViewLayout.AddLabel( "$C_D$", TYPICAL_INPUT_WIDTH - 10 );
    m_ConstantViewLayout.AddLabel( "% Total", TYPICAL_INPUT_WIDTH - 10 );
    m_ConstantViewLayout.SetSameLineFlag( true );
    m_ConstantViewLayout.SetFitWidthFlag( false );
    m_ConstantViewLayout.ForceNewLine();
    m_ConstantViewLayout.SetButtonWidth( 0 );
    m_ConstantViewLayout.SetInputWidth( TYPICAL_INPUT_WIDTH - 10 );
    m_ConstantViewLayout.AddX( -TYPICAL_INPUT_WIDTH );
    m_ConstantViewLayout.AddLabel( "Geom:", TYPICAL_INPUT_WIDTH );
    m_ConstantViewLayout.AddOutput( m_GeomfTotal, "" );
    m_ConstantViewLayout.AddOutput( m_GeomCdTotal, "" );
    m_ConstantViewLayout.AddOutput( m_GeomPercTotal, "" );
    m_ConstantViewLayout.ForceNewLine();

    m_ConstantViewLayout.AddX( -TYPICAL_INPUT_WIDTH );
    m_ConstantViewLayout.AddLabel( "Excres:", TYPICAL_INPUT_WIDTH );
    m_ConstantViewLayout.AddOutput( m_ExcresfTotal, "" );
    m_ConstantViewLayout.AddOutput( m_ExcresCdTotal, "" );
    m_ConstantViewLayout.AddOutput( m_ExcresPercTotal, "" );
    m_ConstantViewLayout.ForceNewLine();
    m_ConstantViewLayout.AddYGap();

    m_ConstantViewLayout.AddX( -TYPICAL_INPUT_WIDTH );
    m_ConstantViewLayout.AddLabel( "Total:", TYPICAL_INPUT_WIDTH );
    m_ConstantViewLayout.AddOutput( m_fTotal, "" );
    m_ConstantViewLayout.AddOutput( m_CDTotal, "" );
    m_ConstantViewLayout.AddOutput( m_PercTotal, "" );

    // Add GUI Elements to Options Layout
    //---- Geometry ----//
    m_OptionsLayout.AddDividerBox( "Geometry" );

    m_OptionsLayout.SetFitWidthFlag( false );
    m_OptionsLayout.SetSameLineFlag( true );

    int bw = m_OptionsLayout.GetChoiceButtonWidth();
    m_OptionsLayout.SetButtonWidth( bw );

    m_OptionsLayout.SetSameLineFlag( true );
    m_OptionsLayout.SetChoiceButtonWidth( 0 );
    m_OptionsLayout.SetFitWidthFlag( false );
    m_OptionsLayout.AddButton( m_SetToggle, "Geometry Set:" );
    m_OptionsLayout.SetFitWidthFlag( true );
    m_OptionsLayout.AddChoice(m_SetChoice, "", bw);
    m_OptionsLayout.ForceNewLine();

    m_OptionsLayout.SetSameLineFlag( true );
    m_OptionsLayout.SetChoiceButtonWidth( 0 );
    m_OptionsLayout.SetFitWidthFlag( false );
    m_OptionsLayout.AddButton( m_ModeToggle, "Mode:" );
    m_OptionsLayout.SetFitWidthFlag( true );
    m_OptionsLayout.AddChoice(m_ModeChoice, "", bw );
    m_OptionsLayout.ForceNewLine();

    m_ModeSetToggleGroup.Init( this );
    m_ModeSetToggleGroup.AddButton( m_SetToggle.GetFlButton() );
    m_ModeSetToggleGroup.AddButton( m_ModeToggle.GetFlButton() );

    m_OptionsLayout.SetFitWidthFlag( true );
    m_OptionsLayout.SetSameLineFlag( false );

    m_OptionsLayout.SetChoiceButtonWidth( bw );


    m_OptionsLayout.AddChoice( m_ModelLengthUnitChoice, "Model Length Unit" );
    m_ModelLengthUnitChoice.AddItem( "mm", vsp::LEN_MM );
    m_ModelLengthUnitChoice.AddItem( "cm", vsp::LEN_CM );
    m_ModelLengthUnitChoice.AddItem( "m", vsp::LEN_M );
    m_ModelLengthUnitChoice.AddItem( "in", vsp::LEN_IN );
    m_ModelLengthUnitChoice.AddItem( "ft", vsp::LEN_FT );
    m_ModelLengthUnitChoice.AddItem( "yd", vsp::LEN_YD );
    m_ModelLengthUnitChoice.AddItem( "Unitless", vsp::LEN_UNITLESS );
    m_ModelLengthUnitChoice.UpdateItems();
    m_OptionsLayout.AddYGap();

    //---- Table Options ----//
    m_OptionsLayout.AddDividerBox( "Equation Selection" );
    m_OptionsLayout.AddChoice( m_LamCfEqnChoice, "Lam. Cf Eqn:" );
    m_LamCfEqnChoice.AddItem( "Blasius", vsp::CF_LAM_BLASIUS );
    m_LamCfEqnChoice.UpdateItems();

    m_OptionsLayout.AddChoice( m_TurbCfEqnChoice, "Turb. Cf Eqn:" );
    m_TurbCfEqnChoice.AddItem( "Explicit Fit of Spalding", vsp::CF_TURB_EXPLICIT_FIT_SPALDING );
    m_TurbCfEqnChoice.AddItem( "Explicit Fit of Spalding-Chi", vsp::CF_TURB_EXPLICIT_FIT_SPALDING_CHI );
    m_TurbCfEqnChoice.AddItem( "Explicit Fit of Schoenherr", vsp::CF_TURB_EXPLICIT_FIT_SCHOENHERR );
    m_TurbCfEqnChoice.AddItem( "Implicit Schoenherr", vsp::CF_TURB_IMPLICIT_SCHOENHERR );
    m_TurbCfEqnChoice.AddItem( "Implicit Karman-Schoenherr", vsp::CF_TURB_IMPLICIT_KARMAN_SCHOENHERR );
    m_TurbCfEqnChoice.AddItem( "Power Law Blasius", vsp::CF_TURB_POWER_LAW_BLASIUS );
    m_TurbCfEqnChoice.AddItem( "Power Law Prandtl Low Re", vsp::CF_TURB_POWER_LAW_PRANDTL_LOW_RE );
    m_TurbCfEqnChoice.AddItem( "Power Law Prandtl Medium Re", vsp::CF_TURB_POWER_LAW_PRANDTL_MEDIUM_RE );
    m_TurbCfEqnChoice.AddItem( "Power Law Prandtl High Re", vsp::CF_TURB_POWER_LAW_PRANDTL_HIGH_RE );
    m_TurbCfEqnChoice.AddItem( "Schlichting", vsp::CF_TURB_SCHLICHTING_COMPRESSIBLE );
    m_TurbCfEqnChoice.AddItem( "Schultz-Grunow Estimate of Schoenherr", vsp::CF_TURB_SCHULTZ_GRUNOW_SCHOENHERR );
    m_TurbCfEqnChoice.SetFlagByVal( vsp::CF_TURB_SCHULTZ_GRUNOW_SCHOENHERR, FL_MENU_DIVIDER );
    m_TurbCfEqnChoice.AddItem( "Roughness Schlichting Avg", vsp::CF_TURB_ROUGHNESS_SCHLICHTING_AVG );
    m_TurbCfEqnChoice.SetFlagByVal( vsp::CF_TURB_ROUGHNESS_SCHLICHTING_AVG, FL_MENU_DIVIDER );
    m_TurbCfEqnChoice.AddItem( "Roughness Schlichting Avg Compressible", vsp::CF_TURB_ROUGHNESS_SCHLICHTING_AVG_FLOW_CORRECTION );
    m_TurbCfEqnChoice.UpdateItems();

    m_OptionsLayout.AddChoice( m_CfCompChoice, "Compressibility:" );
    m_CfCompChoice.AddItem( "None", vsp::CF_COMP_NONE );
    m_CfCompChoice.AddItem( "Van Driest II", vsp::CF_COMP_VAN_DRIEST_II );
    m_CfCompChoice.AddItem( "White-Christoph", vsp::CF_COMP_WHITE_CHRISTOPH );
    m_CfCompChoice.AddItem( "Spalding-Chi", vsp::CF_COMP_SPALDING_CHI );
    m_CfCompChoice.AddItem( "Sommer-Short T'", vsp::CF_COMP_SOMMER_SHORT );
    m_CfCompChoice.AddItem( "Eckert T*", vsp::CF_COMP_ECKERT );
    m_CfCompChoice.AddItem( "Eckert h*", vsp::CF_COMP_ECKERT_ENTHALPY );
    m_CfCompChoice.SetFlagByVal( vsp::CF_COMP_ECKERT_ENTHALPY, FL_MENU_DIVIDER );
    m_CfCompChoice.AddItem( "Winter-Gaudet", vsp::CF_COMP_WINTER_GAUDET );
    m_CfCompChoice.AddItem( "Frankl-Voishel", vsp::CF_COMP_FRANKL_VOISHEL );
    m_CfCompChoice.AddItem( "Hoerner", vsp::CF_COMP_HOERNER );
    m_CfCompChoice.AddItem( "Hoerner Subsonic", vsp::CF_COMP_HOERNER_SUBSONIC );
    m_CfCompChoice.AddItem( "Raymer", vsp::CF_COMP_RAYMER );
    m_CfCompChoice.AddItem( "General Dynamics Hypersonic", vsp::CF_COMP_GD_HYPERSONIC );
    m_CfCompChoice.UpdateItems();

    m_OptionsLayout.AddYGap();

    //---- Reference Area ----//
    int button_width = 65;
    int slider_width = 70;
    int input_width = 70;
    int choice_button_width = 50;
    int choice_list_width = button_width + 10;
    m_OptionsLayout.AddDividerBox( "Reference Area" );
    m_OptionsLayout.SetSameLineFlag( true );
    m_OptionsLayout.SetFitWidthFlag( false );
    m_OptionsLayout.SetChoiceButtonWidth( choice_button_width );
    m_OptionsLayout.SetButtonWidth( m_OptionsLayout.GetW() / 2 );
    m_OptionsLayout.AddButton( m_RefManualToggle, "Manual" );
    m_OptionsLayout.AddButton( m_RefChoiceToggle, "From Model" );
    m_OptionsLayout.ForceNewLine();
    m_OptionsLayout.InitWidthHeightVals();
    m_OptionsLayout.SetSameLineFlag( false );
    m_OptionsLayout.SetFitWidthFlag( true );
    m_OptionsLayout.AddChoice( m_RefWingChoice, "Ref. Wing" );
    m_OptionsLayout.SetFitWidthFlag( false );
    m_OptionsLayout.SetSameLineFlag( true );
    m_OptionsLayout.SetButtonWidth( button_width );
    m_OptionsLayout.SetSliderWidth( slider_width );
    m_OptionsLayout.SetInputWidth( input_width );
    m_OptionsLayout.AddSlider( m_SrefSlider, "Sref", 1000.0, "%7.2f" );
    temp = "ft" + squared;
    m_OptionsLayout.AddButton( m_SrefUnitLabel, temp.c_str() );
    m_SrefUnitLabel.SetWidth( choice_list_width );
    m_SrefUnitLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_OptionsLayout.ForceNewLine();
    m_OptionsLayout.SetFitWidthFlag( true );
    m_OptionsLayout.SetSameLineFlag( false );
    m_RefToggle.Init( this );
    m_RefToggle.AddButton( m_RefManualToggle.GetFlButton() );
    m_RefToggle.AddButton( m_RefChoiceToggle.GetFlButton() );
    m_OptionsLayout.AddYGap();

    //---- Flow Condition ----//
    choice_button_width = 80;
    m_OptionsLayout.SetChoiceButtonWidth( choice_button_width );
    m_OptionsLayout.AddDividerBox( "Flow Condition" );
    m_OptionsLayout.AddChoice( m_FreestreamTypeChoice, "Atmosphere" );
    m_FreestreamTypeChoice.AddItem( "US Standard Atmosphere 1976", vsp::ATMOS_TYPE_US_STANDARD_1976 );
    m_FreestreamTypeChoice.AddItem( "USAF 1966", vsp::ATMOS_TYPE_HERRINGTON_1966 );
    m_FreestreamTypeChoice.AddItem( "Pres + Density Control", vsp::ATMOS_TYPE_MANUAL_P_R );
    m_FreestreamTypeChoice.AddItem( "Pres + Temp Control", vsp::ATMOS_TYPE_MANUAL_P_T );
    m_FreestreamTypeChoice.AddItem( "Density + Temp Control", vsp::ATMOS_TYPE_MANUAL_R_T );
    m_FreestreamTypeChoice.AddItem( "Re/L + Mach Control", vsp::ATMOS_TYPE_MANUAL_RE_L );
    // TODO: Add Total Control of All Parameters
    m_FreestreamTypeChoice.UpdateItems();
    m_OptionsLayout.AddYGap();

    // Atmosphere Properties
    choice_button_width = 0;
    m_OptionsLayout.SetFitWidthFlag( false );
    m_OptionsLayout.SetSameLineFlag( true );
    m_OptionsLayout.SetButtonWidth( button_width );
    m_OptionsLayout.SetSliderWidth( slider_width );
    m_OptionsLayout.SetInputWidth( input_width );
    m_OptionsLayout.SetChoiceButtonWidth( choice_button_width );

    // Velocity Input and Units
    m_OptionsLayout.AddSlider( m_FlowParmVinfSlider, "Vinf", 200.0, "%7.2f" );
    m_OptionsLayout.AddChoice( m_VinfUnitChoice, "" );
    m_VinfUnitChoice.AddItem( "ft/s", vsp::V_UNIT_FT_S );
    m_VinfUnitChoice.AddItem( "m/s", vsp::V_UNIT_M_S );
    m_VinfUnitChoice.AddItem( "mph", vsp::V_UNIT_MPH );
    m_VinfUnitChoice.AddItem( "km/hr", vsp::V_UNIT_KM_HR );
    m_VinfUnitChoice.AddItem( "KEAS", vsp::V_UNIT_KEAS );
    m_VinfUnitChoice.AddItem( "KTAS", vsp::V_UNIT_KTAS );
    m_VinfUnitChoice.AddItem( "Mach", vsp::V_UNIT_MACH );
    m_VinfUnitChoice.UpdateItems();
    m_VinfUnitChoice.SetWidth( choice_list_width );
    m_OptionsLayout.ForceNewLine();

    // Altitude Input and Units
    m_OptionsLayout.AddSlider( m_FlowParmHinfSlider, "Alt", 10000.0, "%7.1f" );
    m_OptionsLayout.AddChoice( m_AltUnitChoice, "" );
    m_AltUnitChoice.AddItem( "ft", vsp::PD_UNITS_IMPERIAL );
    m_AltUnitChoice.AddItem( "m", vsp::PD_UNITS_METRIC );
    m_AltUnitChoice.UpdateItems();
    m_AltUnitChoice.SetWidth( choice_list_width );
    m_OptionsLayout.ForceNewLine();

    // Temperature Input and Units
    m_OptionsLayout.AddSlider( m_FlowParmTempSlider, "Temp", 100.0, "%7.1f" );
    m_OptionsLayout.AddChoice( m_TempUnitChoice, "" );
    m_TempUnitChoice.AddItem( "K", vsp::TEMP_UNIT_K );
    temp = deg + "C";
    m_TempUnitChoice.AddItem( temp, vsp::TEMP_UNIT_C );
    temp = deg + "F";
    m_TempUnitChoice.AddItem( temp, vsp::TEMP_UNIT_F );
    temp = deg + "R";
    m_TempUnitChoice.AddItem( temp, vsp::TEMP_UNIT_R );
    m_TempUnitChoice.UpdateItems();
    m_TempUnitChoice.SetWidth( choice_list_width );
    m_OptionsLayout.ForceNewLine();
    m_OptionsLayout.AddSlider( m_FlowParmDeltaTempSlider, "dTemp", 100.0, "%7.2f" );
    temp = deg + "F";
    m_OptionsLayout.AddButton( m_DeltaTempUnitLabel, temp.c_str() );
    m_DeltaTempUnitLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_DeltaTempUnitLabel.SetWidth( choice_list_width );
    m_DeltaTempUnitLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_OptionsLayout.ForceNewLine();

    // Wall temperature of the compressibility correction; the adiabatic one while the toggle is off
    m_OptionsLayout.AddButton( m_WallTempToggle, "Wall T" );
    m_OptionsLayout.SetButtonWidth( 0 );
    m_OptionsLayout.AddSlider( m_WallTempSlider, "", 100.0, "%7.1f" );
    m_OptionsLayout.SetButtonWidth( button_width );
    m_OptionsLayout.AddButton( m_WallTempUnitLabel, temp.c_str() );
    m_WallTempUnitLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_WallTempUnitLabel.SetWidth( choice_list_width );
    m_WallTempUnitLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_OptionsLayout.ForceNewLine();

    // Pressure Input and Units
    m_OptionsLayout.AddSlider( m_FlowParmPresSlider, "Pres", 100.0, "%7.3f" );
    m_OptionsLayout.AddChoice( m_PresUnitChoice, "" );
    temp = "lbf/ft" + squared;
    m_PresUnitChoice.AddItem( temp, vsp::PRES_UNIT_PSF );
    temp = "lbf/in" + squared;
    m_PresUnitChoice.AddItem( temp, vsp::PRES_UNIT_PSI );
    m_PresUnitChoice.AddItem( "Ba", vsp::PRES_UNIT_BA );
    m_PresUnitChoice.AddItem( "Pa", vsp::PRES_UNIT_PA );
    m_PresUnitChoice.AddItem( "kPa", vsp::PRES_UNIT_KPA );
    m_PresUnitChoice.AddItem( "MPa", vsp::PRES_UNIT_MPA );
    m_PresUnitChoice.AddItem( "inchHg", vsp::PRES_UNIT_INCHHG );
    m_PresUnitChoice.AddItem( "mmHg", vsp::PRES_UNIT_MMHG );
    m_PresUnitChoice.AddItem( "mmH20", vsp::PRES_UNIT_MMH20 );
    m_PresUnitChoice.AddItem( "mB", vsp::PRES_UNIT_MB );
    m_PresUnitChoice.AddItem( "atm", vsp::PRES_UNIT_ATM );
    m_PresUnitChoice.UpdateItems();
    m_PresUnitChoice.SetWidth( choice_list_width );
    m_OptionsLayout.ForceNewLine();

    // Density Input and Units
    m_OptionsLayout.AddSlider( m_FlowParmRhoSlider, "Density", 0.001, "%1.3e" );
    m_OptionsLayout.AddButton( m_RhoUnitLabel, "" );
    m_RhoUnitLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_RhoUnitLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_RhoUnitLabel.SetWidth( choice_list_width );
    m_OptionsLayout.ForceNewLine();

    // Specific Heat Ratio Input and Units
    m_OptionsLayout.AddSlider( m_FlowParmSpecificHeatRatioSlider, "Gamma", 1, "%1.3f" );
    m_OptionsLayout.ForceNewLine();

    // Dynamic Viscosity Input and Units
    m_OptionsLayout.AddSlider( m_FlowParmDynaViscSlider, "Dyn Visc", 0.01, "%1.3e" );
    m_OptionsLayout.AddButton( m_DynViscUnitLabel, "" );
    m_DynViscUnitLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_DynViscUnitLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_DynViscUnitLabel.SetWidth( choice_list_width );
    m_OptionsLayout.ForceNewLine();

    // Medium Selection
    //m_OptionsLayout.SetFitWidthFlag(true);
    //m_OptionsLayout.SetSameLineFlag(false);
    //m_OptionsLayout.SetChoiceButtonWidth(flowcond_choice_button_width);
    //m_OptionsLayout.AddChoice(m_flowParmMedium, "Medium");
    //m_flowParmMedium.AddItem("Std. Atmo. Air");
    //m_flowParmMedium.AddItem("Water");
    //m_flowParmMedium.UpdateItems();
    //m_OptionsLayout.SetChoiceButtonWidth(choice_button_width);
    //m_OptionsLayout.SetFitWidthFlag(false);
    //m_OptionsLayout.SetSameLineFlag(true);

    // Re/L Input and Units
    m_OptionsLayout.SetButtonWidth( button_width );
    m_OptionsLayout.SetSliderWidth( slider_width );
    m_OptionsLayout.SetInputWidth( input_width );
    m_OptionsLayout.AddYGap();
    m_OptionsLayout.AddSlider( m_FlowParmReqLSlider, "Re/L", 100000.0, "%1.3e" );
    m_OptionsLayout.AddButton( m_ReyqLUnitLabel, "1/ft" );
    m_ReyqLUnitLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_ReyqLUnitLabel.SetWidth( choice_list_width );
    m_ReyqLUnitLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_OptionsLayout.ForceNewLine();

    // Mach Input
    m_OptionsLayout.AddSlider( m_FlowParmMachSlider, "Mach", 1.0, "%7.3f" );
    m_OptionsLayout.ForceNewLine();
    m_OptionsLayout.SetFitWidthFlag( true );
    m_OptionsLayout.SetSameLineFlag( false );
    m_OptionsLayout.AddYGap();

    //==== Simple Excrescence ====//
    Fl_Group* excrescence_group = AddSubGroup( excrescence_tab, 5 );
    m_ExcrescenceLayout.SetGroupAndScreen( excrescence_group, this );
    m_ExcrescenceLayout.AddSubGroupLayout( m_ExcrescenceListLayout, DRAG_TAB_WIDTH - 10, excrescence_browser_height + 5 * m_ExcrescenceLayout.GetStdHeight() );

    // Add GUI Elements to Simple Excrescence Layout
    m_ExcrescenceListLayout.SetFitWidthFlag( true );
    m_ExcrescenceListLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH );
    m_ExcrescenceListLayout.SetChoiceButtonWidth( TYPICAL_INPUT_WIDTH );
    m_ExcrescenceListLayout.AddDividerBox( "Excrescence List" );

    // Initial column widths
    static int col_widths[] = { 115, 111, 60, 0 }; // 3 columns

    m_ExcresBrowser = m_ExcrescenceListLayout.AddColResizeBrowser( col_widths, 3, excrescence_browser_height );
    m_ExcresBrowser->Init( this, m_ExcrescenceListLayout.GetGroup() );
    m_ExcresBrowser->type( FL_MULTI_BROWSER );

    m_ExcrescenceListLayout.AddYGap();

    m_ExcrescenceListLayout.AddButton( m_excresDelete, "Delete Excrescence" );
    m_ExcrescenceListLayout.AddYGap();

    m_ExcrescenceListLayout.SetChoiceButtonWidth( TYPICAL_INPUT_WIDTH );
    m_ExcrescenceListLayout.AddChoice( m_excresTypeChoice, "Type", 0 );
    m_excresTypeChoice.AddItem( "Drag Counts", vsp::EXCRESCENCE_COUNT );
    m_excresTypeChoice.AddItem( "CD", vsp::EXCRESCENCE_CD );
    m_excresTypeChoice.AddItem( "% of CD_Geom", vsp::EXCRESCENCE_PERCENT_GEOM );
    m_excresTypeChoice.AddItem( "% Margin", vsp::EXCRESCENCE_MARGIN );
    m_excresTypeChoice.AddItem( "Drag Area, D/q", vsp::EXCRESCENCE_DRAGAREA );
    m_excresTypeChoice.UpdateItems();
    m_ExcrescenceListLayout.AddButton( m_excresAdd, " Add Excrescence " );

    m_ExcrescenceLayout.AddY( m_ExcrescenceListLayout.GetH() - m_ExcrescenceListLayout.GetGapHeight() );
    m_ExcrescenceLayout.AddSubGroupLayout( m_ExcrescenceItemLayout, DRAG_TAB_WIDTH - 10, 3 * m_ExcrescenceLayout.GetStdHeight() );
    m_ExcrescenceItemLayout.AddDividerBox( "Excrescence Parameters" );
    m_ExcrescenceItemLayout.AddInput( m_excresNameInput, "Name" );
    m_ExcrescenceItemLayout.AddSlider( m_excresInput, "Value", 1e6, "%7.3f" );
    m_ExcrescenceItemLayout.ForceNewLine();

    //==== Eqn Based Excrescence Layout ====//
    //// Add GUI Elements to Simple Excrescence Layout
    //// Scroll Group Set up to Display Full List of Eqn Based Excrescence

    // Set up Documentation Tab
    Fl_Group* documentation_group = AddSubGroup( documentation_tab, 5 );
    m_DocumentationLayout.SetGroupAndScreen( documentation_group, this );

    char str[256];
    m_TextDisplay = m_DocumentationLayout.AddFlTextDisplay( documentation_display_height );
    m_TextDisplay->color( 23 );
    m_TextDisplay->textcolor( 32 );
    m_TextDisplay->textfont( 4 );
    m_TextDisplay->textsize( 12 );
    m_TextBuffer = new Fl_Text_Buffer;
    m_TextBuffer->append( "-- Component Table Quantities -- \n" );
    m_TextBuffer->append( "S_wet            : Wetted Area of Geometry, Trimmed by the Other Components \n" );
    m_TextBuffer->append( "L_ref            : Reference Length of Geometry, Length of a Body Without Its End Caps or Mean Aerodynamic Chord of a Wing\n" );
    m_TextBuffer->append( "t/c or l/d       : Thickness to Chord Ratio or Fineness Ratio, respectively \n" );
    m_TextBuffer->append( "FF Equation      : Chosen Form Factor Equation for Internal Calculations \n" );
    m_TextBuffer->append( "FF               : Form Factor of Specific Geometry \n" );
    m_TextBuffer->append( "Re               : Reynolds Number for the component \n" );
    m_TextBuffer->append( "% Lam            : % Laminar of Flow over Specific Geometry \n" );
    m_TextBuffer->append( "C_f              : Friction Coefficient Calculated Using Specified Laminar and Turbulent Equation Choices \n" );
    m_TextBuffer->append( "Q                : Interference Factor for Specific Geometry \n" );
    m_TextBuffer->append( "f                : Drag Area, D/q \n" );
    m_TextBuffer->append( "C_D              : Drag Coefficient for Specific Geometry \n" );
    m_TextBuffer->append( "% Total          : Total Percentage of the Drag Contribution of Specific Geometry \n" );
    m_TextBuffer->append( "\n" );
    m_TextBuffer->append( "-- Excrescence Table Quantities -- \n" );
    m_TextBuffer->append( "Excres. Type     : Chosen type of excrescence (Drag Counts, CD, % of C_D Geom, % Margin, Drag Area ) \n" );
    m_TextBuffer->append( "Excres. Input    : User Input Value for Excrescence of Described Type \n" );
    m_TextBuffer->append( "\n" );
    m_TextBuffer->append( "-- User Input Options -- \n" );
    m_TextBuffer->append( "Lam. Cf Eqn      : Chosen Laminar Equation, Listed in the Help Page \n" );
    m_TextBuffer->append( "Turb. Cf Eqn     : Chosen Turbulent Equation, Listed in the Help Page \n" );
    m_TextBuffer->append( "Compressibility  : Correction for Mach Number Applied to the Cf Equations \n" );
    m_TextBuffer->append( "Wall T           : Wall Temperature of the Correction, Adiabatic Unless Turned On \n" );
    m_TextBuffer->append( "Atmosphere       : Which Inputs Are to be Used to Determine Re/L and Mach \n" );
    snprintf( str, sizeof( str ),  "Vinf             : %s \n", ParasiteDragMgr.m_Vinf.GetDescript().c_str() );
    m_TextBuffer->append( str );
    snprintf( str, sizeof( str ),  "Altitude         : %s \n", ParasiteDragMgr.m_Hinf.GetDescript().c_str() );
    m_TextBuffer->append( str );
    snprintf( str, sizeof( str ),  "Temperature      : %s \n", ParasiteDragMgr.m_Temp.GetDescript().c_str() );
    m_TextBuffer->append( str );
    snprintf( str, sizeof( str ),  "Delta Temp.      : %s \n", ParasiteDragMgr.m_DeltaT.GetDescript().c_str() );
    m_TextBuffer->append( str );
    snprintf( str, sizeof( str ),  "Pressure         : %s \n", ParasiteDragMgr.m_Pres.GetDescript().c_str() );
    m_TextBuffer->append( str );
    snprintf( str, sizeof( str ),  "Density          : %s \n", ParasiteDragMgr.m_Rho.GetDescript().c_str() );
    m_TextBuffer->append( str );
    snprintf( str, sizeof( str ),  "Dynamic Visc.    : %s \n", ParasiteDragMgr.m_DynaVisc.GetDescript().c_str() );
    m_TextBuffer->append( str );
    //sprintf(str, "Medium \t\t : \t %s \n", ParasiteDragMgr.m_MediumType.GetDescript().c_str());
    //m_TextBuffer->append(str);
    snprintf( str, sizeof( str ),  "Re/L             : %s \n", ParasiteDragMgr.m_ReqL.GetDescript().c_str() );
    m_TextBuffer->append( str );
    snprintf( str, sizeof( str ),  "Mach             : %s \n", ParasiteDragMgr.m_Mach.GetDescript().c_str() );
    m_TextBuffer->append( str );
    m_TextBuffer->append( "\n" );
    m_TextBuffer->append( "-- Input Unit Types -- \n" );

    temp = "";
    for ( size_t i = 0; i < m_AltUnitChoice.GetItems().size(); i++ )
    {
        if ( i != m_AltUnitChoice.GetItems().size() - 1 )
        {
            temp.append( m_AltUnitChoice.GetItems()[i] + "," );
        }
        else
        {
            temp.append( m_AltUnitChoice.GetItems()[i] );
        }
    }
    snprintf( str, sizeof( str ),  "Alt Units        : %s \n", temp.c_str() );
    m_TextBuffer->append( str );

    temp.clear();
    for ( size_t i = 0; i < m_ModelLengthUnitChoice.GetItems().size(); i++ )
    {
        if ( i != m_ModelLengthUnitChoice.GetItems().size() - 1 )
        {
            temp.append( m_ModelLengthUnitChoice.GetItems()[i] + "," );
        }
        else
        {
            temp.append( m_ModelLengthUnitChoice.GetItems()[i] );
        }
    }
    snprintf( str, sizeof( str ),  "Length Units     : %s \n", temp.c_str() );
    m_TextBuffer->append( str );

    temp.clear();
    for ( size_t i = 0; i < m_VinfUnitChoice.GetItems().size(); i++ )
    {
        if ( i != m_VinfUnitChoice.GetItems().size() - 1 )
        {
            temp.append( m_VinfUnitChoice.GetItems()[i] + "," );
        }
        else
        {
            temp.append( m_VinfUnitChoice.GetItems()[i] );
        }
    }
    snprintf( str, sizeof( str ),  "Vinf Units       : %s \n", temp.c_str() );
    m_TextBuffer->append( str );

    m_TextDisplay->buffer( m_TextBuffer );
    m_DocumentationLayout.AddYGap();

    temp.clear();
    for ( size_t i = 0; i < m_TempUnitChoice.GetItems().size(); i++ )
    {
        if ( i != m_TempUnitChoice.GetItems().size() - 1 )
        {
            temp.append( m_TempUnitChoice.GetItems()[i] + "," );
        }
        else
        {
            temp.append( m_TempUnitChoice.GetItems()[i] );
        }
    }
    snprintf( str, sizeof( str ),  "Temp Units       : %s \n", temp.c_str() );
    m_TextBuffer->append( str );

    temp.clear();
    for ( size_t i = 0; i < m_PresUnitChoice.GetItems().size(); i++ )
    {
        if ( i != m_PresUnitChoice.GetItems().size() - 1 )
        {
            temp.append( m_PresUnitChoice.GetItems()[i] + "," );
        }
        else
        {
            temp.append( m_PresUnitChoice.GetItems()[i] );
        }
    }
    snprintf( str, sizeof( str ),  "Pres Units       : %s \n", temp.c_str() );
    m_TextBuffer->append( str );
    m_TextBuffer->append( "\n" );

    m_TextBuffer->append( "-- Component Labels Legend --\n" );
    m_TextBuffer->append( "(+)              : Indicates there are additional components contributing to wetted area\n" );
    m_TextBuffer->append( "v                : Indicates the geometry list has been expanded to show all surfaces associated with this geometry\n" );
    m_TextBuffer->append( "[ss]             : Indicates a subsurface on the parented geometry\n" );
    m_TextBuffer->append( "[B]              : Indicates the body components of a custom geometry\n" );
    m_TextBuffer->append( "[W]              : Indicates the wing components of a custom geometry\n" );
    m_TextBuffer->append( "\n" );

    m_TextDisplay->buffer( m_TextBuffer );

    m_DocumentationLayout.AddYGap();

    m_DocumentationLayout.AddButton( m_EqnDocumentation, "Open the Parasite Drag Help Page" );

    // A taller window shows more rows of the table, each its own height, and lengthens the excrescence list and the
    // documentation.  The options, the table's column labels and its totals keep their size.
    SetGrowWidget( outputs_group, m_MenuTabs );
    outputs_group->resizable( nullptr );
    SetGrowWidget( m_ExcresBrowser, m_ExcrescenceListLayout.GetGroup() );
    AddGrowBox( excrescence_group, excrescence_group->x(), m_ExcresBrowser->y(), excrescence_group->w(),
                m_ExcresBrowser->h() );
    SetGrowWidget( excrescence_group, m_MenuTabs );
    SetGrowWidget( m_TextDisplay, m_MenuTabs );

    SetGrowWidget( m_MainTableCompNamesScrollGroup, m_TableCompNamesLayout.GetGroup() );
    SetGrowWidget( m_MainTableScrollGroup, m_TableLayout.GetGroup() );
    SetGrowWidget( m_ConstantTableScrollGroup, m_ConstantViewLayout.GetGroup() );

    // The column labels keep their height; those of the main table widen with it
    m_ComponentLabelLayout.GetGroup()->resizable( nullptr );
    m_ConstantTableLabelsLayout.GetGroup()->resizable( nullptr );
    KeepHeights( m_MainTableLabelsLayout.GetGroup() );

    AddGrowBox( m_FLTK_Window, m_MainTableScrollGroup->x(), m_MainTableScrollGroup->y(), m_MainTableScrollGroup->w(),
                m_MainTableScrollGroup->h() );
}

ParasiteDragScreen::~ParasiteDragScreen()
{
    m_TextDisplay->buffer( nullptr );
    delete m_TextBuffer;
}

bool ParasiteDragScreen::Update()
{
    TabScreen::Update();

    Vehicle *veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        m_ScreenMgr->LoadSetChoice( {&m_SetChoice}, {ParasiteDragMgr.m_SetChoice.GetID()} );

        m_ScreenMgr->LoadModeChoice( m_ModeChoice, m_ModeIDs, ParasiteDragMgr.m_ModeID );

        m_ModeSetToggleGroup.Update( ParasiteDragMgr.m_UseMode.GetID() );

        if ( ModeMgr.GetNumModes() == 0 )
        {
            if ( ParasiteDragMgr.m_UseMode() )
            {
                ParasiteDragMgr.m_UseMode.Set( false );
                m_ScreenMgr->SetUpdateFlag( true );
            }
            m_ModeToggle.Deactivate();
        }
        else
        {
            m_ModeToggle.Activate();
        }

        if ( ParasiteDragMgr.m_UseMode() )
        {
            m_ModeChoice.Activate();
            m_SetChoice.Deactivate();

            // An unset or deleted mode falls back to the first, as the choice shows
            if ( !ModeMgr.GetMode( ParasiteDragMgr.m_ModeID ) && !m_ModeIDs.empty() )
            {
                ParasiteDragMgr.m_ModeID = m_ModeIDs[0];
            }

            Mode *m = ModeMgr.GetMode( ParasiteDragMgr.m_ModeID );
            if ( m )
            {
                if ( ParasiteDragMgr.m_SetChoice() != m->m_NormalSet() )
                {
                    ParasiteDragMgr.m_SetChoice = m->m_NormalSet();
                    m_ScreenMgr->SetUpdateFlag( true );
                }
            }
        }
        else
        {
            m_ModeChoice.Deactivate();
            m_SetChoice.Activate();
        }

        ParasiteDragMgr.RefreshBaseDataVectors();

        UpdateSrefChoice();

        ParasiteDragMgr.Update();     // Update Atmos, Excres & Activate Correct GUI Elements

        UpdateBuildUpTable();

        UpdateExcresTab();

        // Update GUI Devices
        UpdateDependentUnitLabels();
        UpdateChoiceDevices();     // Set Correct Options for Options
        UpdateSliderDevices();

        m_SubCompExportToggle.Update( ParasiteDragMgr.m_ExportSubCompFlag.GetID() );
    }

    return false;
}

void ParasiteDragScreen::UpdateTableLabels()
{
    string squared( 1, (char) 178 );
    string temp;

    // Length
    switch ( ParasiteDragMgr.m_LengthUnit() )
    {
    case vsp::LEN_MM:
        temp = "$S_\\mathrm{wet}$ (mm" + squared + ")";
        SetMathLabel( m_SwetUnitLabel.GetFlButton(), temp.c_str() );
        SetMathLabel( m_LrefUnitLabel.GetFlButton(), "$L_\\mathrm{ref}$ (mm)" );
        temp = "f (mm" + squared + ")";
        m_fLabel.GetFlButton()->copy_label( temp.c_str() );
        m_fTotalLabel.GetFlButton()->copy_label( temp.c_str() );
        break;

    case vsp::LEN_CM:
        temp = "$S_\\mathrm{wet}$ (cm" + squared + ")";
        SetMathLabel( m_SwetUnitLabel.GetFlButton(), temp.c_str() );
        SetMathLabel( m_LrefUnitLabel.GetFlButton(), "$L_\\mathrm{ref}$ (cm)" );
        temp = "f (cm" + squared + ")";
        m_fLabel.GetFlButton()->copy_label( temp.c_str() );
        m_fTotalLabel.GetFlButton()->copy_label( temp.c_str() );
        break;

    case vsp::LEN_M:
        temp = "$S_\\mathrm{wet}$ (m" + squared + ")";
        SetMathLabel( m_SwetUnitLabel.GetFlButton(), temp.c_str() );
        SetMathLabel( m_LrefUnitLabel.GetFlButton(), "$L_\\mathrm{ref}$ (m)" );
        temp = "f (m" + squared + ")";
        m_fLabel.GetFlButton()->copy_label( temp.c_str() );
        m_fTotalLabel.GetFlButton()->copy_label( temp.c_str() );
        break;

    case vsp::LEN_IN:
        temp = "$S_\\mathrm{wet}$ (in" + squared + ")";
        SetMathLabel( m_SwetUnitLabel.GetFlButton(), temp.c_str() );
        SetMathLabel( m_LrefUnitLabel.GetFlButton(), "$L_\\mathrm{ref}$ (in)" );
        temp = "f (in" + squared + ")";
        m_fLabel.GetFlButton()->copy_label( temp.c_str() );
        m_fTotalLabel.GetFlButton()->copy_label( temp.c_str() );
        break;

    case vsp::LEN_FT:
        temp = "$S_\\mathrm{wet}$ (ft" + squared + ")";
        SetMathLabel( m_SwetUnitLabel.GetFlButton(), temp.c_str() );
        SetMathLabel( m_LrefUnitLabel.GetFlButton(), "$L_\\mathrm{ref}$ (ft)" );
        temp = "f (ft" + squared + ")";
        m_fLabel.GetFlButton()->copy_label( temp.c_str() );
        m_fTotalLabel.GetFlButton()->copy_label( temp.c_str() );
        break;

    case vsp::LEN_YD:
        temp = "$S_\\mathrm{wet}$ (yd" + squared + ")";
        SetMathLabel( m_SwetUnitLabel.GetFlButton(), temp.c_str() );
        SetMathLabel( m_LrefUnitLabel.GetFlButton(), "$L_\\mathrm{ref}$ (yd)" );
        temp = "f (yd" + squared + ")";
        m_fLabel.GetFlButton()->copy_label( temp.c_str() );
        m_fTotalLabel.GetFlButton()->copy_label( temp.c_str() );
        break;

    case vsp::LEN_UNITLESS:
        temp = "$S_\\mathrm{wet}$ (LU" + squared + ")";
        SetMathLabel( m_SwetUnitLabel.GetFlButton(), temp.c_str() );
        SetMathLabel( m_LrefUnitLabel.GetFlButton(), "$L_\\mathrm{ref}$ (LU)" );
        temp = "f (LU" + squared + ")";
        m_fLabel.GetFlButton()->copy_label( temp.c_str() );
        m_fTotalLabel.GetFlButton()->copy_label( temp.c_str() );
        break;
    }

    ParasiteDragMgr.UpdateExportLabels();
}

void ParasiteDragScreen::UpdateChoiceDevices()
{
    m_SortToggle.Update( ParasiteDragMgr.m_SortByFlag.GetID() );
    m_RefToggle.Update( ParasiteDragMgr.m_RefFlag.GetID() );
    m_LamCfEqnChoice.SetVal( ParasiteDragMgr.m_LamCfEqnType() );

    ParasiteDragMgr.CorrectTurbEquation();

    m_TurbCfEqnChoice.SetVal( ParasiteDragMgr.m_TurbCfEqnType() );

    // With an equation that has its own correction, the choice shows None, as is applied
    m_CfCompChoice.SetVal( ParasiteDragMgr.GetActiveCfCompType() );
    if ( ParasiteDragMgr.m_CfCompType.GetActiveFlag() )
    {
        m_CfCompChoice.Activate();
    }
    else
    {
        m_CfCompChoice.Deactivate();
    }

    m_FreestreamTypeChoice.SetVal( ParasiteDragMgr.m_FreestreamType() );
    m_ModelLengthUnitChoice.SetVal( ParasiteDragMgr.m_LengthUnit() );
    m_AltUnitChoice.SetVal( ParasiteDragMgr.m_AltLengthUnit() );
    m_VinfUnitChoice.SetVal( ParasiteDragMgr.m_VinfUnitType() );
    m_TempUnitChoice.SetVal( ParasiteDragMgr.m_TempUnit() );
    m_PresUnitChoice.SetVal( ParasiteDragMgr.m_PresUnit() );
}

void ParasiteDragScreen::UpdateSliderDevices()
{
    m_SrefSlider.Update( ParasiteDragMgr.m_Sref.GetID() );
    m_FlowParmVinfSlider.Update( ParasiteDragMgr.m_Vinf.GetID() );
    m_FlowParmHinfSlider.Update( ParasiteDragMgr.m_Hinf.GetID() );
    m_FlowParmDeltaTempSlider.Update( ParasiteDragMgr.m_DeltaT.GetID() );
    m_FlowParmTempSlider.Update( ParasiteDragMgr.m_Temp.GetID() );
    m_WallTempToggle.Update( ParasiteDragMgr.m_WallTempFlag.GetID() );
    m_WallTempSlider.Update( ParasiteDragMgr.m_WallTemp.GetID() );
    m_FlowParmPresSlider.Update( ParasiteDragMgr.m_Pres.GetID() );
    m_FlowParmRhoSlider.Update( ParasiteDragMgr.m_Rho.GetID() );
    m_FlowParmSpecificHeatRatioSlider.Update( ParasiteDragMgr.m_SpecificHeatRatio.GetID() );
    m_FlowParmDynaViscSlider.Update( ParasiteDragMgr.m_DynaVisc.GetID() );
    //m_flowParmMedium.Update(ParasiteDragMgr.m_MediumType.GetID());
    m_FlowParmReqLSlider.Update( ParasiteDragMgr.m_ReqL.GetID() );
    m_FlowParmMachSlider.Update( ParasiteDragMgr.m_Mach.GetID() );

    UpdateAltitudeSliderLimits();
}

void ParasiteDragScreen::UpdateSrefChoice()
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    // Adding Items to Rerefence Wing Choice Setting Val if Necessary
    m_WingGeomVec.clear();
    vector < string > wingNames;
    unordered_map <string, int> WingCompIDMap;
    int iwing = 0;

    // Find Geoms from any set.  User may have a reference wing not included in analysis set.
    vector <string> g_IDs = veh->GetGeomVec();

    if ( !ParasiteDragMgr.m_RefFlag() )
    {
        m_RefWingChoice.Deactivate();
    }
    else
    {
        m_RefWingChoice.Activate();
        for ( int i = 0; i < ( int )g_IDs.size(); i++ )
        {
            char str[256];
            Geom* geom = veh->FindGeom( g_IDs[i] );
            if ( geom )
            {
                snprintf( str, sizeof( str ),  "%d_%s", i, geom->GetName().c_str() );

                if ( geom->GetBehaviorType() == MS_WING_GEOM_TYPE )
                {
                    wingNames.push_back( str );
                    WingCompIDMap[g_IDs[i]] = iwing;
                    m_WingGeomVec.push_back( g_IDs[i] );
                    iwing++;
                }
            }
        }

        // Repopulating frees the items an open pulldown is showing
        if ( wingNames != m_RefWingChoice.GetItems() )
        {
            m_RefWingChoice.ClearItems();
            for ( size_t i = 0; i < wingNames.size(); i++ )
            {
                m_RefWingChoice.AddItem( wingNames[i] );
            }
            m_RefWingChoice.UpdateItems();
        }
    }

    // Setting the Wing to Pull Reference Area from
    string refGeomID = ParasiteDragMgr.m_RefGeomID;
    if ( refGeomID.length() == 0 && m_WingGeomVec.size() > 0 )
    {
        // Handle case default case.
        refGeomID = m_WingGeomVec[0];
        ParasiteDragMgr.m_RefGeomID = refGeomID;
    }
    m_RefWingChoice.SetVal( WingCompIDMap[refGeomID] );
}

void ParasiteDragScreen::UpdateExcrescenceSliderLimits()
{
    ParasiteDragMgr.SetExcresValueLimits( ParasiteDragMgr.GetCurrentExcresType() );

    // The slider's first range; a larger value can be typed in
    if ( ParasiteDragMgr.GetCurrentExcresType() == vsp::EXCRESCENCE_CD )
    {
        m_excresInput.SetMinBound( 0.0 );
        m_excresInput.SetMaxBound( 0.2 );
        m_excresInput.SetFormat( "%5.5f" );
    }
    else if ( ParasiteDragMgr.GetCurrentExcresType() == vsp::EXCRESCENCE_COUNT )
    {
        m_excresInput.SetMinBound( 0.0 );
        m_excresInput.SetMaxBound( 2000.0 );
        m_excresInput.SetFormat( "%5.1f" );
    }
    else if ( ParasiteDragMgr.GetCurrentExcresType() == vsp::EXCRESCENCE_PERCENT_GEOM )
    {
        m_excresInput.SetMinBound( 0.0 );
        m_excresInput.SetMaxBound( 100.0 );
        m_excresInput.SetFormat( "%5.1f" );
    }
    else if ( ParasiteDragMgr.GetCurrentExcresType() == vsp::EXCRESCENCE_MARGIN )
    {
        m_excresInput.SetMinBound( 0.0 );
        m_excresInput.SetMaxBound( 99.0 );
        m_excresInput.SetFormat( "%5.1f" );
    }
    else if ( ParasiteDragMgr.GetCurrentExcresType() == vsp::EXCRESCENCE_DRAGAREA )
    {
        m_excresInput.SetMinBound( 0.0 );
        m_excresInput.SetMaxBound( 10.0 );
        m_excresInput.SetFormat( "%5.3f" );
    }
}

void ParasiteDragScreen::UpdateAltitudeSliderLimits()
{
    if ( ParasiteDragMgr.m_AltLengthUnit() == vsp::PD_UNITS_IMPERIAL )
    {
        ParasiteDragMgr.m_Hinf.SetLowerUpperLimits( 0.0, 913339.33 );
        m_FlowParmHinfSlider.SetFormat( "%7.2f" );
    }
    else if ( ParasiteDragMgr.m_AltLengthUnit() == vsp::PD_UNITS_METRIC )
    {
        ParasiteDragMgr.m_Hinf.SetLowerUpperLimits( 0.0, 278385.83 );
        m_FlowParmHinfSlider.SetFormat( "%7.2f" );
    }
}

void ParasiteDragScreen::UpdateExcresTab()
{
    // Grab Current Excres Name and Value
    m_excresNameInput.Update( ParasiteDragMgr.GetCurrentExcresLabel() );
    m_excresInput.Update( ParasiteDragMgr.m_ExcresValue.GetID() );

    // Update Excres Browser
    char str[256];
    int h_pos = m_ExcresBrowser->hposition();
    int v_pos = m_ExcresBrowser->vposition();
    m_ExcresBrowser->clear();
    m_ExcresBrowser->column_char( ':' );

    snprintf( str, sizeof( str ),  "@b@.NAME:@b@.TYPE:@b@.VALUE" );
    m_ExcresBrowser->add( str );

    string excres_name, excres_type, formatString;
    double excres_val;

    vector < ExcrescenceTableRow > excresVec = ParasiteDragMgr.GetExcresVec();
    for ( size_t i = 0; i < excresVec.size(); ++i )
    {
        excres_name = excresVec[i].Label;
        excres_type = excresVec[i].TypeString;
        excres_val = excresVec[i].Input;

        if ( excresVec[i].Type == vsp::EXCRESCENCE_CD )
        {
            formatString = "%s:%s:%5.5f";
        }
        else if ( excresVec[i].Type == vsp::EXCRESCENCE_COUNT )
        {
            formatString = "%s:%s:%5.1f";
        }
        else if ( excresVec[i].Type == vsp::EXCRESCENCE_PERCENT_GEOM )
        {
            formatString = "%s:%s:%5.1f";
        }
        else if ( excresVec[i].Type == vsp::EXCRESCENCE_MARGIN )
        {
            formatString = "%s:%s:%5.1f";
        }
        else if ( excresVec[i].Type == vsp::EXCRESCENCE_DRAGAREA )
        {
            formatString = "%s:%s:%5.3f";
        }

        snprintf( str, sizeof( str ),  formatString.c_str(), excres_name.c_str(), excres_type.c_str(), excres_val );
        m_ExcresBrowser->add( str );
    }

    m_ExcresBrowser->hposition( h_pos );
    m_ExcresBrowser->vposition( v_pos );

    // Only one Margin excrescence is allowed
    int marginFlag = 0;
    for ( size_t i = 0; i < excresVec.size(); ++i )
    {
        if ( excresVec[i].Type == vsp::EXCRESCENCE_MARGIN )
        {
            marginFlag = FL_MENU_INACTIVE;
            break;
        }
    }

    if ( m_excresTypeChoice.GetFlagByVal( vsp::EXCRESCENCE_MARGIN ) != marginFlag )
    {
        m_excresTypeChoice.SetFlagByVal( vsp::EXCRESCENCE_MARGIN, marginFlag );
        m_excresTypeChoice.UpdateItems();
    }
    m_excresTypeChoice.SetVal( ParasiteDragMgr.m_ExcresType() );

    //==== Sync selection with current excres, which may be changed outside this browser ====//
    int index = ParasiteDragMgr.GetCurrExcresIndex();
    if ( index >= 0 && index < ( int )excresVec.size() )
    {
        if ( m_ExcresSelVec.size() != 1 || m_ExcresSelVec[0] != index )
        {
            m_ExcresSelVec.clear();
            m_ExcresSelVec.push_back( index );
        }
    }
    else if ( m_ExcresSelVec.size() == 1 )
    {
        m_ExcresSelVec.clear();
    }

    //==== Repopulate browser with existing selection ====//
    for ( int i = 0; i < ( int )m_ExcresSelVec.size(); i++ )
    {
        if ( m_ExcresSelVec[i] >= 0 && m_ExcresSelVec[i] < ( int )excresVec.size() )
        {
            // offset by +2 to convert to browser indexing past header row
            m_ExcresBrowser->select( m_ExcresSelVec[i] + 2 );
        }
    }

    // Select Current Excres
    if ( ParasiteDragMgr.GetCurrExcresIndex() != -1 )
    {
        SelectExcresBrowser( ParasiteDragMgr.GetCurrExcresIndex() + 2 );
        m_ExcrescenceItemLayout.Show();
    }
    else
    {
        m_ExcrescenceItemLayout.Hide();
    }
}

void ParasiteDragScreen::UpdateDependentUnitLabels()
{
    string deg( 1, (char) 176 );
    string squared( 1, (char) 178 );
    string cubed( 1, (char) 179 );
    string temp;

    switch ( ParasiteDragMgr.m_LengthUnit() )
    {
    case vsp::LEN_MM:
        temp = "mm" + squared;
        m_SrefUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_ReyqLUnitLabel.GetFlButton()->copy_label( "1/mm" );
        break;

    case vsp::LEN_CM:
        temp = "cm" + squared;
        m_SrefUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_ReyqLUnitLabel.GetFlButton()->copy_label( "1/cm" );
        break;

    case vsp::LEN_M:
        temp = "m" + squared;
        m_SrefUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_ReyqLUnitLabel.GetFlButton()->copy_label( "1/m" );
        break;

    case vsp::LEN_IN:
        temp = "in" + squared;
        m_SrefUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_ReyqLUnitLabel.GetFlButton()->copy_label( "1/in" );
        break;

    case vsp::LEN_FT:
        temp = "ft" + squared;
        m_SrefUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_ReyqLUnitLabel.GetFlButton()->copy_label( "1/ft" );
        break;

    case vsp::LEN_YD:
        temp = "yd" + squared;
        m_SrefUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_ReyqLUnitLabel.GetFlButton()->copy_label( "1/yd" );
        break;

    case vsp::LEN_UNITLESS:
        temp = "Unitless" + squared;
        m_SrefUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_ReyqLUnitLabel.GetFlButton()->copy_label( "1/Unitless" );
        break;
    }

    switch ( ParasiteDragMgr.m_AltLengthUnit() )
    {
    case vsp::PD_UNITS_IMPERIAL:
        temp = "slug/ft" + cubed;
        m_RhoUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_DynViscUnitLabel.GetFlButton()->copy_label( "slug/ft-s" );
        break;

    case vsp::PD_UNITS_METRIC:
        temp = "kg/m" + cubed;
        m_RhoUnitLabel.GetFlButton()->copy_label( temp.c_str() );
        m_DynViscUnitLabel.GetFlButton()->copy_label( "kg/m-s" );
        break;
    }

    switch ( ParasiteDragMgr.m_TempUnit() )
    {
    case vsp::TEMP_UNIT_K:
        temp = "K";
        break;

    case vsp::TEMP_UNIT_C:
        temp = deg + "C";
        break;

    case vsp::TEMP_UNIT_F:
        temp = deg + "F";
        break;

    case vsp::TEMP_UNIT_R:
        temp = deg + "R";
        break;
    }

    m_DeltaTempUnitLabel.GetFlButton()->copy_label( temp.c_str() );
    m_WallTempUnitLabel.GetFlButton()->copy_label( temp.c_str() );
}

void ParasiteDragScreen::Show()
{
    m_ScreenMgr->SetUpdateFlag( true );
    TabScreen::Show();
}

void ParasiteDragScreen::Hide()
{
    VspScreen::Hide();
    m_ScreenMgr->SetUpdateFlag( true );
}

void ParasiteDragScreen::CallBack( Fl_Widget* w )
{
    assert( m_ScreenMgr );

    m_ExcresBrowser->HidePopupInput();

    if ( w == m_ExcresBrowser )
    {
        // Apply the new popup name if popup callback type
        if ( m_ExcresBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_ENTER )
        {
            ParasiteDragMgr.SetExcresLabel( m_ExcresBrowser->GetPopupValue() );
        }

        // Do standard excresBrowser callback
        ExresBrowserCallback();

        if ( ParasiteDragMgr.GetCurrExcresIndex() >= 0 )
        {
            UpdateExcrescenceSliderLimits();
            ParasiteDragMgr.UpdateCurrentExcresVal();
        }

        // Open up new popup input in place on browser if double clicked
        if ( m_ExcresBrowser->GetCBReason() == BROWSER_CALLBACK_POPUP_OPEN)
        {
            m_ExcresBrowser->InsertPopupInput( ParasiteDragMgr.GetCurrentExcresLabel(), ParasiteDragMgr.GetCurrExcresIndex() + 2 );
        }
    }
    else if ( w == &m_MainTableCompNamesScrollGroup->scrollbar )
    {
        m_MainTableCompNamesScrollGroup->scrollbar.callback( m_LabelScrollbarCB );
        m_MainTableCompNamesScrollGroup->scrollbar.do_callback();

        m_MainTableScrollGroup->scroll_to( main_XScrollPosition, m_MainTableCompNamesScrollGroup->yposition() );
        m_ConstantTableScrollGroup->scroll_to( 0, m_MainTableCompNamesScrollGroup->yposition() );

        m_MainTableCompNamesScrollGroup->scrollbar.callback( staticScreenCB, this );
        return;
    }
    else if ( w == &m_MainTableScrollGroup->scrollbar )
    {
        m_MainTableScrollGroup->scrollbar.callback( m_MainScrollbarCB );
        m_MainTableScrollGroup->scrollbar.do_callback();

        m_ConstantTableScrollGroup->scroll_to( 0, m_MainTableScrollGroup->yposition() );
        m_MainTableCompNamesScrollGroup->scroll_to( 0, m_MainTableScrollGroup->yposition() );

        m_MainTableScrollGroup->scrollbar.callback( staticScreenCB, this );
        return;
    }
    else if ( w == &m_ConstantTableScrollGroup->scrollbar )
    {
        m_ConstantTableScrollGroup->scrollbar.callback( m_ConstantScrollbarCB );
        m_ConstantTableScrollGroup->scrollbar.do_callback();

        m_MainTableScrollGroup->scroll_to( main_XScrollPosition, m_ConstantTableScrollGroup->yposition() );
        m_MainTableCompNamesScrollGroup->scroll_to( 0, m_ConstantTableScrollGroup->yposition() );

        m_ConstantTableScrollGroup->scrollbar.callback( staticScreenCB, this );
        return;
    }
    else if ( w == &m_MainTableScrollGroup->hscrollbar )
    {
        m_MainTableScrollGroup->hscrollbar.callback( m_HScrollbarCB );
        m_MainTableScrollGroup->hscrollbar.do_callback();

        m_MainTableLabelsScrollGroup->scroll_to( m_MainTableScrollGroup->xposition(), 0 );

        m_MainTableLabelsScrollGroup->hscrollbar.hide();
        m_MainTableScrollGroup->scrollbar.hide();

        m_MainTableScrollGroup->hscrollbar.callback( staticScreenCB, this );
        return;
    }

    m_ScreenMgr->SetUpdateFlag( true );
}

void ParasiteDragScreen::GuiDeviceCallBack( GuiDevice* device )
{
    Vehicle *vptr = VehicleMgr.GetVehicle();

    assert( m_ScreenMgr );

    m_ExcresBrowser->HidePopupInput();

    //==== Overview Tab GUI Callback ====//
    if ( device == &m_RefWingChoice )
    {
        // Reference Wing Choice
        int id = m_RefWingChoice.GetVal();
        if ( id >= 0 && id < ( int )m_WingGeomVec.size() )
        {
            ParasiteDragMgr.m_RefGeomID = m_WingGeomVec[id];
        }
    }
    else if ( device == &m_ModeChoice )
    {
        int indx = m_ModeChoice.GetVal();
        if ( indx >= 0 && indx < ( int )m_ModeIDs.size() )
        {
            ParasiteDragMgr.m_ModeID = m_ModeIDs[ indx ];
        }
        else
        {
            ParasiteDragMgr.m_ModeID = "";
        }
    }
    else if ( device == &m_LamCfEqnChoice )
    {
        ParasiteDragMgr.m_LamCfEqnType.Set( m_LamCfEqnChoice.GetVal() );
    }
    else if ( device == &m_TurbCfEqnChoice )
    {
        ParasiteDragMgr.m_TurbCfEqnType.Set( m_TurbCfEqnChoice.GetVal() );
    }
    else if ( device == &m_CfCompChoice )
    {
        ParasiteDragMgr.m_CfCompType.Set( m_CfCompChoice.GetVal() );
    }
    else if ( device == &m_EqnDocumentation )
    {
        m_ScreenMgr->HelpSystemDefaultBrowser( "ParasiteDrag.html" );
    }
    else if ( device == &m_FreestreamTypeChoice )
    {
        ParasiteDragMgr.m_FreestreamType.Set( m_FreestreamTypeChoice.GetVal() );
    }
    else if ( device == &m_ModelLengthUnitChoice )
    {
        ParasiteDragMgr.m_LengthUnit.Set( m_ModelLengthUnitChoice.GetVal() );
    }
    else if ( device == &m_VinfUnitChoice )
    {
        ParasiteDragMgr.UpdateVinf( m_VinfUnitChoice.GetVal() );
    }
    else if ( device == &m_AltUnitChoice )
    {
        ParasiteDragMgr.UpdateAlt( m_AltUnitChoice.GetVal() );
    }
    else if ( device == &m_PresUnitChoice )
    {
        ParasiteDragMgr.UpdatePres( m_PresUnitChoice.GetVal() );
    }
    else if ( device == &m_TempUnitChoice )
    {
        ParasiteDragMgr.UpdateTemp( m_TempUnitChoice.GetVal() );
    }

    //==== Main Output Table GUI Callback ====//
    else if ( device == &m_calc )
    {
        // Calculate DegenGeom and Save User Parms Before Running Calculate_ALL
        ParasiteDragMgr.SetupFullCalculation();
    }
    else if ( device == &m_export )
    {
        // Export to CSV
        if ( ParasiteDragMgr.GetMainTableVec().size() > 0 )
        {
            vptr->setExportFileName( vsp::DRAG_BUILD_CSV_TYPE, m_ScreenMgr->FileChooser( "Select ParasiteBuildUp output file.", "*.csv", vsp::SAVE ) );

            ParasiteDragMgr.ExportToCSV( vptr->getExportFileName( vsp::DRAG_BUILD_CSV_TYPE ) );
        }
    }

    //==== Excrescence Tab GUI Callback ====//
    else if ( device == &m_excresAdd )
    {
        // A value of another type is not one of this type
        if ( ParasiteDragMgr.m_ExcresType() != ParasiteDragMgr.GetCurrentExcresType() )
        {
            ParasiteDragMgr.m_ExcresValue.Set( 0.0 );
        }

        // Add Excrescence to Table
        ParasiteDragMgr.AddExcrescence();
        // Add Excres Under With Default Name ( e.g. EXCRES_0 )
        UpdateExcrescenceSliderLimits();
    }
    else if ( device == &m_excresDelete )
    {
        // Delete Excrescence(s) from Table
        if ( !m_ExcresSelVec.empty() )
        {
            // delete in descending index order so remaining selected indices stay valid
            for ( int i = ( int )m_ExcresSelVec.size() - 1; i >= 0; i-- )
            {
                ParasiteDragMgr.DeleteExcrescence( m_ExcresSelVec[i] );
            }

            // select the excres that shifts into the first deleted slot, or the new last excres
            int index = min( m_ExcresSelVec[0], ( int )ParasiteDragMgr.GetExcresVec().size() - 1 );
            ParasiteDragMgr.SetCurrExcresIndex( index );
            m_ExcresSelVec.clear();
            if ( index > -1 )
            {
                m_ExcresSelVec.push_back( index );
                ParasiteDragMgr.UpdateCurrentExcresVal();
            }
        }
        UpdateExcrescenceSliderLimits();
    }
    else if ( device == &m_excresNameInput )
    {
        ParasiteDragMgr.SetExcresLabel( m_excresNameInput.GetString() );
    }
    else if ( device == &m_excresTypeChoice )
    {
        // Selecting Excres Type for New Excres
        ParasiteDragMgr.m_ExcresType.Set( m_excresTypeChoice.GetVal() );
    }

    // Clause for Updating Table Values on FF Choice Switch ( Must go last )
    else if ( !m_ffType.empty() )
    {
        if ( device->GetType() != vsp::GDEV_CHOICE && device->GetType() != vsp::GDEV_TRIGGER_BUTTON &&
             device->GetType() != vsp::GDEV_STRING_INPUT )
        {
            return;
        }

        vector < ParasiteDragTableRow > rowVec = ParasiteDragMgr.GetMainTableVec();
        for ( size_t i = 0; i < rowVec.size() && i < m_ffType.size(); ++i )
        {
            if ( device != &m_ffType[i] && device != &m_grouped[i] && device != &m_labels[i] &&
                 device != &m_subsurfinclude[i] && device != &m_ffIn[i] && device != &m_percLam[i] &&
                 device != &m_Q[i] &&
                 device != &m_Roughness[i] )
            {
                continue;
            }

            // The row's Geom or subsurface may be gone since the table was built
            Geom* geom = vptr->FindGeom( rowVec[i].GeomID );
            if ( !geom )
            {
                break;
            }
            SubSurface* ssurf = nullptr;
            if ( rowVec[i].SubSurfID.compare( "" ) != 0 )
            {
                ssurf = geom->GetSubSurf( rowVec[i].SubSurfID );
                if ( !ssurf )
                {
                    break;
                }
            }

            if ( device == &m_ffType[i] )
            {
                if ( rowVec[i].GeomShapeType == vsp::NORMAL_SURF )
                {
                    if ( ssurf )
                    {
                        ssurf->m_FFBodyEqnType.Set( m_ffType[i].GetVal() );
                    }
                    else
                    {
                        geom->m_FFBodyEqnType.Set( m_ffType[i].GetVal() );
                    }
                }
                else if ( rowVec[i].GeomShapeType == vsp::WING_SURF )
                {
                    if ( ssurf )
                    {
                        ssurf->m_FFWingEqnType.Set( m_ffType[i].GetVal() );
                    }
                    else
                    {
                        geom->m_FFWingEqnType.Set( m_ffType[i].GetVal() );
                    }
                }
            }
            else if ( device == &m_grouped[i] )
            {
                geom->m_GroupedAncestorGen.Set( m_grouped[i].GetVal() ); // Zero Value is SELF
            }
            else if ( device == &m_labels[i] )
            {
                geom->m_ExpandedListFlag.Set( !geom->m_ExpandedListFlag() );
            }
            else if ( device == &m_subsurfinclude[i] )
            {
                if ( ssurf )
                {
                    // Separate treatment adds or removes a row, so the table and geometry are rebuilt
                    int newinc = m_subsurfinclude[i].GetVal();
                    bool rebuild = ( newinc == vsp::SS_INC_SEPARATE_TREATMENT ||
                                     ssurf->m_IncludeType() == vsp::SS_INC_SEPARATE_TREATMENT ) &&
                                   ParasiteDragMgr.IsCaclualted();

                    ssurf->m_IncludeType.Set( newinc );

                    if ( rebuild )
                    {
                        m_ScreenMgr->LoadSetChoice( {&m_SetChoice}, {ParasiteDragMgr.m_SetChoice.GetID()} );
                        m_ScreenMgr->LoadModeChoice( m_ModeChoice, m_ModeIDs, ParasiteDragMgr.m_ModeID );
                        ParasiteDragMgr.RefreshBaseDataVectors();
                        UpdateBuildUpTable();
                        ParasiteDragMgr.RenewDegenGeomVec();
                    }
                }
            }
            else
            {
                double val;
                try
                {
                    val = stod( static_cast < StringInput* > ( device )->GetString() );
                }
                catch ( const std::exception& )
                {
                    break;
                }

                if ( device == &m_ffIn[i] )
                {
                    if ( ssurf )
                    {
                        ssurf->m_FFUser.Set( val );
                    }
                    else
                    {
                        geom->m_FFUser.Set( val );
                    }
                }
                else if ( device == &m_percLam[i] )
                {
                    if ( ssurf )
                    {
                        ssurf->m_PercLam.Set( val );
                    }
                    else
                    {
                        geom->m_PercLam.Set( val );
                    }
                }
                else if ( device == &m_Q[i] )
                {
                    if ( ssurf )
                    {
                        ssurf->m_Q.Set( val );
                    }
                    else
                    {
                        geom->m_Q.Set( val );
                    }
                }
                else if ( device == &m_Roughness[i] )
                {
                    if ( ssurf )
                    {
                        ssurf->m_Roughness.Set( val );
                    }
                    else
                    {
                        geom->m_Roughness.Set( val );
                    }
                }
            }

            // The table may have been rebuilt; the device vectors are not this row's any more
            break;
        }
    }
    else
    {
        return;
    }

    assert( m_ScreenMgr );
    m_ScreenMgr->SetUpdateFlag( true );
}

void ParasiteDragScreen::RebuildBuildUpTableLabels()
{
    // Everything Relevant to Table Section
    m_MainTableLabelsLayout.SetFitWidthFlag( false );
    m_MainTableLabelsLayout.SetSameLineFlag( true );
    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH );

    m_ConstantTableLabelsLayout.SetFitWidthFlag( false );
    m_ConstantTableLabelsLayout.SetSameLineFlag( true );
    m_ConstantTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH );

    m_ComponentLabelLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH * 2 + 20 );
    m_ComponentLabelLayout.AddButton( m_CompLabel, "Component" );
    m_CompLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_CompLabel.GetFlButton()->copy_tooltip( "Geometry Name" );

    //  Changing Units - therefore isButton
    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH + 20 );
    m_MainTableLabelsLayout.AddButton( m_SwetUnitLabel, "$S_\\mathrm{wet}$ (ft2)" );
    m_SwetUnitLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_SwetUnitLabel.GetFlButton()->copy_tooltip( "Wetted Area of Geometry" );

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH );
    m_MainTableLabelsLayout.AddButton( m_GroupedGeomLabel, "Group" );
    m_GroupedGeomLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_GroupedGeomLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_GroupedGeomLabel.GetFlButton()->copy_tooltip( "Option to blend individual component with ancestor" );

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH + 30 );
    m_MainTableLabelsLayout.AddButton( m_FFEqnChoiceLabel, "FF Equation" );
    m_FFEqnChoiceLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_FFEqnChoiceLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_FFEqnChoiceLabel.GetFlButton()->copy_tooltip( "Form Factor Equation Choice \n One per Geometry" );

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH - 20 );
    m_MainTableLabelsLayout.AddButton( m_FFLabel, "FF" );
    m_FFLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_FFLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_FFLabel.GetFlButton()->copy_tooltip( "Manual or Calculated Form Factor" );

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH + 5 );
    m_MainTableLabelsLayout.AddButton( m_LrefUnitLabel, "$L_\\mathrm{ref}$ (ft)" );
    m_LrefUnitLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_LrefUnitLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_LrefUnitLabel.GetFlButton()->copy_tooltip( "Reference Length of Geometry" );

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH - 10 );
    m_MainTableLabelsLayout.AddButton( m_FineRatorToCLabel, "t/c or l/d" );
    m_FineRatorToCLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_FineRatorToCLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_FineRatorToCLabel.GetFlButton()->copy_tooltip( "Thickness over Chord \n \t or \n Fineness Ratio" );

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH );
    m_MainTableLabelsLayout.AddButton( m_ReLabel, "Re (1e6)" );
    m_ReLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_ReLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_ReLabel.GetFlButton()->copy_tooltip( "Unitless Reynolds Number" );

    if ( ParasiteDragMgr.m_TurbCfEqnType() >= vsp::CF_TURB_ROUGHNESS_SCHLICHTING_AVG &&
              ParasiteDragMgr.m_TurbCfEqnType() <= vsp::CF_TURB_ROUGHNESS_SCHLICHTING_AVG_FLOW_CORRECTION )
    {
        AddRoughnessLabel();
    }

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH - 20 );
    m_MainTableLabelsLayout.AddButton( m_PercLamLabel, "% Lam" );
    m_PercLamLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_PercLamLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_PercLamLabel.GetFlButton()->copy_tooltip( "Percentage of Flow that is Laminar \n Values should be input from 0 - 100" );

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH );
    m_MainTableLabelsLayout.AddButton( m_CfLabel, "$C_f$ (1e-3)" );
    m_CfLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_CfLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_CfLabel.GetFlButton()->copy_tooltip( "Friction Coefficient Calculated from Selected Equations" );

    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH - 20 );
    m_MainTableLabelsLayout.AddButton( m_QLabel, "Q" );
    m_QLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_QLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_QLabel.GetFlButton()->copy_tooltip( "Interference Factor" );

    m_ConstantTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH - 10 );
    m_ConstantTableLabelsLayout.AddButton( m_fLabel, "f" );
    m_fLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_fLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_fLabel.GetFlButton()->copy_tooltip( "Flat Plate Friction Drag" );

    m_ConstantTableLabelsLayout.AddButton( m_CdLabel, "$C_D$" );
    m_CdLabel.GetFlButton()->box( FL_THIN_UP_BOX );
    m_CdLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_CdLabel.GetFlButton()->copy_tooltip( "Coefficient of Parasite Drag Per Component" );

    m_ConstantTableLabelsLayout.AddButton( m_PercTotalLabel, "% Total" );
    m_PercTotalLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_PercTotalLabel.GetFlButton()->copy_tooltip( "Percentage Total Contributed to Final Cd0" );

    InitSortToggleGroup();
}

void ParasiteDragScreen::InitSortToggleGroup()
{
    m_SortToggle.Init( this );
    m_SortToggle.ClearButtons();
    m_SortToggle.AddButton( m_CompLabel.GetFlButton() );
    m_SortToggle.AddButton( m_SwetUnitLabel.GetFlButton() );
    m_SortToggle.AddButton( m_PercTotalLabel.GetFlButton() );
}

void ParasiteDragScreen::GetGroupedItems( const ParasiteDragTableRow &row, vector < string > &items, vector < int > &flags )
{
    items.clear();
    flags.clear();

    Vehicle* veh = VehicleMgr.GetVehicle();
    Geom* geom = veh->FindGeom( row.GeomID );
    if ( !geom )
    {
        return;
    }

    char str[256];
    vector < string > ancestorNames;
    geom->BuildAncestorList( ancestorNames );

    items.push_back( "SELF" );
    flags.push_back( 0 );
    for ( size_t j = 1; j < ancestorNames.size(); ++j )
    {
        snprintf( str, sizeof( str ),  "%zu %s", j, ancestorNames[j].c_str() );
        items.push_back( str );

        int flag = FL_MENU_INACTIVE;
        Geom* ancestor = veh->FindGeom( geom->GetAncestorID( j ) );
        if ( ancestor && ancestor->GetBehaviorType() != HINGE_GEOM_TYPE && ancestor->GetBehaviorType() != BLANK_GEOM_TYPE &&
             row.GeomShapeType == ancestor->GetSurfType( 0 ) )
        {
            flag = 0;
        }
        flags.push_back( flag );
    }
}

void ParasiteDragScreen::UpdateIncorporateDropDowns()
{
    vector < ParasiteDragTableRow > rowVec = ParasiteDragMgr.GetMainTableVec();
    for ( size_t i = 0; i < rowVec.size() && i < m_grouped.size(); ++i )
    {
        if ( m_grouped[i].GetFlChoice() )
        {
            if ( m_AddTableDevices )
            {
                vector < string > items;
                vector < int > flags;
                GetGroupedItems( rowVec[i], items, flags );

                m_grouped[i].ClearItems();
                for ( size_t j = 0; j < items.size(); ++j )
                {
                    m_grouped[i].AddItem( items[j] );
                    m_grouped[i].SetFlagByVal( j, flags[j] );
                }
                m_grouped[i].UpdateItems();
            }
            m_grouped[i].SetVal( rowVec[i].GroupedAncestorGen );
        }
    }
}

string ParasiteDragScreen::BuildUpTableKey()
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    ostringstream key;

    // Columns
    key << ParasiteDragMgr.m_TurbCfEqnType() << " " << ParasiteDragMgr.m_LengthUnit() << "\n";

    vector < ParasiteDragTableRow > rowVec = ParasiteDragMgr.GetMainTableVec();
    for ( size_t i = 0; i < rowVec.size(); ++i )
    {
        const ParasiteDragTableRow &row = rowVec[i];
        key << row.GeomID << " " << row.SubSurfID << " " << row.MasterRow << " " << row.GroupedAncestorGen << " " << row.Grouped << " "
            << row.GeomShapeType << " " << row.FFEqnChoice << " " << row.SurfNum << " " << row.ExpandedList << " " << row.Label;

        Geom* geom = veh->FindGeom( row.GeomID );
        if ( geom )
        {
            key << " " << geom->GetName() << " " << geom->m_ExpandedListFlag() << " " << ( geom->GetParasiteDragGeom() != geom );
            SubSurface* ssurf = geom->GetSubSurf( row.SubSurfID );
            if ( ssurf )
            {
                key << " " << ssurf->m_IncludeType();
            }
        }

        vector < string > items;
        vector < int > flags;
        GetGroupedItems( row, items, flags );
        for ( size_t j = 0; j < items.size(); ++j )
        {
            key << " " << items[j] << " " << flags[j];
        }
        key << "\n";
    }

    vector < ExcrescenceTableRow > excresVec = ParasiteDragMgr.GetExcresVec();
    for ( size_t i = 0; i < excresVec.size(); ++i )
    {
        key << excresVec[i].Label << " " << excresVec[i].TypeString << "\n";
    }

    return key.str();
}

void ParasiteDragScreen::UpdateBuildUpTable()
{
    ParasiteDragMgr.Calculate_ALL();
    ParasiteDragMgr.SortMap();
    ParasiteDragMgr.UpdateExcres();

    // Deleting the table's widgets would free a Choice whose pulldown is open, so they are
    // rebuilt only when the rows or columns change
    string key = BuildUpTableKey();
    if ( key != m_TableKey )
    {
        m_TableKey = key;
        m_AddTableDevices = true;
        RebuildBuildUpTable();
        m_AddTableDevices = false;
    }
    else
    {
        AddGeomsToTable();
        AddSimpleExcresToTable();
        UpdateIncorporateDropDowns();
    }

    UpdateReynoldsLabel();
    UpdateFinalValues();
    UpdateTableLabels();
}

void ParasiteDragScreen::RebuildBuildUpTable()
{
    SaveMainTableScrollPosition();

    ClearTableScrollGroups();

    ScrollToInitPosition(); // To 0,0 to build everything from default position

    RedrawTableScrollGroups();

    RebuildBuildUpTableLabels();

    ClearGUIElements();

    ResizeDeviceVectors( ParasiteDragMgr.CalcRowSize(),
                         ParasiteDragMgr.GetExcresVec().size() );

    AddGeomsToTable();

    AddSimpleExcresToTable();

    UpdateIncorporateDropDowns();

    RevertScrollbarPositions();
}

void ParasiteDragScreen::SaveMainTableScrollPosition()
{
    main_XScrollPosition = m_MainTableScrollGroup->xposition();
    main_YScrollPosition = m_MainTableScrollGroup->yposition();
}

void ParasiteDragScreen::RevertScrollbarPositions()
{
    m_MainTableScrollGroup->scroll_to( main_XScrollPosition, main_YScrollPosition );
    m_MainTableCompNamesScrollGroup->scroll_to( 0, main_YScrollPosition );
    m_MainTableLabelsScrollGroup->scroll_to( main_XScrollPosition, 0 );
    m_ConstantTableScrollGroup->scroll_to( 0, main_YScrollPosition );
}

void ParasiteDragScreen::RedrawTableScrollGroups()
{
    m_ComponentLabelScrollGroup->redraw();
    m_MainTableScrollGroup->redraw();
    m_MainTableCompNamesScrollGroup->redraw();
    m_MainTableLabelsScrollGroup->redraw();
    m_ConstTableLabelsScrollGroup->redraw();
    m_ConstantTableScrollGroup->redraw();
}

void ParasiteDragScreen::ScrollToInitPosition()
{
    m_MainTableScrollGroup->scroll_to( 0, 0 );
    m_MainTableCompNamesScrollGroup->scroll_to( 0, 0 );
    m_MainTableLabelsScrollGroup->scroll_to( 0, 0 );
    m_ConstantTableScrollGroup->scroll_to( 0, 0 );
}

void ParasiteDragScreen::ClearTableScrollGroups()
{
    m_ComponentLabelScrollGroup->clear();
    m_ComponentLabelLayout.SetGroup( m_ComponentLabelScrollGroup );

    m_MainTableLabelsScrollGroup->clear();
    m_MainTableLabelsLayout.SetGroup( m_MainTableLabelsScrollGroup );
    m_MainTableLabelsLayout.SetInputWidth( TYPICAL_INPUT_WIDTH );

    m_ConstTableLabelsScrollGroup->clear();
    m_ConstantTableLabelsLayout.SetGroup( m_ConstTableLabelsScrollGroup );

    m_MainTableCompNamesScrollGroup->clear();
    m_TableCompNamesLayout.SetGroup( m_MainTableCompNamesScrollGroup );

    m_MainTableScrollGroup->clear();
    m_TableLayout.SetGroup( m_MainTableScrollGroup );
    m_TableLayout.SetChoiceButtonWidth( 0 );
    m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH );

    m_ConstantTableScrollGroup->clear();
    m_ConstantViewLayout.SetGroup( m_ConstantTableScrollGroup );
    m_ConstantViewLayout.SetInputWidth( TYPICAL_INPUT_WIDTH );
}

void ParasiteDragScreen::ClearGUIElements()
{
    m_labels.clear();
    m_swet.clear();
    m_grouped.clear();
    m_lref.clear();
    m_Re.clear();
    m_Roughness.clear();
    m_percLam.clear();
    m_Cf.clear();
    m_fineRatorToC.clear();
    m_ffType.clear();
    m_ffIn.clear();
    m_ffOut.clear();
    m_Q.clear();
    m_f.clear();
    m_cd.clear();
    m_percTotal.clear();
    m_subsurfinclude.clear();

    m_GeomfTotal.Update( "" );
    m_GeomCdTotal.Update( "" );
    m_GeomPercTotal.Update( "" );
    m_ExcresfTotal.Update( "" );
    m_ExcresCdTotal.Update( "" );
    m_ExcresPercTotal.Update( "" );
    m_fTotal.Update( "" );
    m_CDTotal.Update( "" );
    m_PercTotal.Update( "" );

    m_excresType.clear();
    m_excresOutput.clear();
}

void ParasiteDragScreen::DeactivateRow( int index, int grayFlag )
{
    if ( grayFlag == 1 )
    {
        m_swet[index].Deactivate();
        m_lref[index].Deactivate();
        m_grouped[index].Deactivate();
        m_Re[index].Deactivate();
        m_Roughness[index].Deactivate();
        m_percLam[index].Deactivate();
        m_Cf[index].Deactivate();
        m_fineRatorToC[index].Deactivate();
        m_ffType[index].Deactivate();
        m_ffOut[index].Deactivate();
        m_ffIn[index].Deactivate();
        m_Q[index].Deactivate();
        m_f[index].Deactivate();
        m_cd[index].Deactivate();
        m_percTotal[index].Deactivate();
        m_subsurfinclude[index].Deactivate();
    }
}

void ParasiteDragScreen::ResizeDeviceVectors( int geomSize, int excresSize )
{
    m_labels.resize( geomSize );
    m_swet.resize( geomSize );
    m_grouped.resize( geomSize );
    m_lref.resize( geomSize );
    m_Re.resize( geomSize );
    m_Roughness.resize( geomSize );
    m_percLam.resize( geomSize );
    m_Cf.resize( geomSize );
    m_fineRatorToC.resize( geomSize );
    m_ffType.resize( geomSize );
    m_ffIn.resize( geomSize );
    m_ffOut.resize( geomSize );
    m_Q.resize( geomSize );
    m_f.resize( geomSize + excresSize );
    m_cd.resize( geomSize + excresSize );
    m_percTotal.resize( geomSize + excresSize );
    m_subsurfinclude.resize( geomSize );

    m_excresType.resize( excresSize );
    m_excresOutput.resize( excresSize );
}

void ParasiteDragScreen::AddGeomsToTable()
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    int grayFlag = 0, lastShape = -1, skipFlag = 0, subsurfFlag = 0;
    string lastID = "";
    string lastIncorporatedID = "";

    vector < ParasiteDragTableRow > rowVec = ParasiteDragMgr.GetMainTableVec();

    m_GeomOrderInTableVec.clear();
    for ( size_t i = 0; i < rowVec.size() && i < m_swet.size(); ++i )
    {
        m_GeomOrderInTableVec.push_back( rowVec[i].GeomID );

        // A component whose form factor has no value adds no drag; show that it has none, not zero
        double cd = rowVec[i].CD;
        double percCD = rowVec[i].PercTotalCD;
        if ( !std::isfinite( rowVec[i].f ) )
        {
            cd = rowVec[i].f;
            percCD = rowVec[i].f;
        }

        GetTableFlags( i, lastID, lastIncorporatedID, lastShape,
                       OUT skipFlag, OUT subsurfFlag, OUT grayFlag );

        if ( m_AddTableDevices )
        {
            m_TableLayout.SetSameLineFlag( true );
            m_ConstantViewLayout.SetSameLineFlag( true );
        }

        if ( !skipFlag )
        {
            // ---- These two components are the same regardless of subsurfFlag ---- //
            if ( m_AddTableDevices )
            {
                SetupRowLabel( subsurfFlag, lastID, i );
            }
            SetupSwet( i, rowVec[i].Swet );

            if ( !subsurfFlag )
            {
                // Set Up of Incorporate Choice
                if ( m_AddTableDevices )
                {
                    m_TableLayout.SetSliderWidth( TYPICAL_INPUT_WIDTH ); // Sets Drop Down Menu Width
                    m_TableLayout.AddChoice( m_grouped[i], "" ); // Is updated later in UpdateIncorporatedDropDowns()
                }

                // Setup Rest of Row
                SetupFFType( i, rowVec[i].GeomShapeType, rowVec[i].FFEqnChoice );
                SetupFFValue( i, rowVec[i].FF, rowVec[i].FFEqnChoice );
                SetupLref( i, rowVec[i].Lref );
                SetupFineRatorToC( i, rowVec[i].fineRatorToC );
                SetupReyNum( i, rowVec[i].Re );
                SetupRoughness( i, rowVec[i].Roughness );
                SetupPercLaminar( i, rowVec[i].PercLam );
                SetupCf( i, rowVec[i].Cf );
                SetupQ( i, rowVec[i].Q, rowVec[i].GeomShapeType, rowVec[i].FFEqnChoice );
                Setupf( i, rowVec[i].f );
                SetupCD( i, cd );
                SetupPercCD( i, percCD );

                if ( m_AddTableDevices )
                {
                    m_TableLayout.SetSameLineFlag( false );
                    m_TableLayout.ForceNewLine();

                    m_ConstantViewLayout.SetSameLineFlag( false );
                    m_ConstantViewLayout.ForceNewLine();

                    DeactivateRow( i, grayFlag );

                    if ( rowVec[i].MasterRow )
                    {
                        m_grouped[i].Activate();

                        // A Clone using its original's settings shows them; they are set there
                        Geom* geom = veh->FindGeom( rowVec[i].GeomID );
                        if ( geom->GetParasiteDragGeom() != geom )
                        {
                            m_Roughness[i].Deactivate();
                            m_percLam[i].Deactivate();
                            m_ffType[i].Deactivate();
                            m_ffIn[i].Deactivate();
                            m_Q[i].Deactivate();
                        }
                    }
                }
                lastID = rowVec[i].GeomID;
                lastShape = rowVec[i].GeomShapeType;

                lastIncorporatedID = veh->FindGeom( rowVec[i].GeomID )->GetAncestorID( rowVec[i].GroupedAncestorGen );
            }
            else
            {
                int subsurfflag = 1;
                if ( veh->FindGeom( rowVec[i].GeomID )->m_ExpandedListFlag() ||
                        veh->FindGeom( rowVec[i].GeomID )->GetSubSurf( rowVec[i].SubSurfID )->m_IncludeType() == vsp::SS_INC_SEPARATE_TREATMENT )
                {
                    SetupSubSurfInclude( i, rowVec[i].GeomID, rowVec[i].SubSurfID );
                    if ( veh->FindGeom( rowVec[i].GeomID )->GetSubSurf( rowVec[i].SubSurfID )->m_IncludeType() == vsp::SS_INC_SEPARATE_TREATMENT )
                    {
                        SetupFFType( i, rowVec[i].GeomShapeType, rowVec[i].FFEqnChoice );
                        SetupFFValue( i, rowVec[i].FF, rowVec[i].FFEqnChoice );
                        SetupLref( i, rowVec[i].Lref );
                        SetupFineRatorToC( i, rowVec[i].fineRatorToC );
                        SetupReyNum( i, rowVec[i].Re );
                        SetupRoughness( i, rowVec[i].Roughness );
                        SetupPercLaminar( i, rowVec[i].PercLam );
                        SetupCf( i, rowVec[i].Cf );
                        SetupQ( i, rowVec[i].Q, rowVec[i].GeomShapeType, rowVec[i].FFEqnChoice );
                    }
                    Setupf( i, rowVec[i].f );
                    SetupCD( i, cd );
                    SetupPercCD( i, percCD );

                    if ( m_AddTableDevices )
                    {
                        m_TableLayout.SetSameLineFlag( false );
                        m_TableLayout.ForceNewLine();

                        m_ConstantViewLayout.SetSameLineFlag( false );
                        m_ConstantViewLayout.ForceNewLine();

                        DeactivateRow( i, grayFlag );
                    }
                    lastID = rowVec[i].GeomID;
                }
            }
        }
    }

    // This solves a UI issues causing the geometries to start much lower than immediately below labels
    if ( rowVec.size() > 0 && m_AddTableDevices )
    {
        m_TableLayout.AddYGap();
        m_TableCompNamesLayout.AddYGap();
        m_ConstantViewLayout.AddYGap();
    }

}

void ParasiteDragScreen::GetTableFlags( int index, const string &lastID, const string &lastIncorporatedID, int lastShape,
                                        int &skipFlag, int &subsurfFlag, int &grayFlag )
{
    Vehicle* veh = VehicleMgr.GetVehicle();

    vector <ParasiteDragTableRow> rowVec = ParasiteDragMgr.GetMainTableVec();

    // Check if shape is copy
    if ( index > 0 )
    {
        if ( rowVec[index].SubSurfID.compare( "" ) != 0 ) // If this row is a subsurface
        {
            if ( veh->FindGeom( rowVec[index].GeomID )->GetSubSurf( rowVec[index].SubSurfID )->m_IncludeType() == vsp::SS_INC_SEPARATE_TREATMENT &&
                    rowVec[index].MasterRow )
            {
                skipFlag = 0;
            }
            else
            {
                skipFlag = !veh->FindGeom( rowVec[index].GeomID )->m_ExpandedListFlag();
            }
            subsurfFlag = 1;
            // Gray out any rows that aren't the master subsurface
            if ( rowVec[index].MasterRow ||
                    ( rowVec[index].SurfNum == 0 && veh->FindGeom( rowVec[index].GeomID )->GetSubSurf( rowVec[index].SubSurfID )->m_IncludeType() != vsp::SS_INC_SEPARATE_TREATMENT ) )
            {
                grayFlag = 0;
            }
            else
            {
                grayFlag = 1;
            }
        }
        else if ( rowVec[index].Grouped && rowVec[index].MasterRow )
        {
            skipFlag = 0;
            grayFlag = 1;
            subsurfFlag = 0;
        }
        else if ( lastID == rowVec[index].GeomID )
        {
            skipFlag = !veh->FindGeom( rowVec[index].GeomID )->m_ExpandedListFlag();
            grayFlag = 1;
            subsurfFlag = 0;
        }
        else
        {
            skipFlag = 0;
            grayFlag = 0;
            subsurfFlag = 0;
        }

        if ( lastID.compare( rowVec[index].GeomID ) != 0 &&
                lastIncorporatedID.compare( veh->FindGeom( rowVec[index].GeomID )->GetAncestorID( rowVec[index].GroupedAncestorGen ) ) != 0 &&
                m_AddTableDevices )
        {
            m_TableLayout.AddYGap();
            m_TableCompNamesLayout.AddYGap();
            m_ConstantViewLayout.AddYGap();
        }
    }
}


string ParasiteDragScreen::GetComponentTableLabel( int subsurfFlag, const string &lastID, int index )
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    char str[256];

    vector <ParasiteDragTableRow> rowVec = ParasiteDragMgr.GetMainTableVec();

    if ( !subsurfFlag )
    {
        if ( rowVec[index].MasterRow )
        {
            if ( IsXSecSurfGeomType( veh->FindGeom( rowVec[index].GeomID )->GetBehaviorType() ) )
            {
                snprintf( str, sizeof( str ),  "(+) %s", rowVec[index].Label.c_str() );
            }
            else
            {
                if ( rowVec[index].ExpandedList )
                {
                    snprintf( str, sizeof( str ),  "@2> %s", rowVec[index].Label.c_str() );
                }
                else
                {
                    snprintf( str, sizeof( str ),  "(+) %s", veh->FindGeom( rowVec[index].GeomID )->GetName().c_str() );
                }
            }
        }
        else
        {
            // Expanded List
            snprintf( str, sizeof( str ),  "%s", rowVec[index].Label.c_str() ); // All other Surfaces (not including subsurfaces)
        }
    }
    else
    {
        snprintf( str, sizeof( str ),  "%s", rowVec[index].Label.c_str() ); // is subsurface
    }

    return string( str );
}

void ParasiteDragScreen::SetupRowLabel( int subsurfFlag, const string &lastID, int index )
{
    m_TableCompNamesLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH * 2 + 20 );
    string label = GetComponentTableLabel( subsurfFlag, lastID, index );
    m_TableCompNamesLayout.AddButton( m_labels[index], label.c_str() );
    m_labels[index].GetFlButton()->align( Fl_Align( FL_ALIGN_LEFT | FL_ALIGN_INSIDE | FL_ALIGN_WRAP ) );
}

void ParasiteDragScreen::SetupSwet( int index, double swet )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetButtonWidth( 0 );
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH + 20 );
        m_TableLayout.AddOutput( m_swet[index], "" );
    }
    UpdateTableValue( m_swet[index], swet, 2 );
}

void ParasiteDragScreen::SetupLref( int index, double lref )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH + 5 );
        m_TableLayout.AddOutput( m_lref[index], "" );
    }
    UpdateTableValue( m_lref[index], lref, ParasiteDragMgr.GetLrefSigFig() );
}

void ParasiteDragScreen::SetupFineRatorToC( int index, double finerat )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH - 10 );
        m_TableLayout.AddOutput( m_fineRatorToC[index], "" );
    }
    UpdateTableValue( m_fineRatorToC[index], finerat, 3 );
}

void ParasiteDragScreen::SetupFFType( int index, int shapetype, int eqnchoice )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetSliderWidth( TYPICAL_INPUT_WIDTH + 30 );
        m_TableLayout.AddChoice( m_ffType[index], "" );
        m_ffType[index].ClearItems();
        if ( shapetype == vsp::NORMAL_SURF )
        {
            m_ffType[index].AddItem( "Manual", vsp::FF_B_MANUAL );
            m_ffType[index].AddItem( "Schemensky DATCOM RAND Fuselage", vsp::FF_B_SCHEMENSKY_FUSE );
            m_ffType[index].AddItem( "Schemensky DATCOM RAND Nacelle", vsp::FF_B_SCHEMENSKY_NACELLE );
            m_ffType[index].AddItem( "Hoerner Streamlined Body", vsp::FF_B_HOERNER_STREAMBODY );
            m_ffType[index].AddItem( "Torenbeek", vsp::FF_B_TORENBEEK );
            m_ffType[index].AddItem( "Shevell", vsp::FF_B_SHEVELL );
            m_ffType[index].AddItem( "Covert", vsp::FF_B_COVERT );
            m_ffType[index].AddItem( "Jenkinson Fuselage", vsp::FF_B_JENKINSON_FUSE );
            m_ffType[index].AddItem( "Jenkinson Wing Mounted Nacelle", vsp::FF_B_JENKINSON_WING_NACELLE );
            m_ffType[index].AddItem( "Jenkinson Aft Fuse Mounted Nacelle", vsp::FF_B_JENKINSON_AFT_FUSE_NACELLE );
        }
        else
        {
            m_ffType[index].AddItem( "Manual", vsp::FF_W_MANUAL );
            m_ffType[index].AddItem( "EDET Conventional", vsp::FF_W_EDET_CONV );
            m_ffType[index].AddItem( "EDET Advanced", vsp::FF_W_EDET_ADV );
            m_ffType[index].AddItem( "Hoerner", vsp::FF_W_HOERNER );
            m_ffType[index].AddItem( "Covert", vsp::FF_W_COVERT );
            m_ffType[index].AddItem( "Shevell", vsp::FF_W_SHEVELL );
            m_ffType[index].AddItem( "Kroo", vsp::FF_W_KROO );
            m_ffType[index].AddItem( "Torenbeek", vsp::FF_W_TORENBEEK );
            m_ffType[index].AddItem( "DATCOM", vsp::FF_W_DATCOM );
            m_ffType[index].AddItem( "Schemensky 6 Series AF", vsp::FF_W_SCHEMENSKY_6_SERIES_AF );
            m_ffType[index].AddItem( "Schemensky 4 Series AF", vsp::FF_W_SCHEMENSKY_4_SERIES_AF );
            m_ffType[index].AddItem( "Jenkinson Wing", vsp::FF_W_JENKINSON_WING );
            m_ffType[index].AddItem( "Jenkinson Tail", vsp::FF_W_JENKINSON_TAIL );
        }
        m_ffType[index].UpdateItems();
    }
    m_ffType[index].SetVal( eqnchoice );
}

void ParasiteDragScreen::SetupFFValue( int index, double formfactor, int eqnchoice )
{
    if ( eqnchoice == 0 )
    {
        if ( m_AddTableDevices )
        {
            m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH - 20 );
            m_TableLayout.AddInput( m_ffIn[index], "" );
        }
        UpdateTableValue( m_ffIn[index], formfactor, 2 );
    }
    else
    {
        if ( m_AddTableDevices )
        {
            m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH - 20 );
            m_TableLayout.AddOutput( m_ffOut[index], "" );
        }
        UpdateTableValue( m_ffOut[index], formfactor, 2 );
    }
}

void ParasiteDragScreen::SetupReyNum( int index, double reynum )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH );
        m_TableLayout.AddOutput( m_Re[index], "" );
    }
    if ( reynum != -1 )
    {
        reynum = reynum / pow( 10.0, ParasiteDragMgr.GetReynoldsDivisor() );
    }
    UpdateTableValue( m_Re[index], reynum, 2 );
}

void ParasiteDragScreen::SetupRoughness( int index, double roughness )
{
    if ( ParasiteDragMgr.m_TurbCfEqnType() >= vsp::CF_TURB_ROUGHNESS_SCHLICHTING_AVG && ParasiteDragMgr.m_TurbCfEqnType() <= vsp::CF_TURB_ROUGHNESS_SCHLICHTING_AVG_FLOW_CORRECTION )
    {
        if ( m_AddTableDevices )
        {
            m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH + 30 );
            m_TableLayout.AddInput( m_Roughness[index], "" );
        }
        UpdateTableValue( m_Roughness[index], roughness, 2 );
    }
}

void ParasiteDragScreen::SetupPercLaminar( int index, double perclam )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH - 20 );
        m_TableLayout.AddInput( m_percLam[index], "" );
    }
    UpdateTableValue( m_percLam[index], perclam, 1 );
}

void ParasiteDragScreen::SetupCf( int index, double cf )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH );
        m_TableLayout.AddOutput( m_Cf[index], "" );
    }
    if ( cf != -1 )
    {
        cf = cf / 1e-3;
    }
    UpdateTableValue( m_Cf[index], cf, 2 );
}

void ParasiteDragScreen::SetupQ( int index, double Q, int shapetype, int eqnchoice )
{
    // TODO: Update to use output GUI element for Jenkinson Tail
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH - 20 );
        m_TableLayout.AddInput( m_Q[index], "" );
    }
    if ( Q != -1 && shapetype == vsp::WING_SURF && eqnchoice == vsp::FF_W_JENKINSON_TAIL )
    {
        Q = 1.2;
    }
    UpdateTableValue( m_Q[index], Q, 2 );
}

void ParasiteDragScreen::Setupf( int index, double f )
{
    if ( m_AddTableDevices )
    {
        m_ConstantViewLayout.SetInputWidth( TYPICAL_INPUT_WIDTH - 10 );
        m_ConstantViewLayout.AddOutput( m_f[index], "" );
    }
    UpdateTableValue( m_f[index], f, 4 );
}

void ParasiteDragScreen::SetupCD( int index, double CD )
{
    if ( m_AddTableDevices )
    {
        m_ConstantViewLayout.AddOutput( m_cd[index], "" );
    }
    UpdateTableValue( m_cd[index], CD, 5 );
}

void ParasiteDragScreen::SetupPercCD( int index, double percCD )
{
    if ( m_AddTableDevices )
    {
        m_ConstantViewLayout.AddOutput( m_percTotal[index], "" );
    }
    if ( percCD != -1 )
    {
        percCD = percCD * 100;
    }
    UpdateTableValue( m_percTotal[index], percCD, 2 );
}

void ParasiteDragScreen::SetupSubSurfInclude( int index, const string &geomid, const string &subsurfid )
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetSliderWidth( TYPICAL_INPUT_WIDTH );
        m_TableLayout.AddChoice( m_subsurfinclude[index], "" );
        m_subsurfinclude[index].ClearItems();

        m_subsurfinclude[index].AddItem( "Same as Parent", vsp::SS_INC_TREAT_AS_PARENT );
        m_subsurfinclude[index].AddItem( "Separate Treatment", vsp::SS_INC_SEPARATE_TREATMENT );
        m_subsurfinclude[index].AddItem( "Zero Drag", vsp::SS_INC_ZERO_DRAG );
        m_subsurfinclude[index].UpdateItems();
    }
    m_subsurfinclude[index].SetVal( veh->FindGeom( geomid )->GetSubSurf( subsurfid )->m_IncludeType() );
}

void ParasiteDragScreen::SetupExcresType( int index, const string &type )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH + 45 );
        m_TableLayout.AddOutput( m_excresType[index], "" );
    }
    m_excresType[index].Update( type );
}

void ParasiteDragScreen::SetupExcresInput( int index, double input )
{
    if ( m_AddTableDevices )
    {
        m_TableLayout.SetInputWidth( TYPICAL_INPUT_WIDTH );
        m_TableLayout.AddOutput( m_excresOutput[index], "" );
    }
    ostringstream strs;
    strs << setprecision( 5 ) << fixed << input;
    m_excresOutput[index].Update( strs.str() );
}

void ParasiteDragScreen::UpdateTableValue( StringOutput &output, double val, int precision )
{
    ostringstream strs;
    if ( !std::isfinite( val ) )
    {
        strs << "N/A";
    }
    else if ( val != -1 )
    {
        strs << setprecision( precision ) << fixed << val;
    }
    output.Update( strs.str() );
}

void ParasiteDragScreen::UpdateTableValue( StringInput &input, double val, int precision )
{
    ostringstream strs;
    if ( !std::isfinite( val ) )
    {
        strs << "N/A";
    }
    else if ( val != -1 )
    {
        strs << setprecision( precision ) << fixed << val;
    }
    input.Update( strs.str() );
}

void ParasiteDragScreen::AddSimpleExcresToTable()
{
    if ( m_AddTableDevices )
    {
        RebuildExcresTableLabels();
    }

    vector < ExcrescenceTableRow > excresRowVec = ParasiteDragMgr.GetExcresVec();

    // The f, CD and % columns hold the Geom rows first
    size_t ioff = m_f.size() - m_excresType.size();

    for ( size_t i = 0; i < excresRowVec.size() && i < m_excresType.size(); ++i )
    {
        if ( m_AddTableDevices )
        {
            m_TableLayout.SetButtonWidth( 0 );
            m_TableLayout.SetSameLineFlag( true );
            m_ConstantViewLayout.SetSameLineFlag( true );

            m_TableCompNamesLayout.AddLabel( excresRowVec[i].Label.c_str(), TYPICAL_INPUT_WIDTH * 2 - 15 );
        }

        SetupExcresType( i, excresRowVec[i].TypeString );
        SetupExcresInput( i, excresRowVec[i].Input );

        Setupf( ioff + i, excresRowVec[i].f );
        SetupCD( ioff + i, excresRowVec[i].Amount );
        SetupPercCD( ioff + i, excresRowVec[i].PercTotalCD );

        if ( m_AddTableDevices )
        {
            m_TableCompNamesLayout.ForceNewLine();

            m_TableLayout.SetSameLineFlag( false );
            m_TableLayout.ForceNewLine();

            m_ConstantViewLayout.SetSameLineFlag( false );
            m_ConstantViewLayout.ForceNewLine();
        }

        m_CurrentRowIndex++;
    }
}

void ParasiteDragScreen::RebuildExcresTableLabels()
{
    m_TableLayout.SetSameLineFlag( true );
    m_TableLayout.SetFitWidthFlag( false );

    m_TableCompNamesLayout.AddLabel( "Excrescence", TYPICAL_INPUT_WIDTH * 2 + 20 - m_MainTableCompNamesScrollGroup->scrollbar.w() );
    m_TableLayout.AddLabel( "Type", TYPICAL_INPUT_WIDTH + 45 );
    m_TableLayout.AddLabel( "Input", TYPICAL_INPUT_WIDTH );

    m_ConstantViewLayout.AddLabel( "", ( TYPICAL_INPUT_WIDTH - 10 ) * 3 );

    m_TableCompNamesLayout.ForceNewLine();
    m_TableLayout.ForceNewLine();
    m_ConstantViewLayout.ForceNewLine();
}

void ParasiteDragScreen::UpdateFinalValues()
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    ostringstream strs;

    int fprecision = 4;
    int cdprecision = 5;
    int percprecision = 1;


    // Geometry Relevant
    strs << setprecision( fprecision ) << fixed << ParasiteDragMgr.GetGeomfTotal();
    m_GeomfTotal.Update( strs.str() );
    strs.str( "" );

    strs << setprecision( cdprecision ) << fixed << ParasiteDragMgr.GetGeometryCD();
    m_GeomCdTotal.Update( strs.str() );
    strs.str( "" );

    strs << setprecision( percprecision ) << fixed << ParasiteDragMgr.GetGeomPercTotal() * 100;
    m_GeomPercTotal.Update( strs.str() );
    strs.str( "" );

    // Excrescence Relevant
    strs << setprecision( fprecision ) << fixed << ParasiteDragMgr.GetExcresfTotal();
    m_ExcresfTotal.Update( strs.str() );
    strs.str( "" );

    strs << setprecision( cdprecision ) << fixed << ParasiteDragMgr.GetTotalExcresCD();
    m_ExcresCdTotal.Update( strs.str() );
    strs.str( "" );

    strs << setprecision( percprecision ) << fixed << ParasiteDragMgr.GetExcresPercTotal() * 100;
    m_ExcresPercTotal.Update( strs.str() );
    strs.str( "" );

    // Absolute Totals
    strs << setprecision( fprecision ) << fixed << ParasiteDragMgr.GetfTotal();
    m_fTotal.Update( strs.str() );
    strs.str( "" );

    strs << setprecision( cdprecision ) << fixed << ParasiteDragMgr.GetTotalCD();
    m_CDTotal.Update( strs.str() );
    strs.str( "" );

    strs << setprecision( percprecision ) << fixed << ParasiteDragMgr.GetPercTotal() * 100;
    m_PercTotal.Update( strs.str() );
    strs.str( "" );
}

void ParasiteDragScreen::AddRoughnessLabel()
{
    m_MainTableLabelsLayout.SetButtonWidth( TYPICAL_INPUT_WIDTH + 30 );
    if ( ParasiteDragMgr.m_LengthUnit() == vsp::LEN_MM )
    {
        m_MainTableLabelsLayout.AddButton( m_RoughnessLabel, "Rough. Ht. (mm)" );
    }
    else if ( ParasiteDragMgr.m_LengthUnit() == vsp::LEN_CM )
    {
        m_MainTableLabelsLayout.AddButton( m_RoughnessLabel, "Rough. Ht. (cm)" );
    }
    else if ( ParasiteDragMgr.m_LengthUnit() == vsp::LEN_M )
    {
        m_MainTableLabelsLayout.AddButton( m_RoughnessLabel, "Rough. Ht. (m)" );
    }
    else if ( ParasiteDragMgr.m_LengthUnit() == vsp::LEN_IN )
    {
        m_MainTableLabelsLayout.AddButton( m_RoughnessLabel, "Rough. Ht. (in)" );
    }
    else if ( ParasiteDragMgr.m_LengthUnit() == vsp::LEN_FT )
    {
        m_MainTableLabelsLayout.AddButton( m_RoughnessLabel, "Rough. Ht. (ft)" );
    }
    else if ( ParasiteDragMgr.m_LengthUnit() == vsp::LEN_YD )
    {
        m_MainTableLabelsLayout.AddButton( m_RoughnessLabel, "Rough. Ht. (yd)" );
    }
    else if ( ParasiteDragMgr.m_LengthUnit() == vsp::LEN_UNITLESS )
    {
        m_MainTableLabelsLayout.AddButton( m_RoughnessLabel, "Rough. Ht." );
    }
    m_RoughnessLabel.GetFlButton()->labelcolor( FL_BLACK );
    m_RoughnessLabel.GetFlButton()->copy_tooltip( "Roughness Height" );
}

void ParasiteDragScreen::UpdateReynoldsLabel()
{
    if ( ParasiteDragMgr.GetReynoldsDivisor() > 1 )
    {
        string relabel;
        relabel = "Re (1e" + to_string( ParasiteDragMgr.GetReynoldsDivisor() ) + ")";
        m_ReLabel.GetFlButton()->copy_label( relabel.c_str() );
    }
    else
    {
        m_ReLabel.GetFlButton()->label( "Re (1e6)" );
    }
}

void ParasiteDragScreen::ExresBrowserCallback()
{
    m_ExcresBrowser->GetSelected( m_ExcresSelVec );
    for ( int i = ( int )m_ExcresSelVec.size() - 1; i >= 0; i-- )
    {
        if ( m_ExcresSelVec[i] > 0 )
        {
            // offset by -1 to skip header row
            m_ExcresSelVec[i]--;
        }
        else
        {
            // erase index if <= 0 as this is at or below header row
            m_ExcresSelVec.erase( m_ExcresSelVec.begin() + i );
        }
    }

    if ( m_ExcresSelVec.size() == 1 )
    {
        ParasiteDragMgr.SetCurrExcresIndex( m_ExcresSelVec[0] );
    }
    else
    {
        ParasiteDragMgr.SetCurrExcresIndex( -1 );
    }
}

void ParasiteDragScreen::SelectExcresBrowser( int index )
{
    if ( index > 1 )
    {
        //==== Select if Match ====//
        m_ExcresBrowser->select( index );

        //==== Position Browser ====//
        m_ExcresBrowser->ScrollToLine( index );
    }
}
