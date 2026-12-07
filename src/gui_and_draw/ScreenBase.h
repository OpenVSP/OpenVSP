//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// VehicleMgr.h: interface for the Vehicle Class and Vehicle Mgr Singleton.
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#if !defined(SCREENBASE__INCLUDED_)
#define SCREENBASE__INCLUDED_

#include <FL/Fl.H>
#include <FL/Fl_Browser.H>
#include <FL/Fl_Check_Browser.H>
#include <FL/Fl_Input.H>
#include <FL/Fl_Double_Window.H>
#include <FL/Fl_Box.H>
#include <FL/Fl_Tabs.H>
#include <FL/Fl_Group.H>
#include <FL/Fl_Scroll.H>

#include <vector>
#include <string>

#include "GuiDevice.h"
#include "GroupLayout.h"
#include "VSPWindow.h"
#include "AttributeEditor.h"
#include "AttributeManager.h"
#include "DrawObj.h"
#include "XSecCurve.h"
#include "XSec.h"
#include "Airfoil.h"

class ScreenMgr;
class Vehicle;
class Geom;
class VspCaptiveLayer;
class VspCaptiveFrame;
class VspSidePanel;

namespace VSPGUI
{
class VspSubGlWindow;
class BG3DSubGlWindow;
}

// The Fl_Color matching one of DrawObj's, so a divider can key the controls beneath it to
// the vectors drawn in the 3D view.
Fl_Color DrawObjKeyColor( int drawobjcolor );

// The folder and scale a screen dump writes with, one manifest line per image written, and the
// number of files that could not be written
struct ScreenDumpLog
{
    string m_Dir;
    double m_Scale = 1.0;
    vector< string > m_Lines;
    int m_NumFailed = 0;
};

//====VspScreen ====//
class  VspScreen
{
public:

    VspScreen( ScreenMgr* mgr  );
    virtual ~VspScreen();

    virtual void CallBack( Fl_Widget *w )               {}
    virtual void GuiDeviceCallBack( GuiDevice* device ) {}
    static void staticCB( Fl_Widget *w, void* data )
    {
        static_cast< VspScreen* >( data )->CallBack( w );
    }

    virtual void CloseCallBack( Fl_Widget *w )          {}
    static void staticCloseCB( Fl_Widget *w, void* data )
    {
        static_cast< VspScreen* >( data )->CloseCallBack( w );
    }

    virtual void SetFlWindow( Fl_Double_Window* win )
    {
        m_FLTK_Window = win;
    }
    virtual Fl_Double_Window* GetFlWindow()
    {
        return m_FLTK_Window;
    }
    virtual VSP_Window* GetVSPWindow()
    {
        return dynamic_cast<VSP_Window*>(m_FLTK_Window);
    }
    virtual void Show();
    virtual bool IsShown();
    virtual void Hide();
    virtual bool Update();
    virtual void GetCollIDs( vector < string > &collIDVec ) {};

    // Moves the window into a frame inside the main window, over the 3D view, or with nullptr back out to a window of
    // its own; Show, Hide and IsShown then act on the frame.  A screen shown stays shown.
    void SetCaptive( VspCaptiveLayer* layer );

    // Keeps the screen in the side panel inside the main window, in either window mode, or gives it back as a window
    // of its own
    void SetSidePanel( VspSidePanel* panel );

    // Leaves room of this width at the right of the title row, for a control put there from outside
    virtual void SetTitleReserve( int w )                          {}

    // Places the screen, if it is not shown, beside another one: its upper-right corner against the other's upper-left,
    // in either window mode
    void PlaceBeside( VspScreen* other );

    VspCaptiveFrame* GetCaptiveFrame()
    {
        return m_CaptiveFrame;
    }
    // Closes the screen from its frame's close button, as its own window's close box does
    void CloseFromFrame();

    void AddResizeSpacer();
    void SetGrowWidget( Fl_Widget* w, Fl_Group* top = nullptr );
    Fl_Box* AddGrowBox( Fl_Group* g, int x, int y, int w, int h );
    void KeepHeights( Fl_Group* g );

    ScreenMgr* GetScreenMgr()
    {
        return m_ScreenMgr;
    }

    virtual void SetScreenType( int t )
    {
        m_ScreenType = t;
    }

    const int GetScreenType()
    {
        return m_ScreenType;
    }

    // The name a screen dump's files take; a screen without one is not dumped
    virtual string GetDumpName()
    {
        return m_DumpName;
    }

    // Writes a PNG and an EPS of the window, one of each per page of every tab set
    void ScreenDump( ScreenDumpLog &log );

    /*!
    * Return Feedback Group Name.  Feedback Group Name identifies which GUI
    * is waiting on feedback.  By default, the names is "".  The name can
    * be any string.  You can set GUIs to the same name and getting the
    * same feedbacks.
    */
    virtual std::string getFeedbackGroupName();

protected:

    // Fills the screen's panels before a dump, by selecting the first item of each list
    virtual void PrepareDump()                          {}

    // The title a frame inside the main window shows
    virtual string GetCaptiveTitle();

    ScreenMgr* m_ScreenMgr;

    Fl_Double_Window* m_FLTK_Window;

    VspCaptiveFrame* m_CaptiveFrame;
    VspSidePanel* m_SidePanel;

    // The height of the strip below the widgets that takes the window's growth, or 0
    int m_SpacerH;

    int m_ScreenType;

    Geom* m_PrevGeom;

    string m_DumpName;

private:

    void DumpWindow( const string &name, ScreenDumpLog &log );

};

class ActionScreen : public VspScreen
{
public:
    ActionScreen( ScreenMgr* mgr );
    virtual ~ActionScreen();

    virtual void ActionCB( void * data )         {}

    virtual bool Update()
    {
        VspScreen::Update();
        return false;
    }
};

//==== Basic Screen ====//
class BasicScreen : public VspScreen
{
public:

    BasicScreen( ScreenMgr* mgr, int w, int h, const string & title, const string & helpfile = string() );
    virtual ~BasicScreen();

    virtual void SetTitle( const string& title );
    string GetTitle();

    // The title, and the help button if there is one, move over to leave the room, as the title does for the help
    // button
    virtual void SetTitleReserve( int w );

    virtual bool Update()
    {
        VspScreen::Update();
        return false;
    }

    void HelpCallBack( Fl_Widget *w );
    static void staticHelpCB( Fl_Widget *w, void* data )
    {
        ( static_cast <BasicScreen*> ( data ) )->HelpCallBack( w );
    }

protected:

    virtual string GetCaptiveTitle();

    Fl_Box* m_FL_TitleBox;
    Fl_Button* m_MasterHelpButton;

    string m_Title;
    string m_HelpFile;

};

//==== Tab Screen ====//
class TabScreen : public BasicScreen
{
public:

    TabScreen( ScreenMgr* mgr, int w, int h, const string & title, const string & helpfile = string(), int baseymargin = 0, int basexmargin = 0 );
    virtual ~TabScreen();

    virtual bool Update()
    {
        BasicScreen::Update();
        return false;
    }


    virtual Fl_Group* AddTab( const string& title );
    virtual Fl_Group* AddTab( const string& title, int indx );
    virtual Fl_Group* GetTab( int index );
    virtual Fl_Tabs* GetTabs()      { return m_MenuTabs; };

    virtual void AddTab( Fl_Group* grp );
    virtual void AddTab( Fl_Group* grp, int indx );
    virtual void RemoveTab( Fl_Group* grp );
    virtual int FindTab( Fl_Group* grp );

    //==== Create A Sub Group In Tab - With Border in Pixels ====//
    virtual Fl_Group* AddSubGroup( Fl_Group* group, int border  );

    virtual Fl_Scroll* AddSubScroll( Fl_Group* group, int border, int lessh = 0, int starty = 0 );

protected:

    virtual Fl_Group* MakeTab( const string& title );

    enum { TAB_H = 25 };

    Fl_Tabs* m_MenuTabs;

