//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// SubSurfaceMgr.cpp:
// Alex Gary
//
//////////////////////////////////////////////////////////////////////

#include "SubSurfaceMgr.h"
#include "Vehicle.h"
#include "StlHelper.h"
#include "FileUtil.h"
#include "VehicleMgr.h"
#include "APIDefines.h"
#include "Parm.h"
#include <algorithm>
#include <cstdio>
#include <exception>
#include <iterator>

using std::vector;
using std::string;
using std::map;

SubSurfaceMgrSingleton::SubSurfaceMgrSingleton()
{
    m_CurrSurfInd = -1;
    ClearTagMaps();
}

SubSurfaceMgrSingleton::~SubSurfaceMgrSingleton()
{
}


//==== Get the geom pointer matching a given comp_id ====//
Geom* SubSurfaceMgrSingleton::GetGeom( const string &comp_id )
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        return nullptr;
    }

    return veh->FindGeom( comp_id );
}

void SubSurfaceMgrSingleton::SetCurrSubSurfInd( int index )
{
    m_CurrSurfInd = index;
}

//==== Get copy of sub surfaces from geom by id and surf number ====//
vector< SubSurface*> SubSurfaceMgrSingleton::GetSubSurfs( const string& comp_id, int surfnum )
{
    vector< SubSurface* > ret_vec;

    Geom* geom = GetGeom( comp_id );
    if ( !geom )
    {
        return ret_vec;
    }

    if ( geom->isNonSurfaceType() )
    {
        return ret_vec;
    }

    int imain = geom->GetMainSurfID( surfnum );

    if ( imain < 0 )
    {
        return ret_vec;
    }

    vector< SubSurface* > all_vec;
    all_vec = geom->GetSubSurfVec();

    for ( int i = 0; i < all_vec.size(); i++ )
    {
        if ( all_vec[i]->m_MainSurfIndx() == -1 || imain == all_vec[i]->m_MainSurfIndx() )
        {
            ret_vec.push_back( all_vec[i] );
        }
    }

    return ret_vec;
}

//==== Get copy of sub surfaces from geom by id ====//
vector< SubSurface*> SubSurfaceMgrSingleton::GetSubSurfs( const string& comp_id )
{
    vector< SubSurface* > ret_vec;

    Geom* geom = GetGeom( comp_id );
    if ( !geom )
    {
        return ret_vec;
    }

    return geom->GetSubSurfVec();
}

//==== Get the sub surfaces from all geoms ====//
vector< SubSurface* > SubSurfaceMgrSingleton::GetSubSurfs()
{
    vector< SubSurface* > ret_vec;
    Vehicle* veh = VehicleMgr.GetVehicle();
    if( !veh )
    {
        return ret_vec;
    }

    vector<Geom*> geoms = veh->FindGeomVec( veh->GetGeomVec() );
    for ( int i = 0 ; i < ( int )geoms.size() ; i++ )
    {
        const vector< SubSurface* > SubSurfVec = geoms[i]->GetSubSurfVec();
        for ( int j = 0 ; j < ( int )SubSurfVec.size() ; j++ )
        {
            ret_vec.push_back( SubSurfVec[j] );
        }
    }

    return ret_vec;
}

//==== Get subsurface pointer from subsurface id ====//
SubSurface* SubSurfaceMgrSingleton::GetSubSurf( const string& subsurf_id )
{
    SubSurface* ret_ptr = nullptr;
    Vehicle* veh = VehicleMgr.GetVehicle();
    if( !veh )
    {
        return ret_ptr;
    }

    vector<Geom*> geoms = veh->FindGeomVec( veh->GetGeomVec() );
    for ( int i = 0 ; i < ( int )geoms.size() ; i++ )
    {
        const vector< SubSurface* > SubSurfVec = geoms[i]->GetSubSurfVec();
        for ( int j = 0 ; j < ( int )SubSurfVec.size() ; j++ )
        {
            if( SubSurfVec[j]->GetID() == subsurf_id )
            {
                ret_ptr = SubSurfVec[j];
            }
        }
    }

    return ret_ptr;
}

