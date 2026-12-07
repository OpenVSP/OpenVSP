//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Gsom.h: interface for the GeomBase, GeomXForm, Geom Classes.
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSPGEOM__INCLUDED_)
#define VSPGEOM__INCLUDED_

#include "Parm.h"
#include "ParmContainer.h"
#include "Vec3d.h"
#include "Matrix4d.h"
#include "BndBox.h"
#include "DrawObj.h"
#include "VspSurf.h"
#include "TMesh.h"
#include "SubSurface.h"
#include "GridDensity.h"
#include "ResultsMgr.h"
#include "TextureMgr.h"
#include "ColorMgr.h"
#include "MaterialMgr.h"
#include "DegenGeom.h"
#include "XSec.h"
#include "XSecCurve.h"
#include "XSecSurf.h"
#include "FeaStructure.h"
#include "SimpleTess.h"
#include "SimpleFeatureTess.h"
#include "AttributeManager.h"
#include "Color.h"
#include "VspCurve.h"

#include <string>
#include <vector>
#include <unordered_map>
#include <cstdio>

class XSecSurf;

// Type matching predominately performed by name matching -- use unique type names when
// adding new Geom types.  However, custom geoms each get a new type name and must be
// identified by matching ( type.m_Type == CUSTOM_GEOM_TYPE ).  Furthermore, this number
// must not change in the future -- i.e. CUSTOM_GEOM_TYPE must always == 9.  Otherwise,
// future users will not be able to open past files with custom geoms.
//
// In general, add any new XXX_GEOM_TYPE to this list before NUM_GEOM_TYPE and everything
// will be OK.  (Don't alphabetize or re-order this list).
//
enum { BASE_GEOM_TYPE, XFORM_GEOM_TYPE, GEOM_GEOM_TYPE, POD_GEOM_TYPE, FUSELAGE_GEOM_TYPE,
       MS_WING_GEOM_TYPE, BLANK_GEOM_TYPE, MESH_GEOM_TYPE, STACK_GEOM_TYPE, CUSTOM_GEOM_TYPE,
       PT_CLOUD_GEOM_TYPE, PROP_GEOM_TYPE, HINGE_GEOM_TYPE, CONFORMAL_GEOM_TYPE,
       ELLIPSOID_GEOM_TYPE, BOR_GEOM_TYPE, WIRE_FRAME_GEOM_TYPE, HUMAN_GEOM_TYPE,
       ROUTING_GEOM_TYPE, AUXILIARY_GEOM_TYPE, GEAR_GEOM_TYPE, NGON_GEOM_TYPE,
       COBRA_GEOM_TYPE, CLONE_GEOM_TYPE,
       MDC_BOD_GEOM_TYPE,
       MDC_PROTUB_GEOM_TYPE,
       MDC_INLET_GEOM_TYPE,
       MDC_FIN_GEOM_TYPE,
       NUM_GEOM_TYPE
     };

// A Geom of surfaces that are each skinned through an XSecSurf, and so each have a surface type of their own:
// a Custom component, or one built in C++ on XSecSurfGeom.
inline bool IsXSecSurfGeomType( int geom_type )
{
    return geom_type == CUSTOM_GEOM_TYPE || geom_type == MDC_BOD_GEOM_TYPE || geom_type == MDC_PROTUB_GEOM_TYPE ||
           geom_type == MDC_INLET_GEOM_TYPE || geom_type == MDC_FIN_GEOM_TYPE;
}

class GeomType
{
public:

    GeomType();
    GeomType( int id, const string& name, bool fixed_flag = false, const string& module_name = string(), const string& display_type = string() );
    // Destructor and copy/move operations are intentionally left implicit so vector<GeomType>
    // can move elements instead of deep-copying them.

    bool GetAdoptableFlag()
    {
        return m_AdoptableFlag;
    }

    int m_Type;
    string m_Name;
    bool m_FixedFlag;

    bool m_AdoptableFlag;

    string m_ModuleName;
    string m_DisplayName;

};

class Vehicle;

class GeomGuiDraw
{
public:

    GeomGuiDraw();
    virtual ~GeomGuiDraw();

    // Name the Geom whose textures and colors these are, their parent container.
    void SetOwnerID( const string & id )
    {
        m_TextureMgr.SetOwnerID( id );
        m_ColorMgr.SetOwnerID( id );
    }

    void SetDisplayType( int t )
    {
        m_DisplayType = t;
    }
    int GetDisplayType()
    {
        return m_DisplayType;
    }

    void SetDrawType( int t )
    {
        m_DrawType = t;
    }
    int  GetDrawType()
    {
        return m_DrawType;
    }

    void SetWireColor( double r, double g, double b )
    {
        m_ColorMgr.SetWireColor( r, g, b, 255 );
    }

    vec3d GetWireColor() const
    {
        const Color * wColor = m_ColorMgr.GetWireColor();
        return vec3d( wColor->m_Red.Get(), wColor->m_Green.Get(), wColor->m_Blue.Get() );
    }

    void SetMaterialToDefault();
    void SetMaterial( const std::string &name, double ambi[], double diff[], double spec[], double emis[], double shin );
    void SetMaterial( const std::string &name );

    // Display state, as opposed to appearance.  Not Parms and mostly not saved, so a Geom
    // replacing another copies them here.  Colour, material and textures are copied elsewhere.
    void CopyDisplaySettings( GeomGuiDraw & from )
    {
        m_DisplayType = from.GetDisplayType();
        m_DrawType = from.GetDrawType();
        m_DisplayChildrenFlag = from.GetDisplayChildrenFlag();
        m_DispSubSurfFlag = from.GetDispSubSurfFlag();
        m_DispFeatureFlag = from.GetDispFeatureFlag();
    }

    void SetDisplayChildrenFlag( bool f )
    {
        m_DisplayChildrenFlag = f;
    }
    void ToggleDisplayChildrenFlag()
    {
        m_DisplayChildrenFlag = !m_DisplayChildrenFlag;
    }
    bool GetDisplayChildrenFlag()
    {
        return m_DisplayChildrenFlag;
    }
    TextureMgr * getTextureMgr()
    {
        return &m_TextureMgr;
    }
    ColorMgr * getColorMgr()
    {
        return &m_ColorMgr;
    }
    Material * getMaterial()
    {
        return &m_Material;
    }
    const Material * getMaterial() const
    {
        return &m_Material;
    }
    void SetDispSubSurfFlag( bool f )
    {
        m_DispSubSurfFlag = f;
    }
    bool GetDispSubSurfFlag()
    {
        return m_DispSubSurfFlag;
    }
    void SetDispFeatureFlag( bool f )
    {
        m_DispFeatureFlag = f;
    }
    bool GetDispFeatureFlag()
    {
        return m_DispFeatureFlag;
    }
protected:

    int m_DisplayType; // Either Bezier Surface, Degen Surface, Degen Plate, or Degen Cambered Plate
    int  m_DrawType;

    bool m_DisplayChildrenFlag;
    bool m_DispSubSurfFlag;
    bool m_DispFeatureFlag;

    TextureMgr m_TextureMgr;
    ColorMgr m_ColorMgr;
    Material m_Material;
};

