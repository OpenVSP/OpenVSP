//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// VehicleMgr.cpp: implementation of the Vehicle Class and Vehicle Mgr Singleton.
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#undef _HAS_STD_BYTE
#define _HAS_STD_BYTE 0
#endif

#include "FileUtil.h"

#include "AboutScreen.h"
#include "AdvLinkScreen.h"
#include "AdvLinkVarRenameScreen.h"
#include "AeroStructScreen.h"
#include "AirfoilExportScreen.h"
#include "AttributeScreen.h"
#include "BEMOptionsScreen.h"
#include "CfdMeshScreen.h"
#include "ClippingScreen.h"
#include "CloneNameSuffixScreen.h"
#include "CompGeomScreen.h"
#include "CurveEditScreen.h"
#include "DegenGeomScreen.h"
#include "DesignVarScreen.h"
#include "DXFOptionsScreen.h"
#include "ExportScreen.h"
#include "FeaPartEditScreen.h"
#include "FitModelScreen.h"
#include "GeometryAnalysisScreen.h"
#include "IGESOptionsScreen.h"
#include "IGESStructureOptionsScreen.h"
#include "ImportScreen.h"
#include "ManageBackgroundScreen.h"
#include "ManageBackground3DScreen.h"
#include "ManageCORScreen.h"
#include "VspCaptiveWindow.h"
#include "VspSidePanel.h"
#include "ManageGeomScreen.h"
#include "ManageMeasureScreen.h"
#include "ManageLightingScreen.h"
#include "ManageTextureScreen.h"
#include "ManageViewScreen.h"
#include "MassPropScreen.h"
#include "MaterialEditScreen.h"
#include "ModeEditorScreen.h"
#include "ModeMgr.h"
#include "NerfManageGeomScreen.h"
#include "SnapToScreen.h"
#include "ParasiteDragScreen.h"
#include "ParmDebugScreen.h"
#include "ParmLinkScreen.h"
#include "ParmScreen.h"
#include "ScreenDump.h"
#include "PreferencesScreen.h"
#include "ProjectionScreen.h"
#include "PSliceScreen.h"
#include "ResultsChooserScreen.h"
#include "ResultsViewer.h"
#include "ScreenshotScreen.h"
#include "VectorScreenshotScreen.h"
#include "SetEditorScreen.h"
#include "STEPOptionsScreen.h"
#include "STEPStructureOptionsScreen.h"
#include "SplitStitchOptionsScreen.h"
#include "STLOptionsScreen.h"
#include "StructScreen.h"
#include "StructAssemblyScreen.h"
#include "SurfaceIntersectionScreen.h"
#include "SVGOptionsScreen.h"
#include "CustomGeomExportScreen.h"
#include "ModeEditorScreen.h"
#include "UserParmScreen.h"
#include "VarPresetEditorScreen.h"
#include "VehNotesScreen.h"
#include "VSPAEROPlotScreen.h"
#include "VSPAEROScreen.h"
#include "WaveDragScreen.h"

#include "MainThreadIDMgr.h"
#include "Geom.h"
#include "Vehicle.h"
#include "VehicleMgr.h"
#include "APIDefines.h"
#include "GroupLayout.h"
#include "GuiDevice.h"
#include "MainVSPScreen.h"
#include "MessageMgr.h"
#include "Parm.h"
#include "PickSetScreen.h"
#include "ProcessUtil.h"
#include "ScreenBase.h"
#include "ScreenMgr.h"
#include "SelectFileScreen.h"
#include "SnapTo.h"
#include "StlHelper.h"
#include "VSPWindow.h"
#include <algorithm>
#include <cassert>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include <FL/platform.H>
#include <FL/Fl_Input_.H>
#include <FL/Fl_Text_Editor.H>

#include <cstdlib>

#define UPDATE_TIME (1.0/30.0)

//==== Constructor ====//
ScreenMgr::ScreenMgr( Vehicle* vPtr )
{
    if ( vPtr )
    {
        m_VehiclePtr = vPtr;
        Init();
    }
    m_UpdateFlag = true;
    MessageBase::Register( string( "ScreenMgr" ) );

    Fl::scheme( "GTK+" );
    Fl::add_timeout( UPDATE_TIME, StaticTimerCB, this );
    Fl::add_handler( GlobalHandler );

    #ifdef _WIN32
        // reset Windows fonts to pre-1.4.2 state
        Fl::set_font(FL_HELVETICA,     " Arial");
        Fl::set_font(FL_HELVETICA + 1, "BArial");
        Fl::set_font(FL_HELVETICA + 2, "IArial");
        Fl::set_font(FL_HELVETICA + 3, "PArial");
    #endif

    m_NativeFileChooser = nullptr;

    m_WindowMode = vsp::WINDOW_MODE_FREE;

    m_RunGUI = true;
    m_EventLoopRunning = false;

    m_ShowPlotScreenOnce = false;
    m_UpdateCount = 0;

    m_DisabledGUIElements.resize( vsp::NUM_GDEV_TYPES, false );
    m_DisabledGUIScreens.resize( vsp::VSP_NUM_SCREENS, false );
    m_DisabledGeomScreens.resize( vsp::NUM_GEOM_SCREENS, false );

    SetGUIScreenDisable( vsp::VSP_NERF_MANAGE_GEOM_SCREEN, true );
}

//==== Destructor ====//
ScreenMgr::~ScreenMgr()
{
    for ( int i = 0 ; i < ( int )m_ScreenVec.size() ; i++ )
    {
        delete m_ScreenVec[i];
    }
    m_ScreenVec.clear();

    if ( m_NativeFileChooser )
    {
        delete m_NativeFileChooser;
    }
}

//==== Force Update ====//
void ScreenMgr::ForceUpdate()
{
    m_UpdateFlag = false;
    UpdateAllScreens();
}

//==== Timer Callback ====//
void ScreenMgr::TimerCB()
{
    ShowPendingText();

    if ( m_UpdateFlag )
    {
        if (m_ShowPlotScreenOnce)
        {
            m_ShowPlotScreenOnce = false;
            m_ScreenVec[vsp::VSP_MAIN_SCREEN]->Show();   //set main screen as "current" before show
            m_ScreenVec[vsp::VSP_VSPAERO_PLOT_SCREEN]->Show();
        }
        m_UpdateFlag = false;
        UpdateAllScreens();
    }

    Fl::repeat_timeout( UPDATE_TIME, StaticTimerCB, this );
}


//==== Set Update Flag ====//
void ScreenMgr::SetUpdateFlag( bool flag )
{
    m_UpdateFlag = flag;
}

// The messages that add text to a screen's console.
static bool IsConsoleMessage( const string &name )
{
    if ( name == "VSPAEROSolverMessage" || name == "FEAMessage" || name == "AeroStructMessage" ||
         name == "CFDMessage" || name == "SurfIntersectMessage" )
    {
        return true;
    }
    return false;
}

void ScreenMgr::ShowPendingText()
{
    vector < MessageData > pending;
    {
        std::lock_guard < std::mutex > lock( m_PendingTextMutex );
        pending.swap( m_PendingText );
    }

    for ( int i = 0; i < (int)pending.size(); i++ )
    {
        MessageCallback( nullptr, pending[i] );
    }
}

bool ScreenMgr::IsEventLoopRunning()
{
    std::lock_guard < std::mutex > lock( m_PendingTextMutex );
    return m_EventLoopRunning;
}

// Text still waiting when the loop stops is dropped with it.
void ScreenMgr::SetEventLoopRunning( bool running )
{
    std::lock_guard < std::mutex > lock( m_PendingTextMutex );
    m_EventLoopRunning = running;
    if ( !running )
    {
        m_PendingText.clear();
    }
}

