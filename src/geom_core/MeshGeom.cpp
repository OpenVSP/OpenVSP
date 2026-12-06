//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

//******************************************************************************
//
//    Mesh Geometry Class
//
//
//   J.R. Gloudemans - 11/12/03
//
//
//******************************************************************************

#include <cmath>

#include "MeshGeom.h"
#include "UnformattedFile.h"

#include <utility>
#include "PtCloudGeom.h"
#include "NGonMeshGeom.h"
#include "MessageMgr.h"
#include "Vehicle.h"

#include "StringUtil.h"
#include "StlHelper.h"

#include "SubSurfaceMgr.h"
#include "APIDefines.h"
#include "PGMesh.h"
#include "ResultsMgr.h"
#include "SubSurface.h"
#include "VspSurf.h"
#include "WaveDragMgr.h"
#include "XmlUtil.h"
#include "BndBox.h"
#include "DegenGeom.h"
#include "DrawObj.h"
#include "MeshTagBuilder.h"
#include "FileUtil.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cfloat>
#include <cstring>
#include <list>
#include <set>
#include <unordered_map>

//==== Constructor =====//
MeshGeom::MeshGeom( Vehicle* vehicle_ptr ) : Geom( vehicle_ptr )
{
    m_Name = "MeshGeom";
    m_Type.m_Name = "Mesh";
    m_Type.m_Type = MESH_GEOM_TYPE;

    m_TessU.Deactivate();
    m_TessW.Deactivate();
    m_Origin.Deactivate();

    // A mesh makes no symmetric copies.
    m_SymPlanFlag.Deactivate();
    m_SymAxFlag.Deactivate();
    m_SymRotN.Deactivate();

    m_BBox.Update( vec3d( 0, 0, 0 ) );

    m_ModelLen = 0.0;

    //==== Test Big/Little Endian ====//
    m_BigEndianFlag = 0;
    int i = 0x1000000;
    unsigned char* byte = ( unsigned char* ) &i;
    if ( *byte )
    {
        m_BigEndianFlag = 1;
    }
    else
    {
        m_BigEndianFlag = 0;
    }

    m_ScaleMatrix.loadIdentity();
    m_ScaleFromOrig.Init( "Scale_From_Original", "XForm", this, 1, 1.0e-5, 1.0e12 );

    m_ViewMeshFlag.Init( "MeshFlag", "Draw", this, true, 0, 1 );
    m_ViewSliceFlag.Init( "SliceFlag", "Draw", this, true, 0, 1 );

    m_StartColorDegree.Init( "StartColorDegree", "Draw", this, 0, 0, 359 ); 
    m_StartColorDegree.SetDescript( "Place in the tag color sequence of the first tag's color" );

    // Debug
    m_DrawType.Init( "Draw_Type", "Draw", this, DRAW_XYZ, DRAW_XYZ, DRAW_TAGS );
    m_DrawSubSurfs.Init( "Draw_Sub_UV", "Debug", this, 0, 0, 1 );

    m_MainSurfVec.clear();
}

//==== Destructor =====//
MeshGeom::~MeshGeom()
{
    int i;
    for ( i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        delete m_TMeshVec[i];
    }

    for ( i = 0 ; i < ( int )m_SliceVec.size() ; i++ )
    {
        delete m_SliceVec[i];
    }

    for ( i = 0 ; i < ( int )m_SubSurfVec.size(); i++ )
    {
        delete m_SubSurfVec[i];
    }

}

//==== Encode XML ====//
// Make sure FlattenTMeshVec has been called
xmlNodePtr MeshGeom::EncodeXml( xmlNodePtr & node )
{
    Geom::EncodeXml( node );
    xmlNodePtr mesh_node = xmlNewChild( node, nullptr, BAD_CAST "MeshGeom", nullptr );
    XmlUtil::AddIntNode( mesh_node, "Num_Meshes", ( int )m_TMeshVec.size() );
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        m_TMeshVec[i]->EncodeXml( mesh_node );
    }

    m_TagTable.EncodeXml( mesh_node );

    return mesh_node;
}

// A table for triangles that carry tags but came with no table, as from a file saved before
// meshes kept theirs: a part for each first tag, then a subsurface for each other tag, each
// in the order of the tags and named Tag<n> for its tag.  The triangles' tags become the
// numbers of their parts and subsurfaces.
static void TagTableFromSavedTags( const vector< TMesh* > &tmv, MeshTagTable &table )
{
    std::set< int > part_tags;
    std::set< int > ss_tags;
    for ( int i = 0; i < ( int )tmv.size(); i++ )
    {
        for ( int t = 0; t < ( int )tmv[i]->m_TVec.size(); t++ )
        {
            const vector< int > &tags = tmv[i]->m_TVec[t]->m_Tags;
            if ( !tags.empty() )
            {
                part_tags.insert( tags[0] );
                ss_tags.insert( tags.begin() + 1, tags.end() );
            }
        }
    }

    if ( part_tags.empty() )
    {
        return;
    }

    table.Clear();

    map< int, int > part_of;
    for ( std::set< int >::const_iterator it = part_tags.begin(); it != part_tags.end(); ++it )
    {
        MeshTagPart p;
        p.m_Kind = MeshTagPart::IMPORTED;
        p.m_SurfNum = *it;
        p.m_GeomName = "Tag" + std::to_string( *it );
        part_of[ *it ] = table.AddPart( p );
    }

    map< int, int > ss_of;
    int iss = 0;
    for ( std::set< int >::const_iterator it = ss_tags.begin(); it != ss_tags.end(); ++it )
    {
        MeshTagSubSurf ss;
        ss.m_Name = "Tag" + std::to_string( *it );
        table.AddSubSurf( ss );
        ss_of[ *it ] = table.GetSubSurfTag( iss );
        iss++;
    }

    for ( int i = 0; i < ( int )tmv.size(); i++ )
    {
        for ( int t = 0; t < ( int )tmv[i]->m_TVec.size(); t++ )
        {
            vector< int > &tags = tmv[i]->m_TVec[t]->m_Tags;
            if ( !tags.empty() )
            {
                tags[0] = part_of[ tags[0] ];
                for ( int k = 1; k < ( int )tags.size(); k++ )
                {
                    tags[k] = ss_of[ tags[k] ];
                }
                table.AddCombo( tags );
            }
        }
    }

    table.BuildSingleTagMap();
}

//==== Decode XML ====//
xmlNodePtr MeshGeom::DecodeXml( xmlNodePtr & node )
{
    Geom::DecodeXml( node );

    xmlNodePtr mesh_node = XmlUtil::GetNode( node, "MeshGeom", 0 );
    if ( mesh_node )
    {
        // delete any existing TMeshes
        for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
        {
            delete m_TMeshVec[i];
        }
        m_TMeshVec.clear();

        vector< xmlNodePtr > tmesh_nodes = XmlUtil::GetNodes( mesh_node, "TMesh" );

        xmlNodePtr numMeshes_node = XmlUtil::GetNode( mesh_node, "Num_Meshes", 0 );
        unsigned int numMeshes = 0;
        if ( numMeshes_node )
        {
            numMeshes = XmlUtil::ExtractInt( numMeshes_node );
        }
        else
        {
            numMeshes = tmesh_nodes.size();
        }

        m_TMeshVec.resize( numMeshes );


        for ( int i = 0 ; i < numMeshes ; i++ )
        {
            m_TMeshVec[i] = new TMesh();
            xmlNodePtr tmesh_node = nullptr;
            if ( i < tmesh_nodes.size() )
            {
                tmesh_node = tmesh_nodes[i];
            }
            if ( tmesh_node )
            {
                m_TMeshVec[i]->DecodeXml( tmesh_node );
            }

            // Load this geom properties into each TMesh
            m_TMeshVec[i]->LoadGeomAttributes( this );
        }

        // What the triangles' tags mean.  A file saved without it leaves the table empty.
        m_TagTable.DecodeXml( mesh_node );
        RemapTagTableIDs( m_TagTable );

        // Tagged triangles without a table name their own tags.
        if ( m_TagTable.GetNumParts() == 0 )
        {
            TagTableFromSavedTags( m_TMeshVec, m_TagTable );
        }
    }

    return mesh_node;
}

int MeshGeom::ReadXSec( const char* file_name )
{
    FILE *fp;
    char str[256] = {};

    //==== Make Sure File Exists ====//
    if ( ( fp = fopen( file_name, "r" ) ) == ( FILE * )nullptr )
    {
        return 0;
    }

    //==== Read first Line of file and compare against expected header ====//
    if ( fscanf( fp, "%255s INPUT FILE\n\n", str ) != 1 || strcmp( "HERMITE", str ) != 0 )
    {
        fclose( fp );
        return 0;
    }
    //==== Read in number of components ====//
    int num_comps = 0;
    if ( fscanf( fp, " NUMBER OF COMPONENTS = %d\n", &num_comps ) != 1 || num_comps <= 0 )
    {
        fclose( fp );
        return 0;
    }

    TMesh*  tMesh = new TMesh();
    for ( int c = 0 ; c < num_comps ; c++ )
    {
        char name_str[256];
        float x, y, z;
        int group_num, type;
        unsigned int num_pnts, num_cross;
        vector < vector < vec3d > > crossVec;

        if ( !fgets( name_str, 256, fp ) ||
             fscanf( fp, " GROUP NUMBER = %d\n", &group_num ) != 1 ||
             fscanf( fp, " TYPE = %d\n", &type ) != 1 ||
             fscanf( fp, " CROSS SECTIONS = %u\n", &( num_cross ) ) != 1 ||
             fscanf( fp, " PTS/CROSS SECTION = %u\n", &( num_pnts ) ) != 1 )
        {
            delete tMesh;
            fclose( fp );
            return 0;
        }

        //===== Size Cross Vec ====//
        crossVec.resize( num_cross );
        for ( int i = 0 ; i < num_cross ; i++ )
        {
            crossVec[i].resize( num_pnts );
            for ( int j = 0 ; j < num_pnts ; j++ )
            {
                if ( fscanf( fp, "%f %f %f\n", &x, &y, &z ) != 3 )
                {
                    delete tMesh;
                    fclose( fp );
                    return 0;
                }
                crossVec[i][j] = vec3d( x, y, z );
            }
        }

        int iQuad = 0;
        //==== Convert CrossSections to Triangles ====//
        for ( int i = 1 ; i < ( int )crossVec.size() ; i++ )
            for ( int j = 1 ; j < ( int )crossVec[i].size() ; j++ )
            {
                tMesh->AddTri( crossVec[ i - 1 ][ j - 1 ], crossVec[ i ][ j - 1 ], crossVec[ i ][ j ], iQuad );

                tMesh->AddTri( crossVec[ i - 1 ][ j - 1 ], crossVec[ i ][ j ], crossVec[ i - 1 ][ j ], iQuad );
                iQuad++;
            }
    }
    fclose( fp );

    m_TMeshVec.push_back( tMesh );
    UpdateBBox();


    return 1;
}

