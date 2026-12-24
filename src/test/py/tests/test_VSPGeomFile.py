"""The VSPAERO geometry file Prepare Geometry writes for a fuselage and wing, against a stored copy.  The
file's structure must match, and every number to within a tolerance, as the last bits of a real number can
differ between platforms: a zero on one can be 1e-18 on another.  The tolerance is far below one, so
integers must match exactly.

The file ends with each face cut into triangles, their nodes in one block and their uw in another.  Which
triangle of a face comes first, and which corner a triangle starts from, also turn on the last bits, so
those two blocks are compared as a set of triangles for each face, with the same winding."""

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


def split_triangles( lines ):
    """The file's lines before the two triangle blocks, and for each face its (index, part, tag) and triangles.

    A triangle is three corners, each a (node, u, w)."""
    nface = int( lines[2].split()[1] )
    first = len( lines ) - 2 * nface
    faces = []
    for k in range( nface ):
        nodes = lines[ first + k ].split()
        uws = lines[ first + nface + k ].split()
        ntri = int( nodes[1] )
        assert len( nodes ) == 2 + 3 * ntri, lines[ first + k ]
        assert len( uws ) == 3 + 6 * ntri, lines[ first + nface + k ]
        assert nodes[0] == uws[0], 'the triangle blocks do not list the same faces'
        corners = [ ( nodes[ 2 + i ], uws[ 3 + 2 * i ], uws[ 4 + 2 * i ] ) for i in range( 3 * ntri ) ]
        faces.append( ( uws[:3], [ corners[ 3 * t : 3 * t + 3 ] for t in range( ntri ) ] ) )
    return lines[:first], faces


def same_triangle( got, want ):
    """Whether two triangles have the same corners in the same winding, whichever each starts from."""
    for start in range( 3 ):
        turned = got[start:] + got[:start]
        if all( same( a, b ) for g, w in zip( turned, want ) for a, b in zip( g, w ) ):
            return True
    return False


def same_triangles( got, want ):
    """Whether two faces are cut into the same triangles, in any order."""
    if len( got ) != len( want ):
        return False
    left = list( want )
    for g in got:
        match = [ i for i, w in enumerate( left ) if same_triangle( g, w ) ]
        if not match:
            return False
        del left[ match[0] ]
    return True


def test_prepare_geometry_writes_the_stored_file( tmp_path ):
    with open( write_vspgeom( os.path.join( str( tmp_path ), 'fuse_wing' ) ) ) as f:
        got = f.read().splitlines()
    with open( REFERENCE ) as f:
        want = f.read().splitlines()

    assert len( got ) == len( want )
    got, got_faces = split_triangles( got )
    want, want_faces = split_triangles( want )

    assert len( got ) == len( want )
    for n, ( g, w ) in enumerate( zip( got, want ) ):
        gt = g.split()
        wt = w.split()
        assert len( gt ) == len( wt ), 'line %d: %s != %s' % ( n + 1, g, w )
        for a, b in zip( gt, wt ):
            assert same( a, b ), 'line %d: %s != %s' % ( n + 1, g, w )

    assert len( got_faces ) == len( want_faces )
    for ( gid, gtris ), ( wid, wtris ) in zip( got_faces, want_faces ):
        assert gid == wid
        assert same_triangles( gtris, wtris ), 'face %s: %s != %s' % ( wid[0], gtris, wtris )
