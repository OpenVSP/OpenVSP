//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifdef WIN32
#undef _HAS_STD_BYTE
#define _HAS_STD_BYTE 0
#endif

#include <algorithm>
#include <cmath>
#include <cassert>
#include <cstdlib>
#include <set>

#include "MainGLWindow.h"
#include "PlotNav.h"

#include "Background3DMgr.h"
#include "BORGeom.h"
#include "Camera.h"
#include "CfdMeshScreen.h"
#include "Clipping.h"
#include "ClippingScreen.h"
#include "CurveEditScreen.h"
#include "Display.h"
#include "Entity.h"
#include "FitModelScreen.h"
#include "GeometryAnalysisScreen.h"
#include "GraphicEngine.h"
#include "GraphicSingletons.h"
#include "Image.h"
#include "LayoutMgr.h"
#include "Lighting.h"
#include "ManageBackground3DScreen.h"
#include "ManageCORScreen.h"
#include "ManageGeomScreen.h"
#include "ManageLightingScreen.h"
#include "ManageMeasureScreen.h"
#include "ManageViewScreen.h"
#include "MassPropScreen.h"
#include "MeasureMgr.h"
#include "Pickable.h"
#include "PickablePnts.h"
#include "Probe.h"
#include "Protractor.h"
#include "Routing.h"
#include "Renderable.h"
#include "RoutingScreen.h"
#include "Ruler.h"
#include "Scene.h"
#include "ScreenMgr.h"
#include "Selectable.h"
#include "SelectedLoc.h"
#include "SelectedPnt.h"
#include "StructAssemblyScreen.h"
#include "StructScreen.h"
#include "SurfaceIntersectionScreen.h"
#include "Texture2D.h"
#include "Vehicle.h"
#include "VehicleMgr.h"
#include "Viewport.h"
#include "Watermark.h"
#include "VSPAEROScreen.h"
#include "WaveDragScreen.h"
#include "Geom.h"
#include "APIDefines.h"
#include "AttributeManager.h"
#include "BndBox.h"
#include "FitModelMgr.h"
#include "MainVSPScreen.h"
#include "Marker.h"
#include "Matrix4d.h"
#include "NavProfile.h"
#include "Parm.h"
#include "ResultsMgr.h"
#include "SceneObject.h"
#include "ScreenBase.h"
#include "SelectedGeom.h"
#include "TextureMgr.h"
#include "TextureRepo.h"
#include "VspCurve.h"
#include "VspSurf.h"
#include "XSecCurve.h"

#pragma warning(disable:4244)

using namespace VSPGraphic;

namespace VSPGUI
{
VspGlWindow::VspGlWindow( int x, int y, int w, int h, ScreenMgr * mgr, DrawObj::ScreenEnum drawObjScreen )
    : Fl_Gl_Window( x, y, w, h, "VSP GL Window" ), m_Nav( this )
{
    mode( FL_RGB | FL_ALPHA | FL_DEPTH | FL_DOUBLE | FL_MULTISAMPLE );
    m_GEngine = new VSPGraphic::GraphicEngine();

    m_ScreenMgr = mgr;

    // Link this GUI to one of drawObj screen.
    m_LinkedScreen = drawObjScreen;

    // One Screen
    m_GEngine->getDisplay()->setDisplayLayout( 1, 1 );
    m_GEngine->getDisplay()->selectViewport( 0 );

    m_mouse_x = m_mouse_y = 0xFFFFFFF;
    m_PointerInside = false;
    m_ZTap = false;
    m_ZDown = false;

    m_initialized = false;

    m_prevViewport = -1;
    m_EscCancelled = false;

    m_ScreenMgr = mgr;

    m_hasSetSize = false;

#ifdef __APPLE__
#if FL_API_VERSION >= 10304
    Fl::use_high_res_GL( true );
#endif
#endif
}
VspGlWindow::~VspGlWindow()
{
    delete m_GEngine;
}

void VspGlWindow::setWindowLayout( int row, int column )
{
    m_GEngine->getDisplay()->setDisplayLayout( row, column );
    m_GEngine->getDisplay()->resize( pixel_w(), pixel_h() );
    m_GEngine->getDisplay()->selectViewport( 0 );
    m_prevViewport = 0;
}

void VspGlWindow::setView( VSPGraphic::Common::VSPenum type )
{
    m_GEngine->getDisplay()->changeView( type );
}

void VspGlWindow::relativePan( float x, float y )
{
    m_GEngine->getDisplay()->relativePan( x, y );
}

void VspGlWindow::setCOR( glm::vec3 center )
{
    m_GEngine->getDisplay()->setCOR( -center.x, -center.y, -center.z );
    m_GEngine->getDisplay()->center();
}

glm::vec3 VspGlWindow::getCOR()
{
    return m_GEngine->getDisplay()->getCOR() * -1.0f;
}

glm::vec2 VspGlWindow::getPanValues()
{
    return m_GEngine->getDisplay()->getPanValues();
}

void VspGlWindow::relativeZoom( float zoomValue )
{
    m_GEngine->getDisplay()->relativeZoom( zoomValue );
}

float VspGlWindow::getRelativeZoomValue()
{
    return m_GEngine->getDisplay()->getRelativeZoomValue();
}

void VspGlWindow::rotateSphere( float angleX, float angleY, float angleZ )
{
    m_GEngine->getDisplay()->rotateSphere( angleX, angleY, angleZ );
}

glm::vec3 VspGlWindow::getRotationEulerAngles()
{
    return m_GEngine->getDisplay()->getRotationEulerAngles();
}

void VspGlWindow::draw()
{
    // Initialize Glew when context is created.
    _initGLEW();

    if ( !valid() )
    {
        //===== Quick hack to set default opengl screen size (only run once) =====//
        if ( !m_hasSetSize )
        {
            m_GEngine->getDisplay()->setDefaultScreenSize( pixel_w(), pixel_h() );
            m_hasSetSize = true;
        }

        m_GEngine->getDisplay()->resize( pixel_w(), pixel_h() );
        UpdateViewportParms();

        //Make sure the current width and height update
        m_ScreenMgr->GetScreen( vsp::VSP_SCREENSHOT_SCREEN )->Update();
        m_ScreenMgr->GetScreen( vsp::VSP_VECTOR_SCREENSHOT_SCREEN )->Update();
    }

    m_GEngine->draw( m_mouse_x, m_mouse_y );
}

bool VspGlWindow::WriteVector( const std::string & fname, int filetype, bool autocrop, double scale )
{
    make_current();
    return m_GEngine->dumpScreenVector( fname, filetype, autocrop, scale );
}

int VspGlWindow::handle( int fl_event )
{
    // Move origin from upper left corner to lower left corner.
    int x = Fl::event_x();
    int y = h() - Fl::event_y();

    x *= pixels_per_unit();
    y *= pixels_per_unit();

    m_mouse_x = x;
    m_mouse_y = y;

    if ( fl_event == FL_ENTER || fl_event == FL_MOVE || fl_event == FL_DRAG || fl_event == FL_PUSH )
    {
        m_PointerInside = true;
    }
    else if ( fl_event == FL_LEAVE )
    {
        m_PointerInside = false;
    }

    int dx = Fl::event_dx();
    int dy = Fl::event_dy();

    switch( fl_event )
    {
    case FL_ENTER:
        cursor( FL_CURSOR_CROSS );
        return 1;

    case FL_LEAVE:
        cursor( FL_CURSOR_DEFAULT );
        // A key released while the pointer is elsewhere, e.g. over an open menu, is never seen here.
        m_Nav.ClearKeys();
        m_ZTap = false;
        m_ZDown = false;
        m_EscCancelled = false;
        return 1;

    case FL_PUSH:
    {
        m_ZTap = false;

        // Taking focus can handle other events first, which replace this one's location and state.
        int ex = Fl::e_x;
        int ey = Fl::e_y;
        int estate = Fl::e_state;
        int ekey = Fl::e_keysym;
        take_focus();
        Fl::e_x = ex;
        Fl::e_y = ey;
        Fl::e_state = estate;
        Fl::e_keysym = ekey;
        OnPush( x, y );
        return 1;
    }

    case FL_DRAG:
        OnDrag( x, y );
        ViewChanged();
        return 1;

    case FL_RELEASE:
        OnRelease( x, y );
        ViewChanged();
        return 1;

    case FL_MOUSEWHEEL:
        OnWheelScroll( dx, dy, x, y );
        ViewChanged();
        return 1;

    case FL_MOVE:
        if( m_GEngine->getScene()->isPickingEnabled() )
        {
            redraw();
        }
        return 1;

    case FL_KEYDOWN:
        return OnKeydown();

    case FL_KEYUP:
        return OnKeyup( x, y );

    case FL_FOCUS:
        return 1;

    case FL_UNFOCUS:
        m_Nav.ClearKeys();
        m_EscCancelled = false;
        return 1;
    }
    return Fl_Gl_Window::handle( fl_event );
}

void VspGlWindow::update()
{
    Vehicle* vPtr = VehicleMgr.GetVehicle();

    if ( vPtr && m_initialized )
    {
        make_current();

        VSPGraphic::Display * display = m_GEngine->getDisplay();
        if ( display )
        {
            VSPGraphic::Camera * camera = display->getCamera();
            if ( camera )
            {
                float zn, zf;

                vPtr->UpdateBBox();
                BndBox bb = vPtr->GetBndBox();

                float d = std::max( 10.0, bb.GetLargestDist() );

                vec3d cen = bb.GetCenter();

                zf = 2.0f * ( std::abs( cen[ cen.major_comp() ] ) + d );

                zf = std::max( zf, 2500.0f );

                zn = -zf;

                camera->setZNearFar( zn, zf );
            }

            if ( AttributeMgr.GetDirtyFlag( vsp::ATTR_GROUP_WATERMARK ) )
            {
                AttributeMgr.ClearDirtyFlag( vsp::ATTR_GROUP_WATERMARK );

                VSPGraphic::Viewport *vp = display->getViewport();

                if ( vp )
                {
                    VSPGraphic::Watermark * wm = vp->getWatermark();

                    if ( wm )
                    {
                        if ( AttributeMgr.GetAttributePtr( ATTR_WM_SHOW ) )
                        {
                            display->getViewport()->showWatermark( AttributeMgr.GetAttributePtr( ATTR_WM_SHOW )->GetBool( 0 ) );
                            if ( AttributeMgr.GetAttributePtr( ATTR_WM_TEXT ) )
                            {
                                wm->setText( AttributeMgr.GetAttributePtr( ATTR_WM_TEXT )->GetString( 0 ) );
                            }

                            if ( AttributeMgr.GetAttributePtr( ATTR_WM_TEXTSCALE ) )
                            {
                                wm->setTextScale( AttributeMgr.GetAttributePtr( ATTR_WM_TEXTSCALE )->GetDouble( 0 ) );
                            }

                            vec3d tc = vec3d(0.,0.,0.);
                            vec3d bc = vec3d(0.,0.,0.);
                            vec3d fc = vec3d(0.,0.,0.);
                            double ta = 0.;
                            double ba = 0.;
                            double fa = 0.;

                            if ( AttributeMgr.GetAttributePtr( ATTR_WM_TEXTCOLOR ) )
                            {
                                tc = AttributeMgr.GetAttributePtr( ATTR_WM_TEXTCOLOR )->GetVec3d( 0 );
                            }
                            if ( AttributeMgr.GetAttributePtr( ATTR_WM_TEXTALPHA ) )
                            {
                                ta = AttributeMgr.GetAttributePtr( ATTR_WM_TEXTALPHA )->GetDouble( 0 );
                            }
                            if ( AttributeMgr.GetAttributePtr( ATTR_WM_EDGECOLOR ) )
                            {
                                bc = AttributeMgr.GetAttributePtr( ATTR_WM_EDGECOLOR )->GetVec3d( 0 );
                            }
                            if ( AttributeMgr.GetAttributePtr( ATTR_WM_EDGEALPHA ) )
                            {
                                ba = AttributeMgr.GetAttributePtr( ATTR_WM_EDGEALPHA )->GetDouble( 0 );
                            }
                            if ( AttributeMgr.GetAttributePtr( ATTR_WM_FILLCOLOR ) )
                            {
                                fc = AttributeMgr.GetAttributePtr( ATTR_WM_FILLCOLOR )->GetVec3d( 0 );
                            }
                            if ( AttributeMgr.GetAttributePtr( ATTR_WM_FILLALPHA ) )
                            {
                                fa = AttributeMgr.GetAttributePtr( ATTR_WM_FILLALPHA )->GetDouble( 0 );
                            }

                            wm->setTextColor( tc.x(), tc.y(), tc.z(), ta );
                            wm->setLineColor( bc.x(), bc.y(), bc.z(), ba );
                            wm->setFillColor( fc.x(), fc.y(), fc.z(), fa );

                        }
                        else
                        {
                            display->getViewport()->showWatermark( false );
                        }
                    }
                }
            }
        }

        vector<DrawObj *> drawObjs;
        LoadAllDrawObjs( drawObjs );

        // Load Objects to Renderer.
        _update( drawObjs );

        for( int i = 0; i < (int)drawObjs.size(); i++ )
        {
            if( drawObjs[i]->m_Screen == m_LinkedScreen && drawObjs[i]->m_Visible )
            {
                drawObjs[i]->m_GeomChanged = false;
            }
        }
    }
}

void VspGlWindow::LoadAllDrawObjs( vector< DrawObj* > & drawObjs )
{
    Vehicle* vPtr = VehicleMgr.GetVehicle();

    if ( vPtr )
    {
        // Get Render Objects from Vehicle.
        vPtr->LoadDrawObjs( drawObjs );

        // Load Render Objects from fitModelScreen.
        FitModelScreen * fitModelScreen = dynamic_cast< FitModelScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_FIT_MODEL_SCREEN ) );
        if ( fitModelScreen )
        {
            fitModelScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from massPropScreen.
        MassPropScreen* massPropScreen = dynamic_cast<MassPropScreen*>
            ( m_ScreenMgr->GetScreen( vsp::VSP_MASS_PROP_SCREEN ) );
        if ( massPropScreen )
        {
            massPropScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from CfdMeshScreen.
        CfdMeshScreen * cfdScreen = dynamic_cast< CfdMeshScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_CFD_MESH_SCREEN ) );
        if( cfdScreen )
        {
            cfdScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from SurfaceIntersectionScreen.
        SurfaceIntersectionScreen * surfScreen = dynamic_cast< SurfaceIntersectionScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_SURFACE_INTERSECTION_SCREEN ) );
        if( surfScreen )
        {
            surfScreen->LoadDrawObjs( drawObjs );
        }

        // I don't like having this Update() here.  However, there does not appear
        // to be a better place to put it.  Vehicle::Update does not get called
        // frequently enough.
        MeasureMgr.Update();
        // Load Render Objects from measureScreen.
        ManageMeasureScreen * measureScreen = dynamic_cast< ManageMeasureScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_MEASURE_SCREEN ) );
        if( measureScreen )
        {
            measureScreen->LoadDrawObjs( drawObjs );
        }

        // Needed here because Background position can depend on bounding box size.
        Background3DMgr.Update();
        // Load Render Objects from ManageBackground3DScreen.
        ManageBackground3DScreen * bg3dScreen = dynamic_cast< ManageBackground3DScreen* >
        ( m_ScreenMgr->GetScreen( vsp::VSP_BACKGROUND3D_SCREEN ) );
        if( bg3dScreen )
        {
            bg3dScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from FeaStructScreen.
        StructScreen * structScreen = dynamic_cast< StructScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_STRUCT_SCREEN ) );
        if( structScreen )
        {
            structScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from FeaStructAssemblyScreen.
        StructAssemblyScreen * structAssemblyScreen = dynamic_cast< StructAssemblyScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_STRUCT_ASSEMBLY_SCREEN ) );
        if( structAssemblyScreen )
        {
            structAssemblyScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from lightScreen.
        ManageLightingScreen * lightScreen = dynamic_cast< ManageLightingScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_LIGHTING_SCREEN ) );
        if( lightScreen )
        {
            lightScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from geomScreen.
        ManageGeomScreen * geomScreen = dynamic_cast< ManageGeomScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_MANAGE_GEOM_SCREEN ) );
        if( geomScreen )
        {
            geomScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects for routing screen
        if ( geomScreen )
        {
            RoutingScreen * routingScreen = dynamic_cast<RoutingScreen*>
                ( geomScreen->GetGeomScreen( vsp::ROUTING_GEOM_SCREEN ) );
            if ( routingScreen )
            {
                routingScreen->LoadDrawObjs( drawObjs );
            }
        }

        // Load Render Objects from corScreen ( Center of Rotation ).
        ManageCORScreen * corScreen = dynamic_cast< ManageCORScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_COR_SCREEN ) );
        if( corScreen )
        {
            corScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from clipScreen ( Clipping ).
        ClippingScreen * clipScreen = dynamic_cast< ClippingScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_CLIPPING_SCREEN ) );
        if( clipScreen )
        {
            clipScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects from WDSrceen ( Wave Drag Tool)
        WaveDragScreen * WDScreen = dynamic_cast< WaveDragScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_WAVEDRAG_SCREEN ) );
        if( WDScreen )
        {
            WDScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects for VSP AERO Screen
        VSPAEROScreen * AeroScreen = dynamic_cast < VSPAEROScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_VSPAERO_SCREEN ) );
        if ( AeroScreen )
        {
            AeroScreen->LoadDrawObjs( drawObjs );
        }

        // Load Render Objects for Geometry Analysis
        GeometryAnalysisScreen * InterfereScreen = dynamic_cast < GeometryAnalysisScreen* >
            ( m_ScreenMgr->GetScreen( vsp::VSP_GEOMETRY_ANALYSIS_SCREEN ) );
        if ( InterfereScreen )
        {
            InterfereScreen->LoadDrawObjs( drawObjs );
        }
    }
}

