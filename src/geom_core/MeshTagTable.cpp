//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// MeshTagTable.cpp
//
//////////////////////////////////////////////////////////////////////

#include "MeshTagTable.h"
#include "APIDefines.h"
#include "FileUtil.h"
#include "StringUtil.h"

#include <algorithm>

using std::map;
using std::set;
using std::string;
using std::vector;

namespace
{

// Combos ordered by length, then by their tags in turn.
bool ComboLess( const vector<int>& a, const vector<int>& b )
{
    if ( a.size() == b.size() )
    {
        for ( int i = 0 ; i < ( int )a.size() ; i++ )
        {
            if ( a[i] != b[i] )
            {
                return a[i] < b[i];
            }
        }

        return a[0] < b[0];
    }

    return a.size() < b.size();
}

bool Contains( const vector < int > &vec, int val )
{
    return std::find( vec.begin(), vec.end(), val ) != vec.end();
}

}

//==== MeshTagControlSurf ====//
MeshTagControlSurf::MeshTagControlSurf()
{
    m_SurfSide = vsp::SS_CONTROL_BOTH_SURF;
    m_CopyIndex = 0;
}

//==== MeshTagPart ====//
MeshTagPart::MeshTagPart()
{
    m_Kind = SURF;
    m_SurfNum = 0;
    m_MainSurfNum = 0;
    m_NumMainSurfs = 0;
    m_CopyIndex = 0;
    m_PlateNum = -1;
    m_SurfType = vsp::NORMAL_SURF;
    m_Thick = true;
    m_Wmin = 0.0;
    m_Uscale = 1.0;
    m_Wscale = 1.0;
}

string MeshTagPart::GetPlateName() const
{
    if ( m_PlateNum == -1 )
    {
        return string( "_S" );
    }
    return GetPlateID();
}

string MeshTagPart::GetPlateID() const
{
    if ( m_PlateNum == -1 )
    {
        return string();
    }

    if ( m_SurfType == vsp::NORMAL_SURF )
    {
        if ( m_PlateNum == 0 )
        {
            return string( "_V" );
        }
        else if ( m_PlateNum == 1 )
        {
            return string( "_H" );
        }
        return string();
    }

    // A wing's plate is its camber surface.
    return string( "_C" );
}

string MeshTagPart::GetName() const
{
    if ( m_Kind == SURF )
    {
        return m_GeomName + GetPlateName() + "_Surf" + std::to_string( m_SurfNum );
    }
    else if ( m_Kind == WAKE )
    {
        return m_GeomName + std::to_string( m_SurfNum ) + "_Wake";
    }
    else if ( m_Kind == SYMPLANE )
    {
        return string( "SymPlane" );
    }
    else if ( m_Kind == FARFIELD )
    {
        return string( "FarField" );
    }
    else if ( m_Kind == IMPORTED )
    {
        return m_GeomName;
    }
    return m_GeomName + "_FeaPart_" + std::to_string( m_SurfNum );
}

string MeshTagPart::GetID() const
{
    if ( m_Kind == SURF )
    {
        return m_GeomID + GetPlateID() + "_Surf" + std::to_string( m_SurfNum );
    }
    else if ( m_Kind == WAKE )
    {
        return m_GeomID + "_Wake";
    }
    return string();
}

string MeshTagPart::GetKeyName() const
{
    if ( m_Kind == SURF )
    {
        return m_GeomName + GetPlateName();
    }
    return GetName();
}

string MeshTagPart::GetTagFileName() const
{
    if ( m_Kind == SURF )
    {
        return m_GeomName + "_Surf" + std::to_string( m_SurfNum );
    }
    return GetName();
}

//==== MeshTagSubSurf ====//
MeshTagSubSurf::MeshTagSubSurf()
{
    m_Type = vsp::SS_LINE;
}

//==== MeshTagGeomCopyLess ====//
bool MeshTagGeomCopyLess::operator() ( const std::pair< string, int >& a, const std::pair< string, int >& b ) const
{
    if ( a.first != b.first )
    {
        return a.first > b.first;
    }
    return a.second < b.second;
}

//==== MeshTagTable ====//
MeshTagTable::MeshTagTable()
{
    Clear();
}

void MeshTagTable::Clear()
{
    m_Parts.clear();
    m_SubSurfs.clear();
    m_Hinges.clear();
    m_GeomIDs.clear();
    m_GeomCopySet.clear();
    m_GeomNumMainSurfs.clear();
    m_TagKeys.clear();
    m_KeyIndex.clear();
    ClearCombos();
}

