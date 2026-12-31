//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "TextureMgr.h"
#include "XmlUtil.h"
#include <cstdio>
#include <unordered_map>


TextureMgr::TextureMgr()
{
}
TextureMgr::~TextureMgr()
{
    for( int i = 0; i < (int)m_TextureList.size(); i++ )
    {
        delete m_TextureList[i];
    }
}

std::string TextureMgr::AttachTexture( const std::string &fileName )
{
    Texture * texture = new Texture( fileName );
    texture->SetParentContainer( m_OwnerID );

    m_TextureList.push_back( texture );
    ReSuffixGroupNames();
    return texture->GetID(); 
}

void TextureMgr::ReSuffixGroupNames()
{
    for ( int i = 0; i < ( int )m_TextureList.size(); i++ )
    {
        m_TextureList[i]->SetGroupDisplaySuffix( i );
    }
}

void TextureMgr::SetOwnerID( const std::string &id )
{
    m_OwnerID = id;
    for ( int i = 0; i < ( int )m_TextureList.size(); i++ )
    {
        m_TextureList[i]->SetParentContainer( id );
    }
}

void TextureMgr::HandTexturesTo( TextureMgr* to )
{
    if ( !to || to == this )
    {
        return;
    }

    for ( int i = 0; i < ( int )to->m_TextureList.size(); i++ )
    {
        delete to->m_TextureList[i];
    }
    to->m_TextureList.clear();

    for ( int i = 0; i < ( int )m_TextureList.size(); i++ )
    {
        m_TextureList[i]->SetParentContainer( to->m_OwnerID );
        to->m_TextureList.push_back( m_TextureList[i] );
    }

    // Emptied rather than deleted: the destination owns them now, and this manager's
    // destructor would otherwise free textures that are still in use.
    m_TextureList.clear();
    to->ReSuffixGroupNames();
}

void TextureMgr::AppendTexturesTo( TextureMgr* to )
{
    if ( !to || to == this )
    {
        return;
    }

    for ( int i = 0; i < ( int )m_TextureList.size(); i++ )
    {
        m_TextureList[i]->SetParentContainer( to->m_OwnerID );
        to->m_TextureList.push_back( m_TextureList[i] );
    }

    m_TextureList.clear();
    to->ReSuffixGroupNames();
}

void TextureMgr::RemoveTexture( const std::string &texture_id )
{
    for( int i = 0; i < (int)m_TextureList.size(); i++ )
    {
        if( m_TextureList[i]->GetID() == texture_id )
        {
            delete m_TextureList[i];
            m_TextureList.erase( m_TextureList.begin() + i );
            break;
        }
    }
    ReSuffixGroupNames();
}

Texture * TextureMgr::FindTexture( const std::string &texture_id )
{
    for( int i = 0; i < (int)m_TextureList.size(); i++ )
    {
        if( m_TextureList[i]->GetID() == texture_id )
        {
            return m_TextureList[i];
        }
    }
    return nullptr;
}

std::vector<std::string> TextureMgr::GetTextureVec()
{
    std::vector<std::string> ids( m_TextureList.size() );

    for( int i = 0; i < (int)m_TextureList.size(); i++ )
    {
        ids[i] = m_TextureList[i]->GetID();
    }
    return ids;
}

std::vector<Texture*> TextureMgr::FindTextureVec( std::vector<std::string> texture_id_vec )
{
    std::vector<Texture*> textureVec;
    for( int i = 0; i < (int)texture_id_vec.size(); i++ )
    {
        Texture * matchptr = FindTexture(texture_id_vec[i]);
        if( matchptr )
        {
            textureVec.push_back( matchptr );
        }
    }
    return textureVec;
}

xmlNodePtr TextureMgr::EncodeXml( xmlNodePtr node )
{
    char texName[256];

    xmlNodePtr child_node = xmlNewChild( node, nullptr, BAD_CAST "Textures", nullptr );
    XmlUtil::AddIntNode( child_node, "Num_of_Tex", m_TextureList.size() );

    for( int i = 0; i < (int)m_TextureList.size(); i++ )
    {
        snprintf( texName, sizeof( texName ), "Texture%d", i );
        xmlNodePtr tex_node = xmlNewChild( child_node, nullptr, BAD_CAST texName, nullptr );
        m_TextureList[i]->EncodeXml( tex_node );
    }
    return child_node;
}

xmlNodePtr TextureMgr::DecodeXml( xmlNodePtr node )
{
    char texName[256];

    xmlNodePtr child_node = XmlUtil::GetNode( node, "Textures", 0 );
    std::unordered_map< string, xmlNodePtr > tex_nodes = XmlUtil::GetNodeMap( child_node );

    int numofTex = XmlUtil::FindInt( child_node, "Num_of_Tex", 0 );
    for( int i = 0; i < numofTex; i++ )
    {
        snprintf( texName, sizeof( texName ), "Texture%d", i );
        xmlNodePtr tex_node = XmlUtil::FindNode( tex_nodes, texName );
        xmlNodePtr parm_node = XmlUtil::GetNode( tex_node, "ParmContainer", 0 );
        if( tex_node && parm_node )
        {
            std::string file = XmlUtil::FindString( parm_node, "File_Name", "" );
            std::string id = AttachTexture( file );

            FindTexture( id )->DecodeXml( tex_node );
        }
    }
    return child_node;
}
