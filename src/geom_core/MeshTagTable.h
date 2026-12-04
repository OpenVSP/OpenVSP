//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// MeshTagTable.h:
//
// The parts, subsurfaces and tags of one mesh.  A triangle or face carries a combination of
// tags -- its part first, then any subsurfaces it lies in -- and the table numbers each
// combination with a single tag.  Each mesh keeps its own table, built when it is tagged, so
// what is written for a mesh always describes that mesh.
//
// The table holds plain values.  It knows nothing of Vehicle, Geom or SubSurface; the builder
// in MeshTagBuilder reads those.
//
//////////////////////////////////////////////////////////////////////

#ifndef MESHTAGTABLE_INCLUDED_
#define MESHTAGTABLE_INCLUDED_

#include "Vec2d.h"
#include "Vec3d.h"
#include "XmlUtil.h"

#include <cstdio>
#include <map>
#include <set>
#include <string>
#include <vector>

// One hinge line of a control surface, normalized to the surface's parameters, and placed.
class MeshTagHingeLine
{
public:
    vec2d m_StartUV;
    vec2d m_EndUV;
    std::vector< vec2d > m_BoundaryUV;

    vec3d m_StartXYZ;
    vec3d m_EndXYZ;
    std::vector< vec3d > m_BoundaryXYZ;
};

// A control surface on one part.
class MeshTagControlSurf
{
public:
    MeshTagControlSurf();

    std::string m_ID;
    std::string m_Name;
    int m_SurfSide;             // vsp::SS_CONTROL_SURF_TYPE
    int m_CopyIndex;            // the Geom surface's symmetric copy index
    std::vector< MeshTagHingeLine > m_HingeLines;
};

// One part of a mesh: a surface of a component, or a CFD wake, symmetry plane, far field or
// structure part, or a part a mesh file brought with it.
class MeshTagPart
{
public:
    MeshTagPart();

    enum { SURF, WAKE, SYMPLANE, FARFIELD, FEAPART, IMPORTED };

    int m_Kind;

    std::string m_GeomID;       // The bare Geom ID; for a wake, the Geom it trails from.
    std::string m_GeomName;     // For a part read from a file, the name the file gives it.
    int m_SurfNum;              // Surface index on the Geom; a wake's component, a structure part's count,
                                // the tag a file gave a part read from it.
    int m_MainSurfNum;          // The main surface the surface was made from.
    int m_NumMainSurfs;         // How many main surfaces the Geom has; zero without a Geom.
    int m_CopyIndex;            // Symmetric copy index.
    int m_PlateNum;             // -1 surface, 0 vertical or camber plate, 1 horizontal plate.
    int m_SurfType;             // vsp::VSP_SURF_TYPE
    bool m_Thick;
    double m_Wmin;
    double m_Uscale;
    double m_Wscale;

    std::vector< MeshTagControlSurf > m_ControlSurfs;

    std::string GetName() const;
    std::string GetID() const;

    // The Geom name and the plate marker, as the key file names a part.
    std::string GetKeyName() const;
    // The Geom name and surface, without the plate marker, as the tag files name a part.
    std::string GetTagFileName() const;

    // The marker naming a thin part's plate: _S, _V, _H or _C.
    std::string GetPlateName() const;
    // The same without _S, as IDs carry it.
    std::string GetPlateID() const;
};

// A subsurface that can tag the mesh.
class MeshTagSubSurf
{
public:
    MeshTagSubSurf();

    std::string m_ID;
    std::string m_Name;
    int m_Type;                 // vsp::SUBSURF_TYPE
};

// A hinge, and the components it moves.
class MeshTagHinge
{
public:
    std::string m_GeomID;
    std::string m_Name;
    vec3d m_Start;
    vec3d m_End;
    std::vector< std::string > m_DescendantIDs;
};

// Writes the faces a tag file lists, for one kind of mesh.
class MeshTagFaceWriter
{
public:
    virtual ~MeshTagFaceWriter()        {}

    // The faces of part that carry tag.
    virtual void WritePartTag( FILE* file_id, int part, int tag ) = 0;
    // The faces of any of parts.
    virtual void WriteParts( FILE* file_id, const std::vector < int > &parts ) = 0;
};

// Maps an ID a table names to the ID it names in this model.
class MeshTagIDRemap
{
public:
    virtual ~MeshTagIDRemap()       {}

    virtual std::string Remap( const std::string &id ) = 0;
};

// Geom IDs descending, then copy index ascending.
class MeshTagGeomCopyLess
{
public:
    bool operator() ( const std::pair< std::string, int >& a, const std::pair< std::string, int >& b ) const;
};

class MeshTagTable
{
public:
    MeshTagTable();

    void Clear();

    //==== Building ====//
    // Part numbers follow the order parts are added, from one.
    int AddPart( const MeshTagPart &part );
    // Subsurface tags follow the parts, in the order the subsurfaces are added.
    void AddSubSurf( const MeshTagSubSurf &ss );
    void AddHinge( const MeshTagHinge &hinge );

    // The combinations, kept from one tagging to the next, and their numbering.
    void ClearCombos();
    void AddCombo( const std::vector < int > &tags );
    void BuildSingleTagMap();

    MeshTagPart & GetPartRef( int part );

