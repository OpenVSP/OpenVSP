//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifndef VSP_GUI_GL_WINDOW_H
#define VSP_GUI_GL_WINDOW_H

#include <functional>
#include <FL/Fl.H>
#include <FL/Fl_Gl_Window.H>
#include <vector>
#include <string>
#include <map>
#include <unordered_map>

#include <glm/glm.hpp>

#include "Vec3d.h"
#include "Common.h"

#include "DrawObj.h"
#include "NavController.h"
#include "DepthProbe.h"

namespace VSPGraphic
{
class GraphicEngine;
class Renderable;
class Selectable;
}

class ScreenMgr;
class CurveEditScreen;
class EditCurveXSec;

namespace VSPGUI
{
class VspGlWindow : public Fl_Gl_Window
{
    friend class NavController;

public:
    /*
    * Constructor.
    * drawObjScreen - specific drawObj screen to link.
    */
    VspGlWindow( int x, int y, int w, int h, ScreenMgr * mgr, DrawObj::ScreenEnum drawObjScreen );
    /*
    * Destructor.
    */
    virtual ~VspGlWindow();

// Compatibility for FLTK before 1.3.4
#if FL_API_VERSION < 10304
    int pixel_w() { return w(); }
    int pixel_h() { return h(); }
#endif

public:
    /*!
    * Set Window Layout.
    * Row - Number of Rows.
    * Column - Number of Columns.
    */
    virtual void setWindowLayout( int row, int column );
    /*!
    * Set view for current selected viewport.
    * Acceptable type are VSP_CAM_TOP, VSP_CAM_FRONT, VSP_CAM_LEFT, VSP_CAM_LEFT_ISO,
    * VSP_CAM_BOTTOM, VSP_CAM_REAR, VSP_CAM_RIGHT, VSP_CAM_RIGHT_ISO, VSP_CAM_CENTER.
    */
    virtual void setView( VSPGraphic::Common::VSPenum type );

public:
    /*!
    * Get graphic engine of this window.
    */
    VSPGraphic::GraphicEngine * getGraphicEngine()
    {
        return m_GEngine;
    }

    /*!
    * Mouse and key handling for the view.
    */
    NavController & GetNav()
    {
        return m_Nav;
    }

public:

    /*!
     * Sets the Center of Rotation for the Camera.
     *
     * @param center center of rotation.
     */
    virtual void setCOR( glm::vec3 center );

    /*!
      * Retrieves the center of rotation values.
      * @return point of rotation.
      */
    virtual glm::vec3 getCOR();

    /*!
     * Pan current selected camera.
     *
     * x - Direction on x-axis. Positive moves right, negative moves left.
     * y - Direction on y-axis. Positive moves up, negative moves left.
     */
    virtual void relativePan( float x, float y );

    /*!
     * Retrieves the pan values as a glm vec2
     * x - Distance in x direction.
     * y - Distance in y direction.
     */
    virtual glm::vec2 getPanValues();

    /*!
    * Zoom current selected camera relative to a point in world space.
    *
    * delta - Zoom in or out.  Positive zooms out, negative zooms in.
    */
    virtual void relativeZoom( float zoomValue );

    /*!
     * Get Relative Zoom Value
     */
    virtual float getRelativeZoomValue();

    /*!
    * Rotate about an axis
    *
    * angle - Angle about rotation.
    * rotAxis - Axis of rotation.
    */
    virtual void rotateSphere( float angleX, float angleY, float angleZ );

    /*!
     * Retrieves euler angles, yitch as x, yaw as y, roll as z.
     */
    virtual glm::vec3 getRotationEulerAngles();

// Override Fl_Gl_Window Functions.
public:
    virtual void draw();
    virtual int  handle( int fl_event );

// Util Functions.
public:
    virtual void update();

    virtual void LoadAllDrawObjs( vector< DrawObj* > & draw_obj_vec );

    virtual void ResetDrawObjsGeomChangedFlags( vector< DrawObj* > & drawObjs, bool flag = false );

    virtual void ResetDrawObjsGeomChangedFlags( bool flag = false );

    virtual void clearScene();

    void UpdateViewportParms();
    void UpdateCORParms();
    void UpdatePanParms();
    void UpdateZoomParms();
    void UpdateRotationParms();
    void UpdateAllViewParms();

    // Write the scene to a vector file of a GraphicEngine::vectorfiletype
    bool WriteVector( const std::string & fname, int filetype, bool autocrop, double scale );

    /*!
    * The zoom values the view can hold.  For the main window these are the Zoom Parm's
    * limits, since the camera's zoom is written to it.
    */
    void GetZoomLimits( double & lo, double & hi );

    /*!
    * The world point of the nearest surface within a few pixels of an FLTK mouse location
    * (screen points, origin at the upper left), in the viewport there.  False if none.  When
    * geomId is given, it is set to the ID of the Geom hit, or emptied if the surface hit is
    * not a Geom's.  When onlyGeoms is given, only those Geoms can be hit, and the rest of the
    * scene does not hide them.
    */
    bool ProbeSurface( int ex, int ey, glm::vec3 & hit, std::string * geomId = nullptr,
                       const std::vector < std::string > * onlyGeoms = nullptr );

    /*!
    * Select a Geom from a click: the only one, added (add), or toggled (toggle).  An empty ID
    * clears the selection unless adding or toggling.
    */
    void ClickSelect( const std::string & geomId, bool add, bool toggle );