int MeshGeom::ReadSTL( const char* file_name )
{
    FILE* file_id = fopen( file_name, "rb" );

    char str[256];
    float nx, ny, nz;
    float v0[3];
    float v1[3];
    float v2[3];
    TTri*  tPtr;
    TMesh*  tMesh = new TMesh();

    int binaryFlag = 0;

    if ( file_id )
    {
        //==== Binary When Any Byte Is NUL Or Above 127 ====//
        unsigned char buf[4096];
        size_t numRead = fread( buf, 1, sizeof( buf ), file_id );
        while ( numRead > 0 && !binaryFlag )
        {
            for ( size_t i = 0 ; i < numRead ; i++ )
            {
                if ( buf[i] == 0 || buf[i] > 127 )
                {
                    binaryFlag = 1;
                    break;
                }
            }
            numRead = fread( buf, 1, sizeof( buf ), file_id );
        }
        fclose( file_id );
    }

    file_id = fopen( file_name, "r" );

    if ( file_id )
    {
        if ( !binaryFlag )
        {
            while ( true )
            {
                char buf[256];

                if ( !fgets( buf, 255, file_id ) || feof( file_id ) )
                {
                    break;
                }
                sscanf( buf, "%s", str );

                if ( strcmp( str, "endsolid" ) == 0 )
                {
                    if ( !fgets( buf, 255, file_id ) || feof( file_id ) )
                    {
                        break;
                    }
                    sscanf( buf, "%s", str );
                }

                if ( strcmp( str, "solid" ) == 0 )
                {
                    if ( !fgets( buf, 255, file_id ) || feof( file_id ) )
                    {
                        break;
                    }
                }

                // facet normal
                sscanf( buf, "%*s %*s %f %f %f\n", &nx, &ny, &nz );

                if ( !fgets( buf, 255, file_id ) || feof( file_id ) ) // outer loop
                {
                    break;
                }

                if ( !fgets( buf, 255, file_id ) || feof( file_id ) )
                {
                    break;
                }
                sscanf( buf, "%*s %f %f %f\n", &v0[0], &v0[1], &v0[2] );

                if ( !fgets( buf, 255, file_id ) || feof( file_id ) )
                {
                    break;
                }
                sscanf( buf, "%*s %f %f %f\n", &v1[0], &v1[1], &v1[2] );

                if ( !fgets( buf, 255, file_id ) || feof( file_id ) )
                {
                    break;
                }
                sscanf( buf, "%*s %f %f %f\n", &v2[0], &v2[1], &v2[2] );

                if ( !fgets( buf, 255, file_id ) || feof( file_id ) ) // endloop
                {
                    break;
                }

                if ( !fgets( buf, 255, file_id ) || feof( file_id ) ) // endfacet
                {
                    break;
                }

                //==== Add Valid Facet ====//
                tPtr = new TTri( tMesh );
                tPtr->m_Norm = vec3d( nx, ny, nz );
                tMesh->m_TVec.push_back( tPtr );

                //==== Put Nodes Into Tri ====//
                tPtr->m_N0 = new TNode();
                tPtr->m_N1 = new TNode();
                tPtr->m_N2 = new TNode();
                tPtr->m_N0->m_Pnt = vec3d( v0[0], v0[1], v0[2] );
                tPtr->m_N1->m_Pnt = vec3d( v1[0], v1[1], v1[2] );
                tPtr->m_N2->m_Pnt = vec3d( v2[0], v2[1], v2[2] );
                tMesh->m_NVec.push_back( tPtr->m_N0 );
                tMesh->m_NVec.push_back( tPtr->m_N1 );
                tMesh->m_NVec.push_back( tPtr->m_N2 );
            }
        }
        else
        {
            fclose( file_id );
            file_id = fopen( file_name, "rb" );         // Reopen as Binary

            int attSize = BinSTLAttSize( file_id );
            if ( attSize == 2 )
            {
                ReadBinSTLBlock( file_id, tMesh, attSize );
            }
            else if ( attSize == 4 )
            {
                fseek( file_id, 0, SEEK_END );
                long long fileSize = ftell( file_id );
                fseek( file_id, 0, SEEK_SET );

                while ( ftell( file_id ) < fileSize )
                {
                    ReadBinSTLBlock( file_id, tMesh, attSize );
                }
            }
            else
            {
                MessageData errMsgData;
                errMsgData.m_String = "Error";
                errMsgData.m_IntVec.push_back( vsp::VSP_FILE_READ_FAILURE );
                errMsgData.m_StringVec.push_back( "Error:  Binary STL file '" + string( file_name ) + "' does not match its facet count." );
                MessageMgr::getInstance().SendAll( errMsgData );
            }
        }
        fclose( file_id );
    }


    if ( tMesh->m_TVec.size() == 0 )
    {
        delete tMesh;
        return 0;
    }

    m_TMeshVec.push_back( tMesh );
    UpdateBBox();

    return 1;

}

// Attribute size of a binary STL file, 0 when its size fits no layout below.  The file is left at its start.
// 2: one header and count, then 50 byte facets, 84 + 50 n bytes.
// 4: a sequence of header, count and 52 byte facet blocks that ends at the end of the file.
int MeshGeom::BinSTLAttSize( FILE* file_id )
{
    fseek( file_id, 0, SEEK_END );
    long long fileSize = ftell( file_id );

    int attSize = 0;
    if ( fileSize >= 84 )
    {
        fseek( file_id, 80, SEEK_SET );
        long long numFacet = ( unsigned int ) ReadBinInt( file_id );

        if ( fileSize == 84 + 50 * numFacet )
        {
            attSize = 2;
        }
        else
        {
            long long blockStart = 0;
            while ( blockStart + 84 <= fileSize )
            {
                fseek( file_id, blockStart + 80, SEEK_SET );
                numFacet = ( unsigned int ) ReadBinInt( file_id );
                blockStart += 84 + 52 * numFacet;
            }

            if ( blockStart == fileSize )
            {
                attSize = 4;
            }
        }
    }

    fseek( file_id, 0, SEEK_SET );
    return attSize;
}

//==== Read One Binary STL Header With Its Facets ====//
void MeshGeom::ReadBinSTLBlock( FILE* file_id, TMesh* tMesh, int attSize )
{
    char str[256];
    float nx, ny, nz;
    float v0[3];
    float v1[3];
    float v2[3];
    TTri*  tPtr;

    //==== Header ====//
    if ( fread( str, sizeof( char ), 80, file_id ) != 80 )
    {
        return;
    }

    int numFacet = ReadBinInt( file_id );

    for ( int i = 0 ; i < numFacet ; i++ )
    {
        nx = ReadBinFloat( file_id );
        ny = ReadBinFloat( file_id );
        nz = ReadBinFloat( file_id );

        v0[0] = ReadBinFloat( file_id );
        v0[1] = ReadBinFloat( file_id );
        v0[2] = ReadBinFloat( file_id );
        v1[0] = ReadBinFloat( file_id );
        v1[1] = ReadBinFloat( file_id );
        v1[2] = ReadBinFloat( file_id );
        v2[0] = ReadBinFloat( file_id );
        v2[1] = ReadBinFloat( file_id );
        v2[2] = ReadBinFloat( file_id );

        //==== Attribute ====//
        for ( int j = 0 ; j < attSize ; j++ )
        {
            fgetc( file_id );
        }

        //==== Add Valid Facet ====//
        tPtr = new TTri( tMesh );
        tPtr->m_Norm = vec3d( nx, ny, nz );
        tMesh->m_TVec.push_back( tPtr );

        //==== Put Nodes Into Tri ====//
        tPtr->m_N0 = new TNode();
        tPtr->m_N1 = new TNode();
        tPtr->m_N2 = new TNode();
        tPtr->m_N0->m_Pnt = vec3d( v0[0], v0[1], v0[2] );
        tPtr->m_N1->m_Pnt = vec3d( v1[0], v1[1], v1[2] );
        tPtr->m_N2->m_Pnt = vec3d( v2[0], v2[1], v2[2] );
        tMesh->m_NVec.push_back( tPtr->m_N0 );
        tMesh->m_NVec.push_back( tPtr->m_N1 );
        tMesh->m_NVec.push_back( tPtr->m_N2 );
    }
}

//==== Write Fuse File ====//
float MeshGeom::ReadBinFloat( FILE* fptr )
{
    float fval = 0x00;
    if ( fread( &fval, 4, 1, fptr ) != 1 )
    {
        return 0;
    }

    if ( m_BigEndianFlag )
    {
        char swap[4];
        unsigned char *cptr = ( unsigned char * )&fval;
        swap[0] = cptr[3];
        swap[1] = cptr[2];
        swap[2] = cptr[1];

        cptr[3] = cptr[0];
        cptr[2] = swap[2];
        cptr[1] = swap[1];
        cptr[0] = swap[0];
    }
    return fval;
}

int MeshGeom::ReadBinInt( FILE* fptr )
{
    int ival = 0x00;
    if ( fread( &ival, 4, 1, fptr ) != 1 )
    {
        return 0;
    }

    if ( m_BigEndianFlag )
    {
        char swap[4];
        unsigned char *cptr = ( unsigned char * )&ival;
        swap[0] = cptr[3];
        swap[1] = cptr[2];
        swap[2] = cptr[1];

        cptr[3] = cptr[0];
        cptr[2] = swap[2];
        cptr[1] = swap[1];
        cptr[0] = swap[0];
    }
    return ival;
}

//==== Write STL File ====//
void TMeshRole::WriteTMeshStl( FILE* file_id ) const
{
    const vector< TMesh* > &tmesh_vec = GetTMeshVecInSelf();
    Matrix4d mat = GetTMeshTransMat();

    // The matrix may carry a flip, which reverses the winding.
    bool flipnormal = GetRoleShapeFlipNormal();

    for ( int m = 0; m < ( int )tmesh_vec.size(); m++ )
    {
        tmesh_vec[m]->WriteSTLTris( file_id, mat, flipnormal );
    }
}

void MeshGeom::WriteStl( FILE* file_id )
{
    int m;

    if ( m_ViewMeshFlag() )
    {
        WriteTMeshStl( file_id );
    }

    if ( m_ViewSliceFlag() )
    {
        for (m = 0; m < (int) m_SliceVec.size(); m++)
        {
            m_SliceVec[m]->WriteSTLTris( file_id, GetTotalTransMat(), GetFlipReversesNormal() );
        }
    }
}


int MeshGeom::ReadNascart( const char* file_name )
{
    int i;
    FILE* file_id = fopen( file_name, "r" );

    if ( !file_id )
    {
        return 0;
    }

    TMesh*  tMesh = new TMesh();

    //==== Read Number Tris and Nodes ====//
    float x, y, z;
    int n0, n1, n2;
    float col;
    int num_tris, num_nodes;

    if ( fscanf( file_id, "%d", &num_nodes ) != 1 || fscanf( file_id, "%d", &num_tris  ) != 1 )
    {
        delete tMesh;
        fclose( file_id );
        return 0;
    }

    vec3d p;
    vector< vec3d > pVec;
    for ( i = 0 ; i < num_nodes ; i++ )
    {
        if ( fscanf( file_id, "%f %f %f", &x, &y, &z ) != 3 )
        {
            delete tMesh;
            fclose( file_id );
            return 0;
        }
        p.set_xyz( x, -z, y );
        pVec.push_back( p );
    }

    for ( i = 0 ; i < num_tris ; i++ )
    {
        if ( fscanf( file_id, "%d %d %d %f", &n0, &n2, &n1, &col ) != 4 )
        {
            delete tMesh;
            fclose( file_id );
            return 0;
        }

        //==== Compute Normal ====//
        vec3d p10 = pVec[n1 - 1] - pVec[n0 - 1];
        vec3d p20 = pVec[n2 - 1] - pVec[n0 - 1];
        vec3d norm = cross( p10, p20 );
        norm.normalize();

        //==== Add Valid Facet ====//
        tMesh->AddTri( pVec[ n0 - 1 ], pVec[ n1 - 1 ], pVec[ n2 - 1 ], norm, -1 );
    }

    fclose( file_id );

    if ( tMesh->m_TVec.size() == 0 )
    {
        delete tMesh;
        return 0;
    }

    m_TMeshVec.push_back( tMesh );

    UpdateBBox();


    return 1;

}