    vector< Fl_Group* > m_TabGroupVec;

};

//==== Vehicle Screen ====//
class VehScreen : public TabScreen
{
public:
    VehScreen( ScreenMgr* mgr, int w = 400, int h = 400 , const string & title = "Vehicle");

    virtual ~VehScreen(){}

    virtual bool Update( );
    virtual void Show( );
    virtual void CallBack( Fl_Widget *w );
    virtual void CloseCallBack( Fl_Widget *w );
    static void staticScreenCB( Fl_Widget* w, void* data )
    {
        ( (VehScreen*)data )->CallBack( w );
    }
    virtual void GuiDeviceCallBack( GuiDevice* device );

    virtual void GetCollIDs( vector < string > &collIDVec );

    //=====Attribute Editor Tab=====//
    GroupLayout m_AttributeLayout;
    AttributeEditor m_AttributeEditor;
};

//==== End Cap Type Group ====//
// The controls one kind of end cap uses.  A control the kind does not use is never built.
class EndCapTypeGroup
{
public:
    EndCapTypeGroup();

    // How a kind uses a control that only some states of the cap use.
    enum
    {
        NEVER,
        ALWAYS,
        TRUNC_ONLY, // only when truncated
        UNTRUNC_ONLY, // only when not
    };

    // What the kind uses besides length and offset, set before Build.
    void SetSweep( bool sweep )                       { m_HasSweep = sweep; }
    void SetExtra( const string& label, double range = 1, const char* format = "%6.5f" );
    void SetRadius( int use )                         { m_Radius = use; }
    void SetTrunc( bool trunc )                       { m_HasTrunc = trunc; }
    void SetShear( int use )                          { m_Shear = use; }
    void SetScaled( int use )                         { m_Scaled = use; }

    // The number of lines the group takes.
    int NumLines();

    void Build( GroupLayout& parent, int h, int button_w );
    void Update( Geom* geom_ptr, bool umax, const string& extra_id = string() );

    GroupLayout m_Layout;

protected:
    static bool Uses( int use, bool trunc );

    int NumToggles();

    bool m_HasSweep;
    bool m_HasExtra;
    string m_ExtraLabel;
    double m_ExtraRange;
    const char* m_ExtraFormat;
    int m_Radius;
    bool m_HasTrunc;
    int m_Shear;
    int m_Scaled;

    SliderAdjRange2Input m_LenSlider;
    SliderAdjRange2Input m_OffsetSlider;
    SliderAdjRange2Input m_RadiusSlider;
    SliderAdjRangeInput m_ExtraSlider;
    ToggleButton m_TruncButton;
    ToggleButton m_ScaledButton;
    ToggleButton m_ShearButton;
    ToggleButton m_SweepFlagButton;
};

//==== End Cap GUI ====//
// The type and Rel/Abs choice for the cap at one end, over a group per kind of cap.  Only the chosen
// kind's group shows, so the space taken is that of the kind with the most controls.
class EndCapGUI
{
public:
    EndCapGUI();

    void Build( GroupLayout& layout, VspScreen* screen, const string& label );
    void Update( Geom* geom_ptr, bool umax );

protected:
    void DisplayGroup( EndCapTypeGroup* group );

    // Every kind's group.
    vector< EndCapTypeGroup* > Groups();

    EndCapTypeGroup* m_CurrDisplayGroup;

    Choice m_TypeChoice;
    ToggleButton m_RelToggle;
    ToggleButton m_AbsToggle;
    ToggleRadioGroup m_DimToggleGroup;

    EndCapTypeGroup m_BasicGroup; // Round, Edge
    EndCapTypeGroup m_SharpGroup;
    EndCapTypeGroup m_PointGroup;
    EndCapTypeGroup m_ConeGroup;
    EndCapTypeGroup m_OgiveGroup; // Ogive, Ogive Surf
    EndCapTypeGroup m_PowerLawGroup;
    EndCapTypeGroup m_VonKarmanGroup;
    EndCapTypeGroup m_SearsHaackGroup;
};

//==== Leading Edge Radius GUI ====//
// The leading edge radius of an airfoil that can be rounded, and below it what the section keeps when it is.
class LERadiusGUI
{
public:
    void Build( GroupLayout& layout );
    void Update( const string& radius_id, const string& type_id );

protected:
    SliderAdjRangeInput m_RadiusSlider;
    Choice m_KeepChoice;
};

//==== Geom Screen ====//
class GeomScreen : public TabScreen
{
public:
    GeomScreen( ScreenMgr* mgr, int w, int h, const string & title, const string & helpfile = string(), bool subsurf_flag = true );
    virtual ~GeomScreen()                               {}

    virtual bool Update( );
    virtual void Show( );
    virtual void CallBack( Fl_Widget *w );
    virtual void CloseCallBack( Fl_Widget *w );
    static void staticScreenCB( Fl_Widget* w, void* data )
    {
        ( (GeomScreen*)data )->CallBack( w );
    }
    virtual void GuiDeviceCallBack( GuiDevice* device );
    virtual void SubSurfDispGroup( GroupLayout * group );

    void SetCurrSubSurf( int ss_index );

    virtual void UpdateMaterialNames();

    virtual void GetCollIDs( vector < string > &collIDVec );

    //==== Group Layouts ====//
    GroupLayout m_GenLayout;

    GroupLayout m_XFormLayout;
    GroupLayout m_SubSurfLayout;
    GroupLayout m_SSBrowserLayout;
    GroupLayout m_SSBrowserLayoutSide;
    GroupLayout m_SSBrowserLayoutMain;
    GroupLayout m_MassPropLayout;

    GroupLayout m_SymmLayout;
    GroupLayout m_FlipLayout;
    GroupLayout m_AttachLayout;
    GroupLayout m_AttachLayoutTransHeader;
    GroupLayout m_AttachLayoutRotHeader;
    GroupLayout m_AttachLayoutSelections;

    //==== Names, Color, Material ====//
    StringInput m_NameInput;
    ColorPicker m_ColorPicker;
    Choice m_MaterialChoice;
    TriggerButton m_CustomMaterialButton;

    //==== Tessellation ====//
    SliderInput m_NumUSlider;
    SliderInput m_NumWSlider;

    //==== Negative Volume Props ====//
    ToggleButton m_NegativeVolumeBtn;

    Fl_Check_Browser* m_SetBrowser;

    //===== Attributes =====//
    AttributeEditor m_AttributeEditor;

    //==== XForms ====//
    ToggleButton m_XFormAbsoluteToggle;
    ToggleButton m_XFormRelativeToggle;
    ToggleRadioGroup m_XFormAbsRelToggle;

    SliderAdjRange2Input m_XLocSlider;
    SliderAdjRange2Input m_YLocSlider;
    SliderAdjRange2Input m_ZLocSlider;

    SliderAdjRange2Input m_XRotSlider;
    SliderAdjRange2Input m_YRotSlider;
    SliderAdjRange2Input m_ZRotSlider;

    SliderAdjRangeInput m_RotOriginSlider;

    Choice m_SymAncestorChoice;
    ToggleButton m_SymAncestorOriginToggle;
    ToggleButton m_SymAncestorObjectToggle;
    ToggleRadioGroup m_SymAncestorOriginObjectToggle;
    CheckButtonBit m_XYSymToggle;
    CheckButtonBit m_XZSymToggle;
    CheckButtonBit m_YZSymToggle;

    CheckButtonBit m_XYFlipToggle;
    CheckButtonBit m_XZFlipToggle;
    CheckButtonBit m_YZFlipToggle;

    ToggleButton m_AxialNoneToggle;
    ToggleButton m_AxialXToggle;
    ToggleButton m_AxialYToggle;
    ToggleButton m_AxialZToggle;
    ToggleRadioGroup m_AxialToggleGroup;
    SliderAdjRangeInput m_AxialNSlider;

    SliderAdjRangeInput m_ScaleSlider;
    TriggerButton m_ScaleResetButton;
    TriggerButton m_ScaleAcceptButton;

