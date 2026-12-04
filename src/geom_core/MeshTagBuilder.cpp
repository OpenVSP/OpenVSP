//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// MeshTagBuilder.cpp
//
//////////////////////////////////////////////////////////////////////

#include "MeshTagBuilder.h"
#include "HingeGeom.h"
#include "IDMgr.h"
#include "StlHelper.h"
#include "SubSurfaceMgr.h"
#include "TMesh.h"
#include "Vehicle.h"
#include "VehicleMgr.h"
#include <algorithm>

using std::string;
using std::vector;

namespace
{

double Clamp01( double v, double vmax )
{
    return std::clamp( v, 0.0, vmax ) / vmax;
}

// A control surface's hinge lines and outline, on surface isurf of g.
void LoadControlSurf( Geom* g, int isurf, SSControlSurf* cs, MeshTagControlSurf &rec )
{
    double uscale = g->GetUMax( isurf );
    double wscale = g->GetWMax( isurf );

    rec.m_ID = cs->GetID();
    rec.m_Name = cs->GetName();
    rec.m_SurfSide = cs->m_SurfType();
    rec.m_CopyIndex = g->GetSurfCopyIndx( isurf );

    cs->UpdatePolygonPnts();
    std::vector< std::vector< vec2d > > ppvec = cs->GetPolyPntsVec();

    int nhingeline = cs->m_UWStart.size();
    int nbound = ppvec.size();

    if ( nhingeline != nbound )
    {
        printf( "Mismatch number of control surfaces\n" );
    }

    rec.m_HingeLines.resize( nhingeline );
    for ( int ihinge = 0; ihinge < nhingeline; ihinge++ )
    {
        MeshTagHingeLine &hl = rec.m_HingeLines[ ihinge ];

        hl.m_StartUV = vec2d( Clamp01( cs->m_UWStart[ihinge].x(), uscale ), Clamp01( cs->m_UWStart[ihinge].y(), wscale ) );
        hl.m_EndUV = vec2d( Clamp01( cs->m_UWEnd[ihinge].x(), uscale ), Clamp01( cs->m_UWEnd[ihinge].y(), wscale ) );

        hl.m_StartXYZ = g->CompPnt01( isurf, hl.m_StartUV.x(), hl.m_StartUV.y() );
        hl.m_EndXYZ = g->CompPnt01( isurf, hl.m_EndUV.x(), hl.m_EndUV.y() );

        if ( ihinge < nbound )
        {
            for ( int j = 0; j < ( int )ppvec[ ihinge ].size(); j++ )
            {
                vec2d uv( Clamp01( ppvec[ ihinge ][ j ].x(), uscale ), Clamp01( ppvec[ ihinge ][ j ].y(), wscale ) );
                hl.m_BoundaryUV.push_back( uv );
                hl.m_BoundaryXYZ.push_back( g->CompPnt01( isurf, uv.x(), uv.y() ) );
            }
        }
    }
}

// IDs remapped as references, as a file or paste is read.
class RefIDRemap : public MeshTagIDRemap
{
public:
    string Remap( const string &id ) override
    {
        return IDMgr.RemapRefID( id );
    }
};

}

void LoadTagGeomData( MeshTagTable &table )
{
    Vehicle* veh = VehicleMgr.GetVehicle();
    if ( !veh )
    {
        return;
    }

    for ( int part = 1; part <= table.GetNumParts(); part++ )
    {
        MeshTagPart &p = table.GetPartRef( part );
        p.m_ControlSurfs.clear();

        Geom* g = veh->FindGeom( p.m_GeomID );
        if ( !g )
        {
            continue;
        }

        p.m_NumMainSurfs = g->GetNumMainSurfs();

        if ( p.m_Kind != MeshTagPart::SURF )
        {
            continue;
        }

        p.m_MainSurfNum = g->GetMainSurfID( p.m_SurfNum );

        vector< SubSurface* > ssvec = SubSurfaceMgr.GetSubSurfs( p.m_GeomID, p.m_SurfNum );
        for ( int iss = 0; iss < ( int )ssvec.size(); iss++ )
        {
            SSControlSurf* cs = dynamic_cast< SSControlSurf* > ( ssvec[ iss ] );
            if ( cs )
            {
                MeshTagControlSurf rec;
                LoadControlSurf( g, p.m_SurfNum, cs, rec );
                p.m_ControlSurfs.push_back( rec );
            }
        }
    }

    // Every hinge in the model, whether its components are in the mesh or not.  A Clone of a
    // hinge articulates its children the same way, so it is one too.
    vector< string > comps = veh->GetGeomVec();
    for ( int icomp = 0; icomp < ( int )comps.size(); icomp++ )
    {
        Geom* g = veh->FindGeom( comps[icomp] );
        JointRole* joint = Geom::CastTo< JointRole >( g );
        if ( joint )
        {
            MeshTagHinge h;
            h.m_GeomID = g->GetID();
            h.m_Name = g->GetName();
            h.m_Start = joint->GetRoleModelMatrix().xform( vec3d( 0.0, 0.0, 0.0 ) );
            h.m_End = h.m_Start + joint->GetJointRotationAxis();
            g->BuildRigidAttachedDescendantList( h.m_DescendantIDs );
            table.AddHinge( h );
        }
    }
}