//==== Message Callbacks ====//
void ScreenMgr::MessageCallback( const MessageBase* from, const MessageData& data )
{
    if ( IsConsoleMessage( data.m_String ) )
    {
        if ( !MainThreadIDMgr.IsCurrentThreadMain() )
        {
            // The thread holding the FLTK lock may be waiting on this one, so the text is left for the
            // main thread's timer instead of being added here.  Without the event loop nothing would show
            // it, so it is dropped.
            std::lock_guard < std::mutex > lock( m_PendingTextMutex );
            if ( m_EventLoopRunning )
            {
                m_PendingText.push_back( data );
            }
            return;
        }

        // Text left by other threads goes first, so the console keeps the order it was sent in.
        ShowPendingText();
    }

    if ( data.m_String == string( "UpdateAllScreens" ) )
    {
        // printf( "UpdateAllScreens %u\n", m_UpdateCount );
        m_UpdateCount++;
        MessageMgr::getInstance().Send( "UpdateCountMgr", "UpdateAllScreens" );

        SetUpdateFlag( true );
    }
    else if ( data.m_String == string( "VSPAEROSolverMessage" ) )
    {
        VSPAEROScreen* scr = ( VSPAEROScreen* ) m_ScreenVec[vsp::VSP_VSPAERO_SCREEN];
        if ( scr )
        {
            for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
            {
                scr->AddOutputText( scr->GetDisplay( VSPAERO_SOLVER ), data.m_StringVec[i] );
            }
        }
        // Also dump to aero-structure console.
        AeroStructScreen* asscr = ( AeroStructScreen* ) m_ScreenVec[vsp::VSP_AERO_STRUCT_SCREEN];
        if ( asscr )
        {
            for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
            {
                asscr->AddOutputText( data.m_StringVec[i] );
            }
        }
    }
    else if ( data.m_String == string( "FEAMessage" ) )
    {
        StructScreen* scr = ( StructScreen* ) m_ScreenVec[vsp::VSP_STRUCT_SCREEN];
        if ( scr )
        {
            for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
            {
                scr->AddOutputText( data.m_StringVec[i] );
            }
        }
        // Also dump to aero-structure console.
        AeroStructScreen* asscr = ( AeroStructScreen* ) m_ScreenVec[vsp::VSP_AERO_STRUCT_SCREEN];
        if ( asscr )
        {
            for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
            {
                asscr->AddOutputText( data.m_StringVec[i] );
            }
        }
        // And to structures assembly console.
        StructAssemblyScreen* assyscr = ( StructAssemblyScreen* ) m_ScreenVec[vsp::VSP_STRUCT_ASSEMBLY_SCREEN];
        if ( assyscr )
        {
            for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
            {
                assyscr->AddOutputText( data.m_StringVec[i] );
            }
        }
    }
    else if ( data.m_String == string( "AeroStructMessage" ) )
    {
        AeroStructScreen* asscr = ( AeroStructScreen* ) m_ScreenVec[vsp::VSP_AERO_STRUCT_SCREEN];
        if ( asscr )
        {
            for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
            {
                asscr->AddOutputText( data.m_StringVec[i] );
            }
        }
    }
    else if ( data.m_String == string( "CFDMessage" ) )
    {
        CfdMeshScreen* scr = (CfdMeshScreen*)m_ScreenVec[vsp::VSP_CFD_MESH_SCREEN];
        if ( scr )
        {
            for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
            {
                scr->AddOutputText( data.m_StringVec[i] );
            }
        }
    }
    else if ( data.m_String == string( "SurfIntersectMessage" ) )
    {
        SurfaceIntersectionScreen* scr = (SurfaceIntersectionScreen*)m_ScreenVec[vsp::VSP_SURFACE_INTERSECTION_SCREEN];
        if ( scr )
        {
            for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
            {
                scr->AddOutputText( data.m_StringVec[i] );
            }
        }
    }
    else if ( data.m_String == string( "Error" ) )
    {
        string message;
        for ( int i = 0; i < (int)data.m_StringVec.size(); i++ )
        {
            message.append( data.m_StringVec[i] );
        }

        const char* msg = message.c_str();
        fl_message( "%s", ( char* )msg );
    }
    else if ( data.m_String == string( "CheckCollisionKey" ) )
    {
        SnapTo* snap = VehicleMgr.GetVehicle()->GetSnapToPtr();
        if ( snap )
        {
            if ( Fl::event_alt() && !VspDragInput::IsScrubbing() )
                snap->m_CollisionDetection = true;
            else
                snap->m_CollisionDetection = false;
        }
    }
}

bool ScreenMgr::CheckRunGui()
{
    return m_RunGUI;
}

void ScreenMgr::SetRunGui( bool r )
{
    m_RunGUI = r;
}

void ScreenMgr::EnableStopGUIMenuItem()
{
    (( MainVSPScreen * ) m_ScreenVec[ vsp::VSP_MAIN_SCREEN ] )->EnableStopGUIMenuItem();
}

void ScreenMgr::DisableStopGUIMenuItem()
{
    (( MainVSPScreen * ) m_ScreenVec[ vsp::VSP_MAIN_SCREEN ] )->DisableStopGUIMenuItem();
}

void ScreenMgr::EnableExitMenuItem()
{
    (( MainVSPScreen * ) m_ScreenVec[ vsp::VSP_MAIN_SCREEN ] )->EnableExitMenuItem();
}

void ScreenMgr::DisableExitMenuItem()
{
    (( MainVSPScreen * ) m_ScreenVec[ vsp::VSP_MAIN_SCREEN ] )->DisableExitMenuItem();
}

void ScreenMgr::APIHideScreensImplementation()
{
    // De-select all Geoms
    Vehicle* veh = VehicleMgr.GetVehicle();
    if ( veh )
    {
        veh->ClearActiveGeom();
    }

    ManageGeomScreen * geomScreen = dynamic_cast<ManageGeomScreen *> ( m_ScreenVec[ vsp::VSP_MANAGE_GEOM_SCREEN ] );
    if( geomScreen )
    {
        geomScreen->ShowHideGeomScreens();
    }

    // Screens are not stored, so store them.  If this is called twice (without a Show), do not
    // clear the stored list.
    if ( m_APIScreenOpenVec.size() == 0 )
    {
        m_APIScreenOpenVec.resize( vsp::VSP_NUM_SCREENS, false );

        for ( int i = 0; i < vsp::VSP_NUM_SCREENS; i++ )
        {
            if ( i == vsp::VSP_COR_SCREEN ) // Closing this causes crashes.
            {
                continue;
            }

            if ( m_ScreenVec[ i ] )
            {
                m_APIScreenOpenVec[ i ] = m_ScreenVec[ i ]->IsShown();
                if ( m_APIScreenOpenVec[ i ] )
                {
                    m_ScreenVec[ i ]->Hide();
                }
            }
        }
    }

    // Set flag that task has been completed.
    m_TaskComplete = true;
}

void ScreenMgr::APIShowScreensImplementation()
{
    if ( m_APIScreenOpenVec.size() <= vsp::VSP_NUM_SCREENS )
    {
        for ( int i = 0; i < m_APIScreenOpenVec.size(); i++ )
        {
            if ( i == vsp::VSP_COR_SCREEN )
            {
                continue;
            }

            if ( m_APIScreenOpenVec[ i ] )
            {
                if ( m_ScreenVec[ i ] )
                {
                    m_ScreenVec[ i ]->Show();
                }
            }
        }
    }

    // Clear stored state.
    m_APIScreenOpenVec.clear();
}

void APIHideScreensHandler( void * data )
{
    ScreenMgr * m_ScreenMgr = (ScreenMgr*) data;
    if ( m_ScreenMgr )
    {
        std::unique_lock lk( m_ScreenMgr->m_TaskMutex );

        m_ScreenMgr->APIHideScreensImplementation();

        lk.unlock();

        m_ScreenMgr->m_TaskCV.notify_one();
    }
}

void APIShowScreensHandler( void * data )
{
    ScreenMgr * m_ScreenMgr = (ScreenMgr*) data;
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->APIShowScreensImplementation();
    }
}

