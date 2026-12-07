//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//
//
//////////////////////////////////////////////////////////////////////

#include "PtCloudGeom.h"
#include "PntNodeMerge.h"
#include "Vehicle.h"
#include "FitModelMgr.h"
#include "MeshGeom.h"
#include "APIDefines.h"
#include "TMesh.h"
#include "VspSurf.h"
#include "XmlUtil.h"
#include "BndBox.h"
#include "Vec3d.h"
#include <cfloat>
#include <cstdio>

#include "Mathematics/ConvexHull3.h"

//==== Constructor ====//
PtCloudGeom::PtCloudGeom( Vehicle* vehicle_ptr ) : Geom( vehicle_ptr )
{
    m_Name = "PtCloudGeom";
    m_Type.m_Name = "PtCloud";
    m_Type.m_Type = PT_CLOUD_GEOM_TYPE;

    // Disable Parameters that don't make sense for PtCloudGeom
    m_SymPlanFlag.Deactivate();
    m_SymAxFlag.Deactivate();
    m_SymRotN.Deactivate();
    m_Density.Deactivate();
    m_ShellFlag.Deactivate();
    m_MassArea.Deactivate();
    m_MassPrior.Deactivate();

    m_ScaleMatrix.loadIdentity();
    m_ScaleFromOrig.Init( "Scale_From_Original", "XForm", this, 1, 1.0e-5, 1.0e12 );

    m_MainSurfVec.clear();
}

//==== Destructor ====//
PtCloudGeom::~PtCloudGeom()
{
}

void PtCloudGeom::UpdateSurf()
{
}


//==== PointCloudRole: shared by PtCloudGeom and a Clone of one ====//

void PointCloudRole::BuildXFormPts( vector < vec3d > &xform_pts ) const
{
    const vector < vec3d > &pts = GetPtsInSelf();
    Matrix4d trans = GetPtsTransMat();

    xform_pts.resize( pts.size() );
    for ( int i = 0 ; i < ( int )pts.size() ; i++ )
    {
        xform_pts[i] = trans.xform( pts[i] );
    }
}

void PointCloudRole::BuildPtsBndBox( BndBox &bbox ) const
{
    vector < vec3d > xform_pts;
    BuildXFormPts( xform_pts );

    bbox.Reset();
    for ( int i = 0 ; i < ( int )xform_pts.size() ; i++ )
    {
        bbox.Update( xform_pts[i] );
    }
}

void PtCloudGeom::UpdateDrawObj()
{
    m_PickDrawObj.m_Type = DrawObj::VSP_PICK_VERTEX;
    m_PickDrawObj.m_GeomID = PICKVERTEXHEADER + m_ID;
    m_PickDrawObj.m_PickSourceID = m_ID;
    m_PickDrawObj.m_FeedbackGroup = getFeedbackGroupName();
    m_PickDrawObj.m_PointSize = 4.0;

    m_HighlightDrawObj.m_PntVec = m_BBox.GetBBoxDrawLines();
    m_HighlightDrawObj.m_GeomChanged = true;

    BuildXFormPts( m_XformPts );
}

void PtCloudGeom::LoadDrawObjs(vector< DrawObj* > & draw_obj_vec)
{
    vec3d ptColor = vec3d( m_GuiDraw.GetWireColor().x() / 255.0,
        m_GuiDraw.GetWireColor().y() / 255.0,
        m_GuiDraw.GetWireColor().z() / 255.0 );

    m_PtsDrawObj.m_Type = DrawObj::VSP_POINTS;
    m_PtsDrawObj.m_PointColor = ptColor;
    m_PtsDrawObj.m_PointSize = 4.0;
    m_PtsDrawObj.m_Visible = GetSetFlag( vsp::SET_SHOWN );
    m_PtsDrawObj.m_GeomID = m_ID;

    m_SelDrawObj.m_Type = DrawObj::VSP_POINTS;
    m_SelDrawObj.m_PointColor = vec3d( 0., 0., 1.0 );
    m_SelDrawObj.m_PointSize = 4.0;
    m_SelDrawObj.m_GeomID = m_ID + "_SELPTCLD";

    m_ShownIndx.clear();
    m_PtsDrawObj.m_PntVec.clear();
    m_SelDrawObj.m_PntVec.clear();

    m_PtsDrawObj.m_GeomChanged = true;
    m_SelDrawObj.m_GeomChanged = true;
    m_PickDrawObj.m_GeomChanged = true;

    if ( FitModelMgr.IsGUIShown() )
    {
        for ( int j = 0; j < ( int ) m_XformPts.size(); j++ )
        {
            if ( !m_Hidden[j] && !m_Selected[j] )
            {
                m_PtsDrawObj.m_PntVec.push_back( m_XformPts[j] );
                m_ShownIndx.push_back( j );
            }

            if ( m_Selected[j] )
            {
                m_SelDrawObj.m_PntVec.push_back( m_XformPts[j] );
            }
        }
        m_SelDrawObj.m_Visible = GetSetFlag( vsp::SET_SHOWN );
        m_PickDrawObj.m_Visible = GetSetFlag( vsp::SET_SHOWN );
    }
    else
    {
        for ( int j = 0; j < ( int ) m_XformPts.size(); j++ )
        {
            m_PtsDrawObj.m_PntVec.push_back( m_XformPts[j] );
            m_ShownIndx.push_back( j );
        }
        m_SelDrawObj.m_Visible = false;
        m_PickDrawObj.m_Visible = false;
    }


    draw_obj_vec.push_back( &m_PtsDrawObj );
    draw_obj_vec.push_back( &m_SelDrawObj );
    draw_obj_vec.push_back( &m_PickDrawObj );

    m_HighlightDrawObj.m_Screen = DrawObj::VSP_MAIN_SCREEN;
    m_HighlightDrawObj.m_GeomID = BBOXHEADER + m_ID;
    m_HighlightDrawObj.m_Visible = m_Vehicle->IsGeomActive( m_ID );
    m_HighlightDrawObj.m_LineWidth = 2.0;
    m_HighlightDrawObj.m_LineColor = vec3d( 1.0, 0., 0.0 );
    m_HighlightDrawObj.m_Type = DrawObj::VSP_LINES;
    draw_obj_vec.push_back( &m_HighlightDrawObj );

}

