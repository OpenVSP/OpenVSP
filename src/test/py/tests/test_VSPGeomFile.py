"""The VSPAERO geometry file Prepare Geometry writes for a fuselage and wing, against a stored copy.  The
file's structure must match, and every number to within a tolerance, as the last bits of a real number can
differ between platforms: a zero on one can be 1e-18 on another.  The tolerance is far below one, so
integers must match exactly.  An alternate triangle may start from any of its vertices, which also turns on
the last bits."""

import os

import openvsp as vsp

REFERENCE = os.path.join( os.path.dirname( os.path.abspath( __file__ ) ), 'PrepareGeometryFuselageWing.vspgeom' )


def same( got, want ):
    """Whether two entries of the file are the same text, or numbers equal to within the tolerance."""
    if got == want:
        return True
    try:
        g = float( got )
        w = float( want )
    except ValueError:
        return False
    # Absolute near zero, relative for large numbers
    return abs( g - w ) <= 1e-12 * ( 1.0 + abs( w ) )


def start_triangles_at_lowest_node( lines ):
    """Rotate each alternate triangle, and its uv values, to start from its lowest node.

    A single-mesh file ends with one alternate triangulation line per face, 'f n' then n node triples,
    followed by one uv line per face, 'f p t' then n triples of uv pairs.
    """
    nface = int( lines[2].split()[1] )
    tris = len( lines ) - 2 * nface
    uvs = len( lines ) - nface
    out = list( lines )
    for i in range( nface ):
        tt = lines[tris + i].split()
        ut = lines[uvs + i].split()
        for j in range( int( tt[1] ) ):
            nodes = tt[2 + 3 * j:5 + 3 * j]
            uv = ut[3 + 6 * j:9 + 6 * j]
            r = min( range( 3 ), key = lambda k: int( nodes[k] ) )
            tt[2 + 3 * j:5 + 3 * j] = nodes[r:] + nodes[:r]
            ut[3 + 6 * j:9 + 6 * j] = uv[2 * r:] + uv[:2 * r]
        out[tris + i] = ' '.join( tt )
        out[uvs + i] = ' '.join( ut )
    return out


def write_vspgeom( stem ):
    vsp.VSPRenew()
    fid = vsp.AddGeom( 'FUSELAGE' )
    vsp.SetParmVal( fid, 'Tess_U', 'Shape', 6 )
    vsp.SetParmVal( fid, 'Tess_W', 'Shape', 9 )
    wid = vsp.AddGeom( 'WING' )
    vsp.SetParmVal( wid, 'X_Rel_Location', 'XForm', 2.0 )
    vsp.SetParmVal( wid, 'Tess_W', 'Shape', 9 )
    vsp.Update()
    vsp.SetVSP3FileName( stem + '.vsp3' )
    vsp.SetAnalysisInputDefaults( 'VSPAEROComputeGeometry' )
    vsp.SetIntAnalysisInput( 'VSPAEROComputeGeometry', 'GeomSet', [ vsp.SET_ALL ] )
    vsp.SetIntAnalysisInput( 'VSPAEROComputeGeometry', 'ThinGeomSet', [ vsp.SET_NONE ] )
    vsp.ExecAnalysis( 'VSPAEROComputeGeometry' )
    return stem + '.vspgeom'


def test_prepare_geometry_writes_the_stored_file( tmp_path ):
    with open( write_vspgeom( os.path.join( str( tmp_path ), 'fuse_wing' ) ) ) as f:
        got = f.read().splitlines()
    with open( REFERENCE ) as f:
        want = f.read().splitlines()

    assert len( got ) == len( want )
    assert want[1] == '1'
    got = start_triangles_at_lowest_node( got )
    want = start_triangles_at_lowest_node( want )
    for n, ( g, w ) in enumerate( zip( got, want ) ):
        gt = g.split()
        wt = w.split()
        assert len( gt ) == len( wt ), 'line %d: %s != %s' % ( n + 1, g, w )
        for a, b in zip( gt, wt ):
            assert same( a, b ), 'line %d: %s != %s' % ( n + 1, g, w )
