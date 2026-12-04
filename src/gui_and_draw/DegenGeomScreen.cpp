//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//
//
//////////////////////////////////////////////////////////////////////

#include "DegenGeomScreen.h"
#include "StringUtil.h"
#include "MeshGeom.h"
#include "MeshTagBuilder.h"
#include "ModeMgr.h"
#include "Geom.h"
#include "Vehicle.h"
#include "APIDefines.h"
#include "Parm.h"
#include "TMesh.h"
#include <cassert>

DegenGeomScreen::DegenGeomScreen( ScreenMgr* mgr ) : BasicScreen( mgr, 375, 405 + 60, "Degen Geom - Compute Models, File IO" )
{
    m_FLTK_Window->callback( staticCloseCB, this );
    m_MainLayout.SetGroupAndScreen( m_FLTK_Window, this );

    m_MainLayout.ForceNewLine();
    m_MainLayout.AddY(7);
    m_MainLayout.AddX(5);

    m_MainLayout.AddSubGroupLayout( m_BorderLayout, m_MainLayout.GetRemainX() - 5.0,
                                    m_MainLayout.GetRemainY() - 5.0);

    m_BorderLayout.AddDividerBox("File Export");
    m_BorderLayout.AddYGap();

    m_BorderLayout.SetFitWidthFlag( false );
    m_BorderLayout.SetSameLineFlag( true );

    m_BorderLayout.SetButtonWidth(50);
    m_BorderLayout.SetInputWidth(265);

    m_BorderLayout.AddButton(m_CsvToggle, ".csv");
    m_BorderLayout.AddOutput(m_CsvOutput);
    m_BorderLayout.AddButton(m_CsvSelect, "...");
    m_BorderLayout.ForceNewLine();
    m_BorderLayout.AddYGap();

    m_BorderLayout.AddButton(m_MToggle, ".m");
    m_BorderLayout.AddOutput(m_MOutput);
    m_BorderLayout.AddButton(m_MSelect, "...");
    m_BorderLayout.ForceNewLine();
    m_BorderLayout.AddYGap();

    m_BorderLayout.SetFitWidthFlag( true );
    m_BorderLayout.SetSameLineFlag( false );

    m_TextDisplay = m_BorderLayout.AddFlTextDisplay( 235 );
    m_TextDisplay->color( 23 );
    m_TextDisplay->textcolor( 32 );
    m_TextDisplay->textfont( 4 );
    m_TextDisplay->textsize( 12 );
    m_TextBuffer = new Fl_Text_Buffer;
    m_TextDisplay->buffer( m_TextBuffer );
    m_BorderLayout.AddYGap();

    int bw = 100;
    m_BorderLayout.SetButtonWidth( bw );

    m_BorderLayout.SetSameLineFlag( true );
    m_BorderLayout.SetChoiceButtonWidth( 0 );
    m_BorderLayout.SetFitWidthFlag( false );
    m_BorderLayout.AddButton( m_SetToggle, "Set:" );
    m_BorderLayout.SetFitWidthFlag( true );
    m_BorderLayout.AddChoice(m_UseSet, "", bw);
    m_BorderLayout.ForceNewLine();

    m_BorderLayout.SetSameLineFlag( true );
    m_BorderLayout.SetChoiceButtonWidth( 0 );
    m_BorderLayout.SetFitWidthFlag( false );
    m_BorderLayout.AddButton( m_ModeToggle, "Mode:" );
    m_BorderLayout.SetFitWidthFlag( true );
    m_BorderLayout.AddChoice(m_ModeChoice, "", bw );
    m_BorderLayout.ForceNewLine();

    m_ModeSetToggleGroup.Init( this );
    m_ModeSetToggleGroup.AddButton( m_SetToggle.GetFlButton() );
    m_ModeSetToggleGroup.AddButton( m_ModeToggle.GetFlButton() );

    m_BorderLayout.SetFitWidthFlag( true );
    m_BorderLayout.SetSameLineFlag( false );

    m_BorderLayout.SetButtonWidth(m_BorderLayout.GetW() * 0.5 );
    m_BorderLayout.AddButton(m_Execute, "Execute");

    m_BorderLayout.AddYGap();

    m_BorderLayout.SetFitWidthFlag( false );
    m_BorderLayout.SetSameLineFlag( true );

    m_BorderLayout.SetButtonWidth( m_BorderLayout.GetW() * 0.5 );

    m_BorderLayout.AddButton( m_MakeDegenMeshGeom, "Make Mesh" );

    m_BorderLayout.SetChoiceButtonWidth( m_BorderLayout.GetW() * 0.25 );

    m_BorderLayout.SetFitWidthFlag( true );
    m_BorderLayout.AddChoice( m_MeshTypeChoice, "Type", m_BorderLayout.GetW() * 0.5 );

    m_MeshTypeChoice.AddItem( "Triangle", vsp::TRI_MESH_TYPE );
    m_MeshTypeChoice.AddItem( "N-Gon", vsp::NGON_MESH_TYPE );
    m_MeshTypeChoice.UpdateItems();

    m_SelectedSetIndex = DEFAULT_SET;
}

