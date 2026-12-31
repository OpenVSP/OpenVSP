//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//
// Programmatic main GUI window
// Rob McDonald
//
//////////////////////////////////////////////////////////////////////

#ifdef WIN32
#undef _HAS_STD_BYTE
#define _HAS_STD_BYTE 0
#endif

#include <cmath>
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <functional>

#include "main.h"
#include "MainVSPScreen.h"
#include "NavIcons.h"
#include "PlotNav.h"
#include "ToolbarIcons.h"
#include "MainGLWindow.h"
#include "VspCaptiveWindow.h"
#include "VspSidePanel.h"
#include "ScreenMgr.h"
#include "GraphicEngine.h"
#include "Display.h"
#include "Camera.h"
#include "LayoutMgr.h"
#include "Viewport.h"
#include "Background.h"
#include <FL/fl_ask.H>
#include <FL/fl_draw.H>
#include <FL/Fl_Menu_Item.H>
#include <FL/Fl_Preferences.H>
#include "CloneDeleteDialog.h"
#include "ManageCORScreen.h"
#include "ManageGeomScreen.h"
#include "ManageViewScreen.h"
#include "UnitConversion.h"
#include "FileUtil.h"
#include "GesturePlayer.h"

#include "CfdMeshScreen.h"
#include "GeometryAnalysisScreen.h"
#include "ParmMgr.h"
#include "SurfaceIntersectionScreen.h"
#include "StructScreen.h"
#include "StructAssemblyScreen.h"
#include "Geom.h"
#include "Vehicle.h"
#include "VehicleMgr.h"
#include "APIDefines.h"
#include "BndBox.h"
#include "Common.h"
#include "DrawObj.h"
#include "Matrix4d.h"
#include "NavController.h"
#include "OpenGLHeaders.h"
#include "Parm.h"
#include "PickSetScreen.h"
#include "VSPWindow.h"
#include "VspUtil.h"

using namespace vsp;

using namespace vsp;

#ifdef __APPLE__
// The hidden Ctrl items of the Edit menu: in a text field Ctrl with X, C or V edits the text; elsewhere it is the menu's
// Cut, Copy or Paste
static void CtrlCutCB( Fl_Widget *w, void* data )
{
    if ( !VSP_Window::TextEditKey( 'x' ) )
    {
        ActionMenuItem::staticActionCB( w, data );
    }
}

static void CtrlCopyCB( Fl_Widget *w, void* data )
{
    if ( !VSP_Window::TextEditKey( 'c' ) )
    {
        ActionMenuItem::staticActionCB( w, data );
    }
}

static void CtrlPasteCB( Fl_Widget *w, void* data )
{
    if ( !VSP_Window::TextEditKey( 'v' ) )
    {
        ActionMenuItem::staticActionCB( w, data );
    }
}
#endif