//==== Geom Base ====//
class GeomBase : public ParmContainer
{
public:
    GeomBase( Vehicle* vehicle_ptr );           // Default Constructor
    virtual ~GeomBase();                        // Destructor

    // Only used internally.  Do not need to move to API.
    enum { NONE, XFORM, TESS, SURF, HIGHLIGHT, GLOBAL_SCALE, APPEARANCE, NAME, SUBSURF };

    virtual GeomType GetType()
    {
        return m_Type;
    }
    virtual void SetType( const GeomType & type )
    {
        m_Type = type;
    }

    // What this Geom behaves like: its own type, unless it stands in for another Geom.
    // GetType says what it is (GUI screen, file, browser) and must not be redirected; ask this
    // when the question is what the Geom does.  Overrides must keep the const, or they become
    // a separate overload that callers never reach.
    virtual int GetBehaviorType() const
    {
        return m_Type.m_Type;
    }

    // The Geom whose behaviour this one stands in for, or itself.  Positions read from it are
    // that Geom's, not this one's: use it for what a Geom is, not where it is.
    virtual Geom* GetBehaviorGeom() = 0;

    // A Geom's role interface (joint, landing gear, rotor, mesh, ...), or null if it has none
    // or geom_ptr is null.
    //
    //     JointRole* joint = Geom::CastTo< JointRole >( parent );
    //
    // A plain dynamic_cast is not enough: a Clone implements every role, so the behaviour type
    // must also match the one the role names.
    template < typename T >
    static T* CastTo( GeomBase* geom_ptr )
    {
        if ( !geom_ptr || geom_ptr->GetBehaviorType() != T::BehaviorType() )
        {
            return nullptr;
        }

        return dynamic_cast< T* >( geom_ptr );
    }

    template < typename T >
    static const T* CastTo( const GeomBase* geom_ptr )
    {
        if ( !geom_ptr || geom_ptr->GetBehaviorType() != T::BehaviorType() )
        {
            return nullptr;
        }

        return dynamic_cast< const T* >( geom_ptr );
    }

    virtual void Update( bool fullupdate = true ) = 0;

    virtual void ParmChanged( Parm* parm_ptr, int type );
    virtual void ForceUpdate();

    virtual int CountParents( int count );
    virtual bool IsParentJoint() const;

    virtual void SetParentID( const string &id )
    {
        m_ParentID = id ;
        m_XFormDirty = true;
    }
    virtual string GetParentID()
    {
        return m_ParentID;
    }
    void ChangeParentID( const string &id, const string &sibling_id = string() );
    bool DependsOn( const string &id );
    virtual void GetDependencyIDs( vector< string > &ids );
    virtual string GetAncestorID( int gen );
    virtual void BuildAncestorList( vector< string > &ancestors );
    virtual void AddChildID( const string &id, const string &insert_after_id = string() );
    virtual void RemoveChildID( const string &id );
    virtual vector< string > GetChildIDVec()
    {
        return m_ChildIDVec;
    }
    virtual void SetChildIDVec( vector< string > & vec )
    {
        m_ChildIDVec = vec;
    }

    // Adds the ID once.  Whoever depends on this Geom re-adds itself on every update, and the
    // list is saved with the model, so the same ID arrives many times over.
    virtual void AddStepChildID( const string &id );
    virtual void RemoveStepChildID( const string &id );
    virtual vector< string > GetStepChildIDVec()
    {
        return m_StepChildIDVec;
    }

    virtual bool UpdatedParm( const string & id );

    virtual void LoadIDAndChildren( vector< string > & id_vec, bool check_display_flag = false );

    virtual bool IsMatch( const string& id_string );

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    GeomGuiDraw m_GuiDraw;

    bool m_XFormDirty;
    bool m_UpdateXForm;
    bool m_SurfDirty;
    // The surfaces are built but must be placed again by UpdatePostSurf.
    bool m_PostSurfDirty;
    // The surfaces changed, by either pass.
    bool m_UpdateSurf;
    bool m_TessDirty;
    bool m_UpdateTess;
    bool m_HighlightDirty;
    // The markers change though the geometry does not.
    bool m_MarkerDirty;
    bool m_UpdateMarker;
    bool m_FeaDirty;
    bool m_GlobalScaleDirty;

    // Name, colours and the subsurface list are not Parms, so changes to them are flagged here
    // and passed on like the other flags.
    bool m_AppearanceDirty;
    bool m_UpdateAppearance;
    bool m_NameDirty;
    bool m_UpdateName;
    bool m_SubSurfDirty;
    bool m_UpdateSubSurf;

    void SetDirtyFlag( int dflag );

    // Renaming is not a Parm change, so this sets m_NameDirty.
    virtual void SetName( const string& name, bool removeslashes = true );

    // The textures to draw this Geom with.  A Clone returns its original's rather than keeping
    // a copy.  Read only; the Texture editor works on the Geom's own list.
    virtual TextureMgr* GetDrawTextureMgr()
    {
        return m_GuiDraw.getTextureMgr();
    }

    // Whether this Geom generates its own name.  Such a name is overwritten every update, so
    // the Geom Browser refuses to rename it and shows it in italics.
    virtual bool NameIsAutomatic() const
    {
        return false;
    }

    virtual bool IsModelScaleSensitive() { return false; }

    // Mean aerodynamic chord of a wing-like Geom; 0 where the Geom has none of its own
    virtual double ComputeMAC() { return 0.0; }

    // Whether this Geom's origin belongs in its placed bounding box.  True for a landing gear,
    // whose ground plane is sized from the model box, so the origin stands in for it.
    virtual bool PlacedBBoxIncludesOrigin() const
    {
        return false;
    }

protected:

    virtual void SetDirtyFlags( Parm* parm_ptr );

    Vehicle* m_Vehicle;

    GeomType m_Type;

    string m_ParentID;                                  // ID of Parent (NONE == No Parent)
    vector< string > m_ChildIDVec;                      // Children ID
    // 'Step' children depend upon the parent, but are not directly descended from them.  I.e. they need to be
    // updated when the parent is updated, but they are not hierarchaicly related in the Geom tree.
    vector< string > m_StepChildIDVec;                  // Step-Children ID

    vector< string > m_UpdatedParmVec;
};

//==== Geom XForm ====//
class GeomXForm : public GeomBase
{
public:
    GeomXForm( Vehicle* vehicle_ptr );
    virtual ~GeomXForm();

    virtual void UpdateXForm();
    virtual void UpdateAttachParms();
    virtual void ComposeModelMatrix();
    virtual void ComposeAttachMatrix();
    virtual void SetCenter( double x, double y, double z )      { m_Center.set_xyz( x, y, z ); }
    virtual void ComputeCenter()
    {
        m_Center.set_xyz( 0.0, 0.0, 0.0 );
    }
    virtual void ResetScale();
    virtual void AcceptScale();
    virtual void Scale()
    {
        m_Scale = 1;
    }

    virtual void DeactivateXForms();
    virtual void SetIgnoreAbsFlag( bool val )
    {
        m_ignoreAbsFlag = val;
    }
    virtual void SetApplyAbsIgnoreFlag(bool val)
    {
        m_applyIgnoreAbsFlag = val;
    }


