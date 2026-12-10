# External interference between two spheres, swept past each other as in the V&V script
# examples/scripts/python/VnV/test_InterferenceAnalysis.py and the AIAA 2026 Geometry Analysis
# paper's ExternalInterferenceSweep figure.
#
# Sphere A, radius 1, and sphere B, radius 2, share a center when A sits at the origin, as in
# TestInterference.vsp3; A moves to ( x, y, 0 ), so the centers are ( x, y ) apart.  With the
# center distance d = sqrt( x^2 + y^2 ) the exact results are:
#   d <= 1      A inside B, Min_Dist = 1 - d
#   1 < d < 3   overlap, MaxMin_Dist = 3 - d (the depth of the lens, along the center line)
#   d >= 3      apart, Min_Dist = d - 3
# Tolerances allow for the default tessellation (Tess_U 10, Tess_W 33).

import math

import openvsp as vsp
import pytest

from testhelp import drop_errors

R_BIG = 2.0
R_SMALL = 1.0
XS = [ 0.1 * i for i in range( 41 ) ]
YS = [ 0.0, 0.5, 1.0, 1.5, 2.0, 2.5 ]

# Tess_U, Tess_W for A and for B: the same, A finer, B finer, so that neither sphere always
# has the result mesh with fewer triangles.
TESS = { "same": ( ( 10, 33 ), ( 10, 33 ) ),
         "A_finer": ( ( 20, 65 ), ( 10, 33 ) ),
         "B_finer": ( ( 10, 33 ), ( 20, 65 ) ) }


def _sphere( radius, tess ):
    gid = vsp.AddGeom( "ELLIPSOID" )
    for name in ( "A_Radius", "B_Radius", "C_Radius" ):
        vsp.SetParmVal( gid, name, "Design", radius )
    vsp.SetParmVal( gid, "Tess_U", "Shape", tess[0] )
    vsp.SetParmVal( gid, "Tess_W", "Shape", tess[1] )
    return gid


def _sweep( tess ):
    """Every result of the sweep, keyed by ( x, y )."""
    vsp.VSPRenew()
    vsp.ErrorMgrSingleton.getInstance().SilenceErrors()
    a = _sphere( R_SMALL, tess[0] )
    b = _sphere( R_BIG, tess[1] )
    # An Ellipsoid's center is A_Radius aft of its origin; shift B so the centers coincide.
    vsp.SetParmVal( b, "X_Rel_Location", "XForm", R_SMALL - R_BIG )
    vsp.SetSetFlag( a, 3, True )
    vsp.SetSetFlag( b, 4, True )
    vsp.Update()

    case = vsp.AddGeometryAnalysis()
    vsp.SetParmVal( vsp.FindParm( case, "IntererenceCheckType", "InterferenceCase" ), vsp.EXTERNAL_INTERFERENCE )
    vsp.SetParmVal( vsp.FindParm( case, "PrimarySet", "InterferenceCase" ), 3 )
    vsp.SetParmVal( vsp.FindParm( case, "SecondarySet", "InterferenceCase" ), 4 )
    vsp.Update()

    out = {}
    for y in YS:
        for x in XS:
            vsp.SetParmVal( a, "X_Rel_Location", "XForm", x )
            vsp.SetParmVal( a, "Y_Rel_Location", "XForm", y )
            vsp.Update()
            vsp.SetAnalysisInputDefaults( "GeometryAnalysis" )
            vsp.SetStringAnalysisInput( "GeometryAnalysis", "CaseID", [ case ] )
            rid = vsp.ExecAnalysis( "GeometryAnalysis" )
            out[ ( x, y ) ] = ( vsp.GetDoubleResults( rid, "Min_Dist" )[0], vsp.GetDoubleResults( rid, "MaxMin_Dist" )[0] )
    drop_errors()
    return out


_SWEEPS = {}


def _results( key ):
    if key not in _SWEEPS:
        _SWEEPS[ key ] = _sweep( TESS[ key ] )
    return _SWEEPS[ key ]


def _overlap( x, y ):
    """Center distance, when the spheres overlap without either holding the other."""
    d = math.hypot( x, y )
    if R_BIG - R_SMALL < d < R_BIG + R_SMALL:
        return d
    return None


@pytest.mark.parametrize( "tess", list( TESS ) )
def testMinDistMatchesTwoSpheres( tess ):
    """Inside or apart, Min_Dist is the gap between the spheres."""
    bad = []
    for ( x, y ), ( mind, maximin ) in sorted( _results( tess ).items() ):
        d = math.hypot( x, y )
        if d <= R_BIG - R_SMALL:
            exact = R_BIG - R_SMALL - d
        elif d >= R_BIG + R_SMALL:
            exact = d - R_BIG - R_SMALL
        else:
            continue
        if abs( mind - exact ) > 0.03:
            bad.append( "x %.1f y %.1f: %.4f, exact %.4f" % ( x, y, mind, exact ) )
    assert not bad, "Min_Dist off for %d positions:\n%s" % ( len( bad ), "\n".join( bad ) )


@pytest.mark.parametrize( "tess", list( TESS ) )
def testMaxMinDistIsTheOverlapDepth( tess ):
    """Overlapping, MaxMin_Dist is the lens depth 3 - d, whichever sphere is finer."""
    bad = []
    for ( x, y ), ( mind, maximin ) in sorted( _results( tess ).items() ):
        d = _overlap( x, y )
        if d is None:
            continue
        exact = R_BIG + R_SMALL - d
        if abs( maximin - exact ) > 0.05:
            bad.append( "x %.1f y %.1f: %.4f, exact %.4f" % ( x, y, maximin, exact ) )
    assert not bad, "MaxMin_Dist off for %d positions:\n%s" % ( len( bad ), "\n".join( bad ) )


@pytest.mark.parametrize( "tess", list( TESS ) )
def testMaxMinDistMovesNoFasterThanTheSphere( tess ):
    """The exact depth changes by at most the step in x; allow tessellation error on top."""
    res = _results( tess )
    bad = []
    for y in YS:
        for x0, x1 in zip( XS[:-1], XS[1:] ):
            if _overlap( x0, y ) is None or _overlap( x1, y ) is None:
                continue
            step = abs( res[ ( x1, y ) ][1] - res[ ( x0, y ) ][1] )
            if step > ( x1 - x0 ) + 0.05:
                bad.append( "y %.1f, x %.1f to %.1f: %.4f to %.4f" % ( y, x0, x1, res[ ( x0, y ) ][1], res[ ( x1, y ) ][1] ) )
    assert not bad, "MaxMin_Dist jumped at %d steps:\n%s" % ( len( bad ), "\n".join( bad ) )