//==== Constructor ====//
MainVSPScreen::MainVSPScreen( ScreenMgr* mgr ) : ActionScreen( mgr )
{
    m_FLTK_Window = nullptr;
    m_GlWin = nullptr;
    m_CaptiveLayer = nullptr;
    m_SidePanel = nullptr;
    m_DumpName = "Main";

    m_ShowXYZArrow = true;
    m_ShowBorder = true;

    int x, y, w, h;
    w = 500;
    h = 500;

    //==== Window ====//
    m_FLTK_Window = new VSP_Window( w, h );
    m_FLTK_Window->resizable( m_FLTK_Window );
    VspScreen::SetFlWindow( m_FLTK_Window );

    // On the screen under the mouse.  Before it is shown, a window's coordinates are taken in the scale of its
    // assigned screen, so the main window is assigned to this one.  It fills the work area once shown, when its
    // title bar and borders are known.
    int mx, my;
    Fl::get_mouse( mx, my );
    int screen = Fl::screen_num( mx, my );
    Fl::screen_work_area( x, y, w, h, screen );
    m_FLTK_Window->screen_num( screen );
    m_FLTK_Window->resize( x, y, w, h );

    m_FLTK_Window->callback( staticCloseCB, this );

    Fl_Group * grp = new Fl_Group( 0, 0, w, h );
    m_FLTK_Window->add( grp );
    m_GenLayout.SetGroupAndScreen( grp, this );

    m_MenuBar = m_GenLayout.AddFlMenuBar( 30 );
    ScreenMgr::SetMainMenu( m_MenuBar );

    m_NewMenuItem.Init( this, m_MenuBar, "File/New" );
    m_OpenMenuItem.Init( this, m_MenuBar, "File/Open..." );
    m_SaveMenuItem.Init( this, m_MenuBar, "File/Save...", FL_COMMAND + 's' );
    m_SaveAsMenuItem.Init( this, m_MenuBar, "File/Save As..." );
    m_SaveSetMenuItem.Init( this, m_MenuBar, "File/Save Set..." );
    m_InsertMenuItem.Init( this, m_MenuBar, "File/Insert..." );
    m_ImportMenuItem.Init( mgr, m_MenuBar, "File/Import...", vsp::VSP_IMPORT_SCREEN );
    m_ExportMenuItem.Init( mgr, m_MenuBar, "File/Export...", vsp::VSP_EXPORT_SCREEN );
    // m_SetTempDirMenuItem.Init( this, m_MenuBar, "File/Set Temp Dir..." );
    m_RunScriptMenuItem.Init( this, m_MenuBar, "File/Run Script..." );
    m_PreferencesMenuItem.Init( mgr, m_MenuBar, "File/Preferences...", vsp::VSP_PREFERENCES_SCREEN );
    m_ExitMenuItem.Init( this, m_MenuBar, "File/Exit" );
    m_StopGUIMenuItem.Init( this, m_MenuBar, "File/Stop GUI" );
    m_StopGUIMenuItem.Hide();

    m_UndoMenuItem.Init( this, m_MenuBar, "Edit/Undo Parameter Change", FL_COMMAND + 'z' );
    m_CutMenuItem.Init( this, m_MenuBar, "Edit/Cut", FL_COMMAND + 'x' );
    m_CopyMenuItem.Init( this, m_MenuBar, "Edit/Copy", FL_COMMAND + 'c' );
    m_PasteMenuItem.Init( this, m_MenuBar, "Edit/Paste", FL_COMMAND + 'v' );
#ifdef __APPLE__
    // Ctrl as well as Cmd.  The system menu bar matches its shortcuts against the key itself, so
    // these are hidden items, which FLTK takes instead.  They cover the main menu; VSP_Window::handle
    // covers the Cmd shortcuts of a window's own widgets.
    m_MenuBar->add( "Edit/Cut (Ctrl)", FL_CTRL + 'x', CtrlCutCB, &m_CutMenuItem, FL_MENU_INVISIBLE );
    m_MenuBar->add( "Edit/Copy (Ctrl)", FL_CTRL + 'c', CtrlCopyCB, &m_CopyMenuItem, FL_MENU_INVISIBLE );
    m_MenuBar->add( "Edit/Paste (Ctrl)", FL_CTRL + 'v', CtrlPasteCB, &m_PasteMenuItem, FL_MENU_INVISIBLE );
#endif
    m_DeleteMenuItem.Init( this, m_MenuBar, "Edit/Delete" );
    m_SelAllMenuItem.Init( this, m_MenuBar, "Edit/Select All", FL_COMMAND + 'a' );
    m_PickMenuItem.Init( this, m_MenuBar, "Edit/Toggle Pick Mode", 'p' );

    m_OneMenuItem.Init( this, m_MenuBar, "Window/One" );
    m_FourMenuItem.Init( this, m_MenuBar, "Window/Four" );
    m_TwoHMenuItem.Init( this, m_MenuBar, "Window/Two Horizontal" );
    m_TwoVMenuItem.Init( this, m_MenuBar, "Window/Two Vertical" );
    m_BackgroundMenuItem.Init( mgr, m_MenuBar, "Window/Background...", vsp::VSP_BACKGROUND_SCREEN );
    m_Background3DMenuItem.Init( mgr, m_MenuBar, "Window/3D Background...", vsp::VSP_BACKGROUND3D_SCREEN );
    m_ScreenshotMenuItem.Init( mgr, m_MenuBar, "Window/Screenshot...", vsp::VSP_SCREENSHOT_SCREEN );
    m_VectorScreenshotMenuItem.Init( mgr, m_MenuBar, "Window/Vector Screenshot...", vsp::VSP_VECTOR_SCREENSHOT_SCREEN );
    m_AxisMenuItem.Init( this, m_MenuBar, "Window/Axis Toggle" );
    m_AxisMenuItem.Update( m_ShowXYZArrow );
    m_BorderMenuItem.Init( this, m_MenuBar, "Window/Border Toggle" );
    m_BorderMenuItem.Update( m_ShowBorder );
    m_ToolbarMenuItem.Init( this, m_MenuBar, "Window/Toolbar" );

    m_TopMenuItem.Init( this, m_MenuBar, "View/Top", FL_F + 5 );
    m_FrontMenuItem.Init( this, m_MenuBar, "View/Front", FL_F + 6 );
    m_LeftSideMenuItem.Init( this, m_MenuBar, "View/Left", FL_F + 7 );
    m_LeftIsoMenuItem.Init( this, m_MenuBar, "View/Left Iso", FL_F + 8 );
    m_BottomMenuItem.Init( this, m_MenuBar, "View/Bottom", FL_F + 9 );
    m_RearMenuItem.Init( this, m_MenuBar, "View/Rear", FL_F + 10 );
    m_RightSideMenuItem.Init( this, m_MenuBar, "View/Right", FL_F + 11 );
    m_RightIsoMenuItem.Init( this, m_MenuBar, "View/Right Iso", FL_F + 12 );
    m_TurntableMenuItem.Init( this, m_MenuBar, "View/Turntable Rotation", 't' );
    m_BallMenuItem.Init( this, m_MenuBar, "View/Ball Rotation", 'b' );
    m_ZUpMenuItem.Init( this, m_MenuBar, "View/Z Up", 'z' );
    m_ZoomBoxMenuItem.Init( this, m_MenuBar, "View/Zoom Box", 'w' );
    if ( VSPGUI::NavDevice::IsBuilt() )
    {
        m_DeviceMenuItem.Init( this, m_MenuBar, "View/Rotatrix Trackball", 'd' );
        m_PivotLockMenuItem.Init( this, m_MenuBar, "View/Lock Rotatrix Pivot", 'l' );
    }
    m_SetCORMenuItem.Init( this, m_MenuBar, "View/Set Rotation Center", 'r' );
    m_SetVNMenuItem.Init( this, m_MenuBar, "View/View Normal To", 'n' );
    m_AlignGeomMenuItem.Init( this, m_MenuBar, "View/View Front Of", 'x' );
    m_CenterMenuItem.Init( this, m_MenuBar, "View/Center", 'c' );
    m_CenterAllMenuItem.Init( this, m_MenuBar, "View/Center All", 'C' );
    m_FitViewMenuItem.Init( this, m_MenuBar, "View/Fit On Screen", 'f' );
    m_FitAllViewMenuItem.Init( this, m_MenuBar, "View/Fit All On Screen", 'F' );
    m_ResetAllViewMenuItem.Init( this, m_MenuBar, "View/Reset All", 'R' );
    m_AdjustMenuItem.Init( mgr, m_MenuBar, "View/Adjust...", vsp::VSP_VIEW_SCREEN );
    // m_AntialiasMenuItem.Init( this, m_MenuBar, "View/New" );

    m_GeomMenuItem.Init( mgr, m_MenuBar, "Model/Geometry...", vsp::VSP_MANAGE_GEOM_SCREEN, vsp::VSP_NERF_MANAGE_GEOM_SCREEN );
    m_SetEditMenuItem.Init( mgr, m_MenuBar, "Model/Set Editor...", vsp::VSP_SET_EDITOR_SCREEN );
    m_VarPresetMenuItem.Init( mgr, m_MenuBar, "Model/Variable Presets...", vsp::VSP_VAR_PRESET_SCREEN );
    m_ModeEditMenuItem.Init( mgr, m_MenuBar, "Model/Mode Editor...", vsp::VSP_MODE_EDITOR_SCREEN );
    m_LinkMenuItem.Init( mgr, m_MenuBar, "Model/Link...", vsp::VSP_PARM_LINK_SCREEN );
    m_DesVarMenuItem.Init( mgr, m_MenuBar, "Model/Design Variables...", vsp::VSP_DESIGN_VAR_SCREEN );
    m_LabelMenuItem.Init( mgr, m_MenuBar, "Model/Measure...", vsp::VSP_MEASURE_SCREEN );
    m_LightMenuItem.Init( mgr, m_MenuBar, "Model/Lighting...", vsp::VSP_LIGHTING_SCREEN );
    m_ClipMenuItem.Init( mgr, m_MenuBar, "Model/Clipping...", vsp::VSP_CLIPPING_SCREEN );
    m_TextureMenuItem.Init( mgr, m_MenuBar, "Model/Texture...", vsp::VSP_MANAGE_TEXTURE_SCREEN );
    m_AdvLinkMenuItem.Init( mgr, m_MenuBar, "Model/Adv Link...", vsp::VSP_ADV_LINK_SCREEN );
    m_UserParmMenuItem.Init( mgr, m_MenuBar, "Model/User Parms...", vsp::VSP_USER_PARM_SCREEN );
    m_AttributeMenuItem.Init( mgr, m_MenuBar, "Model/Attribute Explorer...", vsp::VSP_ATTRIBUTE_EXPLORER_SCREEN );
    m_VehNotesMenuItem.Init( mgr, m_MenuBar, "Model/Vehicle Notes...", vsp::VSP_VEH_NOTES_SCREEN );
    m_FitModelMenuItem.Init( mgr, m_MenuBar, "Model/Fit Model...", vsp::VSP_FIT_MODEL_SCREEN );
    m_SnapToMenuItem.Init( mgr, m_MenuBar, "Model/Snap To...", vsp::VSP_SNAP_TO_SCREEN );

    m_ResultsMenuItem.Init( mgr, m_MenuBar, "Analysis/Results...", vsp::VSP_RESULTS_VIEWER_SCREEN );
    m_CompGeomMenuItem.Init( mgr, m_MenuBar, "Analysis/CompGeom...", vsp::VSP_COMP_GEOM_SCREEN );
    m_PSliceMenuItem.Init( mgr, m_MenuBar, "Analysis/Planar Slice...", vsp::VSP_PSLICE_SCREEN );
    m_MassPropMenuItem.Init( mgr, m_MenuBar, "Analysis/Mass Prop...", vsp::VSP_MASS_PROP_SCREEN );
    m_ProjectionMenuItem.Init( mgr, m_MenuBar, "Analysis/Projected Area...", vsp::VSP_PROJECTION_SCREEN );
    m_InterferenceMenuItem.Init( mgr, m_MenuBar, "Analysis/Geometry Analysis...", vsp::VSP_GEOMETRY_ANALYSIS_SCREEN );
    m_DegenGeomMenuItem.Init( mgr, m_MenuBar, "Analysis/DegenGeom...", vsp::VSP_DEGEN_GEOM_SCREEN );
    m_SurfIntMenuItem.Init( mgr, m_MenuBar, "Analysis/Trimmed Surfaces...", vsp::VSP_SURFACE_INTERSECTION_SCREEN );
    m_CFDMeshMenuItem.Init( mgr, m_MenuBar, "Analysis/CFD Mesh...", vsp::VSP_CFD_MESH_SCREEN );

    m_StructMenuItem.Init( mgr, m_MenuBar, "Analysis/Structure/FEA Structure...", vsp::VSP_STRUCT_SCREEN );
    m_StructAssemblyMenuItem.Init( mgr, m_MenuBar, "Analysis/Structure/FEA Assembly...", vsp::VSP_STRUCT_ASSEMBLY_SCREEN );
    m_AeroStructMenuItem.Init( mgr, m_MenuBar, "Analysis/Structure/Aero Structural...", vsp::VSP_AERO_STRUCT_SCREEN );

    m_VSPAEROMenuItem.Init( mgr, m_MenuBar, "Analysis/Aero/VSPAERO...", vsp::VSP_VSPAERO_SCREEN );
    m_WaveDragMenuItem.Init( mgr, m_MenuBar, "Analysis/Aero/Wave Drag...", vsp::VSP_WAVEDRAG_SCREEN );
    m_ParasiteDragMenuItem.Init( mgr, m_MenuBar, "Analysis/Aero/Parasite Drag...", vsp::VSP_PARASITE_DRAG_SCREEN );


    m_AboutMenuItem.Init( mgr, m_MenuBar, "Help/About...", vsp::VSP_ABOUT_SCREEN );
    m_OnlineHelpMenuItem.Init( this, m_MenuBar, "Help/Help..." );
    // m_VersionMenuItem.Init( mgr, m_MenuBar, "Help/Check Latest Version...", ScreenMgr:: );

    // Add some hidden test menu entries.
    // m_TestParmMapMenuItem.Init( this, m_MenuBar, "Test/Test Parm Map..." );
    // m_TestParmContainerMapMenuItem.Init( this, m_MenuBar, "Test/Test ParmContainer Map..." );

    BoldEntries( "File" );
    BoldEntries( "Edit" );
    BoldEntries( "Window" );
    BoldEntries( "View" );
    BoldEntries( "Model" );
    BoldEntries( "Analysis" );
    BoldEntries( "Undo" );
    BoldEntries( "Help" );

    // The toolbar, under the menu bar, at the size last chosen.
    Fl_Preferences prefs( Fl_Preferences::USER, "openvsp.org", "VSP" );
    Fl_Preferences app( prefs, "Application" );
    app.get( "Toolbar_Size", m_ToolbarSize, TOOLBAR_MEDIUM );
    if ( m_ToolbarSize < TOOLBAR_HIDDEN || m_ToolbarSize > TOOLBAR_LARGE )
    {
        m_ToolbarSize = TOOLBAR_MEDIUM;
    }
    m_ShownToolbarSize = TOOLBAR_MEDIUM;
    m_ToolW = 0;
    m_ToolIcon = 0;
    m_Toolbar = nullptr;
    if ( m_ToolbarSize != TOOLBAR_HIDDEN )
    {
        m_ShownToolbarSize = m_ToolbarSize;
        m_Toolbar = BuildToolbar( m_GenLayout.GetX(), m_GenLayout.GetY(), m_GenLayout.GetW(), m_ToolbarSize );
        m_GenLayout.GetGroup()->add( m_Toolbar );
        m_GenLayout.AddY( m_Toolbar->h() );
    }

    int glh = m_GenLayout.GetRemainY() - GL_WINDOW_DY;
    int glw = m_GenLayout.GetW() - GL_WINDOW_DX;

    m_GlWin = new VSPGUI::VspGlWindow( m_GenLayout.GetX(), m_GenLayout.GetY(), glw, glh, mgr, DrawObj::VSP_MAIN_SCREEN );

    m_GenLayout.GetGroup()->add( m_GlWin );
    m_GenLayout.GetGroup()->resizable( m_GlWin );
    m_GenLayout.AddY( glh );

    VSPGUI::NavSettings nav_settings;
    nav_settings.Load();
    m_GlWin->GetNav().SetSettings( nav_settings );
    VSPGUI::SetPlotNavSettings( nav_settings );
    m_GlWin->GetNav().SetRotateMode( nav_settings.m_StartupRotateMode );

    m_DeviceButton = nullptr;
    m_SpaceMouseButton = nullptr;
    m_Strip = nullptr;
    m_DeviceIconOn = nullptr;
    m_DeviceIconOff = nullptr;
    m_NavDevice = new VSPGUI::NavDevice( m_GlWin );
    m_NavDevice->SetStatusCallback( NavDeviceStatusCB, this );
    VSPGUI::NavDevice * device = m_NavDevice;
    m_GlWin->m_ViewChangedCB = [device]()
    {
        device->ViewChanged();
    };
    if ( nav_settings.m_UseDevice )
    {
        m_NavDevice->Start();
    }

    m_SpaceMouse = new VSPGUI::SpaceMouse( m_GlWin );
    m_SpaceMouse->SetStatusCallback( SpaceMouseStatusCB, this );
    m_GlWin->GetNav().SetCommandCallback( NavCommandCB, this );
    if ( nav_settings.m_UseSpaceMouse )
    {
        m_SpaceMouse->Start();
    }

    // The bottom strip: the devices' buttons at the left keep their size; the file name and title
    // take the rest.
    int iconw = 30;
    int stripx = m_GenLayout.GetX();
    int stripy = m_GenLayout.GetY();
    int stripw = m_GenLayout.GetW();
    Fl_Group * strip = new Fl_Group( stripx, stripy, stripw, 20 );
    m_GenLayout.GetGroup()->add( strip );
    m_Strip = strip;

    int textx = stripx;
    if ( VSPGUI::NavDevice::IsBuilt() )
    {
        // Lit while the device is connected; opens its preferences.
        m_DeviceIconOn = MakeIcon( svg_trackball_icon );
        m_DeviceIconOff = m_DeviceIconOn->copy();
        m_DeviceIconOff->desaturate();
        m_DeviceIconOff->color_average( FL_BACKGROUND_COLOR, 0.4 );
        m_DeviceButton = new Fl_Button( textx, stripy, iconw, 20 );
        m_DeviceButton->image( m_DeviceIconOff );
        m_DeviceButton->callback( staticCB, this );
        m_DeviceButton->clear_visible_focus();
        textx += iconw;
    }

    // Shown only while a device is open, and the file name moves over to make room.
    int stretchx = textx;
    if ( VSPGUI::SpaceMouse::IsBuilt() )
    {
        m_SpaceMouseButton = new Fl_Button( textx, stripy, iconw, 20 );
        m_SpaceMouseButton->image( MakeIcon( svg_spacemouse_icon ) );
        m_SpaceMouseButton->callback( staticCB, this );
        m_SpaceMouseButton->clear_visible_focus();
        m_SpaceMouseButton->hide();
        stretchx += iconw;
    }

    int restw = stripx + stripw - textx;
    int filew = restw * 0.6;
    m_FileNameBox = new Fl_Box( textx, stripy, filew, 20, "File Name:" );
    m_FileNameBox->box(FL_EMBOSSED_FRAME);
    m_FileNameBox->labelsize(15);
    m_FileNameBox->align( Fl_Align( FL_ALIGN_CLIP | FL_ALIGN_RIGHT | FL_ALIGN_INSIDE ) );

    m_TitleBox = new Fl_Box( textx + filew, stripy, restw - filew, 20, VSPVERSION3 );
    m_TitleBox->box(FL_EMBOSSED_BOX);
    m_TitleBox->labeltype(FL_EMBOSSED_LABEL);
    m_TitleBox->labelsize(15);
    m_TitleBox->labelcolor(FL_DARK_BLUE);
    m_TitleBox->align(Fl_Align(FL_ALIGN_CLIP));

    // Only the file name and title stretch.
    Fl_Box * stretch = new Fl_Box( stretchx, stripy, stripx + stripw - stretchx, 20 );
    stretch->hide();
    strip->resizable( stretch );
    strip->end();

    UpdateDeviceButton();
    UpdateSpaceMouseButton();

    m_ToolbarMenuItem.Update( m_ToolbarSize != TOOLBAR_HIDDEN );
    UpdateToolbar();

    // Over the 3D view, after it, so the frames in it are drawn above the view
    Fl_Group* cur = Fl_Group::current();
    Fl_Group::current( nullptr );
    m_CaptiveLayer = new VspCaptiveLayer( m_GlWin->x(), m_GlWin->y(), m_GlWin->w(), m_GlWin->h() );
    m_SidePanel = new VspSidePanel( m_CaptiveLayer );
    Fl_Group::current( cur );

    // The Geom Browser's panel, where it was last put.
    app.get( "Geom_Browser_Place", m_BrowserPlace, BROWSER_DOCKED );
    if ( m_BrowserPlace != BROWSER_FLOATING )
    {
        m_BrowserPlace = BROWSER_DOCKED;
    }
    m_SidePanel->SetDocked( m_BrowserPlace == BROWSER_DOCKED );
    m_GenLayout.GetGroup()->add( m_CaptiveLayer );
    m_CaptiveLayer->SetView( m_GlWin );
    m_GenLayout.GetGroup()->resizable( m_CaptiveLayer );

    StartGesturePlayer( this );
}

