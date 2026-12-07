# Projected area and visibility from a point, the two analyses built on Clipper2.
#
# Projected areas are checked against closed-form areas of the tessellated shapes.  Visibility
# fractions are checked against what symmetry and complementing the domain require.

import math

import openvsp as vsp
import pytest


AFT_OCTANTS = ( 0, 3, 4, 7 )
FWD_OCTANTS = ( 1, 2, 5, 6 )


def newModel():
    vsp.VSPRenew()
    vsp.ErrorMgrSingleton.getInstance().SilenceErrors()


def projectedArea( gid, direction ):
    vsp.SetAnalysisInputDefaults( "Projection" )
    vsp.SetIntAnalysisInput( "Projection", "TargetType", [ vsp.GEOM_TARGET ] )
    vsp.SetStringAnalysisInput( "Projection", "TargetGeomID", [ gid ] )
    vsp.SetIntAnalysisInput( "Projection", "DirectionType", [ direction ] )
    rid = vsp.ExecAnalysis( "Projection" )
    return vsp.GetDoubleResults( rid, "Area" )[0]


def addEllipsoid( a, b, c, tess ):
    """An ellipsoid's origin is the end of its A axis, so its center is a along +X."""
    gid = vsp.AddGeom( "ELLIPSOID" )
    vsp.SetParmVal( gid, "A_Radius", "Design", a )
    vsp.SetParmVal( gid, "B_Radius", "Design", b )
    vsp.SetParmVal( gid, "C_Radius", "Design", c )
    vsp.SetParmVal( gid, "Tess_U", "Shape", tess )
    vsp.SetParmVal( gid, "Tess_W", "Shape", tess )
    vsp.Update()
    return gid


def octantFractions( x, y, z, poly_visible ):
    case = vsp.AddGeometryAnalysis()
    vsp.SetParmVal( vsp.FindParm( case, "IntererenceCheckType", "InterferenceCase" ), vsp.VISIBLE_FROM_POINT_ANALYSIS )
    vsp.Update()
    for name, val in ( ( "SecondaryType", vsp.XYZ_TARGET ), ( "SecondaryX", x ), ( "SecondaryY", y ),
                       ( "SecondaryZ", z ), ( "PolyVisibleFlag", poly_visible ) ):
        vsp.SetParmVal( vsp.FindParm( case, name, "InterferenceCase" ), val )
    vsp.SetAnalysisInputDefaults( "GeometryAnalysis" )
    vsp.SetStringAnalysisInput( "GeometryAnalysis", "CaseID", [ case ] )
    vsp.ExecAnalysis( "GeometryAnalysis" )
    rid = vsp.FindLatestResultsID( "Point_Visibility" )
    return vsp.GetDoubleResults( rid, "Octant_Area_Frac" )


def sphereSeenFrom( distance, poly_visible ):
    """Fractions seen from the origin of a unit sphere centered distance along +X."""
    newModel()
    gid = addEllipsoid( 1.0, 1.0, 1.0, 49 )
    vsp.SetParmVal( gid, "X_Rel_Location", "XForm", distance - 1.0 )
    vsp.Update()
    return octantFractions( 0.0, 0.0, 0.0, poly_visible )


def testARectangularWingProjectsToItsPlanform():
    newModel()
    wid = vsp.AddGeom( "WING" )
    vsp.SetDriverGroup( wid, 1, vsp.SPAN_WSECT_DRIVER, vsp.ROOTC_WSECT_DRIVER, vsp.TIPC_WSECT_DRIVER )
    vsp.SetParmVal( wid, "Span", "XSec_1", 4.0 )
    vsp.SetParmVal( wid, "Root_Chord", "XSec_1", 1.5 )
    vsp.SetParmVal( wid, "Tip_Chord", "XSec_1", 1.5 )
    vsp.SetParmVal( wid, "Sweep", "XSec_1", 0.0 )
    vsp.Update()
    assert projectedArea( wid, vsp.Z_PROJ ) == pytest.approx( 2.0 * 4.0 * 1.5, rel = 1e-12 )


def testAnEllipsoidProjectsToItsEllipse():
    newModel()
    gid = addEllipsoid( 3.0, 1.5, 0.75, 32 )
    # Along X the outline is the polygon of the widest section, 32 sides inscribed in the ellipse.
    sides = 32
    inscribed = 0.5 * sides * math.sin( 2.0 * math.pi / sides ) * 1.5 * 0.75
    assert projectedArea( gid, vsp.X_PROJ ) == pytest.approx( inscribed, rel = 1e-3 )
    assert projectedArea( gid, vsp.Z_PROJ ) == pytest.approx( math.pi * 3.0 * 1.5, rel = 1e-3 )


@pytest.mark.parametrize( "distance", [ 2.0, 4.0 ] )
def testASphereAftIsSeenInTheFourAftOctantsAlike( distance ):
    frac = sphereSeenFrom( distance, 0 )
    for i in FWD_OCTANTS:
        assert frac[i] == 0.0
    assert frac[0] > 0.0
    for i in AFT_OCTANTS:
        assert frac[i] == pytest.approx( frac[0], rel = 1e-9 )


def testTheVisibleAndOccludedFractionsMakeTheWhole():
    occluded = sphereSeenFrom( 2.0, 0 )
    visible = sphereSeenFrom( 2.0, 1 )
    for i in range( 8 ):
        assert occluded[i] + visible[i] == pytest.approx( 1.0, abs = 1e-9 )


def testANearerSphereHidesMore():
    assert sphereSeenFrom( 2.0, 0 )[0] > sphereSeenFrom( 4.0, 0 )[0]


