//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include <assert.h>

#include "OpenGLHeaders.h"

#include "Entity.h"

#include "Lighting.h"
#include "VertexBuffer.h"
#include "ColorBuffer.h"
#include "ElementBuffer.h"
#include "gl2ps.h"

#include "Display.h"
#include "Common.h"
#include <cassert>

namespace VSPGraphic
{
Entity::Entity() : Renderable()
{
    _lighting = nullptr;
}
Entity::Entity( Lighting * lights ) : Renderable()
{
    _lighting = lights;
    _textureMgr.setLighting( _lighting );
}
Entity::~Entity()
{
}

void Entity::setLighting( Lighting * lighting )
{
    _lighting = lighting;
    _textureMgr.setLighting( _lighting );
}

void Entity::setMaterial( Material * material )
{
    assert( material );
    setMaterial( material->ambient, material->diffuse, material->specular, material->emission, material->shininess );
}

void Entity::setMaterial( float ambi[], float diff[], float spec[], float emis[], float shin )
{
    _material.ambient[0] = ambi[0]; _material.ambient[1] = ambi[1]; _material.ambient[2] = ambi[2];
    _material.ambient[3] = ambi[3];

    _material.diffuse[0] = diff[0]; _material.diffuse[1] = diff[1]; _material.diffuse[2] = diff[2];
    _material.diffuse[3] = diff[3];

    _material.specular[0] = spec[0]; _material.specular[1] = spec[1]; _material.specular[2] = spec[2];
    _material.specular[3] = spec[3];

    _material.emission[0] = emis[0]; _material.emission[1] = emis[1]; _material.emission[2] = emis[2];
    _material.emission[3] = emis[3];

    _material.shininess = shin;
}

bool Entity::isTransparent()
{
    return _material.diffuse[3] < 1.0;
}

void Entity::drawFilled( float r, float g, float b )
{
    if ( !getVisibility() )
    {
        return;
    }

    // These styles never show their back faces, so nothing behind them is hidden there.
    bool cull = ( getRenderStyle() == Common::VSP_DRAW_WIRE_FRAME_TRANSPARENT_BACK ||
                  getRenderStyle() == Common::VSP_DRAW_TEXTURED_TRANSPARENT_BACK );
    if ( cull )
    {
        glEnable( GL_CULL_FACE );
        glCullFace( GL_BACK );
    }

    _draw_Mesh( r, g, b, 1.f );

    if ( cull )
    {
        glDisable( GL_CULL_FACE );
    }
}

void Entity::_predraw()
{
    switch( getRenderStyle() )
    {
    case Common::VSP_DRAW_SOLID:
        _draw_Mesh( 0.f, 0.f, 0.f, 0.f );
        break;

    case Common::VSP_DRAW_SHADED:
        // Do nothing so surface does not occlude picking.
        break;

    case Common::VSP_DRAW_WIRE_FRAME:
        // Do nothing so surface does not occlude picking.
        break;

    case Common::VSP_DRAW_WIRE_FRAME_SOLID:
        // Do nothing so surface does not occlude picking.
        break;

    case Common::VSP_DRAW_WIRE_FRAME_MAPPED:
        _draw_Mesh( 0.f, 0.f, 0.f, 0.f );
        break;

    case Common::VSP_DRAW_MAPPED:
        _draw_Mesh( 0.f, 0.f, 0.f, 0.f );
        break;

    case Common::VSP_DRAW_WIRE_FRAME_SHADED:
        _draw_Mesh( 0.f, 0.f, 0.f, 0.f );
        break;

    case Common::VSP_DRAW_WIRE_FRAME_TRANSPARENT_BACK:
        _draw_Mesh( 0.f, 0.f, 0.f, 0.f );
        break;

    case Common::VSP_DRAW_TEXTURED:
        // Do nothing so surface does not occlude picking.
        break;

    default:
        break;
    }
}

void Entity::_draw()
{
    switch( getRenderStyle() )
    {
    case Common::VSP_DRAW_SOLID:
        _draw_Solid();
        break;

    case Common::VSP_DRAW_SHADED:
        _draw_Shaded();
        break;

    case Common::VSP_DRAW_WIRE_FRAME:
        _draw_Wire_Frame();
        break;

    case Common::VSP_DRAW_WIRE_FRAME_SOLID:
        _draw_Wire_Frame_Solid();
        break;

    case Common::VSP_DRAW_WIRE_FRAME_MAPPED:
        _draw_Wire_Frame_Mapped();
         break;

    case Common::VSP_DRAW_MAPPED:
        _draw_Mapped();
         break;

    case Common::VSP_DRAW_WIRE_FRAME_SHADED:
        _draw_Wire_Frame_Shaded();
        break;

    case Common::VSP_DRAW_WIRE_FRAME_TRANSPARENT_BACK:
        _draw_Wire_Frame_Transparent_Back();
        break;

    case Common::VSP_DRAW_TEXTURED:
        _draw_Textured();
        break;

    case Common::VSP_DRAW_TEXTURED_TRANSPARENT_BACK:
        _draw_Textured_Transparent_Back();
        break;

    default:
        break;
    }
}

void Entity::_draw_Solid()
{
    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    _draw_Mesh( 1.f, 1.f, 1.f, 1.f );

    glDisable( GL_POLYGON_OFFSET_FILL );
}

void Entity::_draw_Shaded()
{
    if( _lighting )
    {
        glEnable( GL_LIGHTING );
        _material.bind();
    }

    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    _draw_Mesh();

    glDisable( GL_POLYGON_OFFSET_FILL );

    glDisable( GL_LIGHTING );
}

void Entity::_draw_Textured()
{
    // A vector file cannot hold a texture's image: there a lit surface is drawn with its
    // material alone, and an unlit one, which shows nothing but its image, is left out.
    bool image = gl2psGetFileFormat() == GL2PS_UNINITIALIZED;
    if( !image && !_lighting )
    {
        return;
    }

    if( _lighting )
    {
        glEnable( GL_LIGHTING );
        _material.bind();
    }

    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    if( image )
    {
        _textureMgr.bind();
    }
    _draw_Mesh();
    if( image )
    {
        _textureMgr.unbind();
    }

    glDisable( GL_POLYGON_OFFSET_FILL );

    glDisable( GL_LIGHTING );
}

void Entity::_draw_Textured_Transparent_Back()
{
    // A vector file cannot hold a texture's image: there a lit surface is drawn with its
    // material alone, and an unlit one, which shows nothing but its image, is left out.
    bool image = gl2psGetFileFormat() == GL2PS_UNINITIALIZED;
    if( !image && !_lighting )
    {
        return;
    }

    if( _lighting )
    {
        glEnable( GL_LIGHTING );
        _material.bind();
    }

    glEnable( GL_CULL_FACE );
    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    if( image )
    {
        _textureMgr.bind();
    }
    _draw_Mesh();
    if( image )
    {
        _textureMgr.unbind();
    }

    glDisable( GL_POLYGON_OFFSET_FILL );
    glDisable( GL_CULL_FACE );

    glDisable( GL_LIGHTING );
}

void Entity::_draw_Wire_Frame()
{
    glDepthFunc( GL_LESS );

    _draw_Wire();

    glDepthFunc( GL_LEQUAL );
}

void Entity::_draw_Wire_Frame_Solid()
{
    glEnable( GL_POLYGON_OFFSET_FILL );
    gl2psEnable( GL2PS_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    _draw_Mesh( 1.f, 1.f, 1.f, 1.f );

    glDisable( GL_POLYGON_OFFSET_FILL );
    gl2psDisable( GL2PS_POLYGON_OFFSET_FILL );

    _draw_Wire();
}

void Entity::_draw_Wire_Frame_Mapped()
{
    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    _draw_Mesh();

    glDisable( GL_POLYGON_OFFSET_FILL );

    _draw_Wire();
}

void Entity::_draw_Mapped()
{
    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    _draw_Mesh();

    glDisable( GL_POLYGON_OFFSET_FILL );
}

void Entity::_draw_Wire_Frame_Shaded()
{
    if( _lighting )
    {
        glEnable( GL_LIGHTING );
        _material.bind();
    }

    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    _draw_Mesh();

    glDisable( GL_POLYGON_OFFSET_FILL );

    glDisable( GL_LIGHTING );

    _draw_Wire();
}

void Entity::_draw_Wire_Frame_Transparent_Back()
{
    if( _lighting )
    {
        glEnable( GL_LIGHTING );
        _material.bind();
    }

    glEnable( GL_CULL_FACE );
    glEnable( GL_POLYGON_OFFSET_FILL );
    glPolygonOffset( 1.f, 1.f );

    _draw_Mesh();

    glDisable( GL_POLYGON_OFFSET_FILL );
    glDisable( GL_CULL_FACE );

    glDisable( GL_LIGHTING );

    _draw_Wire();
}

void Entity::_draw_Mesh()
{
    bool meshCBufferEnabled = _getMeshCBufferFlag();

    // Only when the object says the array is its colour.  With lighting on, the material is
    // where the colour comes from and the array is ignored; colour material makes the array
    // feed ambient and diffuse instead.  That is wanted for a colour mapped mesh and wrong
    // for anything that carries an array but means to draw in its material -- FEA parts send
    // reason colours while drawing in their tag material, and turning this on for them would make
    // Color By Tag draw the reason colours.
    bool useVertexColor = ( meshCBufferEnabled && getVertexColorFlag() );

    if( meshCBufferEnabled )
    {
        if( useVertexColor )
        {
            glEnable( GL_COLOR_MATERIAL );
            glColorMaterial( GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE );
        }

        _meshColorBuffer->bind();
    }

    Color color = _getMeshColor();
    _draw_Mesh( color.red, color.green, color.blue, color.alpha );

    if( meshCBufferEnabled )
    {
        _meshColorBuffer->unbind();

        if( useVertexColor )
        {
            glDisable( GL_COLOR_MATERIAL );
        }
    }
}

void Entity::_draw_Mesh( float r, float g, float b, float a )
{
    bool eBufferEnabled = getEBufferFlag();

    glColor4f( r, g, b, a );

    if( eBufferEnabled )
    {
        _draw_Mesh_EBuffer();
    }
    else
    {
        _draw_Mesh_VBuffer();
    }
}

void Entity::_draw_Wire()
{
    bool cBufferEnabled = _getLineCBufferFlag();

    if( cBufferEnabled )
    {
        _lineColorBuffer->bind();
    }

    float lineWidth = _getLineWidth();
    Color color = _getLineColor();
    _draw_Wire( color.red, color.green, color.blue, color.alpha, lineWidth );

    if( cBufferEnabled )
    {
        _lineColorBuffer->unbind();
    }
}

void Entity::_draw_Wire( float r, float g, float b, float a, float lineWidth )
{
    bool eBufferEnabled = getEBufferFlag();

    glColor4f( r, g, b, a );

    // If linewidth is not set, set it to default width.
    if( lineWidth == 0.f )
    {
        glLineWidth( _getLineWidth() * Display::getScreenSizeDiffRatio() );
        gl2psLineWidth( _getLineWidth() * Display::getScreenSizeDiffRatio() );
    }
    else
    {
        glLineWidth( lineWidth * Display::getScreenSizeDiffRatio() );
        gl2psLineWidth( lineWidth * Display::getScreenSizeDiffRatio() );
    }

    if( eBufferEnabled )
    {
        _draw_Wire_EBuffer();
    }
    else
    {
        _draw_Wire_VBuffer();
    }
}

void Entity::_draw_Mesh_VBuffer()
{
    glPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
    _draw_VBuffer();
}

void Entity::_draw_Wire_VBuffer()
{
    glPolygonMode( GL_FRONT_AND_BACK, GL_LINE );
    _draw_VBuffer();
}

void Entity::_draw_Mesh_EBuffer()
{
    glPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
    _draw_EBuffer();
}

void Entity::_draw_Wire_EBuffer()
{
    glPolygonMode( GL_FRONT_AND_BACK, GL_LINE );
    _draw_EBuffer();
}

void Entity::_draw_VBuffer()
{
    if( _getFacingCWFlag() )
    {
        glFrontFace(GL_CW);
    }
    else
    {
        glFrontFace(GL_CCW);
    }

    switch( getPrimType() )
    {
    case Common::VSP_TRIANGLES:
        _vBuffer->draw( GL_TRIANGLES );
        break;

    case Common::VSP_QUADS:
        _vBuffer->draw( GL_QUADS );
        break;

    default:
        break;
    }

    glFrontFace(GL_CCW);
}

void Entity::_draw_EBuffer()
{
    if( _getFacingCWFlag() )
    {
        glFrontFace(GL_CW);
    }
    else
    {
        glFrontFace(GL_CCW);
    }

    switch( getPrimType() )
    {
    case Common::VSP_TRIANGLES:
        _eBuffer->bind();
        _vBuffer->drawElem( GL_TRIANGLES, _eBuffer->getElemSize(), ( void* )0 );
        _eBuffer->unbind();
        break;

    case Common::VSP_QUADS:
        _eBuffer->bind();
        _vBuffer->drawElem( GL_QUADS, _eBuffer->getElemSize(), ( void* )0 );
        _eBuffer->unbind();
        break;

    default:
        break;
    }

    glFrontFace(GL_CCW);
}
}
