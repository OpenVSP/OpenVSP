//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifndef _VSP_GRAPHIC_RENDER_OPERATION_BASE_H
#define _VSP_GRAPHIC_RENDER_OPERATION_BASE_H

#include "Common.h"
#include "SceneObject.h"
#include <cstddef>
#include "glm/glm.hpp"

namespace VSPGraphic
{
class VertexBuffer;
class ColorBuffer;
class ElementBuffer;

/*!
* Renderable class.
* This class is the base class for all renderable objects.
*/
class Renderable : public SceneObject
{
public:
    /*!
    * Constructor.
    */
    Renderable();
    /*!
    * Destructor.
    */
    virtual ~Renderable();

    virtual void init();
    virtual void clear();

public:
    /*!
    * Push a block of data from memory to the back of Vertex Buffer.
    * mem_ptr points to the beginning of memory block, mem_size defines the size of the data.
    */
    virtual void appendVBuffer( void * mem_ptr, size_t mem_size );
    /*!
    * Reset Vertex Buffer append location to start of the buffer.
    */
    virtual void emptyVBuffer();

public:
    /*!
    * Push a block of data from memory to the back of Element Buffer.
    * mem_ptr points to the beginning of memory block, mem_size defines the size of the data.
    */
    virtual void appendEBuffer( void * mem_ptr, size_t mem_size );
    /*!
    * Reset Element Buffer append location to start of the buffer.
    */
    virtual void emptyEBuffer();
    /*!
    * Enable or Disable Element Buffer usage.  Enable this will activate Element Indexing.
    * Disabled by default.
    */
    void enableEBuffer( bool enable );

public:
    /*!
    * Push a block of data from memory to the back of Color Buffer.
    * mem_ptr points to the beginning of memory block, mem_size defines the size of the data.
    */
    virtual void appendLineCBuffer( void * mem_ptr, size_t mem_size );
    /*!
    * Reset Color Buffer append location to start of the buffer.
    */
    virtual void emptyLineCBuffer();
    /*!
    * Enable or Disable Color Buffer usage.  Enable this will render color base on Color Buffer.
    * Disabled by default.
    */
    void enableLineCBuffer( bool enable );

public:
    /*!
    * Push a block of data from memory to the back of Color Buffer.
    * mem_ptr points to the beginning of memory block, mem_size defines the size of the data.
    */
    virtual void appendMeshCBuffer( void * mem_ptr, size_t mem_size );
    /*!
    * Reset Color Buffer append location to start of the buffer.
    */
    virtual void emptyMeshCBuffer();
    /*!
    * Enable or Disable Color Buffer usage.  Enable this will render color base on Color Buffer.
    * Disabled by default.
    */
    void enableMeshCBuffer( bool enable );

    /*!
    * Whether the mesh colour buffer is this object's colour, rather than something the
    * material should override.  See DrawObj::m_VertexColorFlag.
    */
    void setVertexColorFlag( bool flag );
    bool getVertexColorFlag();

public:
    /*!
    * Define font and back facing polygons.  If  true, set facing to clock wise, else counter 
    * clock wise.
    */
    void setFacingCW( bool flag );

public:
    /*!
    * Set mesh color.
    */
    void setMeshColor( float r, float g, float b, float a = 1.f );
    /*!
    * Set line color.
    */
    void setLineColor( float r, float g, float b, float a = 1.f );
    /*!
    * Set point color.
    */
    void setPointColor( float r, float g, float b, float a = 1.f );
    /*!
    * Set text color.
    */
    void setTextColor( float r, float g, float b, float a = 1.f );

public:
    /*!
    * Set line thickness.
    */
    void setLineWidth( float width );
    /*!
    * Set point size.
    */
    void setPointSize( float size );
    /*!
    * Set text size.
    */
    void setTextSize( float size );

    void setStippleFactor( int factor );

    void setStipplePattern( int pattern );

    void setStippleFlag( bool flag );

public:
    /*!
    * Set primitive type.
    * VSP_TRIANGLES, VSP_QUADS, VSP_LINES, VSP_POINTS, VSP_LINE_LOOP, VSP_LINE_STRIP.
    */
    void setPrimType( Common::VSPenum type );
    /*!
    * Get primitive type.
    */
    Common::VSPenum getPrimType();

public:
    /*!
    * Set render style.
    * VSP_DRAW_MESH_SHADED, VSP_DRAW_MESH_TEXTURED,
    * VSP_DRAW_WIRE_FRAME, VSP_DRAW_WIRE_FRAME_SOLID.
    */
    void setRenderStyle( Common::VSPenum style );
    /*!
    * Get render style.
    */
    Common::VSPenum getRenderStyle();
    /*!
    * Get vertex at specific buffer index.
    */
    glm::vec3 getVertexVec( unsigned int bufferIndex );

public:
    /*!
    * Get Vertex Buffer Pointer.
    */
    VertexBuffer * getVBuffer();

    /*!
    * Get Element Buffer Flag.  Return true if Element Buffer is enabled.
    */
    bool getEBufferFlag();
    /*!
    * Get Element Buffer Pointer.
    */
    ElementBuffer * getEBuffer();

protected:
    struct Color;

protected:
    bool _getLineCBufferFlag();
    bool _getMeshCBufferFlag();
    bool _getFacingCWFlag();

    Color _getMeshColor();
    Color _getLineColor();
    Color _getPointColor();
    Color _getTextColor();

    float _getLineWidth();
    float _getPointSize();
    float _getTextSize();

    int _getStippleFactor();
    int _getStipplePattern();
    bool _getStippleFlag();

protected:
    struct Color
    {
        float red;
        float green;
        float blue;
        float alpha;
    };

protected:
    VertexBuffer * _vBuffer;
    ColorBuffer * _lineColorBuffer;
    ColorBuffer * _meshColorBuffer;
    ElementBuffer * _eBuffer;

private:
    Common::VSPenum _type, _style;

    Color _meshColor, _lineColor, _pointColor, _textColor;
    float _lineWidth, _pointSize, _textSize;

    int _stippleFactor, _stipplePattern;

    bool _stippleFlag;

    bool _eBufferFlag, _lineColorBufferFlag, _meshColorBufferFlag;
    bool _vertexColorFlag;

    bool _facingCWFlag;
};
}
#endif