void ScreenMgr::APIHideScreens()
{
    // Mark that task has not been completed.
    m_TaskComplete = false;

    if ( MainThreadIDMgr.IsCurrentThreadMain() )
    {
        // Simple main thread code path.
        APIHideScreensImplementation();
    }
    else
    {
        // Queue task to main thread.
        Fl::awake( APIHideScreensHandler, ( void* )this );

        // Not sure why this unlock/lock pair is not needed here.  However, removing it
        // fixes CloseGUI() from the API.
        // // Release lock to allow main thread to process queue.
        // Fl::unlock();

        // Set up lock and mutex.
        std::unique_lock lk( m_TaskMutex );

        // Wait for change in task flag.
        m_TaskCV.wait(lk, [this]
            {
                return m_TaskComplete;
            });

        // Not sure why this unlock/lock pair is not needed here.  However, removing it
        // fixes CloseGUI() from the API.
        // // Re-acquire lock from main thread.
        // Fl::lock();
    }
}

void ScreenMgr::APIShowScreens()
{
    Fl::awake( APIShowScreensHandler, ( void* )this );
}

void ScreenMgr::APIHideScreenImplementation( int s )
{
    HideScreen( s );
    SetUpdateFlag( true );

    // Set flag that task has been completed.
    m_TaskComplete = true;
}

void ScreenMgr::APIShowScreenImplementation( int s )
{
    ShowScreen( s );
    SetUpdateFlag( true );

    SleepForMilliseconds( 100 );

    // Set flag that task has been completed.
    m_TaskComplete = true;
}

struct ScreenStruct {
    int m_ScreenIndx;
    ScreenMgr * m_ScrMgr;
};

void APIHideScreenHandler( void * data )
{
    ScreenStruct * ss = ( ScreenStruct * ) data;

    if ( ss )
    {
        ScreenMgr * m_ScreenMgr = (ScreenMgr*) ss->m_ScrMgr;
        if ( m_ScreenMgr )
        {
            std::unique_lock lk( m_ScreenMgr->m_TaskMutex );

            m_ScreenMgr->APIHideScreenImplementation( ss->m_ScreenIndx );

            lk.unlock();

            m_ScreenMgr->m_TaskCV.notify_one();
        }

        delete ss;
    }
}

void ScreenMgr::APIHideScreen( int s )
{
    // Mark that task has not been completed.
    m_TaskComplete = false;

    if ( MainThreadIDMgr.IsCurrentThreadMain() )
    {
        // Simple main thread code path.
        APIHideScreenImplementation( s );
    }
    else
    {
        ScreenStruct *ss = new ScreenStruct;
        ss->m_ScreenIndx = s;
        ss->m_ScrMgr = this;

        // Queue task to main thread.
        Fl::awake( APIHideScreenHandler, ( void* )ss );

        // Release lock to allow main thread to process queue.
        Fl::unlock();

        // Set up lock and mutex.
        std::unique_lock lk( m_TaskMutex );

        // Wait for change in task flag.
        m_TaskCV.wait(lk, [this]
            {
                return m_TaskComplete;
            });

        // Re-acquire lock from main thread.
        Fl::lock();
    }
}

void APIShowScreenHandler( void * data )
{
    ScreenStruct * ss = ( ScreenStruct * ) data;

    if ( ss )
    {
        ScreenMgr * m_ScreenMgr = (ScreenMgr*) ss->m_ScrMgr;
        if ( m_ScreenMgr )
        {
            std::unique_lock lk( m_ScreenMgr->m_TaskMutex );

            m_ScreenMgr->APIShowScreenImplementation( ss->m_ScreenIndx );

            lk.unlock();

            m_ScreenMgr->m_TaskCV.notify_one();
        }

        delete ss;
    }
}

void ScreenMgr::APIShowScreen( int s )
{
    // Mark that task has not been completed.
    m_TaskComplete = false;

    if ( MainThreadIDMgr.IsCurrentThreadMain() )
    {
        printf( "ShowScreen main thread.\n" );
        // Simple main thread code path.
        APIShowScreenImplementation( s );
    }
    else
    {
        printf( "ShowScreen secondary thread.\n" );
        ScreenStruct *ss = new ScreenStruct;
        ss->m_ScreenIndx = s;
        ss->m_ScrMgr = this;

        // Queue task to main thread.
        Fl::awake( APIShowScreenHandler, ( void* )ss );

        // Not sure why this unlock/lock pair is not needed here.  However, removing it
        // fixes CloseGUI() from the API.
        // // Release lock to allow main thread to process queue.
        Fl::unlock();

        // Set up lock and mutex.
        std::unique_lock lk( m_TaskMutex );

        // Wait for change in task flag.
        m_TaskCV.wait(lk, [this]
            {
                return m_TaskComplete;
            });

        // Not sure why this unlock/lock pair is not needed here.  However, removing it
        // fixes CloseGUI() from the API.
        // // Re-acquire lock from main thread.
        Fl::lock();
    }
}

struct WindowModeStruct {
    int m_Mode;
    ScreenMgr * m_ScrMgr;
};

void ScreenMgr::APISetWindowModeImplementation( int mode )
{
    SetWindowMode( mode );
    SetUpdateFlag( true );

    // Set flag that task has been completed.
    m_TaskComplete = true;
}

void APISetWindowModeHandler( void * data )
{
    WindowModeStruct * wms = ( WindowModeStruct * ) data;

    if ( wms )
    {
        ScreenMgr * m_ScreenMgr = wms->m_ScrMgr;
        if ( m_ScreenMgr )
        {
            std::unique_lock lk( m_ScreenMgr->m_TaskMutex );

            m_ScreenMgr->APISetWindowModeImplementation( wms->m_Mode );

            lk.unlock();

            m_ScreenMgr->m_TaskCV.notify_one();
        }

        delete wms;
    }
}

void ScreenMgr::APISetWindowMode( int mode )
{
    // Mark that task has not been completed.
    m_TaskComplete = false;

    if ( MainThreadIDMgr.IsCurrentThreadMain() )
    {
        APISetWindowModeImplementation( mode );
    }
    else
    {
        WindowModeStruct *wms = new WindowModeStruct;
        wms->m_Mode = mode;
        wms->m_ScrMgr = this;

        // Queue task to main thread.
        Fl::awake( APISetWindowModeHandler, ( void* )wms );

        // Release lock to allow main thread to process queue.
        Fl::unlock();

        // Set up lock and mutex.
        std::unique_lock lk( m_TaskMutex );

        // Wait for change in task flag.
        m_TaskCV.wait(lk, [this]
            {
                return m_TaskComplete;
            });

        // Re-acquire lock from main thread.
        Fl::lock();
    }
}

void ScreenMgr::APIUpdateGUIImplementation()
{
    ForceUpdate();

    // Set flag that task has been completed.
    m_TaskComplete = true;
}

void APIUpdateGUIHandler( void * data )
{
    ScreenMgr * m_ScreenMgr = (ScreenMgr*) data;
    if ( m_ScreenMgr )
    {
        std::unique_lock lk( m_ScreenMgr->m_TaskMutex );

        m_ScreenMgr->APIUpdateGUIImplementation();

        lk.unlock();

        m_ScreenMgr->m_TaskCV.notify_one();
    }
}

void ScreenMgr::APIUpdateGUI()
{
    // Mark that task has not been completed.
    m_TaskComplete = false;

    if ( MainThreadIDMgr.IsCurrentThreadMain() )
    {
        // Simple main thread code path.
        APIUpdateGUIImplementation();
    }
    else
    {
        // Queue task to main thread.
        Fl::awake( APIUpdateGUIHandler, ( void* )this );

        // Release lock to allow main thread to process queue.
        Fl::unlock();

        // Set up lock and mutex.
        std::unique_lock lk( m_TaskMutex );

        // Wait for change in task flag.
        m_TaskCV.wait(lk, [this]
            {
                return m_TaskComplete;
            });

        // Re-acquire lock from main thread.
        Fl::lock();
    }
}

void ScreenMgr::APIScreenGrabImplementation( const string & fname, int w, int h, bool transparentBG, bool autocrop )
{
    // Make sure most current OpenGL data has been collected and scene has been redrawn.
    ( ( MainVSPScreen* ) m_ScreenVec[vsp::VSP_MAIN_SCREEN] )->Update();

    ( ( MainVSPScreen* ) m_ScreenVec[vsp::VSP_MAIN_SCREEN] )->ScreenGrab( fname, w, h, transparentBG, autocrop );

    // Set flag that task has been completed.
    m_TaskComplete = true;
}