    Matrix4d getModelMatrix() const
    {
        return m_ModelMatrix;
    }

    Matrix4d getAttachMatrix()
    {
        return m_AttachMatrix;
    }

    virtual Matrix4d GetAncestorAttachMatrix( int gen );
    virtual Matrix4d GetAncestorModelMatrix( int gen );

    virtual bool RigidAttachedToParent() const;
    virtual void BuildRigidAttachedDescendantList( vector< string > &descendant ) const;

    Parm m_XLoc;                // XForm Translation
    Parm m_YLoc;
    Parm m_ZLoc;

    Parm m_XRelLoc;
    Parm m_YRelLoc;
    Parm m_ZRelLoc;

    Parm m_XRot;                // XForm Rotation
    Parm m_YRot;
    Parm m_ZRot;

    Parm m_XRelRot;
    Parm m_YRelRot;
    Parm m_ZRelRot;

    Parm m_Origin;                      // X-rotation origin
    vec3d m_Center;                     // Rotation center

    IntParm m_AbsRelFlag;
    IntParm m_TransAttachFlag;          // Flag to set translations attachment
    IntParm m_RotAttachFlag;            // Flag to set rotation attachment

    Parm m_ULoc;                        // UV Attachment Parameters
    Parm m_U0NLoc;
    BoolParm m_U01;
    Parm m_WLoc;

    Parm m_RLoc;                        // RST Attachment Parameters
    BoolParm m_R01;
    Parm m_R0NLoc;
    Parm m_SLoc;
    Parm m_TLoc;

    Parm m_LLoc;                        // LMN Attachment Parameters
    BoolParm m_L01;
    Parm m_L0LenLoc;
    Parm m_MLoc;
    Parm m_NLoc;

    Parm m_EtaLoc;                      // Eta attachment parameter

    Parm m_Scale;                       // Scaling Parameter
    Parm m_LastScale;

    vec3d m_AttachOrigin;
    vector < vec3d > m_AttachAxis;

protected:

    bool m_ignoreAbsFlag;
    bool m_applyIgnoreAbsFlag;          // Controls whether the ignoreAbsFlag is obeyed
    Matrix4d m_ModelMatrix;
    Matrix4d m_AttachMatrix;

};

//==== Geom  ====//
class Geom : public GeomXForm
{
public:

    Geom( Vehicle* vehicle_ptr );
    virtual ~Geom();

    // Scaling is a template method.  Scale() computes the incremental scale factor, dispatches to
    // the per-Geom ApplyScale( double ) hook (that Geom's own dimensional Parms and geom-specific nested
    // containers), and then always recurses into the Geom-common containers -- SubSurfaces, CFD
    // sources, and FEA structures -- so their dimensional Parms scale too.  Derived Geoms override
    // ApplyScale( double ), never Scale(), which guarantees the common containers are never missed.
    virtual void Scale();
    virtual void ApplyScale( double currentScale ) {}
    void ScaleCommonSubComponents( double currentScale );