// Numbered by group, from one: a group every kind has by the subsurface's place, the group of a kind among that
// kind.
void SubSurfaceMgrSingleton::ReSuffixGroupNames( const string& comp_id )
{
    vector< SubSurface* > ss_vec = GetSubSurfs( comp_id );

    unordered_map< string, int > group_count;

    for ( int i = 0; i < ( int )ss_vec.size() ; i++ )
    {
        ss_vec[i]->SetGroupDisplaySuffixes( group_count );
    }
}

//==== Manage Tag Maps ====//
void SubSurfaceMgrSingleton::ClearTagMaps()
{
    PartialClearTagMaps();

    m_TagCombos.clear();
    m_TagNames.clear();
    m_TagIDs.clear();
    m_CompNames.clear();
    m_CompIDs.clear();
    m_CompThick.clear();
    m_CompTypes.clear();
    m_CompPlate.clear();
    m_CompCopyIndex.clear();
    m_CompWmin.clear();
    m_CompUscale.clear();
    m_CompWscale.clear();
}

void SubSurfaceMgrSingleton::PartialClearTagMaps()
{
    m_TagCombos.clear();
    m_SingleTagMap.clear();

    // Add Dummy tag combo for meshes with no tags
    // so there will a draw object for them
    vector<int> dummy_tags;
    dummy_tags.resize( 10, 9999 );
    m_SingleTagMap[dummy_tags] = -1;
}

//==== Set the tag number for each sub-surface of all Geoms ====//
void SubSurfaceMgrSingleton::SetSubSurfTags( int tag_offset )
{
    // tag_offset should be the number of total components in mesh

    vector< SubSurface* > sub_surfs = GetSubSurfs();
    for ( int i = 0 ; i < ( int )sub_surfs.size() ; i++ )
    {
        sub_surfs[i]->m_Tag = tag_offset + i + 1;
        // map tag number to surface name
        m_TagNames[sub_surfs[i]->m_Tag] = sub_surfs[i]->GetName();
        m_TagIDs[sub_surfs[i]->m_Tag] = sub_surfs[i]->GetID();
    }
}

void SubSurfaceMgrSingleton::BuildCompNameMap()
{
    for ( int i = 0 ; i < ( int )m_CompNames.size() ; i++ )
    {
        m_TagNames[i + 1] = m_CompNames[i];
    }

    // Keys 1 - m_CompNames.size() should be empty since SetSubSurfTags
    // should have been called with the appropriate offset
}

void SubSurfaceMgrSingleton::BuildCompIDMap()
{
    for ( int i = 0; i < (int)m_CompIDs.size(); i++ )
    {
        m_TagIDs[i + 1] = m_CompIDs[i];
    }
}

//==== Custom Sorting Function ====//
bool vector_sort( const vector<int>& a, const vector<int>& b )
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

void SubSurfaceMgrSingleton::BuildSingleTagMap()
{
    m_TagKeys.clear();
    for ( set< vector<int> >::iterator s_iter = m_TagCombos.begin() ; s_iter != m_TagCombos.end() ; ++s_iter )
    {
        m_TagKeys.push_back( *s_iter );
    }

    // Sort tag combos by length then if same size sort by tag order
    sort( m_TagKeys.begin(), m_TagKeys.end(),
          vector_sort );

    // Map tag combos to single tag number
    for ( int i = 0; i < ( int )m_TagKeys.size() ; i++ )
    {
        // If a tag key only has one tag, check to see if the name contains
        // "Wake". If this is true, then this is a wake from CFDMesh and
        // it should be assigned a tag number greater than 100 for
        // CBAero

        if ( m_TagKeys[i].size() == 1 && string::npos != m_TagNames[ m_TagKeys[i][0] ].find( "Wake" ) )
        {
            m_SingleTagMap[m_TagKeys[i]] = i + 1 + 1000;
        }
        else
        {
            m_SingleTagMap[m_TagKeys[i]] = i + 1;
        }
    }

    // Build m_GeomIDs set to have unique integer index instead of GeomID.
    // Build m_GeomCopySet to have unique integer index for GeomID,symmetry pair.
    m_GeomIDs.clear();
    m_GeomCopySet.clear();
    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        string id_list = GetTagIDs( m_TagKeys[i] );
        int pos = id_list.find_first_of( "_" );
        string g = id_list.substr( 0, pos );
        m_GeomIDs.insert( g );

        int part = GetPart( m_TagKeys[i] );

        int copyindex = m_CompCopyIndex[ part - 1 ];

        // This resets copyindex for any geom with only one main surface.  This is usually the case.
        // Consequently, geomcopy# will follow geom# except when there are multiple main surfaces (propellers).
        // This provides a numbering where multiple blades of a prop are grouped together, but symmetrical propellers
        // are numbered separately.  However, symmetrical wings (and other nmain==1 geoms) are numbered together.
        // This substitution needs to be done every place we insert (here) or lookup based on copyindex.
        Geom *geom = VehicleMgr.GetVehicle()->FindGeom( g );
        if ( geom )
        {
            if ( geom->GetNumMainSurfs() == 1 )
            {
                copyindex = 0;
            }
        }

        m_GeomCopySet.insert( std::pair< string, int >( g, copyindex ) );
    }
}