string PtCloudGeom::getFeedbackGroupName()
{
    return string("FitModelGUIGroup");
}

//==== Get Total Transformation Matrix from Original Points ====//
Matrix4d PtCloudGeom::GetTotalTransMat() const
{
    Matrix4d retMat;
    retMat.initMat( m_ScaleMatrix );
    retMat.postMult( GetFlipMat() );
    retMat.postMult( m_ModelMatrix );

    return retMat;
}

void PtCloudGeom::ApplyScale( double currentScale )
{
    m_ScaleFromOrig *= currentScale;
    m_ScaleMatrix.loadIdentity();
    m_ScaleMatrix.scale( m_ScaleFromOrig() );
}

void PtCloudGeom::UpdateBBox()
{
    BndBox new_box;
    int i;
    Matrix4d transMat = GetTotalTransMat();

    if ( m_Pts.size() > 0 )
    {
        for ( i = 0 ; i < ( int )m_Pts.size() ; i++ )
        {
            new_box.Update( transMat.xform( m_Pts[i] ) );
        }
    }
    else
    {
        new_box.Update( vec3d( 0.0, 0.0, 0.0 ));
    }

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

int PtCloudGeom::ReadPTS( const char* file_name )
{
    FILE* file_id = fopen( file_name, "r" );

    if ( !file_id )
    {
        return 0;
    }
    else
    {
        m_Pts.clear();
        char buf[4096];
        while ( fgets( buf, sizeof( buf ), file_id ) )
        {
            // Commas, spaces and tabs separate the values; a line without three numbers is skipped.
            for ( int i = 0; buf[i] != '\0'; i++ )
            {
                if ( buf[i] == ',' )
                {
                    buf[i] = ' ';
                }
            }

            double x, y, z;
            if ( sscanf( buf, "%lf %lf %lf", &x, &y, &z ) == 3 )
            {
                m_Pts.push_back( vec3d( x, y, z ) );
            }
        }
        fclose( file_id );
    }

    if ( m_Pts.size() == 0 )
    {
        return 0;
    }

    InitPts();

    return 1;
}

void PtCloudGeom::WritePTS( const char *file_name )
{
    FILE* file_id = fopen( file_name, "w" );

    if ( !file_id )
    {
        return;
    }

    for ( int i = 0; i < m_Pts.size(); i++ )
    {
        fprintf( file_id, "%.*e %.*e %.*e\n", DBL_DIG + 3, m_Pts[i].x(), DBL_DIG + 3, m_Pts[i].y(), DBL_DIG + 3, m_Pts[i].z() );
    }

    fclose( file_id );
}

void PtCloudGeom::UniquePts()
{
    //==== Build Map ====//
    PntNodeCloud pnCloud;
    pnCloud.AddPntNodes( m_Pts );

    //==== Compute Tol ====//
    double tol = m_BBox.GetLargestDist() * 1.0e-10;

    if ( tol < 1.0e-10 )
    {
        tol = 1.0e-10;
    }

    //==== Use NanoFlann to Find Close Points and Group ====//
    IndexPntNodes( pnCloud, tol );

    vector < vec3d > newpts;
    //==== Load Used Nodes ====//
    for ( int i = 0 ; i < ( int )m_Pts.size() ; i++ )
    {
        if ( pnCloud.UsedNode( i ) )
        {
            newpts.push_back( m_Pts[i] );
        }
    }
    m_Pts = newpts;
}

void PtCloudGeom::InitPts()
{
    UpdateBBox();
    UniquePts();

    m_SurfDirty = true;

    unsigned int n = m_Pts.size();
    m_Selected.assign( n, false );
    m_Hidden.assign( n, false );
}

//==== Encode XML ====//
xmlNodePtr PtCloudGeom::EncodeXml( xmlNodePtr & node )
{
    Geom::EncodeXml( node );
    xmlNodePtr ptcloud_node = xmlNewChild( node, nullptr, BAD_CAST "PtCloudGeom", nullptr );

    // Previous encoding -- all points as a large vector.
    // required too much memory to read in.
    // XmlUtil::AddVectorVec3dNode( ptcloud_node, "Points" , m_Pts );

    xmlNodePtr pt_list_node = xmlNewChild( ptcloud_node, nullptr, BAD_CAST "Pt_List", nullptr );
    for ( int i = 0 ; i < ( int ) m_Pts.size() ; i++ )
    {
        XmlUtil::AddVec3dNode( pt_list_node, "Pt", m_Pts[i] );
    }

    return ptcloud_node;
}

//==== Decode XML ====//
xmlNodePtr PtCloudGeom::DecodeXml( xmlNodePtr & node )
{
    Geom::DecodeXml( node );

    xmlNodePtr ptcloud_node = XmlUtil::GetNode( node, "PtCloudGeom", 0 );
    if ( ptcloud_node )
    {
        // Read in old encoding if it exists.
        m_Pts = XmlUtil::ExtractVectorVec3dNode( ptcloud_node, "Points" );

        // Read in new encoding if they exist.
        xmlNodePtr pt_list_node = XmlUtil::GetNode( ptcloud_node, "Pt_List", 0 );
        if ( pt_list_node )
        {
            int num_pts = XmlUtil::GetNumNames( pt_list_node, "Pt" );
            m_Pts.reserve( m_Pts.size() + num_pts );

            xmlNodePtr iter_node = pt_list_node->xmlChildrenNode;

            while( iter_node != nullptr )
            {
                if ( !xmlStrcmp( iter_node->name, ( const xmlChar * )"Pt" ) )
                {
                    vec3d pt = XmlUtil::GetVec3dNode( iter_node );
                    m_Pts.push_back( pt );
                }
                iter_node = iter_node->next;
            }
        }
    }
    InitPts();

    return ptcloud_node;
}

void PtCloudGeom::SelectPoint( int index )
{
    m_Selected[ m_ShownIndx[ index ] ] = true;
    m_LastSelected = m_ShownIndx[ index ];
    m_NumSelected++;
}

void PtCloudGeom::UnSelectLastSel()
{
    if ( m_LastSelected >= 0 && m_LastSelected < m_Selected.size() )
    {
        if ( m_Selected[ m_LastSelected ] )
        {
            m_NumSelected--;
        }
        m_Selected[ m_LastSelected ] = false;
    }
}

void PtCloudGeom::SelectLastSel()
{
    if ( m_LastSelected >= 0 && m_LastSelected < m_Selected.size() )
    {
        if ( !m_Selected[ m_LastSelected ] )
        {
            m_NumSelected++;
        }
        m_Selected[ m_LastSelected ] = true;
    }
}

void PtCloudGeom::SelectAllShown()
{
    m_NumSelected = 0;

    for ( int j = 0; j < ( int ) m_Pts.size(); j++ )
    {
        if ( !m_Hidden[j] )
        {
            m_Selected[j] = true;
            m_NumSelected++;
        }
    }
}

void PtCloudGeom::SelectNone()
{
    unsigned int n = m_Pts.size();
    m_Selected.assign( n, false );
    m_NumSelected = 0;
}

void PtCloudGeom::SelectInv()
{
    m_NumSelected = 0;

    for ( int j = 0; j < ( int ) m_Pts.size(); j++ )
    {
        if ( !m_Hidden[j] )
        {
            if ( !m_Selected[j] )
            {
                m_Selected[j] = true;
                m_NumSelected++;
            }
            else
            {
                m_Selected[j] = false;
            }
        }
    }
}

void PtCloudGeom::HideSelection()
{
    for ( int j = 0; j < ( int ) m_Pts.size(); j++ )
    {
        if ( m_Selected[j] )
        {
            m_Hidden[j] = true;
            m_Selected[j] = false;
        }
    }
    SelectNone();
}

void PtCloudGeom::HideUnselected()
{
    for ( int j = 0; j < ( int ) m_Pts.size(); j++ )
    {
        if ( !m_Selected[j] )
        {
            m_Hidden[j] = true;
        }
    }
}

void PtCloudGeom::HideAll()
{
    unsigned int n = m_Pts.size();
    m_Hidden.assign( n, true );
    SelectNone();
}

void PtCloudGeom::HideInv()
{
    for ( int j = 0; j < ( int ) m_Pts.size(); j++ )
    {
        if ( !m_Hidden[j] )
        {
            m_Hidden[j] = true;
        }
        else
        {
            m_Hidden[j] = false;
        }
        m_Selected[j] = false;
    }
    m_NumSelected = 0;
}

void PtCloudGeom::ShowAll()
{
    unsigned int n = m_Pts.size();
    m_Hidden.assign( n, false );
}

void PtCloudGeom::GetSelectedPoints( vector < vec3d > &selpts )
{
    Matrix4d transMat = GetTotalTransMat();
    for ( int i = 0 ; i < ( int )m_Pts.size() ; i++ )
    {
        if ( m_Selected[i] )
        {
            selpts.push_back(transMat.xform( m_Pts[i] ) );
        }
    }
}

void PtCloudGeom::CreateConvexHull()
{
    constexpr int dim = 3;

    int npts = m_Pts.size();

    // The hull is a new mesh at the model origin, so it is built from the points placed by the cloud's XForm.
    Matrix4d transMat = GetTotalTransMat();
    vector < vec3d > placed( npts );

    gte::Vector3 < double > *pts = new gte::Vector3 < double > [ npts ];

    for ( int i = 0 ; i < ( int )npts ; i++ )
    {
        placed[i] = transMat.xform( m_Pts[i] );
        pts[i][0] = placed[i].x();
        pts[i][1] = placed[i].y();
        pts[i][2] = placed[i].z();
    }


    gte::ConvexHull3 < double > ch;

    ch( npts, pts, 0 );

    if ( ch.GetDimension() == 3 )
    {
        GeomType type = GeomType( MESH_GEOM_TYPE, "MESH", true );
        string id = m_Vehicle->AddGeom( type );
        Geom* geom_ptr = m_Vehicle->FindGeom( id );
        if ( !geom_ptr )
        {
            // return string( "NONE" );
        }

        MeshGeom* mesh_geom = ( MeshGeom* )( geom_ptr );

        TMesh* tMesh = new TMesh();

        if ( tMesh )
        {
            std::vector < size_t > hull = ch.GetHull();

            vector < bool > vused( npts, false );
            for ( int i = 0; i < hull.size(); i++ )
            {
                vused[ hull[ i ] ] = true;
            }

            vector < int > vxref( npts, -1 );
            int iused = 0;
            for ( int i = 0 ; i < ( int )npts ; i++ )
            {
                if ( vused[i] )
                {
                    TNode *n = new TNode();
                    n->m_Pnt = placed[ i ];
                    n->m_ID = i;
                    tMesh->m_NVec.push_back( n );
                    vxref[i] = iused;
                    iused++;
                }
            }

            int nFaces = hull.size() / 3;

            for ( int i = 0; i < nFaces; i++ )
            {
                TTri *t = new TTri( tMesh );

                t->m_N0 = tMesh->m_NVec[ vxref[ hull[ 3 * i + 0 ] ] ];
                t->m_N1 = tMesh->m_NVec[ vxref[ hull[ 3 * i + 1 ] ] ];
                t->m_N2 = tMesh->m_NVec[ vxref[ hull[ 3 * i + 2 ] ] ];

                t->CompNorm();
                tMesh->m_TVec.push_back( t );
            }

            mesh_geom->m_TMeshVec.push_back( tMesh );

            mesh_geom->m_SurfDirty = true;
            mesh_geom->Update();
        }

    }

    delete[] pts;
}

void PtCloudGeom::ProjectPts( const string &geomid, int surfid, int idir )
{
    Matrix4d transMat = GetTotalTransMat();
    Matrix4d invMat = transMat;
    invMat.affineInverse();

    Geom* g = m_Vehicle->FindGeom( geomid );

    if ( g )
    {
        const VspSurf *surf = g->GetSurfPtr( surfid );

        for ( int i = 0 ; i < ( int )m_Pts.size() ; i++ )
        {
            vec3d pin = transMat.xform( m_Pts[i] );
            vec3d pout;

            double u, w;
            // ProjectPt hands back raw surface parameters, so normalize them
            // before asking for the point back in 0-1 parameterization.
            double idist = surf->ProjectPt01( pin, idir, u, w );

            // A point whose ray misses the surface stays where it is.
            if ( idist >= 0 )
            {
                pout = surf->CompPnt01( u, w );

                m_Pts[i] = invMat.xform( pout );
            }
        }
    }

    m_SurfDirty = true;
    Update();
}