//==== Read Tri File ====//
// A CART3D triangulation, unformatted.  Four records: the two counts, the coordinates
// interleaved, the connectivity, and a component tag per triangle.  A file may stop
// after the connectivity, in which case there are no tags.
//
// The coordinates are single precision by convention, but the record's own length says
// so for certain, and a file written double is read just as well.
static bool ReadCart3DTriUnformatted( const char* file_name, vector< vec3d > &pnt_vec,
                                      vector< int > &conn_vec, vector< int > &tag_vec )
{
    UnformattedIn fp;

    if ( !fp.Open( file_name ) )
    {
        return false;
    }

    if ( !fp.BeginRecord() || fp.GetRecordBytes() != 2 * ( long )sizeof( int ) )
    {
        return false;
    }

    int num_nodes = 0;
    int num_tris = 0;

    fp.Read( num_nodes );
    fp.Read( num_tris );

    if ( !fp.EndRecord() || num_nodes < 3 || num_tris < 1 )
    {
        return false;
    }

    if ( !fp.DetectPrecision( 3 * ( long )num_nodes ) )
    {
        return false;
    }

    if ( !fp.BeginRecord() )
    {
        return false;
    }

    pnt_vec.resize( num_nodes );
    for ( int i = 0; i < num_nodes; i++ )
    {
        double x, y, z;
        fp.Read( x );
        fp.Read( y );
        fp.Read( z );
        pnt_vec[i].set_xyz( x, y, z );
    }

    if ( !fp.EndRecord() )
    {
        return false;
    }

    if ( !fp.BeginRecord() || fp.GetRecordBytes() != 3 * ( long )num_tris * ( long )sizeof( int ) )
    {
        return false;
    }

    conn_vec.resize( 3 * num_tris );
    fp.Read( conn_vec );

    if ( !fp.EndRecord() || !fp.IsGood() )
    {
        return false;
    }

    // Tags are optional.  The file may simply end after the connectivity, and running
    // into that while looking is not a fault in the file -- the geometry is already
    // complete, so the read has succeeded either way.
    if ( fp.BeginRecord() )
    {
        if ( fp.GetRecordBytes() == ( long )num_tris * ( long )sizeof( int ) )
        {
            tag_vec.resize( num_tris );
            fp.Read( tag_vec );

            if ( !fp.EndRecord() )
            {
                tag_vec.clear();
            }
        }
        else
        {
            fp.EndRecord();
        }
    }

    return true;
}

// The same file as text.
static bool ReadCart3DTriFormatted( const char* file_name, vector< vec3d > &pnt_vec,
                                    vector< int > &conn_vec, vector< int > &tag_vec )
{
    FILE* file_id = fopen( file_name, "r" );

    if ( !file_id )
    {
        return false;
    }

    unsigned int num_nodes = 0;
    unsigned int num_tris = 0;

    if ( fscanf( file_id, "%u", &num_nodes ) != 1 ||
         fscanf( file_id, "%u", &num_tris ) != 1 ||
         num_nodes < 3 || num_tris < 1 )
    {
        fclose( file_id );
        return false;
    }

    pnt_vec.resize( num_nodes );
    for ( unsigned int i = 0; i < num_nodes; i++ )
    {
        float x, y, z;
        if ( fscanf( file_id, "%f %f %f", &x, &y, &z ) != 3 )
        {
            fclose( file_id );
            return false;
        }
        pnt_vec[i].set_xyz( x, y, z );
    }

    conn_vec.resize( 3 * num_tris );
    for ( unsigned int i = 0; i < num_tris; i++ )
    {
        if ( fscanf( file_id, "%d %d %d", &conn_vec[3 * i], &conn_vec[3 * i + 1], &conn_vec[3 * i + 2] ) != 3 )
        {
            fclose( file_id );
            return false;
        }
    }

    // Tags are optional.
    tag_vec.resize( num_tris );
    for ( unsigned int i = 0; i < num_tris; i++ )
    {
        if ( fscanf( file_id, "%d", &tag_vec[i] ) != 1 )
        {
            tag_vec.clear();
            break;
        }
    }

    fclose( file_id );
    return true;
}

// A part of table for each tag the file gave tm's triangles, in the order of the tags, named
// as the .tkey file tkey_name names it, when there is one.  The triangles are given their parts.
static void TagTableFromFileTags( TMesh* tm, const string & tkey_name, MeshTagTable &table )
{
    table.Clear();

    std::set< int > file_tags;
    for ( int t = 0; t < ( int )tm->m_TVec.size(); t++ )
    {
        if ( !tm->m_TVec[t]->m_Tags.empty() )
        {
            file_tags.insert( tm->m_TVec[t]->m_Tags[0] );
        }
    }

    if ( file_tags.empty() )
    {
        return;
    }

    map< int, string > names;
    MeshTagTable::ReadTKeyFile( tkey_name, names );

    map< int, int > part_of;
    for ( std::set< int >::const_iterator it = file_tags.begin(); it != file_tags.end(); ++it )
    {
        MeshTagPart p;
        p.m_Kind = MeshTagPart::IMPORTED;
        p.m_SurfNum = *it;

        map< int, string >::const_iterator nit = names.find( *it );
        if ( nit != names.end() )
        {
            p.m_GeomName = nit->second;
        }
        else
        {
            p.m_GeomName = "Tag" + std::to_string( *it );
        }

        part_of[ *it ] = table.AddPart( p );
    }

    for ( int t = 0; t < ( int )tm->m_TVec.size(); t++ )
    {
        vector< int > &tags = tm->m_TVec[t]->m_Tags;
        if ( !tags.empty() )
        {
            tags = vector< int > { part_of[ tags[0] ] };
            table.AddCombo( tags );
        }
    }

    table.BuildSingleTagMap();
}

int MeshGeom::ReadTriFile( const char * file_name )
{
    vector< vec3d > pnt_vec;
    vector< int > conn_vec;
    vector< int > tag_vec;

    // A file says nothing about which form it is in, so try it as unformatted -- where a
    // wrong guess shows up straight away, in record markers that do not describe the
    // counts they bracket -- and read it as text if that does not hold up.
    if ( !ReadCart3DTriUnformatted( file_name, pnt_vec, conn_vec, tag_vec ) )
    {
        pnt_vec.clear();
        conn_vec.clear();
        tag_vec.clear();

        if ( !ReadCart3DTriFormatted( file_name, pnt_vec, conn_vec, tag_vec ) )
        {
            return 0;
        }
    }

    int num_tris = conn_vec.size() / 3;

    // The file's tags are its components, and they stay tags: one mesh, with every triangle
    // carrying the tag it came in with.  That is what tells the parts apart on screen, where
    // a mesh split up by component would only have shown one colour.  The mesh's tag table
    // names them, below.
    TMesh* tMesh = new TMesh();
    tMesh->m_NameStr = GetName();

    int ntri_added = 0;

    for ( int i = 0; i < num_tris; i++ )
    {
        int n0 = conn_vec[3 * i] - 1;
        int n1 = conn_vec[3 * i + 1] - 1;
        int n2 = conn_vec[3 * i + 2] - 1;

        if ( n0 < 0 || n1 < 0 || n2 < 0 ||
             n0 >= ( int )pnt_vec.size() || n1 >= ( int )pnt_vec.size() || n2 >= ( int )pnt_vec.size() )
        {
            continue;
        }

        //==== Compute Normal ====//
        vec3d p10 = pnt_vec[n1] - pnt_vec[n0];
        vec3d p20 = pnt_vec[n2] - pnt_vec[n0];
        vec3d norm = cross( p10, p20 );
        norm.normalize();

        //==== Add Valid Facet ====//
        if ( !tMesh->AddTri( pnt_vec[n0], pnt_vec[n1], pnt_vec[n2], norm, -1 ) )
        {
            continue;
        }
        ntri_added++;

        if ( i < ( int )tag_vec.size() )
        {
            tMesh->m_TVec.back()->m_Tags.push_back( tag_vec[i] );
        }
    }

    if ( ntri_added == 0 )
    {
        delete tMesh;
        return 0;
    }

    m_TMeshVec.push_back( tMesh );

    TagTableFromFileTags( tMesh, GetBasename( file_name ) + ".tkey", m_TagTable );

    UpdateBBox();

    return 1;
}


void MeshGeom::WritePovRay( FILE* fid, int comp_num )
{
    // Make Sure FlattenTMeshVec has been called first
    string name = GetName();
    StringUtil::change_space_to_underscore( name );
    Matrix4d transMat = GetTotalTransMat();
    bool flipnormal = GetFlipReversesNormal();

    fprintf( fid, "#declare %s_%d = mesh { \n", name.c_str(), comp_num );

    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        for ( int j = 0 ; j < ( int )m_TMeshVec[i]->m_TVec.size() ; j++ )
        {
            vec3d v0, v1, v2, n, d21;

            TTri* tri = m_TMeshVec[i]->m_TVec[j];

            v0 = transMat.xform( tri->m_N0->m_Pnt );
            v1 = transMat.xform( tri->m_N1->m_Pnt );
            v2 = transMat.xform( tri->m_N2->m_Pnt );
            if ( flipnormal )
            {
                std::swap( v1, v2 );
            }
            d21 = v2 - v1;

            if ( d21.mag() > 0.000001 )
            {
                n = cross( d21, v0 - v1 );
                fprintf( fid, "smooth_triangle { \n" );
                WritePovRayTri( fid, v0, n );
                WritePovRayTri( fid, v1, n );
                WritePovRayTri( fid, v2, n, false );
            }
        }
    }

    fprintf( fid, " }\n" );
}

void MeshGeom::WriteX3D( xmlNodePtr node )
{
    xmlNodePtr set_node = xmlNewChild( node, nullptr, BAD_CAST "IndexedFaceSet", nullptr );
    xmlSetProp( set_node, BAD_CAST "solid", BAD_CAST "true" );
    xmlSetProp( set_node, BAD_CAST "creaseAngle", BAD_CAST "0.5"  );
    Matrix4d transMat = GetTotalTransMat();
    bool flipnormal = GetFlipReversesNormal();

    string indstr, crdstr;
    int offset = 0;
    char numstr[255];

    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        for ( int j = 0 ; j < ( int )m_TMeshVec[i]->m_TVec.size() ; j++ )
        {
            vec3d v0, v1, v2, d21;

            TTri* tri = m_TMeshVec[i]->m_TVec[j];

            v0 = transMat.xform( tri->m_N0->m_Pnt );
            v1 = transMat.xform( tri->m_N1->m_Pnt );
            v2 = transMat.xform( tri->m_N2->m_Pnt );
            if ( flipnormal )
            {
                std::swap( v1, v2 );
            }
            d21 = v2 - v1;

            if ( d21.mag() > 0.000001 )
            {
                snprintf( numstr, sizeof( numstr ), "%lf %lf %lf %lf %lf %lf %lf %lf %lf ", v0.x(), v0.y(), v0.z(),
                         v1.x(), v1.y(), v1.z(), v2.x(), v2.y(), v2.z() );
                crdstr += numstr;
                snprintf( numstr, sizeof( numstr ), "%d %d %d -1 ", offset, offset + 1, offset + 2 );
                offset += 3;
                indstr += numstr;
            }
        }
    }

    xmlSetProp( set_node, BAD_CAST "coordIndex", BAD_CAST indstr.c_str() );

    xmlNodePtr coord_node = xmlNewChild( set_node, nullptr, BAD_CAST "Coordinate", BAD_CAST " " );
    xmlSetProp( coord_node, BAD_CAST "point", BAD_CAST crdstr.c_str() );
}

void MeshGeom::UpdateBBox()
{
    BndBox new_box;
    ::UpdateBBox( new_box, m_TMeshVec, GetTotalTransMat() );

    if ( new_box != m_BBox )
    {
        m_BbXLen = new_box.GetMax( 0 ) - new_box.GetMin( 0 );
        m_BbYLen = new_box.GetMax( 1 ) - new_box.GetMin( 1 );
        m_BbZLen = new_box.GetMax( 2 ) - new_box.GetMin( 2 );

        m_BbXMin = new_box.GetMin( 0 );
        m_BbYMin = new_box.GetMin( 1 );
        m_BbZMin = new_box.GetMin( 2 );

        m_BBox = new_box;
        m_ScaleIndependentBBox = m_BBox;
    }
}

void MeshGeom::UpdateTagMap()
{
    set < vector < int > > combos;

    for ( int m = 0 ; m < ( int )m_TMeshVec.size() ; m++ )
    {
        for ( int t = 0 ; t < ( int )m_TMeshVec[m]->m_TVec.size() ; t++ )
        {
            combos.insert( m_TMeshVec[m]->m_TVec[t]->m_Tags );
        }
    }

    // The value is the index of the DrawObj that draws the combination, so the tags a mesh
    // holds are all that decides how many there are and which is which.  Untagged triangles
    // share the empty combination and land in one of their own.
    m_SingleTagMap.clear();

    int cnt = 0;
    set < vector < int > >::iterator it;
    for ( it = combos.begin() ; it != combos.end() ; ++it )
    {
        m_SingleTagMap[ *it ] = cnt;
        cnt++;
    }
}


