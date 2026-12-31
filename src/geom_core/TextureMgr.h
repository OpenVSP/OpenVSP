//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#if !defined(VSP_TEXTURE_MANAGER__INCLUDED_)
#define VSP_TEXTURE_MANAGER__INCLUDED_

#include "Texture.h"

#include <string>
#include <vector>

/*!
* This class manages textures in geometry.
*/
class TextureMgr
{
public:
    /*!
    * Construct a TextureMgr Object.
    */
    TextureMgr();
    /*!
    * Destructor.
    */
    virtual ~TextureMgr();

public:
    /*!
    * Attach a texture to geometry.  fileName is the file path plus texture file name.
    * Return an id for this texture.
    */
    virtual std::string AttachTexture( const std::string &fileName );

    /*!
    * Name the container the textures belong to, their parent.
    */
    virtual void SetOwnerID( const std::string &id );

    /*!
    * Number each texture's group by its place, as they are attached and removed.
    */
    void ReSuffixGroupNames();

    /*!
    * Remove one attached texture.  texture_id is the id generated from AttachTexture().
    */
    virtual void RemoveTexture( const std::string &texture_id );

    /*!
    * Find Texture Reference.  texture_id is the id generated from AttachTexture().
    */
    virtual Texture * FindTexture( const std::string &texture_id );

    /*!
    * Get all texture ids.
    */
    virtual std::vector<std::string> GetTextureVec();

    /*!
    * Find and return Texture References from a list of texture id.  If search failed
    * on one of the texture id, that texture id will be ignored.  texture_id_vec is
    * the id vector.
    */
    virtual std::vector<Texture*> FindTextureVec( std::vector<std::string> texture_id_vec );

    /*!
    * Hand every texture this manager holds to another, and be left holding none.  For when one
    * Geom takes another's place: whatever the destination was carrying is dropped first,
    * because it wants this Geom's textures and not the ones it was copied from.  The objects
    * move rather than being re-attached, so their IDs and their Parms survive untouched and
    * anything naming one goes on naming it.
    */
    virtual void HandTexturesTo( TextureMgr* to );

    /*!
    * Move every texture to another manager, appended after its own.
    */
    virtual void AppendTexturesTo( TextureMgr* to );

public:
    /*!
    * Encode Texture Info to xml.
    */
    xmlNodePtr EncodeXml( xmlNodePtr node );
    /*!
    * Decode Texture Info from xml.
    */
    xmlNodePtr DecodeXml( xmlNodePtr node );

protected:
    std::vector<Texture*> m_TextureList;

private:
    std::string m_OwnerID;
};
#endif