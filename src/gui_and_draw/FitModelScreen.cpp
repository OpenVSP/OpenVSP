//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// FitModelScreen.cpp: implementation of the FitModelScreen class.
//
//////////////////////////////////////////////////////////////////////

#include "FitModelScreen.h"
#include "ParmMgr.h"
#include "Geom.h"
#include "Vehicle.h"
#include "VehicleMgr.h"
#include "APIDefines.h"
#include "FitModelMgr.h"
#include "Parm.h"
#include "ParmContainer.h"
#include "StringUtil.h"
#include "Vec2d.h"
#include "Vec3d.h"
#include "VspSurf.h"
#include <cassert>
#include <cstdio>
#include <string>

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

FitModelScreen::FitModelScreen( ScreenMgr* mgr ) : TabScreen( mgr, 525, 469 + 107, "Fit Model", "", 107 )
{
    m_NVarLast = 0;

    m_FLTK_Window->callback( staticCloseCB, this );

    Fl_Group* pts_tab = AddTab( "Pick Points" );
    Fl_Group* var_tab = AddTab( "Pick Vars" );
    ( (Vsp_Group*) var_tab )->SetAllowDrop( true );
    var_tab->callback( staticScreenCB, this );

    Fl_Group* tree_tab = AddTab( "Var Tree" );
    ( (Vsp_Group*) tree_tab )->SetAllowDrop( true );
    tree_tab->callback( staticScreenCB, this );

    Fl_Group* fit_tab = AddTab( "Fit Model" );

    Fl_Group* saveLoad_tab = AddTab( "Save/Import" );

    pts_tab->show();

    // Set up pts tab

    Fl_Group* pts_group = AddSubGroup( pts_tab, 5 );
    m_PickPtsLayout.SetGroupAndScreen( pts_group, this );

    m_PickPtsLayout.AddDividerBox( "Point Selection" );

    m_PickPtsLayout.SetButtonWidth( 100 );
    m_PickPtsLayout.AddOutput( m_NSelOutput, "Num Selected" );

    m_PickPtsLayout.SetFitWidthFlag( false );
    m_PickPtsLayout.SetSameLineFlag( true );

    m_PickPtsLayout.SetButtonWidth( ( m_PickPtsLayout.GetRemainX() ) / 2 );
    m_PickPtsLayout.AddButton( m_SelOneButton, "Select One" );
    m_PickPtsLayout.AddButton( m_HideSelButton, "Hide Selection" );

    m_PickPtsLayout.ForceNewLine();

    m_PickPtsLayout.AddButton( m_SelBoxButton, "Select Region" );
    m_PickPtsLayout.AddButton( m_HideUnselButton, "Hide Unselected" );

    m_PickPtsLayout.ForceNewLine();

    m_PickPtsLayout.AddButton( m_SelAllButton, "Select All" );
    m_PickPtsLayout.AddButton( m_HideAllButton, "Hide All" );

    m_PickPtsLayout.ForceNewLine();

    m_PickPtsLayout.AddButton( m_SelNoneButton, "Select None" );
    m_PickPtsLayout.AddButton( m_HideNoneButton, "Show All" );

    m_PickPtsLayout.ForceNewLine();

    m_PickPtsLayout.AddButton( m_SelInvButton, "Invert Selection" );
    m_PickPtsLayout.AddButton( m_HideInvButton, "Invert Hidden" );

    m_PickPtsLayout.SetFitWidthFlag( true );
    m_PickPtsLayout.SetSameLineFlag( false );

    m_PickPtsLayout.ForceNewLine();

    m_PickPtsLayout.AddYGap();

    m_PickPtsLayout.AddDividerBox( "Target Points" );

    // Pointer for the widths of each column in the browser to support resizing
    // Last column width must be 0
    static int target_col_widths[] = { 90, 36, 60, 42, 42, 42, 42, 42, 42, 50, 0 }; // widths for each column

    int movebw = 20;
    int browser_h = 150;
    int start_x = m_PickPtsLayout.GetX();
    int start_y = m_PickPtsLayout.GetY();

    m_PickPtsLayout.AddSubGroupLayout( m_MoveTargetPtLayout, movebw, browser_h );

    m_MoveTargetPtLayout.SetSameLineFlag( false );
    m_MoveTargetPtLayout.SetFitWidthFlag( false );

    m_MoveTargetPtLayout.SetButtonWidth( movebw );
    m_MoveTargetPtLayout.AddButton( m_MoveTargetPtTopButton, "@2<<" );
    m_MoveTargetPtLayout.AddYGap();
    m_MoveTargetPtLayout.AddButton( m_MoveTargetPtUpButton, "@2<" );
    m_MoveTargetPtLayout.AddY( browser_h - 4 * m_MoveTargetPtLayout.GetStdHeight() - 2 * m_MoveTargetPtLayout.GetGapHeight() );
    m_MoveTargetPtLayout.AddButton( m_MoveTargetPtDownButton, "@2>" );
    m_MoveTargetPtLayout.AddYGap();
    m_MoveTargetPtLayout.AddButton( m_MoveTargetPtBotButton, "@2>>" );

    m_PickPtsLayout.SetY( start_y );
    m_PickPtsLayout.AddX( movebw );
    m_PickPtsLayout.SetFitWidthFlag( true );

    m_PickPtsLayout.AddSubGroupLayout( m_TargetPtBrowserLayout, m_PickPtsLayout.GetRemainX(), browser_h );
    m_PickPtsLayout.AddY( browser_h );

    m_TargetPtBrowser = m_TargetPtBrowserLayout.AddColResizeBrowser( target_col_widths, 10, browser_h );
    m_TargetPtBrowser->callback( staticScreenCB, this );

    // A taller window lengthens the list, with the buttons that move a point at its top and bottom
    SetGrowWidget( m_TargetPtBrowser, m_TargetPtBrowserLayout.GetGroup() );
    Fl_Group* move_group = m_MoveTargetPtLayout.GetGroup();
    int move_gap_y = m_MoveTargetPtUpButton.GetFlButton()->y() + m_MoveTargetPtUpButton.GetFlButton()->h();
    AddGrowBox( move_group, move_group->x(), move_gap_y, move_group->w(),
                m_MoveTargetPtDownButton.GetFlButton()->y() - move_gap_y );
    AddGrowBox( pts_group, pts_group->x(), start_y, pts_group->w(), browser_h );
    SetGrowWidget( pts_group );

    m_PickPtsLayout.SetX( start_x );

    m_PickPtsLayout.SetFitWidthFlag( false );
    m_PickPtsLayout.SetSameLineFlag( true );

    m_PickPtsLayout.SetChoiceButtonWidth( 60 );

    m_PickPtsLayout.SetSliderWidth( m_PickPtsLayout.GetW() / 2 - m_PickPtsLayout.GetChoiceButtonWidth() );

    m_TargetGeomPicker.AddExcludeType( MESH_GEOM_TYPE );
    m_TargetGeomPicker.AddExcludeType( HUMAN_GEOM_TYPE );
    m_TargetGeomPicker.AddExcludeType( PT_CLOUD_GEOM_TYPE );
    m_TargetGeomPicker.AddExcludeType( WIRE_FRAME_GEOM_TYPE );
    m_TargetGeomPicker.AddExcludeType( BLANK_GEOM_TYPE );
    m_TargetGeomPicker.AddExcludeType( HINGE_GEOM_TYPE );
    m_TargetGeomPicker.AddExcludeType( NGON_GEOM_TYPE );
    m_PickPtsLayout.AddGeomPicker( m_TargetGeomPicker );

    m_PickPtsLayout.AddChoice( m_SurfChoice, "Surface" );

    m_PickPtsLayout.ForceNewLine();

    m_PickPtsLayout.SetButtonWidth( 50 );

    m_PickPtsLayout.AddButton( m_UFreeButton, "Free" );
    m_PickPtsLayout.AddButton( m_UFixButton, "Fix" );
    m_PickPtsLayout.SetFitWidthFlag( true );
    m_PickPtsLayout.AddSlider( m_USlider, "U", 1.0, "%7.3f" );
    m_PickPtsLayout.ForceNewLine();

    m_UToggleGroup.Init( this );
    m_UToggleGroup.AddButton( m_UFixButton.GetFlButton() );
    m_UToggleGroup.AddButton( m_UFreeButton.GetFlButton() );

    m_PickPtsLayout.SetFitWidthFlag( false );

    m_PickPtsLayout.AddButton( m_WFreeButton, "Free" );
    m_PickPtsLayout.AddButton( m_WFixButton, "Fix" );
    m_PickPtsLayout.SetFitWidthFlag( true );

    m_PickPtsLayout.AddSlider( m_WSlider, "W", 1.0, "%7.3f" );
    m_PickPtsLayout.ForceNewLine();

    m_WToggleGroup.Init( this );
    m_WToggleGroup.AddButton( m_WFixButton.GetFlButton() );
    m_WToggleGroup.AddButton( m_WFreeButton.GetFlButton() );

    m_PickPtsLayout.SetFitWidthFlag( false );

    m_PickPtsLayout.SetButtonWidth( ( m_PickPtsLayout.GetRemainX() ) / 4 );
    m_PickPtsLayout.AddButton( m_AddTargetPtButton, "Add Target" );
    m_PickPtsLayout.AddButton( m_DelTargetPtButton, "Delete Target" );
    m_PickPtsLayout.AddButton( m_ClearTargetPtButton, "Clear Target" );
    m_PickPtsLayout.AddButton( m_SortTargetPtButton, "Sort by Dist" );

    m_PickPtsLayout.ForceNewLine();
    m_PickPtsLayout.SetFitWidthFlag( true );
    m_PickPtsLayout.SetSameLineFlag( false );

    m_PickPtsLayout.SetButtonWidth( 100 );
    m_PickPtsLayout.AddOutput( m_NTgtOutput, "Num Target Pts." );

    // Set up vars tab

    Fl_Group* var_group = AddSubGroup( var_tab, 5 );
    m_PickVarLayout.SetGroupAndScreen( var_group, this );

    m_PickVarLayout.AddDividerBox( "Variable" );

    m_PickVarLayout.AddParmPicker( m_ParmPicker );

    m_PickVarLayout.AddYGap();

    m_PickVarLayout.SetFitWidthFlag( false );
    m_PickVarLayout.SetSameLineFlag( true );

    m_PickVarLayout.SetButtonWidth( ( m_PickVarLayout.GetRemainX() ) / 3 );
    m_PickVarLayout.AddButton( m_AddVarButton, "Add Variable" );
    m_PickVarLayout.AddButton( m_DelVarButton, "Delete Variable" );
    m_PickVarLayout.AddButton( m_ClearVarButton, "Clear Variables" );

    m_PickVarLayout.ForceNewLine();

    m_PickVarLayout.SetFitWidthFlag( true );
    m_PickVarLayout.SetSameLineFlag( false );

    m_PickVarLayout.SetButtonWidth( 100 );
    m_PickVarLayout.AddOutput( m_NVarOutput, "Num Variables" );

    m_PickVarLayout.AddYGap();

    m_PickVarLayout.AddDividerBox( "Variable List" );

    // Pointer for the widths of each column in the browser to support resizing
    // Last column width must be 0
    static int var_col_widths[] = { 120, 160, 120, 0 }; // widths for each column

    browser_h = 265;
    m_VarBrowser = m_PickVarLayout.AddColResizeBrowser( var_col_widths, 3, browser_h );
    m_VarBrowser->callback( staticScreenCB, this );

    // Set up tree tab

    Fl_Group* tree_group = AddSubGroup( tree_tab, 5 );
    m_PickTreeLayout.SetGroupAndScreen( tree_group, this );

    m_PickTreeLayout.AddDividerBox( "Variable Tree" );

    m_PickTreeLayout.AddParmTreePicker( m_ParmTreePicker, m_PickTreeLayout.GetW(), 370 );
    m_PickTreeLayout.AddButton( m_ClearVarButton2, "Clear Variables" );


    // Set up fit tab

    Fl_Group* fit_group = AddSubGroup( fit_tab, 5 );
    m_FitModelLayout.SetGroupAndScreen( fit_group, this );

    m_FitScrollGroup = AddSubScroll( fit_group, 5 );
    m_FitScrollGroup->type( Fl_Scroll::VERTICAL_ALWAYS );

    m_FitVarScrollLayout.SetGroupAndScreen( m_FitScrollGroup, this );


    // Set up optimization area at bottom of GUI.

    m_OptimLayout.SetGroupAndScreen( m_FLTK_Window, this );

    m_OptimLayout.AddY( m_OptimLayout.GetRemainY()
            - 4 * m_OptimLayout.GetStdHeight()
            - m_OptimLayout.GetGapHeight()
            - m_OptimLayout.GetDividerHeight() );

    m_OptimLayout.AddDividerBox( "Optimizer Control" );


    m_OptimLayout.SetFitWidthFlag( false );
    m_OptimLayout.SetSameLineFlag( true );

    m_OptimLayout.SetButtonWidth( ( m_OptimLayout.GetRemainX() ) / 4 );
    m_OptimLayout.SetInputWidth( ( m_OptimLayout.GetRemainX() ) / 4 );

    m_OptimLayout.AddOutput( m_DOFOutput, "DOF" );
    m_OptimLayout.AddOutput( m_CondOutput, "Conditions" );
    m_OptimLayout.ForceNewLine();


    int halfw = ( m_OptimLayout.GetRemainX() ) / 2;

    m_OptimLayout.SetButtonWidth( halfw );

    m_OptimLayout.AddButton( m_SearchUWButton, "Search UW" );
    m_OptimLayout.AddButton( m_RefineUWButton, "Refine UW" );

    m_OptimLayout.ForceNewLine();

    m_OptimLayout.AddButton( m_OptimizeButton, "Fit" );
    m_OptimLayout.AddButton( m_UndoButton, "Undo" );

    m_OptimLayout.ForceNewLine();

    m_OptimLayout.AddButton( m_UpdateDistButton, "Update" );

    m_OptimLayout.SetFitWidthFlag( true );

    m_OptimLayout.SetButtonWidth( halfw / 2 );
    m_OptimLayout.AddOutput( m_DistOutput, "Distance", halfw );

    //===== Save/Load Tab =====//
    Fl_Group* saveLoad_group = AddSubGroup( saveLoad_tab, 5 );
    m_FitModelLayout.SetGroupAndScreen( saveLoad_group, this );

    m_FitModelLayout.AddDividerBox("Save Targets & Variables");
    m_FitModelLayout.AddYGap();

    m_FitModelLayout.SetFitWidthFlag( false );
    m_FitModelLayout.SetSameLineFlag( true );

    m_FitModelLayout.SetButtonWidth( 75 );
    m_FitModelLayout.SetInputWidth( m_FitModelLayout.GetRemainX() - m_FitModelLayout.GetButtonWidth() - 50 );
    m_FitModelLayout.AddOutput(m_SaveOutput, "File Name:");
    m_FitModelLayout.SetButtonWidth( 50 );
    m_FitModelLayout.AddButton(m_SaveSelect, "...");
    m_FitModelLayout.ForceNewLine();
    m_FitModelLayout.AddYGap();

    m_FitModelLayout.SetFitWidthFlag( true );
    m_FitModelLayout.SetSameLineFlag( false );

    m_FitModelLayout.AddButton(m_Save, "Save");
    m_FitModelLayout.AddYGap();

    m_FitModelLayout.AddDividerBox("Import Targets & Variables");
    m_FitModelLayout.AddYGap();

    m_FitModelLayout.SetFitWidthFlag( false );
    m_FitModelLayout.SetSameLineFlag( true );

    m_FitModelLayout.SetButtonWidth( 75 );
    m_FitModelLayout.AddOutput(m_LoadOutput, "File Name:");
    m_FitModelLayout.SetButtonWidth( 50 );
    m_FitModelLayout.AddButton(m_LoadSelect, "...");
    m_FitModelLayout.ForceNewLine();
    m_FitModelLayout.AddYGap();

    m_FitModelLayout.SetFitWidthFlag( true );
    m_FitModelLayout.SetSameLineFlag( false );

    m_FitModelLayout.AddButton(m_Load, "Import");

    // A taller window lengthens the lists and the variable sliders; the Save/Import tab stays as it is
    SetGrowWidget( m_VarBrowser );
    SetGrowWidget( m_ParmTreePicker.GetTree() );
    SetGrowWidget( m_FitScrollGroup );
    SetGrowWidget( saveLoad_group );
    KeepHeights( saveLoad_group );
}