//==== TMeshRole: shared by MeshGeom and a Clone of one ====//

vector< TMesh* > TMeshRole::BuildTMeshVec( const Geom* geom_ptr ) const
{
    const vector< TMesh* > &tmesh_vec = GetTMeshVecInSelf();

    // Placed as it is copied, so a flip gets the winding right in one pass.
    Matrix4d mat = GetTMeshTransMat();
    bool flipnormal = GetRoleShapeFlipNormal();

    vector< TMesh* > ret_tmesh_vec;
    ret_tmesh_vec.resize( tmesh_vec.size() );
    for ( int i = 0 ; i < ( int )tmesh_vec.size() ; i++ )
    {
        ret_tmesh_vec[i] = new TMesh();
        ret_tmesh_vec[i]->copyPlaced( tmesh_vec[i], mat, flipnormal );
        ret_tmesh_vec[i]->LoadGeomAttributes( geom_ptr );
    }

    return ret_tmesh_vec;
}

void TMeshRole::SetTagDrawObjColors( vector< DrawObj > &draw_obj_vec, int startcolor )
{
    for ( int i = 0 ; i < ( int )draw_obj_vec.size() ; i++ )
    {
        vec3d rgb = DrawObj::TagColor( startcolor + i );
        draw_obj_vec[i].SetTagMaterial( rgb );
        draw_obj_vec[i].m_LineColor = rgb;
    }
}

void TMeshRole::SetTriDrawObjTypes( vector< DrawObj > &draw_obj_vec, int drawtype )
{
    for ( int i = 0 ; i < ( int )draw_obj_vec.size() ; i++ )
    {
        switch ( drawtype )
        {
        case vsp::DRAW_TYPE::GEOM_DRAW_WIRE:
            draw_obj_vec[i].m_Type = DrawObj::VSP_WIRE_TRIS;
            break;

        case vsp::DRAW_TYPE::GEOM_DRAW_HIDDEN:
            draw_obj_vec[i].m_Type = DrawObj::VSP_WIRE_HIDDEN_TRIS;
            break;

        case vsp::DRAW_TYPE::GEOM_DRAW_SHADE:
            draw_obj_vec[i].m_Type = DrawObj::VSP_SHADED_TRIS;
            break;

        case vsp::DRAW_TYPE::GEOM_DRAW_NONE:
            draw_obj_vec[i].m_Type = DrawObj::VSP_SHADED_TRIS;
            draw_obj_vec[i].m_Visible = false;
            break;

        // Triangles carry no texture coordinates, so these are shaded instead.
        case vsp::DRAW_TYPE::GEOM_DRAW_TEXTURE:
            draw_obj_vec[i].m_Type = DrawObj::VSP_SHADED_TRIS;
            break;
        }
    }
}

void TMeshRole::BuildTMeshBndBox( BndBox &bbox ) const
{
    bbox.Reset();

    const vector< TMesh* > &tmesh_vec = GetTMeshVecInSelf();
    Matrix4d trans = GetTMeshTransMat();

    for ( int i = 0 ; i < ( int )tmesh_vec.size() ; i++ )
    {
        tmesh_vec[i]->UpdateBBox( bbox, trans );
    }
}

void TMeshRole::BuildTMeshDrawObjs( const vector< TMesh* > &tmesh_vec, bool bytag,
                                    vector< DrawObj > &draw_obj_vec ) const
{
    Matrix4d trans = GetTMeshTransMat();

    // Normals turn but do not move, so the translation is taken back off.
    vec3d zeroV = trans.xform( vec3d( 0.0, 0.0, 0.0 ) );

    if ( !bytag )
    {
        draw_obj_vec.resize( tmesh_vec.size(), DrawObj() );

        for ( int m = 0 ; m < ( int )tmesh_vec.size() ; m++ )
        {
            int num_tris = tmesh_vec[m]->m_TVec.size();
            vector< TTri* > &tris = tmesh_vec[m]->m_TVec;

            draw_obj_vec[m].m_PntVec.resize( num_tris * 3 );
            draw_obj_vec[m].m_NormVec.resize( num_tris * 3 );

            int pi = 0;
            for ( int t = 0 ; t < num_tris ; t++ )
            {
                draw_obj_vec[m].m_PntVec[pi]     = trans.xform( tris[t]->m_N0->m_Pnt );
                draw_obj_vec[m].m_PntVec[pi + 1] = trans.xform( tris[t]->m_N1->m_Pnt );
                draw_obj_vec[m].m_PntVec[pi + 2] = trans.xform( tris[t]->m_N2->m_Pnt );

                vec3d norm = trans.xform( tris[t]->m_Norm ) - zeroV;
                norm.normalize();
                draw_obj_vec[m].m_NormVec[pi]     = norm;
                draw_obj_vec[m].m_NormVec[pi + 1] = norm;
                draw_obj_vec[m].m_NormVec[pi + 2] = norm;

                pi += 3;
            }
        }
    }
    else
    {
        // One draw object per tag combination, so each subsurface is coloured separately.  The map
        // is the mesh owner's, not SubSurfaceMgr's global one, which the last meshing run rebuilds.
        const map< vector< int >, int > &tagMap = GetTMeshSingleTagMap();
        map< vector< int >, int >::const_iterator mit;

        draw_obj_vec.resize( tagMap.size() );
        for ( int i = 0; i < ( int )draw_obj_vec.size(); i++ )
        {
            draw_obj_vec[i].m_PntVec.clear();
            draw_obj_vec[i].m_NormVec.clear();
        }

        for ( int m = 0 ; m < ( int )tmesh_vec.size() ; m++ )
        {
            int num_tris = tmesh_vec[m]->m_TVec.size();
            vector< TTri* > &tris = tmesh_vec[m]->m_TVec;

            for ( int t = 0 ; t < num_tris ; t++ )
            {
                mit = tagMap.find( tris[t]->m_Tags );
                if ( mit == tagMap.end() || mit->second < 0 || mit->second >= ( int )draw_obj_vec.size() )
                {
                    continue;
                }
                DrawObj* d_obj = &draw_obj_vec[ mit->second ];

                d_obj->m_PntVec.push_back( trans.xform( tris[t]->m_N0->m_Pnt ) );
                d_obj->m_PntVec.push_back( trans.xform( tris[t]->m_N1->m_Pnt ) );
                d_obj->m_PntVec.push_back( trans.xform( tris[t]->m_N2->m_Pnt ) );

                vec3d norm = trans.xform( tris[t]->m_Norm ) - zeroV;
                norm.normalize();
                d_obj->m_NormVec.push_back( norm );
                d_obj->m_NormVec.push_back( norm );
                d_obj->m_NormVec.push_back( norm );
            }
        }
    }

    for ( int i = 0 ; i < ( int )draw_obj_vec.size(); i++ )
    {
        draw_obj_vec[i].m_GeomChanged = true;
    }
}