struct ScreenGrabStruct {
    string m_fname;
    int m_w;
    int m_h;
    bool m_TransparentBG;
    bool m_AutoCrop;
    ScreenMgr * m_ScrMgr;
};

void APIScreenGrabHandler( void * data )
{
    ScreenGrabStruct * sg = ( ScreenGrabStruct * ) data;

    std::unique_lock lk( sg->m_ScrMgr->m_TaskMutex );

    sg->m_ScrMgr->APIScreenGrabImplementation( sg->m_fname, sg->m_w, sg->m_h, sg->m_TransparentBG, sg->m_AutoCrop );

    lk.unlock();

    sg->m_ScrMgr->m_TaskCV.notify_one();

    delete sg;
}

void ScreenMgr::APIScreenGrab( const string & fname, int w, int h, bool transparentBG, bool autocrop )
{
    // Mark that task has not been completed.
    m_TaskComplete = false;

    if ( MainThreadIDMgr.IsCurrentThreadMain() )
    {
        // Simple main thread code path.
        APIScreenGrabImplementation( fname, w, h, transparentBG, autocrop );
    }
    else
    {
        // Works for Python under Facde.
        ScreenGrabStruct *sg = new ScreenGrabStruct;
        sg->m_fname = fname;
        sg->m_w = w;
        sg->m_h = h;
        sg->m_TransparentBG = transparentBG;
        sg->m_AutoCrop = autocrop;
        sg->m_ScrMgr = this;

        // Queue task to main thread.
        Fl::awake( APIScreenGrabHandler, sg );

        // Release lock to allow main thread to process queue.
        Fl::unlock();

        // Set up lock and mutex.
        std::unique_lock lk( m_TaskMutex );

        // Wait for change in task flag.
        m_TaskCV.wait(lk, [this]
            {
                return m_TaskComplete;
            });

        // Re-acquire lock from main thread.
        Fl::lock();
    }
}

bool ScreenMgr::APIVectorScreenGrabImplementation( const string & fname, int filetype, bool autocrop, bool scaletopage, double pagewidth, double pageheight, int pageunits )
{
    // Make sure most current OpenGL data has been collected.
    ( ( MainVSPScreen* ) m_ScreenVec[vsp::VSP_MAIN_SCREEN] )->Update();

    bool written = ( ( MainVSPScreen* ) m_ScreenVec[vsp::VSP_MAIN_SCREEN] )->VectorScreenGrab( fname, filetype, autocrop, scaletopage, pagewidth, pageheight, pageunits );

    // Set flag that task has been completed.
    m_TaskComplete = true;

    return written;
}

struct VectorScreenGrabStruct {
    string m_fname;
    int m_FileType;
    bool m_AutoCrop;
    bool m_ScaleToPage;
    double m_PageWidth;
    double m_PageHeight;
    int m_PageUnits;
    bool * m_Written;
    ScreenMgr * m_ScrMgr;
};

void APIVectorScreenGrabHandler( void * data )
{
    VectorScreenGrabStruct * sg = ( VectorScreenGrabStruct * ) data;

    std::unique_lock lk( sg->m_ScrMgr->m_TaskMutex );

    *sg->m_Written = sg->m_ScrMgr->APIVectorScreenGrabImplementation( sg->m_fname, sg->m_FileType, sg->m_AutoCrop,
                                                                      sg->m_ScaleToPage, sg->m_PageWidth,
                                                                      sg->m_PageHeight, sg->m_PageUnits );

    lk.unlock();

    sg->m_ScrMgr->m_TaskCV.notify_one();

    delete sg;
}

bool ScreenMgr::APIVectorScreenGrab( const string & fname, int filetype, bool autocrop, bool scaletopage, double pagewidth, double pageheight, int pageunits )
{
    // Mark that task has not been completed.
    m_TaskComplete = false;

    bool written = false;

    if ( MainThreadIDMgr.IsCurrentThreadMain() )
    {
        // Simple main thread code path.
        written = APIVectorScreenGrabImplementation( fname, filetype, autocrop, scaletopage, pagewidth, pageheight, pageunits );
    }
    else
    {
        // Works for Python under Facade.
        VectorScreenGrabStruct *sg = new VectorScreenGrabStruct;
        sg->m_fname = fname;
        sg->m_FileType = filetype;
        sg->m_AutoCrop = autocrop;
        sg->m_ScaleToPage = scaletopage;
        sg->m_PageWidth = pagewidth;
        sg->m_PageHeight = pageheight;
        sg->m_PageUnits = pageunits;
        sg->m_Written = &written;
        sg->m_ScrMgr = this;

        // Queue task to main thread.
        Fl::awake( APIVectorScreenGrabHandler, sg );

        // Release lock to allow main thread to process queue.
        Fl::unlock();

        // Set up lock and mutex.
        std::unique_lock lk( m_TaskMutex );

        // Wait for change in task flag.
        m_TaskCV.wait(lk, [this]
            {
                return m_TaskComplete;
            });

        // Re-acquire lock from main thread.
        Fl::lock();
    }

    return written;
}

bool ScreenMgr::IsGUIElementDisabled( int e ) const
{
    if ( e >= 0 && e < m_DisabledGUIElements.size() )
    {
        return m_DisabledGUIElements[ e ];
    }
    return false;
}

void ScreenMgr::SetGUIElementDisable( int e, bool state )
{
    if ( e == vsp::ALL_GDEV_TYPES )
    {
        for ( int i = 0; i < m_DisabledGUIElements.size(); i++ )
        {
            m_DisabledGUIElements[ i ] = state;
        }
    }
    else
    {
        if ( e >= 0 && e < m_DisabledGUIElements.size() )
        {
            m_DisabledGUIElements[ e ] = state;
        }
    }
}

bool ScreenMgr::IsGUIScreenDisabled( int s ) const
{
    if ( s >= 0 && s < m_DisabledGUIScreens.size() )
    {
        return m_DisabledGUIScreens[ s ];
    }
    return false;
}

void ScreenMgr::SetGUIScreenDisable( int s, bool state )
{
    if ( s == vsp::VSP_ALL_SCREENS )
    {
        for ( int i = 0; i < m_DisabledGUIScreens.size(); i++ )
        {
            m_DisabledGUIScreens[ i ] = state;
        }
    }
    else
    {
        if ( s >= 0 && s < m_DisabledGUIScreens.size() )
        {
            m_DisabledGUIScreens[ s ] = state;
        }
    }
}

bool ScreenMgr::IsGeomScreenDisabled( int s ) const
{
    if ( s >= 0 && s < m_DisabledGeomScreens.size() )
    {
        return m_DisabledGeomScreens[ s ];
    }
    return false;
}

void ScreenMgr::SetGeomScreenDisable( int s, bool state )
{
    if ( s == vsp::ALL_GEOM_SCREENS )
    {
        for ( int i = 0; i < m_DisabledGeomScreens.size(); i++ )
        {
            m_DisabledGeomScreens[ i ] = state;
        }
    }
    else
    {
        if ( s >= 0 && s < m_DisabledGeomScreens.size() )
        {
            m_DisabledGeomScreens[ s ] = state;
        }
    }
}

void ScreenMgr::LoadSetChoice( const vector < Choice* > &choicevec, const vector <int> &selectedvec, bool includeNone, int istart )
{
    vector< string > set_name_vec = m_VehiclePtr->GetSetNameVec( includeNone );

    for ( int ichoice = 0; ichoice < choicevec.size(); ichoice++ )
    {
        Choice *c = choicevec[ ichoice ];

        c->ClearItems();

        for ( int i = istart; i < ( int )set_name_vec.size(); ++i )
        {
            c->AddItem( set_name_vec[i], i - (int) includeNone );
        }

        c->UpdateItems();
        c->SetVal( selectedvec[ ichoice ] );
    }
}

void ScreenMgr::LoadSetChoice( const vector < Choice* > &choicevec, const vector <string> &selectedIDvec, bool includeNone, int istart )
{
    vector< string > set_name_vec = m_VehiclePtr->GetSetNameVec( includeNone );

    for ( int ichoice = 0; ichoice < choicevec.size(); ichoice++ )
    {
        Choice *c = choicevec[ ichoice ];

        c->ClearItems();

        for ( int i = istart; i < ( int )set_name_vec.size(); ++i )
        {
            c->AddItem( set_name_vec[i], i - (int) includeNone );
        }

        c->UpdateItems();
        c->Update( selectedIDvec[ ichoice ] );
    }
}