    //==== Attachments
    ToggleButton m_TransNoneButton;
    ToggleButton m_TransCompButton;
    ToggleButton m_TransUVButton;
    ToggleButton m_TransRSTButton;
    ToggleButton m_TransLMNButton;
    ToggleButton m_TransEtaMNButton;
    ToggleRadioGroup m_TransToggleGroup;

    ToggleButton m_RotNoneButton;
    ToggleButton m_RotCompButton;
    ToggleButton m_RotUVButton;
    ToggleButton m_RotRSTButton;
    ToggleButton m_RotLMNButton;
    ToggleButton m_RotEtaMNButton;
    ToggleRadioGroup m_RotToggleGroup;

    ToggleButton m_U01Toggle;
    ToggleButton m_U0NToggle;
    ToggleRadioGroup m_UScaleToggleGroup;

    ToggleButton m_R01Toggle;
    ToggleButton m_R0NToggle;
    ToggleRadioGroup m_RScaleToggleGroup;

    ToggleButton m_L01Toggle;
    ToggleButton m_L0LenToggle;
    ToggleRadioGroup m_LScaleToggleGroup;

    SliderAdjRange2Input m_AttachUSlider;
    SliderAdjRangeInput m_AttachVSlider;
    SliderAdjRange2Input m_AttachRSlider;
    SliderAdjRangeInput m_AttachSSlider;
    SliderAdjRangeInput m_AttachTSlider;
    SliderAdjRange2Input m_AttachLSlider;
    SliderAdjRangeInput m_AttachMSlider;
    SliderAdjRangeInput m_AttachNSlider;
    SliderAdjRangeInput m_AttachEtaSlider;

    //====== SubSurface Tab =====//
    int m_SubSurfTab_ind;
    GroupLayout* m_CurSubDispGroup;
    ColResizeBrowser* m_SubSurfBrowser;
    vector < int > m_SubSurfSelVec;
    // The geom the sub-surface selection was made on
    string m_SubSurfSelGeomID;
    TriggerButton m_SSMoveTopButton;
    TriggerButton m_SSMoveUpButton;
    TriggerButton m_SSMoveDownButton;
    TriggerButton m_SSMoveBotButton;
    TriggerButton m_DelSubSurfButton;
    TriggerButton m_AddSubSurfButton;
    Choice m_SubSurfChoice;
    Choice m_SubSurfSelectSurface;
    int m_SSCurrMainSurfIndx;

    GroupLayout m_SSCommonGroup;
    StringInput m_SubNameInput;

    // SS_Line
    GroupLayout m_SSLineGroup;
    SliderAdjRangeInput m_SSLineConstSlider; // Either Constant U or W
    SliderAdjRangeInput m_SSLineConstSlider0N; // Either Constant U or W
    ToggleButton m_SSLineConstUButton;
    ToggleButton m_SSLineConstWButton;
    ToggleRadioGroup m_SSLineConstToggleGroup;

    ToggleButton m_SSLineGreaterToggle;
    ToggleButton m_SSLineLessToggle;
    ToggleRadioGroup m_SSLineTestToggleGroup;

    ToggleButton m_SSLine01Toggle;
    ToggleButton m_SSLine0NToggle;
    ToggleRadioGroup m_SSLineScaleToggleGroup;
    AttributeEditor m_SSLineAttrEditor;

    // SS_Rectangle
    GroupLayout m_SSRecGroup;
    SliderAdjRangeInput m_SSRecCentUSlider;
    SliderAdjRangeInput m_SSRecCentWSlider;
    SliderAdjRangeInput m_SSRecULenSlider;
    SliderAdjRangeInput m_SSRecWLenSlider;
    SliderAdjRangeInput m_SSRecThetaSlider;
    ToggleButton m_SSRecInsideButton;
    ToggleButton m_SSRecOutsideButton;
    ToggleRadioGroup m_SSRecTestToggleGroup;
    AttributeEditor m_SSRecAttrEditor;

    // SS_Ellipse
    GroupLayout m_SSEllGroup;
    SliderAdjRangeInput m_SSEllTessSlider;
    SliderAdjRangeInput m_SSEllCentUSlider;
    SliderAdjRangeInput m_SSEllCentWSlider;
    SliderAdjRangeInput m_SSEllULenSlider;
    SliderAdjRangeInput m_SSEllWLenSlider;
    SliderAdjRangeInput m_SSEllThetaSlider;
    ToggleButton m_SSEllInsideButton;
    ToggleButton m_SSEllOutsideButton;
    ToggleRadioGroup m_SSEllTestToggleGroup;
    AttributeEditor m_SSEllAttrEditor;

    // SS_XSecCurve
    SliderAdjRangeInput m_SSXSCCentUSlider;
    SliderAdjRangeInput m_SSXSCCentWSlider;

    ToggleButton m_SSXSCInsideButton;
    ToggleButton m_SSXSCOutsideButton;
    ToggleRadioGroup m_SSXSCTestToggleGroup;





    GroupLayout m_SSXSCGroup;

    GroupLayout m_SSIntGroup;
    GeomPicker m_SSIntGeomPicker;
    TriggerButton m_SSIntIntersectButton;
    Counter m_SSIntICurveCounter;
    Output m_SSIntNCurvesOutput;

    Choice m_SSXSecTypeChoice;
    TriggerButton m_SSXSCShowXSecButton;

    TriggerButton m_SSXSecCopyButton;
    TriggerButton m_SSXSecPasteButton;

    TriggerButton m_SSXSCConvertCEDITButton;
    GroupLayout m_SSXSCConvertCEDITGroup;

    GroupLayout m_SSXSCEditCEDITGroup;
    TriggerButton m_SSXSCEditCEDITButton;

    GroupLayout m_SSXSCPointGroup;

    GroupLayout m_SSXSCCircleGroup;
    SliderAdjRangeInput m_SSXSCDiameterSlider;

    GroupLayout m_SSXSCEllipseGroup;
    SliderAdjRangeInput m_SSXSCEllipseHeightSlider;
    SliderAdjRangeInput m_SSXSCEllipseWidthSlider;

    GroupLayout m_SSXSCAC25773Group;
    Choice m_SSXSCAC25773SeatChoice;

    GroupLayout m_SSXSCSuperGroup;
    SliderAdjRangeInput m_SSXSCSuperHeightSlider;
    SliderAdjRangeInput m_SSXSCSuperWidthSlider;
    SliderAdjRangeInput m_SSXSCSuperMSlider;
    SliderAdjRangeInput m_SSXSCSuperNSlider;
    ToggleButton m_SSXSCSuperToggleSym;
    SliderAdjRangeInput m_SSXSCSuperM_botSlider;
    SliderAdjRangeInput m_SSXSCSuperN_botSlider;
    SliderAdjRangeInput m_SSXSCSuperMaxWidthLocSlider;

    GroupLayout m_SSXSCRoundedRectGroup;
    SliderAdjRangeInput m_SSXSCRRHeightSlider;
    SliderAdjRangeInput m_SSXSCRRWidthSlider;
    ToggleButton m_SSXSCRRRadNoSymToggle;
    ToggleButton m_SSXSCRRRadRLSymToggle;
    ToggleButton m_SSXSCRRRadTBSymToggle;
    ToggleButton m_SSXSCRRRadAllSymToggle;
    ToggleRadioGroup m_SSXSCRRRadSymRadioGroup;
    SliderAdjRangeInput m_SSXSCRRRadiusBRSlider; // Bottom Right
    SliderAdjRangeInput m_SSXSCRRRadiusBLSlider; // Bottom Left
    SliderAdjRangeInput m_SSXSCRRRadiusTLSlider; // Top Left
    SliderAdjRangeInput m_SSXSCRRRadiusTRSlider; // Top Right
    ToggleButton m_SSXSCRRKeyCornerButton;
    SliderAdjRangeInput m_SSXSCRRSkewSlider;
    SliderAdjRangeInput m_SSXSCRRKeystoneSlider;
    SliderAdjRangeInput m_SSXSCRRVSkewSlider;