FitModelScreen::~FitModelScreen()
{
}

bool FitModelScreen::Update()
{
    int i;
    int index;
    char str[256];

    TabScreen::Update();

    Vehicle * veh = VehicleMgr.GetVehicle();

    // Update the number of selected points.
    snprintf( str, sizeof( str ),  "%d", FitModelMgr.GetNumSelected() );
    m_NSelOutput.Update( str );

    m_TargetGeomPicker.Update();

    // The surface list belongs to whichever Geom is picked, and its length moves with the model,
    // so it is rebuilt here rather than once at construction.  An index left past the end -- a
    // symmetry turned off since it was chosen -- is brought back to the first surface.
    m_SurfChoice.ClearItems();

    Geom* target_geom = veh->FindGeom( m_TargetGeomPicker.GetGeomChoice() );
    if ( target_geom )
    {
        int nsurf = target_geom->GetNumTotalSurfs();

        for ( int isurf = 0; isurf < nsurf; isurf++ )
        {
            snprintf( str, sizeof( str ), "Surf_%d", isurf );
            m_SurfChoice.AddItem( str );
        }
        m_SurfChoice.UpdateItems();

        if ( veh->m_SurfIndx() < 0 || veh->m_SurfIndx() >= nsurf )
        {
            veh->m_SurfIndx = 0;
        }
        m_SurfChoice.SetVal( veh->m_SurfIndx() );

        m_SurfChoice.Activate();
    }
    else
    {
        m_SurfChoice.UpdateItems();
        m_SurfChoice.Deactivate();
    }

    m_UToggleGroup.Update( veh->m_UType.GetID() );
    m_USlider.Update( veh->m_UTargetPt.GetID() );

    m_WToggleGroup.Update( veh->m_WType.GetID() );
    m_WSlider.Update( veh->m_WTargetPt.GetID() );

    m_SelOneButton.Update( veh->m_SelectOneFlag.GetID() );
    m_SelBoxButton.Update( veh->m_SelectBoxFlag.GetID() );

    // Update Fixed target point browser
    int h_pos = m_TargetPtBrowser->hposition();
    int v_pos = m_TargetPtBrowser->vposition();
    m_TargetPtBrowser->clear();

    m_TargetPtBrowser->column_char( ':' );         // use : as the column character

    snprintf( str, sizeof( str ),  "@b@.GEOM:@b@c@.Surf:@b@c@.Dist:@b@c@.X:@b@c@.Y:@b@c@.Z:@b@c@.U:@b@c@.Type:@b@c@.W:@b@.Type" );
    m_TargetPtBrowser->add( str );

    int num_fix = FitModelMgr.GetNumTargetPt();
    for ( i = 0 ; i < num_fix ; i++ )
    {
        TargetPt* tpt = FitModelMgr.GetTargetPt( i );
        if( tpt )
        {
            Geom* g = veh->FindGeom( tpt->GetMatchGeom() );
            if( g )
            {
                string ut;
                string wt;

                if( tpt->GetUType() == vsp::FIT_MODEL_FIXED )
                {
                    ut = string( "fix" );
                }
                else
                {
                    ut = string( "free" );
                }

                if( tpt->GetWType() == vsp::FIT_MODEL_FIXED )
                {
                    wt = string( "fix" );
                }
                else
                {
                    wt = string( "free" );
                }

                // Distance gets %.3g rather than the fixed format the coordinates use.  A converged
                // fit leaves distances several orders of magnitude smaller than the model, and
                // %4.2f would show every one of them as 0.00.
                snprintf( str, sizeof( str ),  "%s:%d:%.3g:%4.2f:%4.2f:%4.2f:%4.2f:%s:%4.2f:%s", g->GetName().c_str(), tpt->GetSurfIndx(), tpt->GetDist(), tpt->GetPt().x(), tpt->GetPt().y(), tpt->GetPt().z(), tpt->GetUW().x(), ut.c_str(), tpt->GetUW().y(), wt.c_str() );
                m_TargetPtBrowser->add( str );
            }
        }
    }

    index = FitModelMgr.GetCurrTargetPtIndex();
    if ( index >= 0 && index < num_fix )
    {
        m_TargetPtBrowser->select( index + 2 );
    }

    m_TargetPtBrowser->hposition( h_pos );
    m_TargetPtBrowser->vposition( v_pos );

    snprintf( str, sizeof( str ),  "%d", num_fix );
    m_NTgtOutput.Update( str );

    // Check that all Parms exist.  Needed in case a Geom with DesVars is
    // deleted.
    FitModelMgr.CheckVars();

    // Re-sort DesVars.  Needed in case a Geom's name is changed.
    if ( !FitModelMgr.SortVars() )
    {
        RebuildAdjustTab();
    }

    //==== Update Parm Picker ====//
    m_ParmPicker.Update();

    //==== Update Parm Tree Picker ====//
    m_ParmTreePicker.Update( FitModelMgr.GetVarVec() );

    //==== Update Parm Browser ====//
    h_pos = m_VarBrowser->hposition();
    v_pos = m_VarBrowser->vposition();
    m_VarBrowser->clear();

    m_VarBrowser->column_char( ':' );         // use : as the column character

    snprintf( str, sizeof( str ),  "@b@.COMP_A:@b@.GROUP:@b@.PARM" );
    m_VarBrowser->add( str );

    int num_vars = FitModelMgr.GetNumVars();
    for ( i = 0 ; i < num_vars ; i++ )
    {
        string c_name, g_name, p_name;
        ParmMgr.GetNames( FitModelMgr.GetVar( i ), c_name, g_name, p_name );

        snprintf( str, sizeof( str ),  "%s:%s:%s", c_name.c_str(), g_name.c_str(), p_name.c_str() );
        m_VarBrowser->add( str );
    }

    index = FitModelMgr.GetCurrVarIndex();
    if ( index >= 0 && index < num_vars )
    {
        m_VarBrowser->select( index + 2 );
    }

    m_VarBrowser->hposition( h_pos );
    m_VarBrowser->vposition( v_pos );

    snprintf( str, sizeof( str ),  "%d", num_vars );
    m_NVarOutput.Update( str );

    // Parameter GUI got out of sync.  Probably from File->New or similar.
    if ( m_NVarLast != num_vars )
    {
        RebuildAdjustTab();
    }

    //==== Update Parm Adjust Tab ====//
    for ( i = 0 ; i < num_vars ; i++ )
    {
        m_ParmSliderVec[i].Update( FitModelMgr.GetVar( i ) );
    }

    FitModelMgr.UpdateNumOptVars();
    snprintf( str, sizeof( str ),  "%d", FitModelMgr.GetNumOptVars() );
    m_DOFOutput.Update( str );
    snprintf( str, sizeof( str ),  "%d", num_fix * 3 );
    m_CondOutput.Update( str );

    m_DistOutput.Update( std::to_string( static_cast<long double> (FitModelMgr.m_DistMetric) ) );

    // Nothing to put back until an operation has run, and a snapshot taken against a different set
    // of variables or target points cannot be put back at all.
    if ( FitModelMgr.CanUndo() )
    {
        m_UndoButton.Activate();
    }
    else
    {
        m_UndoButton.Deactivate();
    }

    //===== Save/Load =====//
    m_SaveOutput.Update( StringUtil::truncateFileName( FitModelMgr.GetSaveFitFileName(), 40 ) );
    m_LoadOutput.Update( StringUtil::truncateFileName( FitModelMgr.GetLoadFitFileName(), 40 ) );

    if ( m_SaveOutput.GetString() == "" )
    {
        m_Save.Deactivate();
    }
    else
    {
        m_Save.Activate();
    }
    if ( m_LoadOutput.GetString() == "" )
    {
        m_Load.Deactivate();
    }
    else
    {
        m_Load.Activate();
    }

    m_FLTK_Window->redraw();

    return false;
}