void ScreenMgr::LoadModeChoice( Choice & choice, vector < string > &modeIDVec, int selected )
{
    choice.ClearItems();
    modeIDVec.clear();

    modeIDVec = ModeMgr.GetAllModes();

    for ( int i = 0; i < modeIDVec.size(); i++ )
    {
        choice.AddItem( ModeMgr.GetMode( modeIDVec[i] )->GetName(), i );
    }
    choice.UpdateItems();

    choice.SetVal( selected );
}

void ScreenMgr::LoadModeChoice( Choice & choice, vector < string > &modeIDVec, const string &selModeID )
{
    choice.ClearItems();
    modeIDVec.clear();

    modeIDVec = ModeMgr.GetAllModes();

    for ( int i = 0; i < modeIDVec.size(); i++ )
    {
        choice.AddItem( ModeMgr.GetMode( modeIDVec[i] )->GetName(), i );
    }
    choice.UpdateItems();


    int imode = vector_find_val( modeIDVec, selModeID );
    if ( imode >= 0 )
    {
        choice.SetVal( imode );
    }
    else
    {
        choice.SetVal( 0 );
    }
}

void ScreenMgr::LoadModeChoice( const vector < Choice* > &choicevec, vector < string > &modeIDVec, const vector <string> &selModeIDvec )
{
    modeIDVec.clear();
    modeIDVec = ModeMgr.GetAllModes();

    for ( int ichoice = 0; ichoice < choicevec.size(); ichoice++ )
    {
        Choice *c = choicevec[ ichoice ];

        c->ClearItems();

        for ( int i = 0; i < modeIDVec.size(); i++ )
        {
            c->AddItem( ModeMgr.GetMode( modeIDVec[i] )->GetName(), i );
        }

        c->UpdateItems();

        int imode = vector_find_val( modeIDVec, selModeIDvec[ ichoice ] );
        if ( imode >= 0 )
        {
            c->SetVal( imode );
        }
        else
        {
            c->SetVal( 0 );
        }
    }
}