    GroupLayout m_SSXSCGenGroup;
    SliderAdjRangeInput m_SSXSCGenHeightSlider;
    SliderAdjRangeInput m_SSXSCGenWidthSlider;
    SliderAdjRangeInput m_SSXSCGenMaxWidthLocSlider;
    SliderAdjRangeInput m_SSXSCGenCornerRadSlider;
    SliderAdjRangeInput m_SSXSCGenTopTanAngleSlider;
    SliderAdjRangeInput m_SSXSCGenBotTanAngleSlider;
    SliderAdjRangeInput m_SSXSCGenTopStrSlider;
    SliderAdjRangeInput m_SSXSCGenBotStrSlider;
    SliderAdjRangeInput m_SSXSCGenUpStrSlider;
    SliderAdjRangeInput m_SSXSCGenLowStrSlider;

    GroupLayout m_SSXSCFourSeriesGroup;
    StringOutput m_SSXSCFourNameOutput;
    CheckButton m_SSXSCFourInvertButton;
    SliderAdjRangeInput m_SSXSCFourChordSlider;
    SliderAdjRangeInput m_SSXSCFourThickChordSlider;
    SliderAdjRangeInput m_SSXSCFourCamberSlider;
    SliderAdjRangeInput m_SSXSCFourCLiSlider;
    ToggleButton m_SSXSCFourCamberButton;
    ToggleButton m_SSXSCFourCLiButton;
    ToggleRadioGroup m_SSXSCFourCamberGroup;
    SliderAdjRangeInput m_SSXSCFourCamberLocSlider;
    CheckButton m_SSXSCFourSharpTEButton;
    TriggerButton m_SSXSCFourFitCSTButton;
    Counter m_SSXSCFourDegreeCounter;

    GroupLayout m_SSXSCSixSeriesGroup;
    StringOutput m_SSXSCSixNameOutput;
    CheckButton m_SSXSCSixInvertButton;
    Choice m_SSXSCSixSeriesChoice;
    SliderAdjRangeInput m_SSXSCSixChordSlider;
    SliderAdjRangeInput m_SSXSCSixThickChordSlider;
    SliderAdjRangeInput m_SSXSCSixIdealClSlider;
    SliderAdjRangeInput m_SSXSCSixASlider;
    TriggerButton m_SSXSCSixFitCSTButton;
    Counter m_SSXSCSixDegreeCounter;

    GroupLayout m_SSXSCBiconvexGroup;
    SliderAdjRangeInput m_SSXSCBiconvexChordSlider;
    SliderAdjRangeInput m_SSXSCBiconvexThickChordSlider;
    SliderAdjRangeInput m_SSXSCBiconvexThickFracUpSlider;
    SliderAdjRangeInput m_SSXSCBiconvexThickLocSlider;
    SliderAdjRangeInput m_SSXSCBiconvexThickLocLowSlider;
    ToggleButton m_SSXSCBiconvexCircleArcToggle;
    LERadiusGUI m_SSXSCBiconvexLERadius;

    GroupLayout m_SSXSCWedgeGroup;
    SliderAdjRangeInput m_SSXSCWedgeChordSlider;
    SliderAdjRangeInput m_SSXSCWedgeThickChordSlider;
    SliderAdjRangeInput m_SSXSCWedgeZCamberSlider;
    LERadiusGUI m_SSXSCWedgeLERadius;
    ToggleButton m_SSXSCWedgeSymmThickButton;
    SliderAdjRangeInput m_SSXSCWedgeThickLocSlider;
    SliderAdjRangeInput m_SSXSCWedgeThickLocLowSlider;
    SliderAdjRangeInput m_SSXSCWedgeFlatUpSlider;
    SliderAdjRangeInput m_SSXSCWedgeFlatLowSlider;
    SliderAdjRangeInput m_SSXSCWedgeUForeUpSlider;
    SliderAdjRangeInput m_SSXSCWedgeUForeLowSlider;
    SliderAdjRangeInput m_SSXSCWedgeDuUpSlider;
    SliderAdjRangeInput m_SSXSCWedgeDuLowSlider;
    CheckButton m_SSXSCWedgeInvertButton;

    GroupLayout m_SSXSCFuseFileGroup;
    TriggerButton m_SSXSCReadFuseFileButton;
    SliderAdjRangeInput m_SSXSCFileHeightSlider;
    SliderAdjRangeInput m_SSXSCFileWidthSlider;

    GroupLayout m_SSXSCAfFileGroup;
    TriggerButton m_SSXSCAfReadFileButton;
    StringOutput m_SSXSCAfFileNameOutput;
    CheckButton m_SSXSCAfFileInvertButton;
    SliderAdjRangeInput m_SSXSCAfFileChordSlider;
    SliderAdjRangeInput m_SSXSCAfFileThickChordSlider;
    Output m_SSXSCAfFileBaseThickChordOutput;
    TriggerButton m_SSXSCAfFileFitCSTButton;
    Counter m_SSXSCAfFileDegreeCounter;

    GroupLayout m_SSXSCCSTAirfoilGroup;

    Output m_SSXSCCSTThickChordOutput;

    SliderAdjRangeInput m_SSXSCCSTChordSlider;

    TriggerButton m_SSXSCUpDemoteButton;
    StringOutput m_SSXSCUpDegreeOutput;
    TriggerButton m_SSXSCUpPromoteButton;

    Fl_Scroll* m_SSXSCCSTUpCoeffScroll;
    GroupLayout m_SSXSCCSTUpCoeffLayout;

    TriggerButton m_SSXSCLowDemoteButton;
    StringOutput m_SSXSCLowDegreeOutput;
    TriggerButton m_SSXSCLowPromoteButton;

    vector < SliderAdjRangeInput > m_SSXSCUpCoeffSliderVec;

    Fl_Scroll* m_SSXSCCSTLowCoeffScroll;
    GroupLayout m_SSXSCCSTLowCoeffLayout;

    vector < SliderAdjRangeInput > m_SSXSCLowCoeffSliderVec;

    CheckButton m_SSXSCCSTInvertButton;
    CheckButton m_SSXSCCSTContLERadButton;

    GroupLayout m_SSXSCVKTGroup;
    SliderAdjRangeInput m_SSXSCVKTChordSlider;
    SliderAdjRangeInput m_SSXSCVKTEpsilonSlider;
    SliderAdjRangeInput m_SSXSCVKTKappaSlider;
    SliderAdjRangeInput m_SSXSCVKTTauSlider;
    CheckButton m_SSXSCVKTInvertButton;
    Output m_SSXSCVKTThickChordOutput;
    TriggerButton m_SSXSCVKTFitCSTButton;
    Counter m_SSXSCVKTDegreeCounter;

    GroupLayout m_SSXSCFourDigitModGroup;
    StringOutput m_SSXSCFourModNameOutput;
    CheckButton m_SSXSCFourModInvertButton;
    SliderAdjRangeInput m_SSXSCFourModChordSlider;
    SliderAdjRangeInput m_SSXSCFourModThickChordSlider;
    SliderAdjRangeInput m_SSXSCFourModCamberSlider;
    SliderAdjRangeInput m_SSXSCFourModCLiSlider;
    ToggleButton m_SSXSCFourModCamberButton;
    ToggleButton m_SSXSCFourModCLiButton;
    ToggleRadioGroup m_SSXSCFourModCamberGroup;
    SliderAdjRangeInput m_SSXSCFourModCamberLocSlider;
    SliderAdjRangeInput m_SSXSCFourModThicknessLocSlider;
    SliderAdjRangeInput m_SSXSCFourModLERadIndexSlider;
    CheckButton m_SSXSCFourModSharpTEButton;
    TriggerButton m_SSXSCFourModFitCSTButton;
    Counter m_SSXSCFourModDegreeCounter;