void MeshTagTable::ClearCombos()
{
    m_TagCombos.clear();
    m_SingleTagMap.clear();

    // Add Dummy tag combo for meshes with no tags
    // so there will a draw object for them
    vector<int> dummy_tags;
    dummy_tags.resize( 10, 9999 );
    m_SingleTagMap[dummy_tags] = -1;
}

int MeshTagTable::AddPart( const MeshTagPart &part )
{
    m_Parts.push_back( part );
    return ( int )m_Parts.size();
}

void MeshTagTable::AddSubSurf( const MeshTagSubSurf &ss )
{
    m_SubSurfs.push_back( ss );
}

void MeshTagTable::AddHinge( const MeshTagHinge &hinge )
{
    m_Hinges.push_back( hinge );
}

void MeshTagTable::AddCombo( const vector < int > &tags )
{
    m_TagCombos.insert( tags );
}

MeshTagPart & MeshTagTable::GetPartRef( int part )
{
    return m_Parts[ part - 1 ];
}

const MeshTagPart & MeshTagTable::GetPartRec( int part ) const
{
    return m_Parts[ part - 1 ];
}

int MeshTagTable::GetType( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return -1;
    }
    return GetPartRec( part ).m_SurfType;
}

int MeshTagTable::GetPlate( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return -1;
    }
    return GetPartRec( part ).m_PlateNum;
}

int MeshTagTable::GetCopyIndex( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return -1;
    }
    return GetPartRec( part ).m_CopyIndex;
}

int MeshTagTable::GetThickThin( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return -1;
    }
    return ( int )GetPartRec( part ).m_Thick;
}

double MeshTagTable::GetWmin( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return 0.0;
    }
    return GetPartRec( part ).m_Wmin;
}

double MeshTagTable::GetUscale( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return 1.0;
    }
    return GetPartRec( part ).m_Uscale;
}

double MeshTagTable::GetWscale( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return 1.0;
    }
    return GetPartRec( part ).m_Wscale;
}

int MeshTagTable::FindSubSurfTag( const string &ss_id ) const
{
    for ( int i = 0 ; i < ( int )m_SubSurfs.size() ; i++ )
    {
        if ( m_SubSurfs[i].m_ID == ss_id )
        {
            return GetSubSurfTag( i );
        }
    }
    return -1;
}

void MeshTagTable::BuildSingleTagMap()
{
    m_TagKeys.assign( m_TagCombos.begin(), m_TagCombos.end() );

    // Sort tag combos by length then if same size sort by tag order
    std::sort( m_TagKeys.begin(), m_TagKeys.end(), ComboLess );

    // Map tag combos to single tag number.  A CFDMesh wake alone is numbered past 1000, as
    // CBAero asks.
    m_KeyIndex.clear();
    for ( int i = 0; i < ( int )m_TagKeys.size() ; i++ )
    {
        int tag = i + 1;
        int part = GetPart( m_TagKeys[i] );
        if ( m_TagKeys[i].size() == 1 && ValidPart( part ) && GetPartRec( part ).m_Kind == MeshTagPart::WAKE )
        {
            tag = i + 1 + 1000;
        }
        m_SingleTagMap[ m_TagKeys[i] ] = tag;
        m_KeyIndex[ tag ] = i;
    }

    m_GeomNumMainSurfs.clear();
    for ( int i = 0 ; i < ( int )m_Parts.size() ; i++ )
    {
        m_GeomNumMainSurfs[ m_Parts[i].m_GeomID ] = m_Parts[i].m_NumMainSurfs;
    }

    // Number the Geoms, and the Geom copies, that the tags reach.
    m_GeomIDs.clear();
    m_GeomCopySet.clear();
    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        int part = GetPart( m_TagKeys[i] );
        if ( !ValidPart( part ) )
        {
            continue;
        }

        const MeshTagPart &p = GetPartRec( part );
        m_GeomIDs.insert( p.m_GeomID );
        m_GeomCopySet.insert( std::pair< string, int >( p.m_GeomID, GeomCopyLookup( p.m_GeomID, p.m_CopyIndex ) ) );
    }
}