MainVSPScreen::~MainVSPScreen()
{
    m_GlWin->m_ViewChangedCB = nullptr;
    delete m_SpaceMouse;
    delete m_NavDevice;
    delete m_GlWin;
}

// The toolbar's height, its buttons' width and its icons' size, for each of its sizes.
static const int TOOLBAR_HEIGHTS[] = { 0, 26, 32, 40 };
static const int TOOL_WIDTHS[] = { 0, 24, 30, 38 };
static const int TOOL_ICONS[] = { 0, 16, 22, 30 };

#ifdef __APPLE__
#define TOOL_CMD "Cmd"
#else
#define TOOL_CMD "Ctrl"
#endif

// What a toolbar button does.  Each stands for a menu command.
enum MainTool
{
    TOOL_NEW,
    TOOL_OPEN,
    TOOL_SAVE,
    TOOL_UNDO,
    TOOL_GEOMS,
    TOOL_PICK,
    TOOL_FIT,
    TOOL_FIT_ALL,
    TOOL_ZOOM_BOX,
    TOOL_CENTER,
    TOOL_VIEWS,
    TOOL_BALL,
    TOOL_TURNTABLE,
    TOOL_ZUP,
    TOOL_ROTATION_CENTER,
    TOOL_VIEW_NORMAL,
    TOOL_LAYOUT_1,
    TOOL_LAYOUT_2H,
    TOOL_LAYOUT_2V,
    TOOL_LAYOUT_4,
    TOOL_AXES,
    TOOL_BORDER,
    TOOL_SCREENSHOT,
    TOOL_VECTOR_SCREENSHOT,
    TOOL_PREFERENCES,
    TOOL_HELP
};

// A toolbar button with a faint raised edge, raised fully while the mouse is over it and pressed
// in while its command is on.  The edge sits one pixel in, so neighbors stay apart.  It never takes
// the keyboard focus, so keys keep reaching the 3D window.
class ToolButton : public Fl_Button
{
public:
    ToolButton( int x, int y, int w, int h ) : Fl_Button( x, y, w, h )
    {
        m_Hover = false;
        box( FL_FLAT_BOX );
        // A shade of the divider color, ( Fl_Color )12
        selection_color( fl_color_average( ( Fl_Color )12, FL_BACKGROUND_COLOR, 0.35f ) );
        clear_visible_focus();
    }

    virtual int handle( int event )
    {
        if ( event == FL_ENTER || event == FL_LEAVE )
        {
            m_Hover = ( event == FL_ENTER );
            redraw();
            Fl_Button::handle( event );
            return 1;
        }
        return Fl_Button::handle( event );
    }

    virtual void draw()
    {
        draw_box( FL_FLAT_BOX, color() );

        int bx = x() + 1;
        int by = y() + 1;
        int bw = w() - 2;
        int bh = h() - 2;

        if ( value() )
        {
            draw_box( FL_THIN_DOWN_BOX, bx, by, bw, bh, selection_color() );
        }
        else if ( m_Hover && active_r() )
        {
            draw_box( FL_THIN_UP_BOX, bx, by, bw, bh, color() );
        }
        else
        {
            // Light at the top and left, dark at the bottom and right, the corners left open
            fl_color( fl_color_average( FL_WHITE, color(), 0.5f ) );
            fl_xyline( bx + 1, by, bx + bw - 2 );
            fl_yxline( bx, by + 1, by + bh - 2 );
            fl_color( fl_color_average( FL_BLACK, color(), 0.25f ) );
            fl_xyline( bx + 1, by + bh - 1, bx + bw - 2 );
            fl_yxline( bx + bw - 1, by + 1, by + bh - 2 );
        }
        draw_label();
    }

private:
    bool m_Hover;
};

Fl_Group * MainVSPScreen::BuildToolbar( int x, int y, int w, int size )
{
    m_ToolW = TOOL_WIDTHS[ size ];
    m_ToolIcon = TOOL_ICONS[ size ];
    int h = TOOLBAR_HEIGHTS[ size ];

    Fl_Group * bar = new Fl_Group( x, y, w, h );
    bar->box( FL_FLAT_BOX );

    int bx = x + 4;
    int by = y + 1;

    AddToolButton( bx, by, h, TOOL_NEW, svg_tb_new, "New model" );
    AddToolButton( bx, by, h, TOOL_OPEN, svg_tb_open, "Open a model" );
    AddToolButton( bx, by, h, TOOL_SAVE, svg_tb_save, "Save (" TOOL_CMD "+S)" );
    AddToolButton( bx, by, h, TOOL_UNDO, svg_tb_undo, "Undo a parameter change (" TOOL_CMD "+Z)" );
    AddToolGap( bx, by, h );

    AddToolButton( bx, by, h, TOOL_GEOMS, svg_tb_geoms, "Geometry browser" );
    AddToolButton( bx, by, h, TOOL_PICK, svg_tb_pick, "Pick mode: click a Geom to select it (p)" );
    AddToolGap( bx, by, h );

    AddToolButton( bx, by, h, TOOL_FIT, svg_tb_fit, "Fit the selected Geoms on screen (f)" );
    AddToolButton( bx, by, h, TOOL_FIT_ALL, svg_tb_fit_all, "Fit everything on screen (F)" );
    AddToolButton( bx, by, h, TOOL_ZOOM_BOX, svg_tb_zoom_box, "Zoom box: drag a rectangle to fill the view (w)" );
    AddToolButton( bx, by, h, TOOL_CENTER, svg_tb_center, "Center on the selected Geoms (c)" );
    AddToolButton( bx, by, h, TOOL_VIEWS, svg_tb_views, "Standard views (F5 to F12)" );
    AddToolGap( bx, by, h );

    AddToolButton( bx, by, h, TOOL_BALL, svg_tb_ball, "Ball rotation: turn freely (b)" );
    AddToolButton( bx, by, h, TOOL_TURNTABLE, svg_tb_turntable, "Turntable rotation: keep Z upright (t)" );
    AddToolButton( bx, by, h, TOOL_ZUP, svg_tb_zup, "Turn the view until Z points up (z)" );
    AddToolButton( bx, by, h, TOOL_ROTATION_CENTER, svg_tb_rotation_center, "Rotation center: click on the model (r)" );
    AddToolButton( bx, by, h, TOOL_VIEW_NORMAL, svg_tb_view_normal, "View normal to the surface: click on the model (n)" );
    AddToolGap( bx, by, h );

    AddToolButton( bx, by, h, TOOL_LAYOUT_1, svg_tb_layout_1, "One view" );
    AddToolButton( bx, by, h, TOOL_LAYOUT_2H, svg_tb_layout_2h, "Two views, side by side" );
    AddToolButton( bx, by, h, TOOL_LAYOUT_2V, svg_tb_layout_2v, "Two views, one above the other" );
    AddToolButton( bx, by, h, TOOL_LAYOUT_4, svg_tb_layout_4, "Four views" );
    AddToolButton( bx, by, h, TOOL_AXES, svg_tb_axes, "Show the axes" );
    AddToolButton( bx, by, h, TOOL_BORDER, svg_tb_border, "Show the border of the selected view" );
    AddToolGap( bx, by, h );

    AddToolButton( bx, by, h, TOOL_SCREENSHOT, svg_tb_screenshot, "Screenshot" );
    AddToolButton( bx, by, h, TOOL_VECTOR_SCREENSHOT, svg_tb_vector_screenshot, "Vector screenshot: SVG or PDF" );

    // Preferences and help keep to the right as the window widens.
    int rx = x + w - 4 - 2 * m_ToolW;
    Fl_Box * stretch = new Fl_Box( bx, by, rx - bx, h - 2 );
    bar->resizable( stretch );
    AddToolButton( rx, by, h, TOOL_PREFERENCES, svg_tb_preferences, "Preferences: mouse, keyboard, toolbar and more" );
    AddToolButton( rx, by, h, TOOL_HELP, svg_tb_help, "Help" );

    bar->end();
    return bar;
}