void MeshGeom::UpdateDrawObj()
{
    // Add in SubSurfaces to TMeshVec if m_DrawSubSurfs is true
    unsigned int num_meshes = m_TMeshVec.size();

    // Update Draw type based on if the disp subsurface is true
    if ( m_GuiDraw.GetDispSubSurfFlag() )
    {
        m_DrawType = MeshGeom::DRAW_TAGS;
    }
    else
    {
        m_DrawType = MeshGeom::DRAW_XYZ;
    }

    if ( m_DrawSubSurfs() )
    {
        m_TMeshVec.insert( m_TMeshVec.end(), m_SubSurfVec.begin(), m_SubSurfVec.end() );
    }

    // After the sub-surface meshes are in, so their tags get DrawObjs of their own.
    UpdateTagMap();
    unsigned int num_uniq_tags = m_SingleTagMap.size();

    // Mesh Should Be Flat Before Calling this Method
    int add_ind = 0;

    if ( m_DrawType() == MeshGeom::DRAW_XYZ || m_DrawType() == MeshGeom::DRAW_UV )
    {
        m_WireShadeDrawObj_vec.resize( m_TMeshVec.size(), DrawObj() );
    }
    else if ( m_DrawType() == MeshGeom::DRAW_BOTH )
    {
        m_WireShadeDrawObj_vec.resize( 2 * m_TMeshVec.size(), DrawObj() );
        add_ind = m_TMeshVec.size();
    }
    else if ( m_DrawType() == MeshGeom::DRAW_TAGS )
    {
        // Clear the point/normal vectors in place rather than assigning fresh DrawObjs --
        // this keeps their heap allocations for reuse by the push_back fill below.
        m_WireShadeDrawObj_vec.resize( num_uniq_tags );
        for ( int i = 0; i < num_uniq_tags; i++ )
        {
            m_WireShadeDrawObj_vec[i].m_PntVec.clear();
            m_WireShadeDrawObj_vec[i].m_NormVec.clear();
        }
    }
    else
    {
        m_WireShadeDrawObj_vec.resize( 0, DrawObj() );
        return;
    }


    // Turned by the transform that places the points, then normalised.
    Matrix4d trans = GetTotalTransMat();
    vec3d zeroV = trans.xform( vec3d( 0.0, 0.0, 0.0 ) );

    if ( m_ViewMeshFlag.Get() )
    {
        if ( m_DrawType() & MeshGeom::DRAW_XYZ )
        {
            for ( int m = 0 ; m < ( int )m_TMeshVec.size() ; m++ )
            {
                unsigned int num_tris = m_TMeshVec[m]->m_TVec.size();
                unsigned int pi = 0;
                vector<TTri*>& tris = m_TMeshVec[m]->m_TVec;
                m_WireShadeDrawObj_vec[m].m_PntVec.resize( num_tris * 3 );
                m_WireShadeDrawObj_vec[m].m_NormVec.resize( num_tris * 3 );
                for ( int t = 0 ; t < ( int ) num_tris ; t++ )
                {
                    m_WireShadeDrawObj_vec[m].m_PntVec[pi] = trans.xform( tris[t]->m_N0->m_Pnt );
                    m_WireShadeDrawObj_vec[m].m_PntVec[pi + 1] = trans.xform( tris[t]->m_N1->m_Pnt );
                    m_WireShadeDrawObj_vec[m].m_PntVec[pi + 2] = trans.xform( tris[t]->m_N2->m_Pnt );
                    vec3d norm =  trans.xform( tris[t]->m_Norm ) - zeroV;
                    norm.normalize();
                    m_WireShadeDrawObj_vec[m].m_NormVec[pi] = norm;
                    m_WireShadeDrawObj_vec[m].m_NormVec[pi + 1] = norm;
                    m_WireShadeDrawObj_vec[m].m_NormVec[pi + 2] = norm;
                    pi += 3;
                }
            }
        }

        if ( m_DrawType() & MeshGeom::DRAW_UV )
        {
            for ( int m = 0 ; m < ( int )m_TMeshVec.size() ; m++ )
            {
                m_TMeshVec[m]->MakeNodePntUW();
                int num_tris = m_TMeshVec[m]->m_TVec.size();
                int pi = 0;
                vector<TTri*>& tris = m_TMeshVec[m]->m_TVec;
                m_WireShadeDrawObj_vec[m + add_ind].m_PntVec.resize( num_tris * 3 );
                m_WireShadeDrawObj_vec[m + add_ind].m_NormVec.resize( num_tris * 3 );
                for ( int t = 0 ; t < ( int ) num_tris ; t++ )
                {
                    m_WireShadeDrawObj_vec[m + add_ind].m_PntVec[pi] = trans.xform( tris[t]->m_N0->m_Pnt );
                    m_WireShadeDrawObj_vec[m + add_ind].m_PntVec[pi + 1] = trans.xform( tris[t]->m_N1->m_Pnt );
                    m_WireShadeDrawObj_vec[m + add_ind].m_PntVec[pi + 2] = trans.xform( tris[t]->m_N2->m_Pnt );
                    vec3d norm =  trans.xform( tris[t]->m_Norm ) - zeroV;
                    norm.normalize();
                    m_WireShadeDrawObj_vec[m + add_ind].m_NormVec[pi] = norm;
                    m_WireShadeDrawObj_vec[m + add_ind].m_NormVec[pi + 1] = norm;
                    m_WireShadeDrawObj_vec[m + add_ind].m_NormVec[pi + 2] = norm;
                    pi += 3;
                }
                m_TMeshVec[m]->MakeNodePntXYZ();
            }
        }

        if ( m_DrawType() == MeshGeom::DRAW_TAGS && ! m_DrawSubSurfs() )
        {
            map< std::vector<int>, int >::const_iterator mit;

            for ( int m = 0 ; m < ( int )m_TMeshVec.size() ; m++ )
            {
                int num_tris = m_TMeshVec[m]->m_TVec.size();
                vector<TTri*>& tris = m_TMeshVec[m]->m_TVec;
                for ( int t = 0 ; t < ( int ) num_tris ; t++ )
                {
                    mit = m_SingleTagMap.find( tris[t]->m_Tags );
                    if ( mit == m_SingleTagMap.end() )
                    {
                        continue;
                    }

                    DrawObj* d_obj = &m_WireShadeDrawObj_vec[ mit->second ];
                    d_obj->m_PntVec.push_back( trans.xform( tris[t]->m_N0->m_Pnt ) );
                    d_obj->m_PntVec.push_back( trans.xform( tris[t]->m_N1->m_Pnt ) );
                    d_obj->m_PntVec.push_back( trans.xform( tris[t]->m_N2->m_Pnt ) );
                    vec3d norm =  trans.xform( tris[t]->m_Norm ) - zeroV;
                    norm.normalize();
                    d_obj->m_NormVec.push_back( norm );
                    d_obj->m_NormVec.push_back( norm );
                    d_obj->m_NormVec.push_back( norm );
                }
            }
        }
    }

    // Remove subsurfaces From TMeshVec
    if ( m_DrawSubSurfs() )
    {
        m_TMeshVec.erase( m_TMeshVec.begin() + num_meshes, m_TMeshVec.end() );
    }

    //==== Bounding Box ====//
    m_HighlightDrawObj.m_PntVec = m_BBox.GetBBoxDrawLines();
    m_HighlightDrawObj.m_GeomChanged = true;

    if ( m_ViewSliceFlag.Get() )
    {
        //==== Draw Slices ====//
        for ( int i = 0 ; i < ( int )m_SliceVec.size(); i++ )
        {
            int draw_ind = m_WireShadeDrawObj_vec.size();
            m_WireShadeDrawObj_vec.push_back( DrawObj() );
            int num_tris = m_SliceVec[i]->m_TVec.size();
            int pi = 0;
            vector<TTri*>& tris = m_SliceVec[i]->m_TVec;
            m_WireShadeDrawObj_vec[draw_ind].m_PntVec.resize( num_tris * 3 );
            m_WireShadeDrawObj_vec[draw_ind].m_NormVec.resize( num_tris * 3 );
            for ( int t = 0 ; t < ( int ) num_tris ; t++ )
            {
                m_WireShadeDrawObj_vec[draw_ind].m_PntVec[pi] = trans.xform( tris[t]->m_N0->m_Pnt );
                m_WireShadeDrawObj_vec[draw_ind].m_PntVec[pi + 1] = trans.xform( tris[t]->m_N1->m_Pnt );
                m_WireShadeDrawObj_vec[draw_ind].m_PntVec[pi + 2] = trans.xform( tris[t]->m_N2->m_Pnt );
                vec3d norm =  trans.xform( tris[t]->m_Norm ) - zeroV;
                norm.normalize();
                m_WireShadeDrawObj_vec[draw_ind].m_NormVec[pi] = norm;
                m_WireShadeDrawObj_vec[draw_ind].m_NormVec[pi + 1] = norm;
                m_WireShadeDrawObj_vec[draw_ind].m_NormVec[pi + 2] = norm;
                pi += 3;
            }
        }
    }

    // Flag the DrawObjects as changed
    for ( int i = 0 ; i < ( int )m_WireShadeDrawObj_vec.size(); i++ )
    {
        m_WireShadeDrawObj_vec[i].m_GeomChanged = true;
    }


    m_FeatureDrawObj_vec.resize( m_PolyVec.size() );
    for ( int i = 0; i < m_PolyVec.size(); i++ )
    {
        vec3d rgb = DrawObj::TagColor( m_StartColorDegree() + i );

        m_FeatureDrawObj_vec[i].m_Type = DrawObj::VSP_LINE_STRIP;
        m_FeatureDrawObj_vec[i].m_LineWidth = 5;
        m_FeatureDrawObj_vec[i].m_LineColor = rgb;
        m_FeatureDrawObj_vec[i].m_Screen = DrawObj::VSP_MAIN_SCREEN;

        char str[255];
        snprintf( str, sizeof( str ),  "_%d", i );
        m_FeatureDrawObj_vec[i].m_GeomID = m_ID + "Feature_" + str;

        m_FeatureDrawObj_vec[i].m_GeomChanged = true;

        m_FeatureDrawObj_vec[i].m_PntVec.resize( m_PolyVec[i].size() );
        for ( int j = 0; j < m_PolyVec[i].size(); j++ )
        {
            m_FeatureDrawObj_vec[i].m_PntVec[j] = trans.xform( m_PolyVec[i][j] );
        }
    }
}

void MeshGeom::LoadDrawObjs( vector< DrawObj* > & draw_obj_vec )
{
    Geom::LoadDrawObjs( draw_obj_vec );
    if ( m_DrawType() == MeshGeom::DRAW_TAGS && m_GuiDraw.GetDispSubSurfFlag() )
    {
        SetTagDrawObjColors( m_WireShadeDrawObj_vec, m_StartColorDegree() );
    }

    SetTriDrawObjTypes( m_WireShadeDrawObj_vec, m_GuiDraw.GetDrawType() );
}

//==== Create And Load Tris into Results Data Structures ====//
void MeshGeom::CreateGeomResults( Results* res )
{
    int restype = -1;
    if ( m_TMeshVec.size() && m_SliceVec.size() )
    {
        restype = vsp::MESH_INDEX_AND_SLICE_TRI;
    }
    else if ( m_TMeshVec.size() )
    {
        restype = vsp::MESH_INDEXED_TRI;
    }
    else if ( m_SliceVec.size() )
    {
        restype = vsp::MESH_SLICE_TRI;
    }
    res->Add( new NameValData( "Type", restype, "Mesh results geom type flag." ) );

    //==== Add Index Tris =====//
    if ( m_TMeshVec.size() )
    {
        vector< TTri* > trivec;
        vector< TNode* > nodvec;
        BuildIndexedMesh( m_TMeshVec, m_SliceVec, m_ViewMeshFlag(), m_ViewSliceFlag(), trivec, nodvec );

        vector< vec3d > pvec;
        Matrix4d XFormMat = GetTotalTransMat();
        //==== Write Out Nodes ====//
        for ( int i = 0 ; i < ( int )nodvec.size() ; i++ )
        {
            TNode* tnode = nodvec[i];
            pvec.push_back( XFormMat.xform( tnode->m_Pnt ) );
        }
        res->Add( new NameValData( "Num_Pnts", ( int )nodvec.size(), "Number of indexed points." ) );
        res->Add( new NameValData( "Tri_Pnts", pvec, "Coordinates of indexed points." ) );

        //==== Write Out Tris ====//
        vector< int > id0_vec;
        vector< int > id1_vec;
        vector< int > id2_vec;
        bool flipnormal = GetFlipReversesNormal();
        for ( int t = 0 ; t < ( int )trivec.size() ; t++ )
        {
            TTri* ttri = trivec[t];

            id0_vec.push_back( ttri->m_N0->m_ID );
            if ( flipnormal )
            {
                id1_vec.push_back( ttri->m_N2->m_ID );
                id2_vec.push_back( ttri->m_N1->m_ID );
            }
            else
            {
                id1_vec.push_back( ttri->m_N1->m_ID );
                id2_vec.push_back( ttri->m_N2->m_ID );
            }
        }
        res->Add( new NameValData( "Num_Tris", ( int )trivec.size(), "Number of indexed tris." ) );
        res->Add( new NameValData( "Tri_Index0", id0_vec, "Index of triangle node zero." ) );
        res->Add( new NameValData( "Tri_Index1", id1_vec, "Index of triangle node one." ) );
        res->Add( new NameValData( "Tri_Index2", id2_vec, "Index of triangle node two." ) );
    }

    //==== Add Slices =====//
    if ( m_SliceVec.size() )
    {
        //==== Load m_SliceVec ====//
        res->Add( new NameValData( "Num_Slices", ( int )m_SliceVec.size(), "Number of slices." ) );
        for ( int i = 0; i < ( int )m_SliceVec.size(); i++ )
        {
            res->Add( new NameValData( "Num_Slice_Tris", ( int )( int )m_SliceVec[i]->m_TVec.size(), "Number of tris in this slice." ) );
            vector< vec3d > slice_tri_n0_vec;
            vector< vec3d > slice_tri_n1_vec;
            vector< vec3d > slice_tri_n2_vec;
            for ( int j = 0; j < ( int )m_SliceVec[i]->m_TVec.size(); j++ )
            {
                TTri * tri = m_SliceVec[i]->m_TVec[j];
                slice_tri_n0_vec.push_back( tri->m_N0->m_Pnt );
                slice_tri_n1_vec.push_back( tri->m_N1->m_Pnt );
                slice_tri_n2_vec.push_back( tri->m_N2->m_Pnt );
            }
            res->Add( new NameValData( "Slice_Tris_Pnt_0", slice_tri_n0_vec, "Coordinates of triangle in slice node zero." ) );
            res->Add( new NameValData( "Slice_Tris_Pnt_1", slice_tri_n1_vec, "Coordinates of triangle in slice node one." ) );
            res->Add( new NameValData( "Slice_Tris_Pnt_2", slice_tri_n2_vec, "Coordinates of triangle in slice node two." ) );
        }
    }
}

void MeshGeom::CreatePtCloudGeom()
{
    vector< TTri* > trivec;
    vector< TNode* > nvec;
    BuildIndexedMesh( m_TMeshVec, m_SliceVec, m_ViewMeshFlag(), m_ViewSliceFlag(), trivec, nvec );
    unsigned int npts = nvec.size();

    if ( npts > 0 )
    {
        GeomType type = GeomType( PT_CLOUD_GEOM_TYPE, "PTS", true );
        string id = m_Vehicle->AddGeom( type );
        if ( !id.compare( "NONE" ) )
        {
            return;
        }

        PtCloudGeom* new_geom = ( PtCloudGeom* ) m_Vehicle->FindGeom( id );
        if ( new_geom )
        {
            new_geom->SetName( GetName() + "_Pts" );

            new_geom->m_Pts.resize( npts );

            Matrix4d XFormMat = GetTotalTransMat();

            for ( int j = 0; j < npts; j++ )
            {
                new_geom->m_Pts[j] = XFormMat.xform( nvec[j]->m_Pnt );
            }

            new_geom->InitPts();

            new_geom->Update();
            m_Vehicle->UpdateGUI();

        }
    }
}

