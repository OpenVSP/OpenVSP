//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// VehicleMgr.h: interface for the Vehicle Class and Vehicle Mgr Singleton.
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#if !defined(SCREENMGR__INCLUDED_)
#define SCREENMGR__INCLUDED_

#include <FL/Fl_Native_File_Chooser.H>

#include "ScreenBase.h"
#include "MessageMgr.h"
#include "PickSetScreen.h"
#include "APIDefines.h"
#include "GuiDevice.h"

#include <vector>
#include <string>
#include <mutex>
#include <condition_variable>

class Vehicle;

//==== ScreenMgr ====//
class ScreenMgr : MessageBase
{
public:
    // The main menu, whose shortcuts the global handler runs from every window
    static void SetMainMenu( Fl_Menu_* menu );

    ScreenMgr( Vehicle* vPtr );
    virtual ~ScreenMgr();

    virtual void FirstShow();

    virtual void ShowScreen( int id );
    // Shows the screen, opening it beside another one
    void ShowScreenBeside( int id, VspScreen* other );
    virtual void HideScreen( int id );
    virtual Vehicle* GetVehiclePtr()
    {
        return m_VehiclePtr;
    }
    virtual Geom* GetCurrGeom();
    virtual void SetUpdateFlag( bool flag );
    virtual void ForceUpdate();
    virtual void Alert( const string &message );

    void LaunchSystemDefaultBrowser( const string &url );
    void HelpSystemDefaultBrowser( const string &file );

    string FileChooser( const string &title, const string &filter, int mode = vsp::OPEN, const string &preset_fname = string(), const string &dir = string() );

    PickSetScreen* GetPickSetScreen()
    {
        return (PickSetScreen *)m_ScreenVec[vsp::VSP_PICK_SET_SCREEN];
    }

    /*!
    * Get Screen from id.  If id does not exist, return nullptr.
    */
    VspScreen* GetScreen( int id );
    vector < VspScreen* > GetAllScreens();

    virtual void MessageCallback( const MessageBase* from, const MessageData& data );

    // Show the console text other threads have left for the main thread.
    void ShowPendingText();

    // Whether the main thread is running FLTK's event loop.  Safe from any thread.
    bool IsEventLoopRunning();
    void SetEventLoopRunning( bool running );


    bool CheckRunGui();
    void SetRunGui( bool r );
    void EnableStopGUIMenuItem();
    void DisableStopGUIMenuItem();
    void EnableExitMenuItem();
    void DisableExitMenuItem();

    void APIHideScreensImplementation();
    void APIShowScreensImplementation();
    void APIHideScreens();
    void APIShowScreens();

    void APIHideScreenImplementation( int s );
    void APIShowScreenImplementation( int s );
    void APIHideScreen( int s );
    void APIShowScreen( int s );

    // Change the window mode for this session, from any thread; the preference is left as it is.
    void APISetWindowModeImplementation( int mode );
    void APISetWindowMode( int mode );

    void APIUpdateGUIImplementation();
    void APIUpdateGUI();

    void APIScreenGrabImplementation( const string & fname, int w, int h, bool transparentBG, bool autocrop );
    void APIScreenGrab( const string & fname, int w, int h, bool transparentBG, bool autocrop );

    bool APIVectorScreenGrabImplementation( const string & fname, int filetype, bool autocrop, bool scaletopage, double pagewidth, double pageheight, int pageunits );
    bool APIVectorScreenGrab( const string & fname, int filetype, bool autocrop, bool scaletopage, double pagewidth, double pageheight, int pageunits );

    bool IsGUIElementDisabled( int e ) const;
    void SetGUIElementDisable( int e, bool state );
    bool IsGUIScreenDisabled( int s ) const;
    void SetGUIScreenDisable( int s, bool state );
    bool IsGeomScreenDisabled( int s ) const;
    void SetGeomScreenDisable( int s, bool state );

    bool m_ShowPlotScreenOnce;

    mutex m_TaskMutex;
    condition_variable m_TaskCV;
    bool m_TaskComplete;

    void LoadSetChoice( Choice &choice, const int &selected, bool includeNone = false, int istart = 0 );
    void LoadSetChoice( const vector < Choice* > &choicevec, const vector <int> &selectedvec, bool includeNone = false, int istart = 0 );
    void LoadSetChoice( const vector < Choice* > &choicevec, const vector <string> &selectedIDvec, bool includeNone = false, int istart = 0 );

    void LoadModeChoice( Choice & choice, vector < string > &modeIDVec, int selected );
    void LoadModeChoice( Choice & choice, vector < string > &modeIDVec, const string &selModeID );

    void LoadModeChoice( const vector < Choice* > &choicevec, vector < string > &modeIDVec, const vector <string> &selModeIDvec );

    // Whether the place the Geom screens share is still the one against the Geom Browser's panel, not one they were moved to
    bool GeomScreensByBrowser();
    // Makes the place against the panel the one the Geom screens share, and moves those shown there
    void PlaceGeomScreensByBrowser();

    // Writes images of the screens for testing and documentation; see ScreenDumper::Dump
    int DumpScreens( int screen, int geom_screen, const string &dir, double scale );

    // Screens shown as windows of their own, or inside the main window over the 3D view: a vsp::WINDOW_MODE
    void SetWindowMode( int mode );
    int GetWindowMode()
    {
        return m_WindowMode;
    }
    // The window mode kept in the user's preferences, which VSP starts in
    static int GetWindowModePref();
    static void SetWindowModePref( int mode );

protected:

    void Init();

    static int GlobalHandler(int event);

    bool m_UpdateFlag;
    virtual void UpdateAllScreens();

    Vehicle* m_VehiclePtr;
    vector< VspScreen* > m_ScreenVec;
    vector< bool > m_APIScreenOpenVec;

    string NativeFileChooser( const string &title, const string &filter, int mode = vsp::OPEN, const string &preset_fname = string(), const string &dir = string() );
    Fl_Native_File_Chooser * m_NativeFileChooser;

    virtual void TimerCB();
    static void StaticTimerCB( void* data )
    {
        static_cast< ScreenMgr* >( data )->TimerCB();
    }

    bool m_RunGUI;

    // Console text sent from threads other than the main one, waiting for the timer to show it.  The text is
    // kept only while the event loop runs, since nothing shows it otherwise; the mutex guards both.
    mutex m_PendingTextMutex;
    vector < MessageData > m_PendingText;
    bool m_EventLoopRunning;

    unsigned long m_UpdateCount;

    vector < bool > m_DisabledGUIElements;
    vector < bool > m_DisabledGUIScreens;
    vector < bool > m_DisabledGeomScreens;

    // Every screen with a window but the main one, the Geom screens included
    void GetWindowScreens( vector< VspScreen* > &screens );
    void GetShownGeomScreens( vector< VspScreen* > &screens );
    // The place against the Geom Browser's panel, by the upper-right corner as the Geom screens share it
    void GetPlaceByBrowser( int &right, int &y );
    void KeepBrowsersInPanel( bool keep );

    int m_WindowMode;
};


#endif // !defined(SCREENMGR__INCLUDED_)