void MainVSPScreen::AddToolButton( int & x, int y, int h, int action, const char * svg, const string & tip )
{
    ToolButton * b = new ToolButton( x, y, m_ToolW, h - 2 );

    Fl_SVG_Image * icon = new Fl_SVG_Image( nullptr, svg );
    icon->resize( m_ToolIcon, m_ToolIcon );
    b->image( icon );
    Fl_Image * grey = icon->copy();
    grey->desaturate();
    grey->color_average( FL_BACKGROUND_COLOR, 0.5 );
    b->deimage( grey );

    b->copy_tooltip( tip.c_str() );
    b->callback( staticToolCB, this );

    m_ToolButtons.push_back( b );
    m_ToolActions.push_back( action );
    x += m_ToolW;
}

// An etched rule between groups of buttons.
void MainVSPScreen::AddToolGap( int & x, int y, int h )
{
    Fl_Box * rule = new Fl_Box( x + 5, y + 3, 2, h - 8 );
    rule->box( FL_THIN_DOWN_BOX );
    rule->color( fl_rgb_color( 120, 120, 120 ) );
    x += 12;
}

void MainVSPScreen::UpdateToolbar()
{
    ManageGeomScreen * geomScreen = dynamic_cast < ManageGeomScreen * > ( m_ScreenMgr->GetScreen( vsp::VSP_MANAGE_GEOM_SCREEN ) );
    bool picking = geomScreen && geomScreen->IsPicking();
    int mode = m_GlWin->GetNav().GetRotateMode();
    VSPGraphic::LayoutMgr * layout = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr();
    int rows = layout->row();
    int cols = layout->column();

    for ( int i = 0; i < ( int )m_ToolButtons.size(); i++ )
    {
        int on = -1;
        switch ( m_ToolActions[i] )
        {
        case TOOL_PICK:
            on = picking;
            break;
        case TOOL_BALL:
            on = ( mode == VSPGUI::NAV_ROTATE_BALL );
            break;
        case TOOL_TURNTABLE:
            on = ( mode == VSPGUI::NAV_ROTATE_TURNTABLE );
            break;
        case TOOL_LAYOUT_1:
            on = ( rows == 1 && cols == 1 );
            break;
        case TOOL_LAYOUT_2H:
            on = ( rows == 1 && cols == 2 );
            break;
        case TOOL_LAYOUT_2V:
            on = ( rows == 2 && cols == 1 );
            break;
        case TOOL_LAYOUT_4:
            on = ( rows == 2 && cols == 2 );
            break;
        case TOOL_AXES:
            on = m_ShowXYZArrow;
            break;
        case TOOL_BORDER:
            on = m_ShowBorder;
            break;
        }

        if ( on >= 0 && m_ToolButtons[i]->value() != on )
        {
            m_ToolButtons[i]->value( on );
        }
    }
}

void MainVSPScreen::staticToolCB( Fl_Widget * w, void * data )
{
    static_cast < MainVSPScreen * > ( data )->ToolCB( w );
}

void MainVSPScreen::ToolCB( Fl_Widget * w )
{
    std::vector < Fl_Button * >::iterator it = std::find( m_ToolButtons.begin(), m_ToolButtons.end(), w );
    if ( it == m_ToolButtons.end() )
    {
        return;
    }

    switch ( m_ToolActions[ it - m_ToolButtons.begin() ] )
    {
    case TOOL_NEW:
        ActionCB( &m_NewMenuItem );
        break;
    case TOOL_OPEN:
        ActionCB( &m_OpenMenuItem );
        break;
    case TOOL_SAVE:
        ActionCB( &m_SaveMenuItem );
        break;
    case TOOL_UNDO:
        ActionCB( &m_UndoMenuItem );
        break;
    case TOOL_GEOMS:
        m_GeomMenuItem.ShowScreenCallBack( nullptr );
        break;
    case TOOL_PICK:
        ActionCB( &m_PickMenuItem );
        break;
    case TOOL_FIT:
        ActionCB( &m_FitViewMenuItem );
        break;
    case TOOL_FIT_ALL:
        ActionCB( &m_FitAllViewMenuItem );
        break;
    case TOOL_ZOOM_BOX:
        ActionCB( &m_ZoomBoxMenuItem );
        break;
    case TOOL_CENTER:
        ActionCB( &m_CenterMenuItem );
        break;
    case TOOL_VIEWS:
    {
        Fl_Menu_Item views[] =
        {
            { "Top", FL_F + 5, nullptr, &m_TopMenuItem },
            { "Front", FL_F + 6, nullptr, &m_FrontMenuItem },
            { "Left", FL_F + 7, nullptr, &m_LeftSideMenuItem },
            { "Left Iso", FL_F + 8, nullptr, &m_LeftIsoMenuItem },
            { "Bottom", FL_F + 9, nullptr, &m_BottomMenuItem },
            { "Rear", FL_F + 10, nullptr, &m_RearMenuItem },
            { "Right", FL_F + 11, nullptr, &m_RightSideMenuItem },
            { "Right Iso", FL_F + 12, nullptr, &m_RightIsoMenuItem },
            { nullptr }
        };
        const Fl_Menu_Item * picked = views->popup( w->x(), w->y() + w->h() );
        if ( picked )
        {
            ActionCB( picked->user_data() );
        }
        break;
    }
    case TOOL_BALL:
        ActionCB( &m_BallMenuItem );
        break;
    case TOOL_TURNTABLE:
        ActionCB( &m_TurntableMenuItem );
        break;
    case TOOL_ZUP:
        ActionCB( &m_ZUpMenuItem );
        break;
    case TOOL_ROTATION_CENTER:
        ActionCB( &m_SetCORMenuItem );
        break;
    case TOOL_VIEW_NORMAL:
        ActionCB( &m_SetVNMenuItem );
        break;
    case TOOL_LAYOUT_1:
        ActionCB( &m_OneMenuItem );
        break;
    case TOOL_LAYOUT_2H:
        ActionCB( &m_TwoHMenuItem );
        break;
    case TOOL_LAYOUT_2V:
        ActionCB( &m_TwoVMenuItem );
        break;
    case TOOL_LAYOUT_4:
        ActionCB( &m_FourMenuItem );
        break;
    case TOOL_AXES:
        ActionCB( &m_AxisMenuItem );
        break;
    case TOOL_BORDER:
        ActionCB( &m_BorderMenuItem );
        break;
    case TOOL_SCREENSHOT:
        m_ScreenshotMenuItem.ShowScreenCallBack( nullptr );
        break;
    case TOOL_VECTOR_SCREENSHOT:
        m_VectorScreenshotMenuItem.ShowScreenCallBack( nullptr );
        break;
    case TOOL_PREFERENCES:
        m_PreferencesMenuItem.ShowScreenCallBack( nullptr );
        break;
    case TOOL_HELP:
        ActionCB( &m_OnlineHelpMenuItem );
        break;
    }

    UpdateToolbar();
    m_ScreenMgr->SetUpdateFlag( true );
}

void MainVSPScreen::SetToolbarSize( int size )
{
    if ( size < TOOLBAR_HIDDEN || size > TOOLBAR_LARGE )
    {
        size = TOOLBAR_MEDIUM;
    }

    // The toolbar is built again at its new size, in the place above the 3D window.
    int oldh = 0;
    if ( m_Toolbar )
    {
        oldh = m_Toolbar->h();
        m_GenLayout.GetGroup()->remove( m_Toolbar );
        delete m_Toolbar;
        m_Toolbar = nullptr;
        m_ToolButtons.clear();
        m_ToolActions.clear();
    }

    int top = m_CaptiveLayer->y() - oldh;
    int newh = 0;
    if ( size != TOOLBAR_HIDDEN )
    {
        m_Toolbar = BuildToolbar( m_CaptiveLayer->x(), top, m_CaptiveLayer->w(), size );
        m_GenLayout.GetGroup()->add( m_Toolbar );
        newh = m_Toolbar->h();
        m_ShownToolbarSize = size;
    }
    m_ToolbarSize = size;

    // The layer, the 3D window under its windows, takes the rest.
    m_CaptiveLayer->resize( m_CaptiveLayer->x(), top + newh, m_CaptiveLayer->w(), m_CaptiveLayer->h() + oldh - newh );
    m_GenLayout.GetGroup()->init_sizes();
    m_FLTK_Window->redraw();

    Fl_Preferences prefs( Fl_Preferences::USER, "openvsp.org", "VSP" );
    Fl_Preferences app( prefs, "Application" );
    app.set( "Toolbar_Size", size );

    m_ToolbarMenuItem.Update( size != TOOLBAR_HIDDEN );
    UpdateToolbar();
}

int MainVSPScreen::GetToolbarSize()
{
    return m_ToolbarSize;
}

void MainVSPScreen::SetBrowserPlace( int place )
{
    if ( place != BROWSER_DOCKED )
    {
        place = BROWSER_FLOATING;
    }
    m_BrowserPlace = place;
    m_SidePanel->SetDocked( place == BROWSER_DOCKED );
    m_FLTK_Window->redraw();

    Fl_Preferences prefs( Fl_Preferences::USER, "openvsp.org", "VSP" );
    Fl_Preferences app( prefs, "Application" );
    app.set( "Geom_Browser_Place", place );
}

int MainVSPScreen::GetBrowserPlace()
{
    return m_BrowserPlace;
}

// An SVG icon sized for a bottom strip button.  It lives as long as the program.
Fl_SVG_Image * MainVSPScreen::MakeIcon( const char * svg )
{
    Fl_SVG_Image * icon = new Fl_SVG_Image( nullptr, svg );
    icon->resize( 18, 18 );
    return icon;
}

void MainVSPScreen::UpdateDeviceButton()
{
    if ( !m_DeviceButton )
    {
        return;
    }

    m_DeviceTip = "Rotatrix 3D trackball: " + m_NavDevice->GetStatus() + ".  Click for its preferences.";
    m_DeviceButton->tooltip( m_DeviceTip.c_str() );
    if ( m_NavDevice->IsAvailable() )
    {
        m_DeviceButton->image( m_DeviceIconOn );
    }
    else
    {
        m_DeviceButton->image( m_DeviceIconOff );
    }
    m_DeviceButton->redraw();
    m_DeviceMenuItem.Update( m_GlWin->GetNav().GetSettings().m_UseDevice );
    m_PivotLockMenuItem.Update( m_NavDevice->IsPivotLocked() );
}

