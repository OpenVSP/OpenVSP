//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// HumanGeom.h:
// Rob McDonald
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSP_HUMAN_GEOM__INCLUDED_)
#define VSP_HUMAN_GEOM__INCLUDED_

#include <set>
#include <unordered_set>
#include <vector>

#include "Geom.h"
#include "GeomInterface.h"
#include "XSec.h"

#include "Vec3d.h"
#include "Vec2d.h"
#include "VspUtil.h"
#include "Vsp1DCurve.h"
#include "ResultsMgr.h"
#include "HumanTetRig.h"
#include "Matrix4d.h"
#include "Parm.h"
#include "TMesh.h"

#define REAL_T float


#define NUM_SKEL 25
#define NUM_SKEL_VERT 17

// The half mesh every human is posed from.
#define NUM_MESH_TRI 5768
#define NUM_MESH_VERT 2943


//==== A Geom whose shape is one vertex set, mirrored and placed ====//
// Implemented by HumanGeom.  Vertices are kept in the Geom's own frame and expanded per
// symmetric copy on output, with a fixed triangle connectivity.  A Clone borrows the vertices.
class HumanVertRole : virtual public GeomInterface
{
public:
    // The eyes, in this Geom's own frame, and the head direction; a super cone is placed from them.
    virtual vec3d GetDesignEyePtInSelf() const = 0;
    virtual Matrix4d GetVisionBasis() const = 0;

    // The behavior type this role belongs to; checked by Geom::CastTo.
    static int BehaviorType()   { return HUMAN_GEOM_TYPE; }

    virtual ~HumanVertRole()   {}

    // The vertices, in the Geom's own frame, before symmetry or placement.
    virtual const vector < vec3d > & GetMainVerts() const = 0;

    // Whether the shape is the mesh; otherwise it is the surfaces.
    virtual bool IsHumanMeshRep() const = 0;

    // The eye placed at the asked Geom, and one eye per symmetric copy.
    Matrix4d BuildDesignEyeMatrix( bool axisaligned ) const;
    void BuildDesignEyeVec( vector < vec3d > & eyevec ) const;

protected:
    // One vertex set per symmetric copy, each put through the matching transform.
    static void ExpandMainVerts( const vector < vec3d > &main_verts,
                                 const vector < Matrix4d > &trans_mat_vec,
                                 vector < vector < vec3d > > &verts );

    // The triangles stitched onto those vertex sets, tagged as geom_ptr.
    static vector < TMesh* > BuildHumanTMeshVec( const vector < vector < vec3d > > &verts,
                                                 const vector < bool > &flipnormal,
                                                 const Geom* geom_ptr );

    // The same triangles, as one draw object.
    static void BuildHumanDrawObjs( const vector < vector < vec3d > > &verts,
                                    const vector < bool > &flipnormal,
                                    vector < DrawObj > &draw_obj_vec );

    // The vertices' extent.
    static void BuildHumanBndBox( const vector < vector < vec3d > > &verts, BndBox &bbox );
};

class HumanGeom : public Geom, public HumanVertRole {
public:
    HumanGeom(Vehicle *vehicle_ptr);

    virtual ~HumanGeom();

    // These enums are only used locally -- do not move to API.
    enum joints {
          ORIGIN,      // 0
          BACK,        // 1
          WAIST,       // 2
          HEAD,        // 3
          LHIP,        // 4
          LKNEE,       // 5
          LANKLE,      // 6
          LTOE,        // 7
          RHIP,        // 8
          RKNEE,       // 9
          RANKLE,      // 10
          RTOE,        // 11
          LSHOULDER,   // 12
          LELBOW,      // 13
          LWRIST,      // 14
          LFINGER,     // 15
          RSHOULDER,   // 16
          RELBOW,      // 17
          RWRIST,      // 18
          RFINGER,     // 19
          REYE,        // 20
          LEYE,        // 21
          DES_EYE,     // 22
          RWRISTAX,    // 23
          LWRISTAX
  };

    enum bones {
        UPSPINE,        // 0
        LOWSPINE,       // 1
        NECK,           // 2
        LPELVIS,        // 3
        LTHIGH,         // 4
        LSHIN,          // 5
        LFOOT,          // 6
        RPELVIS,        // 7
        RTHIGH,         // 8
        RSHIN,          // 9
        RFOOT,          // 10
        LCLAV,          // 11
        LBICEP,         // 12
        LFOREARM,       // 13
        LHAND,          // 14
        RCLAV,          // 15
        RBICEP,         // 16
        RFOREARM,       // 17
        RHAND,          // 18
        SKULL,          // 19
        LORBITAL,       // 20
        RORBITAL,       // 21
        RWRISTBASE,     // 22
        LWRISTBASE,     // 23
    };