void FitModelScreen::RebuildAdjustTab()
{
    m_FitScrollGroup->clear();
    m_FitVarScrollLayout.SetGroup( m_FitScrollGroup );
    m_FitVarScrollLayout.InitWidthHeightVals();

    m_ParmSliderVec.clear();

    unsigned int num_vars = FitModelMgr.GetNumVars();
    m_ParmSliderVec.resize( num_vars );

    string lastContID;

    for ( int i = 0 ; i < num_vars ; i++ )
    {
        string pID = FitModelMgr.GetVar( i );

        Parm* p = ParmMgr.FindParm( pID );

        string contID = p->GetContainerID();

        if ( contID.compare( lastContID ) != 0 )
        {
            lastContID = contID;
            m_FitVarScrollLayout.AddDividerBox( ParmMgr.FindParmContainer( contID )->GetName() );
        }

        m_FitVarScrollLayout.AddSlider( m_ParmSliderVec[i], "AUTO_UPDATE", 10, "%7.3f" );
        m_ParmSliderVec[i].Update( pID );
    }

    m_NVarLast = num_vars;
}

void FitModelScreen::Show()
{
    Update();
    TabScreen::Show();
    FitModelMgr.SetGUIShown( true );
    m_ScreenMgr->SetUpdateFlag( true );
}