// Multiple blades of a prop are grouped together, but symmetrical propellers are numbered
// separately.  Symmetrical wings (and other Geoms with one main surface) are numbered together.
int MeshTagTable::GeomCopyLookup( const string &gid, int s ) const
{
    map< string, int >::const_iterator it = m_GeomNumMainSurfs.find( gid );
    if ( it != m_GeomNumMainSurfs.end() && it->second == 1 )
    {
        return 0;
    }
    return s;
}

int MeshTagTable::FindGNum( const string &gid ) const
{
    return std::distance( m_GeomIDs.begin(), m_GeomIDs.find( gid ) );
}

int MeshTagTable::FindGCNum( const string &gid, int s ) const
{
    return std::distance( m_GeomCopySet.begin(), m_GeomCopySet.find( std::pair< string, int >( gid, GeomCopyLookup( gid, s ) ) ) );
}

string MeshTagTable::GetSingleTagName( int tag, bool &found ) const
{
    found = true;
    if ( ValidPart( tag ) )
    {
        return GetPartRec( tag ).GetName();
    }

    int iss = tag - ( int )m_Parts.size() - 1;
    if ( iss >= 0 && iss < ( int )m_SubSurfs.size() )
    {
        return m_SubSurfs[ iss ].m_Name;
    }

    found = false;
    return string();
}

string MeshTagTable::GetSingleTagID( int tag, bool &found ) const
{
    found = true;
    if ( ValidPart( tag ) )
    {
        return GetPartRec( tag ).GetID();
    }

    int iss = tag - ( int )m_Parts.size() - 1;
    if ( iss >= 0 && iss < ( int )m_SubSurfs.size() )
    {
        return m_SubSurfs[ iss ].m_ID;
    }

    found = false;
    return string();
}

string MeshTagTable::GetPartName( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return string( "Error_Part" );
    }
    return GetPartRec( part ).GetName();
}

string MeshTagTable::GetPartID( int part ) const
{
    if ( !ValidPart( part ) )
    {
        return string( "Error_Part" );
    }
    return GetPartRec( part ).GetID();
}

string MeshTagTable::GetTagNames( const vector<int> & tags ) const
{
    if ( GetTag( tags ) == -1 )
    {
        return string( "Error_Tag" );
    }

    string comp_list;
    for ( int i = 0 ; i < ( int )tags.size() ; i++ )
    {
        if ( i > 0 )
        {
            comp_list += ",";
        }

        bool found;
        string name = GetSingleTagName( tags[i], found );
        if ( found )
        {
            comp_list += name;
        }
        else
        {
            comp_list += "Error_SubSurf";
        }
    }

    return comp_list;
}

string MeshTagTable::GetTagNames( int indx ) const
{
    if ( indx < ( int )m_TagKeys.size() && indx >= 0 )
    {
        return GetTagNames( m_TagKeys[indx] );
    }
    return string( "Error_Tag" );
}

vector < string > MeshTagTable::GetVecTagIDs( const vector<int>& tags ) const
{
    vector < string > comp_vec;

    if ( GetTag( tags ) == -1 )
    {
        comp_vec.push_back( "Error_Tag" );
        return comp_vec;
    }

    for ( int i = 0; i < ( int )tags.size(); i++ )
    {
        bool found;
        string id = GetSingleTagID( tags[i], found );
        if ( found )
        {
            comp_vec.push_back( id );
        }
        else
        {
            comp_vec.push_back( "Error_SubSurf" );
        }
    }

    return comp_vec;
}

vector < string > MeshTagTable::GetVecTagIDs( int indx ) const
{
    if ( indx < ( int )m_TagKeys.size() && indx >= 0 )
    {
        return GetVecTagIDs( m_TagKeys[indx] );
    }
    return vector < string >();
}

string MeshTagTable::GetTagIDs( const vector<int>& tags ) const
{
    vector < string > tag_vec = GetVecTagIDs( tags );
    string comp_list;

    for ( int i = 0; i < ( int )tag_vec.size(); i++ )
    {
        if ( i > 0 )
        {
            comp_list += ',';
        }
        comp_list += tag_vec[i];
    }
    return comp_list;
}

string MeshTagTable::GetTagIDs( int indx ) const
{
    if ( indx < ( int )m_TagKeys.size() && indx >= 0 )
    {
        return GetTagIDs( m_TagKeys[indx] );
    }
    return string( "Error_Tag" );
}