void MainVSPScreen::UpdateSpaceMouseButton()
{
    if ( !m_SpaceMouseButton )
    {
        return;
    }

    m_SpaceMouseTip = "SpaceMouse: " + m_SpaceMouse->GetStatus() + ".  Click for its preferences.";
    m_SpaceMouseButton->tooltip( m_SpaceMouseTip.c_str() );

    bool show = m_SpaceMouse->IsAvailable() || m_SpaceMouse->IsDenied();
    if ( show == ( m_SpaceMouseButton->visible() != 0 ) )
    {
        return;
    }

    // The file name starts after the button while it is shown, and where it is otherwise.
    int filex = m_SpaceMouseButton->x();
    int filer = m_FileNameBox->x() + m_FileNameBox->w();
    if ( show )
    {
        m_SpaceMouseButton->show();
        filex += m_SpaceMouseButton->w();
    }
    else
    {
        m_SpaceMouseButton->hide();
    }
    m_FileNameBox->resize( filex, m_FileNameBox->y(), filer - filex, m_FileNameBox->h() );
    m_Strip->init_sizes();
    m_Strip->redraw();
}

void MainVSPScreen::SpaceMouseStatusCB( void * data )
{
    MainVSPScreen * screen = ( MainVSPScreen * )data;

    screen->UpdateSpaceMouseButton();

    // Of the screens, only the preferences show it.
    VspScreen * prefs = screen->m_ScreenMgr->GetScreen( vsp::VSP_PREFERENCES_SCREEN );
    if ( prefs && prefs->IsShown() )
    {
        prefs->Update();
    }
}

void MainVSPScreen::NavCommandCB( int action, void * data )
{
    MainVSPScreen * screen = ( MainVSPScreen * )data;
    screen->NavCommand( action );
    screen->m_ScreenMgr->SetUpdateFlag( true );
}

void MainVSPScreen::NavCommand( int action )
{
    VSPGUI::NavSettings settings = m_GlWin->GetNav().GetSettings();

    switch ( action )
    {
    case VSPGUI::NAV_FIT:
        FitView( false );
        break;
    case VSPGUI::NAV_PREFERENCES:
        ShowSpaceMousePreferences();
        break;
    case VSPGUI::NAV_VIEW_TOP:
        SetView( VSPGraphic::Common::VSP_CAM_TOP );
        break;
    case VSPGUI::NAV_VIEW_FRONT:
        SetView( VSPGraphic::Common::VSP_CAM_FRONT );
        break;
    case VSPGUI::NAV_VIEW_LEFT:
        SetView( VSPGraphic::Common::VSP_CAM_LEFT );
        break;
    case VSPGUI::NAV_VIEW_RIGHT:
        SetView( VSPGraphic::Common::VSP_CAM_RIGHT );
        break;
    case VSPGUI::NAV_VIEW_BOTTOM:
        SetView( VSPGraphic::Common::VSP_CAM_BOTTOM );
        break;
    case VSPGUI::NAV_VIEW_REAR:
        SetView( VSPGraphic::Common::VSP_CAM_REAR );
        break;
    case VSPGUI::NAV_VIEW_LEFT_ISO:
        SetView( VSPGraphic::Common::VSP_CAM_LEFT_ISO );
        break;
    case VSPGUI::NAV_VIEW_RIGHT_ISO:
        SetView( VSPGraphic::Common::VSP_CAM_RIGHT_ISO );
        break;
    case VSPGUI::NAV_ROLL_CW:
        m_GlWin->GetNav().RollView( -0.5 * M_PI );
        break;
    case VSPGUI::NAV_ROLL_CCW:
        m_GlWin->GetNav().RollView( 0.5 * M_PI );
        break;
    case VSPGUI::NAV_Z_UP:
        LevelZUp();
        break;
    case VSPGUI::NAV_DEVICE_ROTATE:
        settings.m_SpaceMouseRotate = !settings.m_SpaceMouseRotate;
        KeepNavSettings( settings );
        break;
    case VSPGUI::NAV_DEVICE_MOVE:
        settings.m_SpaceMouseMove = !settings.m_SpaceMouseMove;
        KeepNavSettings( settings );
        break;
    case VSPGUI::NAV_DEVICE_DOMINANT:
        settings.m_SpaceMouseDominant = !settings.m_SpaceMouseDominant;
        KeepNavSettings( settings );
        break;
    case VSPGUI::NAV_DEVICE_FASTER:
        settings.StepSpaceMouseSpeed( 1 );
        KeepNavSettings( settings );
        break;
    case VSPGUI::NAV_DEVICE_SLOWER:
        settings.StepSpaceMouseSpeed( -1 );
        KeepNavSettings( settings );
        break;
    default:
        break;
    }
}

void MainVSPScreen::KeepNavSettings( const VSPGUI::NavSettings & settings )
{
    settings.Save();
    SetNavSettings( settings );
    UpdateDeviceButton();

    VspScreen * prefs = m_ScreenMgr->GetScreen( vsp::VSP_PREFERENCES_SCREEN );
    if ( prefs && prefs->IsShown() )
    {
        prefs->Show();
    }
}

void MainVSPScreen::ShowSpaceMousePreferences()
{
    m_ScreenMgr->ShowScreen( vsp::VSP_PREFERENCES_SCREEN );
    TabScreen * prefs = dynamic_cast < TabScreen * > ( m_ScreenMgr->GetScreen( vsp::VSP_PREFERENCES_SCREEN ) );
    if ( !prefs )
    {
        return;
    }

    // The SpaceMouse's tab, or the 3D View tab in a build without one.
    Fl_Group * tab = prefs->GetTab( 1 );
    for ( int i = 0; prefs->GetTab( i ); i++ )
    {
        const char * label = prefs->GetTab( i )->label();
        if ( label && std::string( label ) == "SpaceMouse" )
        {
            tab = prefs->GetTab( i );
        }
    }
    prefs->GetTabs()->value( tab );
    prefs->GetFlWindow()->redraw();
}

void MainVSPScreen::ShowDevicePreferences()
{
    m_ScreenMgr->ShowScreen( vsp::VSP_PREFERENCES_SCREEN );
    TabScreen * prefs = dynamic_cast < TabScreen * > ( m_ScreenMgr->GetScreen( vsp::VSP_PREFERENCES_SCREEN ) );
    if ( prefs )
    {
        prefs->GetTabs()->value( prefs->GetTab( 1 ) );
        prefs->GetFlWindow()->redraw();
    }
}

void MainVSPScreen::NavDeviceStatusCB( void * data )
{
    MainVSPScreen * screen = ( MainVSPScreen * )data;
    screen->UpdateDeviceButton();

    // Of the screens, only the preferences show it.
    VspScreen * prefs = screen->m_ScreenMgr->GetScreen( vsp::VSP_PREFERENCES_SCREEN );
    if ( prefs && prefs->IsShown() )
    {
        prefs->Update();
    }
}

//==== Show Main VSP Screen ====//
void MainVSPScreen::Show()
{
    if ( m_FLTK_Window )
    {
        ActionScreen::Show();
    }

    if ( m_GlWin )
    {
        m_GlWin->show();
        // Showing the view leaves it drawn above the windows in the layer, which belong over it
        if ( m_CaptiveLayer )
        {
            m_CaptiveLayer->Restack();
        }
    }
}

// The window's title bar and borders, as the system draws them: the width of the border at each side and below, and
// the height above
void MainVSPScreen::GetDecoration( int &side, int &top )
{
    side = ( m_FLTK_Window->decorated_w() - m_FLTK_Window->w() ) / 2;
    top = m_FLTK_Window->decorated_h() - m_FLTK_Window->h() - side;
}

// Sizes the shown window to the work area of its screen, its title bar and borders inside it, with a margin all around
void MainVSPScreen::FillWorkArea()
{
    int x, y, w, h;
    Fl::screen_work_area( x, y, w, h, m_FLTK_Window->screen_num() );
    int side, top;
    GetDecoration( side, top );
    int margin = 10;
    m_FLTK_Window->resize( x + margin + side, y + margin + top, w - 2 * margin - 2 * side, h - 2 * margin - top - side );
}

void MainVSPScreen::Hide()
{
    if ( m_FLTK_Window )
    {
        m_FLTK_Window->hide();
    }

    if ( m_GlWin )
    {
        m_GlWin->ResetDrawObjsGeomChangedFlags( true );
        m_GlWin->clearScene();
        m_GlWin->hide();
    }
}

//==== Update Main VSP Screen ====//
bool MainVSPScreen::Update()
{
    ActionScreen::Update();

    Vehicle *veh = VehicleMgr.GetVehicle();

    if ( veh )
    {
        if ( veh->m_ViewDirty && m_ScreenMgr && m_GlWin  )
        {
            ManageViewScreen* mvs = dynamic_cast<ManageViewScreen*>( m_ScreenMgr->GetScreen( vsp::VSP_VIEW_SCREEN ) );

            if ( mvs )
            {
                // Resize Viewport and window to your maximum screen size. Achieves any ratio.
                if ( veh->m_ViewportSizeXValue.Get() > 0 )
                {
                    ResizeWindow( veh->m_ViewportSizeXValue.Get(), veh->m_ViewportSizeYValue.Get() );
                }

                //===== Update Center of Rotation =====//
                m_GlWin->setCOR( glm::vec3( veh->m_CORXValue.Get(), veh->m_CORYValue.Get(), veh->m_CORZValue.Get() ) );

                m_GlWin->relativePan( veh->m_PanXPosValue.Get(), veh->m_PanYPosValue.Get() );

                m_GlWin->relativeZoom( veh->m_ZoomValue.Get() );

                //===== LookAt Point Method =====//
                m_GlWin->rotateSphere( veh->m_XRotationValue.Get() * ( M_PI / 180.0 ),
                                       veh->m_YRotationValue.Get() * ( M_PI / 180.0 ),
                                       veh->m_ZRotationValue.Get() * ( M_PI / 180.0 ) );
            }
            veh->m_ViewDirty = false;
        }
    }

    // Not sure all three of these are needed.
    m_GlWin->update();
    m_GlWin->redraw();

    SetFileLabel( VehicleMgr.GetVehicle()->GetVSP3FileName() );

    m_AxisMenuItem.Update( m_ShowXYZArrow );
    m_BorderMenuItem.Update( m_ShowBorder );

    SetRotateMode( m_GlWin->GetNav().GetRotateMode() );
    UpdateToolbar();

    m_FLTK_Window->redraw();
    return true;
}