int SubSurfaceMgrSingleton::FindGNum( const string &gid )
{
    int pos = gid.find_first_of( "_" );
    string g = gid.substr( 0, pos );

    int gnum = distance( m_GeomIDs.begin(), m_GeomIDs.find( g ) );

    return gnum;
}

int SubSurfaceMgrSingleton::FindGCNum( const string &gid, int s )
{
    // This resets copyindex for any geom with only one main surface.  This is usually the case.
    // Consequently, geomcopy# will follow geom# except when there are multiple main surfaces (propellers).
    // This provides a numbering where multiple blades of a prop are grouped together, but symmetrical propellers
    // are numbered separately.  However, symmetrical wings (and other nmain==1 geoms) are numbered together.
    // This substitution needs to be done every place we insert or lookup (here) based on copyindex.
    Geom *g = VehicleMgr.GetVehicle()->FindGeom( gid );
    if ( g )
    {
        if ( g->GetNumMainSurfs() == 1 )
        {
            s = 0;
        }
    }

    int gsnum = distance( m_GeomCopySet.begin(), m_GeomCopySet.find( std::pair< string, int >( gid, s ) ) );

    // printf( "%d = FindGCNum( %s, %d)\n", gsnum, gid.c_str(), s );
    return gsnum;
}

//==== Write Key File ====//
void SubSurfaceMgrSingleton::WriteVSPGEOMKeyFile( const string & file_name )
{
    // figure out basename
    string base_name = GetBasename( file_name );
    string key_name = base_name + ".vkey";

    FILE* fid = fopen( key_name.c_str(), "w" );
    if ( !fid )
    {
        return;
    }

    vector < int > partvec;
    MakePartList( partvec );

    // A part indexes the component arrays as part - 1.  Anything that does not is dropped
    // here, before the count is taken, so that the number written in the header and the
    // number of lines written below cannot disagree -- the reader takes the header at its
    // word and reads exactly that many.
    vector < int > goodparts;
    goodparts.reserve( partvec.size() );
    for ( int i = 0 ; i < ( int )partvec.size() ; i++ )
    {
        if ( partvec[i] >= 1 && partvec[i] <= ( int )m_CompThick.size() )
        {
            goodparts.push_back( partvec[i] );
        }
    }
    partvec = goodparts;

    int npart = partvec.size();

    // Write Out Header Information
    fprintf( fid, "# VSPGEOM v3 Tag Key File\n" );
    fprintf( fid, "%s\n", file_name.c_str() ); // Write out the file that this key information is for

    fprintf( fid, "%d\n", npart );
    fprintf( fid, "\n" );

    fprintf( fid, "# part#,geom#,surf#,gname,gid,thick,plate,copy#,geomcopy#\n" );


    // Walk the parts themselves.
    //
    // This used to walk the tag combos and keep the ones holding a single tag, on the
    // assumption that every part owns some triangle carrying no subsurface.  A model whose
    // subsurfaces cover a component completely has no such triangle, and that part went
    // undeclared here while the tag section below still referred to it.  Nothing about a part
    // requires a bare triangle to exist, so nothing here asks for one.
    for ( int i = 0 ; i < npart ; i++ )
    {
        int part = partvec[i];

        string gname, snum;
        SplitCompName( GetPartName( part ), gname, snum );

        // A part whose name carries no _Surf token has no surface number -- a CFDMesh wake,
        // the symmetry plane and the far field are all named that way.  The field is written
        // as zero rather than left empty, because the reader splits this line on commas with
        // strtok, which runs empty fields together and would shift every later field along.
        // Zero is what the reader already made of the value it used to be given here, which
        // was a fragment of the name rather than a number at all.
        if ( snum.empty() )
        {
            snum = "0";
        }

        string gid_bare = BareGeomID( GetPartID( part ) );

        // Lookup Geom number
        int gnum = FindGNum( gid_bare );

        int thickthin = m_CompThick[ part - 1 ];

        int plate = m_CompPlate[ part - 1] + 1; // (-1=S, 0=V,C, 1=H) + 1
        int copyindex = m_CompCopyIndex[ part - 1 ];
        int gcnum = FindGCNum( gid_bare, copyindex );
        int type = m_CompTypes[ part - 1];

        if ( type != vsp::NORMAL_SURF && plate != 0 )  // Not NORMAL and Not a S -- i.e. WING and C
        {
            plate = 3;
        }
        // At this point, plate = 0 = S, 1 = V, 2 = H, 3 = C

        // Write tag number and surface list to file
        fprintf( fid, "%d,%d,%s,%s,%s,%d,%d,%d,%d\n", part, gnum, snum.c_str(), gname.c_str(), gid_bare.c_str(), thickthin, plate, copyindex + 1, gcnum + 1 );
    }

    fprintf( fid, "\n" );
    fprintf( fid, "%d\n", (int)( m_SingleTagMap.size() - 1 ) ); // Total number of tags ( the minus 1 is from the dummy tags )
    fprintf( fid, "\n" );

    fprintf( fid, "# tag#,part#,ssname1,ssname2,...,ssid1,ssid2,...\n" );

    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        int tag = GetTag( m_TagKeys[i] );
        int part = GetPart( m_TagKeys[i] );

        string comp_list = GetTagNames( m_TagKeys[i] );

        string ssnames, ssids;

        // Find position of first comma
        int cpos = comp_list.find( "," );
        if ( cpos != std::string::npos )
        {
            ssnames = comp_list.substr( cpos );
        }

        string id_list = GetTagIDs( m_TagKeys[i] );

        // Find position of first comma
        cpos = id_list.find( "," );
        if ( cpos != std::string::npos )
        {
            ssids = id_list.substr( cpos );
        }

        // Write tag number and surface list to file
        fprintf( fid, "%d,%d", tag, part );

        // Write subsurface information if there is any
        if( !ssnames.empty() )
        {
            // ssnames and ssids have leading commas
            fprintf( fid, "%s%s\n", ssnames.c_str(), ssids.c_str() );
        }
        else
        {
            fprintf( fid, "\n" );
        }
    }
    fclose( fid );
}