int MeshTagTable::GetTag( const vector<int> & tags ) const
{
    map< vector<int>, int >::const_iterator mi = m_SingleTagMap.find( tags );

    if ( mi != m_SingleTagMap.end() )
    {
        return mi->second;
    }
    return -1;
}

int MeshTagTable::GetPart( const vector<int> & tags )
{
    if ( !tags.empty() )
    {
        return tags[0];
    }
    return -1;
}

int MeshTagTable::GetPart( int tag ) const
{
    map< int, int >::const_iterator it = m_KeyIndex.find( tag );
    if ( it != m_KeyIndex.end() )
    {
        return GetPart( m_TagKeys[ it->second ] );
    }
    return -1;
}

vector< int > MeshTagTable::GetTagKey( int tag ) const
{
    map< int, int >::const_iterator it = m_KeyIndex.find( tag );
    if ( it != m_KeyIndex.end() )
    {
        return m_TagKeys[ it->second ];
    }
    return vector< int > { -1 };
}

vector< int > MeshTagTable::GetAllTags() const
{
    vector< int > ret;
    ret.reserve( m_TagKeys.size() );

    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        ret.push_back( GetTag( m_TagKeys[i] ) );
    }
    return ret;
}

bool MeshTagTable::MatchAnyPart( const vector < int > & tags, const vector < int > &parts )
{
    if ( !tags.empty() )
    {
        return Contains( parts, tags[0] );
    }
    return false;
}

bool MeshTagTable::MatchAnyPart( int singletag, const vector < int > &parts ) const
{
    map< int, int >::const_iterator it = m_KeyIndex.find( singletag );
    if ( it != m_KeyIndex.end() )
    {
        return MatchAnyPart( m_TagKeys[ it->second ], parts );
    }
    return false;
}

bool MeshTagTable::MatchPartAndTag( const vector < int > & tags, int part, int tag )
{
    if ( !tags.empty() && tags[0] == part )
    {
        return Contains( tags, tag );
    }
    return false;
}

bool MeshTagTable::MatchPartAndTag( int singletag, int part, int tag ) const
{
    map< int, int >::const_iterator it = m_KeyIndex.find( singletag );
    if ( it != m_KeyIndex.end() )
    {
        return MatchPartAndTag( m_TagKeys[ it->second ], part, tag );
    }
    return false;
}

bool MeshTagTable::ExistPartAndTag( int part, int tag ) const
{
    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        if ( MatchPartAndTag( m_TagKeys[i], part, tag ) )
        {
            return true;
        }
    }
    return false;
}

// The parts any tag reaches, in order.  A part whose subsurfaces cover it completely has no
// combo of its own, and is listed all the same.
void MeshTagTable::MakePartList( vector < int > & partvec ) const
{
    set< int > partset;
    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        if ( !m_TagKeys[i].empty() )
        {
            partset.insert( m_TagKeys[i][0] );
        }
    }

    partvec.assign( partset.begin(), partset.end() );
}

// The Geom ID and surface of each listed part.  A part that is not a Geom surface has no
// surface: -1.
void MeshTagTable::GetPartData( vector < string > &gidvec, vector < int > &partvec, vector < int > &surfvec ) const
{
    gidvec.clear();
    partvec.clear();
    surfvec.clear();

    vector < int > parts;
    MakePartList( parts );

    for ( int i = 0 ; i < ( int )parts.size() ; i++ )
    {
        int part = parts[i];
        int sn = -1;
        string gid;

        if ( ValidPart( part ) )
        {
            const MeshTagPart &p = GetPartRec( part );
            gid = p.m_GeomID;
            if ( p.m_Kind == MeshTagPart::SURF )
            {
                sn = p.m_SurfNum;
            }
        }

        gidvec.push_back( gid );
        partvec.push_back( part );
        surfvec.push_back( sn );
    }
}

vector < int > MeshTagTable::GetHingeParts( int ihinge ) const
{
    vector < string > gidvec;
    vector < int > partvec;
    vector < int > surfvec;
    GetPartData( gidvec, partvec, surfvec );

    vector < int > descpart;
    const vector < string > &descendants = m_Hinges[ ihinge ].m_DescendantIDs;
    for ( int ides = 0; ides < ( int )descendants.size(); ides++ )
    {
        for ( int i = 0; i < ( int )gidvec.size(); i++ )
        {
            if ( gidvec[i] == descendants[ ides ] )
            {
                descpart.push_back( partvec[i] );
            }
        }
    }
    return descpart;
}