void SubTagTris( bool tag_subs, vector< TMesh* > &tmv, MeshTagTable &table, const vector < string > & sub_vec )
{
    table.Clear();

    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        const TMesh* tm = tmv[i];

        MeshTagPart p;
        p.m_Kind = MeshTagPart::SURF;
        p.m_GeomID = tm->m_OriginGeomID;
        p.m_GeomName = tm->m_NameStr;
        p.m_SurfNum = tm->m_SurfNum;
        p.m_CopyIndex = tm->m_CopyIndex;
        p.m_PlateNum = tm->m_PlateNum;
        p.m_SurfType = tm->m_SurfType;
        p.m_Thick = tm->m_ThickSurf;
        p.m_Wmin = tm->m_Wmin;
        p.m_Uscale = tm->m_Uscale;
        p.m_Wscale = tm->m_Wscale;
        table.AddPart( p );
    }

    // Every subsurface of the model is numbered, whether it tags this mesh or not.
    vector< SubSurface* > all_ss = SubSurfaceMgr.GetSubSurfs();
    for ( int i = 0 ; i < ( int )all_ss.size() ; i++ )
    {
        MeshTagSubSurf ss;
        ss.m_ID = all_ss[i]->GetID();
        ss.m_Name = all_ss[i]->GetName();
        ss.m_Type = all_ss[i]->GetType();
        table.AddSubSurf( ss );
    }

    LoadTagGeomData( table );

    for ( int i = 0 ; i < ( int )tmv.size() ; i++ )
    {
        TMesh* tm = tmv[i];
        int part_num = i + 1;

        vector< SubSurface* > sub_surfs;
        vector< int > sub_tags;
        if ( tag_subs )
        {
            vector< SubSurface* > ss_vec = SubSurfaceMgr.GetSubSurfs( tm->m_OriginGeomID, tm->m_SurfNum );
            for ( int s = 0; s < ( int )ss_vec.size(); s++ )
            {
                // If sub_vec is not empty, use only subsurfaces listed in sub_vec (i.e. whitelist).
                if ( sub_vec.empty() || vector_contains_val( sub_vec, ss_vec[s]->GetID() ) )
                {
                    sub_surfs.push_back( ss_vec[s] );
                    sub_tags.push_back( table.FindSubSurfTag( ss_vec[s]->GetID() ) );
                }
            }
        }

        for ( int t = 0 ; t < ( int )tm->m_TVec.size(); t ++ )
        {
            TTri* tri = tm->m_TVec[t];
            tri->m_Tags.clear();
            tri->m_Tags.push_back( part_num ); // Give Tri overall surface ID number
            for ( int s = 0; s < ( int )sub_surfs.size(); s++ )
            {
                if ( sub_surfs[s]->Subtag( tri ) )
                {
                    tri->m_Tags.push_back( sub_tags[s] );
                }
            }

            table.AddCombo( tri->m_Tags );

            for ( int st = 0; st < ( int )tri->m_SplitVec.size() ; st++ ) // Set split tris to have same tags as main tri
            {
                tri->m_SplitVec[st]->m_Tags = tri->m_Tags;
            }
        }
    }

    table.BuildSingleTagMap();
}

void RemapTagTableIDs( MeshTagTable &table )
{
    RefIDRemap remap;
    table.RemapIDs( remap );
}