string MeshGeom::CreateNGonMeshGeom( bool cullfracflag, double cullfrac, int n_ref, bool FindBodyWakes, bool mergeDegenTriRegionsFlag, bool
                                     cleanIntersectionsFlag, double lenRatio )
{
    GeomType type = GeomType( NGON_GEOM_TYPE, "NGON", true );
    string id = m_Vehicle->AddGeom( type );
    if ( !id.compare( "NONE" ) )
    {
        return id;
    }

    NGonMeshGeom* new_geom = ( NGonMeshGeom* ) m_Vehicle->FindGeom( id );
    if ( new_geom )
    {
        new_geom->m_ActiveMesh.SetUpperLimit( n_ref );

        new_geom->SetName( GetName() + "_NGon" );

        Matrix4d XFormMat = GetTotalTransMat();

        PGMesh *pgm = new_geom->m_PGMulti.GetActiveMesh();

        pgm->BuildFromTMeshVec( m_TMeshVec, m_TagTable );

        // The NGon mesh sits at the model origin, so its points are placed by this mesh's XForm.
        list< PGPoint* >::iterator pit;
        for ( pit = new_geom->m_PGMulti.m_PointList.begin(); pit != new_geom->m_PGMulti.m_PointList.end(); ++pit )
        {
            ( *pit )->m_Pnt = XFormMat.xform( ( *pit )->m_Pnt );
        }

        pgm->MergeCoincidentNodes( DecideModelLen() );
        // pgm->MergeDuplicateEdges();

        pgm->PolygonizeMesh();
        pgm->CleanColinearVerts();
        pgm->RemoveDegenEdges();

        double dbtol = 1.0e-11 * DecideModelLen();
        pgm->FindAllDoubleBackNodes( dbtol );
        pgm->SealDoubleBackNodes( dbtol );

        pgm->SplitLEGeom();

        if ( cleanIntersectionsFlag )
        {
            pgm->CleanIntersections( lenRatio );
        }

        if ( mergeDegenTriRegionsFlag )
        {
            // A face a zero width tessellation row left with two nodes would split a fan.
            pgm->RemoveDegenFaces();
            // pgm->DumpTriDiagnostic( "pgmesh_00_pre_make_tri_regions.csv" );
            pgm->MakeTriangleRegions();
            // pgm->DumpTriDiagnostic( "pgmesh_00_post_make_tri_regions.csv" );
            pgm->ClearTris();
            pgm->MergeRegions();
        }

        // pgm->DumpDiagnostic( "pgmesh_00_after_merge_regions.csv" );

        if ( cullfracflag )
        {
            pgm->MakeRegions();
            pgm->ClearTris();
            pgm->CullOrphanThinRegions( cullfrac );
        }

        pgm->RemoveDegenFaces();

        pgm->IdentifyWingWakes();
        if ( FindBodyWakes )
        {
            pgm->IdentifyBodyWakes();
            pgm->IdentifyBodyNodeWakes();
        }

        PGMesh *pgm_prev = pgm;
        for ( int iref = 0; iref < n_ref; iref++ )
        {
            PGMesh *pgmi = new_geom->m_PGMulti.AddMesh();;

            pgmi->BuildFromPGMesh( pgm_prev );

            // pgmi->DumpDiagnostic( "pgmesh_" + to_string( iref + 1 ) + "_before_coarsen.csv" );

            pgmi->Coarsen1();
            // pgmi->DumpDiagnostic( "pgmesh_" + to_string( iref + 1 ) + "_after_coarsen1.csv" );

            pgmi->Coarsen2();
            // pgmi->DumpDiagnostic( "pgmesh_" + to_string( iref + 1 ) + "_after_coarsen2.csv" );

            pgmi->CleanUnused();

            pgmi->DumpGarbage();

            pgmi->IdentifyParents();

            pgmi->IdentifyWingWakes();
            if ( FindBodyWakes )
            {
                pgmi->IdentifyBodyWakes();
                pgmi->IdentifyBodyNodeWakes();
            }

            pgm_prev = pgmi;
        }

        new_geom->m_SurfDirty = true;

        new_geom->Update();
        Vehicle::UpdateGUI();

    }
    return id;
}

void MeshGeom::ApplyScale( double currentScale )
{
    m_ScaleFromOrig *= currentScale;
}

double MeshGeom::DecideModelLen()
{
    if ( m_ModelLen <= 0.0 )
    {
        BndBox box;
        ::UpdateBBox( box, m_TMeshVec, GetTotalTransMat() );
        m_ModelLen = box.GetLargestDist();
    }
    return m_ModelLen;
}

void MeshGeom::ScaleTriangles()
{
    if ( std::abs( m_LastScale() - m_Scale() ) < 0.0000001 )
    {
        return;
    }

    ::ApplyScale( m_Scale() / m_LastScale(), m_TMeshVec );

    // What scale the triangles are now at.  IntersectTrim scales them up to a working size and
    // then back again by setting m_Scale to 1 and calling here a second time; that call works out
    // its factor from m_LastScale, so without this it comes out as one, the guard above takes the
    // early return, and the triangles are left at the working size.  It also keeps Geom::Update
    // from seeing a scale factor it has not applied and folding the working scale into
    // m_ScaleFromOrig on top of the triangles.
    m_LastScale = m_Scale();
}

void MeshGeom::IntersectTrim( vector< DegenGeom > &degenGeom, bool degen, int intSubsFlag, bool halfFlag, const vector < string > & sub_vec )
{
    bool deleteopen = false;

    //==== Tolerances Relative To The Mesh's Size ====//
    UpdateBBox();
    SetModelLen( m_TMeshVec, DecideModelLen() );

    MeshInfo info;
    Results *res = nullptr;
    if ( !degen )
    {
        //==== Create Results ====//
        res = ResultsMgr.CreateResults( "Comp_Geom", "CompGeom CSG mesh generation results." );
        res->Add( new NameValData( "Mesh_GeomID", GetID(), "GeomID of MeshGeom created." ) );
    }

    ::IntersectTrim( m_TMeshVec, m_SubSurfVec, m_BBox, degen, intSubsFlag, halfFlag,
                     deleteopen, sub_vec, m_TagTable, res, info );

    UpdateBBox();

    PostIntersectTrim( m_TMeshVec, degenGeom, degen, intSubsFlag, m_TagTable, info, res );

    if ( !degen )
    {
        //==== Write TXT File ====//
        if ( m_Vehicle->getExportCompGeomTxtFile() )
        {
            string txtfn = m_Vehicle->getExportFileName( vsp::COMP_GEOM_TXT_TYPE );
            res->WriteCompGeomTxtFile( txtfn );
        }

        //==== Write CSV File ====//
        if ( m_Vehicle->getExportCompGeomCsvFile() )
        {
            string csvfn = m_Vehicle->getExportFileName( vsp::COMP_GEOM_CSV_TYPE );
            res->WriteCompGeomCsvFile( csvfn );
        }
    }
}


//==== Call After BndBoxes Have Been Create But Before Intersect ====//
void MeshGeom::AreaSlice( int numSlices, const vec3d &norm_axis,
                          bool autoBounds, double start, double end, bool measureduct )
{
    string filename = m_Vehicle->getExportFileName( vsp::SLICE_TXT_TYPE );

    //==== Create Results ====//
    Results* res = ResultsMgr.CreateResults( "Slice", "Planar slicing results." );

    SetModelLen( m_TMeshVec, DecideModelLen() );

    ::AreaSlice( m_TMeshVec, m_SliceVec, m_BBox, numSlices, norm_axis, autoBounds, start, end, measureduct, res );

    res->Add( new NameValData( "Mesh_GeomID", GetID(), "GeomID of MeshGeom created." ) );

    res->WriteSliceFile( filename );
}

void MeshGeom::WaveStartEnd( const double &sliceAngle, const vec3d &center )
{
    int ntheta = WaveDragMgr.m_NTheta;

    double Mach = 1/sin( sliceAngle );
    double beta = sqrt( Mach*Mach - 1.0 );

    for ( int itheta = 0; itheta < ntheta; itheta++ )
    {
        WaveDragMgr.m_StartX[itheta] = DBL_MAX;
        WaveDragMgr.m_EndX[itheta] = -DBL_MAX;

        double theta = WaveDragMgr.m_ThetaRad[itheta];

        for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
        {
            for ( int j = 0 ; j < ( int )m_TMeshVec[i]->m_TVec.size() ; j++ )
            {
                for ( int k = 0; k < 3; k++ )
                {
                    vec3d pt = m_TMeshVec[i]->m_TVec[j]->GetTriNode(k)->m_Pnt;

                    double xcon = beta * cos( theta - 0.5 * M_PI ) * ( pt.y() - center.y() ) + beta * sin( theta + 0.5 * M_PI ) * ( pt.z() - center.z() );
                    double xwave = pt.x() - xcon;
                    if ( xwave < WaveDragMgr.m_StartX[itheta] )
                    {
                        WaveDragMgr.m_StartX[itheta] = xwave;
                    }
                    if ( xwave > WaveDragMgr.m_EndX[itheta] )
                    {
                        WaveDragMgr.m_EndX[itheta] = xwave;
                    }
                }
            }
        }

        // Offset slightly to ensure good intersection when aircraft face lies on cutting plane
        WaveDragMgr.m_StartX[itheta] += 1.0e-4 * m_ModelLen;
        WaveDragMgr.m_EndX[itheta] -= 1.0e-4 * m_ModelLen;
    }
}