void VspGlWindow::ResetDrawObjsGeomChangedFlags( vector< DrawObj* > & drawObjs, bool flag )
{
    for( int i = 0; i < (int)drawObjs.size(); i++ )
    {
        drawObjs[i]->m_GeomChanged = flag;
    }
}

void VspGlWindow::ResetDrawObjsGeomChangedFlags( bool flag )
{
    vector<DrawObj *> drawObjs;
    LoadAllDrawObjs( drawObjs );

    ResetDrawObjsGeomChangedFlags( drawObjs, flag );
}

void VspGlWindow::clearScene()
{
    m_GEngine->getScene()->clearScene();
    m_idMap.clear();
    m_GEngine->getDisplay()->getViewport()->clearBackground();
    m_GEngine->getDisplay()->getViewport()->clearFont();
}

void VspGlWindow::UpdateViewportParms()
{
    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );

    if ( main )
    {
        VSPGUI::VspGlWindow * glwin = main->GetGLWindow();

        if ( glwin == this )
        {
            Vehicle *veh = VehicleMgr.GetVehicle();
            if ( veh )
            {
                veh->m_ViewFromCamera = true;
                veh->m_ViewportSizeXValue.Set( pixel_w() );
                veh->m_ViewportSizeYValue.Set( pixel_h() );
                veh->m_ViewFromCamera = false;
            }
        }
    }
}

void VspGlWindow::UpdateCORParms()
{
    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );

    if ( main )
    {
        VSPGUI::VspGlWindow * glwin = main->GetGLWindow();

        if ( glwin == this )
        {
            Vehicle *veh = VehicleMgr.GetVehicle();

            if ( veh )
            {
                glm::vec3 center = getCOR();

                // A drag turning about a pivot of its own shows the rotation center it goes back to.
                glm::vec3 sticky;
                if ( m_Nav.GetStickyCOR( m_GEngine->getDisplay()->getCamera(), sticky ) )
                {
                    center = -sticky;
                }

                veh->m_ViewFromCamera = true;
                veh->m_CORXValue.Set( center.x );
                veh->m_CORYValue.Set( center.y );
                veh->m_CORZValue.Set( center.z );
                veh->m_ViewFromCamera = false;
            }
        }
    }
}

void VspGlWindow::UpdatePanParms()
{
    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );

    if ( main )
    {
        VSPGUI::VspGlWindow * glwin = main->GetGLWindow();

        if ( glwin == this )
        {
            Vehicle *veh = VehicleMgr.GetVehicle();

            if ( veh )
            {
                glm::vec2 currentPan = getPanValues();

                // With a pivot of a drag's own, show the pan that gives this image about the
                // rotation center shown in the COR Parms.
                VSPGraphic::Camera * camera = m_GEngine->getDisplay()->getCamera();
                glm::vec3 sticky;
                if ( camera && m_Nav.GetStickyCOR( camera, sticky ) )
                {
                    glm::dvec3 d = glm::dquat( camera->getViewRotation() ) * glm::dvec3( camera->getCOR() - sticky );
                    currentPan.x += d.x;
                    currentPan.y += d.y;
                }

                veh->m_ViewFromCamera = true;
                veh->m_PanXPosValue.Set( currentPan.x );
                veh->m_PanYPosValue.Set( currentPan.y );
                veh->m_ViewFromCamera = false;
            }
        }
    }
}

void VspGlWindow::UpdateZoomParms()
{
    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );

    if ( main )
    {
        VSPGUI::VspGlWindow * glwin = main->GetGLWindow();

        if ( glwin == this )
        {
            Vehicle *veh = VehicleMgr.GetVehicle();

            if ( veh )
            {
                double zoom = getRelativeZoomValue();

                veh->m_ViewFromCamera = true;
                veh->m_ZoomValue.Set( zoom );
                veh->m_ViewFromCamera = false;

                // The Parm's limits are tighter than the camera's, so a clamped value goes back.
                // The comparison allows for the camera's float, which sits just below the Parm's 1e-6.
                if ( std::abs( veh->m_ZoomValue.Get() - zoom ) > 1.0e-6 * zoom )
                {
                    veh->m_ViewDirty = true;
                }
            }
        }
    }
}

void VspGlWindow::UpdateRotationParms()
{
    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );

    if ( main )
    {
        VSPGUI::VspGlWindow * glwin = main->GetGLWindow();

        if ( glwin == this )
        {
            Vehicle *veh = VehicleMgr.GetVehicle();

            if ( veh )
            {
                glm::vec3 eulerValues = getRotationEulerAngles();

                veh->m_ViewFromCamera = true;
                veh->m_XRotationValue.Set( eulerValues[0] * ( 180.0 / M_PI ) );
                veh->m_YRotationValue.Set( eulerValues[1] * ( 180.0 / M_PI ) );
                veh->m_ZRotationValue.Set( eulerValues[2] * ( 180.0 / M_PI ) );
                veh->m_ViewFromCamera = false;
            }
        }
    }
}

void VspGlWindow::UpdateAllViewParms()
{
    UpdateViewportParms();
    UpdateCORParms();
    UpdatePanParms();
    UpdateZoomParms();
    UpdateRotationParms();
}

void VspGlWindow::GetZoomLimits( double & lo, double & hi )
{
    lo = 0.0;
    hi = 1.0e12;

    MainVSPScreen* main = dynamic_cast< MainVSPScreen* >( m_ScreenMgr->GetScreen( vsp::VSP_MAIN_SCREEN ) );

    if ( main && main->GetGLWindow() == this )
    {
        Vehicle *veh = VehicleMgr.GetVehicle();
        if ( veh )
        {
            lo = veh->m_ZoomValue.GetLowerLimit();
            hi = veh->m_ZoomValue.GetUpperLimit();
        }
    }
}

void VspGlWindow::ViewChanged()
{
    if ( m_ViewChangedCB )
    {
        m_ViewChangedCB();
    }
}

bool VspGlWindow::GetPointer( int & ex, int & ey )
{
    if ( !m_PointerInside )
    {
        return false;
    }
    double ppu = pixels_per_unit();
    ex = ( int )std::floor( m_mouse_x / ppu );
    ey = h() - ( int )std::floor( m_mouse_y / ppu );
    return ex >= 0 && ey >= 0 && ex < w() && ey < h();
}

bool VspGlWindow::ProbeSurface( int ex, int ey, glm::vec3 & hit, std::string * geomId,
                                const std::vector < std::string > * onlyGeoms )
{
    if ( geomId )
    {
        geomId->clear();
    }

    if ( !m_initialized || !shown() )
    {
        return false;
    }

    make_current();

    // The framebuffer pixel under the center of the screen point, origin at the lower left.
    double ppu = pixels_per_unit();
    int px = ( int )std::floor( ( ex + 0.5 ) * ppu );
    int py = pixel_h() - 1 - ( int )std::floor( ( ey + 0.5 ) * ppu );

    VSPGraphic::LayoutMgr * layout = m_GEngine->getDisplay()->getLayoutMgr();
    int ivp = layout->findViewport( px, py );
    if ( ivp < 0 )
    {
        return false;
    }

    // Two screen points either way.
    int radius = ( int )std::ceil( 2.0 * ppu );

    // The draw objects of the Geoms that may be hit.
    std::set < unsigned int > only;
    if ( onlyGeoms )
    {
        for ( std::unordered_map < std::string, ID >::iterator it = m_idMap.begin(); it != m_idMap.end(); ++it )
        {
            std::string base = it->second.geomID.substr( 0, vsp::ID_LENGTH_PARMCONTAINER );
            if ( std::find( onlyGeoms->begin(), onlyGeoms->end(), base ) != onlyGeoms->end() )
            {
                only.insert( it->second.bufferID );
            }
        }
        if ( only.empty() )
        {
            return false;
        }
    }
    const std::set < unsigned int > * onlyp = nullptr;
    if ( onlyGeoms )
    {
        onlyp = &only;
    }

    if ( !geomId )
    {
        return m_Probe.probe( m_GEngine->getScene(), layout->getViewports()[ ivp ], px, py, radius, hit, nullptr, onlyp );
    }

    unsigned int object = 0xFFFFFFFF;
    if ( !m_Probe.probe( m_GEngine->getScene(), layout->getViewports()[ ivp ], px, py, radius, hit, &object, onlyp ) )
    {
        return false;
    }

    // A Geom's draw object IDs start with the Geom's ID: "_0", "Degen_Surf_0", "Arrows", ...
    ID * id = _findID( object );
    Vehicle * veh = VehicleMgr.GetVehicle();
    if ( id && veh )
    {
        std::string base = id->geomID.substr( 0, vsp::ID_LENGTH_PARMCONTAINER );
        if ( veh->FindGeom( base ) )
        {
            *geomId = base;
        }
    }
    return true;
}