//==== Init All Screens ====//
void ScreenMgr::Init()
{
    fl_open_display();
    //==== Build All Screens ====//
    m_ScreenVec.resize( vsp::VSP_NUM_SCREENS );
    m_ScreenVec[vsp::VSP_ABOUT_SCREEN] = new AboutScreen( this );
    m_ScreenVec[vsp::VSP_ADV_LINK_SCREEN] = new AdvLinkScreen( this );
    m_ScreenVec[vsp::VSP_ADV_LINK_VAR_RENAME_SCREEN] = new AdvLinkVarRenameScreen( this );
    m_ScreenVec[vsp::VSP_AERO_STRUCT_SCREEN] = new AeroStructScreen( this );
    m_ScreenVec[vsp::VSP_AIRFOIL_CURVES_EXPORT_SCREEN] = new BezierAirfoilExportScreen( this );
    m_ScreenVec[vsp::VSP_AIRFOIL_POINTS_EXPORT_SCREEN] = new SeligAirfoilExportScreen( this );
    m_ScreenVec[vsp::VSP_ATTRIBUTE_EXPLORER_SCREEN] = new AttributeExplorer( this );
    m_ScreenVec[vsp::VSP_BACKGROUND_SCREEN] = new ManageBackgroundScreen( this );
    m_ScreenVec[vsp::VSP_BACKGROUND3D_SCREEN] = new ManageBackground3DScreen( this );
    m_ScreenVec[vsp::VSP_BACKGROUND3D_PREVIEW_SCREEN] = new Background3DPreviewScreen( this );
    m_ScreenVec[vsp::VSP_BEM_OPTIONS_SCREEN] = new BEMOptionsScreen( this );
    m_ScreenVec[vsp::VSP_CFD_MESH_SCREEN] = new CfdMeshScreen( this );
    m_ScreenVec[vsp::VSP_CLIPPING_SCREEN] = new ClippingScreen( this );
    m_ScreenVec[vsp::VSP_CLONE_NAME_SUFFIX_SCREEN] = new CloneNameSuffixScreen( this );
    m_ScreenVec[vsp::VSP_COMP_GEOM_SCREEN] = new CompGeomScreen( this );
    m_ScreenVec[vsp::VSP_COR_SCREEN] = new ManageCORScreen( this );
    m_ScreenVec[vsp::VSP_CURVE_EDIT_SCREEN] = new CurveEditScreen( this );
    m_ScreenVec[vsp::VSP_DEGEN_GEOM_SCREEN] = new DegenGeomScreen( this );
    m_ScreenVec[vsp::VSP_DESIGN_VAR_SCREEN] = new DesignVarScreen( this );
    m_ScreenVec[vsp::VSP_DXF_OPTIONS_SCREEN] = new DXFOptionsScreen( this);
    m_ScreenVec[vsp::VSP_EXPORT_SCREEN] = new ExportScreen( this );
    m_ScreenVec[vsp::VSP_FEA_PART_EDIT_SCREEN] = new FeaPartEditScreen( this );
    m_ScreenVec[vsp::VSP_FEA_XSEC_SCREEN] = new FeaXSecScreen( this );
    m_ScreenVec[vsp::VSP_FIT_MODEL_SCREEN] = new FitModelScreen( this );
    m_ScreenVec[vsp::VSP_IGES_OPTIONS_SCREEN] = new IGESOptionsScreen( this );
    m_ScreenVec[vsp::VSP_IGES_STRUCTURE_OPTIONS_SCREEN] = new IGESStructureOptionsScreen( this );
    m_ScreenVec[vsp::VSP_EXPORT_CUSTOM_SCRIPT] = new CustomGeomExportScreen( this );
    m_ScreenVec[vsp::VSP_GEOMETRY_ANALYSIS_SCREEN] = new GeometryAnalysisScreen( this );
    m_ScreenVec[vsp::VSP_IMPORT_SCREEN] = new ImportScreen( this );
    m_ScreenVec[vsp::VSP_MEASURE_SCREEN] = new ManageMeasureScreen( this );
    m_ScreenVec[vsp::VSP_LIGHTING_SCREEN] = new ManageLightingScreen( this );
    m_ScreenVec[vsp::VSP_MANAGE_GEOM_SCREEN] = new ManageGeomScreen( this );
    m_ScreenVec[vsp::VSP_MANAGE_TEXTURE_SCREEN] = new ManageTextureScreen( this );
    m_ScreenVec[vsp::VSP_MASS_PROP_SCREEN] = new MassPropScreen( this );
    m_ScreenVec[vsp::VSP_MATERIAL_EDIT_SCREEN] = new MaterialEditScreen( this );
    m_ScreenVec[vsp::VSP_MODE_EDITOR_SCREEN] = new ModeEditorScreen( this );
    m_ScreenVec[vsp::VSP_NERF_MANAGE_GEOM_SCREEN] = new NerfManageGeomScreen( this );
    m_ScreenVec[vsp::VSP_SNAP_TO_SCREEN] = new SnapToScreen( this );
    m_ScreenVec[vsp::VSP_PARASITE_DRAG_SCREEN] = new ParasiteDragScreen( this );
    m_ScreenVec[vsp::VSP_PARM_DEBUG_SCREEN] = new ParmDebugScreen( this );
    m_ScreenVec[vsp::VSP_PARM_LINK_SCREEN] = new ParmLinkScreen( this );
    m_ScreenVec[vsp::VSP_PARM_SCREEN] = new ParmScreen( this );
    m_ScreenVec[vsp::VSP_PICK_SET_SCREEN] = new PickSetScreen( this );
    m_ScreenVec[vsp::VSP_PREFERENCES_SCREEN] = new PreferencesScreen( this );
    m_ScreenVec[vsp::VSP_PROJECTION_SCREEN] = new ProjectionScreen( this );
    m_ScreenVec[vsp::VSP_PSLICE_SCREEN] = new PSliceScreen( this );
    m_ScreenVec[vsp::VSP_RESULTS_CHOOSER_SCREEN] = new ResultsChooserScreen( this );
    m_ScreenVec[vsp::VSP_RESULTS_VIEWER_SCREEN] = new ResultsViewer( this );
    m_ScreenVec[vsp::VSP_SCREENSHOT_SCREEN] = new ScreenshotScreen( this );
    m_ScreenVec[vsp::VSP_SELECT_FILE_SCREEN] = new SelectFileScreen( this );
    m_ScreenVec[vsp::VSP_SET_EDITOR_SCREEN] = new SetEditorScreen( this );
    m_ScreenVec[vsp::VSP_STEP_OPTIONS_SCREEN] = new STEPOptionsScreen( this );
    m_ScreenVec[vsp::VSP_STEP_STRUCTURE_OPTIONS_SCREEN] = new STEPStructureOptionsScreen( this );
    m_ScreenVec[vsp::VSP_SPLIT_STITCH_OPTIONS_SCREEN] = new SplitStitchOptionsScreen( this );
    m_ScreenVec[vsp::VSP_VECTOR_SCREENSHOT_SCREEN] = new VectorScreenshotScreen( this );
    m_ScreenVec[vsp::VSP_STL_OPTIONS_SCREEN] = new STLOptionsScreen( this );
    m_ScreenVec[vsp::VSP_STRUCT_SCREEN] = new StructScreen( this );
    m_ScreenVec[vsp::VSP_STRUCT_ASSEMBLY_SCREEN] = new StructAssemblyScreen( this );
    m_ScreenVec[vsp::VSP_SURFACE_INTERSECTION_SCREEN] = new SurfaceIntersectionScreen( this );
    m_ScreenVec[vsp::VSP_SVG_OPTIONS_SCREEN] = new SVGOptionsScreen( this );
    m_ScreenVec[vsp::VSP_USER_PARM_SCREEN] = new UserParmScreen( this );
    m_ScreenVec[vsp::VSP_VEH_NOTES_SCREEN] = new VehNotesScreen( this );
    m_ScreenVec[vsp::VSP_VEH_SCREEN] = new VehScreen( this );
    m_ScreenVec[vsp::VSP_VIEW_SCREEN] = new ManageViewScreen( this );
    m_ScreenVec[vsp::VSP_VAR_PRESET_SCREEN] = new VarPresetEditorScreen( this );
    m_ScreenVec[vsp::VSP_VSPAERO_PLOT_SCREEN] = new VSPAEROPlotScreen( this );
    m_ScreenVec[vsp::VSP_VSPAERO_SCREEN] = new VSPAEROScreen( this );
    m_ScreenVec[vsp::VSP_WAVEDRAG_SCREEN] = new WaveDragScreen( this );
    m_ScreenVec[vsp::VSP_XSEC_SCREEN] = new XSecViewScreen( this );

    // Screens whose widgets would all stretch with a taller window, docked or not, grow below them instead.  Those
    // not listed have a part that grows, such as a table or a plot.
    const int spaced[] = { vsp::VSP_FEA_PART_EDIT_SCREEN, vsp::VSP_MEASURE_SCREEN, vsp::VSP_GEOMETRY_ANALYSIS_SCREEN,
        vsp::VSP_BACKGROUND3D_SCREEN, vsp::VSP_MATERIAL_EDIT_SCREEN, vsp::VSP_VIEW_SCREEN, vsp::VSP_PROJECTION_SCREEN,
        vsp::VSP_LIGHTING_SCREEN, vsp::VSP_MASS_PROP_SCREEN, vsp::VSP_CLIPPING_SCREEN, vsp::VSP_MANAGE_TEXTURE_SCREEN,
        vsp::VSP_BACKGROUND_SCREEN, vsp::VSP_EXPORT_SCREEN, vsp::VSP_SNAP_TO_SCREEN, vsp::VSP_STEP_OPTIONS_SCREEN,
        vsp::VSP_PSLICE_SCREEN, vsp::VSP_SCREENSHOT_SCREEN, vsp::VSP_PARM_DEBUG_SCREEN, vsp::VSP_DXF_OPTIONS_SCREEN,
        vsp::VSP_VECTOR_SCREENSHOT_SCREEN, vsp::VSP_SPLIT_STITCH_OPTIONS_SCREEN, vsp::VSP_STEP_STRUCTURE_OPTIONS_SCREEN,
        vsp::VSP_MODE_EDITOR_SCREEN, vsp::VSP_PARM_SCREEN, vsp::VSP_IGES_OPTIONS_SCREEN, vsp::VSP_SVG_OPTIONS_SCREEN,
        vsp::VSP_IGES_STRUCTURE_OPTIONS_SCREEN, vsp::VSP_COMP_GEOM_SCREEN, vsp::VSP_DEGEN_GEOM_SCREEN,
        vsp::VSP_IMPORT_SCREEN, vsp::VSP_AIRFOIL_POINTS_EXPORT_SCREEN, vsp::VSP_SELECT_FILE_SCREEN,
        vsp::VSP_ADV_LINK_VAR_RENAME_SCREEN, vsp::VSP_BEM_OPTIONS_SCREEN, vsp::VSP_STL_OPTIONS_SCREEN,
        vsp::VSP_PREFERENCES_SCREEN, vsp::VSP_EXPORT_CUSTOM_SCRIPT, vsp::VSP_CLONE_NAME_SUFFIX_SCREEN,
        vsp::VSP_PICK_SET_SCREEN, vsp::VSP_AIRFOIL_CURVES_EXPORT_SCREEN, vsp::VSP_VEH_SCREEN };
    for ( int i = 0; i < ( int )( sizeof( spaced ) / sizeof( spaced[0] ) ); i++ )
    {
        if ( m_ScreenVec[ spaced[i] ] && m_ScreenVec[ spaced[i] ]->GetFlWindow() )
        {
            m_ScreenVec[ spaced[i] ]->AddResizeSpacer();
        }
    }

    //==== Init Main Screen last as it checks for other screens' sizes to set its own size ====//
    m_ScreenVec[vsp::VSP_MAIN_SCREEN] = new MainVSPScreen( this  );

    // Report any widget a window holds outside the group it is in, the Geom screens included
    vector< VspScreen* > screens = m_ScreenVec;
    ManageGeomScreen* geom_screen = dynamic_cast< ManageGeomScreen* >( m_ScreenVec[vsp::VSP_MANAGE_GEOM_SCREEN] );
    if ( geom_screen )
    {
        vector< VspScreen* > geom_screens = geom_screen->GetGeomScreenVec();
        screens.insert( screens.end(), geom_screens.begin(), geom_screens.end() );
    }

    for ( int i = 0; i < ( int )screens.size(); i++ )
    {
        if ( screens[i] )
        {
            string title = "Main";
            BasicScreen* basic = dynamic_cast< BasicScreen* >( screens[i] );
            if ( basic )
            {
                title = basic->GetTitle();
            }
            GroupLayout::CheckInsideGroups( screens[i]->GetFlWindow(), title );
        }
    }
}