    virtual void SetPreset();

    virtual double CalculateVolume();

    virtual void UpdateBBox();
    virtual void UpdateDrawObj();

    virtual void UpdateSymmAttach();

    virtual void ValidateParms( );

    virtual void LoadDrawObjs( vector< DrawObj* > & draw_obj_vec );
    virtual void BuildMarkerDrawObjs( Geom* placer, vector< DrawObj > &marker_vec );
    virtual void SetMarkerVisibility( Geom* placer, vector< DrawObj > &marker_vec );

    virtual int  GetNumXSecSurfs() const
    {
        return 0;
    }

    virtual void ApplyScale( double currentScale );

    virtual int GetNumMainMeshs() const
    {
        return 1;
    }
    virtual int GetNumTotalMeshs() const;

    virtual void CreateDegenGeom( vector<DegenGeom> &dgs, bool preview = false, const int & n_ref = 0 );

    virtual vector< TMesh* > CreateTMeshVec( bool skipnegflipnormal, const int & n_ref = 0 ) const;

    virtual void UpdateTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, bool degen, vector< vector< vec3d > > &pnts, vector< vector< vec3d > > &norms, vector< vector< vec3d > > &uw_pnts, const int & n_ref = 0 ) const;
    virtual void UpdateSplitTesselate( const VspSurf &surf, bool capUMinSuccess, bool capUMaxSuccess, vector< vector< vector< vec3d > > > &pnts, vector< vector< vector< vec3d > > > &norms ) const;

    virtual bool IsHumanMeshRep() const;

    void CopyVertsToSkel( const vector < vec3d > & sv );

    virtual void GetDesignEyeVec( vector < vec3d > & eyevec ) const;

    virtual vec3d GetDesignEyePtInSelf() const;
    virtual Matrix4d GetVisionBasis() const   { return m_TVision; }

    IntParm m_LenUnit;
    IntParm m_MassUnit;

    IntParm m_Representation;

    IntParm m_PoseMethod;
    IntParm m_ARAPMaxIter;
    Parm m_ARAPTol;
    IntParm m_FASTIter;

    IntParm m_PresetPose;  // Used by GUI when set preset pose is triggered.

    IntParm m_GenderFlag;

    Parm m_Stature;
    Parm m_Stature_pct;

    Parm m_BMI;
    Parm m_BMI_pct;
    Parm m_Mass;
    Parm m_Volume;
    BoolParm m_AutoDensity;

    Parm m_Age;
    Parm m_SitFrac;

    BoolParm m_ShowSkelFlag;


    BoolParm m_RLSymFlag;

    Parm m_WristRt;
    Parm m_WristDevRt;
    Parm m_ForearmRt;
    Parm m_ElbowRt;
    Parm m_ShoulderABADRt;
    Parm m_ShoulderFERt;
    Parm m_ShoulderIERt;

    Parm m_HipABADRt;
    Parm m_HipFERt;
    Parm m_HipIERt;
    Parm m_KneeRt;
    Parm m_AnkleRt;

    Parm m_WristLt;
    Parm m_WristDevLt;
    Parm m_ForearmLt;
    Parm m_ElbowLt;
    Parm m_ShoulderABADLt;
    Parm m_ShoulderFELt;
    Parm m_ShoulderIELt;

    Parm m_HipABADLt;
    Parm m_HipFELt;
    Parm m_HipIELt;
    Parm m_KneeLt;
    Parm m_AnkleLt;

    Parm m_Back;
    Parm m_Waist;
    Parm m_TorsoTwist;
    Parm m_TorsoBend;

    Parm m_Nod;
    Parm m_RotateHead;
    Parm m_HeadTilt;

protected:
    // See MeshGeom::ScaleTriangles.  A HumanGeom has nothing to do here, but the pair is kept
    // named apart so the hook and this cannot be confused for one another.
    virtual void ScaleTriangles();
    virtual void UpdateSurf();

public:
    // The triangle connectivity, shared by every human.
    static const int m_half_tris[NUM_MESH_TRI][3];