//==== Resize the main window ====//
void MainVSPScreen::ResizeWindow( int pixel_w, int pixel_h )
{
    double factor = m_GlWin->pixels_per_unit();
    int oldw = m_GlWin->pixel_w() / factor;
    int oldh = m_GlWin->pixel_h() / factor;

    int dw = m_FLTK_Window->w() - oldw;
    int dh = m_FLTK_Window->h() - oldh;

    m_FLTK_Window->size( pixel_w / factor + dw, pixel_h / factor + dh );
}

void MainVSPScreen::BoldEntries( const string &mpath )
{
    Fl_Menu_Item* item = nullptr;
    item = (Fl_Menu_Item*) m_MenuBar->find_item( mpath.c_str() );
    if ( item )
    {
        item->labelfont( FL_HELVETICA_BOLD );
    }
}

void MainVSPScreen::CallBack( Fl_Widget* w )
{
    assert( m_ScreenMgr );

    if ( w == m_DeviceButton )
    {
        ShowDevicePreferences();
    }
    else if ( w == m_SpaceMouseButton )
    {
        ShowSpaceMousePreferences();
    }

    m_ScreenMgr->SetUpdateFlag( true );
}

void MainVSPScreen::LevelZUp()
{
    if ( m_GlWin->GetNav().LevelZUp() )
    {
        m_GlWin->ViewChanged();
    }
}

void MainVSPScreen::SetRotateMode( int mode )
{
    // Turntable turns about Z, so it starts with Z up.
    bool level = ( mode == VSPGUI::NAV_ROTATE_TURNTABLE && m_GlWin->GetNav().GetRotateMode() != mode );

    m_GlWin->GetNav().SetRotateMode( mode );
    if ( level )
    {
        LevelZUp();
    }

    m_TurntableMenuItem.Update( mode == VSPGUI::NAV_ROTATE_TURNTABLE );
    m_BallMenuItem.Update( mode == VSPGUI::NAV_ROTATE_BALL );
    UpdateToolbar();
}

void MainVSPScreen::SetNavSettings( const VSPGUI::NavSettings & settings )
{
    int old_startup = m_GlWin->GetNav().GetSettings().m_StartupRotateMode;

    m_GlWin->GetNav().SetSettings( settings );
    VSPGUI::SetPlotNavSettings( settings );

    // The rotation mode changes with the startup mode, and only then.
    if ( settings.m_StartupRotateMode != old_startup )
    {
        SetRotateMode( settings.m_StartupRotateMode );
    }

    if ( settings.m_UseDevice && !m_NavDevice->IsStarted() )
    {
        m_NavDevice->Start();
    }
    else if ( !settings.m_UseDevice && m_NavDevice->IsStarted() )
    {
        m_NavDevice->Stop();
    }

    if ( settings.m_UseSpaceMouse && !m_SpaceMouse->IsStarted() )
    {
        m_SpaceMouse->Start();
    }
    else if ( !settings.m_UseSpaceMouse && m_SpaceMouse->IsStarted() )
    {
        m_SpaceMouse->Stop();
    }
}

void MainVSPScreen::GuiDeviceCallBack( GuiDevice* device )
{
    assert( m_ScreenMgr );
    m_ScreenMgr->SetUpdateFlag( true );
}

void MainVSPScreen::CloseCallBack( Fl_Widget *w )
{
    if ( m_StopGUIMenuItem.IsShown() )
    {
        m_ScreenMgr->APIHideScreens();       // Runs in main thread, is blocking.
        m_ScreenMgr->SetRunGui( false );
    }
    else if ( m_ExitMenuItem.IsShown() )
    {
        ExitVSP();
    }
}

void MainVSPScreen::SetFileLabel( const string &fname )
{
    // In status bar at bottom of screen, full path to file.
    string label = "File Name: ";
    label.append( fname );
    m_FileNameBox->copy_label( label.c_str() );

    // In menu bar, file name only.
    string title = string( VSPVERSION2 ) + "     " + GetFilename( fname );
    m_FLTK_Window->copy_label( title.c_str() );
}

void MainVSPScreen::NewModel()
{
    switch( fl_choice("New will lose any changes.  Do you want to proceed (discarding changes) or save?", "Cancel", "Discard", "Save") )
    {
        case(0):  // Cancel
            return;

        case(1):  // Discard
            break;

        case(2):  // Save
            string savefile = VehicleMgr.GetVehicle()->GetVSP3FileName();

            if ( savefile.compare( "Unnamed.vsp3" ) == 0 )
            {
                savefile = m_ScreenMgr->FileChooser( "Save VSP File", "*.vsp3", vsp::SAVE );
            }

            if ( savefile.compare( "" ) != 0 )
            {
                VehicleMgr.GetVehicle()->SetVSP3FileName( savefile );
                VehicleMgr.GetVehicle()->WriteXMLFile( savefile, SET_ALL );
            }
    }

    VehicleMgr.GetVehicle()->Renew();
    m_NavDevice->DocumentChanged();

    m_GlWin->getGraphicEngine()->getDisplay()->setCOR( 0.0, 0.0, 0.0 );
}

void MainVSPScreen::ExitVSP()
{
    switch( fl_choice("VSP is exiting. Save or discard your changes.", "Cancel", "Discard", "Save") )
    {
        case(0):
            return;

        case(1):
            exit( 0 );

        case(2):
            string savefile = VehicleMgr.GetVehicle()->GetVSP3FileName();

            if ( savefile.compare( "Unnamed.vsp3" ) == 0 )
            {
                savefile = m_ScreenMgr->FileChooser( "Save VSP File", "*.vsp3", vsp::SAVE );
            }

            if ( savefile.compare( "" ) != 0 )
            {
                VehicleMgr.GetVehicle()->SetVSP3FileName( savefile );
                VehicleMgr.GetVehicle()->WriteXMLFile( savefile, SET_ALL );
                exit( 0 );
            }
    }
}