//==== Call After BndBoxes Have Been Created But Before Intersect ====//
void MeshGeom::WaveDragSlice( int numSlices, double sliceAngle, int coneSections,
                           const vector <string> & Flow_vec, bool Symm )
{
    //==== Update Bnd Box ====//
    UpdateBBox();

    //==== Tolerances Relative To The Mesh's Size ====//
    double len = DecideModelLen();
    SetModelLen( m_TMeshVec, len );

    // Get y, z dimensions of bounding box
    vec3d center = m_BBox.GetCenter();
    // Create a length 2% longer than longest bounding box side
    double size = m_BBox.GetLargestDist() * 1.02;

    // Set up theta angles around the cone.
    WaveDragMgr.SetupTheta( coneSections, Symm );

    //==== "Smart" Start/End Slice and Tube Routine ====//
    // Uses Mach and theta angles with aircraft nodes to determine start/end locations for slicing and
    // flow-through tube extensions

    WaveStartEnd( sliceAngle, center );

    // Emphasize limited scope of intermediate calculations.
    double tubestart, tubeend;
    {
        // Set global start/end slice locations
        double startX_global = *(min_element( WaveDragMgr.m_StartX.begin(), WaveDragMgr.m_StartX.end() ));
        double endX_global = *(max_element( WaveDragMgr.m_EndX.begin(), WaveDragMgr.m_EndX.end() ));

        // Set flow-through extension start/end locations
        double tubedist = 0.5 * size * sin( 0.5*M_PI - sliceAngle) / sin( sliceAngle );
        tubestart = startX_global - tubedist * 1.1;
        tubeend = endX_global + tubedist * 1.1;
    }

    //==== Flow-Through Accommodation Routine ====//
    // Extends designated subsurfaces outside slicing range (flow-through stream tubes)

    // Make TMesh* vector for the tubes connecting translated subsurfaces to their parent components
    vector< TMesh* > ss_tube_meshes;

    // Indexes of m_TMeshVec that will be used in merging tube extensions
    vector< int > mergeindex;

    vector<string> InletSS_vec;
    vector<string> ExitSS_vec;

    int ambcount = 0;
    WaveDragMgr.m_AmbigSubSurf = false;

    int iQuad = 0;
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        // Get vector of all subsurface pointers in current TMesh
        vector< SubSurface* > sub_surf_vec = SubSurfaceMgr.GetSubSurfs( m_TMeshVec[i]->m_OriginGeomID, m_TMeshVec[i]->m_SurfNum );

        for ( int ssv = 0 ; ssv < ( int )sub_surf_vec.size(); ssv++ )
        {
            vector < double > uvec;
            vector < double > vvec;
            if ( m_TMeshVec[i]->m_UWPnts.size() > 0 && m_TMeshVec[i]->m_UWPnts[0].size() > 0 )
            {
                uvec.resize( m_TMeshVec[i]->m_UWPnts.size() );
                for ( int j = 0 ; j < ( int )m_TMeshVec[i]->m_UWPnts.size(); j++ )
                {
                    uvec[j] = m_TMeshVec[i]->m_UWPnts[j][0].x();
                }
                vvec.resize( m_TMeshVec[i]->m_UWPnts[0].size() );
                for ( int j = 0; j < ( int ) m_TMeshVec[ i ]->m_UWPnts[ 0 ].size(); j++ )
                {
                    vvec[j] = m_TMeshVec[ i ]->m_UWPnts[ 0 ][ j ].y();
                }
            }

            // Populate vector of TMesh* for current subsurface
            vector< TMesh* > sub_surf_meshes;
            string subsurf_id = sub_surf_vec[ssv]->GetID();
            if ( vector_contains_val( Flow_vec, subsurf_id ) )
            {
                vector< TMesh* > tmp_vec = sub_surf_vec[ssv]->CreateTMeshVec( uvec, vvec );
                sub_surf_meshes.insert( sub_surf_meshes.end(), tmp_vec.begin(), tmp_vec.end() );
            }

            if ( !sub_surf_meshes.size() )
            {
                continue;
            }

            // Create tube extension location
            double tloc = 0;
            bool ambflag = false;
            for ( int ssm = 0 ; ssm < ( int )sub_surf_meshes.size() ; ssm++ )
            {
                // Build merge maps
                m_TMeshVec[i]->BuildMergeMaps();

                // Load sub_surf_meshes[ss]'s bbox
                sub_surf_meshes[ssm]->LoadBndBox();

                // Swap the m_TMeshVec[i]'s nodes to be UW instead of xyz
                m_TMeshVec[i]->MakeNodePntUW();
                m_TMeshVec[i]->LoadBndBox();

                // Intersect TMesh with sub_surface_meshes[ss]
                m_TMeshVec[i]->Intersect( sub_surf_meshes[ssm], true );

                // Split the triangles
                m_TMeshVec[i]->Split();

                // Make current m_TMeshVec[i] XYZ again and reset its octtree
                m_TMeshVec[i]->MakeNodePntXYZ();
                m_TMeshVec[i]->m_TBox.Reset();

                // Get and count negative and positive norm x values for all tris in current subsurface
                int negnorm = 0;
                int posnorm = 0;
                for( int t = 0; t < m_TMeshVec[i]->m_TVec.size(); t++ )
                {
                    if ( sub_surf_vec[ssv]->Subtag( m_TMeshVec[i]->m_TVec[t] ) )
                    {
                        double normcheck = m_TMeshVec[i]->m_TVec[t]->m_Norm.x();
                        if ( normcheck < 0 )
                        {
                            negnorm += 1;
                        }
                        else if ( normcheck > 0 )
                        {
                            posnorm += 1;
                        }
                    }
                }

                // Check negative/positive x norm counts and set tube extension direction
                if ( negnorm > 0 && posnorm > 0 )
                {
                    // Subsurf mesh direction is ambiguous. Set flag to true, advance count.
                    ambflag = true;
                    ambcount += 1;
                }
                else if ( negnorm > 0 )
                {
                    tloc = tubestart;
                }
                else if ( posnorm > 0 )
                {
                    tloc = tubeend;
                }

                if ( !ambflag ) // If subsurf mesh is NOT ambiguous, build tube
                {
                    // Build extension tube
                    TMesh* tempmesh = new TMesh();
                    ss_tube_meshes.push_back( tempmesh );
                    for ( int n = 0; n < sub_surf_meshes[ssm]->m_TVec.size(); n++ )
                    {
                        // For all nodes along the subsurface intersection
                        TTri* currtri = sub_surf_meshes[ssm]->m_TVec[n];
                        for ( int nn = 0; nn < currtri->m_ISectEdgeVec.size(); nn++ )
                        {
                            // Build nodes and norm for first triangle at this intersection edge
                            vec3d tt0_N0( currtri->m_ISectEdgeVec[nn]->m_N0->GetXYZPnt() );
                            vec3d tt0_N1( currtri->m_ISectEdgeVec[nn]->m_N1->GetXYZPnt() );
                            vec3d tt0_N2( tt0_N0 );
                            tt0_N2.set_x( tloc );
                            vec3d tt0_norm = cross( tt0_N2-tt0_N1, tt0_N0-tt0_N1 );
                            tt0_norm.normalize();

                            // Build nodes and norm for second triangle at this intersection edge
                            vec3d tt1_N0( tt0_N2 );
                            vec3d tt1_N1( tt0_N1 );
                            tt1_N1.set_x( tloc );
                            vec3d tt1_N2( tt0_N1 );
                            vec3d tt1_norm = cross( tt1_N0-tt1_N1, tt1_N2-tt1_N1 );
                            tt1_norm.normalize();

                            // Add the triangles to the mesh
                            tempmesh->AddTri( tt0_N0, tt0_N1, tt0_N2, tt0_norm, iQuad );
                            tempmesh->AddTri( tt1_N0, tt1_N1, tt1_N2, tt1_norm, iQuad );
                            iQuad++;
                        }
                    }
                    mergeindex.push_back( i );
                }

                // Flatten mesh
                TMesh* f_tmesh = new TMesh();
                f_tmesh->CopyFlatten( m_TMeshVec[i] );
                delete m_TMeshVec[i];
                m_TMeshVec[i] = f_tmesh;
            }

            // Pushes current subsurface pointer to either inlet or exit string vector
            if ( tloc == tubestart && !ambflag )
            {
                InletSS_vec.push_back( sub_surf_vec[ssv]->GetID() );
            }
            else if ( tloc == tubeend && !ambflag )
            {
                ExitSS_vec.push_back( sub_surf_vec[ssv]->GetID() );
            }
        }
    }
    // Tag meshes before regular intersection
    SubTagTris( true, m_TMeshVec, m_TagTable );

    if ( ambcount > 0 )
    {
        WaveDragMgr.m_AmbigSubSurf = true;
    }


    // Create vectors of triangle tags for inlets and exits
    vector<int> fwd_ss_tags;
    vector<int> bwd_ss_tags;
    for ( int i = 0; i < m_TagTable.GetNumSubSurfs(); i++ )
    {
        if ( vector_contains_val( InletSS_vec, m_TagTable.GetSubSurf( i ).m_ID ) )
        {
            fwd_ss_tags.push_back( m_TagTable.GetSubSurfTag( i ) );
        }
        else if ( vector_contains_val( ExitSS_vec, m_TagTable.GetSubSurf( i ).m_ID ) )
        {
            bwd_ss_tags.push_back( m_TagTable.GetSubSurfTag( i ) );
        }
    }

    int translated = 0;
    // Translate all flow-through triangles
    for ( int i = 0; i < m_TMeshVec.size(); i ++ )
    {
        for ( int j = 0; j < m_TMeshVec[i]->m_TVec.size(); j++ )
        {
            for ( int k = 0; k < m_TMeshVec[i]->m_TVec[j]->m_Tags.size(); k++ )
            {
                int tag_num = m_TMeshVec[i]->m_TVec[j]->m_Tags[k];
                bool fwd_test = vector_contains_val( fwd_ss_tags, tag_num );
                bool bwd_test = vector_contains_val( bwd_ss_tags, tag_num );
                if ( fwd_test )
                {
                    translated += 1;
                    // Translate the subsurface forward
                    m_TMeshVec[i]->m_TVec[j]->m_N0->m_Pnt.set_x( tubestart );
                    m_TMeshVec[i]->m_TVec[j]->m_N1->m_Pnt.set_x( tubestart );
                    m_TMeshVec[i]->m_TVec[j]->m_N2->m_Pnt.set_x( tubestart );
                }
                else if ( bwd_test )
                {
                    // Translate the subsurface backward
                    m_TMeshVec[i]->m_TVec[j]->m_N0->m_Pnt.set_x( tubeend );
                    m_TMeshVec[i]->m_TVec[j]->m_N1->m_Pnt.set_x( tubeend );
                    m_TMeshVec[i]->m_TVec[j]->m_N2->m_Pnt.set_x( tubeend );
                }
            }
        }
    }

    //==== Count Components ====//
    vector< string > compIdVec;
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        string id = m_TMeshVec[i]->m_OriginGeomID;
        vector<string>::iterator iter;

        iter = find( compIdVec.begin(), compIdVec.end(), id );

        if ( iter == compIdVec.end() )
        {
            compIdVec.push_back( id );
        }
    }

    WaveDragMgr.Setup( numSlices, compIdVec.size() );

    WaveDragMgr.m_CompIDVec = compIdVec;

    // Merge tubes with their corresponding components
    for ( int i = 0 ; i < mergeindex.size() ; i++ )
    {
        m_TMeshVec[ mergeindex[i] ]->MergeTMeshes( ss_tube_meshes[i] );
        delete ss_tube_meshes[i];
    }

    // Merge and remove any remaining open meshes
    MeshInfo info;
    MergeRemoveOpenMeshes( m_TMeshVec, &info, true );

    //==== Create Bnd Box for Mesh Geoms ====//
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        m_TMeshVec[i]->LoadBndBox();
    }

    //==== Update mesh Bnd Box to include streamtube extensions ====//
    m_BBox.Reset();
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        m_BBox.Update( m_TMeshVec[i]->m_TBox.m_Box );
    }

    //==== Intersect All Mesh Geoms (before slicing) ====//
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        for ( int j = i + 1 ; j < ( int )m_TMeshVec.size() ; j++ )
        {
            m_TMeshVec[i]->Intersect( m_TMeshVec[j] );
        }
    }

    //==== Split Intersected Tri in Mesh ====//
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        m_TMeshVec[i]->Split();
    }

    WaveDragMgr.m_XNorm.resize( numSlices );
    for ( int islice = 0 ; islice < numSlices ; islice++ )
    {
        WaveDragMgr.m_XNorm[islice] = ( ( double )islice / ( double )( numSlices - 1 ) );
    }

    //==== Build Slice Mesh Object =====//
    for ( int islice = 0 ; islice < numSlices ; islice++ )
    {
        // For number of rotation sections, rotate  slices about x-axis
        for ( int itheta = 0; itheta < coneSections; itheta++ )
        {
            TMesh* tm = new TMesh();
            m_SliceVec.push_back( tm );

            tm->m_ThickSurf = false;
            tm->m_SurfCfdType = vsp::CFD_STRUCTURE;

            // Location of theta slices on x-axis
            double xcenter = WaveDragMgr.m_StartX[itheta] + WaveDragMgr.m_XNorm[islice] * ( WaveDragMgr.m_EndX[itheta] - WaveDragMgr.m_StartX[itheta] );

            // Current theta (checks for XZ symmetry option)
            double theta = WaveDragMgr.m_ThetaRad[itheta];

            // Establish generic plane
            const unsigned int ngp = 4;
            vector< vec3d > gp(ngp);
            gp[0].set_xyz( 0,  2.5*size,  2.5*size );
            gp[1].set_xyz( 0, -2.5*size,  2.5*size );
            gp[2].set_xyz( 0, -2.5*size, -2.5*size );
            gp[3].set_xyz( 0,  2.5*size, -2.5*size );

            for ( int m = 0; m < ngp; m++ )
            {
                // Rotate plane to Mach angle
                gp[m].rotate_y( -( 0.5 * M_PI - sliceAngle ) );
                // Rotate plane to current theta
                gp[m].rotate_x( theta );
                // Translate plane to current x
                gp[m].offset_x( xcenter );
                // Relocate to center YZ
                gp[m].offset_y( center.y() );
                gp[m].offset_z( center.z() );
            }

            // Get plane normal
            vec3d gpnorm = cross( gp[3]-gp[2], gp[1]-gp[2] );
            gpnorm.normalize();

            // Build triangles.  The slice plane spans several times the model, so cut it into
            // small quads: the octree can reject most of the model for each one, where a single
            // quad this size has to be tested against everything.  The areas do not depend on
            // the subdivision.  Eight to a side, matching the mass and area slicers.
            const int ntess = 8;
            const double dtess = 1.0 / ( double )ntess;
            const vec3d e1 = gp[3] - gp[2];
            const vec3d e2 = gp[1] - gp[2];

            for ( int a = 0; a < ntess; a++ )
            {
                for ( int b = 0; b < ntess; b++ )
                {
                    vec3d q00 = gp[2] + e1 * ( a * dtess )       + e2 * ( b * dtess );
                    vec3d q10 = gp[2] + e1 * ( ( a + 1 ) * dtess ) + e2 * ( b * dtess );
                    vec3d q11 = gp[2] + e1 * ( ( a + 1 ) * dtess ) + e2 * ( ( b + 1 ) * dtess );
                    vec3d q01 = gp[2] + e1 * ( a * dtess )       + e2 * ( ( b + 1 ) * dtess );

                    tm->AddTri( q00, q10, q11, gpnorm, iQuad );
                    tm->AddTri( q00, q11, q01, gpnorm, iQuad );
                    iQuad++;
                }
            }
        }
    }

    // Tube Slice: Start/End Locations
    vector<double> tubeslicesX;
    if ( Flow_vec.size() > 0 ) // Tubes exist, slice just inside them
    {
        tubeslicesX.push_back( tubestart + 1.0e-4 * len );
        tubeslicesX.push_back( tubeend - 1.0e-4 * len );
    }
    else // Tubes don't exist, slice just outside the aircraft
    {
        tubeslicesX.push_back( tubestart - 1.0e-4 * len );
        tubeslicesX.push_back( tubeend + 1.0e-4 * len );
    }

    //==== Build Tube Slice Mesh Objects =====//
    for ( int itube = 0 ; itube < tubeslicesX.size() ; itube++ )
    {
        TMesh* tm = new TMesh();
        m_SliceVec.push_back( tm );

        tm->m_ThickSurf = false;
        tm->m_SurfCfdType = vsp::CFD_STRUCTURE;

        // Location of theta slices on x-axis
        double xcenter = (double)tubeslicesX[itube];

        // Establish generic plane
        const unsigned int ngp = 4;
        vector< vec3d > gp(ngp);
        gp[0].set_xyz( 0,  2.5*size,  2.5*size );
        gp[1].set_xyz( 0, -2.5*size,  2.5*size );
        gp[2].set_xyz( 0, -2.5*size, -2.5*size );
        gp[3].set_xyz( 0,  2.5*size, -2.5*size );

        // Get plane normal
        vec3d gpnorm = cross( gp[3]-gp[2], gp[1]-gp[2] );
        gpnorm.normalize();

        // Move plane to current slice section location
        for ( int m = 0; m < ngp; m++ )
        {
            // Translate plane to current x
            gp[m].offset_x( xcenter );
            // Relocate to center YZ
            gp[m].offset_y( center.y() );
            gp[m].offset_z( center.z() );
        }

        // Build triangles
        tm->AddTri( gp[ 2 ], gp[ 3 ], gp[ 0 ], gpnorm, iQuad );
        tm->AddTri( gp[ 2 ], gp[ 0 ], gp[ 1 ], gpnorm, iQuad );
        iQuad++;
    }

    // Fill vector of cfdtypes so we don't have to pass TMeshVec all the way down.
    vector < int > bTypes( m_TMeshVec.size() );
    vector < bool > thicksurf( m_TMeshVec.size() );
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        bTypes[i] = m_TMeshVec[i]->m_SurfCfdType;
        thicksurf[i] = m_TMeshVec[i]->m_ThickSurf;
    }

    SetModelLen( m_SliceVec, len );

    //==== Load Bnding Box ====//
    for ( int islice = 0 ; islice < ( int )m_SliceVec.size() ; islice++ )
    {
        TMesh* tm = m_SliceVec[islice];
        tm->LoadBndBox();

        //==== Intersect All Mesh Geoms ====//
        for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
        {
            tm->Intersect( m_TMeshVec[i] );

            m_TMeshVec[i]->RemoveIsectEdges();
        }

        //==== Split Intersected Tri in Mesh ====//
        tm->Split();

        //==== Determine Which Triangles Are Interior/Exterior ====//
        tm->DeterIntExt( m_TMeshVec );

        //==== Mark which triangles to ignore ====//
        tm->SetIgnoreTriFlag( bTypes, thicksurf );
    }

    //==== Pushback slice and area results ====//
    // Make ID lookup map.
    std::unordered_map< string, int > compIdMap;
    for ( int icomp = 0; icomp < compIdVec.size(); icomp++ )
    {
        compIdMap[ compIdVec[icomp] ] = icomp;
    }

    m_SliceVec[numSlices*coneSections]->m_CompAreaVec.resize( compIdVec.size() );
    double inA = m_SliceVec[numSlices*coneSections]->ComputeWaveDragArea( compIdMap );
    WaveDragMgr.m_InletArea = inA;

    m_SliceVec[numSlices*coneSections+1]->m_CompAreaVec.resize( compIdVec.size() );
    double exA = m_SliceVec[numSlices*coneSections+1]->ComputeWaveDragArea( compIdMap );
    WaveDragMgr.m_ExitArea = exA;


    for ( int islice = 0 ; islice < numSlices ; islice++ )
    {
        for ( int itheta = 0; itheta < coneSections; itheta++ )
        {
            int sindex = ( int )( islice * coneSections + itheta );

            m_SliceVec[sindex]->m_CompAreaVec.resize( compIdVec.size() );
            m_SliceVec[sindex]->ComputeWaveDragArea( compIdMap );

            for ( int icomp = 0; icomp < compIdVec.size(); icomp++ )
            {
                WaveDragMgr.m_CompSliceAreaDist[itheta][icomp][islice]= m_SliceVec[sindex]->m_CompAreaVec[icomp];
            }
            WaveDragMgr.m_SliceAreaDist[itheta][islice] = m_SliceVec[sindex]->m_WetArea;
        }
    }
}