void ScreenMgr::FirstShow()
{
    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenVec[vsp::VSP_MAIN_SCREEN] );
    main->Show();
    main->FillWorkArea();

    // Windows not yet shown take their coordinates in the scale of the main window's screen.
    int screen = m_ScreenVec[vsp::VSP_MAIN_SCREEN]->GetFlWindow()->screen_num();
    for ( int i = 0 ; i < ( int )m_ScreenVec.size() ; i++ )
    {
        if ( m_ScreenVec[i] && m_ScreenVec[i]->GetFlWindow() )
        {
            m_ScreenVec[i]->GetFlWindow()->screen_num( screen );
        }
    }
    VSP_Window::SetGeomScreen( screen );

    // Room is left for a window's title bar and borders, its own or a frame's inside the main window, so the windows are
    // placed alike either way.
    VspCaptiveLayer* view = main->GetCaptiveLayer();
    Fl_Window* mw = main->GetFlWindow();
    int vx = mw->x() + view->x();
    int vy = mw->y() + view->y();

    int side, top;
    main->GetDecoration( side, top );
    side = std::max( side, ( int )VspCaptiveFrame::EDGE );
    top = std::max( top, ( int )VspCaptiveFrame::TITLE_H );

    // The notes at the view's upper left
    Fl_Window* notes = m_ScreenVec[vsp::VSP_VEH_NOTES_SCREEN]->GetFlWindow();
    notes->position( vx + side, vy + top );

    for ( int i = 0 ; i < ( int )m_ScreenVec.size() ; i++ )
    {
        if ( m_ScreenVec[i] )
        {
            m_ScreenVec[i]->SetScreenType( i );

            if( i != vsp::VSP_MAIN_SCREEN && i != vsp::VSP_COR_SCREEN )
            {
                m_ScreenVec[i]->GetFlWindow()->set_non_modal();
            }
        }
    }

    KeepBrowsersInPanel( true );
    PlaceGeomScreensByBrowser();
    SetWindowMode( GetWindowModePref() );

    // Show() after setting non_modal, as modality can not change if window shown.
    m_ScreenVec[vsp::VSP_MANAGE_GEOM_SCREEN]->Show();
    m_ScreenVec[vsp::VSP_NERF_MANAGE_GEOM_SCREEN]->Show();

    if ( VehicleMgr.GetVehicle()->m_ShowNotesScreenParm.Get() )
    {
        ShowScreen( vsp::VSP_VEH_NOTES_SCREEN );
    }
}

// The Geom Browser is kept in the side panel along the 3D view's right edge, and the Geom screens open to its left, their
// right edges against it, with room for a window's title bar and borders
void ScreenMgr::GetPlaceByBrowser( int &right, int &y )
{
    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenVec[vsp::VSP_MAIN_SCREEN] );
    VspCaptiveLayer* view = main->GetCaptiveLayer();
    Fl_Window* mw = main->GetFlWindow();

    int side, top;
    main->GetDecoration( side, top );
    side = std::max( side, ( int )VspCaptiveFrame::EDGE );
    top = std::max( top, ( int )VspCaptiveFrame::TITLE_H );

    right = mw->x() + view->x() + view->w() - main->GetSidePanel()->PanelWidth() - side;
    y = mw->y() + view->y() + top;
}

void ScreenMgr::GetShownGeomScreens( vector< VspScreen* > &screens )
{
    vector< VspScreen* > all;
    GetWindowScreens( all );
    screens.clear();
    for ( int i = 0; i < ( int )all.size(); i++ )
    {
        VSP_Window* vw = dynamic_cast< VSP_Window* >( all[i]->GetFlWindow() );
        if ( vw && vw->GetGeomScreenFlag() && all[i]->IsShown() )
        {
            screens.push_back( all[i] );
        }
    }
}

bool ScreenMgr::GeomScreensByBrowser()
{
    // Within the rounding of a scaled display
    const int tol = 2;
    int right, y;
    GetPlaceByBrowser( right, y );

    // A frame moves with the main window and is kept inside it, so it is asked itself
    bool framed = false;
    vector< VspScreen* > screens;
    GetShownGeomScreens( screens );
    for ( int i = 0; i < ( int )screens.size(); i++ )
    {
        VspCaptiveFrame* frame = screens[i]->GetCaptiveFrame();
        if ( frame )
        {
            framed = true;
            if ( !frame->IsGeomAt( right, y, tol ) )
            {
                return false;
            }
        }
    }
    if ( framed )
    {
        return true;
    }

    return std::abs( VSP_Window::GetGeomRight() - right ) <= tol && std::abs( VSP_Window::GetGeomY() - y ) <= tol;
}

void ScreenMgr::PlaceGeomScreensByBrowser()
{
    int right, y;
    GetPlaceByBrowser( right, y );
    VSP_Window::SetGeomRight( right );
    VSP_Window::SetGeomY( y );

    vector< VspScreen* > screens;
    GetShownGeomScreens( screens );
    for ( int i = 0; i < ( int )screens.size(); i++ )
    {
        VspCaptiveFrame* frame = screens[i]->GetCaptiveFrame();
        if ( frame )
        {
            frame->PlaceGeom();
            frame->Clamp();
        }
        else
        {
            Fl_Window* w = screens[i]->GetFlWindow();
            w->position( right - w->w(), y );
        }
    }
}

//==== Update All Displayed Screens ====//
void ScreenMgr::UpdateAllScreens()
{
//static int last_tics = timeGetTime();
//int del_tics = timeGetTime() - last_tics;
//last_tics = timeGetTime();
//printf("Update Screens %d\n",  del_tics );
    for ( int i = 0 ; i < ( int )m_ScreenVec.size() ; i++ )
    {
        //===== Force Update Of ManageGeomScreen and Attribute Explorer Screen ====//
        if ( m_ScreenVec[i]
            && ( m_ScreenVec[i]->IsShown()
            || ( i == vsp::VSP_MANAGE_GEOM_SCREEN ) )
            )
        {
            m_ScreenVec[i]->Update();
        }
    }

    Vehicle* veh = GetVehiclePtr();
    if ( veh )
    {
        veh->SetGeomMapDirtyFlag( false );
    }
}

//==== Show Screen ====//
void ScreenMgr::ShowScreenBeside( int id, VspScreen* other )
{
    if ( id >= 0 && id < vsp::VSP_NUM_SCREENS && m_ScreenVec[id] && !IsGUIScreenDisabled( id ) )
    {
        m_ScreenVec[id]->PlaceBeside( other );
    }
    ShowScreen( id );
}

void ScreenMgr::ShowScreen( int id )
{
    if ( id >= 0 && id < vsp::VSP_NUM_SCREENS )
    {
        if ( IsGUIScreenDisabled( id ) )
        {
            BasicScreen *bs = dynamic_cast< BasicScreen* > ( m_ScreenVec[id] );
            if ( bs )
            {
                Alert( bs->GetTitle() + " screen is disabled." );
            }
            else
            {
                Alert( "The selected screen is disabled." );
            }
        }

        m_ScreenVec[id]->Show(); // Won't work if it is disabled.  Don't need condition here.
    }
}

//==== Hide Screen ====//
void ScreenMgr::HideScreen( int id )
{
    if ( id >= 0 && id < vsp::VSP_NUM_SCREENS )
    {
        m_ScreenVec[id]->Hide();
    }
}

//==== Get Current Geometry To Edit ====//
Geom* ScreenMgr::GetCurrGeom()
{
    vector< Geom* > select_vec = GetVehiclePtr()->GetActiveGeomPtrVec();

    if ( select_vec.size() != 1 )
    {
        return nullptr;
    }
    return select_vec[0];
}

VspScreen * ScreenMgr::GetScreen( int id )
{
    if( id >= 0 && id < vsp::VSP_NUM_SCREENS )
    {
        return m_ScreenVec[id];
    }
    // Should not reach here.
    assert( false );
    return nullptr;
}

vector < VspScreen* > ScreenMgr::GetAllScreens()
{
    return m_ScreenVec;
}

void ScreenMgr::LaunchSystemDefaultBrowser( const string &url )
{
#if     defined(__APPLE__)
        if ( system( string( "open " + url ).c_str() ) != 0 )
        {
            printf( "Could not open %s\n", url.c_str() );
        }
#elif   defined(_WIN32) || defined(WIN32)
        ShellExecute( nullptr, "open", url.c_str(),
                      nullptr, nullptr, SW_SHOWNORMAL );
#else
        if ( system( string( "xdg-open " + url ).c_str() ) != 0 )
        {
            printf( "Could not open %s\n", url.c_str() );
        }
#endif
}

void ScreenMgr::HelpSystemDefaultBrowser( const string &file )
{
    Vehicle *veh = VehicleMgr.GetVehicle();

    string helppath = veh->GetHelpPath();

    string url = "file://" + helppath + file;

    LaunchSystemDefaultBrowser( url );
}

