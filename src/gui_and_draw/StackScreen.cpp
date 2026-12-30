//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//
//
//////////////////////////////////////////////////////////////////////

#include "StackScreen.h"
#include "ScreenMgr.h"
#include "StackGeom.h"
#include "Geom.h"
#include "APIDefines.h"
#include "Parm.h"
#include "XSec.h"
#include "XSecCurve.h"
#include "XSecSurf.h"
#include <cassert>
#include <string>

using namespace vsp;

//==== Constructor ====//
StackScreen::StackScreen( ScreenMgr* mgr ) : ChevronScreen( mgr, 510, 800, "Stack", "FuselageStack.html" )
{
    m_CurrDisplayGroup = nullptr;

    Fl_Group* design_tab = AddTab( "Design", 4 );

    Fl_Group* design_group = AddSubGroup( design_tab, 5 );

    m_DesignLayout.SetGroupAndScreen( design_group, this );
    m_DesignLayout.AddDividerBox( "Design" );

    m_StackPresetChoice.AddItem( "Default", STACK_PRESET_DEFAULT );
    m_StackPresetChoice.AddItem( "Cylinder with EndPoints", STACK_PRESET_CYLINDER_ENDPTS );
    m_StackPresetChoice.AddItem( "Cylinder with EndCaps", STACK_PRESET_CYLINDER_ENDCAPS );
    m_StackPresetChoice.AddItem( "Nacelle Flowthrough Outlet Origin", STACK_PRESET_FLOWTHRU_OUTLIP_ORIG );
    m_StackPresetChoice.AddItem( "Nacelle Flowthrough Inlet Origin", STACK_PRESET_FLOWTHRU_INLIP_ORIG );
    m_StackPresetChoice.AddItem( "Nacelle Flowthrough Mid Origin", STACK_PRESET_FLOWTHRU_MID_ORIG );
    m_StackPresetChoice.AddItem( "Nacelle Inlet + Outlet to Face", STACK_PRESET_BOTHFACEFACE );
    m_StackPresetChoice.AddItem( "Nacelle Inlet Lip + Outlet Face", STACK_PRESET_BOTHLIPFACE );
    m_StackPresetChoice.AddItem( "Nacelle Inlet Face + Outlet Lip", STACK_PRESET_BOTHFACELIP );
    m_StackPresetChoice.AddItem( "Nacelle Inlet + Outlet to Lip", STACK_PRESET_BOTHLIPLIP );
    m_StackPresetChoice.AddItem( "Nacelle Outlet to Face", STACK_PRESET_OUTFACE );
    m_StackPresetChoice.AddItem( "Nacelle Outlet to Lip", STACK_PRESET_OUTLIP );
    m_StackPresetChoice.AddItem( "Nacelle Inlet to Face", STACK_PRESET_INFACE );
    m_StackPresetChoice.AddItem( "Nacelle Inlet to Lip", STACK_PRESET_INLIP );
    m_StackPresetChoice.AddItem( "Nacelle Flowpath Inlet + Outlet", STACK_PRESET_FLOWPATH_BOTH );
    m_StackPresetChoice.AddItem( "Nacelle Flowpath Inlet", STACK_PRESET_FLOWPATH_IN );
    m_StackPresetChoice.AddItem( "Nacelle Flowpath Outlet", STACK_PRESET_FLOWPATH_OUT );

    int std_btn = m_DesignLayout.GetButtonWidth();
    int std_slider = m_DesignLayout.GetSliderWidth();
    m_DesignLayout.SetFitWidthFlag( false );
    m_DesignLayout.SetSameLineFlag( true );
    m_DesignLayout.SetSliderWidth( 250 );
    m_DesignLayout.AddChoice( m_StackPresetChoice, "Stack Preset: " );
    m_DesignLayout.SetButtonWidth( m_DesignLayout.GetRemainX() );
    m_DesignLayout.AddButton( m_InitStackPreset, "Set" );

    m_DesignLayout.ForceNewLine();
    m_DesignLayout.SetButtonWidth( std_btn );
    m_DesignLayout.SetSliderWidth( std_slider );
    m_DesignLayout.SetFitWidthFlag( true );
    m_DesignLayout.SetSameLineFlag( false );

    m_DesignLayout.AddYGap();
    m_DesignLayout.AddDividerBox( "Design Policy" );
    m_DesignPolicyChoice.AddItem( "FREE", vsp::STACK_FREE );
    m_DesignPolicyChoice.AddItem( "LOOP", vsp::STACK_LOOP );
    m_DesignLayout.AddChoice( m_DesignPolicyChoice, "XSec Order: " );

    m_DesignLayout.AddYGap();
    m_DesignLayout.AddDividerBox( "Tip Treatment" );

    int cap_button_w = m_DesignLayout.GetButtonWidth();

    m_DesignLayout.SetFitWidthFlag( false );
    m_DesignLayout.SetSameLineFlag( true );
    m_DesignLayout.AddLabel( "Nose at Origin:", m_DesignLayout.GetChoiceButtonWidth() );
    m_DesignLayout.SetButtonWidth( m_DesignLayout.GetRemainX() / 3 );
    m_DesignLayout.AddButton( m_NoseOriginXToggle, "X" );
    m_DesignLayout.AddButton( m_NoseOriginYToggle, "Y" );
    m_DesignLayout.AddButton( m_NoseOriginZToggle, "Z" );
    m_DesignLayout.ForceNewLine();

    m_DesignLayout.SetFitWidthFlag( true );
    m_DesignLayout.SetSameLineFlag( false );

    m_DesignLayout.AddYGap();

    m_NoseCapGUI.Build( m_DesignLayout, this, "Nose Cap Type" );

    m_DesignLayout.AddYGap();

    m_TailCapGUI.Build( m_DesignLayout, this, "Tail Cap Type" );

    m_DesignLayout.AddYGap();

    m_DesignLayout.AddSlider( m_CapTessSlider, "Cap Tess", 10, "%3.0f" );

    m_DesignLayout.SetButtonWidth( cap_button_w );

    BuildEngineGUI( m_DesignLayout );

    // Xsec layout after index selector has been defined in base class
    m_XSecLayout.SetFitWidthFlag( false );
    m_XSecLayout.SetSameLineFlag( true );
    m_XSecLayout.SetButtonWidth( ( m_XSecLayout.GetRemainX() - 30 ) / 4 );
    m_XSecLayout.AddButton( m_InsertXSec, "Insert" );
    m_XSecLayout.AddX( 10 );
    m_XSecLayout.AddButton( m_CutXSec, "Cut" );
    m_XSecLayout.AddX( 10 );
    m_XSecLayout.AddButton( m_CopyXSec, "Copy" );
    m_XSecLayout.AddX( 10 );
    m_XSecLayout.AddButton( m_PasteXSec, "Paste" );
    m_XSecLayout.ForceNewLine();

    m_XSecLayout.SetFitWidthFlag( true );
    m_XSecLayout.SetSameLineFlag( false );

    m_XSecLayout.AddYGap();
    m_XSecLayout.InitWidthHeightVals();
    int bw = m_XSecLayout.GetButtonWidth() + 5;
    m_XSecLayout.SetButtonWidth( bw );

    m_XSecLayout.AddSlider( m_SectUTessSlider, "Num U", 20, " %5.0f" );
    m_XSecLayout.SetFitWidthFlag( true );
    m_XSecLayout.SetSameLineFlag( true );
    m_XSecLayout.AddSlider( m_FwdClusterSlider, "Fwd. Cluster", 1, "%6.5f", m_XSecLayout.GetW() * 0.5 );
    m_XSecLayout.AddSlider( m_AftClusterSlider, "Aft Cluster", 1, "%6.5f" );
    m_XSecLayout.ForceNewLine();
    m_XSecLayout.AddYGap();

    m_XSecLayout.SetFitWidthFlag( false );
    m_XSecLayout.SetSameLineFlag( true );
    m_XSecLayout.AddLabel( "Coord System:", m_XSecLayout.GetW() - 2 * m_XSecLayout.GetInputWidth() );
    m_XSecLayout.SetButtonWidth( m_XSecLayout.GetInputWidth() );
    m_XSecLayout.AddButton( m_XSecRelativeToggle, "Rel" );
    m_XSecLayout.AddButton( m_XSecAbsoluteToggle, "Abs" );
    m_XSecLayout.ForceNewLine();

    m_XSecAbsRelToggle.Init( this );
    m_XSecAbsRelToggle.AddButton( m_XSecAbsoluteToggle.GetFlButton() );
    m_XSecAbsRelToggle.AddButton( m_XSecRelativeToggle.GetFlButton() );

    m_XSecLayout.SetFitWidthFlag( true );
    m_XSecLayout.SetSameLineFlag( false );
    m_XSecLayout.SetButtonWidth( bw );
    m_XSecLayout.AddSlider( m_XSecXDeltaSlider, "Delta X", 10.0, "%6.5f" );
    m_XSecLayout.AddSlider( m_XSecYDeltaSlider, "Delta Y", 10.0, "%6.5f" );
    m_XSecLayout.AddSlider( m_XSecZDeltaSlider, "Delta Z", 10.0, "%6.5f" );
    m_XSecLayout.AddYGap();


    m_XSecLayout.AddSlider( m_XSecXRotSlider, "Rot X", 90.0, "%6.5f" );
    m_XSecLayout.AddSlider( m_XSecYRotSlider, "Rot Y", 90.0, "%6.5f" );
    m_XSecLayout.AddSlider( m_XSecZRotSlider, "Rot Z", 90.0, "%6.5f" );

    m_XSecLayout.AddSlider( m_XSecSpinSlider, "Spin",  2.0, "%6.5f" );

    m_XSecLayout.SetFitWidthFlag( true );
    m_XSecLayout.SetSameLineFlag( true );
    m_XSecLayout.AddSlider( m_HAlignSlider, "H Align",  2.0, "%6.5f", m_XSecLayout.GetW() * 0.5 );
    m_XSecLayout.AddSlider( m_VAlignSlider, "V Align",  2.0, "%6.5f" );
    m_XSecLayout.ForceNewLine();
    m_XSecLayout.AddYGap();

    m_XSecCurveCopyPasteActive = true;
    AddXSecLayout();

}