//==== Call After BndBoxes Have Been Create But Before Intersect ====//
void MeshGeom::MassSlice( vector < DegenGeom > &degenGeom, bool degen, int numSlices, int idir, bool writefile,
                          double &totalMass, vec3d &centerOfGrav, vec3d &IxxIyyIzz, vec3d &IxyIxzIyz )
{
    string filename;
    if ( writefile )
    {
        filename = m_Vehicle->getExportFileName( vsp::MASS_PROP_TXT_TYPE );
    }

    //==== Create Results ====//
    Results *res = nullptr;

    if ( !degen )
    {
        res = ResultsMgr.CreateResults( "Mass_Properties", "Mass properties results." );
        res->Add( new NameValData( "Mesh_GeomID", GetID(), "GeomID of MeshGeom created." ) );
    }

    SetModelLen( m_TMeshVec, DecideModelLen() );

    ::MassSlice( m_TMeshVec, m_SliceVec, m_BBox, degenGeom, degen, numSlices, idir, totalMass,
                 centerOfGrav, IxxIyyIzz, IxyIxzIyz, m_PointMassVec, res );

    if ( !degen )
    {
        if ( writefile )
        {
            res->WriteMassProp( filename );
        }
    }
}


//==== Check Current Geom For Problems ====//
void MeshGeom::WaterTightCheck( FILE* fid )
{
    int i, t, m;

    if ( !m_TMeshVec.size() )
    {
        return;
    }

    //==== Compute Min Edge Size Before Split ====//
    double minEdgeLen =  1.0e06;
    double minTriAng  =  1.0e06;
    double maxTriAng  = -1.0e06;
    for ( m = 0 ; m < ( int )m_TMeshVec.size() ; m++ )
    {
        double minE, minA, maxA;
        m_TMeshVec[m]->MeshStats( &minE, &minA, &maxA );
        if ( minE < minEdgeLen )
        {
            minEdgeLen = minE;
        }
        if ( minA < minTriAng )
        {
            minTriAng = minA;
        }
        if ( maxA > maxTriAng )
        {
            maxTriAng = maxA;
        }
    }

    //==== Load All Meshes into One ====//
    TMesh* oneMesh = new TMesh();

    for ( m = 0 ; m < ( int )m_TMeshVec.size() ; m++ )
    {
        TMesh* mesh = m_TMeshVec[m];
        for ( t = 0 ; t < ( int )mesh->m_TVec.size() ; t++ )
        {
            if ( mesh->m_TVec[t]->m_SplitVec.size() )
            {
                for ( i = 0 ; i < ( int )mesh->m_TVec[t]->m_SplitVec.size() ; i++ )
                {
                    if ( !mesh->m_TVec[t]->m_SplitVec[i]->m_IgnoreTriFlag )
                    {
                        TTri* tri = mesh->m_TVec[t]->m_SplitVec[i];
                        oneMesh->AddTri( tri->m_N0, tri->m_N1, tri->m_N2, mesh->m_TVec[t]->m_Norm, mesh->m_TVec[t]->m_iQuad, mesh->m_TVec[t]->m_jref, mesh->m_TVec[t]->m_kref );
                        oneMesh->m_TVec.back()->m_FanID = mesh->m_TVec[t]->m_FanID;
                    }
                }
            }
            else if ( !mesh->m_TVec[t]->m_IgnoreTriFlag )
            {
                TTri* tri = mesh->m_TVec[t];
                oneMesh->AddTri( tri->m_N0, tri->m_N1, tri->m_N2, tri->m_Norm, tri->m_iQuad, tri->m_jref, tri->m_kref );
                oneMesh->m_TVec.back()->m_FanID = tri->m_FanID;
            }
        }
    }

    //==== Bound Box with Oct Tree ====//
    oneMesh->LoadBndBox();

    oneMesh->WaterTightCheck( fid, m_TMeshVec );

    //==== Delete Old Meshes and Add One Mesh ====//
    for ( i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        delete m_TMeshVec[i];
    }

    m_TMeshVec.clear();
    m_TMeshVec.push_back( oneMesh );
}

void TMeshRole::BuildTMeshDegenGeom( Geom* geom_ptr, vector< DegenGeom > &dgs ) const
{
    unsigned int num_meshes = GetTMeshVecInSelf().size();

    dgs.resize( num_meshes );

    Matrix4d trans = GetTMeshTransMat();

    for ( int i = 0; i < num_meshes; i++ )
    {
        DegenGeom &degenGeom = dgs[i];

        degenGeom.setType( DegenGeom::MESH_TYPE );

        degenGeom.setParentGeom( geom_ptr );
        degenGeom.setSurfNum( i );
        degenGeom.setFlipNormal( false );
        degenGeom.setMainSurfInd( 0 );
        degenGeom.setSymCopyInd( 0 );

        vector < double > tmatvec( 16 );
        for ( int j = 0; j < 16; j++ )
        {
            tmatvec[ j ] = trans.data()[ j ];
        }
        degenGeom.setTransMat( tmatvec );

        degenGeom.setNumXSecs( 0 );
        degenGeom.setNumPnts( 0 );
        degenGeom.setName( geom_ptr->GetName() );
    }
}

void MeshGeom::CreateDegenGeom( vector<DegenGeom> &dgs, bool preview, const int & n_ref )
{
    BuildTMeshDegenGeom( this, dgs );
}

// The mesh as it is held, with no placement in it.
vector<TMesh*> MeshGeom::CreateTMeshVecInSelf( bool skipnegflipnormal, const int & n_ref ) const
{
    vector<TMesh*> retTMeshVec;
    retTMeshVec.resize( m_TMeshVec.size() );
    for ( int i = 0 ; i < ( int )m_TMeshVec.size() ; i++ )
    {
        retTMeshVec[i] = new TMesh();
        retTMeshVec[i]->copy( m_TMeshVec[i] );
        retTMeshVec[i]->LoadGeomAttributes( this );
    }

    return retTMeshVec;
}

vector<TMesh*> MeshGeom::CreateTMeshVec( bool skipnegflipnormal, const int & n_ref ) const
{
    return BuildTMeshVec( this );
}

//==== Get Total Transformation Matrix from Original Points ====//
Matrix4d MeshGeom::GetTotalTransMat() const
{
    Matrix4d retMat;
    retMat.initMat( m_ScaleMatrix );
    retMat.postMult( GetFlipMat() );
    retMat.postMult( m_ModelMatrix );

    return retMat;
}