void FitModelScreen::Hide()
{
    VspScreen::Hide();
    FitModelMgr.SetGUIShown( false );
    m_ScreenMgr->SetUpdateFlag( true );
}

void FitModelScreen::CallBack( Fl_Widget* w )
{
    assert( m_ScreenMgr );
    Vehicle * veh = VehicleMgr.GetVehicle();

    if( Fl::event() == FL_PASTE || Fl::event() == FL_DND_RELEASE )
    {
        string ParmID( Fl::event_text() );
        FitModelMgr.AddVar( ParmID );
    }
    else if (  w == m_TargetPtBrowser )
    {
        int sel = m_TargetPtBrowser->value();
        FitModelMgr.SetCurrTargetPtIndex( sel - 2 );
        TargetPt* tpt = FitModelMgr.GetCurrTargetPt();

        if ( tpt )
        {
            veh->m_SurfIndx = tpt->GetSurfIndx();
            veh->m_UType = tpt->GetUType();
            veh->m_WType = tpt->GetWType();

            veh->m_UTargetPt = tpt->GetUW().x();
            veh->m_WTargetPt = tpt->GetUW().y();

            m_TargetGeomPicker.SetGeomChoice( tpt->GetMatchGeom() );
        }
        else
        {
            m_TargetGeomPicker.SetGeomChoice( string() );
        }
    }
    else if (  w == m_VarBrowser )
    {
        int sel = m_VarBrowser->value();
        FitModelMgr.SetCurrVarIndex( sel - 2 );

        m_ParmPicker.SetParmChoice( FitModelMgr.GetCurrVar() );
    }

    m_ScreenMgr->SetUpdateFlag( true );
}

