//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#ifndef _VSP_GRAPHIC_ENTITY_OBJECT_H
#define _VSP_GRAPHIC_ENTITY_OBJECT_H

#include "Renderable.h"
#include "Material.h"
#include "TextureMgr.h"

namespace VSPGraphic
{
class Lighting;

/*!
* This class represents a single geometry with surfaces in scene.
* Derived from Renderable.
*/
class Entity : public Renderable
{
public:
    /*!
    * Constructor.  Build an Entity Object without lighting.
    */
    Entity();
    /*!
    * Constructor.  Build an Entity Object with lighting.
    * lights - lighting information.
    */
    Entity( Lighting * lights );
    /*!
    * Destructor.
    */
    virtual ~Entity();

public:
    /*!
    * Set Lighting.
    */
    void setLighting( Lighting * lighting );
    /*!
    * Set Material.
    */
    void setMaterial( Material * material );
    /*!
    * Set Material.
    * ambi - Ambient value.
    * diff - Diffuse value.
    * spec - Specular value.
    * emis - Emission value.
    * shin - Shininess.
    */
    void setMaterial( float ambi[], float diff[], float spec[], float emis[], float shin );

    /*!
    * Is material transparent?
    */
    bool isTransparent();

    /*!
    * Draw the mesh filled in one color, whatever the render style, with no lighting or
    * material.  For depth and ID passes.  Draws nothing when hidden.
    */
    void drawFilled( float r, float g, float b );

public:
    /*!
    * Get Texture Manager of this Entity.
    */
    TextureMgr * getTextureMgr()
    {
        return &_textureMgr;
    }

protected:
    /*!
    * Preprocessing.
    */
    virtual void _predraw();
    /*!
    * Draw Geometry.
    */
    virtual void _draw();

protected:
    /*!
    * Draw solid mesh.
    */
    virtual void _draw_Solid();
    /*!
    * Draw mapped mesh.
    */
    virtual void _draw_Mapped();
    /*!
    * Draw shaded mesh.
    */
    virtual void _draw_Shaded();
    /*!
    * Draw textured mesh.
    */
    virtual void _draw_Textured();
    virtual void _draw_Textured_Transparent_Back();
    /*!
    * Draw wire frame.
    */
    virtual void _draw_Wire_Frame();
    /*!
    * Draw hidden.
    */
    virtual void _draw_Wire_Frame_Solid();

    virtual void _draw_Wire_Frame_Mapped();

    virtual void _draw_Wire_Frame_Shaded();

    virtual void _draw_Wire_Frame_Transparent_Back();

protected:
    /*!
    * Draw Mesh.
    */
    void _draw_Mesh();
    /*!
    * Draw Mesh with custom Color.
    */
    void _draw_Mesh( float r, float g, float b, float a = 1.f );
    /*!
    * Draw Wire.
    */
    void _draw_Wire();
    /*!
    * Draw Wire with custom color and width.
    */
    void _draw_Wire( float r, float g, float b, float a = 1.f, float lineWidth = 0.f );

protected:
    Lighting * _lighting;

    Material _material;
    TextureMgr _textureMgr;

private:
    void _draw_Mesh_VBuffer();
    void _draw_Mesh_EBuffer();
    void _draw_Wire_VBuffer();
    void _draw_Wire_EBuffer();
    void _draw_VBuffer();
    void _draw_EBuffer();
};
}
#endif