    virtual void Update( bool fullupdate = true );
    virtual void LoadMainDrawObjs( vector< DrawObj* > & draw_obj_vec );
    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );

    //==== Markers ====//
    // Drawn to show function rather than shape -- a propeller's thrust and rotation, a hinge's
    // axes, an engine's stations.  Built with the placement, symmetry, flip and ID of placer,
    // which is this Geom or a Clone of it.  Editing highlights are not markers.
    virtual void BuildMarkerDrawObjs( Geom* placer, vector< DrawObj > &marker_vec )
    {
        marker_vec.clear();
    }

    // Which markers placer shows.  Run at every draw, since selection changes without an update.
    virtual void SetMarkerVisibility( Geom* placer, vector< DrawObj > &marker_vec )    {}

    // The Geom whose markers this Geom draws: itself, or the Geom it stands in for.
    virtual Geom* GetMarkerGeom()
    {
        return this;
    }

    // Whether the markers are what is picked (a Blank's axes, a hinge's frame), so they load
    // with the main draw objects.
    virtual bool LoadsMarkersAsMain()
    {
        return false;
    }

    // Shown with the feature lines, or when this Geom is selected.
    bool ShowsMarkers();

    // Reflects draw objects through this Geom's flip, for markers built from directions that
    // placement alone does not reflect.  Shaded triangles are rewound.
    void FlipDrawObjs( const vector< DrawObj* > &dobj_vec );

    virtual void SetColor( double r, double g, double b );
    virtual vec3d GetColor() const;

    virtual void SetMaterialToDefault();
    virtual void SetMaterial( const std::string &name, double ambi[], double diff[], double spec[], double emis[], double shin );
    // Read only.  Changes go through SetMaterial so they are announced.
    virtual const Material * GetMaterial() const;
    virtual void SetMaterial( const Material &mat );

    virtual bool GetSetFlag( int index ) const;
    virtual vector< bool > GetSetFlags()
    {
        return m_SetFlags;
    }
    virtual void SetSetFlag( int index, bool f );
    virtual void UpdateSets();

    virtual void Show();
    virtual void NoShow();

    virtual const VspSurf* GetSurfPtr( int indx ) const;

    virtual const VspSurf* GetMainSurfPtr( int indx ) const;

    // The translation ShiftNoseToOrigin last gave the main surfaces.
    vec3d GetNoseShift() const
    {
        return m_NoseShift;
    }

    virtual const vector<VspSurf> * GetSurfVecPtr() const
    {
        return &m_SurfVec;
    }
    virtual int GetNumMainSurfs() const
    {
        return m_MainSurfVec.size();
    }

    static vector < int > GetNonSurfaceTypeVec();
    virtual bool isNonSurfaceType();
    virtual bool isSurfaceType() { return !isNonSurfaceType(); };

    // Avoid using this method as it makes a complete copy of m_MainSurfVec, which can be expensive.  Particularly
    // for propellers with a large number of blades.  It should only be used if the caller needs a copy of all surfaces
    // that will be modified.  Currently the only caller is ConformalGeom.
    virtual void GetMainSurfVecCopy( vector<VspSurf> &surf_vec ) const
    {
        surf_vec = m_MainSurfVec;
    }

    virtual void GetMainTessVecCopy( vector <SimpleTess> &tess_vec ) const
    {
        tess_vec = m_MainTessVec;
    }

    virtual void GetMainFeatureTessVecCopy( vector <SimpleFeatureTess> &tess_vec ) const
    {
        tess_vec = m_MainFeatureTessVec;
    }

    virtual void GetMainDegenGeomPreviewCopy( vector< DegenGeom > & degen_vec ) const
    {
         degen_vec = m_MainDegenGeomPreviewVec;
    }

    // The points of surface isurf, symmetric copies included, as the display type shows it.
    virtual bool GetDisplayTessPnts( int isurf, vector< vec3d > & pnts );

    // Whether capping changed each main surface.  A Clone copies these with the capped surfaces.
    virtual void GetCapSuccessCopy( vector< bool > & umin_vec, vector< bool > & umax_vec ) const
    {
        umin_vec = m_CapUMinSuccess;
        umax_vec = m_CapUMaxSuccess;
    }
    virtual int GetNumSymFlags() const;
    virtual int GetNumTotalSurfs() const;
    virtual int GetNumTotalHrmSurfs() const;
    virtual int GetNumSymmCopies() const;

    virtual vector<VspSurf> GetDegenSurfVec();

    virtual int GetSurfType( int indx ) const;
    virtual int GetMainSurfType( int indx ) const;
    virtual int GetMainCFDSurfType( int indx ) const;

    virtual bool GetFlipNormal( int indx ) const;
    virtual bool GetMainFlipNormal( int indx ) const;

    virtual double GetUMax( int indx ) const;
    virtual double GetMainUMax( int indx ) const;

    virtual double GetUMapMax( int indx ) const;
    virtual double GetMainUMapMax( int indx ) const;

    virtual double GetWMax( int indx ) const;
    virtual double GetMainWMax( int indx ) const;

    bool GetCapUMinSuccess( int indx ) const { return m_CapUMinSuccess[indx]; }
    bool GetCapUMaxSuccess( int indx ) const { return m_CapUMaxSuccess[indx]; }

    // Always writes symindexs, so an out of range imain is an empty answer rather than
    // whatever the caller happened to have there.
    virtual void GetSymmIndexs( int imain, vector < int > & symindexs )
    {
        symindexs.clear();

        if ( imain >= 0 && imain < m_SurfSymmMap.size() )
        {
            symindexs = m_SurfSymmMap[ imain ];
        }
    }

    virtual int GetMainSurfID( int surfnum )
    {
        if ( surfnum >= 0 && surfnum < m_MainSurfIndxVec.size() )
        {
            return m_MainSurfIndxVec[ surfnum ];
        }
        else
        {
            return -1;
        }
    }

    virtual int GetSurfCopyIndx( int surfnum ) const
    {
        if ( surfnum >= 0 && surfnum < m_SurfCopyIndx.size() )
        {
            return m_SurfCopyIndx[ surfnum ];
        }
        else
        {
            return -1;
        }
    }

    virtual vec3d CompPnt01(const int &indx, const double &u, const double &w);
    virtual void GetUWTess01( const int &indx, vector < double > &u, vector < double > &w );
    virtual void GetUWTessSurf( const int &indx, vector < double > &u, vector < double > &w, const int &n_ref = 0 );

    virtual vec3d CompTanU( const int &indx, const double &u, const double &w );
    virtual vec3d CompTanW( const int &indx, const double &u, const double &w );

    virtual vec3d CompPntRST( const int &indx, const double &r, const double &s, const double &t );
    virtual vec3d CompTanR( const int &indx, const double &r, const double &s, const double &t );
    virtual vec3d CompTanS( const int &indx, const double &r, const double &s, const double &t );
    virtual vec3d CompTanT( const int &indx, const double &r, const double &s, const double &t );

    virtual bool CompRotCoordSys( const int &indx, const double &u, const double &w, Matrix4d &rotmat );
    virtual bool CompTransCoordSys( const int &indx, const double &u, const double &w, Matrix4d &transmat );
    virtual bool CompRotCoordSysRST( const int &indx, const double &r, const double &s, const double &t, Matrix4d &rotmat );
    virtual bool CompTransCoordSysRST( const int &indx, const double &r, const double &s, const double &t, Matrix4d &transmat );
    virtual bool CompRotCoordSysLMN( const int &indx, const double &l, const double &m, const double &n, Matrix4d &rotmat );
    virtual bool CompTransCoordSysLMN( const int &indx, const double &l, const double &m, const double &n, Matrix4d &transmat );

    virtual void ConvertRSTtoLMN( const int &indx, const double &r, const double &s, const double &t, double &l_out, double &m_out, double &n_out );
    virtual void ConvertRtoL( const int &indx, const double &r, double &l_out );
    virtual void ConvertLMNtoRST( const int &indx, const double &l, const double &m, const double &n, double &r_out, double &s_out, double &t_out );
    virtual void ConvertLtoR( const int &indx, const double &l, double &r_out );

    virtual double ProjPnt01I( const vec3d & pt, int &surf_indx, double &u, double &w );
    virtual double AxisProjPnt01I( const int &iaxis, const vec3d &pt, int &surf_indx_out, double &u_out, double &w_out );

    virtual vector < Matrix4d > GetFeaTransMatVec()
    {
        return m_FeaTransMatVec;
    }

    vector < Matrix4d > GetTransMatVec()
    {
        return m_TransMatVec;
    }

    // One matrix for each symmetric copy of the Geom, where GetTransMatVec has one for each surface.
    // A Geom with no surface map, a Blank, has one per copy already.
    vector < Matrix4d > GetCopyTransMatVec()
    {
        vector < int > symindexs;
        GetSymmIndexs( 0, symindexs );
        if ( symindexs.empty() )
        {
            return m_TransMatVec;
        }

        vector < Matrix4d > tmv;
        tmv.reserve( symindexs.size() );
        for ( int j = 0; j < ( int )symindexs.size(); j++ )
        {
            if ( symindexs[ j ] >= 0 && symindexs[ j ] < ( int )m_TransMatVec.size() )
            {
                tmv.push_back( m_TransMatVec[ symindexs[ j ] ] );
            }
        }
        return tmv;
    }

    //==== XSec Surfs ====//
    virtual int GetNumXSecSurfs() const
    {
        return 0;
    }
    virtual XSecSurf* GetXSecSurf( int index )
    {
        return nullptr;
    }


    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    virtual xmlNodePtr EncodeGeom( xmlNodePtr & node );
    virtual xmlNodePtr DecodeGeom( xmlNodePtr & node );

    virtual void ReadV2File( xmlNodePtr &root );

    virtual int GetSymFlag() const;

    // Reflection about the coordinate planes of the shape's own frame, applied before placement
    // and symmetry, so the shape flips while the Geom stays put.  Planes use m_SymPlanFlag bits.
    virtual Matrix4d GetFlipMat() const;

    // Whether the flip reverses the shape (an odd number of planes).
    virtual bool GetFlipReversesNormal() const;

    // Planes the shape is reflected about.  A Clone adds its original's.
    virtual int GetFlipFlag() const;

    // How many of the three planes the flip reflects about.
    int GetNumFlipPlanes() const;

    // False for a Blank, which only places its children, and a route, which runs through
    // points on other Geoms.
    virtual bool FlipApplies() const;

    // The placement with the flip applied.  Use it to take shape-frame results to world; the
    // model matrix places the Geom and its children and has no flip.
    Matrix4d GetShapeMatrix() const;

    // Surface tessellation.  Public so a Clone can defer to its original's scheme.
    virtual void GetUWTess( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen, vector< double > &utess, vector< double > &vtess, const int & n_ref = 0 ) const;

    virtual void UpdateTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen, vector< vector< vec3d > > &pnts, vector< vector< vec3d > > &norms, vector< vector< vec3d > > &uw_pnts, const int & n_ref = 0 ) const;

    virtual void UpdateSplitTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, vector< vector< vector< vec3d > > > &pnts, vector< vector< vector< vec3d > > > &norms ) const;

    // Whether the tessellation takes each of an end cap's u patches as a section of its own, rather than the
    // whole cap as one.
    virtual bool TessCapPatches() const
    {
        return false;
    }

    virtual vector< TMesh* > CreateTMeshVec( bool skipnegflipnormal, const int & n_ref = 0 ) const;
    vector< TMesh* > CreateTMeshVec( const vector<VspSurf> &surf_vec, bool skipnegflipnormal, const int & n_ref = 0 ) const;

    // Set during an export that wants one propeller blade rather than the whole rotor.  On Geom
    // rather than PropGeom so a Clone of a propeller answers the same.
    void SetExportMainSurf( bool b )                 { m_ExportMainSurf = b; }

    virtual BndBox GetBndBox() const
    {
        return m_BBox;
    }
    virtual void SetBndBox( const BndBox & b )
    {
        m_BBox = b;
    }
    virtual BndBox GetScaleIndependentBndBox() const
    {
        return m_ScaleIndependentBBox;
    }
    virtual bool IsBndBoxScaleDependent() const
    {
        return m_BBox != m_ScaleIndependentBBox;
    }

    // The Geom whose Parasite Drag settings this one uses
    virtual Geom* GetParasiteDragGeom()
    {
        return this;
    }

    virtual Geom* GetBehaviorGeom()
    {
        return this;
    }

    // The two boxes before symmetry and placement, so a Clone can lay out its own from them.
    virtual void GetMainBBoxes( BndBox &main_box, BndBox &scale_independent_main_box ) const
    {
        main_box = m_MainBBox;
        scale_independent_main_box = m_ScaleIndependentMainBBox;
    }

    // name and id label the files; empty means this Geom's own.  A Clone of a wing or propeller
    // has its original write the shape under the Clone's name and ID.
    virtual void WriteAirfoilFiles( FILE* meta_fid, const string &name = string(), const string &id = string() );
    virtual void WriteBezierAirfoil( const string & file_name, double foilsurf_u_location );
    virtual void WriteSeligAirfoil( const string & file_name, double foilsurf_u_location );
    virtual vector < vec3d > GetAirfoilCoordinates( double foilsurf_u_location );

    virtual void WriteXSecFile( int geom_no, FILE* dump_file );
    virtual void WritePLOT3DFileExtents( FILE* dump_file );
    virtual void WritePLOT3DFileXYZ( FILE* dump_file );

    virtual void SetupPMARCFile( int &ipatch, vector < int > &idpat );
    virtual void WritePMARCGeomFile(FILE *dump_file, int &ipatch, vector<int> &idpat, vector < int > &wstart, vector < int > &wend);
    virtual void WritePMARCWakeFile(FILE *dump_file, int &ipatch, vector<int> &idpat, vector < int > &wstart, vector < int > &wend);
    virtual void WriteStl( FILE* fid ) {};
    virtual void WriteX3D( xmlNodePtr node );
    virtual void WritePovRay( FILE* fid, int comp_num );
    virtual void WritePovRayTri( FILE* fid, const vec3d& v, const vec3d& n, bool comma = true );
    virtual void CreateGeomResults( Results* res );

    virtual void ChangeID( const string &id );

    //==== Sub Surface Management Methods ====//
    virtual void AddSubSurf( SubSurface* sub_surf )
    {
        sub_surf->SetParentContainer( m_ID );
        m_SubSurfVec.push_back( sub_surf );
    }
    virtual SubSurface* AddSubSurf( int type, int surfindex );
    virtual bool ValidSubSurfInd( int ind );
    virtual void DelSubSurf( int ind );
    virtual SubSurface* GetSubSurf( int ind );
    virtual SubSurface* GetSubSurf( const string & id );
    virtual int GetSubSurfIndex( const string & id );
    virtual void ReorderSubSurf( const string & id, int action );
    virtual vector< SubSurface* > GetSubSurfVec()
    {
        return m_SubSurfVec;
    }

    virtual int NumSubSurfs()
    {
        return m_SubSurfVec.size();
    }
    virtual void RecolorSubSurfs( int active_ind );

    // Hands every subsurface this Geom holds to another, and is left holding none.  Whatever
    // the destination was carrying is deleted first.  Handed over rather than copied, so the
    // subsurfaces keep their IDs and their Parm IDs.
    virtual void HandSubSurfsTo( Geom* to );

    //==== FeaStructure Data =====//
    vector < FeaStructure* > GetFeaStructVec()
    {
        return m_FeaStructVec;
    }
    virtual FeaStructure* AddFeaStruct( bool initskin, int surf_index );
    virtual FeaStructure* GetFeaStruct( int fea_struct_ind );
    virtual int GetFeaStructIndex( const string & structure_id );
    virtual void DeleteFeaStruct( int index );
    virtual bool ValidGeomFeaStructInd( int index );
    virtual int NumGeomFeaStructs()
    {
        return m_FeaStructVec.size();
    }

    // Hands every structure this Geom holds to another, and is left holding none.  For when one
    // Geom takes another's place: a structure is a Geom's own work and would otherwise be freed
    // with it.  Each is told which Geom it belongs to now.
    virtual void HandFeaStructsTo( Geom* to );

    // The same, for the CFD mesh sources.  Whatever the destination was carrying is dropped
    // first: a Geom taking another's place wants that Geom's sources, not the ones it was
    // copied from.
    virtual void HandCfdSourcesTo( Geom* to );

    //===== Degenerate Geometry =====//
    virtual void CreateDegenGeom( vector<DegenGeom> &dgs, bool preview = false, const int & n_ref = 0 );
    virtual void CreateMainDegenGeomPreview( vector<DegenGeom> &dgs );
    virtual void CreateDegenGeom( vector <VspSurf> &surf_vec, const int &nsurf, vector<DegenGeom> &dgs, bool preview, const int & n_ref );
    virtual void CreateDegenGeom( VspSurf &surf, int isurf, DegenGeom &degenGeom, bool preview, const int & n_ref );
    virtual void CreateDegenGeom( DegenGeom &degenGeom, const vector< vector< vec3d > > &pnts, const vector< vector< vec3d > > &nrms, const vector< vector< vec3d > > &uwpnts,
                                  bool urootcap, int isurf, bool preview, bool flipnormal, int surftype, int cfdsurftype, VspSurf *fs );

    IntParm m_TessU;
    LimIntParm m_TessW;

    IntParm m_SymAncestor;
    BoolParm m_SymAncestOriginFlag;
    IntParm m_SymPlanFlag;
    IntParm m_SymAxFlag;
    IntParm m_SymRotN; // Number Axial Symmetric Objects

    // Which planes the shape is shown reflected about.
    IntParm m_FlipFlag;

    //==== Mass Properties ====//
    IntParm  m_MassPrior;
    Parm     m_Density;
    Parm     m_MassArea;
    BoolParm m_ShellFlag;
    Parm     m_PointMass;
    Parm     m_CGx;
    Parm     m_CGy;
    Parm     m_CGz;
    Parm     m_Ixx;
    Parm     m_Iyy;
    Parm     m_Izz;
    Parm     m_Ixy;
    Parm     m_Ixz;
    Parm     m_Iyz;

    //==== Negative Volume Properties (GUI Purposes) ====//
    BoolParm m_NegativeVolumeFlag;

    Parm m_BbXLen;
    Parm m_BbYLen;
    Parm m_BbZLen;
    Parm m_BbXMin;
    Parm m_BbYMin;
    Parm m_BbZMin;

