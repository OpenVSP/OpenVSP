//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifndef _VSP_GRAPHIC_VIEWPORT_H
#define _VSP_GRAPHIC_VIEWPORT_H

#include <string>
#include <vector>
#include "OpenGLHeaders.h"
#include "glm/glm.hpp"
#include <vector>

namespace VSPGraphic
{
class TextMgr;
class Camera;
class Background;
class Watermark;

/*!
* Viewport Class.
*/
class Viewport
{
public:
    /*!
    * Constructor.
    * (x, y) - lower left corner of the viewport.
    * width and height define the size of the viewport.
    */
    Viewport( int x, int y, int width, int height );
    /*!
    * Destructor.
    */
    virtual ~Viewport();

public:
    /*!
    * Apply Projection and Modelview Matrix to current matrix.
    */
    virtual void bind();
    /*!
    * Clean up after bind().
    */
    virtual void unbind();
    /*!
    * Resize viewport with camera
    */
    virtual void resize( int x, int y, int width, int height );

    /*!
     * Resize viewport only (not camera)
     */
    virtual void resizeViewport( int x, int y, int width, int height, float screenSizeDiffRatio );

    /*!
    * Draw border.
    * If selected, draw border in red.
    */
    virtual void drawBorder( bool selected );

    /*!
    * Draw a color scale in the corner of the viewport.  Drawn in screen coordinates, so it
    * stays put while the model is rotated and zoomed.
    */
    virtual void drawColorScale();

    /*!
    * Set what the color scale shows.  stops are the ramp's colors from its low end to its
    * high end; the three labels are what the bottom, middle and top of the ramp mean.
    */
    void setColorScale( bool showFlag, const std::string &title,
                        const std::string &lolabel, const std::string &midlabel, const std::string &hilabel,
                        const std::vector < glm::vec3 > &stops );
    /*!
    * Draw coordinate system vector arrows.
    */
    virtual void drawXYZArrows();
    /*!
    * Draw 2D Grid Overlay.
    */
    virtual void drawGridOverlay();
    /*!
    * Draw Background.
    */
    virtual void drawBackground();
    /*!
    * Draw Watermark.
    */
    virtual void drawWatermark();

public:
    /*!
    * Get Camera Manager Object of this Viewport.
    */
    Camera* getCamera();
    /*!
    * Get Background object of this Viewport.
    */
    Background * getBackground();

    virtual void clearBackground();
    /*!
    * Get Watermark object of this Viewport.
    */
    Watermark * getWatermark();

    virtual void clearWatermark();
    virtual void clearFont();

public:
    /*!
    * x
    * Lower left corner of viewport.
    */
    int x()
    {
        return _x;
    }

    /*!
    * y
    * Lower left corner of viewport.
    */
    int y()
    {
        return _y;
    }

    /*!
    * Viewport Width.
    */
    int width()
    {
        return _vWidth;
    }

    /*!
    * Viewport Height.
    */
    int height()
    {
        return _vHeight;
    }

public:
    /*
    * Transform screen coordinate to world coordinates.
    */
    glm::vec3 screenToWorld( const glm::vec2 &screenCoord);
    /*
    * Transform screen coordinate to normalized device coordinate.
    */
    glm::vec2 screenToNDC( const glm::vec2 &screenCoord);

    void drawRectangle( int sx, int sy, int x, int y );

    /*!
    * A rectangle drawn over the scene, such as a zoom box.  Corners are in window pixels.
    */
    void setOverlayBox( bool show, int x0, int y0, int x1, int y1 );

    /*!
    * Circles drawn over the scene, such as the outline of a trackball.  The center and
    * radii are in window pixels; no radii draws none.
    */
    void setOverlayCircles( float cx, float cy, const std::vector < float > & radii );

    /*!
    * A marker drawn over the scene at a point, such as a pivot.  Window pixels.
    */
    void setOverlayMarker( bool show, float x, float y );

    /*!
    * Draw the overlays set on this viewport.
    */
    void drawOverlay();

public:
    /*
    * Show / hide Borders.
    * Show on default.
    */
    void showBorders( bool showFlag );

    /*
    * Show / hide XYZ Arrows.
    * Show on default.
    */
    void showXYZArrows( bool showFlag );

    /*
    * Show / hide Grid Overlay.
    * Hide on default.
    */
    void showGridOverlay( bool showFlag );

    /*
    * Show / hide watermark.
    * Hide on default.
    */
    void showWatermark( bool showFlag );

    /*
    * Define Values for Grid Overlay
    * -5 to +5 spacing on default.
    */
    void setGridVals( const std::vector < double > &xGridVec, const std::vector < double > &yGridVec )
    {
        _xGridVec = xGridVec;
        _yGridVec = yGridVec;
    }

private:
    int _x;
    int _y;
    int _vWidth;
    int _vHeight;

    bool _showBorders;

    bool _showColorScale;
    std::string _colorScaleTitle;
    std::string _colorScaleLoLabel;
    std::string _colorScaleMidLabel;
    std::string _colorScaleHiLabel;
    std::vector < glm::vec3 > _colorScaleStops;
    bool _showArrows;
    bool _showGrid;
    bool _showWatermark;

    float _screenSizeDiffRatio;

    std::vector < double > _xGridVec;
    std::vector < double > _yGridVec;

    bool _showOverlayBox;
    int _overlayBox[4];

    float _overlayCircleX;
    float _overlayCircleY;
    std::vector < float > _overlayRadii;

    bool _showOverlayMarker;
    float _overlayMarkerX;
    float _overlayMarkerY;

    Camera* _camera;
    Background * _background;

    Watermark * _watermark;

    TextMgr * _textMgr;
};
}
#endif
