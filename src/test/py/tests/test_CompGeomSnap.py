"""CompGeom names each end where two meshes' tris meet by the features near it and puts every end of one
name at one point, so both meshes and the tris on either side of an edge split alike.  These models put
one mesh's corner or face within the snap tolerance of the other's features; the mesh CompGeom leaves
must be closed, every edge used by two tris."""

import math
import os

import pytest

import openvsp as vsp

from test_CompGeomRegions import box_tris, write_stl


def angle( a, b, c ):
    """The angle at a of tri a b c, in degrees."""
    u = [ b[k] - a[k] for k in range( 3 ) ]
    v = [ c[k] - a[k] for k in range( 3 ) ]
    nu = math.sqrt( sum( x * x for x in u ) )
    nv = math.sqrt( sum( x * x for x in v ) )
    if nu == 0.0 or nv == 0.0:
        return 0.0
    cosa = sum( u[k] * v[k] for k in range( 3 ) ) / ( nu * nv )
    return math.degrees( math.acos( max( -1.0, min( 1.0, cosa ) ) ) )


def mesh_quality( fn ):
    """The edges of an ASCII STL file that one tri uses, its vertices matched by their text, and the
    smallest angle of its tris."""
    uses = {}
    tri = []
    smallest = 180.0
    for line in open( fn ):
        w = line.split()
        if w and w[0] == 'vertex':
            tri.append( tuple( w[1:4] ) )
            if len( tri ) == 3:
                p = [ [ float( x ) for x in q ] for q in tri ]
                for k in range( 3 ):
                    e = tuple( sorted( ( tri[k], tri[ ( k + 1 ) % 3 ] ) ) )
                    uses[e] = uses.get( e, 0 ) + 1
                    smallest = min( smallest, angle( p[k], p[ ( k + 1 ) % 3 ], p[ ( k + 2 ) % 3 ] ) )
                tri = []
    return sum( 1 for n in uses.values() if n == 1 ), smallest


def compgeom( tmp_path, solids ):
    """CompGeom of solids, each a list of tris: its total wet area, the open edges of its mesh and the
    smallest angle of its tris."""
    vsp.VSPRenew()
    for k, tris in enumerate( solids ):
        fn = os.path.join( str( tmp_path ), 'solid%d.stl' % k )
        write_stl( fn, tris )
        vsp.ImportFile( fn, vsp.IMPORT_STL, '' )
    vsp.Update()
    mid = vsp.ComputeCompGeom( vsp.SET_ALL, False, 0 )
    rid = vsp.FindLatestResultsID( 'Comp_Geom' )
    wet = sum( vsp.GetDoubleResults( rid, 'Wet_Area' ) )
    for gid in vsp.FindGeoms():
        vsp.SetSetFlag( gid, vsp.SET_FIRST_USER, gid == mid )
    fn = os.path.join( str( tmp_path ), 'cg.stl' )
    vsp.ExportFile( fn, vsp.SET_FIRST_USER, vsp.EXPORT_STL )
    nopen, smallest = mesh_quality( fn )
    return wet, nopen, smallest


def turn( p, ax, ang ):
    c, s = math.cos( ang ), math.sin( ang )
    x, y, z = p
    if ax == 1:
        return ( c * x + s * z, y, -s * x + c * z )
    return ( c * x - s * y, s * x + c * y, z )


def corner_down_cube( at ):
    """A unit cube turned so its main diagonal is vertical, its lowest corner at at."""
    tilt = math.pi / 2.0 - math.atan( math.sqrt( 2.0 ) )
    out = []
    for t in box_tris( ( 0.0, 0.0, 0.0 ), ( 1.0, 1.0, 1.0 ), ( 1, 1, 1 ) ):
        q = []
        for p in t:
            p = turn( turn( p, 2, -math.pi / 4.0 ), 1, -tilt )
            q.append( tuple( p[k] + at[k] for k in range( 3 ) ) )
        out.append( tuple( q ) )
    return out


# A 10 unit box, each face two by two squares: its top face, z = 0, has a vertex at ( 5, 5 ).
BIG = ( ( 0.0, 0.0, -10.0 ), ( 10.0, 10.0, 0.0 ), ( 2, 2, 2 ) )


@pytest.mark.parametrize( "gap", [ 0.0, 5e-8, 5e-7 ] )
def test_a_corner_beside_a_vertex_meets_it( tmp_path, gap ):
    # The cube's lowest corner dips gap below the top face beside its vertex: the two corners are one
    # point, so the tiny curve around it closes in both meshes
    cube = corner_down_cube( ( 5.0 + 0.6 * gap, 5.0 - 0.5 * gap, -0.6 * gap ) )
    wet, nopen, smallest = compgeom( tmp_path, [ box_tris( *BIG ), cube ] )
    assert nopen == 0
    assert wet == pytest.approx( 606.0, abs=1e-5 )


@pytest.mark.parametrize( "gap", [ 0.0, 5e-8, 5e-7, 3e-6 ] )
def test_a_face_beside_an_edge_splits_the_tris_on_both_sides( tmp_path, gap ):
    # The small box's face y = 5 - gap runs gap from the top face's edge y = 5, on one tri's side of it.
    # Within the snap tolerance its curve moves onto the edge, which the tri across must split too
    small = box_tris( ( 2.0, 4.4 - gap, -0.3 ), ( 2.6, 5.0 - gap, 0.3 ), ( 1, 1, 1 ) )
    wet, nopen, smallest = compgeom( tmp_path, [ box_tris( *BIG ), small ] )
    assert nopen == 0
    assert wet == pytest.approx( 600.72, abs=1e-5 )


@pytest.mark.parametrize( "gap", [ ( 1e-7, 5e-8 ), ( 1e-6, 5e-7 ), ( 2e-6, 1e-6 ) ] )
def test_corners_beside_corners_along_a_line_meet( tmp_path, gap ):
    # The second box's face x = 5 crosses the top face beside its grid line x = 5, both faces' grid
    # vertices on z = 0 a gap apart, joined by their edges, so the weld leaves them: the curve's ends
    # there are one point in both meshes, and no tri of the split is a sliver
    second = box_tris( ( 5.0 + gap[0], gap[1], -5.0 ), ( 15.0, 10.0 + gap[1], 5.0 ), ( 2, 2, 2 ) )
    wet, nopen, smallest = compgeom( tmp_path, [ box_tris( *BIG ), second ] )
    assert nopen == 0
    assert wet == pytest.approx( 950.0, abs=1e-4 )
    assert smallest > 1.0