void VspGlWindow::ClickSelect( const std::string & geomId, bool add, bool toggle )
{
    Vehicle * veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        return;
    }

    vector < string > active = veh->GetActiveGeomVec();
    vector < string >::iterator it = std::find( active.begin(), active.end(), geomId );

    if ( geomId.empty() )
    {
        if ( add || toggle )
        {
            return;
        }
        active.clear();
    }
    else if ( toggle )
    {
        if ( it != active.end() )
        {
            active.erase( it );
        }
        else
        {
            active.push_back( geomId );
        }
    }
    else if ( add )
    {
        if ( it == active.end() )
        {
            active.push_back( geomId );
        }
    }
    else
    {
        active.clear();
        active.push_back( geomId );
    }

    // Through the Geom screen, so its browser and the Geom's own screen follow.
    ManageGeomScreen * geomScreen = dynamic_cast < ManageGeomScreen * >
        ( m_ScreenMgr->GetScreen( vsp::VSP_MANAGE_GEOM_SCREEN ) );
    if ( geomScreen )
    {
        geomScreen->SetActiveGeoms( active );
    }
    else
    {
        veh->SetActiveGeomVec( active );
        m_ScreenMgr->SetUpdateFlag( true );
    }
}

void VspGlWindow::_initGLEW()
{
    if( !m_initialized )
    {
        VSPGraphic::GraphicEngine::initGlew();

        m_initialized = true;
    }
}


// Hand the viewport the color scale that a visible color mapped object asked for, or turn it
// off when nothing did.  The ramp is sampled here so the scale and the surfaces it explains
// are coming from the same function.
void VspGlWindow::_updateColorScale( const std::vector<DrawObj *> &objects )
{
    Display * dis = m_GEngine->getDisplay();

    if ( !dis )
    {
        return;
    }

    VSPGraphic::Viewport * vpt = dis->getViewport();

    if ( !vpt )
    {
        return;
    }

    for( int i = 0; i < (int)objects.size(); i++ )
    {
        if ( objects[i]->m_ColorScaleFlag && objects[i]->m_Visible )
        {
            const int nstop = 17;
            std::vector < glm::vec3 > stops( nstop );

            for ( int k = 0; k < nstop; k++ )
            {
                vec3d c = DrawObj::qualityColorRamp( ( double )k / ( double )( nstop - 1 ) );
                stops[k] = glm::vec3( ( float )c.x(), ( float )c.y(), ( float )c.z() );
            }

            vpt->setColorScale( true, objects[i]->m_ColorScaleTitle,
                                objects[i]->m_ColorScaleLoLabel,
                                objects[i]->m_ColorScaleMidLabel,
                                objects[i]->m_ColorScaleHiLabel, stops );
            return;
        }
    }

    std::vector < glm::vec3 > none;
    vpt->setColorScale( false, "", "", "", "", none );
}