//==== Write Key File ====//
void SubSurfaceMgrSingleton::WriteTKeyFile(const string & file_name )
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
    fprintf( fid, "%d\n", (int)( m_SingleTagMap.size() - 1 ) ); // Total number of tags ( the minus 1 is from the dummy tags )
    fprintf( fid, "\n" );

    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        string comp_list = GetTagNames( m_TagKeys[i] );
        int tag = GetTag( m_TagKeys[i] );

        // Write tag number and surface list to file
        fprintf( fid, "%d,%s\n", tag , comp_list.c_str() );

    }

    fclose( fid );

}

void SubSurfaceMgrSingleton::WriteNascartKeyFile( const string & filename )
{
    // Writes a Nascart Key File that is consistent between both CompGeom and CFDMesh

    if ( filename.size() == 0 ) { return; }

    FILE* fp = fopen( filename.c_str(), "w" );

    if ( fp )
    {
        fprintf( fp, "Color Name            BCType\n" );

        for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
        {
            string comp_list = GetTagNames( m_TagKeys[i] );
            int tag = GetTag( m_TagKeys[i] );
            fprintf( fp, "%d.0  %s  0\n", tag, comp_list.c_str() );
        }

        fclose( fp );
    }

}

string SubSurfaceMgrSingleton::GetPartName( int part )
{
    unordered_map< int, string >::iterator si = m_TagNames.find( part );

    if ( si == m_TagNames.end() )
    {
        return string( "Error_Part" );
    }

    return si->second;
}