//XSec Surfs
//Bounding Boxes
//Color
//Material
//Display Flags
//OtherData

    virtual void SetGeomProjectVec3d( const vector < vector < vec3d > > &polyvec, int dir_index )
    {
        m_GeomProjectVec3d[dir_index] = polyvec;
    }
    virtual vector < vector < vec3d > > GetGeomProjectVec3d( int dir_index )
    {
        return m_GeomProjectVec3d[dir_index];
    }
    virtual void ClearGeomProjectVec3d()
    {
        m_GeomProjectVec3d.clear();
        m_GeomProjectVec3d.resize( 3 );
    }

    virtual void SetForceXSecFlag( bool flag )
    {
        m_ForceXSecFlag = flag;
    }
    virtual bool GetForceXSecFlag( )
    {
        return m_ForceXSecFlag;
    }

//  //==== Structures ====//
//  void SetCurrPartID( int pid )           { currPartID = pid; }
//  int  GetCurrPartID()                    { return currPartID; }
//  void DelCurrPart();
//  void AddStructurePart( Part* part )     { partVec.push_back( part ); }
//  vector< Part* > getStructurePartVec()   { return partVec; }

    //==== Sources for CFD Mesh ====//
    virtual void AddDefaultSources( double base_len = 1.0 )                       {}
    virtual void SetCurrSourceID( int sid )
    {
        currSourceID = sid;
    }
    virtual int  GetCurrSourceID()
    {
        return currSourceID;
    }
    virtual void DelCurrSource();
    virtual void DelAllSources();
    virtual void UpdateSources();
    virtual BaseSource* CreateSource( int type );
    virtual BaseSimpleSource* CreateSimpleSource( int type );
    virtual void AddCfdMeshSource( BaseSource* source )
    {
        source->SetParentContainer( m_ID );
        m_MainSourceVec.push_back( source );
        ReSuffixSourceGroupNames();
    }

    // Number each source's group by its place, as they are added and removed.
    void ReSuffixSourceGroupNames();
    virtual vector< BaseSource* > GetCfdMeshMainSourceVec()
    {
        return m_MainSourceVec;
    }
    // A number no other update of any Geom has had, taken at the Geom's last update
    long long GetUpdateStamp() const
    {
        return m_UpdateStamp;
    }

    // Removes the sources past index n and returns them.  Lets a Clone take the default sources
    // its original adds.
    virtual void TakeCfdMeshSourcesAfter( int n, vector< BaseSource* > & source_vec );
    virtual vector< BaseSimpleSource* > GetCfdMeshSimpSourceVec()
    {
        return m_SimpSourceVec;
    }
    virtual void GetInteriorPnts( vector< vec3d > & pVec )  {}

    //==== Wake for CFD Mesh ====//
    virtual void SetWakeActiveFlag( bool flag )
    {
        m_WakeActiveFlag.Set( flag );
    }
    virtual bool GetWakeActiveFlag() const
    {
        return m_WakeActiveFlag();
    }
    virtual void AppendWakeData( vector < piecewise_curve_type >& curve_vec, vector < double >& wake_scale_vec, vector < double >& wake_angle_vec );
    virtual bool HasWingTypeSurfs();

    //=== End Cap Parms ===//
    ListIntParm m_CapUMinOption;
    IntParm m_CapUMinTess;
    ListIntParm m_CapUMaxOption;

    Parm m_CapUMinLength;
    Parm m_CapUMinOffset;
    Parm m_CapUMinStrength;
    BoolParm m_CapUMinSweepFlag;
    BoolParm m_CapUMinRelFlag;
    Parm m_CapUMinLengthDim;
    Parm m_CapUMinOffsetDim;
    Parm m_CapUMinRadius;
    Parm m_CapUMinRadiusDim;
    Parm m_CapUMinOgiveAngle;
    Parm m_CapUMinPowerExp;
    Parm m_CapUMinHaackC;
    BoolParm m_CapUMinTruncFlag;
    BoolParm m_CapUMinShearFlag;
    BoolParm m_CapUMinScaledFlag;

    Parm m_CapUMaxLength;
    Parm m_CapUMaxOffset;
    Parm m_CapUMaxStrength;
    BoolParm m_CapUMaxSweepFlag;
    BoolParm m_CapUMaxRelFlag;
    Parm m_CapUMaxLengthDim;
    Parm m_CapUMaxOffsetDim;
    Parm m_CapUMaxRadius;
    Parm m_CapUMaxRadiusDim;
    Parm m_CapUMaxOgiveAngle;
    Parm m_CapUMaxPowerExp;
    Parm m_CapUMaxHaackC;
    BoolParm m_CapUMaxTruncFlag;
    BoolParm m_CapUMaxShearFlag;
    BoolParm m_CapUMaxScaledFlag;
    bool m_CappingDone;

    // Where the UMin cap's length and offset place its tip, or the middle of the end with no cap, on the
    // first main surface; found before capping.
    vec3d m_CapUMinTipPnt;
    bool m_CapUMinTipFound;

    //==== Wake for CFD Mesh ====//
    BoolParm m_WakeActiveFlag;
    Parm m_WakeScale;
    Parm m_WakeAngle;

    //==== Parasite Drag Parms ====//
    IntParm m_FFBodyEqnType;
    IntParm m_FFWingEqnType;
    Parm m_PercLam;
    Parm m_FFUser;
    Parm m_Q;
    Parm m_Roughness;
    Parm m_TeTwRatio;
    Parm m_TawTwRatio;
    IntParm m_GroupedAncestorGen;
    BoolParm m_ExpandedListFlag;

    //==== Basic Geom XSec Functions - Override ====//
    virtual void CutXSec( int index )               {}
    virtual void CopyXSec( int index )              {}
    virtual void PasteXSec( int index )             {}
    virtual void InsertXSec( int index, int type )  {}

    void WriteFeatureLinesDXF( FILE * file_name, const BndBox &dxfbox );
    void WriteProjectionLinesDXF( FILE * file_name, const BndBox &dxfbox );
    vector < vector< vec3d > > GetGeomProjectionLines( int view, const vec3d &offset );
    void WriteFeatureLinesSVG( xmlNodePtr root, const BndBox &dxfbox );
    void WriteProjectionLinesSVG( xmlNodePtr root, const BndBox &dxfbox );

    virtual void OffsetXSecs( double off )          {}

    virtual void UpdateDegenDrawObj();

    virtual void ExportSurfacePatches( vector< string > &surf_res_ids );

    virtual void UpdateTess( const VspSurf & surf, bool capUMinSuccess, bool capUMaxSuccess, SimpleTess &tess, SimpleFeatureTess &featureTess );