DegenGeomScreen::~DegenGeomScreen()
{
    m_TextDisplay->buffer( nullptr );
    delete m_TextBuffer;
}

void DegenGeomScreen::Show()
{
    m_ScreenMgr->SetUpdateFlag( true );
    BasicScreen::Show();
}

void DegenGeomScreen::Hide()
{
    VspScreen::Hide();
    m_ScreenMgr->SetUpdateFlag( true );
}

bool DegenGeomScreen::Update()
{
    Vehicle* vehiclePtr = m_ScreenMgr->GetVehiclePtr();

    BasicScreen::Update();

    m_ScreenMgr->LoadSetChoice( {&m_UseSet}, vector < int >( { m_SelectedSetIndex } ) );

    m_ScreenMgr->LoadModeChoice( m_ModeChoice, m_ModeIDs, vehiclePtr->m_DegenGeomModeID );

    m_ModeSetToggleGroup.Update( vehiclePtr->m_UseModeDegenGeomFlag.GetID() );

    if ( ModeMgr.GetNumModes() == 0 )
    {
        if ( vehiclePtr->m_UseModeDegenGeomFlag() )
        {
            vehiclePtr->m_UseModeDegenGeomFlag.Set( false );
            m_ScreenMgr->SetUpdateFlag( true );
        }
        m_ModeToggle.Deactivate();
    }
    else
    {
        m_ModeToggle.Activate();
    }

    if ( vehiclePtr->m_UseModeDegenGeomFlag() )
    {
        m_ModeChoice.Activate();
        m_UseSet.Deactivate();

        // An unset or deleted mode falls back to the first, as the choice shows
        if ( !ModeMgr.GetMode( vehiclePtr->m_DegenGeomModeID ) && !m_ModeIDs.empty() )
        {
            vehiclePtr->m_DegenGeomModeID = m_ModeIDs[0];
        }

        Mode *m = ModeMgr.GetMode( vehiclePtr->m_DegenGeomModeID );
        if ( m )
        {
            if ( m_SelectedSetIndex != m->m_NormalSet() )
            {
                m_SelectedSetIndex = m->m_NormalSet();
                m_ScreenMgr->SetUpdateFlag( true );
            }
        }
    }
    else
    {
        m_ModeChoice.Deactivate();
        m_UseSet.Activate();
    }

    //===== Update File Toggle Buttons =====//
    m_CsvToggle.Update( vehiclePtr->m_exportDegenGeomCsvFile.GetID() );
    m_MToggle.Update( vehiclePtr->m_exportDegenGeomMFile.GetID() );

    //===== Update File Output Text =====//
    string csvName = vehiclePtr->getExportFileName( vsp::DEGEN_GEOM_CSV_TYPE );
    string mName = vehiclePtr->getExportFileName( vsp::DEGEN_GEOM_M_TYPE );
    m_CsvOutput.Update( StringUtil::truncateFileName( csvName, 40 ).c_str() );
    m_MOutput.Update( StringUtil::truncateFileName( mName, 40 ).c_str() );

    m_MeshTypeChoice.Update( vehiclePtr->m_DegenGeomMeshType.GetID() );

    m_FLTK_Window->redraw();
    return false;
}

