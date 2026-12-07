//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// VehicleMgr.cpp: implementation of the Vehicle Class and Vehicle Mgr Singleton.
//
//////////////////////////////////////////////////////////////////////

#include "GuiInterface.h"
#include "APIDefines.h"

#ifdef WIN32
#include <windows.h>
#endif

#ifdef __JETBRAINS_IDE__
#define VSP_USE_FLTK 1
#endif

#ifdef VSP_USE_FLTK
#include "ScreenMgr.h"
#include "Vehicle.h"
#include "MainVSPScreen.h"
#include "ScreenBase.h"
#endif

#include "MainThreadIDMgr.h"

//==== Constructor ====//
GuiInterface::GuiInterface()
{
    // Set up MainThreadID if this is entry point.
    MainThreadIDMgr.getInstance();

    m_ScreenMgr = nullptr;
}

//==== Destructor ====//
GuiInterface::~GuiInterface()
{
#ifdef VSP_USE_FLTK
    delete m_ScreenMgr;
#endif
}

// In a multi-threaded environment, this must be called from the main thread only.
void GuiInterface::InitGUI( Vehicle* vPtr )
{
#ifdef VSP_USE_FLTK
    if( !m_ScreenMgr )
    {
        m_ScreenMgr = new ScreenMgr( vPtr );
    }
#endif

}

// In a multi-threaded environment, this must be called from the main thread only.
void GuiInterface::StartGUI()
{
#ifdef VSP_USE_FLTK
    Fl::lock();
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->FirstShow();
        m_ScreenMgr->SetEventLoopRunning( true );
    }
    Fl::run();
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->SetEventLoopRunning( false );
    }
    Fl::unlock();  // We wont' ever get here.
#endif
}

// In a multi-threaded environment, this must be called from the main thread only.
int GuiInterface::DumpScreens( int screen, int geom_screen, const std::string &dir, double scale )
{
    int nfailed = -1;
#ifdef VSP_USE_FLTK
    Fl::lock();
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->FirstShow();
        Fl::wait( 0.1 );
        nfailed = m_ScreenMgr->DumpScreens( screen, geom_screen, dir, scale );
    }
    Fl::unlock();
#endif
    return nfailed;
}

// In a multi-threaded environment, this must be called from the main thread only.
void GuiInterface::StartGUIAPI( )
{
#ifdef VSP_USE_FLTK

    static bool once = false;

    if ( m_ScreenMgr )
    {
        if ( !once )
        {
            m_ScreenMgr->FirstShow();
            once = true;
        }

        m_ScreenMgr->SetRunGui( true );
        m_ScreenMgr->DisableExitMenuItem();
        m_ScreenMgr->EnableStopGUIMenuItem();
        m_ScreenMgr->ShowScreen( vsp::VSP_MAIN_SCREEN );
        m_ScreenMgr->APIShowScreensImplementation();
        Fl::lock();
        m_ScreenMgr->SetEventLoopRunning( true );
        while( m_ScreenMgr->CheckRunGui() )
        {
            Fl::wait( 1e20 );
        }
        Fl::wait( 0.01 );
        m_ScreenMgr->SetEventLoopRunning( false );
        Fl::unlock();
    }
#endif

}

// In a multi-threaded environment, this uses Fl::awake() to make it safe to run from a secondary thread.
void GuiInterface::StopGUI()
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->APIHideScreens();     // Runs in main thread, is blocking.
        m_ScreenMgr->SetRunGui( false ); // Safe from secondary thread.
        // The loop ends at its next wake; console text sent from here on has nothing to show it.
        m_ScreenMgr->SetEventLoopRunning( false );
    }
#endif
}


// In a multi-threaded environment, this uses Fl::awake() to make it safe to run from a secondary thread.
void GuiInterface::PopupMsg( const std::string &message )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->Alert( message );
    }
#endif

}

void GuiInterface::UpdateGUI()
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        if ( m_ScreenMgr->IsEventLoopRunning() )
        {
            m_ScreenMgr->APIUpdateGUI();
        }
    }
#endif
}

// In a multi-threaded environment, this is safe to run from a secondary thread.
void GuiInterface::Lock()
{
#ifdef VSP_USE_FLTK
    Fl::lock();
#endif
}

// In a multi-threaded environment, this is safe to run from a secondary thread.
void GuiInterface::Unlock()
{
#ifdef VSP_USE_FLTK
    Fl::unlock();
#endif
}