void FitModelScreen::CloseCallBack( Fl_Widget* w )
{
    Hide();
}

void FitModelScreen::GuiDeviceCallBack( GuiDevice* device )
{
    assert( m_ScreenMgr );

    if ( device == &m_SelOneButton )
    {
        FitModelMgr.SetSelectOne();
    }
    else if ( device == &m_SelBoxButton )
    {
        FitModelMgr.SetSelectBox();
    }
    else if ( device == &m_SelAllButton )
    {
        FitModelMgr.SelectAllShown();
    }
    else if ( device == &m_SelNoneButton )
    {
        FitModelMgr.SelectNone();
    }
    else if ( device == &m_SelInvButton )
    {
        FitModelMgr.SelectInv();
    }
    else if ( device == &m_HideSelButton )
    {
        FitModelMgr.HideSelection();
    }
    else if ( device == &m_HideUnselButton )
    {
        FitModelMgr.HideUnselected();
    }
    else if ( device == &m_HideAllButton )
    {
        FitModelMgr.HideAll();
    }
    else if ( device == &m_HideNoneButton )
    {
        FitModelMgr.ShowAll();
    }
    else if ( device == &m_HideInvButton )
    {
        FitModelMgr.HideInv();
    }
    else if ( device == &m_AddTargetPtButton )
    {
        FitModelMgr.AddSelectedPts( m_TargetGeomPicker.GetGeomChoice() );
        FitModelMgr.UpdateDist();
    }
    else if ( device == &m_DelTargetPtButton )
    {
        FitModelMgr.DelCurrTargetPt( );
        FitModelMgr.UpdateDist();
    }
    else if ( device == &m_ClearTargetPtButton )
    {
        FitModelMgr.DelAllTargetPts( );
        FitModelMgr.UpdateDist();
    }
    else if ( device == &m_SortTargetPtButton )
    {
        // Measures the distances itself, so there is no UpdateDist call to pair with this one.
        FitModelMgr.SortTargetPtsByDist();
    }
    else if ( device == &m_MoveTargetPtTopButton )
    {
        FitModelMgr.MoveCurrTargetPt( vsp::REORDER_MOVE_TOP );
    }
    else if ( device == &m_MoveTargetPtUpButton )
    {
        FitModelMgr.MoveCurrTargetPt( vsp::REORDER_MOVE_UP );
    }
    else if ( device == &m_MoveTargetPtDownButton )
    {
        FitModelMgr.MoveCurrTargetPt( vsp::REORDER_MOVE_DOWN );
    }
    else if ( device == &m_MoveTargetPtBotButton )
    {
        FitModelMgr.MoveCurrTargetPt( vsp::REORDER_MOVE_BOTTOM );
    }
    else if ( device == &m_AddVarButton )
    {
        FitModelMgr.AddCurrVar( );
        RebuildAdjustTab();
    }
    else if ( device == &m_DelVarButton )
    {
        FitModelMgr.DelCurrVar( );
        RebuildAdjustTab();
    }
    else if ( device == &m_ClearVarButton || device == &m_ClearVarButton2 )
    {
        FitModelMgr.DelAllVars( );
        RebuildAdjustTab();
    }
    else if ( device == &m_SurfChoice )
    {
        VehicleMgr.GetVehicle()->m_SurfIndx = m_SurfChoice.GetVal();
    }
    else if ( device == &m_ParmPicker )
    {
        FitModelMgr.SetWorkingParmID( m_ParmPicker.GetParmChoice() );
        FitModelMgr.SetCurrVarIndex( -1 );
    }
    else if ( device == &m_SearchUWButton )
    {
        FitModelMgr.SearchTargetUW();
        FitModelMgr.UpdateDist();
    }
    else if ( device == &m_RefineUWButton )
    {
        FitModelMgr.RefineTargetUW();
        FitModelMgr.UpdateDist();
    }
    else if ( device == &m_UpdateDistButton )
    {
        FitModelMgr.UpdateDist();
    }
    else if ( device == &m_UndoButton )
    {
        FitModelMgr.Undo();
    }
    else if ( device == &m_OptimizeButton )
    {
        m_OptimizeButton.SetColor( FL_RED );
        Fl::check();

        int info = FitModelMgr.Optimize();

        m_OptimizeButton.SetColor( FL_BACKGROUND_COLOR );
        Fl::check();

        if( info == 0 )
        {
            m_ScreenMgr->Alert( "Invalid inputs to least squares optimizer.\n"
                "Variables may not be independent, or may not change metric.");
        }
        FitModelMgr.UpdateDist();
    }
    else if ( device == &m_ParmTreePicker )
    {
        int eventtype = m_ParmTreePicker.GetEventType();
        if ( eventtype == ParmTreePicker::SELECT )
        {
            string ParmID  = m_ParmTreePicker.GetEventParm();
            FitModelMgr.AddVar( ParmID );
        }
        else if ( eventtype == ParmTreePicker::UNSELECT )
        {
            string ParmID  = m_ParmTreePicker.GetEventParm();
            FitModelMgr.DelVar( ParmID );
        }
    }
    else if ( device == &m_SaveSelect )
    {
        string newfile = m_ScreenMgr->FileChooser( "Create or Select .fit file.", "*.fit", vsp::SAVE );
        if ( newfile.compare( "" ) != 0 )
        {
            FitModelMgr.SetSaveFitFileName( newfile );
        }
    }
    else if ( device == &m_LoadSelect )
    {
        string newfile = m_ScreenMgr->FileChooser( "Select .fit file.", "*.fit" );
        if ( newfile.compare( "" ) != 0 )
        {
            FitModelMgr.SetLoadFitFileName( newfile );
        }
    }
    else if ( device == &m_Save )
    {
        FitModelMgr.Save();
    }
    else if ( device == &m_Load )
    {
        FitModelMgr.Load();
    }

    m_ScreenMgr->SetUpdateFlag( true );
}