string ScreenMgr::FileChooser( const string &title, const string &filter, int mode, const string &preset_fname, const string &dir)
{
    Fl_Preferences prefs( Fl_Preferences::USER, "openvsp.org", "VSP" );
    Fl_Preferences app( prefs, "Application" );

    int fc_type = vsp::FC_OPENVSP;
    app.get( "File_Chooser", fc_type, vsp::FC_OPENVSP );

    if ( fc_type == vsp::FC_OPENVSP )
    {
        SelectFileScreen * sfc = ( SelectFileScreen * ) m_ScreenVec[ vsp::VSP_SELECT_FILE_SCREEN ];
        return sfc->FileChooser( title, filter, mode, preset_fname, dir );
    }
    else // FC_NATIVE
    {
        return NativeFileChooser( title, filter, mode, preset_fname, dir );
    }
}

string ScreenMgr::NativeFileChooser( const string &title, const string &filter, int mode, const string &preset_fname, const string &dir )
{
    if ( !m_NativeFileChooser )
    {
        m_NativeFileChooser = new Fl_Native_File_Chooser();
    }

    if ( mode == vsp::OPEN )
    {
        m_NativeFileChooser->type( Fl_Native_File_Chooser::BROWSE_FILE );
        m_NativeFileChooser->options( Fl_Native_File_Chooser::PREVIEW );
    }
    else
    {
        m_NativeFileChooser->type( Fl_Native_File_Chooser::BROWSE_SAVE_FILE );
        m_NativeFileChooser->options( Fl_Native_File_Chooser::NEW_FOLDER | Fl_Native_File_Chooser::SAVEAS_CONFIRM | Fl_Native_File_Chooser::USE_FILTER_EXT );
    }

    if ( !dir.empty() )
    {
        m_NativeFileChooser->directory( dir.c_str() );
    }

    if ( !preset_fname.empty() )
    {
        m_NativeFileChooser->preset_file( preset_fname.c_str() );
    }

    bool forceext = true;
    if ( filter.find( ',' ) != string::npos ) // A comma was found
    {
        forceext = false;
    }

    m_NativeFileChooser->title( title.c_str() );
    m_NativeFileChooser->filter( filter.c_str() );

    string fname;
    switch ( m_NativeFileChooser->show() )
    {
        case -1:
            printf( "ERROR: %s\n", m_NativeFileChooser->errmsg() );
            break;
        case 1:
            // Cancel
            break;
        default:
            fname = string( m_NativeFileChooser->filename() );

            if ( forceext )
            {
                ::EnforceFilter( fname, filter );
            }

            break;
    }

    return fname;
}

//==== Create Message Pop-Up ====//
void MessageBox( void * data )
{
    fl_message( "%s", (char*)data );
    ((char*)data)[0] = '\0';
    delete[] (char*)data;
}

//==== Create Pop-Up Message Window ====//
void ScreenMgr::Alert( const string &message )
{
    char *buf = new char[ message.size() + 1 ];
    memcpy( buf, &message[0], message.size() );
    buf[message.size()] = '\0';
    Fl::awake( MessageBox, ( void* )buf );
}

static Fl_Menu_* s_MainMenu = nullptr;

void ScreenMgr::SetMainMenu( Fl_Menu_* menu )
{
    s_MainMenu = menu;
}

int ScreenMgr::GlobalHandler(int event)
{
    // A text field with the keyboard takes every key but those with Ctrl, Cmd or Alt; none of the others is a
    // shortcut while it has the keyboard
    if ( Fl::event() == FL_SHORTCUT && !( Fl::event_state() & ( FL_CTRL | FL_META | FL_ALT ) ) &&
         ( dynamic_cast< Fl_Input_* >( Fl::focus() ) || dynamic_cast< Fl_Text_Editor* >( Fl::focus() ) ) )
    {
        return 1;
    }
    if (Fl::event()==FL_SHORTCUT && Fl::event_key()==FL_Escape)
    {
        Vehicle* vPtr = VehicleMgr.GetVehicle();
        if ( vPtr )
        {
            vector< string > none;
            vPtr->SetActiveGeomVec( none );
            MessageMgr::getInstance().Send( "ScreenMgr", "UpdateAllScreens" );
        }
        return 1;
    }
#ifndef __APPLE__
    // A main menu shortcut works from every window and docked screen, as the system menu bar's do on macOS
    if ( Fl::event() == FL_SHORTCUT && s_MainMenu && s_MainMenu->menu() && !Fl::modal() )
    {
        const Fl_Menu_Item* item = s_MainMenu->menu()->test_shortcut();
        if ( item )
        {
            s_MainMenu->picked( item );
            return 1;
        }
    }
#endif
    return 0;
}

int ScreenMgr::DumpScreens( int screen, int geom_screen, const string &dir, double scale )
{
    // Each screen is dumped from a window of its own
    int mode = m_WindowMode;
    KeepBrowsersInPanel( false );
    SetWindowMode( vsp::WINDOW_MODE_FREE );
    ScreenDumper dumper( this );
    int ret = dumper.Dump( screen, geom_screen, dir, scale );
    KeepBrowsersInPanel( true );
    SetWindowMode( mode );
    return ret;
}

// The Geom Browser and the Nerf one are kept in the main window's side panel, or given back as windows of their own
void ScreenMgr::KeepBrowsersInPanel( bool keep )
{
    VspSidePanel* panel = nullptr;
    if ( keep )
    {
        MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenVec[vsp::VSP_MAIN_SCREEN] );
        panel = main->GetSidePanel();
    }
    m_ScreenVec[vsp::VSP_MANAGE_GEOM_SCREEN]->SetSidePanel( panel );
    m_ScreenVec[vsp::VSP_NERF_MANAGE_GEOM_SCREEN]->SetSidePanel( panel );
}

void ScreenMgr::GetWindowScreens( vector< VspScreen* > &screens )
{
    screens.clear();
    for ( int i = 0; i < ( int )m_ScreenVec.size(); i++ )
    {
        VspScreen* s = m_ScreenVec[i];
        if ( !s || i == vsp::VSP_MAIN_SCREEN || !s->GetFlWindow() )
        {
            continue;
        }
        screens.push_back( s );

        ManageGeomScreen* mgs = dynamic_cast< ManageGeomScreen* >( s );
        if ( mgs )
        {
            vector< VspScreen* > geom_screens = mgs->GetGeomScreenVec();
            for ( int j = 0; j < ( int )geom_screens.size(); j++ )
            {
                if ( geom_screens[j] && geom_screens[j]->GetFlWindow() )
                {
                    screens.push_back( geom_screens[j] );
                }
            }
        }
    }
}

//==== Window Mode ====//
// Each screen keeps its place and size on the screen, inside the main window or out of it.  A screen outside the main
// window is moved into it.
void ScreenMgr::SetWindowMode( int mode )
{
    if ( mode != vsp::WINDOW_MODE_CAPTIVE )
    {
        mode = vsp::WINDOW_MODE_FREE;
    }
    if ( mode == m_WindowMode )
    {
        return;
    }

    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenVec[vsp::VSP_MAIN_SCREEN] );
    if ( !main || !main->GetCaptiveLayer() )
    {
        return;
    }

    // Set first, as moving a shown screen shows it again
    m_WindowMode = mode;

    vector< VspScreen* > screens;
    GetWindowScreens( screens );

    if ( mode == vsp::WINDOW_MODE_CAPTIVE )
    {
        VspCaptiveFrame::InstallRaiseHook( main->GetCaptiveLayer() );
        for ( int i = 0; i < ( int )screens.size(); i++ )
        {
            screens[i]->SetCaptive( main->GetCaptiveLayer() );
        }
    }
    else
    {
        for ( int i = 0; i < ( int )screens.size(); i++ )
        {
            screens[i]->SetCaptive( nullptr );
        }
    }
}

int ScreenMgr::GetWindowModePref()
{
    Fl_Preferences prefs( Fl_Preferences::USER, "openvsp.org", "VSP" );
    Fl_Preferences app( prefs, "Application" );

    int mode = vsp::WINDOW_MODE_FREE;
    app.get( "Window_Mode", mode, vsp::WINDOW_MODE_FREE );
    return mode;
}

void ScreenMgr::SetWindowModePref( int mode )
{
    Fl_Preferences prefs( Fl_Preferences::USER, "openvsp.org", "VSP" );
    Fl_Preferences app( prefs, "Application" );

    app.set( "Window_Mode", mode );
    prefs.flush();
}