void MainVSPScreen::ActionCB( void * data )
{
    if ( !m_GlWin || !m_FLTK_Window || !m_ScreenMgr )
        return;

    if ( data == &m_NewMenuItem )
    {
        NewModel();
    }
    else if ( data == &m_OpenMenuItem )
    {
        string openfile = m_ScreenMgr->FileChooser( "Open VSP File", "*.vsp3" );
        if ( openfile.compare( "" ) != 0 )
        {
            if ( VehicleMgr.GetVehicle()->ReadXMLFile( openfile, true ) != 0 )
            {
                m_ScreenMgr->Alert( "Could not open " + openfile + ".  It is not an OpenVSP model; the current model is unchanged." );
                return;
            }
            m_NavDevice->DocumentChanged();

            if ( VehicleMgr.GetVehicle()->m_ShowNotesScreenParm.Get() )
            {
                m_ScreenMgr->ShowScreen( vsp::VSP_VEH_NOTES_SCREEN );
            }

            BndBox bbox = VehicleMgr.GetVehicle()->GetBndBox();
            vec3d p = bbox.GetCenter();
            m_GlWin->getGraphicEngine()->getDisplay()->setCOR( (float)-p.x(), (float)-p.y(), (float)-p.z() );
        }
    }
    else if ( data == &m_SaveMenuItem )
    {
        string savefile = VehicleMgr.GetVehicle()->GetVSP3FileName();

        if ( savefile.compare( "Unnamed.vsp3" ) == 0 )
        {
            savefile = m_ScreenMgr->FileChooser( "Save VSP File", "*.vsp3", vsp::SAVE, savefile );
        }

        if ( savefile.compare( "" ) != 0 )
        {
            VehicleMgr.GetVehicle()->SetVSP3FileName( savefile );
            VehicleMgr.GetVehicle()->WriteXMLFile( savefile, vsp::SET_ALL );
        }
    }
    else if ( data == &m_SaveAsMenuItem )
    {
        string preset_fname = GetFilename( VehicleMgr.GetVehicle()->GetVSP3FileName() );
        string savefile = m_ScreenMgr->FileChooser( "Save VSP File As", "*.vsp3", vsp::SAVE, preset_fname );
        if ( savefile.compare( "" ) != 0 )
        {
            VehicleMgr.GetVehicle()->SetVSP3FileName( savefile );
            VehicleMgr.GetVehicle()->WriteXMLFile( savefile, vsp::SET_ALL );
        }
    }
    else if ( data == &m_SaveSetMenuItem )
    {
        int set = m_ScreenMgr->GetPickSetScreen()->PickSet( "Pick Save Set" );

        if( set >= 0 )
        {
            string savefile = m_ScreenMgr->FileChooser( "Save VSP Set File As", "*.vsp3", vsp::SAVE );
            if ( savefile.compare( "" ) != 0 )
            {
                string oldfile = VehicleMgr.GetVehicle()->GetVSP3FileName();
                VehicleMgr.GetVehicle()->SetVSP3FileName( savefile );
                VehicleMgr.GetVehicle()->WriteXMLFile( savefile, set );
                VehicleMgr.GetVehicle()->SetVSP3FileName( oldfile );
            }
        }
    }
    else if ( data == &m_InsertMenuItem )
    {
        string openfile = m_ScreenMgr->FileChooser( "Insert VSP File", "*.vsp3" );
        if ( openfile.compare( "" ) != 0 )
        {
            VehicleMgr.GetVehicle()->ReadXMLFileGeomsOnly( openfile );
        }
    }
    // else if ( data == &m_SetTempDirMenuItem )
    // {
    // }
    else if ( data == &m_RunScriptMenuItem )
    {
        string scriptfile = m_ScreenMgr->FileChooser( "Script File To Run", "*.vspscript" );
        if ( scriptfile.compare( "" ) != 0 )
        {
            VehicleMgr.GetVehicle()->RunScript( scriptfile );
        }
    }
    else if ( data == &m_PreferencesMenuItem )
    {

    }
    else if ( data == &m_ExitMenuItem )
    {
        ExitVSP();
    }
    else if ( data == &m_StopGUIMenuItem )
    {
        m_ScreenMgr->APIHideScreens();          // Runs in main thread, is blocking.
        m_ScreenMgr->SetRunGui( false );
    }
    else if ( data == &m_UndoMenuItem )
    {
        VehicleMgr.GetVehicle()->UnDo();
    }
    else if ( data == &m_CutMenuItem )
    {
        DeleteOrCutActiveGeomVec( VehicleMgr.GetVehicle(), true, m_FLTK_Window );
    }
    else if ( data == &m_CopyMenuItem )
    {
        VehicleMgr.GetVehicle()->CopyActiveGeomVec();
    }
    else if ( data == &m_PasteMenuItem )
    {
        VehicleMgr.GetVehicle()->PasteClipboard();
    }
    else if ( data == &m_DeleteMenuItem )
    {
        DeleteOrCutActiveGeomVec( VehicleMgr.GetVehicle(), false, m_FLTK_Window );
    }
    else if ( data == &m_SelAllMenuItem )
    {
        VehicleMgr.GetVehicle()->SetActiveGeomVec( VehicleMgr.GetVehicle()->GetGeomVec() );

        ManageGeomScreen * geomScreen = nullptr;
        geomScreen = dynamic_cast<ManageGeomScreen *>
        ( m_ScreenMgr->GetScreen( vsp::VSP_MANAGE_GEOM_SCREEN ) );
        if( geomScreen )
        {
            geomScreen->SetNeedsShowHideGeoms();
        }
    }
    else if ( data == &m_PickMenuItem )
    {
        ManageGeomScreen * geomScreen = nullptr;
        geomScreen = dynamic_cast<ManageGeomScreen *>
        ( m_ScreenMgr->GetScreen( vsp::VSP_MANAGE_GEOM_SCREEN ) );
        if( geomScreen )
        {
            geomScreen->TriggerPickSwitch();
        }
    }
    else if ( data == &m_OneMenuItem )
    {
        SetWindowLayout( 1, 1 );
    }
    else if ( data == &m_FourMenuItem )
    {
        SetWindowLayout( 2, 2 );
    }
    else if ( data == &m_TwoHMenuItem )
    {
        SetWindowLayout( 1, 2 );
    }
    else if ( data == &m_TwoVMenuItem )
    {
        SetWindowLayout( 2, 1 );
    }
    else if ( data == &m_AxisMenuItem )
    {
        SetViewAxis( !m_ShowXYZArrow );
    }
    else if ( data == &m_BorderMenuItem )
    {
        SetShowBorders( !m_ShowBorder );
    }
    else if ( data == &m_TopMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_TOP );
    }
    else if ( data == &m_FrontMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_FRONT );
    }
    else if ( data == &m_LeftSideMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_LEFT );
    }
    else if ( data == &m_LeftIsoMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_LEFT_ISO );
    }
    else if ( data == &m_BottomMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_BOTTOM );
    }
    else if ( data == &m_RearMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_REAR );
    }
    else if ( data == &m_RightSideMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_RIGHT );
    }
    else if ( data == &m_RightIsoMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_RIGHT_ISO );
    }
    else if ( data == &m_TurntableMenuItem )
    {
        SetRotateMode( VSPGUI::NAV_ROTATE_TURNTABLE );
    }
    else if ( data == &m_BallMenuItem )
    {
        SetRotateMode( VSPGUI::NAV_ROTATE_BALL );
    }
    else if ( data == &m_ZUpMenuItem )
    {
        LevelZUp();
    }
    else if ( data == &m_ZoomBoxMenuItem )
    {
        m_GlWin->GetNav().ArmZoomBox();
    }
    else if ( data == &m_PivotLockMenuItem )
    {
        m_NavDevice->SetPivotLocked( !m_NavDevice->IsPivotLocked() );

        // Unchanged until the host agrees.
        m_PivotLockMenuItem.Update( m_NavDevice->IsPivotLocked() );
    }
    else if ( data == &m_DeviceMenuItem )
    {
        // Turning the device on or off is a preference, kept like the others.
        VSPGUI::NavSettings settings = m_GlWin->GetNav().GetSettings();
        settings.m_UseDevice = !settings.m_UseDevice;
        KeepNavSettings( settings );
    }
    else if ( data == &m_CenterMenuItem )
    {
        SetView( VSPGraphic::Common::VSP_CAM_CENTER );
    }
    else if ( data == &m_CenterAllMenuItem )
    {
        std::vector< VSPGraphic::Viewport *> vpts = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr()->getViewports();

        for ( int i = 0; i < vpts.size(); i++ )
        {
            vpts[i]->getCamera()->changeView( VSPGraphic::Common::VSP_CAM_CENTER );
        }

        m_GlWin->UpdateAllViewParms();
    }
    else if ( data == &m_SetCORMenuItem )
    {
        ManageCORScreen * corScreen = nullptr;
        corScreen = dynamic_cast<ManageCORScreen *>
        ( m_ScreenMgr->GetScreen( vsp::VSP_COR_SCREEN ) );
        if( corScreen )
        {
            corScreen->EnableCORSelection();
        }
    }
    else if ( data == &m_SetVNMenuItem )
    {
        ManageCORScreen * corScreen = NULL;
        corScreen = dynamic_cast<ManageCORScreen *>
        ( m_ScreenMgr->GetScreen( vsp::VSP_COR_SCREEN ) );
        if( corScreen )
        {
            corScreen->EnableVNSelection();
        }
    }
    else if ( data == &m_AlignGeomMenuItem )
    {
        Vehicle *veh = VehicleMgr.GetVehicle();

        if ( veh )
        {
            vector < string > sel_geoms = veh->GetActiveGeomVec();
            if ( sel_geoms.size() == 1 )
            {
                AlignViewToGeom( sel_geoms[0] );
            }
        }
    }
    else if ( data == &m_FitViewMenuItem || data == &m_FitAllViewMenuItem )
    {
        FitView( data == &m_FitAllViewMenuItem );
    }
    else if ( data == &m_ResetAllViewMenuItem )
    {
        ResetViews();
    }
    else if ( data == &m_ToolbarMenuItem )
    {
        if ( m_ToolbarSize == TOOLBAR_HIDDEN )
        {
            SetToolbarSize( m_ShownToolbarSize );
        }
        else
        {
            SetToolbarSize( TOOLBAR_HIDDEN );
        }
    }
    else if ( data == &m_OnlineHelpMenuItem )
    {
        if ( m_ScreenMgr )
        {
            m_ScreenMgr->HelpSystemDefaultBrowser( "index.html" );
        }
    }
    else if ( data == &m_TestParmMapMenuItem )
    {
        if ( !ParmMgr.ValidateParmMap() )
        {
            m_ScreenMgr->Alert( "Parm Map is not valid.");
        }
    }
    else if ( data == &m_TestParmContainerMapMenuItem )
    {
        if ( !ParmMgr.ValidateParmContainerMap() )
        {
            m_ScreenMgr->Alert( "ParmContainer Map is not valid.");
        }
    }
    // else if ( m_AntialiasMenuItem )
    // {
    // }

    m_ScreenMgr->SetUpdateFlag( true );
}

void MainVSPScreen::ScreenGrab( const string & fname, int w, int h, bool transparentBG, bool autocrop )
{
    if ( m_GlWin )
    {
        // The screenshot is rendered with the on-screen viewport's projection, whose
        // aspect ratio comes from the GL window's pixel dimensions (the screenshot path,
        // Viewport::resizeViewport, deliberately does not update the camera).  So a
        // requested w/h that does not match the screen aspect ratio squishes the image.
        // Adjust the requested dimensions to the screen aspect ratio, keeping whichever
        // of w/h yields the larger image, so the capture is undistorted.
        int sw = m_GlWin->pixel_w();
        int sh = m_GlWin->pixel_h();
        if ( sw > 0 && sh > 0 )
        {
            double screen_ar = ( double )sw / ( double )sh;
            if ( ( double )w / ( double )h < screen_ar )
            {
                // Requested box is narrower than the screen -- widen to match, keep h.
                w = ( int )( h * screen_ar + 0.5 );
            }
            else
            {
                // Requested box is wider than the screen -- grow height to match, keep w.
                h = ( int )( w / screen_ar + 0.5 );
            }
        }

        bool framebufferSupported = true;
        if ( !glewIsSupported( "GL_ARB_framebuffer_object" ) )
        {
            framebufferSupported = false;
        }

        m_GlWin->getGraphicEngine()->dumpScreenImage( fname, w, h, transparentBG, autocrop, framebufferSupported, VSPGraphic::GraphicEngine::PNG );
    }
}

bool MainVSPScreen::VectorScreenGrab( const string & fname, int filetype, bool autocrop, bool scaletopage,
                                      double pagewidth, double pageheight, int pageunits )
{
    if ( !m_GlWin )
    {
        return false;
    }

    int type = VSPGraphic::GraphicEngine::SVG;
    if ( filetype == vsp::VEC_PDF )
    {
        type = VSPGraphic::GraphicEngine::PDF;
    }

    double scale = VectorPageScale( m_GlWin->pixel_w(), m_GlWin->pixel_h(), scaletopage, pagewidth, pageheight,
                                    pageunits );

    return m_GlWin->WriteVector( fname, type, autocrop, scale );
}

double MainVSPScreen::VectorPageScale( int w, int h, bool scaletopage, double pagewidth, double pageheight,
                                       int pageunits )
{
    if ( !scaletopage || w <= 0 || h <= 0 )
    {
        return 1.0;
    }

    // 72 points to the inch
    double pw = ConvertLength( pagewidth, pageunits, vsp::LEN_IN ) * 72.0;
    double ph = ConvertLength( pageheight, pageunits, vsp::LEN_IN ) * 72.0;
    double scale = pw / w;
    if ( ph / h < scale )
    {
        scale = ph / h;
    }
    return scale;
}

void MainVSPScreen::SetViewAxis( bool vaxis )
{
    if ( m_GlWin )
    {
        m_ShowXYZArrow = vaxis;

        vector< VSPGraphic::Viewport * > vports = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr()->getViewports();
        for ( int i = 0; i < vports.size(); i++ )
        {
            if ( vports[i] )
            {
                vports[i]->showXYZArrows( m_ShowXYZArrow );
            }
        }
    }
}

void MainVSPScreen::SetShowBorders( bool brdr )
{
    if ( m_GlWin )
    {
        m_ShowBorder = brdr;

        vector< VSPGraphic::Viewport * > vports = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr()->getViewports();
        for ( int i = 0; i < vports.size(); i++ )
        {
            if ( vports[i] )
            {
                vports[i]->showBorders( m_ShowBorder );
            }
        }
    }
}

void MainVSPScreen::SetBackground( double r, double g, double b )
{
    if ( m_GlWin ) {

        vector< VSPGraphic::Viewport * > vports = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr()->getViewports();
        for ( int i = 0; i < vports.size(); i++ )
        {
            if ( vports[i] )
            {
                vports[i]->getBackground()->setRed((float) (r));
                vports[i]->getBackground()->setGreen((float) (g));
                vports[i]->getBackground()->setBlue((float) (b));
            }
        }
    }
}