string SubSurfaceMgrSingleton::GetPartID( int part )
{
    unordered_map< int, string >::iterator si = m_TagIDs.find( part );

    if ( si == m_TagIDs.end() )
    {
        return string( "Error_Part" );
    }

    return si->second;
}

void SubSurfaceMgrSingleton::SplitCompName( const string &str, string &gname, string &snum )
{
    string::size_type spos = str.find( "_Surf" );

    if ( spos == string::npos )
    {
        gname = str;
        snum.clear();
        return;
    }

    gname = str.substr( 0, spos );
    snum = str.substr( spos + 5 );
}

string SubSurfaceMgrSingleton::BareGeomID( const string &str )
{
    string::size_type spos = str.find( "_Surf" );

    string gid = str.substr( 0, spos );         // npos takes the whole string

    return gid.substr( 0, std::min( gid.size(), ( string::size_type )vsp::ID_LENGTH_PARMCONTAINER ) );
}

string SubSurfaceMgrSingleton::GetTagNames( const vector<int> & tags )
{
    string comp_list;
    unordered_map< int, string >::iterator si;

    int tag = GetTag( tags );

    if ( tag == -1 )
    {
        comp_list = "Error_Tag";
        return comp_list;
    }
    else
    {
        for ( int i = 0 ; i < ( int )tags.size() ; i++ )
        {
            si = m_TagNames.find( tags[i] );

            if ( si == m_TagNames.end() )
            {
                comp_list += ",Error_SubSurf";
            }
            else if ( si != m_TagNames.end() )
            {
                comp_list += "," + si->second ;
            }

            // Remove leading comma on first loop
            if ( i == 0 )
            { comp_list.erase( comp_list.begin(), comp_list.begin() + 1 ); }
        }
    }

    return comp_list;
}

string SubSurfaceMgrSingleton::GetTagNames( int indx )
{
    if ( indx < m_TagKeys.size() && indx >= 0 )
    {
        return GetTagNames( m_TagKeys[indx] );
    }
    return string( "Error_Tag" );
}

vector < string > SubSurfaceMgrSingleton::GetVecTagIDs( const vector<int>& tags )
{
    vector < string > comp_vec;
    unordered_map< int, string >::iterator si;

    int tag = GetTag( tags );

    if ( tag == -1 )
    {
        comp_vec.push_back( "Error_Tag" );
        return comp_vec;
    }
    else
    {
        for ( int i = 0; i < (int)tags.size(); i++ )
        {
            si = m_TagIDs.find( tags[i] );

            if ( si == m_TagIDs.end() )
            {
                comp_vec.push_back( "Error_SubSurf" );
            }
            else if ( si != m_TagIDs.end() )
            {
                comp_vec.push_back( si->second );
            }
        }
    }

    return comp_vec;
}

string SubSurfaceMgrSingleton::GetTagIDs( const vector<int>& tags )
{
    vector < string > tag_vec = GetVecTagIDs( tags );
    string comp_list;

    for ( int i = 0; i < (int)tag_vec.size(); i++ )
    {
        if ( i > 0 )
        {
            comp_list += ',';
        }
        comp_list += tag_vec[i];
    }
    return comp_list;
}

vector < string > SubSurfaceMgrSingleton::GetVecTagIDs( int indx )
{
    vector < string > ret_vec;
    if ( indx < m_TagKeys.size() && indx >= 0 )
    {
        return GetVecTagIDs( m_TagKeys[indx] );
    }
    return ret_vec;
}