    //==== Parts and subsurfaces ====//
    int GetNumParts() const
    {
        return ( int )m_Parts.size();
    }
    bool ValidPart( int part ) const
    {
        return part >= 1 && part <= ( int )m_Parts.size();
    }
    const MeshTagPart & GetPartRec( int part ) const;

    // A part's fields, or a neutral value for a number that is not a part.
    int GetType( int part ) const;
    int GetPlate( int part ) const;
    int GetCopyIndex( int part ) const;
    int GetThickThin( int part ) const;
    double GetWmin( int part ) const;
    double GetUscale( int part ) const;
    double GetWscale( int part ) const;

    int GetNumSubSurfs() const
    {
        return ( int )m_SubSurfs.size();
    }
    const MeshTagSubSurf & GetSubSurf( int iss ) const
    {
        return m_SubSurfs[ iss ];
    }
    int GetSubSurfTag( int iss ) const
    {
        return ( int )m_Parts.size() + iss + 1;
    }
    // The tag of a subsurface by its ID; -1 when it is not in the table.
    int FindSubSurfTag( const std::string &ss_id ) const;

    const std::vector < MeshTagHinge > & GetHinges() const
    {
        return m_Hinges;
    }

    //==== Tags ====//
    int GetTag( const std::vector<int> & tags ) const;
    static int GetPart( const std::vector<int> & tags );
    int GetPart( int tag ) const;
    // The combination a single tag numbers; { -1 } for an unknown tag.
    std::vector< int > GetTagKey( int tag ) const;
    std::vector< int > GetAllTags() const;

    // Returns number of tags +1 for dummy tag.
    unsigned int GetNumTags() const
    {
        return m_SingleTagMap.size();
    }

    const std::map< std::vector<int>, int > & GetSingleTagMap() const
    {
        return m_SingleTagMap;
    }
    const std::vector< std::vector<int> > & GetTagKeys() const
    {
        return m_TagKeys;
    }

    // Geom and Geom-copy numbers, as the key files and VSPAERO group files count them.
    int FindGNum( const std::string &gid ) const;
    int FindGCNum( const std::string &gid, int s ) const;

    // A part's own name and ID, and the name or ID of any single tag.
    std::string GetPartName( int part ) const;
    std::string GetPartID( int part ) const;

    // Get Comma Delimited list of names for a set of tags
    std::string GetTagNames( const std::vector<int> & tags ) const;
    std::string GetTagNames( int indx ) const;

    std::vector < std::string > GetVecTagIDs( const std::vector<int>& tags ) const;
    std::vector < std::string > GetVecTagIDs( int indx ) const;

    std::string GetTagIDs( const std::vector<int>& tags ) const;
    std::string GetTagIDs( int indx ) const;

    static bool MatchAnyPart( const std::vector < int > & tags, const std::vector < int > &parts );
    bool MatchAnyPart( int singletag, const std::vector < int > &parts ) const;
    static bool MatchPartAndTag( const std::vector < int > & tags, int part, int tag );
    bool MatchPartAndTag( int singletag, int part, int tag ) const;
    bool ExistPartAndTag( int part, int tag ) const;
    void MakePartList( std::vector < int > & partvec ) const;

    void GetPartData( std::vector < std::string > &gidvec, std::vector < int > &partvec, std::vector < int > &surfvec ) const;

    // The parts a hinge moves: those of the components it carries.
    std::vector < int > GetHingeParts( int ihinge ) const;

    //==== Files ====//
    void WriteVSPGEOMKeyFile( const std::string & file_name, std::vector < std::string > &all_fnames ) const;
    void WriteTKeyFile( const std::string & file_name ) const;
    void WriteNascartKeyFile( const std::string & filename ) const;

    // The tag files and their lists, beside file_name or in subdir there.
    void WriteTagFiles( const std::string & file_name, const std::string & subdir, MeshTagFaceWriter &faces,
                        std::vector < std::string > &all_fnames ) const;

    void WriteControlSurfaceFile( const std::string & file_name, std::vector < std::string > &all_fnames ) const;

    // The names a .tkey file gives each tag, as written after its number.  False without the file.
    static bool ReadTKeyFile( const std::string & file_name, std::map< int, std::string > &names );

    //==== Save and load ====//
    xmlNodePtr EncodeXml( xmlNodePtr & node ) const;
    // Replaces the table with the one saved under node, if there is one.
    xmlNodePtr DecodeXml( xmlNodePtr & node );
    // Pass every Geom and subsurface ID the table names through remap.
    void RemapIDs( MeshTagIDRemap &remap );

protected:

    std::string GetSingleTagName( int tag, bool &found ) const;
    std::string GetSingleTagID( int tag, bool &found ) const;

    // The copy index a Geom copy is numbered by: zero for a Geom with a single main surface.
    int GeomCopyLookup( const std::string &gid, int s ) const;

    std::vector< MeshTagPart > m_Parts;
    std::vector< MeshTagSubSurf > m_SubSurfs;
    std::vector< MeshTagHinge > m_Hinges;

    std::set< std::vector<int> > m_TagCombos;
    std::vector< std::vector<int> > m_TagKeys;
    std::map< std::vector<int>, int > m_SingleTagMap;
    std::map< int, int > m_KeyIndex;

    std::set< std::string, std::greater< std::string > > m_GeomIDs;
    std::set < std::pair< std::string, int >, MeshTagGeomCopyLess > m_GeomCopySet;
    std::map< std::string, int > m_GeomNumMainSurfs;
};

#endif