    GroupLayout m_SSXSCFiveDigitGroup;
    StringOutput m_SSXSCFiveNameOutput;
    CheckButton m_SSXSCFiveInvertButton;
    SliderAdjRangeInput m_SSXSCFiveChordSlider;
    SliderAdjRangeInput m_SSXSCFiveThickChordSlider;
    SliderAdjRangeInput m_SSXSCFiveCLiSlider;
    SliderAdjRangeInput m_SSXSCFiveCamberLocSlider;
    CheckButton m_SSXSCFiveSharpTEButton;
    TriggerButton m_SSXSCFiveFitCSTButton;
    Counter m_SSXSCFiveDegreeCounter;

    GroupLayout m_SSXSCFiveDigitModGroup;
    StringOutput m_SSXSCFiveModNameOutput;
    CheckButton m_SSXSCFiveModInvertButton;
    SliderAdjRangeInput m_SSXSCFiveModChordSlider;
    SliderAdjRangeInput m_SSXSCFiveModThickChordSlider;
    SliderAdjRangeInput m_SSXSCFiveModCLiSlider;
    SliderAdjRangeInput m_SSXSCFiveModCamberLocSlider;
    SliderAdjRangeInput m_SSXSCFiveModThicknessLocSlider;
    SliderAdjRangeInput m_SSXSCFiveModLERadIndexSlider;
    CheckButton m_SSXSCFiveModSharpTEButton;
    TriggerButton m_SSXSCFiveModFitCSTButton;
    Counter m_SSXSCFiveModDegreeCounter;

    GroupLayout m_SSXSCOneSixSeriesGroup;
    StringOutput m_SSXSCOneSixSeriesNameOutput;
    CheckButton m_SSXSCOneSixSeriesInvertButton;
    SliderAdjRangeInput m_SSXSCOneSixSeriesChordSlider;
    SliderAdjRangeInput m_SSXSCOneSixSeriesThickChordSlider;
    SliderAdjRangeInput m_SSXSCOneSixSeriesCLiSlider;
    CheckButton m_SSXSCOneSixSeriesSharpTEButton;
    TriggerButton m_SSXSCOneSixSeriesFitCSTButton;
    Counter m_SSXSCOneSixSeriesDegreeCounter;

    AttributeEditor m_SSXSCAttrEditor;

    // SS_Control
    GroupLayout m_SSConGroup;
    SliderAdjRangeInput m_SSConUSSlider;
    SliderAdjRangeInput m_SSConUESlider;

    ToggleButton m_SSConEtaButton;
    SliderAdjRangeInput m_SSConEtaSSlider;
    SliderAdjRangeInput m_SSConEtaESlider;

    SliderAdjRange2Input m_SSConSLenSlider;
    SliderAdjRange2Input m_SSConELenSlider;

    ToggleButton m_SSConSAbsButton;
    ToggleButton m_SSConSRelButton;
    ToggleRadioGroup m_SSConSAbsRelToggleGroup;

    ToggleButton m_SSConSEConstButton;

    ToggleButton m_SSConLEFlagButton;

    ToggleButton m_SSConInsideButton;
    ToggleButton m_SSConOutsideButton;
    ToggleRadioGroup m_SSConTestToggleGroup;
    Choice m_SSConSurfTypeChoice;

    SliderAdjRangeInput m_SSConSAngleSlider;
    SliderAdjRangeInput m_SSConEAngleSlider;
    ToggleButton m_SSConSAngleButton;
    ToggleButton m_SSConEAngleButton;
    ToggleButton m_SSConSameAngleButton;

    SliderAdjRangeInput m_SSConTessSlider;

    AttributeEditor m_SSConAttrEditor;

    // SS_FiniteLine
    GroupLayout m_SSFLineGroup;
    SliderAdjRangeInput m_SSFLineUStartSlider;
    SliderAdjRangeInput m_SSFLineUEndSlider;
    SliderAdjRangeInput m_SSFLineWStartSlider;
    SliderAdjRangeInput m_SSFLineWEndSlider;
    AttributeEditor m_SSFLineAttrEditor;

    //======Mass Prop Tab=====//
    int m_MassPropTab_ind;

    Input m_DensityInput;
    Input m_ShellMassAreaInput;
    ToggleButton m_ThinShellButton;
    Counter m_PriorCounter;

    SliderAdjRangeInput m_MassSlider;

    SliderAdjRangeInput m_CGxSlider;
    SliderAdjRangeInput m_CGySlider;
    SliderAdjRangeInput m_CGzSlider;

    SliderAdjRangeInput m_IxxSlider;
    SliderAdjRangeInput m_IyySlider;
    SliderAdjRangeInput m_IzzSlider;
    SliderAdjRangeInput m_IxySlider;
    SliderAdjRangeInput m_IxzSlider;
    SliderAdjRangeInput m_IyzSlider;

protected:
    virtual void PrepareDump();

    bool m_RotActive;
    string m_GeomTypeName;

    bool m_HasSubsurfTab;

    GroupLayout* m_SubSurfXSCCurrDisplayGroup;
    void SubSurfXSCDisplayGroup( GroupLayout* group );

    virtual void RebuildSSCSTGroup( CSTAirfoil* cst_xs );

    void UpdateCapControls( int capType, GuiDevice& lengthSlider, GuiDevice& offsetSlider, GuiDevice& strengthSlider );
    void UpdateCapControls( int capType, GuiDevice& lengthSlider, GuiDevice& offsetSlider, GuiDevice& strengthSlider, GuiDevice& sweepButton );
};

//==== Skin Screen ====//
// The Curve divider, and Copy Curve and Paste Curve under it when given.
void AddXSecCurveHeader( GroupLayout & layout, TriggerButton* copy_button = nullptr, TriggerButton* paste_button = nullptr );

// The curve types a cross section can take, in menu order.
void AddXSecCurveTypes( Choice & type_choice, bool include_point = true );

// One line for a cross section curve: Type, Show, Convert CEDIT (Edit Curve takes its place when the curve
// is an Edit Curve) and, when given, the curve's Alias.  The Type label is label_w wide.
void AddXSecCurveTypeLine( GroupLayout & layout, int label_w, Choice & type_choice, TriggerButton & show_button,
                           GroupLayout & convert_group, TriggerButton & convert_button,
                           GroupLayout & edit_group, TriggerButton & edit_button, StringInput* alias_input = nullptr );

class XSecScreen : public GeomScreen
{
public:
    XSecScreen(ScreenMgr* mgr, int w, int h, const string & title, const string & helpfile = string(), const string & xsnamelabel = string("Sect Alias"), const string & xscnamelabel = string("XSec Alias"), bool add_xs_btn = true );
    virtual ~XSecScreen() {}

    virtual bool Update();
    virtual void CallBack(Fl_Widget *w);
    virtual void GuiDeviceCallBack(GuiDevice* device);
    static void staticScreenCB(Fl_Widget *w, void* data)
    {
        ((static_cast <XSecScreen*>(data))->CallBack(w));
    }

    virtual void GetCollIDs( vector < string > &collIDVec );

    void AddXSecLayout(bool include_point_type = true); // Default flag to include point type but allow PropGeom to skip it

    virtual void DisplayGroup(GroupLayout* group);
    virtual void RebuildCSTGroup(CSTAirfoil* cst_xs);

    AttributeEditor m_XsecAttributeEditor;

protected:
    GroupLayout* m_CurrDisplayGroup;

    GroupLayout m_XSecLayout;

    // Tab and divider pointers saved in memory so WingGeom can rename them
    Fl_Group* m_XSecTab;
    Fl_Box* m_XSecDivider;

    IndexSelector m_XSecIndexSelector; // Not used for BORGeom
    StringInput m_XSecNameInput;
    StringInput m_XSecCurveNameInput;

    TriggerButton m_CopyXSecCurve;
    TriggerButton m_PasteXSecCurve;

    Choice m_XSecTypeChoice;
    TriggerButton m_ShowXSecButton;

    TriggerButton m_ConvertCEDITButton;
    GroupLayout m_ConvertCEDITGroup;