protected:

    bool m_UpdateBlock;
    long long m_UpdateStamp;

    virtual void UpdateSurf() = 0;
    virtual void UpdateEndCaps();
    void UpdateCapDims( const VspSurf &surf, bool umax );
    static vector < int > CapTypes( bool body );
    static bool ProfileCap( int capType );

    // Translate the capped main surfaces so the chosen coordinates of the first one's nose tip are
    // zero.  The tip is where the nose cap's length and offset place it, or with no cap the middle
    // of the end.  Every main surface moves by the same amount, so their layout is kept.  An XSec
    // Geom's XSecs stay where they are, so their drawing is moved by the same amount.
    void ShiftNoseToOrigin( bool xflag, bool yflag, bool zflag );

    virtual void UpdateEngine()   {};
    virtual void UpdateFeatureLines();
    virtual void UpdateLCurve();
    virtual void UpdateFlags();
    void CapSurf( VspSurf & surf, bool & umin_success, bool & umax_success, bool setdims );
    void UpdateCapParms();
    void UpdateSurfFlags( VspSurf & surf );
    virtual void UpdateSymmAttach( int num_main );
    virtual void UpdateSymmAttach();
    virtual void UpdateSurfVec();
    virtual void UpdateCopyXFormParms() {};
    virtual void UpdateCopySurfParms() {};
    virtual void UpdateCopyTessParms() {};
    virtual void UpdateCopyAppearance() {};
    virtual void UpdateCopyName() {};
    virtual void UpdateCopySubSurfs() {};

    // T must have methods .FlipNormal() and .Transform( Matrix4d )
    template <typename T>
    void ApplySymm( vector<T> const &source, vector<T> &dest )
    {
        if ( source.empty() )
        {
            dest.clear();
            return;
        }

        int num_main = source.size();
        unsigned int num_surf = GetNumSymmCopies() * num_main;

        dest.resize( num_surf );
        if ( m_TransMatVec.size() == num_surf )
        {
            // Symmetry reverses each copy relative to the main one; a flip reverses every copy.
            bool reversed = GetFlipReversesNormal();

            for ( int i = 0; i < num_surf; ++i )
            {
                dest[ i ] = source[ m_MainSurfIndxVec[i] ];
                if ( m_FlipNormalVec[ i ] != m_FlipNormalVec[ m_MainSurfIndxVec[ i ] ] )
                {
                    dest[ i ].FlipNormal();
                }
                if ( reversed )
                {
                    dest[ i ].FlipNormal();
                }
                dest[i].Transform( m_TransMatVec[i] ); // Apply total transformation to main surfaces
            }
        }
        else
        {
            if ( m_SurfSymmMap.empty() )
            {
                dest = source;
                return;
            }

            // Get symmetry as applied to main surface.
            vector < int > symindexs = m_SurfSymmMap[ 0 ];

            int k = 0;
            for ( int i = 0; i < num_main; ++i )
            {
                // Apply treatment applied to main surface copies to source
                for ( int j = 0; j < symindexs.size(); ++j )
                {
                    dest[ k ] = source[ i ];

                    if ( m_FlipNormalVec[ symindexs[ j ] ] )
                    {
                        dest[ k ].FlipNormal();
                    }
                    dest[ k ].Transform( m_TransMatVec[ symindexs[ j ] ] );

                    k++;
                }
            }
        }
    }

    virtual void UpdateGrandChildren( Geom* grandparent, bool fullupdate );
    virtual void UpdateChildren( bool fullupdate );
    virtual void UpdateStepChildren( bool fullupdate );
    virtual void UpdateBBox();

    // Fills the two main boxes.  A surface sized from the model box is not scale independent
    // and goes in the first box only.
    virtual void UpdateMainBBox();

    // One main box laid out by this Geom's symmetry and placement.
    virtual BndBox PlaceMainBBox( const BndBox & main_box ) const;

    virtual void UpdateDrawObj();
    virtual void UpdateHighlightDrawObj()    {};
    virtual void UpdateMarkerDrawObj();
    virtual void LoadMarkerDrawObjs( vector< DrawObj* > & draw_obj_vec );

    virtual void UpdatePreTess()   {};
    // Moves the finished main surfaces.  It runs after every pass that builds them, whenever
    // m_SurfDirty or m_PostSurfDirty is set, so it can run alone.
    virtual void UpdatePostSurf()   {};

    virtual void UpdateMainTessVec();
    virtual void UpdateTessVec();

    virtual void UpdateMainDegenGeomPreview();
    virtual void UpdateDegenGeomPreview();

    vector<VspSurf> m_MainSurfVec;
    vector<VspSurf> m_SurfVec;

    // Hand out m_MainSurfVec where m_SurfVec would normally go.  See SetExportMainSurf.
    bool m_ExportMainSurf;
    vector<int> m_MainSurfIndxVec;
    vector< vector< int > > m_SurfSymmMap;
    vector<int> m_SurfCopyIndx;
    vector< Matrix4d > m_SymmTransMatVec; // Transformation mats, one for each symmetry type.
    vector< Matrix4d > m_TransMatVec; // Vector of transformation matrixes
    vector< Matrix4d > m_FeaTransMatVec; // Vector of transformation matrixes
    vector< bool > m_FlipNormalVec;
    vector<DrawObj> m_WireShadeDrawObj_vec;
    vector<DrawObj> m_FeatureDrawObj_vec;
    DrawObj m_HighlightDrawObj;
    DrawObj m_PtMassCGDrawObj;
    vector<DrawObj> m_AxisDrawObj_vec;
    vector<DrawObj> m_DegenPlateDrawObj_vec;
    vector<DrawObj> m_DegenSurfDrawObj_vec;
    vector<DrawObj> m_DegenCamberPlateDrawObj_vec;
    vector<DrawObj> m_DegenSubSurfDrawObj_vec;
    vector<DrawObj> m_MarkerDrawObj_vec;

    vector <SimpleTess> m_MainTessVec;
    vector <SimpleTess> m_TessVec;
    vector <SimpleFeatureTess> m_MainFeatureTessVec;
    vector <SimpleFeatureTess> m_FeatureTessVec;

    vector< DegenGeom > m_MainDegenGeomPreviewVec;
    vector< DegenGeom > m_DegenGeomPreviewVec;

    // Before symmetry and placement.
    BndBox m_MainBBox;
    BndBox m_ScaleIndependentMainBBox;

    BndBox m_BBox;
    // Similar to m_BBox, but it omits surfaces that automatically scale with the model size.  These include
    // EngineGeom (for extended inlet / exhaust), GearGeom (ground plane), and AuxiliaryGeom (burst zones).
    BndBox m_ScaleIndependentBBox;

    vector< bool > m_SetFlags;

    vector<SubSurface*> m_SubSurfVec;

    vector < vector < vector < vec3d > > > m_GeomProjectVec3d; // Vector of projection lines for each view direction (x, y, or z)
    bool m_ForceXSecFlag; // Flag to force feature lines at xsecs