//==== Show Pod Screen ====//
StackScreen::~StackScreen()
{
}

//==== Show Pod Screen ====//
void StackScreen::Show()
{
    if ( Update() )
    {
        ChevronScreen::Show();
    }
}

//==== Update Pod Screen ====//
bool StackScreen::Update()
{
    assert( m_ScreenMgr );

    Geom* geom_ptr = m_ScreenMgr->GetCurrGeom();
    if ( !geom_ptr || geom_ptr->GetType().m_Type != STACK_GEOM_TYPE )
    {
        Hide();
        return false;
    }

    ChevronScreen::Update();
    m_NumUSlider.Deactivate();

    StackGeom* stackgeom_ptr = dynamic_cast< StackGeom* >( geom_ptr );
    assert( stackgeom_ptr );

    m_DesignPolicyChoice.Update( stackgeom_ptr->m_OrderPolicy.GetID() );

    m_CapTessSlider.Update( stackgeom_ptr->m_CapUMinTess.GetID() );

    m_NoseOriginXToggle.Update( stackgeom_ptr->m_NoseOriginXFlag.GetID() );
    m_NoseOriginYToggle.Update( stackgeom_ptr->m_NoseOriginYFlag.GetID() );
    m_NoseOriginZToggle.Update( stackgeom_ptr->m_NoseOriginZFlag.GetID() );

    m_NoseCapGUI.Update( stackgeom_ptr, false );
    m_TailCapGUI.Update( stackgeom_ptr, true );

    //==== XSec Index Display ===//
    int xsid = stackgeom_ptr->m_ActiveXSec();
    m_XSecIndexSelector.Update( stackgeom_ptr->m_ActiveXSec.GetID() );

    StackXSec* xs = ( StackXSec* ) stackgeom_ptr->GetXSec( xsid );
    if ( xs )
    {
        bool firstxs = xsid == 0;
        bool lastxs = xsid == ( stackgeom_ptr->GetXSecSurf( 0 )->NumXSec() - 1 );
        bool nextlastxs = xsid == ( stackgeom_ptr->GetXSecSurf( 0 )->NumXSec() - 2 );

        m_SectUTessSlider.Update( xs->m_SectTessU.GetID() );
        m_FwdClusterSlider.Update( xs->m_FwdCluster.GetID() );
        m_AftClusterSlider.Update( xs->m_AftCluster.GetID() );

        // Activate these before Updating Rel/Abs (which also deactivates).
        m_XSecAbsRelToggle.Activate();
        m_SectUTessSlider.Activate();
        m_FwdClusterSlider.Activate();
        m_AftClusterSlider.Activate();
        m_XSecXDeltaSlider.Activate();
        m_XSecYDeltaSlider.Activate();
        m_XSecZDeltaSlider.Activate();
        m_XSecXRotSlider.Activate();
        m_XSecYRotSlider.Activate();
        m_XSecZRotSlider.Activate();
        m_XSecSpinSlider.Activate();
        m_VAlignSlider.Activate();
        m_HAlignSlider.Activate();

        m_XSecAbsRelToggle.Update( xs->m_XSAbsRelFlag.GetID() );
        if ( xs->m_XSAbsRelFlag() ==  vsp::REL )
        {
            m_XSecXDeltaSlider.Update( 1, xs->m_XDelta.GetID(), xs->m_XAbs.GetID() );
            m_XSecYDeltaSlider.Update( 1, xs->m_YDelta.GetID(), xs->m_YAbs.GetID() );
            m_XSecZDeltaSlider.Update( 1, xs->m_ZDelta.GetID(), xs->m_ZAbs.GetID() );
            m_XSecXRotSlider.Update( 1, xs->m_XRotate.GetID(), xs->m_XRotateAbs.GetID() );
            m_XSecYRotSlider.Update( 1, xs->m_YRotate.GetID(), xs->m_YRotateAbs.GetID() );
            m_XSecZRotSlider.Update( 1, xs->m_ZRotate.GetID(), xs->m_ZRotateAbs.GetID() );
        }
        else
        {
            m_XSecXDeltaSlider.Update( 2, xs->m_XDelta.GetID(), xs->m_XAbs.GetID() );
            m_XSecYDeltaSlider.Update( 2, xs->m_YDelta.GetID(), xs->m_YAbs.GetID() );
            m_XSecZDeltaSlider.Update( 2, xs->m_ZDelta.GetID(), xs->m_ZAbs.GetID() );
            m_XSecXRotSlider.Update( 2, xs->m_XRotate.GetID(), xs->m_XRotateAbs.GetID() );
            m_XSecYRotSlider.Update( 2, xs->m_YRotate.GetID(), xs->m_YRotateAbs.GetID() );
            m_XSecZRotSlider.Update( 2, xs->m_ZRotate.GetID(), xs->m_ZRotateAbs.GetID() );
        }

        m_XSecSpinSlider.Update( xs->m_Spin.GetID() );
        m_VAlignSlider.Update( xs->m_VAlign.GetID() );
        m_HAlignSlider.Update( xs->m_HAlign.GetID() );

        if ( firstxs )
        {
            m_SectUTessSlider.Deactivate();
            m_FwdClusterSlider.Deactivate();
            m_AftClusterSlider.Deactivate();
        }

        if ( lastxs && stackgeom_ptr->m_OrderPolicy() == STACK_LOOP)
        {
            m_XSecAbsRelToggle.Deactivate();
            m_XSecXDeltaSlider.Deactivate();
            m_XSecYDeltaSlider.Deactivate();
            m_XSecZDeltaSlider.Deactivate();
            m_XSecXRotSlider.Deactivate();
            m_XSecYRotSlider.Deactivate();
            m_XSecZRotSlider.Deactivate();
            m_XSecSpinSlider.Deactivate();
            m_VAlignSlider.Deactivate();
            m_HAlignSlider.Deactivate();
        }

        XSecCurve* xsc = xs->GetXSecCurve();
        if ( xsc )
        {
            // Special considerations for loop policy
            if ( lastxs && stackgeom_ptr->m_OrderPolicy() == STACK_LOOP )
            {
                m_XSecTypeChoice.Deactivate();
                m_ShowXSecButton.Deactivate();
                m_ConvertCEDITButton.Deactivate();
            }
            else
            {
                m_XSecTypeChoice.Activate();
                m_ShowXSecButton.Activate();
                m_ConvertCEDITButton.Activate();
            }

            if ( lastxs && stackgeom_ptr->m_OrderPolicy() == STACK_LOOP )
            {
                DisplayGroup ( nullptr);
            }

        }
    }
    return true;
}