    HWXSecCurveDriverGroup m_DefaultXSecDriverGroup;
    DXSecCurveDriverGroup m_CircleXSecDriverGroup;

    GroupLayout m_EditCEDITButtonGroup;
    TriggerButton m_EditCEDITButton;

    GroupLayout m_EditCEDITGroup;
    DriverGroupBank m_EditCEDITXSecDriverGroupBank;
    SliderAdjRangeInput m_EditCEDITHeightSlider;
    SliderAdjRangeInput m_EditCEDITWidthSlider;

    GroupLayout m_PointGroup;

    GroupLayout m_SuperGroup;
    DriverGroupBank m_SuperXSecDriverGroupBank;
    SliderAdjRangeInput m_SuperHeightSlider;
    SliderAdjRangeInput m_SuperWidthSlider;
    SliderAdjRangeInput m_SuperMSlider;
    SliderAdjRangeInput m_SuperNSlider;
    ToggleButton m_SuperToggleSym;
    SliderAdjRangeInput m_SuperM_botSlider;
    SliderAdjRangeInput m_SuperN_botSlider;
    SliderAdjRangeInput m_SuperMaxWidthLocSlider;

    GroupLayout m_CircleGroup;
    DriverGroupBank m_CircleXSecDriverGroupBank;
    SliderAdjRangeInput m_DiameterSlider;

    GroupLayout m_EllipseGroup;
    DriverGroupBank m_EllipseXSecDriverGroupBank;
    SliderAdjRangeInput m_EllipseHeightSlider;
    SliderAdjRangeInput m_EllipseWidthSlider;

    GroupLayout m_AC25773Group;
    Choice m_AC25773SeatChoice;

    GroupLayout m_RoundedRectGroup;
    DriverGroupBank m_RRXSecDriverGroupBank;
    SliderAdjRangeInput m_RRHeightSlider;
    SliderAdjRangeInput m_RRWidthSlider;
    ToggleButton m_RRRadNoSymToggle;
    ToggleButton m_RRRadRLSymToggle;
    ToggleButton m_RRRadTBSymToggle;
    ToggleButton m_RRRadAllSymToggle;
    ToggleRadioGroup m_RRRadSymRadioGroup;
    SliderAdjRangeInput m_RRRadiusBRSlider; // Bottom Right
    SliderAdjRangeInput m_RRRadiusBLSlider; // Bottom Left
    SliderAdjRangeInput m_RRRadiusTLSlider; // Top Left
    SliderAdjRangeInput m_RRRadiusTRSlider; // Top Right
    ToggleButton m_RRKeyCornerButton;
    SliderAdjRangeInput m_RRSkewSlider;
    SliderAdjRangeInput m_RRKeystoneSlider;
    SliderAdjRangeInput m_RRVSkewSlider;

    GroupLayout m_GenGroup;
    DriverGroupBank m_GenXSecDriverGroupBank;
    SliderAdjRangeInput m_GenHeightSlider;
    SliderAdjRangeInput m_GenWidthSlider;
    SliderAdjRangeInput m_GenMaxWidthLocSlider;
    SliderAdjRangeInput m_GenCornerRadSlider;
    SliderAdjRangeInput m_GenTopTanAngleSlider;
    SliderAdjRangeInput m_GenBotTanAngleSlider;
    SliderAdjRangeInput m_GenTopStrSlider;
    SliderAdjRangeInput m_GenBotStrSlider;
    SliderAdjRangeInput m_GenUpStrSlider;
    SliderAdjRangeInput m_GenLowStrSlider;

    GroupLayout m_FourSeriesGroup;
    StringOutput m_FourNameOutput;
    CheckButton m_FourInvertButton;
    SliderAdjRangeInput m_FourChordSlider;
    SliderAdjRangeInput m_FourThickChordSlider;
    SliderAdjRangeInput m_FourCamberSlider;
    SliderAdjRangeInput m_FourCLiSlider;
    ToggleButton m_FourCamberButton;
    ToggleButton m_FourCLiButton;
    ToggleRadioGroup m_FourCamberGroup;
    SliderAdjRangeInput m_FourCamberLocSlider;
    CheckButton m_FourSharpTEButton;
    TriggerButton m_FourFitCSTButton;
    Counter m_FourDegreeCounter;

    GroupLayout m_SixSeriesGroup;
    StringOutput m_SixNameOutput;
    CheckButton m_SixInvertButton;
    Choice m_SixSeriesChoice;
    SliderAdjRangeInput m_SixChordSlider;
    SliderAdjRangeInput m_SixThickChordSlider;
    SliderAdjRangeInput m_SixIdealClSlider;
    SliderAdjRangeInput m_SixASlider;
    TriggerButton m_SixFitCSTButton;
    Counter m_SixDegreeCounter;

    GroupLayout m_BiconvexGroup;
    SliderAdjRangeInput m_BiconvexChordSlider;
    SliderAdjRangeInput m_BiconvexThickChordSlider;
    SliderAdjRangeInput m_BiconvexThickFracUpSlider;
    SliderAdjRangeInput m_BiconvexThickLocSlider;
    SliderAdjRangeInput m_BiconvexThickLocLowSlider;
    ToggleButton m_BiconvexCircleArcToggle;
    LERadiusGUI m_BiconvexLERadius;

    GroupLayout m_WedgeGroup;
    SliderAdjRangeInput m_WedgeChordSlider;
    SliderAdjRangeInput m_WedgeThickChordSlider;
    SliderAdjRangeInput m_WedgeZCamberSlider;
    LERadiusGUI m_WedgeLERadius;
    ToggleButton m_WedgeSymmThickButton;
    SliderAdjRangeInput m_WedgeThickLocSlider;
    SliderAdjRangeInput m_WedgeThickLocLowSlider;
    SliderAdjRangeInput m_WedgeFlatUpSlider;
    SliderAdjRangeInput m_WedgeFlatLowSlider;
    SliderAdjRangeInput m_WedgeUForeUpSlider;
    SliderAdjRangeInput m_WedgeUForeLowSlider;
    SliderAdjRangeInput m_WedgeDuUpSlider;
    SliderAdjRangeInput m_WedgeDuLowSlider;
    CheckButton m_WedgeInvertButton;

    GroupLayout m_FuseFileGroup;
    DriverGroupBank m_FuseFileXSecDriverGroupBank;
    SliderAdjRangeInput m_FileHeightSlider;
    SliderAdjRangeInput m_FileWidthSlider;
    TriggerButton m_ReadFuseFileButton;

    GroupLayout m_AfFileGroup;
    TriggerButton m_AfReadFileButton;
    StringOutput m_AfFileNameOutput;
    CheckButton m_AfFileInvertButton;
    SliderAdjRangeInput m_AfFileChordSlider;
    SliderAdjRangeInput m_AfFileThickChordSlider;
    Output m_AfFileBaseThickChordOutput;
    TriggerButton m_AfFileFitCSTButton;
    Counter m_AfFileDegreeCounter;

    GroupLayout m_CSTAirfoilGroup;

    Output m_CSTThickChordOutput;

    SliderAdjRangeInput m_CSTChordSlider;

    TriggerButton m_UpDemoteButton;
    StringOutput m_UpDegreeOutput;
    TriggerButton m_UpPromoteButton;

    Fl_Scroll* m_CSTUpCoeffScroll;
    GroupLayout m_CSTUpCoeffLayout;

    TriggerButton m_LowDemoteButton;
    StringOutput m_LowDegreeOutput;
    TriggerButton m_LowPromoteButton;

    vector < SliderAdjRangeInput > m_UpCoeffSliderVec;

    Fl_Scroll* m_CSTLowCoeffScroll;
    GroupLayout m_CSTLowCoeffLayout;

    vector < SliderAdjRangeInput > m_LowCoeffSliderVec;

    CheckButton m_CSTInvertButton;
    CheckButton m_CSTContLERadButton;