//  //==== Structure Parts ====//

    vector< FeaStructure* > m_FeaStructVec;     // Vector of FeaStructures for this Geom
    int m_FeaStructCount; // Counter used for creating unique name for structures

    //==== CFD Mesh Sources ====//
    int currSourceID;
    vector< BaseSource* > m_MainSourceVec;
    vector< BaseSimpleSource* > m_SimpSourceVec;

    vector< bool > m_CapUMinSuccess;
    vector< bool > m_CapUMaxSuccess;

    // The translation ShiftNoseToOrigin gave the main surfaces.
    vec3d m_NoseShift;

    enum { V2_NO_SYM = 0,
           V2_XY_SYM = 1,
           V2_XZ_SYM = 2,
           V2_YZ_SYM = 3
    };

    enum { V2_POS_ATTACH_NONE = 0,
           V2_POS_ATTACH_FIXED = 1,
           V2_POS_ATTACH_UV = 2,
           V2_POS_ATTACH_MATRIX = 3,
    };
};

//==== GeomXSec  ====//
class GeomXSec : public Geom
{
public:
    GeomXSec( Vehicle* vehicle_ptr );
    virtual ~GeomXSec();

    virtual void Update( bool fullupdate = true );

    virtual XSecSurf* GetXSecSurf( int index )
    {
        return &m_XSecSurf;
    }

    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );

    virtual XSec* GetXSec( int index );
    virtual void AddDefaultSourcesXSec( double base_len, double len_ref, int ixsec );

    virtual void SetActiveXSecType(int type);

    virtual void OffsetXSecs( double off );

    virtual int ClearSkinning( const int & i_xs = -1 );

    //==== Section Cut/Copy/Paste/Insert ====//
    // Whole sections, from FirstEditableXSec() on.  Insert puts a section after index.
    virtual void CutXSec( int index );
    virtual void CopyXSec( int index );
    virtual void PasteXSec( int index );
    virtual void InsertXSec( int index, int type );

    // The same on the section the GUI is editing.  Insert takes that section's curve type.
    void CutActiveXSec();
    void CopyActiveXSec();
    void PasteActiveXSec();
    void InsertActiveXSec();

    // Copy or paste a section's curve alone, leaving the section's placement and skinning.
    // Every section, a Wing's first included, has a curve.
    void CopyXSecCurve( int index );
    void PasteXSecCurve( int index );

    // The first section that can be cut, copied, pasted or inserted after.
    virtual int FirstEditableXSec()                 { return 0; }
    // The last section a new one can be inserted after.
    virtual int LastInsertAfterXSec()               { return m_XSecSurf.NumXSec() - 2; }
    // The index of the section the GUI is editing.
    virtual IntParm & ActiveSectParm()              { return m_ActiveXSec; }

    //==== User defined skinning spines ====//
    // A spine runs the length of the body, so its position and symmetry are the same on
    // every XSec while its values are not.  Add and delete reach every XSec; SyncSkinSpines
    // copies position and symmetry from the active XSec, which is the one the GUI edits.
    virtual double SuggestSkinSpineW01();
    virtual int AddSkinSpine( double w01 );

    // Whether a spine placed at w01 would survive the station merge rather than vanish into
    // a station already there.
    virtual bool SkinSpineW01IsClear( double w01 );
    virtual void DelSkinSpine( int index );
    virtual void DelAllSkinSpines();
    virtual int NumSkinSpines();

    // The name belongs to the whole spine, so it is read and written on cross section 0 and
    // synced outwards from there, the same way the position and the symmetry flags are.
    virtual string GetSkinSpineName( int index );
    virtual void SetSkinSpineName( int index, const string & name );
    virtual void SyncSkinSpines();

    // Which spine the Skinning tab is editing, so its vectors can be drawn apart from the
    // rest.  Nothing about the surface depends on it, so it only dirties the highlight.
    virtual void SetActiveSkinSpine( int index );

    // One draw object per colour, since a DrawObj carries a single colour and the point of
    // this is to tell the stations apart.  The side entries are indexed by
    // SkinXSec::SKIN_SIDE_*, so a side's station number is its own draw object.
    enum { SKIN_DRAW_RIGHT = 0,
           SKIN_DRAW_BOTTOM,
           SKIN_DRAW_LEFT,
           SKIN_DRAW_TOP,
           SKIN_DRAW_SPINE,
           SKIN_DRAW_ACTIVE_SPINE,
           NUM_SKIN_DRAW };

    // The DrawObj colour each of those is drawn in.  Shared with the Skinning tab, which keys
    // its dividers with the same answer -- a key that can drift from what it keys is worse
    // than no key at all.
    static int SkinDrawColor( int k );

    IntParm m_ActiveXSec;

    // The tangent term is what the loft is usually shaped by, so it is drawn by default.
    // The curvature term is off by default: it doubles the count of vectors meeting at a
    // cross section, and most models never enforce it.
    BoolParm m_ShowSkinningTanFlag;
    BoolParm m_ShowSkinningCurveFlag;