void StackScreen::GuiDeviceCallBack( GuiDevice* gui_device )
{
    //==== Find Fuselage Ptr ====//
    Geom* geom_ptr = m_ScreenMgr->GetCurrGeom();
    if ( !geom_ptr || geom_ptr->GetType().m_Type != STACK_GEOM_TYPE )
    {
        return;
    }
    StackGeom* stackgeom_ptr = dynamic_cast< StackGeom* >( geom_ptr );
    assert( stackgeom_ptr );

    if ( gui_device == &m_CutXSec )
    {
        stackgeom_ptr->CutActiveXSec();
    }
    else if ( gui_device == &m_CopyXSec   )
    {
        stackgeom_ptr->CopyActiveXSec();
    }
    else if ( gui_device == &m_PasteXSec  )
    {
        stackgeom_ptr->PasteActiveXSec();
    }
    else if ( gui_device == &m_InsertXSec  )
    {
        stackgeom_ptr->InsertActiveXSec();
    }
    else if ( gui_device == &m_InitStackPreset )
    {
        switch( fl_choice( "Clear all XSECs and init to preset?", "Cancel", "Ok", 0 ) )
        {
            case(0):
                break;
            case(1):
                stackgeom_ptr->InitParms( m_StackPresetChoice.GetVal() );
                break;
        }
    }

    ChevronScreen::GuiDeviceCallBack( gui_device );
}

//==== Fltk  Callbacks ====//
void StackScreen::CallBack( Fl_Widget *w )
{
    ChevronScreen::CallBack( w );
}