//==== Write Key File ====//
void MeshTagTable::WriteVSPGEOMKeyFile( const string & file_name, vector < string > &all_fnames ) const
{
    // figure out basename
    string base_name = GetBasename( file_name );
    string key_name = base_name + ".vkey";

    FILE* fid = fopen( key_name.c_str(), "w" );
    if ( !fid )
    {
        return;
    }

    all_fnames.push_back( key_name );

    // The parts any tag reaches.  The count in the header and the lines below must agree --
    // the reader takes the header at its word and reads exactly that many.
    vector < int > allparts;
    MakePartList( allparts );

    vector < int > partvec;
    partvec.reserve( allparts.size() );
    for ( int i = 0 ; i < ( int )allparts.size() ; i++ )
    {
        if ( ValidPart( allparts[i] ) )
        {
            partvec.push_back( allparts[i] );
        }
    }

    int npart = partvec.size();

    // Write Out Header Information
    fprintf( fid, "# VSPGEOM v3 Tag Key File\n" );
    fprintf( fid, "%s\n", file_name.c_str() ); // Write out the file that this key information is for

    fprintf( fid, "%d\n", npart );
    fprintf( fid, "\n" );

    fprintf( fid, "# part#,geom#,surf#,gname,gid,thick,plate,copy#,geomcopy#\n" );

    for ( int i = 0 ; i < npart ; i++ )
    {
        int part = partvec[i];
        const MeshTagPart &p = GetPartRec( part );

        // A part that is not a Geom surface -- a CFDMesh wake, the symmetry plane, the far
        // field -- has no surface number.  It is written as zero, not left empty: the reader
        // splits this line on commas with strtok, which runs empty fields together.
        int snum = 0;
        if ( p.m_Kind == MeshTagPart::SURF )
        {
            snum = p.m_SurfNum;
        }

        int gnum = FindGNum( p.m_GeomID );

        int plate = p.m_PlateNum + 1; // (-1=S, 0=V,C, 1=H) + 1
        int gcnum = FindGCNum( p.m_GeomID, p.m_CopyIndex );

        if ( p.m_SurfType != vsp::NORMAL_SURF && plate != 0 )  // Not NORMAL and Not a S -- i.e. WING and C
        {
            plate = 3;
        }
        // At this point, plate = 0 = S, 1 = V, 2 = H, 3 = C

        // Write tag number and surface list to file
        fprintf( fid, "%d,%d,%d,%s,%s,%d,%d,%d,%d\n", part, gnum, snum, p.GetKeyName().c_str(), p.m_GeomID.c_str(),
                 ( int )p.m_Thick, plate, p.m_CopyIndex + 1, gcnum + 1 );
    }

    fprintf( fid, "\n" );
    fprintf( fid, "%d\n", ( int )( m_SingleTagMap.size() - 1 ) ); // Total number of tags ( the minus 1 is from the dummy tags )
    fprintf( fid, "\n" );

    fprintf( fid, "# tag#,part#,ssname1,ssname2,...,ssid1,ssid2,...\n" );

    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        const vector < int > &key = m_TagKeys[i];

        string ssnames;
        string ssids;
        for ( int k = 1 ; k < ( int )key.size() ; k++ )
        {
            bool found;
            string name = GetSingleTagName( key[k], found );
            if ( !found )
            {
                name = "Error_SubSurf";
            }
            string id = GetSingleTagID( key[k], found );
            if ( !found )
            {
                id = "Error_SubSurf";
            }
            ssnames += "," + name;
            ssids += "," + id;
        }

        // Write tag number and surface list to file
        fprintf( fid, "%d,%d%s%s\n", GetTag( key ), GetPart( key ), ssnames.c_str(), ssids.c_str() );
    }
    fclose( fid );
}

//==== Write Key File ====//
void MeshTagTable::WriteTKeyFile( const string & file_name ) const
{
    // figure out basename
    string base_name = GetBasename( file_name );
    string key_name = base_name + ".tkey";

    FILE* fid = fopen( key_name.c_str(), "w" );
    if ( !fid )
    {
        return;
    }

    // Write Out Header Information
    fprintf( fid, "# VSP Tag Key File\n" );
    fprintf( fid, "%s\n", file_name.c_str() ); // Write out the file that this key information is for
    fprintf( fid, "%d\n", ( int )( m_SingleTagMap.size() - 1 ) ); // Total number of tags ( the minus 1 is from the dummy tags )
    fprintf( fid, "\n" );

    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        // Write tag number and surface list to file
        fprintf( fid, "%d,%s\n", GetTag( m_TagKeys[i] ), GetTagNames( m_TagKeys[i] ).c_str() );
    }

    fclose( fid );
}