protected:

    // Fill the section just inserted at index from the one before it.
    virtual void InitInsertedXSec( int index )      {}

    // The section at index is new, holds a new curve or follows a new neighbor.  It is
    // placed again on the next Update.
    virtual void XSecChanged( int index );

    virtual void UpdateDrawObj();
    virtual void UpdateHighlightDrawObj();

    // Build lines showing the skinning derivatives at the station of XSec index.  Does
    // nothing unless the XSec is a SkinXSec.
    void UpdateSkinDrawObj( const Matrix4d &relTrans, int index );

    // Settle every XSec's skinning flags before anything reads them.  The grouping below
    // keys on those flags, so it has to run after they have stopped changing.
    void PrepSkinRibs( int nxsec );

    // Fill every pass's rib set from the cross sections.
    void StageSkinRibSets( int nxsec, vector< vector< rib_data_type > > &rib_sets,
                           const vector< vector< bool > > &insets,
                           const vector< int > &stationmap, bool closed );

    bool BuildSkinRibSets( int nxsec, vector< vector< rib_data_type > > &rib_sets,
                           vector< double > &ws, vector< vector< bool > > &insets,
                           vector< int > &stationmap );

    virtual void NormalizeFlaps();

    // End cap types a Fuselage or Stack can take.
    static vector < int > BodyCapTypes();

    XSecSurf m_XSecSurf;
    vector<DrawObj> m_XSecDrawObj_vec;
    DrawObj m_HighlightXSecDrawObj;
    // Skinning derivative vectors at the active XSec, one draw object per colour.  The
    // vectors shaping the section before the XSec are kept apart from the ones shaping the
    // section after it so they can be drawn dashed -- the stipple is a property of the draw
    // object, so the two cannot share one.
    vector < DrawObj > m_SkinDrawObj_vec;
    vector < DrawObj > m_SkinBeforeDrawObj_vec;

    // Arrowheads capping both.  They are shaded triangles rather than lines, so one set
    // serves both sides.
    vector < DrawObj > m_SkinArrowDrawObj_vec;

    // The spine whose controls the Skinning tab is showing, or -1.  This is view state and
    // not a Parm: it belongs to what the user is looking at, not to the model, so it is
    // neither written to the file nor linkable.
    int m_ActiveSpine;
};

#endif // !defined(VSPGEOM__INCLUDED_)