    GroupLayout m_VKTGroup;
    SliderAdjRangeInput m_VKTChordSlider;
    SliderAdjRangeInput m_VKTEpsilonSlider;
    SliderAdjRangeInput m_VKTKappaSlider;
    SliderAdjRangeInput m_VKTTauSlider;
    CheckButton m_VKTInvertButton;
    Output m_VKTThickChordOutput;
    TriggerButton m_VKTFitCSTButton;
    Counter m_VKTDegreeCounter;

    GroupLayout m_FourDigitModGroup;
    StringOutput m_FourModNameOutput;
    CheckButton m_FourModInvertButton;
    SliderAdjRangeInput m_FourModChordSlider;
    SliderAdjRangeInput m_FourModThickChordSlider;
    SliderAdjRangeInput m_FourModCamberSlider;
    SliderAdjRangeInput m_FourModCLiSlider;
    ToggleButton m_FourModCamberButton;
    ToggleButton m_FourModCLiButton;
    ToggleRadioGroup m_FourModCamberGroup;
    SliderAdjRangeInput m_FourModCamberLocSlider;
    SliderAdjRangeInput m_FourModThicknessLocSlider;
    SliderAdjRangeInput m_FourModLERadIndexSlider;
    CheckButton m_FourModSharpTEButton;
    TriggerButton m_FourModFitCSTButton;
    Counter m_FourModDegreeCounter;

    GroupLayout m_FiveDigitGroup;
    StringOutput m_FiveNameOutput;
    CheckButton m_FiveInvertButton;
    SliderAdjRangeInput m_FiveChordSlider;
    SliderAdjRangeInput m_FiveThickChordSlider;
    SliderAdjRangeInput m_FiveCLiSlider;
    SliderAdjRangeInput m_FiveCamberLocSlider;
    CheckButton m_FiveSharpTEButton;
    TriggerButton m_FiveFitCSTButton;
    Counter m_FiveDegreeCounter;

    GroupLayout m_FiveDigitModGroup;
    StringOutput m_FiveModNameOutput;
    CheckButton m_FiveModInvertButton;
    SliderAdjRangeInput m_FiveModChordSlider;
    SliderAdjRangeInput m_FiveModThickChordSlider;
    SliderAdjRangeInput m_FiveModCLiSlider;
    SliderAdjRangeInput m_FiveModCamberLocSlider;
    SliderAdjRangeInput m_FiveModThicknessLocSlider;
    SliderAdjRangeInput m_FiveModLERadIndexSlider;
    CheckButton m_FiveModSharpTEButton;
    TriggerButton m_FiveModFitCSTButton;
    Counter m_FiveModDegreeCounter;

    GroupLayout m_OneSixSeriesGroup;
    StringOutput m_OneSixSeriesNameOutput;
    CheckButton m_OneSixSeriesInvertButton;
    SliderAdjRangeInput m_OneSixSeriesChordSlider;
    SliderAdjRangeInput m_OneSixSeriesThickChordSlider;
    SliderAdjRangeInput m_OneSixSeriesCLiSlider;
    CheckButton m_OneSixSeriesSharpTEButton;
    TriggerButton m_OneSixSeriesFitCSTButton;
    Counter m_OneSixSeriesDegreeCounter;

    // Variables used for slight differences in GUIs

    string m_XSecAliasLabel;
    string m_XSecCurveAliasLabel;

    bool m_XSecNameInputActive; // Flag to determine if XSecNameInput is used in this level of XSecScreen vs. added later in a derived class
    bool m_XSecNameInputControlled; // Flag to determine if the GUI has separate controls between XSec and XSecCurve name inputs

    bool m_XSecDriversActive; // Flag indicating if the width, area, etc. drivers should be shown
    bool m_XSecCurveCopyPasteActive; // Flag indicating if Copy Curve and Paste Curve should be shown

};

//==== Skin Screen ====//
class SkinScreen : public XSecScreen
{
public:
    SkinScreen( ScreenMgr* mgr, int w, int h, const string & title, const string & helpfile = string() );
    virtual ~SkinScreen()                               {}

    virtual bool Update( );
    virtual void CallBack( Fl_Widget *w );
    virtual void GuiDeviceCallBack( GuiDevice* device );
    static void staticScreenCB( Fl_Widget *w, void* data )
    {
        ( ( static_cast <SkinScreen*>( data ) )->CallBack( w ) );
    }

protected:

    virtual void PrepareDump();

    GroupLayout m_SkinLayout;

    // The Skinning tab carries its own tabs: the four fixed sides, and the user defined
    // spines that can be added between them.
    Fl_Tabs* m_SkinTabs;
    GroupLayout m_SpineLayout;

    IndexSelector m_SkinIndexSelector;

    StringInput m_SkinXSecCurveNameInput;

    //==== Spines sub tab ====//
    ColResizeBrowser* m_SpineBrowser;
    int m_ActiveSpine;

    // Which Geom m_ActiveSpine refers to, so it is not carried to another one.
    string m_ActiveSpineGeomID;

    SliderAdjRangeInput m_SpineWSlider;
    TriggerButton m_AddSpineButton;
    TriggerButton m_DelSpineButton;
    TriggerButton m_DelAllSpinesButton;
    ToggleButton m_SpineLRSymButton;
    ToggleButton m_SpineTBSymButton;

    SkinHeader m_SpineHeader;
    SkinControl m_SpineAngleSkinControl;
    SkinControl m_SpineSlewSkinControl;
    SkinControl m_SpineStrengthSkinControl;
    SkinControl m_SpineCurvatureSkinControl;

    virtual void UpdateSpineBrowser( SkinXSec* xs );

    ToggleButton m_AllSymButton;
    TriggerButton m_ClearSkinningButton;
    TriggerButton m_ClearAllSkinningButton;
    ToggleButton m_ShowSkinningTanToggle;
    ToggleButton m_ShowSkinningCurveToggle;

    ToggleButton m_CurveBasisToggle;
    SkinHeader m_TopHeader;
    SkinControl m_TopAngleSkinControl;
    SkinControl m_TopSlewSkinControl;
    SkinControl m_TopStrengthSkinControl;
    SkinControl m_TopCurvatureSkinControl;

    SkinHeader m_RightHeader;
    SkinControl m_RightAngleSkinControl;
    SkinControl m_RightSlewSkinControl;
    SkinControl m_RightStrengthSkinControl;
    SkinControl m_RightCurvatureSkinControl;

    ToggleButton m_TBSymButton;
    SkinHeader m_BottomHeader;
    SkinControl m_BottomAngleSkinControl;
    SkinControl m_BottomSlewSkinControl;
    SkinControl m_BottomStrengthSkinControl;
    SkinControl m_BottomCurvatureSkinControl;

    ToggleButton m_RLSymButton;
    SkinHeader m_LeftHeader;
    SkinControl m_LeftAngleSkinControl;
    SkinControl m_LeftSlewSkinControl;
    SkinControl m_LeftStrengthSkinControl;
    SkinControl m_LeftCurvatureSkinControl;

};

//==== Engine Model Screen ====//
class EngineModelScreen : public SkinScreen
{
public:
    EngineModelScreen( ScreenMgr* mgr, int w, int h, const string & title, const string & helpfile = string() );
    virtual ~EngineModelScreen()                               {}

    virtual void BuildEngineGUI( GroupLayout & layout );

    virtual bool Update( );
    virtual void CallBack( Fl_Widget *w );
    virtual void GuiDeviceCallBack( GuiDevice* device );

    static void staticScreenCB( Fl_Widget *w, void* data )
    {
        ( ( static_cast <EngineModelScreen*>( data ) )->CallBack( w ) );
    }

protected:

    Choice m_EngineGeomIOChoice;
    Choice m_EngineGeomInChoice;
    Choice m_EngineGeomOutChoice;

    ToggleButton m_EngineShowStationsToggle;

    ToggleRadioGroup m_EngineInFaceToggleGroup;
    ToggleButton m_EngineInFaceUToggle;
    ToggleButton m_EngineInFaceIndexToggle;