def testTheFractionIsTheSolidAngleFraction():
    # The sphere hides a cone of half angle asin( 1 / d ), split evenly over the four aft octants,
    # each of solid angle pi / 2.
    d = 2.0
    expected = 1.0 - math.sqrt( 1.0 - 1.0 / ( d * d ) )
    assert sphereSeenFrom( d, 0 )[0] == pytest.approx( expected, rel = 0.02 )


def testASphereBelowIsSeenInTheFourLowerOctantsAlike():
    newModel()
    gid = addEllipsoid( 1.0, 1.0, 1.0, 49 )
    vsp.SetParmVal( gid, "X_Rel_Location", "XForm", -1.0 )
    vsp.Update()
    frac = octantFractions( 0.0, 0.0, 2.0, 0 )
    # The triangles around the pole hide their full solid angle, a cone of half angle 30 deg.
    d = 2.0
    expected = 1.0 - math.sqrt( 1.0 - 1.0 / ( d * d ) )
    for i in ( 0, 1, 2, 3 ):
        assert frac[i] == 0.0
    for i in ( 4, 5, 6, 7 ):
        assert frac[i] == pytest.approx( frac[4], rel = 1e-6 )
    assert frac[4] == pytest.approx( expected, rel = 0.02 )


def testAWingCornerUnderTheEyeIsSeenOnlyOnItsOwnSide():
    # The wing runs aft and to +Y from its root leading edge, straight below the eye, so it fills
    # part of the lower aft right octant and nothing else.  A vertex on the eye's vertical axis
    # once took azimuth 0, which stretched the triangles around it into the left octants.
    newModel()
    wid = vsp.AddGeom( "WING" )
    vsp.SetParmVal( wid, "Sym_Planar_Flag", "Sym", 0 )
    vsp.SetParmVal( wid, "Z_Rel_Location", "XForm", -1.0 )
    vsp.SetParmVal( wid, "Span", "XSec_1", 2.0 )
    vsp.SetParmVal( wid, "Root_Chord", "XSec_1", 2.0 )
    vsp.SetParmVal( wid, "Tip_Chord", "XSec_1", 2.0 )
    vsp.SetParmVal( wid, "Sweep", "XSec_1", 0.0 )
    vsp.Update()
    frac = octantFractions( 0.0, 0.0, 0.0, 0 )
    assert frac[4] > 0.5
    for i in ( 0, 1, 2, 3, 5, 6, 7 ):
        assert frac[i] == 0.0


def testContinuousAndDiscreteVisibilityAgreeOnAzimuth():
    # A pod to the right, at +Y, beside the eye.  Positive azimuth turns toward +Y in both modes.
    newModel()
    pid = vsp.AddGeom( "POD" )
    vsp.SetParmVal( pid, "Length", "Design", 4.0 )
    vsp.SetParmVal( pid, "Y_Rel_Location", "XForm", 5.0 )
    vsp.Update()

    case = vsp.AddGeometryAnalysis()
    vsp.SetParmVal( vsp.FindParm( case, "IntererenceCheckType", "InterferenceCase" ), vsp.VISIBLE_FROM_POINT_ANALYSIS )
    vsp.Update()
    for name, val in ( ( "SecondaryType", vsp.XYZ_TARGET ), ( "SecondaryX", 2.0 ), ( "PolyVisibleFlag", 0 ) ):
        vsp.SetParmVal( vsp.FindParm( case, name, "InterferenceCase" ), val )
    vsp.SetAnalysisInputDefaults( "GeometryAnalysis" )
    vsp.SetStringAnalysisInput( "GeometryAnalysis", "CaseID", [ case ] )

    vsp.ExecAnalysis( "GeometryAnalysis" )
    rid = vsp.FindLatestResultsID( "Point_Visibility" )
    labels = vsp.GetStringResults( rid, "Octant_Labels" )
    frac = vsp.GetDoubleResults( rid, "Octant_Area_Frac" )
    for label, f in zip( labels, frac ):
        assert ( f > 0.0 ) == ( label[2] == "R" )
    for i in range( vsp.GetNumData( rid, "Vis_Boundary" ) ):
        for p in vsp.GetVec3dResults( rid, "Vis_Boundary", i ):
            assert p.y() >= 0.0

    vsp.SetParmVal( vsp.FindParm( case, "DiscreteVisibilityFlag", "InterferenceCase" ), 1 )
    vsp.AddGeometryAnalysisAzEl( case, 90.0, 0.0 )
    vsp.AddGeometryAnalysisAzEl( case, -90.0, 0.0 )
    vsp.Update()
    vsp.ExecAnalysis( "GeometryAnalysis" )
    rid = vsp.FindLatestResultsID( "Point_Visibility" )
    assert list( vsp.GetIntResults( rid, "Visible" ) ) == [ 0, 1 ]


@pytest.mark.parametrize( "x, y, z", [ ( 4.1, 0.1, -0.3 ), ( 2.4, 1.1, 0.2 ), ( 3.7, -0.2, 0.0 ),
                                       ( 2.8, 0.1, 0.2 ), ( 4.1, -0.6, -0.3 ), ( 3.3, 0.7, 0.0 ) ] )
def testAnEyeInsideAClosedBodySeesNothing( x, y, z ):
    # Any direction seen from inside the ellipsoid, which runs from x = 0 to 6, is a hole in the hiding.
    newModel()
    addEllipsoid( 3.0, 2.0, 1.5, 16 )
    frac = octantFractions( x, y, z, 1 )
    assert list( frac ) == [ 0.0 ] * 8