// Callback for Link Browser
void DegenGeomScreen::CallBack( Fl_Widget* w )
{
    assert( m_ScreenMgr );

    m_ScreenMgr->SetUpdateFlag( true );
}

void DegenGeomScreen::CloseCallBack( Fl_Widget *w )
{
    Hide();
}

// Callback for all other GUI Devices
void DegenGeomScreen::GuiDeviceCallBack( GuiDevice* device )
{
    Vehicle* vehiclePtr = m_ScreenMgr->GetVehiclePtr();

    assert( m_ScreenMgr );

    if ( device == &m_CsvSelect )
    {
        vehiclePtr->setExportFileName( vsp::DEGEN_GEOM_CSV_TYPE, m_ScreenMgr->FileChooser( "Select degen geom CSV output file.", "*.csv", vsp::SAVE ) );
    }
    else if ( device == &m_MSelect )
    {
        vehiclePtr->setExportFileName( vsp::DEGEN_GEOM_M_TYPE, m_ScreenMgr->FileChooser( "Select degen geom Matlab output file.", "*.m", vsp::SAVE ) );
    }
    else if ( device == &m_UseSet )
    {
        m_SelectedSetIndex = m_UseSet.GetVal();
    }
    else if ( device == &m_ModeChoice )
    {
        int indx = m_ModeChoice.GetVal();
        if ( indx >= 0 && indx < ( int )m_ModeIDs.size() )
        {
            vehiclePtr->m_DegenGeomModeID = m_ModeIDs[ indx ];
        }
        else
        {
            vehiclePtr->m_DegenGeomModeID = "";
        }
    }
    else if ( device == &m_Execute )
    {
        m_TextDisplay->buffer()->text("");
        m_TextDisplay->buffer()->append("Computing degenerate geometry...\n");
        Fl::flush();

        bool useMode = vehiclePtr->m_UseModeDegenGeomFlag();
        string modeID = vehiclePtr->m_DegenGeomModeID;

        vehiclePtr->CreateDegenGeom( m_SelectedSetIndex, useMode, modeID );
        m_TextDisplay->buffer()->append("Done!\n");

        if ( vehiclePtr->getExportDegenGeomCsvFile() || vehiclePtr->getExportDegenGeomMFile() )
        {
            m_TextDisplay->buffer()->append("--------------------------------\n");
            m_TextDisplay->buffer()->append("\nWriting output...\n");
            Fl::flush();

            m_TextDisplay->buffer()->append( vehiclePtr->WriteDegenGeomFile().c_str() );
        }
    }
    else if ( device == & m_MakeDegenMeshGeom )
    {
        int set = m_SelectedSetIndex;

        if ( vehiclePtr->m_UseModeDegenGeomFlag() )
        {
            Mode *m = ModeMgr.GetMode( vehiclePtr->m_DegenGeomModeID );
            if ( m )
            {
                m->ApplySettings();
                set = m->m_NormalSet();
            }
        }

        string id = vehiclePtr->AddMeshGeom( vsp::SET_NONE, set );

        if ( id.compare( "NONE" ) != 0 )
        {
            Geom* geom_ptr = vehiclePtr->FindGeom( id );
            if ( geom_ptr )
            {
                MeshGeom* mg = dynamic_cast<MeshGeom*>( geom_ptr );
                SubTagTris( true, mg->m_TMeshVec, mg->m_TagTable );

                if ( vehiclePtr->m_DegenGeomMeshType() == vsp::NGON_MESH_TYPE )
                {
                    string ngon_id = mg->CreateNGonMeshGeom();

                    vehiclePtr->DeleteGeomVec( vector< string >{ id } );
                    id = ngon_id;
                    geom_ptr = vehiclePtr->FindGeom( id );
                }
            }

            if ( geom_ptr )
            {
                geom_ptr->Update();
            }
        }

        vehiclePtr->HideAllExcept( id );
    }

    m_ScreenMgr->SetUpdateFlag( true );
}