    ToggleRadioGroup m_EngineInLipToggleGroup;
    ToggleButton m_EngineInLipUToggle;
    ToggleButton m_EngineInLipIndexToggle;

    ToggleRadioGroup m_EngineOutFaceToggleGroup;
    ToggleButton m_EngineOutFaceUToggle;
    ToggleButton m_EngineOutFaceIndexToggle;

    ToggleRadioGroup m_EngineOutLipToggleGroup;
    ToggleButton m_EngineOutLipUToggle;
    ToggleButton m_EngineOutLipIndexToggle;

    SliderAdjRangeInput m_EngineInFaceUSlider;
    SliderAdjRangeInput m_EngineInLipUSlider;

    Counter m_EngineInFaceCounter;
    Counter m_EngineInLipCounter;

    SliderAdjRangeInput m_EngineOutFaceUSlider;
    SliderAdjRangeInput m_EngineOutLipUSlider;

    Counter m_EngineOutFaceCounter;
    Counter m_EngineOutLipCounter;

    Choice m_EngineInModeChoice;
    Choice m_EngineOutModeChoice;

    ToggleButton m_EngineRotExtensionFlagButton;

    SliderAdjRangeInput m_EngineExtendDistanceSlider;
    Choice m_EngineAutoExtensionSetChoice;
    ToggleButton m_EngineAutoExtensionFlagButton;
    int m_SelectedEngineExtensionSetChoiceIndex;

};

//==== Chevron Screen ====//
class ChevronScreen : public EngineModelScreen
{
public:
    ChevronScreen( ScreenMgr* mgr, int w, int h, const string & title, const string & helpfile = string() );
    virtual ~ChevronScreen()                               {}

    virtual bool Update( );
    virtual void CallBack( Fl_Widget *w );
    virtual void GuiDeviceCallBack( GuiDevice* device );
    static void staticScreenCB( Fl_Widget *w, void* data )
    {
        ( ( static_cast <ChevronScreen*>( data ) )->CallBack( w ) );
    }

protected:
    GroupLayout m_ModifyLayout;

    IndexSelector m_XsecModIndexSelector;

    StringInput m_ChevronXSecCurveNameInput;

    Choice m_ChevronModeChoice;

    SliderAdjRangeInput m_ChevTopAmpSlider;
    SliderAdjRangeInput m_ChevBottomAmpSlider;
    SliderAdjRangeInput m_ChevLeftAmpSlider;
    SliderAdjRangeInput m_ChevRightAmpSlider;

    SliderInput m_ChevNumberSlider;

    SliderAdjRangeInput m_ChevOnDutySlider;
    SliderAdjRangeInput m_ChevOffDutySlider;

    Choice m_ChevronExtentModeChoice;

    Choice m_ChevW01StartChoice;
    SliderAdjRangeInput m_ChevW01StartSlider;
    Choice m_ChevW01EndChoice;
    SliderAdjRangeInput m_ChevW01EndSlider;
    Choice m_ChevW01CenterChoice;
    SliderAdjRangeInput m_ChevW01CenterSlider;
    SliderAdjRangeInput m_ChevW01WidthSlider;

    SliderAdjRangeInput m_ChevDirTopAngleSlider;
    SliderAdjRangeInput m_ChevDirBottomAngleSlider;
    SliderAdjRangeInput m_ChevDirRightAngleSlider;
    SliderAdjRangeInput m_ChevDirLeftAngleSlider;

    SliderAdjRangeInput m_ChevDirTopSlewSlider;
    SliderAdjRangeInput m_ChevDirBottomSlewSlider;
    SliderAdjRangeInput m_ChevDirRightSlewSlider;
    SliderAdjRangeInput m_ChevDirLeftSlewSlider;

    ToggleButton m_ChevAngleAllSymButton;
    ToggleButton m_ChevAngleTBSymButton;
    ToggleButton m_ChevAngleRLSymButton;

    SliderAdjRangeInput m_ChevValleyRadSlider;
    SliderAdjRangeInput m_ChevPeakRadSlider;

};

class BlendScreen : public XSecScreen
{
public:
    BlendScreen( ScreenMgr* mgr, int w, int h, const string & title, const string & helpfile = string() );
    virtual ~BlendScreen()                               {}

    virtual bool Update( );
    virtual void CallBack( Fl_Widget *w );
    virtual void GuiDeviceCallBack( GuiDevice* gui_device );

    static void staticScreenCB( Fl_Widget *w, void* data )
    {
        ( static_cast <BlendScreen*> ( data ) )->CallBack( w );
    }

protected:

    GroupLayout m_BlendLayout;

    IndexSelector m_BlendIndexSelector;
    ToggleButton m_ShowBlendingToggle;

    GroupLayout m_InLELayout;
    Choice m_InLEChoice;
    SliderAdjRangeInput m_InLESweep;
    SliderAdjRangeInput m_InLEDihedral;
    SliderAdjRangeInput m_InLEStrength;

    GroupLayout m_InTELayout;
    Choice m_InTEChoice;
    SliderAdjRangeInput m_InTESweep;
    SliderAdjRangeInput m_InTEDihedral;
    SliderAdjRangeInput m_InTEStrength;

    GroupLayout m_OutLELayout;
    Choice m_OutLEChoice;
    SliderAdjRangeInput m_OutLESweep;
    SliderAdjRangeInput m_OutLEDihedral;
    SliderAdjRangeInput m_OutLEStrength;

    GroupLayout m_OutTELayout;
    Choice m_OutTEChoice;
    SliderAdjRangeInput m_OutTESweep;
    SliderAdjRangeInput m_OutTEDihedral;
    SliderAdjRangeInput m_OutTEStrength;

    StringInput m_BlendXSecCurveNameInput;
};

class XSecViewScreen : public BasicScreen
{
public:
    XSecViewScreen( ScreenMgr* mgr );
    virtual ~XSecViewScreen() {}
    virtual bool Update();
    virtual void Show();
    virtual void GuiDeviceCallBack( GuiDevice* device );

    virtual void UpdateDrawObj();
    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );

    virtual void SetXSecCurve( const string &xsc_id ) { m_XSecCurveID = xsc_id; };
protected:

    virtual XSecCurve* GetXSecCurve();

    VSPGUI::VspSubGlWindow * m_GlWin;

    GroupLayout m_MainLayout;
    GroupLayout m_BorderLayout;
    GroupLayout m_ColorLayout;
    GroupLayout m_ImageLayout;

    ColorPicker m_ColorPicker;

    ToggleButton m_Image;

    StringOutput m_FileOutput;
    TriggerButton m_FileSelect;

    SliderAdjRangeInput m_WScale;
    SliderAdjRangeInput m_HScale;
    ToggleButton m_PreserveAspect;
    ToggleButton m_FlipImageToggle;

    SliderAdjRangeInput m_XOffset;
    SliderAdjRangeInput m_YOffset;

    TriggerButton m_ResetDefaults;

    string m_XSecCurveID;

    DrawObj m_CurveDO;
};

class FeaXSecScreen : public BasicScreen
{
    public:
    FeaXSecScreen( ScreenMgr* mgr );
    virtual ~FeaXSecScreen()
    {
    }
    virtual bool Update();
    virtual void Show();

    protected:

    VSPGUI::VspSubGlWindow * m_GlWin;
};

class Background3DPreviewScreen : public BasicScreen
{
public:
    Background3DPreviewScreen( ScreenMgr* mgr );
    virtual ~Background3DPreviewScreen()
    {
    }
    virtual bool Update();
    virtual void Show();
    virtual void SetZoom();

    virtual void ResizeCallBack( Fl_Widget *w );
    static void staticResizeCB( Fl_Widget *w, void* data )
    {
        static_cast< Background3DPreviewScreen* >( data )->ResizeCallBack( w );
    }

protected:

    VSPGUI::BG3DSubGlWindow * m_GlWin;
};

#endif // !defined(SCREENBASE__INCLUDED_)