bool GuiInterface::IsEventLoopRunning() const
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        return m_ScreenMgr->IsEventLoopRunning();
    }
#endif
    return false;
}

void GuiInterface::ScreenGrab( const std::string &fname, int w, int h, bool transparentBG, bool autocrop )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->APIScreenGrab( fname, w, h, transparentBG, autocrop );
    }
#endif
}

bool GuiInterface::VectorScreenGrab( const std::string & fname, int filetype, bool autocrop, bool scaletopage, double pagewidth, double pageheight, int pageunits )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        return m_ScreenMgr->APIVectorScreenGrab( fname, filetype, autocrop, scaletopage, pagewidth, pageheight, pageunits );
    }
#endif
    return true;
}

// In a multi-threaded environment, this is safe to run from a secondary thread.
void GuiInterface::SetViewAxis( bool vaxis )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        MainVSPScreen* main = dynamic_cast < MainVSPScreen * >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );
        if( main )
        {
            main->SetViewAxis( vaxis );
        }
    }
#endif
}

// In a multi-threaded environment, this is safe to run from a secondary thread.
void GuiInterface::SetShowBorders( bool brdr )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        MainVSPScreen* main = dynamic_cast < MainVSPScreen * >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );
        if( main )
        {
            main->SetShowBorders( brdr );
        }
    }
#endif
}

// In a multi-threaded environment, this is safe to run from a secondary thread.
void GuiInterface::SetBackground( double r, double g, double b )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        MainVSPScreen* main = dynamic_cast < MainVSPScreen * >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );
        if( main )
        {
            main->SetBackground( r, g, b );
        }
    }
#endif
}

void GuiInterface::SetView( int viewport, int view )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        MainVSPScreen* main = dynamic_cast < MainVSPScreen * >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );
        if( main )
        {
            main->SetView( viewport, main->ConvertViewEnums( view ) );
        }
    }
#endif
}

void GuiInterface::SetAllViews( int view )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        MainVSPScreen* main = dynamic_cast < MainVSPScreen * >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );
        if( main )
        {
            main->SetAllViews( main->ConvertViewEnums( view ) );
        }
    }
#endif
}

void GuiInterface::FitAllViews()
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        MainVSPScreen* main = dynamic_cast < MainVSPScreen * >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );
        if( main )
        {
            main->FitView( true );
        }
    }
#endif
}

void GuiInterface::ResetViews()
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        MainVSPScreen* main = dynamic_cast < MainVSPScreen * >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );
        if( main )
        {
            main->ResetViews();
        }
    }
#endif
}

void GuiInterface::SetWindowLayout( int r, int c )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        MainVSPScreen* main = dynamic_cast < MainVSPScreen * >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );
        if( main )
        {
            main->SetWindowLayout( r, c );
        }
    }
#endif
}

// In a multi-threaded environment, this uses Fl::awake() to make it safe to run from a secondary thread.
void GuiInterface::EnableStopGUIMenuItem()
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->EnableStopGUIMenuItem();
    }
#endif
}

// In a multi-threaded environment, this uses Fl::awake() to make it safe to run from a secondary thread.
void GuiInterface::DisableStopGUIMenuItem()
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->DisableStopGUIMenuItem();
    }
#endif
}

// In a multi-threaded environment, this is safe to run from a secondary thread.
void GuiInterface::SetGUIElementDisable( int e, bool state )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->SetGUIElementDisable( e, state );
    }
#endif
}

// In a multi-threaded environment, this is safe to run from a secondary thread.
void GuiInterface::SetGUIScreenDisable( int s, bool state )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->SetGUIScreenDisable( s, state );
    }
#endif
}

// In a multi-threaded environment, this is safe to run from a secondary thread.
void GuiInterface::SetGeomScreenDisable( int s, bool state )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->SetGeomScreenDisable( s, state );
    }
#endif
}

void GuiInterface::HideScreen ( int s )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->APIHideScreen( s );
    }
#endif
}

void GuiInterface::ShowScreen( int s )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->APIShowScreen( s );
    }
#endif
}

void GuiInterface::SetWindowMode( int mode )
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        m_ScreenMgr->APISetWindowMode( mode );
    }
#endif
}

int GuiInterface::GetWindowMode()
{
#ifdef VSP_USE_FLTK
    if ( m_ScreenMgr )
    {
        return m_ScreenMgr->GetWindowMode();
    }
#endif
    return vsp::WINDOW_MODE_FREE;
}