void VspGlWindow::_update( const std::vector<DrawObj *> &objects )
{
    // Check for changes in DrawObjs and adjust accordingly.
    _updateBuffer( objects );

    // A color mapped object asks for a scale to read it by.  Asked for every frame, so it
    // goes away by itself when whatever wanted it stops being drawn.
    _updateColorScale( objects );

    // Get view Z vector for 3D background visibility check.
    Display * dis = m_GEngine->getDisplay();
    if ( dis )
    {
        Viewport * vpt = dis->getViewport();
        if ( vpt )
        {
            Camera * cam = vpt->getCamera();
            if ( cam )
            {
                glm::mat4 mvm = cam->getModelViewMatrix();

                vec3d v( mvm[0][2], mvm[1][2], mvm[2][2] );

                for( int i = 0; i < (int)objects.size(); i++ )
                {
                    if ( objects[i]->m_VisibleDirFlag )
                    {
                        if ( objects[i]->m_VisibleDirBothFlag )
                        {
                            if ( acos( std::abs( dot( objects[ i ]->m_VisibleDir, v ) ) ) * ( 180.0 / M_PI ) > objects[ i ]->m_VisTol )
                            {
                                objects[ i ]->m_Visible = false;
                            }
                        }
                        else
                        {
                            if ( acos( dot( objects[ i ]->m_VisibleDir, v ) ) * ( 180.0 / M_PI ) > objects[ i ]->m_VisTol )
                            {
                                objects[ i ]->m_Visible = false;
                            }
                        }
                    }
                }
            }
        }
    }

    // Process all geometry renderable first, then all labels, pickables, lastly the markers.  Order matters.
    for( int i = 0; i < (int)objects.size(); i++ )
    {
        // If this DrawObj is aimed for other screen, ignore.
        if( objects[i]->m_Screen != m_LinkedScreen )
        {
            continue;
        }

        // Load Settings.
        float red, green, blue;
        float lineWidth;

        red = ( float )objects[i]->m_LineColor.x();
        green = ( float )objects[i]->m_LineColor.y();
        blue = ( float )objects[i]->m_LineColor.z();

        lineWidth = ( float )objects[i]->m_LineWidth;

        unsigned int id;
        ID * idPtr = _findID( objects[i]->m_GeomID );
        if( idPtr )
        {
            id = idPtr->bufferID;
        }
        else
        {
            id = 0xFFFFFFFF;
        }

        VSPGraphic::Entity * eObj;

        // A hidden object's data is sent to the graphics card when it is first drawn, not each
        // time it changes, and its m_GeomChanged stays set until then.
        bool loaddata = objects[i]->m_GeomChanged && objects[i]->m_Visible;

        switch( objects[i]->m_Type )
        {
        case DrawObj::VSP_SETTING:
            _setLighting( objects[i] );
            break;

        case DrawObj::VSP_CLIP:
            _setClipping( objects[i] );
            break;

        case DrawObj::VSP_WIRE_MESH:
            // Create new scene object if needed.
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                // Update scene object.
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadXSecData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_TRIS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_TRIANGLES );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadTrisData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_HIDDEN_MESH:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_SOLID );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadXSecData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_HIDDEN_TRIS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_TRIANGLES );
                eObj->setRenderStyle( Common::VSP_DRAW_SOLID );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadTrisData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_HIDDEN_TRIS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_TRIANGLES );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_SOLID );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadTrisData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_MAPPED_TRIS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_TRIANGLES );
                eObj->setRenderStyle( Common::VSP_DRAW_MAPPED );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadTrisData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_MAPPED_TRIS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_TRIANGLES );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_MAPPED );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadTrisData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_CFD_HIDDEN_TRIS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_CFD_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_TRIANGLES );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_TRANSPARENT_BACK );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadTrisData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_SHADED_TRIS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_CFD_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_TRIANGLES );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_SHADED );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                                   objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                                   objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadTrisData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_HIDDEN_QUADS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_SOLID );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadQuadsData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_CFD_HIDDEN_QUADS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_CFD_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_TRANSPARENT_BACK );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadQuadsData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_SHADED_QUADS:
            if ( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if ( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_SHADED );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                                   objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                                   objects[i]->m_MaterialInfo.Shininess );

                if ( loaddata )
                {
                    _loadQuadsData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_QUADS:
            if ( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if ( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                                   objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                                   objects[i]->m_MaterialInfo.Shininess );

                if ( loaddata )
                {
                    _loadQuadsData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_SHADED_QUADS:
            if ( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if ( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_SHADED );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                                   objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                                   objects[i]->m_MaterialInfo.Shininess );

                if ( loaddata )
                {
                    _loadQuadsData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_MAPPED_QUADS:
            if ( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if ( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_MAPPED );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                                   objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                                   objects[i]->m_MaterialInfo.Shininess );

                if ( loaddata )
                {
                    _loadQuadsData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_WIRE_MAPPED_QUADS:
            if ( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if ( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_WIRE_FRAME_MAPPED );
                eObj->setLineColor( red, green, blue );
                eObj->setLineWidth( lineWidth );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                                   objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                                   objects[i]->m_MaterialInfo.Shininess );

                if ( loaddata )
                {
                    _loadQuadsData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_SHADED_MESH:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_SHADED );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadXSecData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_SHADED_TRIS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_TRIANGLES );
                eObj->setRenderStyle( Common::VSP_DRAW_SHADED );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadTrisData( eObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_TEXTURED_MESH:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_TEXTURED );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadXSecData( eObj, objects[i] );
                }
                _updateTextures( objects[i] );
            }
            break;

        case DrawObj::VSP_TEXTURED_MESH_FLAT:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setLighting( nullptr );
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_TEXTURED );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadXSecData( eObj, objects[i] );
                }
                _updateTextures( objects[i] );
            }
            break;

        case DrawObj::VSP_TEXTURED_MESH_FLAT_TRANSPARENT_BACK:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ENTITY, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            eObj = dynamic_cast<VSPGraphic::Entity*> ( m_GEngine->getScene()->getObject( id ) );
            if( eObj )
            {
                eObj->setLighting( nullptr );
                eObj->setVisibility( objects[i]->m_Visible );
                eObj->setPrimType( Common::VSP_QUADS );
                eObj->setRenderStyle( Common::VSP_DRAW_TEXTURED_TRANSPARENT_BACK );

                eObj->setMaterial( objects[i]->m_MaterialInfo.Ambient, objects[i]->m_MaterialInfo.Diffuse,
                    objects[i]->m_MaterialInfo.Specular, objects[i]->m_MaterialInfo.Emission,
                    objects[i]->m_MaterialInfo.Shininess );

                if( loaddata )
                {
                    _loadXSecData( eObj, objects[i] );
                }
                _updateTextures( objects[i] );
            }
            break;

        default:
            break;
        }
    }

    // Process Labels.  Order Matters.
    for( int i = 0; i < ( int )objects.size(); i++ )
    {
        // If this DrawObj is aimed for other screen, ignore.
        if( objects[i]->m_Screen != m_LinkedScreen )
        {
            continue;
        }

        unsigned int id;
        ID * idPtr = _findID( objects[i]->m_GeomID );
        if( idPtr )
        {
            id = idPtr->bufferID;
        }
        else
        {
            id = 0xFFFFFFFF;
        }

        VSPGraphic::Probe * probe = nullptr;
        VSPGraphic::Ruler * ruler = nullptr;
        VSPGraphic::Protractor * protractor = nullptr;
        VSPGraphic::Routing * routing = nullptr;

        // As above, a hidden object's data waits until it is drawn.
        bool loaddata = objects[i]->m_GeomChanged && objects[i]->m_Visible;

        switch( objects[i]->m_Type )
        {
        case DrawObj::VSP_PROTRACTOR:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_PROTRACTOR, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            protractor = dynamic_cast<VSPGraphic::Protractor*> ( m_GEngine->getScene()->getObject( id ) );
            if( protractor )
            {
                protractor->setVisibility( objects[i]->m_Visible );

                protractor->setTextColor( (float)objects[i]->m_TextColor.x(),
                    (float)objects[i]->m_TextColor.y(),
                    (float)objects[i]->m_TextColor.z() );

                protractor->setTextSize( (float)objects[i]->m_TextSize );

                glm::vec3 start, mid, end, label_dir;

                switch( objects[i]->m_Protractor.Step )
                {
                case DrawObj::VSP_PROTRACTOR_STEP_ZERO:
                    protractor->reset();
                    break;

                case DrawObj::VSP_PROTRACTOR_STEP_ONE:
                    start = glm::vec3( objects[i]->m_Protractor.Start.x(),
                        objects[i]->m_Protractor.Start.y(),
                        objects[i]->m_Protractor.Start.z() );
                    protractor->placeProtractor( start );
                    break;

                case DrawObj::VSP_PROTRACTOR_STEP_TWO:
                    start = glm::vec3( objects[i]->m_Protractor.Start.x(),
                        objects[i]->m_Protractor.Start.y(),
                        objects[i]->m_Protractor.Start.z() );
                    mid = glm::vec3( objects[i]->m_Protractor.Mid.x(),
                        objects[i]->m_Protractor.Mid.y(),
                        objects[i]->m_Protractor.Mid.z() );
                    protractor->placeProtractor( start, mid );
                    break;

                case DrawObj::VSP_PROTRACTOR_STEP_THREE:
                    start = glm::vec3( objects[i]->m_Protractor.Start.x(),
                        objects[i]->m_Protractor.Start.y(),
                        objects[i]->m_Protractor.Start.z() );
                    mid = glm::vec3( objects[i]->m_Protractor.Mid.x(),
                        objects[i]->m_Protractor.Mid.y(),
                        objects[i]->m_Protractor.Mid.z() );
                    end = glm::vec3( objects[i]->m_Protractor.End.x(),
                        objects[i]->m_Protractor.End.y(),
                        objects[i]->m_Protractor.End.z() );
                    label_dir = glm::vec3( objects[i]->m_Protractor.Label_Dir.x(),
                                           objects[i]->m_Protractor.Label_Dir.y(),
                                           objects[i]->m_Protractor.Label_Dir.z() );
                    protractor->placeProtractor( start, mid, end, label_dir, objects[i]->m_Protractor.Label );
                    break;

                case DrawObj::VSP_PROTRACTOR_STEP_COMPLETE:
                    start = glm::vec3( objects[i]->m_Protractor.Start.x(),
                        objects[i]->m_Protractor.Start.y(),
                        objects[i]->m_Protractor.Start.z() );
                    mid = glm::vec3( objects[i]->m_Protractor.Mid.x(),
                        objects[i]->m_Protractor.Mid.y(),
                        objects[i]->m_Protractor.Mid.z() );
                    end = glm::vec3( objects[i]->m_Protractor.End.x(),
                        objects[i]->m_Protractor.End.y(),
                        objects[i]->m_Protractor.End.z() );
                    label_dir = glm::vec3( objects[i]->m_Protractor.Label_Dir.x(),
                                           objects[i]->m_Protractor.Label_Dir.y(),
                                           objects[i]->m_Protractor.Label_Dir.z() );
                    protractor->placeProtractor( start, mid, end, label_dir, objects[i]->m_Protractor.Offset, objects[i]->m_Protractor.Label, objects[i]->m_Protractor.Dir );
                    break;

                default:
                    break;
                }
            }
            break;

        case DrawObj::VSP_RULER:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_RULER, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            ruler = dynamic_cast<VSPGraphic::Ruler*> ( m_GEngine->getScene()->getObject( id ) );
            if( ruler )
            {
                ruler->setVisibility( objects[i]->m_Visible );

                ruler->setTextColor( (float)objects[i]->m_TextColor.x(),
                    (float)objects[i]->m_TextColor.y(),
                    (float)objects[i]->m_TextColor.z() );

                ruler->setTextSize( (float)objects[i]->m_TextSize );

                glm::vec3 start, end, offset;

                switch( objects[i]->m_Ruler.Step )
                {
                case DrawObj::VSP_RULER_STEP_ZERO:
                    ruler->reset();
                    break;

                case DrawObj::VSP_RULER_STEP_ONE:
                    start = glm::vec3( objects[i]->m_Ruler.Start.x(),
                        objects[i]->m_Ruler.Start.y(),
                        objects[i]->m_Ruler.Start.z() );
                    ruler->placeRuler( start );
                    break;

                case DrawObj::VSP_RULER_STEP_TWO:
                    start = glm::vec3( objects[i]->m_Ruler.Start.x(),
                        objects[i]->m_Ruler.Start.y(),
                        objects[i]->m_Ruler.Start.z() );
                    end = glm::vec3( objects[i]->m_Ruler.End.x(),
                        objects[i]->m_Ruler.End.y(),
                        objects[i]->m_Ruler.End.z() );
                    ruler->placeRuler( start, end, objects[i]->m_Ruler.Label );
                    break;

                case DrawObj::VSP_RULER_STEP_COMPLETE:
                    start = glm::vec3( objects[i]->m_Ruler.Start.x(),
                        objects[i]->m_Ruler.Start.y(),
                        objects[i]->m_Ruler.Start.z() );
                    end = glm::vec3( objects[i]->m_Ruler.End.x(),
                        objects[i]->m_Ruler.End.y(),
                        objects[i]->m_Ruler.End.z() );
                    offset = glm::vec3( objects[i]->m_Ruler.Offset.x(),
                        objects[i]->m_Ruler.Offset.y(),
                        objects[i]->m_Ruler.Offset.z() );
                    ruler->placeRuler( start, end, offset, objects[i]->m_Ruler.Label, objects[i]->m_Ruler.Dir );
                    break;

                default:
                    break;
                }
            }
            break;

        case DrawObj::VSP_PROBE:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_PROBE, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            probe = dynamic_cast<VSPGraphic::Probe*> ( m_GEngine->getScene()->getObject( id ) );
            if( probe )
            {
                probe->setVisibility( objects[i]->m_Visible );

                probe->setTextColor( (float)objects[i]->m_TextColor.x(),
                    (float)objects[i]->m_TextColor.y(),
                    (float)objects[i]->m_TextColor.z() );

                probe->setTextSize( (float)objects[i]->m_TextSize );

                glm::vec3 pt, norm;
                float len;

                switch( objects[i]->m_Probe.Step )
                {
                case DrawObj::VSP_PROBE_STEP_ZERO:
                    probe->reset();
                    break;

                case DrawObj::VSP_PROBE_STEP_ONE:
                    pt = glm::vec3( objects[i]->m_Probe.Pt.x(),
                        objects[i]->m_Probe.Pt.y(),
                        objects[i]->m_Probe.Pt.z() );
                    norm = glm::vec3( objects[i]->m_Probe.Norm.x(),
                        objects[i]->m_Probe.Norm.y(),
                        objects[i]->m_Probe.Norm.z() );
                    probe->placeProbe( pt, norm, objects[i]->m_Probe.Label );
                    break;

                case DrawObj::VSP_PROBE_STEP_COMPLETE:
                    pt = glm::vec3( objects[i]->m_Probe.Pt.x(),
                        objects[i]->m_Probe.Pt.y(),
                        objects[i]->m_Probe.Pt.z() );
                    norm = glm::vec3( objects[i]->m_Probe.Norm.x(),
                        objects[i]->m_Probe.Norm.y(),
                        objects[i]->m_Probe.Norm.z() );
                    len = objects[i]->m_Probe.Len;
                    probe->placeProbe( pt, norm, len, objects[i]->m_Probe.Label );
                    break;

                default:
                    break;
                }
            }
            break;

        case DrawObj::VSP_ROUTING:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_ROUTING, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            routing = dynamic_cast<VSPGraphic::Routing*> ( m_GEngine->getScene()->getObject( id ) );
            if( routing )
            {
                routing->setVisibility( objects[i]->m_Visible );

                routing->setLiveIndex( objects[i]->m_Routing.LiveIndex );

                if( loaddata )
                {
                    routing->_v.clear();
                    int npt = objects[i]->m_PntVec.size();
                    routing->_v.reserve( npt );

                    for ( int j = 0; j < npt; j++ )
                    {
                        vec3d &pt = objects[i]->m_PntVec[j];
                        routing->_v.push_back( glm::vec3( pt.v[0], pt.v[1], pt.v[2] ) );
                    }

                }
            }
            break;

        default:
            break;
       }
    }

    // Now process all pickables.  Order matters.

    // Reset flag to show all selections.  This prevents selections from permanently hidden
    // due to misuse of VSP_PICK_VERTEX_HIDE_SELECTION object.
    m_GEngine->getScene()->showSelection();

    for( int i = 0; i < ( int )objects.size(); i++ )
    {
        // If this DrawObj is aimed for other screen, ignore.
        if( objects[i]->m_Screen != m_LinkedScreen )
        {
            continue;
        }

        unsigned int id;
        ID * idPtr = _findID( objects[i]->m_GeomID );
        if( idPtr )
        {
            id = idPtr->bufferID;
        }
        else
        {
            id = 0xFFFFFFFF;
        }

        Pickable * pObj;
        PickablePnts * ppntObj;

        switch( objects[i]->m_Type )
        {
        case DrawObj::VSP_PICK_GEOM:
            if( id == 0xFFFFFFFF )
            {
                ID * sourceId = _findID( objects[i]->m_PickSourceID );
                if( sourceId )
                {
                    m_GEngine->getScene()->createObject( Common::VSP_OBJECT_PICK_GEOM, &id, sourceId->bufferID );

                    ID idInfo;
                    idInfo.bufferID = id;
                    idInfo.geomID = objects[i]->m_GeomID;
                    m_idMap[ idInfo.geomID ] = idInfo;
                }
            }
            pObj = dynamic_cast<Pickable*> ( m_GEngine->getScene()->getObject( id ) );
            if( pObj )
            {
                pObj->setVisibility( objects[i]->m_Visible );
                pObj->setGroup( objects[i]->m_FeedbackGroup );
                pObj->update();
            }
            break;

        case DrawObj::VSP_PICK_VERTEX:
            if( id == 0xFFFFFFFF )
            {
                ID * sourceId = _findID( objects[i]->m_PickSourceID );
                if(sourceId)
                {
                    m_GEngine->getScene()->createObject( Common::VSP_OBJECT_PICK_VERTEX, &id, sourceId->bufferID );

                    ID idInfo;
                    idInfo.bufferID = id;
                    idInfo.geomID = objects[i]->m_GeomID;
                    m_idMap[ idInfo.geomID ] = idInfo;
                }
            }
            ppntObj = dynamic_cast<PickablePnts*> ( m_GEngine->getScene()->getObject( id ) );
            if( ppntObj )
            {
                ppntObj->setVisibility( objects[i]->m_Visible );
                ppntObj->setGroup( objects[i]->m_FeedbackGroup );
                ppntObj->setPointSize( objects[i]->m_PointSize );
                ppntObj->update();
            }
            break;

        case DrawObj::VSP_PICK_LOCATION:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_PICK_LOCATION, &id, 0 );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            pObj = dynamic_cast<Pickable*> ( m_GEngine->getScene()->getObject( id ) );
            if( pObj )
            {
                pObj->setVisibility( objects[i]->m_Visible );
                pObj->setGroup( objects[i]->m_FeedbackGroup );
                pObj->update();
            }
            break;

        default:
            break;
        }
    }

    // Now process all markers.  Order matters.
    for( int i = 0; i < ( int )objects.size(); i++ )
    {
        // If this DrawObj is aimed for other screen, ignore.
        if( objects[i]->m_Screen != m_LinkedScreen )
        {
            continue;
        }

        // Load Settings.
        float red, green, blue;
        float lineWidth;

        int stippleFactor;
        int stipplePattern;
        bool stippleFlag;

        red = ( float )objects[i]->m_LineColor.x();
        green = ( float )objects[i]->m_LineColor.y();
        blue = ( float )objects[i]->m_LineColor.z();

        lineWidth = ( float )objects[i]->m_LineWidth;

        stippleFactor = objects[i]->m_StippleFactor;
        stipplePattern = objects[i]->m_StipplePattern;
        stippleFlag = objects[i]->m_StippleFlag;

        unsigned int id;
        ID * idPtr = _findID( objects[i]->m_GeomID );
        if( idPtr )
        {
            id = idPtr->bufferID;
        }
        else
        {
            id = 0xFFFFFFFF;
        }

        Renderable * rObj;

        // As above, a hidden marker's data waits until it is drawn.
        bool loaddata = objects[i]->m_GeomChanged && objects[i]->m_Visible;

        switch( objects[i]->m_Type )
        {
        case DrawObj::VSP_POINTS:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_MARKER, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }

            rObj = dynamic_cast<Renderable*> ( m_GEngine->getScene()->getObject( id ) );
            if( rObj )
            {
                rObj->setVisibility( objects[i]->m_Visible );
                rObj->setPrimType( VSPGraphic::Common::VSP_POINTS );
                rObj->setPointColor( objects[i]->m_PointColor.x(),
                    objects[i]->m_PointColor.y(), objects[i]->m_PointColor.z() );
                rObj->setPointSize( objects[i]->m_PointSize );

                // Update buffer data if needed.
                if( loaddata )
                {
                    _loadMarkData( rObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_LINES:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_MARKER, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }

            rObj = dynamic_cast<Renderable*> ( m_GEngine->getScene()->getObject( id ) );
            if( rObj )
            {
                rObj->setVisibility( objects[i]->m_Visible );
                rObj->setPrimType( VSPGraphic::Common::VSP_LINES );
                rObj->setLineColor( red, green, blue );
                rObj->setLineWidth( lineWidth );
                rObj->setStippleFactor( stippleFactor );
                rObj->setStipplePattern( stipplePattern );
                rObj->setStippleFlag( stippleFlag );

                if( loaddata )
                {
                    _loadMarkData( rObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_LINE_LOOP:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_MARKER, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            rObj = dynamic_cast<Renderable*> ( m_GEngine->getScene()->getObject( id ) );
            if( rObj )
            {
                rObj->setVisibility( objects[i]->m_Visible );
                rObj->setPrimType( VSPGraphic::Common::VSP_LINE_LOOP );
                rObj->setLineColor( red, green, blue );
                rObj->setLineWidth( lineWidth );
                rObj->setStippleFactor( stippleFactor );
                rObj->setStipplePattern( stipplePattern );
                rObj->setStippleFlag( stippleFlag );

                if( loaddata )
                {
                    _loadMarkData( rObj, objects[i] );
                }
            }
            break;

        case DrawObj::VSP_LINE_STRIP:
            if( id == 0xFFFFFFFF )
            {
                m_GEngine->getScene()->createObject( Common::VSP_OBJECT_MARKER, &id );

                ID idInfo;
                idInfo.bufferID = id;
                idInfo.geomID = objects[i]->m_GeomID;
                m_idMap[ idInfo.geomID ] = idInfo;
            }
            rObj = dynamic_cast<Renderable*> ( m_GEngine->getScene()->getObject( id ) );
            if( rObj )
            {
                rObj->setVisibility( objects[i]->m_Visible );
                rObj->setPrimType( VSPGraphic::Common::VSP_LINE_STRIP );
                rObj->setLineColor( red, green, blue );
                rObj->setLineWidth( lineWidth );
                rObj->setStippleFactor( stippleFactor );
                rObj->setStipplePattern( stipplePattern );
                rObj->setStippleFlag( stippleFlag );

                if( loaddata )
                {
                    _loadMarkData( rObj, objects[i] );
                }
            }
            break;

        default:
            break;
        }
    }
}

VspGlWindow::ID * VspGlWindow::_findID( const std::string &geomID )
{
    auto it = m_idMap.find( geomID );
    if( it == m_idMap.end() )
    {
        return nullptr;
    }
    return &( it->second );
}

VspGlWindow::ID * VspGlWindow::_findID( unsigned int bufferID )
{
    for ( auto it = m_idMap.begin(); it != m_idMap.end(); ++it )
    {
        if ( it->second.bufferID ==  bufferID )
        {
            return &( it->second );
        }
    }
    return nullptr;
}

void VspGlWindow::_updateBuffer( const std::vector<DrawObj *> &objects )
{
    std::unordered_map< std::string, DrawObj * > objects_map;
    for( int j = 0; j < ( int )objects.size(); j++ )
    {
        objects_map[ objects[j]->m_GeomID ] = objects[j];
    }

    // Copy map ID's into vector so we can iterate on vector while removing from map.
    std::vector < std::string > idvec;
    idvec.reserve( m_idMap.size() );
    for ( auto mit = m_idMap.begin(); mit != m_idMap.end(); ++mit )
    {
        idvec.push_back( mit->first );
    }

    // Figure out if any buffer object no longer exists in DrawObjs.
    for ( int i = 0; i < idvec.size(); i++ )
    {
        const string &id = idvec[i];
        if ( id != std::string( "Default" ) )
        {
            auto it = objects_map.find( id );
            if( it == objects_map.end() )
            {
                m_GEngine->getScene()->removeObject( m_idMap[ id ].bufferID );
                m_idMap.erase( id );
            }
        }
    }
}

void VspGlWindow::_updateTextures( DrawObj * drawObj )
{
    VspGlWindow::ID * id = _findID( drawObj->m_GeomID );
    if( !id )
    {
        // Can't find Object that is linked to this drawObj
        assert( false );
        return;
    }

    Renderable * renderable = dynamic_cast<Renderable*>( m_GEngine->getScene()->getObject( id->bufferID ) );
    if( renderable )
    {
        VSPGraphic::Entity * entity = dynamic_cast<VSPGraphic::Entity *>( renderable );
        if( entity )
        {
            // Check if any textureID no long exists in drawObj.
            // Remove Deleted Textures.

            std::vector<TextureID> texToRemove;
            std::vector<TextureID> texToKeep;

            for( int i = 0; i < ( int )id->textureIDs.size(); i++ )
            {
                bool exist = false;
                for( int j = 0; j < ( int )drawObj->m_TextureInfos.size(); j++ )
                {
                    if( id->textureIDs[i].geomTexID == drawObj->m_TextureInfos[j].ID )
                    {
                        texToKeep.push_back( id->textureIDs[i] );
                        exist = true;
                        break;
                    }
                }
                if( !exist )
                {
                    texToRemove.push_back( id->textureIDs[i] );
                }
            }

            for(int i = 0; i < ( int )texToRemove.size(); i++)
            {
                entity->getTextureMgr()->remove( texToRemove[i].bufferTexID );
            }

            id->textureIDs = texToKeep;

            // Update / add textures.

            std::vector<DrawObj::TextureInfo> drawObjTexList = drawObj->m_TextureInfos;
            for( int i = 0; i < ( int )drawObjTexList.size(); i++ )
            {
                unsigned int texBufferID;

                TextureID * texID = id->find( drawObjTexList[i].ID );
                if( texID )
                {
                    texBufferID = texID->bufferTexID;
                }
                else
                {
                    // New texture.
                    TextureID newTex;
                    newTex.geomTexID = drawObjTexList[i].ID;
                    newTex.bufferTexID = entity->getTextureMgr()->add(
                            VSPGraphic::GlobalTextureRepo()->get2DTexture(
                                    drawObjTexList[i].FileName.c_str(),
                                    drawObjTexList[i].ModificationKey,
                                    drawObjTexList[i].Rot,
                                    drawObjTexList[i].FlipLR,
                                    drawObjTexList[i].FlipUD,
                                    drawObjTexList[i].AutoTrans ) );
                    id->textureIDs.push_back( newTex );

                    texBufferID = newTex.bufferTexID;
                }

                float UScale = ( float )( 1 / drawObjTexList[i].UScale );
                float WScale = ( float )( 1 / drawObjTexList[i].WScale );
                float U = ( float )( drawObjTexList[i].U * -1.f * UScale );
                float W = ( float )( drawObjTexList[i].W * WScale );

                // Update Texture Properties.
                entity->getTextureMgr()->translate( texBufferID, U, W );
                entity->getTextureMgr()->scale( texBufferID, UScale, WScale );
                entity->getTextureMgr()->transparentize( texBufferID, drawObjTexList[ i ].Transparency, drawObjTexList[ i ].BlendTransparency );
                entity->getTextureMgr()->flipCoord( texBufferID, drawObjTexList[i].UFlip, drawObjTexList[i].WFlip );
            }
        }
        else
        {
            // Render Object is not type of Textureable Entity.
            assert( false );
        }
    }
    else
    {
        // Can't find Render Object.
        assert( false );
    }
}

void VspGlWindow::_loadXSecData( Renderable * destObj, DrawObj * drawObj )
{
    std::vector<float> vdata;
    std::vector<unsigned int> edata;

    // Generate Texture Coordinate.
//    std::vector<std::vector<vec3d>> textureCoords = _generateTexCoordFromXSec( drawObj );

    int num_mesh = drawObj->m_PntMesh.size();

    if ( drawObj->m_NormMesh.size() != num_mesh || drawObj->m_uTexMesh.size() != num_mesh || drawObj->m_vTexMesh.size() != num_mesh )
    {
        destObj->emptyVBuffer();
        destObj->emptyEBuffer();
        destObj->enableEBuffer( false );
        return;
    }

    unsigned int vtotal = 0;
    unsigned int etotal = 0;

    for ( int k = 0; k < num_mesh; k++ )
    {
        int num_pnts = drawObj->m_PntMesh[k].size();
        int num_xsecs = 0;
        if ( num_pnts )
            num_xsecs = drawObj->m_PntMesh[k][0].size();

        vtotal += num_xsecs * num_pnts;

        etotal += (num_pnts - 1) * (num_xsecs - 1);
    }

    vdata.reserve( vtotal * 8 );
    edata.reserve( etotal * 4 );

    unsigned int offset = 0;

    for ( int k = 0; k < num_mesh; k++ )
    {
        int increment = 0;

        int num_pnts = drawObj->m_PntMesh[k].size();
        int num_xsecs = 0;
        if ( num_pnts )
            num_xsecs = drawObj->m_PntMesh[k][0].size();

        // Vertex Buffer.
        for ( int i = 0 ; i < num_pnts ; i++ )
        {
            for ( int j = 0 ; j < num_xsecs ; j++ )
            {
                vdata.push_back( (float)drawObj->m_PntMesh[k][i][j].x() );
                vdata.push_back( (float)drawObj->m_PntMesh[k][i][j].y() );
                vdata.push_back( (float)drawObj->m_PntMesh[k][i][j].z() );

                vdata.push_back( (float)drawObj->m_NormMesh[k][i][j].x() );
                vdata.push_back( (float)drawObj->m_NormMesh[k][i][j].y() );
                vdata.push_back( (float)drawObj->m_NormMesh[k][i][j].z() );

                vdata.push_back( (float)drawObj->m_uTexMesh[k][i][j] );
                vdata.push_back( (float)drawObj->m_vTexMesh[k][i][j] );
                increment++;
            }
        }


        // Element Buffer.
        for( int i = 0; i < num_pnts - 1; i++ )
        {
            for( int j = 0; j < num_xsecs - 1; j++ )
            {
                edata.push_back( offset + i * num_xsecs + j );
                edata.push_back( offset + ( i + 1 ) * num_xsecs + j );
                edata.push_back( offset + ( i + 1 ) * num_xsecs + j + 1 );
                edata.push_back( offset + i * num_xsecs + j + 1 );
            }
        }

        offset += increment;

    }

    destObj->setFacingCW( drawObj->m_FlipNormals );

    destObj->emptyVBuffer();
    destObj->appendVBuffer( vdata.data(), sizeof(float) * vdata.size() );

    destObj->emptyEBuffer();
    destObj->appendEBuffer( edata.data(), sizeof( unsigned int ) * edata.size() );
    destObj->enableEBuffer( true );

}

void VspGlWindow::_loadTrisData( Renderable * destObj, DrawObj * drawObj )
{
    assert( drawObj->m_PntVec.size() == drawObj->m_NormVec.size() );

    unsigned int n = drawObj->m_PntVec.size();

    std::vector<float> data( n * 8, 0.0f );

    for ( int i = 0; i < ( int )drawObj->m_PntVec.size(); i++ )
    {
        const int j = i * 8;
        data[ j + 0 ] = ( float )drawObj->m_PntVec[i].x();
        data[ j + 1 ] = ( float )drawObj->m_PntVec[i].y();
        data[ j + 2 ] = ( float )drawObj->m_PntVec[i].z();

        data[ j + 3 ] = ( float )drawObj->m_NormVec[i].x();
        data[ j + 4 ] = ( float )drawObj->m_NormVec[i].y();
        data[ j + 5 ] = ( float )drawObj->m_NormVec[i].z();
    }
    destObj->setFacingCW( drawObj->m_FlipNormals );

    destObj->emptyVBuffer();
    destObj->appendVBuffer( data.data(), sizeof( float ) * data.size() );

    // The points are drawn in order, without an element buffer.
    destObj->emptyEBuffer();
    destObj->enableEBuffer( false );

    if ( drawObj->m_WireColorVec.size() == drawObj->m_PntVec.size() )
    {
        std::vector<float> cdata( n * 4, 0.0f );

        for ( int i = 0; i < ( int )drawObj->m_WireColorVec.size(); i++ )
        {
            const int j = i * 4;
            cdata[ j + 0 ] = ( float )drawObj->m_WireColorVec[i].x();
            cdata[ j + 1 ] = ( float )drawObj->m_WireColorVec[i].y();
            cdata[ j + 2 ] = ( float )drawObj->m_WireColorVec[i].z();

            cdata[ j + 3 ] = ( float )drawObj->m_WireAlphaVec[i];
        }

        destObj->emptyLineCBuffer();
        destObj->appendLineCBuffer( cdata.data(), sizeof( float ) * cdata.size());
        destObj->enableLineCBuffer( true );
    }
    else
    {
        destObj->emptyLineCBuffer();
        destObj->enableLineCBuffer( false );
    }

    if ( drawObj->m_FaceColorVec.size() == drawObj->m_PntVec.size() )
    {
        std::vector<float> cdata( n * 4, 0.0f );

        for ( int i = 0; i < ( int )drawObj->m_FaceColorVec.size(); i++ )
        {
            const int j = i * 4;
            cdata[ j + 0 ] = ( float )drawObj->m_FaceColorVec[i].x();
            cdata[ j + 1 ] = ( float )drawObj->m_FaceColorVec[i].y();
            cdata[ j + 2 ] = ( float )drawObj->m_FaceColorVec[i].z();

            cdata[ j + 3 ] = ( float )drawObj->m_FaceAlphaVec[i];
        }

        destObj->emptyMeshCBuffer();
        destObj->appendMeshCBuffer( cdata.data(), sizeof( float ) * cdata.size());
        destObj->enableMeshCBuffer( true );
        destObj->setVertexColorFlag( drawObj->m_VertexColorFlag );
    }
    else
    {
        destObj->emptyMeshCBuffer();
        destObj->enableMeshCBuffer( false );
        destObj->setVertexColorFlag( false );
    }
}

// Tri and Quad data is loaded identically.  Differences are actually based on
// the way the data is stored in the drawObj (vector or mesh) and whether
// it goes into a vertex buffer or a vertex and edge buffer.
// In addition, the amount of data -- vert, vert & norm, or vert, norm & texture.
void VspGlWindow::_loadQuadsData( Renderable * destObj, DrawObj * drawObj )
{
    _loadTrisData( destObj, drawObj );
}

void VspGlWindow::_loadMarkData( Renderable * destObj, DrawObj * drawObj )
{
    unsigned int n = drawObj->m_PntVec.size();
    std::vector<float> data( n * 8, 0.0f );

    for ( int i = 0; i < n; i++ )
    {
        const int j = i * 8;
        data[ j + 0 ] = ( float )drawObj->m_PntVec[i].x();
        data[ j + 1 ] = ( float )drawObj->m_PntVec[i].y();
        data[ j + 2 ] = ( float )drawObj->m_PntVec[i].z();
    }
    destObj->emptyVBuffer();
    destObj->appendVBuffer(data.data(), sizeof( float ) * data.size());
}

void VspGlWindow::_setLighting( DrawObj * drawObj )
{
    if( drawObj->m_Type != DrawObj::VSP_SETTING )
        return;

    // Currently only support up to eight light sources.
    assert( drawObj->m_LightingInfos.size() <= 8 );
    if( drawObj->m_LightingInfos.size() > 8 )
        return;

    DrawObj::LightSourceInfo lInfo;

    LightSource * lSource;

    Lighting * lights = m_GEngine->getScene()->getLights();

    for( unsigned int i = 0; i < (int)drawObj->m_LightingInfos.size(); i++ )
    {
        lInfo = drawObj->m_LightingInfos[i];

        lSource = lights->getLightSource( i );

        lSource->position( lInfo.X, lInfo.Y, lInfo.Z, 0.0f );
        lSource->ambient( lInfo.Amb, lInfo.Amb, lInfo.Amb, 1.0f );
        lSource->diffuse( lInfo.Diff, lInfo.Diff, lInfo.Diff, 1.0f );
        lSource->specular( lInfo.Spec, lInfo.Spec, lInfo.Spec, 1.0f );

        if( lInfo.Active )
            lSource->enable();
        else
            lSource->disable();
    }
}

void VspGlWindow::_setClipping( DrawObj * drawObj )
{
    if( drawObj->m_Type != DrawObj::VSP_CLIP )
        return;

    Clipping * clip = m_GEngine->getScene()->GetClipping();

    for( int i = 0; i < 6; i++ )
    {
        ClipPlane * cplane = clip->getPlane( i );

        if( drawObj->m_ClipFlag[ i ] )
        {
            cplane->enable();
        }
        else
        {
            cplane->disable();
        }

        vec3d n(0, 0, 0);
        vec3d p(0, 0, 0);

        int jaxis = i / 2;  // Integer division implies floor.

        if( i % 2 == 0 )
        {
            n.v[ jaxis ] = -1.0;
        }
        else
        {
            n.v[ jaxis ] = 1.0;
        }

        p.v[ jaxis ] = drawObj->m_ClipLoc[ i ];

        double e[4] = {n.v[0], n.v[1], n.v[2], -dot( n, p )};

        cplane->setEqn( e );
    }
}

void VspGlWindow::OnPush( int x, int y )
{
    // Other buttons do nothing during a box selection, not even select a viewport.
    if ( m_Nav.GetAction() == NAV_BOX_SELECT )
    {
        return;
    }

    VSPGraphic::Display * display = m_GEngine->getDisplay();
    int ivp = display->selectViewport( x, y );

    if ( ivp != m_prevViewport )
    {
        UpdateAllViewParms();
        m_prevViewport = ivp;
    }

    m_Nav.Push( x, y );
    redraw();
}

bool VspGlWindow::StartsBoxSelect( int modifiers )
{
    FitModelScreen * fitModelScreen = dynamic_cast< FitModelScreen* >
        ( m_ScreenMgr->GetScreen( vsp::VSP_FIT_MODEL_SCREEN ) );
    if ( !fitModelScreen || !fitModelScreen->IsShown() )
    {
        return false;
    }

    if ( modifiers & FL_SHIFT )
    {
        return true;
    }

    Vehicle* vPtr = VehicleMgr.GetVehicle();
    return vPtr && vPtr->m_SelectBoxFlag();
}

void VspGlWindow::BeginBoxSelect( int x, int y )
{
    m_GEngine->getDisplay()->getLayoutMgr()->setStartXY( x, y );
}

void VspGlWindow::EndBoxSelect( bool apply )
{
    if( apply && m_GEngine->getScene()->selectBox() )
    {
        _sendFeedback( m_GEngine->getScene()->getSelected() );
    }
    m_GEngine->getDisplay()->getLayoutMgr()->setStartXY( -1, -1 );
}

bool VspGlWindow::PickAtPress()
{
    glm::vec3 mouseInWorld = glm::vec3( fNAN );

    // Getting mouse location in world space.  This is for selectLocation().
    Viewport * vp = m_GEngine->getDisplay()->getViewport();
    if( vp )
    {
        mouseInWorld = vp->screenToWorld( glm::vec2( m_mouse_x, m_mouse_y ) );
    }

    // Select highlighted.
    if( m_GEngine->getScene()->selectHighlight() )
    {
        Selectable * selected = m_GEngine->getScene()->getLastSelected();
        _sendFeedback( selected );
        return true;
    }

    // Select location in world.
    if( !glm::any(glm::isnan(mouseInWorld)) &&
        m_GEngine->getScene()->selectLocation( mouseInWorld.x, mouseInWorld.y, mouseInWorld.z ) )
    {
        Selectable * selected = m_GEngine->getScene()->getLastSelected();
        _sendFeedback( selected );
        return true;
    }

    return false;
}

void VspGlWindow::OnDrag( int x, int y )
{
    m_Nav.Drag( x, y );
    redraw();
}

void VspGlWindow::OnRelease( int x, int y )
{
    m_Nav.Release( x, y );
    redraw();
}

int VspGlWindow::OnKeyup( int x, int y )
{
    VSPGraphic::Display * display = m_GEngine->getDisplay();
    int handled = 0;

    unsigned key = Fl::event_key();
    key = tolower(key);  // not utf-8 safe, but oh well...

    m_Nav.KeyUp( key );

    switch( key )
    {
    case 'z':
        if ( m_ZTap && m_Nav.LevelZUp() )
        {
            ViewChanged();
        }
        m_ZTap = false;
        m_ZDown = false;
        handled = 1;
        break;
    case FL_Escape:
    {
        // This Esc ended a gesture; it does not also clear the selection.
        if ( m_EscCancelled )
        {
            m_EscCancelled = false;
            handled = 1;
            break;
        }

        Vehicle* vPtr = VehicleMgr.GetVehicle();
        if ( vPtr )
        {
            vector< string > none;
            vPtr->SetActiveGeomVec( none );
            m_ScreenMgr->SetUpdateFlag( true );
        }
        handled = 1;
        break;
    }
    case FL_F+1:
    case FL_F+2:
    case FL_F+3:
    case FL_F+4:
        if( Fl::event_state( FL_SHIFT ) )
        {
            display->save( key - ( FL_F + 1 ) );
        }
        else
        {
            display->load( key - ( FL_F + 1 ) );

            //===== Update Adjust View Screen with new values =====//
            UpdateAllViewParms();
        }
        handled = 1;
        break;
    }
    redraw();

    return handled;
}

int VspGlWindow::OnKeydown()
{
    int handled = 0;

    unsigned key = Fl::event_key();
    key = tolower(key);  // not utf-8 safe, but oh well...

    m_Nav.KeyDown( key );

    // A tap of z alone levels the view on its release; z held with a drag rolls instead.  The
    // press is kept from the menu's z shortcut, which would level it at once.
    if ( key == 'z' && !Fl::event_state( FL_SHIFT | FL_CTRL | FL_ALT | FL_META ) )
    {
        // Auto repeat sends more presses; only the first can start a tap.
        if ( !m_ZDown && !Fl::event_state( FL_BUTTONS ) )
        {
            m_ZTap = true;
        }
        m_ZDown = true;
        handled = 1;
    }

    if ( key == FL_Escape && m_Nav.Cancel() )
    {
        m_EscCancelled = true;
        UpdateAllViewParms();
        handled = 1;
    }

    redraw();

    return handled;
}

int VspGlWindow::OnWheelScroll( int dx, int dy, int x, int y )
{
    m_Nav.Wheel( dx, dy, x, y );
    redraw();

    return 1;
}

void VspGlWindow::_sendFeedback( Selectable * selected )
{
    // Find out where feedback is heading...
    std::string selectedFeedbackName = selected->getGroup();

    // Probe Screen Feedback
    ManageMeasureScreen * measureScreen = dynamic_cast<ManageMeasureScreen*>
    ( m_ScreenMgr->GetScreen( vsp::VSP_MEASURE_SCREEN ) );

    if( measureScreen && measureScreen->getFeedbackGroupName() == selectedFeedbackName )
    {
        // Location feedback
        SelectedLoc * loc = dynamic_cast<SelectedLoc*> ( selected );
        if( loc )
        {
            glm::vec3 placement = loc->getLoc();
            measureScreen->Set( vec3d( placement.x, placement.y, placement.z ) );

            // Only one selection is needed for label, remove this 'selected' from selection list.
            m_GEngine->getScene()->removeSelected( selected );
            selected = nullptr;
        }

        // Vertex feedback
        // Cast selectable to SelectedPnt object, so that we can get Render Source Ptr.
        SelectedPnt * pnt = dynamic_cast<SelectedPnt*>( selected );
        if( pnt )
        {
            VSPGraphic::Renderable * e = dynamic_cast<VSPGraphic::Renderable*>(pnt->getSource());
            if(e)
            {
                ID * id = _findID( e->getID() );
                if( id )
                {
                    unsigned int index = id->geomID.find_first_of( '_' );
                    std::string baseId = id->geomID.substr( 0, index );
                    glm::vec3 placement = e->getVertexVec(pnt->getIndex());
                    measureScreen->Set( vec3d( placement.x, placement.y, placement.z ), baseId );

                    // Only one selection is needed for label, remove this 'selected' from selection list.
                    m_GEngine->getScene()->removeSelected( selected );
                    selected = nullptr;
                }
            }
        }
    }

    // Geom Screen Feedback
    ManageGeomScreen * geomScreen = dynamic_cast<ManageGeomScreen *>
        ( m_ScreenMgr->GetScreen( vsp::VSP_MANAGE_GEOM_SCREEN ) );

    if( geomScreen && geomScreen->getFeedbackGroupName() == selectedFeedbackName )
    {
        SelectedGeom * geom = dynamic_cast<SelectedGeom*>( selected );
        if( geom )
        {
            ID * id = _findID( geom->getSource()->getID() );
            if( id )
            {
                unsigned int index = id->geomID.find_last_of( '_' );
                std::string baseId = id->geomID.substr( 0, index );
                geomScreen->Set( baseId );

                // Only one selection is needed for Geom, remove this 'selected' from selection list.
                m_GEngine->getScene()->removeSelected( selected );
                selected = nullptr;
            }
        }
        // Mac Fix:  On Mac, FLTK window is always focus on the last shown GUI.  In
        // this case where a geometry is selected, geometry's window becomes the new
        // focus.  The behavior locks up geometry selection process.  Set OpenGL
        // window back on focus so user can proceed without interruption.
        Fl::focus( this );
    }

    // Routing Screen Feedback
    if ( geomScreen )
    {
        RoutingScreen * routingScreen = dynamic_cast<RoutingScreen*>
            ( geomScreen->GetGeomScreen( vsp::ROUTING_GEOM_SCREEN ) );

        if( routingScreen && routingScreen->getFeedbackGroupName() == selectedFeedbackName )
        {
            // Vertex feedback
            // Cast selectable to SelectedPnt object, so that we can get Render Source Ptr.
            SelectedPnt * pnt = dynamic_cast<SelectedPnt*>( selected );
            if( pnt )
            {
                VSPGraphic::Renderable * e = dynamic_cast<VSPGraphic::Renderable*>(pnt->getSource());
                if(e)
                {
                    ID * id = _findID( e->getID() );
                    if( id )
                    {
                        unsigned int index = id->geomID.find_first_of( '_' );
                        std::string baseId = id->geomID.substr( 0, index );
                        glm::vec3 placement = e->getVertexVec(pnt->getIndex());
                        routingScreen->Set( vec3d( placement.x, placement.y, placement.z ), baseId );

                        // Only one selection is needed for label, remove this 'selected' from selection list.
                        m_GEngine->getScene()->removeSelected( selected );
                        selected = nullptr;
                    }
                }
            }
        }
    }

    // Center of rotation Screen Feedback
    ManageCORScreen * corScreen = dynamic_cast<ManageCORScreen*>
        ( m_ScreenMgr->GetScreen( vsp::VSP_COR_SCREEN ) );

    if( corScreen && corScreen->getFeedbackGroupName() == selectedFeedbackName )
    {
        SelectedPnt * pnt = dynamic_cast<SelectedPnt*>( selected );

        if( pnt )
        {
            VSPGraphic::Renderable * entity = dynamic_cast<VSPGraphic::Renderable*>( pnt->getSource() );
            if( entity )
            {
                glm::vec3 placement = entity->getVertexVec( pnt->getIndex() );

                // Set COR for both call types
                if ( corScreen->getFeedbackGroupName() == "CORGUIGroup" ||
                     corScreen->getFeedbackGroupName() == "VNGUIGroup" )
                {
                    m_GEngine->getDisplay()->setCOR( -placement.x, -placement.y, -placement.z );
                    m_GEngine->getDisplay()->center();

                    UpdateCORParms();
                    UpdatePanParms();
                }

                // Set View Normal
                if ( corScreen->getFeedbackGroupName() == "VNGUIGroup" )
                {

                    ID * id = _findID( entity->getID() );
                    if( id )
                    {
                        unsigned int index = id->geomID.find_first_of( '_' );
                        std::string baseId = id->geomID.substr( 0, index );
                        Geom* geom_ptr = VehicleMgr.GetVehicle()->FindGeom( baseId );

                        if ( geom_ptr )
                        {
                            glm::vec3 placement = entity->getVertexVec( pnt->getIndex() );

                            Matrix4d norm_basis;
                            vec3d norm_angles;

                            if ( geom_ptr->isNonSurfaceType() )
                            {
                                // defer to model matrix if no surface
                                norm_basis = geom_ptr->getModelMatrix();

                                // rotate to face front of object
                                norm_basis.rotateY( -90. );
                                norm_basis.rotateZ( -90. );
                            }
                            else
                            {
                                // extract normal vector from surface
                                vec3d camDir, camRight, camUp, worldUp;
                                double u, w;

                                int surf_index = stoi( id->geomID.substr( index + 1, id->geomID.size() ) );
                                geom_ptr->ProjPnt01I( vec3d( placement.x, placement.y, placement.z ), surf_index, u, w );
                                const VspSurf* surf = geom_ptr->GetSurfPtr( surf_index );

                                worldUp = vec3d( 0., 0., 1. );
                                camDir = surf->CompNorm01( u, w );
                                camRight = cross( worldUp, camDir );
                                camUp = cross( camDir, camRight );

                                camRight.normalize();
                                camUp.normalize();

                                norm_basis.setBasis( camRight, camUp, camDir );
                            }

                            norm_angles = norm_basis.getArcballAngles();

                            getGraphicEngine()->getDisplay()->getCamera()->rotateSphere(
                                norm_angles.x(),
                                norm_angles.y(),
                                norm_angles.z()
                            );

                            UpdateAllViewParms();
                        }
                    }
                }
                // This is a dummy call to let corScreen know the job is done.
                corScreen->Set();

                // Only one selection is needed for Center of Rotation, remove this 'selected' from selection list.
                m_GEngine->getScene()->removeSelected( selected );
                selected = nullptr;
            }
        }
    }

    // FitModel Feedback
    if ( FitModelMgr.getFeedbackGroupName() == selectedFeedbackName )
    {
        SelectedPnt * pnt = dynamic_cast<SelectedPnt*>( selected );
        if( pnt )
        {
            VSPGraphic::Marker * marker = dynamic_cast<VSPGraphic::Marker*>(pnt->getSource());
            if(marker)
            {
                ID *mid = _findID( marker->getID() );
                FitModelMgr.SelectPoint( mid->geomID, pnt->getIndex() );

                m_GEngine->getScene()->removeSelected( selected );
                selected = nullptr;
            }
        }
    }
}

void VspGlWindow::_sendFeedback( const std::vector<Selectable *> &listOfSelected )
{
    for ( int i = 0; i < (int) listOfSelected.size(); i++ )
    {
        _sendFeedback( listOfSelected[i] );
    }
}

//**********************************************************************//
//*************************** EditXSecWindow ***************************//
//**********************************************************************//

EditXSecWindow::EditXSecWindow( int x, int y, int w, int h, ScreenMgr* mgr )
    : VspGlWindow( x, y, w, h, mgr, DrawObj::VSP_EDIT_CURVE_SCREEN )
{
    m_LastHit = -1;
    m_Nav.SetRotateEnabled( false );
    m_BoxZoom = false;
    m_Panning = false;
    m_PointUsed = false;
    m_PushButton = 0;
    m_BoxX = m_BoxY = 0;
    m_PanX = m_PanY = 0;
    m_DragZooming = false;
    m_ZoomY = 0;
    m_ZoomAnchorX = m_ZoomAnchorY = 0;
}

void EditXSecWindow::update()
{
    Vehicle* vPtr = VehicleMgr.GetVehicle();

    if ( vPtr )
    {
        make_current();

        // Get Render Objects from Vehicle.
        vector<DrawObj*> drawObjs;
        vPtr->LoadDrawObjs( drawObjs );

        // Load Render Objects for Curve Edit Screen
        CurveEditScreen* curve_editor = dynamic_cast <CurveEditScreen*>
            ( m_ScreenMgr->GetScreen( vsp::VSP_CURVE_EDIT_SCREEN ) );
        if ( curve_editor )
        {
            curve_editor->LoadDrawObjs( drawObjs );
        }

        // Load Objects to Renderer.
        _update( drawObjs ); // VspGlWindow
    }
}

int EditXSecWindow::handle( int fl_event )
{
    CurveEditScreen* curve_editor = dynamic_cast <CurveEditScreen*>
        ( m_ScreenMgr->GetScreen( vsp::VSP_CURVE_EDIT_SCREEN ) );
    if ( !curve_editor )
    {
        return VspGlWindow::handle( fl_event );
    }

    XSecCurve* xsc = curve_editor->GetXSecCurve();

    if ( !xsc || xsc->GetType() != vsp::XS_EDIT_CURVE )
    {
        return VspGlWindow::handle( fl_event );
    }

    EditCurveXSec* edit_curve_xs = dynamic_cast<EditCurveXSec*>( xsc );
    assert( edit_curve_xs );

    // The mouse in pixels from the lower left corner, as VspGlWindow::handle keeps it.
    int x = Fl::event_x() * pixels_per_unit();
    int y = ( h() - Fl::event_y() ) * pixels_per_unit();

    // The mouse does what it does in the plots: a press does what the 3D view's binding for it does, a rotation
    // drawing a box to zoom to, and a press that would go to a waiting pick there takes a control point here.  A
    // double click shows the whole curve.
    if ( fl_event == FL_PUSH )
    {
        bool dragging = m_LastHit != -1 || m_BoxZoom || m_Panning || m_DragZooming || m_PointUsed;

        // A press of the button already dragging means its release never came, so that drag is dropped.
        if ( dragging && Fl::event_button() == m_PushButton )
        {
            EndDrag( curve_editor );
            dragging = false;
        }

        // A second button during a drag is ignored.
        if ( dragging )
        {
            return 1;
        }

        m_PushButton = Fl::event_button();
        m_mouse_x = x;
        m_mouse_y = y;

        if ( m_PushButton == FL_LEFT_MOUSE && Fl::event_clicks() > 0 )
        {
            Fl::event_clicks( 0 );
            ResetView();
            curve_editor->Update();
            redraw();
            return 1;
        }

        bool pick_first = false;
        PlotNavAction action = PlotNavPress( pick_first );
        if ( pick_first )
        {
            PushPoint( curve_editor, edit_curve_xs, x, y );
            if ( m_LastHit != -1 || m_PointUsed )
            {
                curve_editor->Update();
                redraw();
                return 1;
            }
        }

        if ( action == PLOT_NAV_BOX_ZOOM )
        {
            m_BoxZoom = true;
            m_BoxX = x;
            m_BoxY = y;
            getGraphicEngine()->getDisplay()->getLayoutMgr()->setStartXY( x, y );
        }
        else if ( action == PLOT_NAV_PAN )
        {
            m_Panning = true;
            m_PanX = x;
            m_PanY = y;
        }
        else if ( action == PLOT_NAV_ZOOM )
        {
            m_DragZooming = true;
            m_ZoomY = y;
            AnchorPoint( GetPlotNavSettings().m_DragZoomAnchor, x, y, m_ZoomAnchorX, m_ZoomAnchorY );
        }
        else if ( action == PLOT_NAV_ZOOM_IN || action == PLOT_NAV_ZOOM_OUT )
        {
            int ax, ay;
            AnchorPoint( GetPlotNavSettings().m_WheelAnchor, x, y, ax, ay );
            double factor = 1.15;
            if ( action == PLOT_NAV_ZOOM_IN )
            {
                factor = 1.0 / factor;
            }
            ZoomAt( ax, ay, factor );
        }
        curve_editor->Update();
        redraw();
        return 1;
    }
    else if ( fl_event == FL_DRAG )
    {
        m_mouse_x = x;
        m_mouse_y = y;

        if ( m_LastHit != -1 )
        {
            DragPoint( curve_editor, edit_curve_xs, x, y );
            curve_editor->Update();
            redraw();
            return 1;
        }
        else if ( m_PointUsed )
        {
            return 1;
        }
        else if ( m_BoxZoom )
        {
            redraw();
            return 1;
        }
        else if ( m_Panning )
        {
            float zoom = getRelativeZoomValue();
            glm::vec2 pan = getPanValues();
            relativePan( pan.x + zoom * ( x - m_PanX ), pan.y + zoom * ( y - m_PanY ) );
            m_PanX = x;
            m_PanY = y;
            curve_editor->Update();
            redraw();
            return 1;
        }
        else if ( m_DragZooming )
        {
            // The rows are counted up from the bottom, so a move down is a fall in the row.
            if ( y != m_ZoomY )
            {
                ZoomAt( m_ZoomAnchorX, m_ZoomAnchorY, PlotNavDragFactor( ( m_ZoomY - y ) / pixels_per_unit() ) );
                m_ZoomY = y;
            }
            curve_editor->Update();
            redraw();
            return 1;
        }
        return 1;
    }
    else if ( fl_event == FL_RELEASE )
    {
        bool was_dragging = m_LastHit != -1 || m_BoxZoom || m_Panning || m_DragZooming || m_PointUsed;

        // Only the button that started a drag ends it.
        if ( was_dragging && Fl::event_button() != m_PushButton )
        {
            return 1;
        }

        if ( m_LastHit != -1 )
        {
            // Force update the parent Geom once the point is released
            edit_curve_xs->ParmChanged( nullptr, Parm::SET_FROM_DEVICE );
        }
        else if ( m_BoxZoom )
        {
            ZoomToBox( m_BoxX, m_BoxY, x, y );
        }
        EndDrag( curve_editor );

        if ( was_dragging )
        {
            curve_editor->Update();
            redraw();
        }
        return 1;
    }
    else if ( fl_event == FL_MOUSEWHEEL )
    {
        // Sideways scrolling goes on to the parent.
        if ( Fl::event_dy() == 0 )
        {
            return 0;
        }
        int ax, ay;
        AnchorPoint( GetPlotNavSettings().m_WheelAnchor, x, y, ax, ay );
        ZoomAt( ax, ay, PlotNavWheelFactor( Fl::event_dy() ) );
        curve_editor->Update();
        redraw();
        return 1;
    }

    int ret_val = VspGlWindow::handle( fl_event );

    // The view has one viewport, which keeps its camera.
    if ( !getGraphicEngine()->getDisplay()->getViewport() )
    {
        getGraphicEngine()->getDisplay()->selectViewport( 0 );
    }

    return ret_val;
}


// Picks the control point under the mouse, and deletes it or splits the curve there when those are armed.
void EditXSecWindow::PushPoint( CurveEditScreen* curve_editor, EditCurveXSec* edit_curve_xs, int x, int y )
{
    int izero = ViewZeroIndex( edit_curve_xs );

    vec3d coord = PixelToCoord( x, y );

    vec3d scalefac( 1, 1, 1 );
    if ( !edit_curve_xs->m_AbsoluteFlag() )
    {

        scalefac.scale_x( edit_curve_xs->GetWidth() );
        scalefac.scale_y( edit_curve_xs->GetHeight() );
        scalefac.scale_z( edit_curve_xs->m_Depth() );
        scalefac[izero] = 0;
    }

    // Diameter of point + 10% considered "hit"
    double hit_r = pixels_per_unit() * 1.2 * edit_curve_xs->m_XSecPointSize.Get() / 2;

    float zoom = getRelativeZoomValue();
    m_LastHit = ihit( coord, hit_r * zoom, scalefac );

    if ( m_LastHit != -1 )
    {
        edit_curve_xs->SetSelectPntID( m_LastHit );
        curve_editor->UpdateIndexSelector( m_LastHit, false );
    }

    if ( curve_editor->GetDeleteActive() )
    {
        curve_editor->SetDeleteActive( false );

        if ( m_LastHit >= 0 )
        {
            edit_curve_xs->DeletePt( m_LastHit );
            edit_curve_xs->ParmChanged( nullptr, Parm::SET_FROM_DEVICE );
        }
        m_LastHit = -1;
        m_PointUsed = true;
    }

    if ( curve_editor->GetSplitActive() )
    {
        curve_editor->SetSplitActive( false );

        // Scale by width and height
        vec3d split_pnt = coord;
        if ( !edit_curve_xs->m_AbsoluteFlag() )
        {
            split_pnt.scale_x( edit_curve_xs->GetWidth() );
            split_pnt.scale_y( edit_curve_xs->GetHeight() );
            split_pnt.scale_z( edit_curve_xs->m_Depth() );
        }

        double u_curve;
        VspCurve base_curve = edit_curve_xs->GetBaseEditCurve();

        base_curve.OffsetX( -0.5 * edit_curve_xs->GetWidth() );
        base_curve.ZeroI( izero );
        base_curve.FindNearest01( u_curve, split_pnt );

        edit_curve_xs->m_SplitU = u_curve;
        int new_pnt = edit_curve_xs->Split01();
        edit_curve_xs->ParmChanged( nullptr, Parm::SET_FROM_DEVICE );
        curve_editor->UpdateIndexSelector( new_pnt );
        m_LastHit = -1;
        m_PointUsed = true;
    }
}

void EditXSecWindow::DragPoint( CurveEditScreen* curve_editor, EditCurveXSec* edit_curve_xs, int x, int y )
{
    vec3d coord = PixelToCoord( x, y );

    // Scale by width and height
    vec3d move_pnt = coord;
    if ( edit_curve_xs->m_AbsoluteFlag() )
    {
        move_pnt.scale_x( 1.0 / edit_curve_xs->GetWidth() );
        move_pnt.scale_y( 1.0 / edit_curve_xs->GetHeight() );
        move_pnt.scale_z( 1.0 / edit_curve_xs->m_Depth() );
    }

    edit_curve_xs->MovePnt( move_pnt, ViewZeroIndex( edit_curve_xs ) );

    curve_editor->SetFreezeAxis( true );
}

// The coordinate a view of the curve leaves out.
int EditXSecWindow::ViewZeroIndex( EditCurveXSec* edit_curve_xs )
{
    int izero = -1;
    if ( edit_curve_xs->m_View() == vsp::VIEW_FRONT ) // X,Y
    {
        izero = 2;
    }
    else if ( edit_curve_xs->m_View() == vsp::VIEW_TOP ) // X,Z
    {
        izero = 1;
    }
    else if ( edit_curve_xs->m_View() == vsp::VIEW_LEFT ) // Z,Y
    {
        izero = 0;
    }
    return izero;
}

// Zooms so the box between two pixels fills the view, keeping its aspect; a box of a few pixels is a click.
void EditXSecWindow::ZoomToBox( int x0, int y0, int x1, int y1 )
{
    int dw = std::abs( x1 - x0 );
    int dh = std::abs( y1 - y0 );
    double w = pixel_w();
    double h = pixel_h();
    if ( dw <= 4 * pixels_per_unit() || dh <= 4 * pixels_per_unit() || w <= 0 || h <= 0 )
    {
        return;
    }

    float zoom = getRelativeZoomValue();
    glm::vec2 pan = getPanValues();

    // The box's centre in the view's coordinates, which the view then centres.
    double cx = zoom * w * ( 0.5 * ( x0 + x1 ) / w - 0.5 ) - pan.x;
    double cy = zoom * h * ( 0.5 * ( y0 + y1 ) / h - 0.5 ) - pan.y;

    double fit = std::max( dw / w, dh / h );
    relativeZoom( zoom * fit );
    relativePan( -cx, -cy );
}

// Ends a drag of any kind.
void EditXSecWindow::EndDrag( CurveEditScreen* curve_editor )
{
    if ( m_LastHit != -1 )
    {
        curve_editor->SetFreezeAxis( false );
    }
    m_LastHit = -1;
    m_BoxZoom = false;
    m_Panning = false;
    m_DragZooming = false;
    m_PointUsed = false;
    getGraphicEngine()->getDisplay()->getLayoutMgr()->setStartXY( -1, -1 );
}

// Zooms by a factor about a pixel, which keeps its place; a factor above 1 shows more of the curve.
void EditXSecWindow::ZoomAt( int px, int py, double factor )
{
    double w = pixel_w();
    double h = pixel_h();
    if ( w <= 0 || h <= 0 || !( factor > 0 ) )
    {
        return;
    }

    // A pixel shows the point zoom * ( pixel - half the view ) - pan, which the new pan keeps.
    float zoom = getRelativeZoomValue();
    glm::vec2 pan = getPanValues();
    double zoom1 = zoom * factor;
    relativeZoom( zoom1 );
    relativePan( pan.x + ( zoom1 - zoom ) * ( px - 0.5 * w ), pan.y + ( zoom1 - zoom ) * ( py - 0.5 * h ) );
}

// The pixel a zoom keeps fixed: the pointer's, or the middle of the view
void EditXSecWindow::AnchorPoint( int anchor, int x, int y, int & ax, int & ay )
{
    ax = x;
    ay = y;
    if ( anchor == NAV_ANCHOR_CENTER )
    {
        ax = pixel_w() / 2;
        ay = pixel_h() / 2;
    }
}

// The whole curve, centred, as when the editor opens.
void EditXSecWindow::ResetView()
{
    relativePan( 0, 0 );
    InitZoom();
}

vec3d EditXSecWindow::PixelToCoord( int x_pix, int y_pix )
{
    vec3d coord;

    //==== Find EditCurveXSec Ptr ====//
    CurveEditScreen* curve_editor = dynamic_cast <CurveEditScreen*>
        ( m_ScreenMgr->GetScreen( vsp::VSP_CURVE_EDIT_SCREEN ) );
    if ( !curve_editor )
    {
        return coord;
    }

    XSecCurve* xsc = curve_editor->GetXSecCurve();

    if ( !xsc || xsc->GetType() != vsp::XS_EDIT_CURVE )
    {
        return coord;
    }

    EditCurveXSec* edit_curve_xs = dynamic_cast<EditCurveXSec*>( xsc );
    assert( edit_curve_xs );

    float zoom = getRelativeZoomValue();
    glm::vec2 pan = getPanValues();
    double w = pixel_w();
    double h = pixel_h();

    // Convert pixels to normalized coordinates
    double data1 = ( zoom * w ) * ( ( x_pix / w ) - 0.5 ) - pan.x;
    double data2 = ( zoom * h ) * ( ( y_pix / h ) - 0.5 ) - pan.y;

    // Modulate 2D projection into 3D vector
    if ( edit_curve_xs->m_View() == vsp::VIEW_FRONT ) // X,Y
    {
        coord.set_xyz( data1, data2, 0.0 );
    }
    else if ( edit_curve_xs->m_View() == vsp::VIEW_TOP ) // X,Z
    {
        coord.set_xyz( data1, 0.0, data2 );
    }
    else if ( edit_curve_xs->m_View() == vsp::VIEW_LEFT ) // Z,Y
    {
        coord.set_xyz( 0.0, data2, data1 );
    }

    // Non-dimensionalize coordinates if needed.
    if ( !edit_curve_xs->m_AbsoluteFlag() )
    {
        coord.scale_x( 1.0 / edit_curve_xs->GetWidth() );
        coord.scale_y( 1.0 / edit_curve_xs->GetHeight() );
        coord.scale_z( 1.0 / edit_curve_xs->m_Depth() );
    }

    return coord;
}

int EditXSecWindow::ihit( const vec3d & mpt, double r_test, const vec3d &scale )
{
    //==== Find EditCurveXSec Ptr ====//
    CurveEditScreen* curve_editor = dynamic_cast <CurveEditScreen*>
        ( m_ScreenMgr->GetScreen( vsp::VSP_CURVE_EDIT_SCREEN ) );
    if ( !curve_editor )
    {
        return -1;
    }

    XSecCurve* xsc = curve_editor->GetXSecCurve();

    if ( !xsc || xsc->GetType() != vsp::XS_EDIT_CURVE )
    {
        return -1;
    }

    EditCurveXSec* edit_curve_xs = dynamic_cast<EditCurveXSec*>( xsc );
    assert( edit_curve_xs );

    bool symflag = ( edit_curve_xs->m_SymType() == vsp::SYM_RL );

    vector < vec3d > control_pts = edit_curve_xs->GetCtrlPntVec( false );
    int ndata = (int)control_pts.size();

    vector < vec3d > cpproj = proj_pt_vec( control_pts );

    double min_dist = 1e9;
    int i_hit = -1;

    for ( int i = 0; i < ndata; i++ )
    {
        if ( !symflag || control_pts[i].x() >= 0 )
        {
            vec3d delta = cpproj[i] - mpt;
            delta.scale_x( scale.x() );
            delta.scale_y( scale.y() );
            delta.scale_z( scale.z() );

            double dist_out = delta.mag();
            if ( dist_out < min_dist )
            {
                min_dist = dist_out;

                if ( dist_out < r_test )
                {
                    i_hit = i;
                }
            }
        }
    }

    return i_hit;
}

vector < vec3d > EditXSecWindow::proj_pt_vec( const vector < vec3d > & pt_in )
{
    //==== Find EditCurveXSec Ptr ====//
    CurveEditScreen* curve_editor = dynamic_cast <CurveEditScreen*>
            ( m_ScreenMgr->GetScreen( vsp::VSP_CURVE_EDIT_SCREEN ) );
    if ( !curve_editor )
    {
        return pt_in;
    }

    XSecCurve* xsc = curve_editor->GetXSecCurve();

    if ( !xsc || xsc->GetType() != vsp::XS_EDIT_CURVE )
    {
        return pt_in;
    }

    EditCurveXSec* edit_curve_xs = dynamic_cast<EditCurveXSec*>( xsc );

    vector < vec3d > pt_out = pt_in;

    int izero = -1;
    if ( edit_curve_xs->m_View() == vsp::VIEW_FRONT ) // X,Y
    {
        izero = 2;
    }
    else if ( edit_curve_xs->m_View() == vsp::VIEW_TOP ) // X,Z
    {
        izero = 1;
    }
    else if ( edit_curve_xs->m_View() == vsp::VIEW_LEFT ) // Z,Y
    {
        izero = 0;
    }

    int npt = pt_in.size();
    for ( int i = 0; i < npt; i++ )
    {
        // Non-dimensionalize control point if needed.
        if ( !edit_curve_xs->m_AbsoluteFlag() )
        {
            pt_out[i].set_x( pt_out[i].x() / edit_curve_xs->GetWidth() );
            pt_out[i].set_y( pt_out[i].y() / edit_curve_xs->GetHeight() );
            pt_out[i].set_z( pt_out[i].z() / edit_curve_xs->m_Depth() );
        }

        // Project into 2D view
        pt_out[i].v[izero] = 0.0;
    }

    return pt_out;
}

void EditXSecWindow::InitZoom()
{
    assert( m_ScreenMgr );

    VSPGraphic::Viewport* viewport = getGraphicEngine()->getDisplay()->getViewport();
    assert( viewport );

    //==== Find EditCurveXSec Ptr ====//
    CurveEditScreen* curve_editor = dynamic_cast <CurveEditScreen*>
        ( m_ScreenMgr->GetScreen( vsp::VSP_CURVE_EDIT_SCREEN ) );
    if ( !curve_editor )
    {
        return;
    }

    XSecCurve* xsc = curve_editor->GetXSecCurve();

    if ( !xsc || xsc->GetType() != vsp::XS_EDIT_CURVE )
    {
        return;
    }

    EditCurveXSec* edit_curve_xs = dynamic_cast<EditCurveXSec*>( xsc );
    assert( edit_curve_xs );

    double gl_w = pixel_w();
    double gl_h = pixel_h();
    float oz;

    double wh = max( edit_curve_xs->GetWidth(), edit_curve_xs->GetHeight() );
    oz = ( 1.5 * wh ) * ( gl_w < gl_h ? 1.f / gl_w : 1.f / gl_h );

    getGraphicEngine()->getDisplay()->getCamera()->relativeZoom( oz );
}

} // Close out namespace VSPGUI