protected:
    static const int m_skel_indx[NUM_SKEL];

    // The anthropometric model reconstructs geometry as Y = Ybar + Q * X, where X is
    // the 6-element anthropometric input vector { stature, BMI, sit-fraction, age,
    // BMI*age, 1 }.  Q = pcs * coeffs collapses the original two-stage PCA and is
    // precomputed offline by src/geom_core/humanshape/reduce_geomdata.py.  See the
    // generated MaleGeomDataReduced.h / FemaleGeomDataReduced.h for the derivation.
    static const REAL_T m_male_half_verts[NUM_MESH_VERT][3];
    static const REAL_T m_male_half_Q[NUM_MESH_VERT*3][6];

    static const REAL_T m_male_skel_verts[NUM_SKEL_VERT][3];
    static const REAL_T m_male_skel_Q[NUM_SKEL_VERT*3][6];

    static const REAL_T m_female_half_verts[NUM_MESH_VERT][3];
    static const REAL_T m_female_half_Q[NUM_MESH_VERT*3][6];

    static const REAL_T m_female_skel_verts[NUM_SKEL_VERT][3];
    static const REAL_T m_female_skel_Q[NUM_SKEL_VERT*3][6];

    static void ComputeResultsMesh( const REAL_T Q[][6], const vector < double > &X, const REAL_T Ybar[][3], vector < vec3d > &Y );
    static void ComputeResultsSkel( const REAL_T Q[][6], const vector < double > &X, const REAL_T Ybar[][3], vector < vec3d > &Y );

private:

    static Vsp1DCurve m_MaleStatureECDF;
    static Vsp1DCurve m_FemaleStatureECDF;

    static Vsp1DCurve m_MaleBMIECDF;
    static Vsp1DCurve m_FemaleBMIECDF;

    static std::unordered_set < int > m_VertCopySet;
    // m_VertCopySet contains the lower indices [0:NUM_MESH_VERT-1] that were double-referenced instead of reflected to
    // form the upper indices [NUM_MESH_VERT:2*NUM_MESH_VERT-1].
    //
    // When iterating over all indices k in [0:2*NUM_MESH_VERT-1], the lower half are assumed 'normal'.  The upper half
    // are either in this set (referenced to lower half indices k-NUM_MESH_VERT) or are reflections of the lower half
    // point.  Test with: m_VertCopySet.count( klower );


    vector < vec3d > m_MainVerts;

    // The tet mesh ARAP and FAST pose, and the body it was built for.
    HumanTetRig m_TetRig;
    int m_TetGender;
    vector < double > m_TetVars;

    // The closed full mesh: the half mesh, then the mirrors of its vertices off the centre plane.
    // Its vertex i is m_MainVerts[ m_FullSrc[i] ].
    static vector < int > m_FullSrc;
    static void SetupFullMesh();
    void PoseTetRig( const vector < Matrix4d > &bone_mats, const vector < HumanPartialRot > &partials, const vector < double > &vars );

public:
    virtual const vector < vec3d > & GetMainVerts() const
    {
        return m_MainVerts;
    }

protected:

    vector < vec3d > m_SkelVerts;
    vector < vec3d > m_PoseSkelVerts;

    vector < vector < vec3d > > m_Verts;

    vector < bool > m_FlipNormal;

    Matrix4d m_TVision;

    void ComputeHeadTrans( const int &iorigin, const int &ihead, const double &ang, const double &ang2, const double &ang3, Matrix4d &T );
    void ComputeShoulderRefTrans( const int &ishoulder, const int &ielbow, Matrix4d &T );
    void ComputeShoulderTrans( const int &ishoulder, const int &ielbow, const double &abad, const double &fe, const double &ie, Matrix4d &T );
    void ComputeShoulderGirdleTrans( const int &ishoulder, const int &ielbow, const Matrix4d &Tbicep, bool mirror, Matrix4d &Tclav, Matrix4d &Tgh );
    void ComputeElbowTrans( const int &ishoulder, const int &ielbow, const int &ihand, const double &ang, Matrix4d &T );
    void ComputeForearmTrans( const int &ielbow, const int &iwrist, const int &iwristax, const int &ifinger, const double &ang, const double &ang2, const double &ang3, Matrix4d &T );

    void ComputeHipRefTrans( const int &iwaist, const int &ihip, const int &iknee, Matrix4d &T );
    void ComputeHipTrans( const int &iwaist, const int &ihip, const int &iknee, const double &abad, const double &fe, const double &ie, Matrix4d &T );
    void ComputeKneeTrans( const int &ihip, const int &iknee, const int &iankle, const double &ang, Matrix4d &T );
    void ComputeAnkleTrans( const int &iknee, const int &iankle, const int &itoe, const double &ang, Matrix4d &T );

    void ComputeBackTrans( const int &iorigin, const int &iback, const int &iwaist, const double &ang, const double &bend, Matrix4d &T );
    void ComputeWaistTrans( const int &iorigin, const int &iback, const int &iwaist, const int &ihip, const double &ang, const double &bend,
                            const double &twist, Matrix4d &T );

    double Get_mm2UX();
};

#endif // !defined(VSP_HUMAN_GEOM__INCLUDED_)