string SubSurfaceMgrSingleton::GetTagIDs( int indx )
{
    if ( indx < m_TagKeys.size() && indx >= 0 )
    {
        return GetTagIDs( m_TagKeys[indx] );
    }
    return string( "Error_Tag" );
}

int SubSurfaceMgrSingleton::GetTag( const vector<int> & tags )
{
    map< vector<int>, int >::iterator mi;
    mi = m_SingleTagMap.find( tags );

    if ( mi != m_SingleTagMap.end() )
    {
        return mi->second;
    }
    else
    {
        return -1;
    }
}

int SubSurfaceMgrSingleton::GetPart( const vector<int> & tags )
{
    if ( tags.size() > 0 )
    {
        return tags[0];
    }
    return -1;
}

int SubSurfaceMgrSingleton::GetPart( int tag )
{
    if ( m_TagKeys.size() >= tag )
    {
        vector < int > tags = m_TagKeys[ tag - 1 ];
        return GetPart( tags );
    }
    return -1;
}

std::vector< int > SubSurfaceMgrSingleton::GetAllTags()
{
    std::vector< int > ret;

    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        int tag = GetTag( m_TagKeys[i] );
        ret.push_back(tag);
    }
    return ret;
}

bool SubSurfaceMgrSingleton::MatchAnyPart( const vector < int > & tags, const vector < int > &parts )
{
    if ( !tags.empty() )
    {
        return vector_contains_val( parts, tags[0] );
    }
    return false;
}

bool SubSurfaceMgrSingleton::MatchAnyPart( int singletag, const vector < int > &parts ) const
{
    if ( m_TagKeys.size() >= singletag )
    {
        return MatchAnyPart( m_TagKeys[ singletag - 1 ], parts );
    }
    return false;
}

bool SubSurfaceMgrSingleton::MatchPartAndTag( const vector < int > & tags, int part, int tag )
{
    if ( tags.size() > 0 )
    {
        if ( tags[0] == part )
        {
            if ( vector_contains_val( tags, tag ) )
            {
                return true;
            }
        }
    }
    return false;
}

bool SubSurfaceMgrSingleton::MatchPartAndTag( int singletag, int part, int tag )
{
    if ( m_TagKeys.size() >= singletag )
    {
        return MatchPartAndTag( m_TagKeys[ singletag - 1 ], part, tag );
    }
    return false;
}

bool SubSurfaceMgrSingleton::ExistPartAndTag( int part, int tag )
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

void SubSurfaceMgrSingleton::MakePartList( std::vector < int > & partvec )
{
    std::set< int > partset;
    for ( int i = 0 ; i < ( int )m_TagKeys.size() ; i++ )
    {
        if ( m_TagKeys[i].size() > 0 )
        {
            partset.insert( m_TagKeys[i][0] );
        }
    }

    partvec.clear();
    partvec.reserve( partset.size() );
    std::set< int >::iterator it;
    for ( it = partset.begin(); it != partset.end(); ++it )
    {
        partvec.push_back( *it );
    }
}

void SubSurfaceMgrSingleton::GetPartData( vector < string > &gidvec, vector < int > &partvec, vector < int > &surfvec )
{
    gidvec.clear();
    partvec.clear();
    surfvec.clear();

    // Walk the parts themselves, for the same reason WriteVSPGEOMKeyFile does: a part whose
    // subsurfaces cover it completely owns no single tag combo, and used to be missed here.
    // That left it out of the control surface file as well as out of the key file.
    vector < int > parts;
    MakePartList( parts );

    for ( int i = 0 ; i < ( int )parts.size() ; i++ )
    {
        int part = parts[i];

        string gname, snum;
        SplitCompName( GetPartName( part ), gname, snum );

        gidvec.push_back( BareGeomID( GetPartID( part ) ) );
        partvec.push_back( part );

        int sn = -1;

        try
        {
            sn = stoi( snum );
        }
        catch ( const std::exception &e )
        {
        }

        surfvec.push_back( sn );
    }
}