    /*!
    * Whether a left press with these modifiers starts a Fit Model box selection: Fit Model is
    * shown, and Shift is down or its box selection mode is on.
    */
    bool StartsBoxSelect( int modifiers );

    /*!
    * Where the mouse last was over this window, as for ProbeSurface.  False if it has left.
    */
    bool GetPointer( int & ex, int & ey );

    /*!
    * Called after the mouse may have moved the view.
    */
    std::function < void() > m_ViewChangedCB;
    void ViewChanged();

    /*!
    * The Fit Model box selection: start a rectangle at a mouse location, and end it, selecting
    * the points inside when apply is set.
    */
    void BeginBoxSelect( int x, int y );
    void EndBoxSelect( bool apply );

// Private helper functions.
private:
    void _initGLEW();

    void _updateTextures( DrawObj * drawObj );

    static void _loadTrisData( VSPGraphic::Renderable * destObj, DrawObj * drawObj );
    static void _loadQuadsData( VSPGraphic::Renderable * destObj, DrawObj * drawObj );
    static void _loadXSecData( VSPGraphic::Renderable * destObj, DrawObj * drawObj );
    static void _loadMarkData( VSPGraphic::Renderable * destObj, DrawObj * drawObj );

    void _setLighting( DrawObj * drawObj );

    void _setClipping( DrawObj * drawObj );

    struct ID;

    ID * _findID( const std::string &geomID );
    ID * _findID( unsigned int bufferID );

    void _updateBuffer( const std::vector<DrawObj *> &objects );

    void _sendFeedback( VSPGraphic::Selectable * selected );
    void _sendFeedback( const std::vector<VSPGraphic::Selectable *> &listOfSelected );

    void OnPush( int x, int y );
    bool PickAtPress();
    void OnDrag( int x, int y );
    void OnRelease( int x, int y );
    int OnKeyup( int x, int y );
    int OnKeydown();
    int OnWheelScroll( int dx, int dy, int x, int y );

private:
    VSPGraphic::GraphicEngine * m_GEngine;

    struct TextureID
    {
        unsigned int bufferTexID;
        std::string geomTexID;
    };
    struct ID
    {
        unsigned int bufferID;

        std::string geomID;
        std::vector<TextureID> textureIDs;

        TextureID * find( const std::string &geomTexID )
        {
            for( int i = 0; i < ( int )textureIDs.size(); i++ )
            {
                if( textureIDs[i].geomTexID == geomTexID )
                {
                    return &textureIDs[i];
                }
            }
            return nullptr;
        }
    };
    std::unordered_map < std::string, ID > m_idMap;

    DrawObj::ScreenEnum m_LinkedScreen;

    bool m_initialized;

    // Boolean for setting default opengl screen size once
    bool m_hasSetSize;

    int m_prevViewport;

    // True from an Esc that cancelled a gesture until that key's release.
    bool m_EscCancelled;

protected:

    void _update( const std::vector<DrawObj*> & objects );
    void _updateColorScale( const std::vector<DrawObj*> & objects );

    ScreenMgr* m_ScreenMgr;
    int m_mouse_x;
    int m_mouse_y;
    bool m_PointerInside;

    // z went down with no modifier and no button has been pressed since.
    bool m_ZTap;
    bool m_ZDown;

    NavController m_Nav;

    VSPGraphic::DepthProbe m_Probe;

};

class EditXSecWindow : public VspGlWindow
{
public:

    EditXSecWindow( int x, int y, int w, int h, ScreenMgr* mgr );

    virtual int handle( int fl_event );

    virtual void update();

    void InitZoom(); // centers pan values and resets scale for zoom

    // Centres the view and zooms it to show the curve.
    void ResetView();

private:

    void PushPoint( CurveEditScreen* curve_editor, EditCurveXSec* edit_curve_xs, int x, int y );
    void DragPoint( CurveEditScreen* curve_editor, EditCurveXSec* edit_curve_xs, int x, int y );
    int ViewZeroIndex( EditCurveXSec* edit_curve_xs );
    void ZoomToBox( int x0, int y0, int x1, int y1 );
    void EndDrag( CurveEditScreen* curve_editor );
    void ZoomAt( int px, int py, double factor );
    void AnchorPoint( int anchor, int x, int y, int & ax, int & ay );

    // Search for a point index within radius 'r_test' to the input pick location
    int ihit( const vec3d & mpt, double r_test, const vec3d &scale );

    // Convert pixel in XSec editor to equivalent coordinate
    vec3d PixelToCoord( int x_pix, int y_pix );

    vector < vec3d > proj_pt_vec( const vector < vec3d > & pt_in );

    int m_LastHit; // Index of the previously selected point

    bool m_BoxZoom;         // A left drag draws a box to zoom to
    bool m_Panning;
    bool m_PointUsed;       // The press deleted a point or split the curve
    int m_PushButton;       // Button that started the drag
    int m_BoxX, m_BoxY;     // Pixel the box started at
    int m_PanX, m_PanY;     // Pixel the pan last moved to
    bool m_DragZooming;
    int m_ZoomY;            // Pixel row a drag zoom last zoomed from
    int m_ZoomAnchorX, m_ZoomAnchorY;   // Pixel a drag zoom keeps fixed

};
}

#endif