bool FitModelScreen::IsVisible()
{
    return IsShown();
}

void FitModelScreen::LoadDrawObjs( vector< DrawObj* > & draw_obj_vec )
{
    // GUI not visible.
    if ( !IsVisible() )
    {
        return;
    }

    FitModelMgr.LoadDrawObjs( draw_obj_vec );

    m_TargetUWPntDrawObj.m_PntVec.clear();

    m_TargetUWPntDrawObj.m_GeomID = "IDFORTARGETUWPNTDO";
    m_TargetUWPntDrawObj.m_Type = DrawObj::VSP_POINTS;
    m_TargetUWPntDrawObj.m_PointSize = 10.0;
    m_TargetUWPntDrawObj.m_PointColor = vec3d( 0.0, 0.8, 0.0 );
    m_TargetUWPntDrawObj.m_GeomChanged = true;

    Vehicle* veh = VehicleMgr.GetVehicle();
    Geom* target_geom = veh->FindGeom( m_TargetGeomPicker.GetGeomChoice() );

    // The surface count moves with the model, so an index that was in range when it was picked can
    // fall out of it while the Geom is still the one chosen.
    if ( target_geom && veh->m_SurfIndx() >= 0 && veh->m_SurfIndx() < target_geom->GetNumTotalSurfs() )
    {
        const VspSurf* s = target_geom->GetSurfPtr( veh->m_SurfIndx() );
        if ( s )
        {
            m_TargetUWPntDrawObj.m_PntVec.push_back( s->CompPnt01( veh->m_UTargetPt(), veh->m_WTargetPt() ) );
        }
    }

    // Pushed even when nothing was found to draw, so that picking a Geom without a surface clears
    // the point left from the one before it.
    draw_obj_vec.push_back( &m_TargetUWPntDrawObj );
}