int MainVSPScreen::ConvertViewEnums( int v )
{
    return  VSPGraphic::Common::VSP_CAM_TOP + v - vsp::CAM_TOP;
}

void MainVSPScreen::SetAllViews( int view )
{
    std::vector< VSPGraphic::Viewport *> vpts = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr()->getViewports();

    for ( int i = 0; i < vpts.size(); i++ )
    {
        vpts[i]->getCamera()->changeView( static_cast < VSPGraphic::Common::VSPenum > ( view ) );
    }

    m_GlWin->UpdateAllViewParms();
}

void MainVSPScreen::SetView( int viewport, int view )
{
    std::vector< VSPGraphic::Viewport *> vpts = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr()->getViewports();

    if ( viewport >= 0 && viewport < vpts.size() )
    {
        vpts[ viewport ]->getCamera()->changeView( static_cast < VSPGraphic::Common::VSPenum > ( view ) );
    }

    m_GlWin->UpdateAllViewParms();
}

void MainVSPScreen::SetView( int view )
{
    m_GlWin->setView( static_cast < VSPGraphic::Common::VSPenum > ( view ) );

    m_GlWin->UpdateAllViewParms();
}

void MainVSPScreen::FitView( bool all )
{
    BndBox bbox;

    bool vehvisible = VehicleMgr.GetVehicle()->GetVisibleBndBox( bbox );

    bool cfdvisible = false;
    // Load visible boundign box from CfdMeshScreen.
    CfdMeshScreen * cfdScreen = dynamic_cast< CfdMeshScreen* >
    ( m_ScreenMgr->GetScreen( vsp::VSP_CFD_MESH_SCREEN ) );
    if( cfdScreen )
    {
        cfdvisible = cfdScreen->GetVisBndBox( bbox );
    }

    bool surfvisible = false;
    // Load visible boundign box from SurfaceIntersectionScreen.
    SurfaceIntersectionScreen * surfScreen = dynamic_cast< SurfaceIntersectionScreen* >
    ( m_ScreenMgr->GetScreen( vsp::VSP_SURFACE_INTERSECTION_SCREEN ) );
    if( surfScreen )
    {
        surfvisible = surfScreen->GetVisBndBox( bbox );
    }

    bool structvisible = false;
    // Load visible boundign box from FeaStructScreen.
    StructScreen * structScreen = dynamic_cast< StructScreen* >
    ( m_ScreenMgr->GetScreen( vsp::VSP_STRUCT_SCREEN ) );
    if( structScreen )
    {
        structvisible = structScreen->GetVisBndBox( bbox );
    }

    bool assemblyvisible = false;
    // Load visible boundign box from FeaStructAssemblyScreen.
    StructAssemblyScreen * structAssemblyScreen = dynamic_cast< StructAssemblyScreen* >
    ( m_ScreenMgr->GetScreen( vsp::VSP_STRUCT_ASSEMBLY_SCREEN ) );
    if( structAssemblyScreen )
    {
        assemblyvisible = structAssemblyScreen->GetVisBndBox( bbox );
    }

    bool geometryanalysisvisible = false;
    // Load visible boundign box from GeometryAnalysisScreen.
    GeometryAnalysisScreen * geometryAnalysisScreen = dynamic_cast< GeometryAnalysisScreen* >
    ( m_ScreenMgr->GetScreen( vsp::VSP_GEOMETRY_ANALYSIS_SCREEN ) );
    if( geometryAnalysisScreen )
    {
        geometryanalysisvisible = geometryAnalysisScreen->GetVisBndBox( bbox );
    }

    if ( vehvisible || cfdvisible || surfvisible || structvisible || assemblyvisible || geometryanalysisvisible ) // Check for any visible objects
    {
        vec3d p = bbox.GetCenter();
        double d = bbox.DiagDist();

        std::vector< VSPGraphic::Viewport *> vpts = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr()->getViewports();

        int wid = m_GlWin->pixel_w();
        int ht = m_GlWin->pixel_h();

        for ( int i = 0; i < vpts.size(); i++ )
        {
            wid = MIN( wid, vpts[i]->width() );
            ht = MIN( ht, vpts[i]->height() );
        }

        float z = d * ( wid < ht ? 1.f / wid : 1.f / ht );

        if ( all )
        {
            for ( int i = 0; i < vpts.size(); i++ )
            {
                vpts[i]->getCamera()->setCOR( -p.x(), -p.y(), -p.z() );
                vpts[i]->getCamera()->relativePan( 0.0f, 0.0f );
                vpts[i]->getCamera()->relativeZoom( z );
            }
        }
        else
        {
            m_GlWin->getGraphicEngine()->getDisplay()->setCOR( -p.x(), -p.y(), -p.z() );
            m_GlWin->getGraphicEngine()->getDisplay()->relativePan( 0.0f, 0.0f );
            m_GlWin->getGraphicEngine()->getDisplay()->getCamera()->relativeZoom( z );
        }

        m_GlWin->UpdateAllViewParms();
    }
}

void MainVSPScreen::AlignView( const vec3d & v )
{
    const vec3d worldUp = vec3d(0., 0., 1.);
    const vec3d camDir = -v;
    vec3d camRight = cross(worldUp, camDir);
    vec3d camUp = cross(camDir, camRight);

    camRight.normalize();
    camUp.normalize();

    Matrix4d norm_basis;
    norm_basis.setBasis( camRight, camUp, camDir );

    const vec3d norm_angles = norm_basis.getArcballAngles();

    m_GlWin->rotateSphere(
        norm_angles.x(),
        norm_angles.y(),
        norm_angles.z()
    );

    m_GlWin->UpdateAllViewParms();
}

void MainVSPScreen::AlignViewToGeom( string geom_id )
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        return;
    }

    // try to find the geom by the given ID, default to base vehicle orientation
    Matrix4d model_matrix;

    Geom* geom = veh->FindGeom( geom_id );
    if ( geom )
    {
        // get geom model matrix
        model_matrix = geom->getModelMatrix();
    }

    // rotate to face front of object
    model_matrix.rotateY( -90. );
    model_matrix.rotateZ( -90. );

    vec3d model_angles = model_matrix.getArcballAngles();
    vec3d model_xyz = model_matrix.getTranslation();

    // rotate view to front of selected geom
    m_GlWin->rotateSphere(
        model_angles.x(),
        model_angles.y(),
        model_angles.z()
    );

    // center on geom's xyz
    m_GlWin->setCOR( glm::vec3( model_xyz.x(), model_xyz.y(), model_xyz.z() ) );

    m_GlWin->UpdateAllViewParms();
}

void MainVSPScreen::ResetViews()
{
    std::vector< VSPGraphic::Viewport *> vpts = m_GlWin->getGraphicEngine()->getDisplay()->getLayoutMgr()->getViewports();
    int nview = vpts.size();

    std::vector < VSPGraphic::Common::VSPenum > vOrder;
    // Set View order for viewports.
    // Note:  This order is duplicated from LayoutMgr::LayoutMgr()
    switch ( nview )
    {
        case 1:
            vOrder.push_back( VSPGraphic::Common::VSP_CAM_TOP );
            break;
        case 2:
            vOrder.push_back( VSPGraphic::Common::VSP_CAM_FRONT );
            vOrder.push_back( VSPGraphic::Common::VSP_CAM_TOP );
            break;
        case 4:
        default:
            vOrder.push_back( VSPGraphic::Common::VSP_CAM_LEFT_ISO );
            vOrder.push_back( VSPGraphic::Common::VSP_CAM_TOP );
            vOrder.push_back( VSPGraphic::Common::VSP_CAM_FRONT );
            vOrder.push_back( VSPGraphic::Common::VSP_CAM_LEFT );
            break;
    }

    for ( int i = 0; i < nview; i++ )
    {
        vpts[i]->getCamera()->changeView( vOrder[ i ] );
    }

    m_GlWin->UpdateAllViewParms();
}

void MainVSPScreen::SetWindowLayout( int r, int c )
{
    m_GlWin->setWindowLayout( r, c );
    SetViewAxis( m_ShowXYZArrow );
    SetShowBorders( m_ShowBorder );

    m_GlWin->UpdateAllViewParms();
}

void MainVSPScreen::ShowReturnToAPIImplementation()
{
    m_StopGUIMenuItem.Show();
#if FL_API_VERSION >= 10400 || (defined(FL_ABI_VERSION) && FL_ABI_VERSION >= 10304) // Before this version, update() was private.
    m_MenuBar->update();
#endif
}

void MainVSPScreen::HideReturnToAPIImplementation()
{
    m_StopGUIMenuItem.Hide();
#if FL_API_VERSION >= 10400 || (defined(FL_ABI_VERSION) && FL_ABI_VERSION >= 10304)
    m_MenuBar->update();
#endif
}

void MainVSPScreen::ShowExitImplementation()
{
    m_ExitMenuItem.Show();
#if FL_API_VERSION >= 10400 || (defined(FL_ABI_VERSION) && FL_ABI_VERSION >= 10304)
    m_MenuBar->update();
#endif
}

void MainVSPScreen::HideExitImplementation()
{
    m_ExitMenuItem.Hide();
#if FL_API_VERSION >= 10400 || (defined(FL_ABI_VERSION) && FL_ABI_VERSION >= 10304)
    m_MenuBar->update();
#endif
}

void ShowReturnToAPIHandler( void * data )
{
    MainVSPScreen * main_scr = (MainVSPScreen*) data;
    if ( main_scr )
    {
        main_scr->ShowReturnToAPIImplementation();
    }
}

void HideReturnToAPIHandler( void * data )
{
    MainVSPScreen * main_scr = (MainVSPScreen*) data;
    if ( main_scr )
    {
        main_scr->HideReturnToAPIImplementation();
    }
}

void ShowExitHandler( void * data )
{
    MainVSPScreen * main_scr = (MainVSPScreen*) data;
    if ( main_scr )
    {
        main_scr->ShowExitImplementation();
    }
}

void HideExitHandler( void * data )
{
    MainVSPScreen * main_scr = (MainVSPScreen*) data;
    if ( main_scr )
    {
        main_scr->HideExitImplementation();
    }
}

void MainVSPScreen::EnableStopGUIMenuItem()
{
    Fl::awake( ShowReturnToAPIHandler, ( void* )this );
}

void MainVSPScreen::DisableStopGUIMenuItem()
{
    Fl::awake( HideReturnToAPIHandler, ( void* )this );
}

void MainVSPScreen::EnableExitMenuItem()
{
    Fl::awake( ShowExitHandler, ( void* )this );
}

void MainVSPScreen::DisableExitMenuItem()
{
    Fl::awake( HideExitHandler, ( void* )this );
}