void MeshTagTable::WriteNascartKeyFile( const string & filename ) const
{
    if ( filename.size() == 0 )
    {
        return;
    }

    FILE* fp = fopen( filename.c_str(), "w" );

    if ( fp )
    {
        fprintf( fp, "Color Name            BCType\n" );

        for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
        {
            fprintf( fp, "%d.0  %s  0\n", GetTag( m_TagKeys[i] ), GetTagNames( m_TagKeys[i] ).c_str() );
        }

        fclose( fp );
    }
}

void MeshTagTable::WriteTagFiles( const string & file_name, const string & subdir, MeshTagFaceWriter &faces,
                                  vector < string > &all_fnames ) const
{
    vector < int > partvec;
    MakePartList( partvec );

    int ntagfile = 0;
    int ncsffile = 0;
    for ( int ipart = 0; ipart < ( int )partvec.size(); ipart++ )
    {
        for ( int iss = 0; iss < ( int )m_SubSurfs.size(); iss++ )
        {
            if ( ExistPartAndTag( partvec[ ipart ], GetSubSurfTag( iss ) ) )
            {
                ntagfile++;

                if ( m_SubSurfs[iss].m_Type == vsp::SS_CONTROL )
                {
                    ncsffile++;
                }
            }
        }
    }

    // Every hinge in the model, whether its components were meshed or not.
    int nhingefile = m_Hinges.size();
    ntagfile += nhingefile;

    if ( ntagfile == 0 )
    {
        return;
    }

    string base_name = GetBasename( file_name );

    string base_path, base_fname;
    GetPathFile( base_name, base_path, base_fname );

    string list_base = base_name;
    string file_dir = base_path + "/";
    if ( !subdir.empty() )
    {
        file_dir = base_path + "/" + subdir;
        MakeDirectory( file_dir );
        list_base = file_dir + base_fname;
    }

    string taglist_name = list_base + ".ALL.taglist";
    string csf_taglist_name = list_base + ".ControlSurfaces.taglist";
    string hinge_taglist_name = list_base + ".Hinges.taglist";

    StringUtil::change_space_to_underscore( base_fname );
    string base_path_nospace = file_dir + base_fname;

    FILE* taglist_fid = fopen( taglist_name.c_str(), "w" );
    FILE* csf_taglist_fid = nullptr;
    if ( ncsffile > 0 )
    {
        csf_taglist_fid = fopen( csf_taglist_name.c_str(), "w" );
    }

    FILE* hinge_taglist_fid = nullptr;
    if ( nhingefile > 0 )
    {
        hinge_taglist_fid = fopen( hinge_taglist_name.c_str(), "w" );
    }

    if ( taglist_fid )
    {
        all_fnames.push_back( taglist_name );

        fprintf( taglist_fid, "%d\n", ntagfile );

        if ( csf_taglist_fid )
        {
            all_fnames.push_back( csf_taglist_name );
            fprintf( csf_taglist_fid, "%d\n", ncsffile );
        }

        for ( int ipart = 0; ipart < ( int )partvec.size(); ipart++ )
        {
            int part = partvec[ ipart ];

            for ( int iss = 0; iss < ( int )m_SubSurfs.size(); iss++ )
            {
                int tag = GetSubSurfTag( iss );

                if ( ExistPartAndTag( part, tag ) )
                {
                    string gname;
                    if ( ValidPart( part ) )
                    {
                        gname = GetPartRec( part ).GetTagFileName();
                    }
                    StringUtil::change_space_to_underscore( gname );

                    string tname = m_SubSurfs[iss].m_Name;
                    StringUtil::change_space_to_underscore( tname );

                    string ptagname = gname + "_" + tname;

                    string tagfile_name = base_path_nospace + "." + ptagname + ".tag";
                    string tagfile_localname = base_fname + "." + ptagname;

                    fprintf( taglist_fid, "%s\n", tagfile_localname.c_str() );

                    if ( csf_taglist_fid && m_SubSurfs[iss].m_Type == vsp::SS_CONTROL )
                    {
                        fprintf( csf_taglist_fid, "%s\n", tagfile_localname.c_str() );
                    }

                    FILE* fid = fopen( tagfile_name.c_str(), "w" );
                    if ( fid )
                    {
                        all_fnames.push_back( tagfile_name );
                        faces.WritePartTag( fid, part, tag );
                        fclose( fid );
                    }
                }
            }
        }
        if ( csf_taglist_fid )
        {
            fclose( csf_taglist_fid );
        }

        if ( hinge_taglist_fid )
        {
            all_fnames.push_back( hinge_taglist_name );
            fprintf( hinge_taglist_fid, "%d\n", nhingefile );
        }

        for ( int ihinge = 0; ihinge < nhingefile; ihinge++ )
        {
            // The taglist records the space-substituted name, so the file is written under that
            // same name and under the space-substituted path.
            string hingename = m_Hinges[ ihinge ].m_Name + "_Hinge";
            StringUtil::change_space_to_underscore( hingename );

            string tagfile_name = base_path_nospace + "." + hingename + ".tag";
            string tagfile_localname = base_fname + "." + hingename;

            fprintf( taglist_fid, "%s\n", tagfile_localname.c_str() );

            if ( hinge_taglist_fid )
            {
                fprintf( hinge_taglist_fid, "%s\n", tagfile_localname.c_str() );
            }

            FILE* fid = fopen( tagfile_name.c_str(), "w" );
            if ( fid )
            {
                all_fnames.push_back( tagfile_name );
                faces.WriteParts( fid, GetHingeParts( ihinge ) );
                fclose( fid );
            }
        }
        if ( hinge_taglist_fid )
        {
            fclose( hinge_taglist_fid );
        }

        fclose( taglist_fid );
    }
    else
    {
        // These two were opened before the block above, so they are closed even when the main
        // list could not be opened.
        if ( csf_taglist_fid )
        {
            fclose( csf_taglist_fid );
        }
        if ( hinge_taglist_fid )
        {
            fclose( hinge_taglist_fid );
        }
    }
}

void MeshTagTable::WriteControlSurfaceFile( const string & file_name, vector < string > &all_fnames ) const
{
    string base_name = GetBasename( file_name );
    string csf_name = base_name + ".csf";

    string base_path, base_fname;
    GetPathFile( base_name, base_path, base_fname );
    StringUtil::change_space_to_underscore( base_fname );

    FILE* csf_file = fopen( csf_name.c_str(), "w" );
    if ( !csf_file )
    {
        return;
    }

    all_fnames.push_back( csf_name );

    vector < int > partvec;
    MakePartList( partvec );

    int ncsurf = 0;
    for ( int ipart = 0; ipart < ( int )partvec.size(); ipart++ )
    {
        if ( ValidPart( partvec[ ipart ] ) )
        {
            ncsurf += GetPartRec( partvec[ ipart ] ).m_ControlSurfs.size();
        }
    }

    int nhinge = m_Hinges.size();

    fprintf( csf_file, "%d Control Surfaces\n", ncsurf + nhinge );

    for ( int ipart = 0; ipart < ( int )partvec.size(); ipart++ )
    {
        int part = partvec[ ipart ];
        if ( !ValidPart( part ) )
        {
            continue;
        }
        const MeshTagPart &p = GetPartRec( part );

        for ( int ics = 0; ics < ( int )p.m_ControlSurfs.size(); ics++ )
        {
            const MeshTagControlSurf &cs = p.m_ControlSurfs[ ics ];

            string vspaero_name = p.m_GeomName + "_Surf" + std::to_string( cs.m_CopyIndex ) + "_" + cs.m_Name;

            fprintf( csf_file, "CSurf ID:     %s\n", cs.m_ID.c_str() );
            fprintf( csf_file, "CSurf Name:   %s\n", cs.m_Name.c_str() );
            fprintf( csf_file, "Geom ID:      %s\n", p.m_GeomID.c_str() );
            fprintf( csf_file, "Geom Name:    %s\n", p.m_GeomName.c_str() );
            fprintf( csf_file, "VSPAERO Name: %s\n", vspaero_name.c_str() );

            string gname = p.m_GeomName;
            StringUtil::change_space_to_underscore( gname );
            string csname = cs.m_Name;
            StringUtil::change_space_to_underscore( csname );

            string tagfile_name = base_fname + "." + gname + "_Surf" + std::to_string( p.m_SurfNum ) + "_" + csname;

            fprintf( csf_file, "Tagfile Name: %s\n", tagfile_name.c_str() );
            fprintf( csf_file, "Surface #:    %d\n", p.m_SurfNum );
            fprintf( csf_file, "Part #:       %d\n", part );

            if ( cs.m_SurfSide == vsp::SS_CONTROL_UPPER_SURF )
            {
                fprintf( csf_file, "1 Upper\n" );
            }
            else if ( cs.m_SurfSide == vsp::SS_CONTROL_LOWER_SURF )
            {
                fprintf( csf_file, "1 Lower\n" );
            }
            else
            {
                fprintf( csf_file, "2 Both\n" );
            }

            for ( int ihinge = 0; ihinge < ( int )cs.m_HingeLines.size(); ihinge++ )
            {
                const MeshTagHingeLine &hl = cs.m_HingeLines[ ihinge ];
                fprintf( csf_file, "2 Hinge UV\n" );
                fprintf( csf_file, "%16.10g %16.10g\n", hl.m_StartUV.x(), hl.m_StartUV.y() );
                fprintf( csf_file, "%16.10g %16.10g\n", hl.m_EndUV.x(), hl.m_EndUV.y() );

                fprintf( csf_file, "%d Boundary UV\n", ( int )hl.m_BoundaryUV.size() );
                for ( int j = 0; j < ( int )hl.m_BoundaryUV.size(); j++ )
                {
                    fprintf( csf_file, "%16.10g %16.10g\n", hl.m_BoundaryUV[j].x(), hl.m_BoundaryUV[j].y() );
                }
            }

            for ( int ihinge = 0; ihinge < ( int )cs.m_HingeLines.size(); ihinge++ )
            {
                const MeshTagHingeLine &hl = cs.m_HingeLines[ ihinge ];
                fprintf( csf_file, "2 Hinge XYZ\n" );
                fprintf( csf_file, "%16.10g %16.10g %16.10g\n", hl.m_StartXYZ.x(), hl.m_StartXYZ.y(), hl.m_StartXYZ.z() );
                fprintf( csf_file, "%16.10g %16.10g %16.10g\n", hl.m_EndXYZ.x(), hl.m_EndXYZ.y(), hl.m_EndXYZ.z() );

                fprintf( csf_file, "%d Boundary XYZ\n", ( int )hl.m_BoundaryXYZ.size() );
                for ( int j = 0; j < ( int )hl.m_BoundaryXYZ.size(); j++ )
                {
                    const vec3d &x = hl.m_BoundaryXYZ[j];
                    fprintf( csf_file, "%16.10g %16.10g %16.10g\n", x.x(), x.y(), x.z() );
                }
            }
        }
    }

    for ( int ihinge = 0; ihinge < nhinge; ihinge++ )
    {
        const MeshTagHinge &h = m_Hinges[ ihinge ];

        string tagfile_localname = base_fname + "." + h.m_Name + "_Hinge";
        string vspaero_name = h.m_Name + "_Hinge";

        fprintf( csf_file, "CSurf ID:     NONE\n" );
        fprintf( csf_file, "CSurf Name:   NA\n" );
        fprintf( csf_file, "Geom ID:      %s\n", h.m_GeomID.c_str() );
        fprintf( csf_file, "Geom Name:    %s\n", h.m_Name.c_str() );
        fprintf( csf_file, "VSPAERO Name: %s\n", vspaero_name.c_str() );

        fprintf( csf_file, "Tagfile Name: %s\n", tagfile_localname.c_str() );
        fprintf( csf_file, "Surface #:    0\n" ); // indexes from 0
        fprintf( csf_file, "Part #:       0\n" ); // indexes from 1

        fprintf( csf_file, "1 Hinge\n" );

        fprintf( csf_file, "0 Hinge UV\n" );
        fprintf( csf_file, "0 Boundary UV\n" );

        fprintf( csf_file, "2 Hinge XYZ\n" );
        fprintf( csf_file, "%16.10g %16.10g %16.10g\n", h.m_Start.x(), h.m_Start.y(), h.m_Start.z() );
        fprintf( csf_file, "%16.10g %16.10g %16.10g\n", h.m_End.x(), h.m_End.y(), h.m_End.z() );

        fprintf( csf_file, "0 Boundary XYZ\n" );
    }

    fclose( csf_file );
}
