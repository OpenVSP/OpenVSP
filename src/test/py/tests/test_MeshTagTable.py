"""Each mesh keeps its own tag table, so what is written for a mesh describes that mesh: its key
files, tag files and control surface file, however many meshes were made since.  A part is named
from its fields, so a Geom whose name holds "_Surf" or "Wake" is named and numbered like any other."""

import os

import openvsp as vsp

THICK = vsp.SET_FIRST_USER
THIN = vsp.SET_FIRST_USER + 1
MESHA = vsp.SET_FIRST_USER + 2
ONLY = vsp.SET_FIRST_USER + 3


def put( gid, thick ):
    vsp.SetSetFlag( gid, THICK, thick )
    vsp.SetSetFlag( gid, THIN, not thick )


def model():
    """A fuselage named with the token, a wing with a flap and a line, a symmetric three-blade prop,
    a pod on a hinge, and a thin tail and pod."""
    vsp.VSPRenew()
    fus = vsp.AddGeom( 'FUSELAGE' )
    vsp.SetGeomName( fus, 'Fuse_Surf2_body' )
    vsp.SetParmVal( fus, 'Length', 'Design', 12.0 )
    vsp.AddSubSurf( fus, vsp.SS_RECTANGLE )
    put( fus, True )

    wing = vsp.AddGeom( 'WING' )
    vsp.SetGeomName( wing, 'Main Wing' )
    vsp.SetParmVal( wing, 'X_Rel_Location', 'XForm', 4.0 )
    vsp.AddSubSurf( wing, vsp.SS_CONTROL )
    vsp.AddSubSurf( wing, vsp.SS_LINE )
    put( wing, True )

    prop = vsp.AddGeom( 'PROP' )
    vsp.SetGeomName( prop, 'Prop' )
    vsp.SetParmVal( prop, 'NumBlade', 'Design', 3 )
    vsp.SetParmVal( prop, 'X_Rel_Location', 'XForm', 3.0 )
    vsp.SetParmVal( prop, 'Y_Rel_Location', 'XForm', 4.0 )
    vsp.SetParmVal( prop, 'Sym_Planar_Flag', 'Sym', vsp.SYM_XZ )
    put( prop, True )

    hinge = vsp.AddGeom( 'HINGE' )
    vsp.SetGeomName( hinge, 'Hinge_A' )
    vsp.SetParmVal( hinge, 'X_Rel_Location', 'XForm', 10.0 )
    pod = vsp.AddGeom( 'POD', hinge )
    vsp.SetGeomName( pod, 'Pod_child' )
    vsp.SetParmVal( pod, 'Z_Rel_Location', 'XForm', 1.0 )
    put( pod, True )

    tail = vsp.AddGeom( 'WING' )
    vsp.SetGeomName( tail, 'Tail' )
    vsp.SetParmVal( tail, 'X_Rel_Location', 'XForm', 11.0 )
    vsp.SetParmVal( tail, 'Z_Rel_Location', 'XForm', 2.0 )
    vsp.SetParmVal( tail, 'TotalSpan', 'WingGeom', 4.0 )
    vsp.AddSubSurf( tail, vsp.SS_CONTROL )
    put( tail, False )

    tpod = vsp.AddGeom( 'POD' )
    vsp.SetGeomName( tpod, 'ThinPod' )
    vsp.SetParmVal( tpod, 'Y_Rel_Location', 'XForm', 7.0 )
    put( tpod, False )

    vsp.Update()
    return { 'fus': fus, 'wing': wing, 'prop': prop, 'hinge': hinge, 'pod': pod, 'tail': tail, 'tpod': tpod }


def only_in( gids, s ):
    for g in vsp.FindGeoms():
        vsp.SetSetFlag( g, s, g in gids )


def read_tkey( path ):
    """{ tag: [ names ] }"""
    lines = open( path ).read().splitlines()
    n = int( lines[2] )
    tags = {}
    for line in lines[4:4 + n]:
        f = line.split( ',' )
        tags[ int( f[0] ) ] = f[1:]
    assert len( tags ) == n
    return tags


def read_vkey( path ):
    """[ part fields ], [ tag fields ]"""
    return read_vkey_text( open( path ).read() )


def read_vkey_text( text ):
    lines = text.splitlines()
    npart = int( lines[2] )
    parts = [ l.split( ',' ) for l in lines[5:5 + npart] ]
    k = 5 + npart + 1
    ntag = int( lines[k] )
    tags = [ l.split( ',' ) for l in lines[k + 3:k + 3 + ntag] ]
    assert len( parts ) == npart and len( tags ) == ntag
    return parts, tags


def tri_tags( path ):
    tok = open( path ).read().split()
    npt, ntri = int( tok[0] ), int( tok[1] )
    return [ int( t ) for t in tok[2 + 3 * npt + 3 * ntri:2 + 3 * npt + 4 * ntri] ]


def vspgeom_part_tags( path ):
    """( part, tag ) of each triangle."""
    lines = open( path ).read().splitlines()
    npt, ntri = ( int( v ) for v in lines[2].split()[:2] )
    k = 3 + npt + 1 + ntri
    return [ ( int( l.split()[0] ), int( l.split()[1] ) ) for l in lines[k:k + ntri] ]


def test_mesh_a_writes_its_own_keys_after_mesh_b( tmp_path ):
    """Mesh A, then mesh B, then A's exports: the key files name A's parts and tags."""
    g = model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    only_in( [ a ], MESHA )
    vsp.ExportFile( str( tmp_path / 'a_first.tri' ), MESHA, vsp.EXPORT_CART3D )
    first = read_tkey( str( tmp_path / 'a_first.tkey' ) )

    only_in( [ g['fus'] ], ONLY )
    vsp.ComputeCompGeom( ONLY, False, 0 )

    tri = str( tmp_path / 'a.tri' )
    vsp.ExportFile( tri, MESHA, vsp.EXPORT_CART3D )
    tkey = read_tkey( str( tmp_path / 'a.tkey' ) )
    assert tkey == first
    assert set( tri_tags( tri ) ) <= set( tkey )
    assert any( 'Main Wing_S_Surf0' == v[0] for v in tkey.values() )

    vsp.ExportFile( str( tmp_path / 'a.vspgeom' ), MESHA, vsp.EXPORT_VSPGEOM )
    parts, tags = read_vkey( str( tmp_path / 'a.vkey' ) )
    assert len( parts ) == 1 + 2 + 6 + 1
    pt = vspgeom_part_tags( str( tmp_path / 'a.vspgeom' ) )
    assert { t for p, t in pt } <= { int( t[0] ) for t in tags }

    vsp.ExportFile( str( tmp_path / 'a.dat' ), MESHA, vsp.EXPORT_NASCART )
    names = [ l.split()[1] for l in open( str( tmp_path / 'a.key' ) ).read().splitlines()[1:] ]
    assert 'Main' in names[1] and len( names ) == len( tkey )


def test_surf_token_in_a_geom_name( tmp_path ):
    """The key file names a part by its Geom and surface, not by cutting its name at "_Surf"."""
    model()
    vsp.ExportFile( str( tmp_path / 'm.vspgeom' ), THICK, vsp.EXPORT_VSPGEOM )
    parts, tags = read_vkey( str( tmp_path / 'm.vkey' ) )
    fus = [ p for p in parts if p[3].startswith( 'Fuse' ) ]
    assert len( fus ) == 1
    assert fus[0][2] == '0' and fus[0][3] == 'Fuse_Surf2_body_S'
    assert os.path.exists( str( tmp_path / 'm.Fuse_Surf2_body_Surf0_SS_RECT_0.tag' ) )


def test_wake_in_a_geom_name_is_an_ordinary_tag( tmp_path ):
    """Only a CFDMesh wake is numbered past 1000; a component named for one is not."""
    vsp.VSPRenew()
    pod = vsp.AddGeom( 'POD' )
    vsp.SetGeomName( pod, 'Wake Rake' )
    vsp.Update()
    vsp.ExportFile( str( tmp_path / 'w.tri' ), vsp.SET_ALL, vsp.EXPORT_CART3D )
    assert read_tkey( str( tmp_path / 'w.tkey' ) ) == { 1: [ 'Wake Rake_S_Surf0' ] }


def test_prop_copies_plates_and_control_surfaces( tmp_path ):
    """Prop blades number one Geom copy per symmetric copy; thin bodies are plates; control surfaces
    and the hinge reach the tag files and the control surface file."""
    model()
    stem = str( tmp_path / 'p' )
    vsp.SetVSP3FileName( stem + '.vsp3' )
    an = 'VSPAEROComputeGeometry'
    vsp.SetAnalysisInputDefaults( an )
    vsp.SetIntAnalysisInput( an, 'GeomSet', [ THICK ] )
    vsp.SetIntAnalysisInput( an, 'ThinGeomSet', [ THIN ] )
    vsp.ExecAnalysis( an )

    parts, tags = read_vkey( stem + '.vkey' )
    prop = [ p for p in parts if p[3] == 'Prop_S' ]
    assert [ int( p[2] ) for p in prop ] == [ 0, 1, 2, 3, 4, 5 ]
    assert [ int( p[7] ) for p in prop ] == [ 1, 1, 1, 2, 2, 2 ]
    gc = [ int( p[8] ) for p in prop ]
    assert gc[0] == gc[1] == gc[2] and gc[3] == gc[4] == gc[5] and gc[0] != gc[3]
    wing = [ p for p in parts if p[3] == 'Main Wing_S' ]
    assert len( wing ) == 2 and wing[0][8] == wing[1][8]

    plates = { p[3]: int( p[6] ) for p in parts if p[3].startswith( 'ThinPod' ) or p[3].startswith( 'Tail' ) }
    assert plates == { 'ThinPod_V': 1, 'ThinPod_H': 2, 'Tail_C': 3 }

    csf = open( stem + '.csf' ).read()
    assert 'Hinge_A_Hinge' in csf
    assert csf.splitlines()[0].endswith( 'Control Surfaces' )
    assert os.path.exists( stem + '.Hinge_A_Hinge.tag' )
    hinge = open( stem + '.Hinge_A_Hinge.tag' ).read().split()
    assert int( hinge[0] ) > 0


def test_control_surface_file_and_tag_files_follow_the_mesh( tmp_path ):
    """Tag files and the control surface file of mesh A, written after mesh B, are A's."""
    g = model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    only_in( [ a ], MESHA )
    vsp.ExportFile( str( tmp_path / 'first.vspgeom' ), MESHA, vsp.EXPORT_VSPGEOM )
    only_in( [ g['fus'] ], ONLY )
    vsp.ComputeCompGeom( ONLY, False, 0 )
    vsp.ExportFile( str( tmp_path / 'later.vspgeom' ), MESHA, vsp.EXPORT_VSPGEOM )
    for ext in ( '.vkey', '.csf', '.ALL.taglist', '.ControlSurfaces.taglist', '.Hinges.taglist',
                 '.Main_Wing_Surf0_SS_CONT_0.tag', '.Hinge_A_Hinge.tag' ):
        a1 = open( str( tmp_path / ( 'first' + ext ) ) ).read().replace( 'first', 'X' )
        a2 = open( str( tmp_path / ( 'later' + ext ) ) ).read().replace( 'later', 'X' )
        assert a1 == a2, ext


def test_ngon_mesh_writes_its_own_keys( tmp_path ):
    """A polygon mesh keeps the tags of the mesh it was made from."""
    g = model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    ng = vsp.CreateNGonMeshGeom( a )
    only_in( [ ng ], MESHA )
    vsp.ExportFile( str( tmp_path / 'first.vspgeom' ), MESHA, vsp.EXPORT_VSPGEOM )
    only_in( [ g['fus'] ], ONLY )
    vsp.ComputeCompGeom( ONLY, False, 0 )
    vsp.ExportFile( str( tmp_path / 'later.vspgeom' ), MESHA, vsp.EXPORT_VSPGEOM )
    for ext in ( '.vspgeom', '.vkey', '.csf', '.ALL.taglist' ):
        a1 = open( str( tmp_path / ( 'first' + ext ) ) ).read().replace( 'first', 'X' )
        a2 = open( str( tmp_path / ( 'later' + ext ) ) ).read().replace( 'later', 'X' )
        assert a1 == a2, ext
    parts, tags = read_vkey( str( tmp_path / 'later.vkey' ) )
    assert any( p[3] == 'Fuse_Surf2_body_S' and p[2] == '0' for p in parts )


def cfd_run( tmp_path, name ):
    stem = str( tmp_path / name )
    for t, ext in ( ( vsp.CFD_TRI_TYPE, '.tri' ), ( vsp.CFD_TKEY_TYPE, '.tkey' ), ( vsp.CFD_VSPGEOM_TYPE, '.vspgeom' ),
                    ( vsp.CFD_DAT_TYPE, '.dat' ), ( vsp.CFD_KEY_TYPE, '.key' ) ):
        vsp.SetComputationFileName( t, stem + ext )
    vsp.SetCFDMeshVal( vsp.CFD_MAX_EDGE_LEN, 1.0 )
    vsp.SetCFDMeshVal( vsp.CFD_MIN_EDGE_LEN, 0.1 )
    vsp.ComputeCFDMesh( vsp.SET_ALL, vsp.SET_NONE, vsp.CFD_TRI_TYPE | vsp.CFD_TKEY_TYPE | vsp.CFD_VSPGEOM_TYPE |
                        vsp.CFD_DAT_TYPE | vsp.CFD_KEY_TYPE )
    return stem


def test_cfd_mesh_keys( tmp_path ):
    """CFDMesh names parts from their fields too: the token in a Geom name, a wake past 1000, the
    control surface file and the tag files under TaggedRegions."""
    vsp.VSPRenew()
    body = vsp.AddGeom( 'POD' )
    vsp.SetGeomName( body, 'Body_Surf3' )
    vsp.SetParmVal( body, 'Length', 'Design', 8.0 )
    wing = vsp.AddGeom( 'WING' )
    vsp.SetParmVal( wing, 'X_Rel_Location', 'XForm', 3.0 )
    vsp.AddSubSurf( wing, vsp.SS_CONTROL )
    vsp.SetCFDWakeFlag( wing, True )
    vsp.Update()

    # A CompGeom first, whose tags must not leak into the CFD files.
    vsp.ComputeCompGeom( vsp.SET_ALL, False, 0 )
    stem = cfd_run( tmp_path, 'c' )

    tkey = read_tkey( stem + '.tkey' )
    assert set( tri_tags( stem + '.tri' ) ) <= set( tkey )
    assert any( t > 1000 and v == [ 'WingGeom1_Wake' ] for t, v in tkey.items() )
    parts, tags = read_vkey( stem + '.vkey' )
    body_part = [ p for p in parts if p[3].startswith( 'Body' ) ]
    assert body_part[0][2] == '0' and body_part[0][3] == 'Body_Surf3_S'
    assert 'CSurf Name:   SS_CONT_0' in open( stem + '.csf' ).read()
    assert os.path.exists( str( tmp_path / 'TaggedRegions.OpenVSP' / 'c.WingGeom_Surf0_SS_CONT_0.tag' ) )

    # A CompGeom after the CFD mesh does not change what the CFD mesh is drawn or numbered with.
    vsp.ComputeCompGeom( vsp.SET_ALL, False, 0 )
    stem2 = cfd_run( tmp_path, 'd' )
    assert read_tkey( stem2 + '.tkey' ) == tkey


TAGGED = ( '.vspgeom', '.vkey', '.csf', '.ALL.taglist', '.ControlSurfaces.taglist', '.Hinges.taglist',
           '.Main_Wing_Surf0_SS_CONT_0.tag', '.Hinge_A_Hinge.tag' )


def export_mesh( gid, stem ):
    """The tagged files of one mesh: .vspgeom with its key, tag and control surface files, and .tri with .tkey."""
    only_in( [ gid ], MESHA )
    vsp.ExportFile( stem + '.vspgeom', MESHA, vsp.EXPORT_VSPGEOM )
    vsp.ExportFile( stem + '.tri', MESHA, vsp.EXPORT_CART3D )


def same_files( stem_a, stem_b, exts ):
    na = os.path.basename( stem_a )
    nb = os.path.basename( stem_b )
    for ext in exts:
        a = open( stem_a + ext ).read().replace( stem_a, 'X' ).replace( na, 'X' )
        b = open( stem_b + ext ).read().replace( stem_b, 'X' ).replace( nb, 'X' )
        assert a == b, ext


def test_mesh_tags_survive_save_and_reload( tmp_path ):
    """A MeshGeom saved and read back writes the same tagged files, even after a newer mesh."""
    model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    before = str( tmp_path / 'before' )
    export_mesh( a, before )

    f = str( tmp_path / 'm.vsp3' )
    vsp.WriteVSPFile( f )
    vsp.VSPRenew()
    vsp.ReadVSPFile( f )
    vsp.Update()

    # A newer mesh first, so nothing but the saved table can name the reloaded mesh's tags.
    only_in( vsp.FindGeomsWithName( 'Fuse_Surf2_body' ), ONLY )
    vsp.ComputeCompGeom( ONLY, False, 0 )

    after = str( tmp_path / 'after' )
    export_mesh( a, after )
    same_files( before, after, TAGGED + ( '.tri', '.tkey' ) )


def engine_on_wing():
    """A wing carrying an engine stack whose outlet is modeled to its face, which makes a surface of
    negative volume, both in THICK."""
    vsp.VSPRenew()
    wing = vsp.AddGeom( 'WING' )
    for name, v in ( ( 'Root_Chord', 1.0 ), ( 'Tip_Chord', 4.0 ), ( 'Span', 1.0 ), ( 'Sweep', 0.0 ) ):
        vsp.SetParmVal( wing, name, 'XSec_1', v )
    eng = vsp.AddGeom( 'STACK', wing )
    vsp.SetParmVal( eng, 'OrderPolicy', 'Design', 1 )
    vsp.SetParmVal( eng, 'X_Rel_Location', 'XForm', 3.4 )
    for name, v in ( ( 'GeomIOType', 2 ), ( 'InletFaceIndex', 3 ), ( 'InletFaceU', 0.5 ), ( 'InletLipIndex', 4 ),
                     ( 'InletLipU', 2.0 / 3.0 ), ( 'InletModeType', 1 ), ( 'OutletFaceIndex', 1 ),
                     ( 'OutletFaceU', 1.0 / 6.0 ), ( 'ExtensionDistance', 5.0 ) ):
        vsp.SetParmVal( eng, name, 'EngineModel', v )
    vsp.Update()
    only_in( [ wing, eng ], THICK )


def saved_tmeshes( path ):
    """The meshes of a MeshGeom as a .vsp3 file saves them."""
    text = open( path ).read()
    return text[ text.index( '<TMesh>' ):text.rindex( '</TMesh>' ) ]


def test_reloaded_mesh_saves_the_same( tmp_path ):
    """A MeshGeom read back saves what it was saved with: each mesh's fields, the CFD type of the engine
    outlet, a negative surface, among them."""
    engine_on_wing()
    vsp.ComputeCompGeom( THICK, False, 0 )
    f = str( tmp_path / 'm.vsp3' )
    vsp.WriteVSPFile( f )
    assert '<SurfCfdType>1</SurfCfdType>' in saved_tmeshes( f ).replace( ' ', '' )

    vsp.VSPRenew()
    vsp.ReadVSPFile( f )
    vsp.Update()
    f2 = str( tmp_path / 'm2.vsp3' )
    vsp.WriteVSPFile( f2 )
    assert saved_tmeshes( f2 ) == saved_tmeshes( f )


def test_reloaded_mesh_is_meshed_again_the_same( tmp_path ):
    """A MeshGeom saved and read back keeps the fields a CompGeom of it tags and trims its meshes by --
    surface, copy, plate, thickness, the largest U and W, and the CFD type of the engine outlet, a
    negative surface -- so a CompGeom of it writes the files it wrote before saving."""
    for make in ( model, engine_on_wing ):
        make()
        a = vsp.ComputeCompGeom( THICK, False, 0 )
        only_in( [ a ], THICK )
        b = vsp.ComputeCompGeom( THICK, False, 0 )
        before = str( tmp_path / ( make.__name__ + '_before' ) )
        export_mesh( b, before )

        f = str( tmp_path / 'm.vsp3' )
        vsp.DeleteGeomVec( [ b ] )
        vsp.WriteVSPFile( f )
        vsp.VSPRenew()
        vsp.ReadVSPFile( f )
        vsp.Update()

        b = vsp.ComputeCompGeom( THICK, False, 0 )
        after = str( tmp_path / ( make.__name__ + '_after' ) )
        export_mesh( b, after )
        same_files( before, after, ( '.vspgeom', '.vkey', '.tri', '.tkey' ) )


def test_mesh_tags_survive_copy_and_paste( tmp_path ):
    """A pasted MeshGeom writes the same tagged files as the one it was copied from.  Every ID in them
    names a Geom or subsurface that was not pasted, so none is remapped."""
    model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    before = str( tmp_path / 'before' )
    export_mesh( a, before )

    vsp.CopyGeomToClipboard( a )
    only_in( vsp.FindGeomsWithName( 'Fuse_Surf2_body' ), ONLY )
    vsp.ComputeCompGeom( ONLY, False, 0 )
    pasted = vsp.PasteGeomClipboard()
    assert len( pasted ) == 1 and pasted[0] != a

    after = str( tmp_path / 'after' )
    export_mesh( pasted[0], after )
    same_files( before, after, TAGGED + ( '.tri', '.tkey' ) )


def test_inserted_mesh_names_the_inserted_geoms( tmp_path ):
    """A model inserted into itself copies every Geom.  The inserted mesh writes the same files as the
    original, except that each Geom and subsurface ID is the inserted copy's -- and the key file's Geom
    and Geom-copy numbers, which follow the IDs' order."""
    model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    before = str( tmp_path / 'before' )
    export_mesh( a, before )

    f = str( tmp_path / 'm.vsp3' )
    vsp.WriteVSPFile( f )
    old = vsp.FindGeoms()
    names = { g: vsp.GetGeomName( g ) for g in old }
    vsp.InsertVSPFile( f, '' )
    vsp.Update()
    new = [ g for g in vsp.FindGeoms() if g not in old ]

    idmap = {}
    for g in new:
        src = [ o for o in old if names[o] == vsp.GetGeomName( g ) ]
        assert len( src ) == 1
        idmap[ src[0] ] = g
        for so, sn in zip( vsp.GetSubSurfIDVec( src[0] ), vsp.GetSubSurfIDVec( g ) ):
            idmap[ so ] = sn

    after = str( tmp_path / 'after' )
    export_mesh( idmap[a], after )
    for ext in ( '.vkey', '.csf', '.tkey', '.ALL.taglist', '.Main_Wing_Surf0_SS_CONT_0.tag', '.vspgeom', '.tri' ):
        want = open( before + ext ).read().replace( before, 'X' ).replace( 'before', 'X' )
        for o, n in idmap.items():
            want = want.replace( o, n )
        got = open( after + ext ).read().replace( after, 'X' ).replace( 'after', 'X' )
        if ext == '.vkey':
            wp, wt = read_vkey_text( want )
            gp, gt = read_vkey_text( got )
            assert wt == gt
            assert [ p[:1] + p[2:8] for p in wp ] == [ p[:1] + p[2:8] for p in gp ]
            # Each Geom keeps one number, and each Geom copy one number.
            assert len( { ( p[4], p[1] ) for p in gp } ) == len( { p[4] for p in gp } )
            assert len( { ( p[4], p[7], p[8] ) for p in gp } ) == len( { ( p[4], p[7] ) for p in wp } )
        else:
            assert got == want, ext


def test_tagged_tri_import_keeps_its_tags_and_names( tmp_path ):
    """A tagged .tri read back with its .tkey writes the same tags and the same key; read alone,
    its tags are named by number."""
    model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    first = str( tmp_path / 'first' )
    export_mesh( a, first )

    vsp.VSPRenew()
    m = vsp.ImportFile( first + '.tri', vsp.IMPORT_CART3D_TRI, '' )
    vsp.Update()
    again = str( tmp_path / 'again' )
    only_in( [ m ], MESHA )
    vsp.ExportFile( again + '.tri', MESHA, vsp.EXPORT_CART3D )
    assert tri_tags( again + '.tri' ) == tri_tags( first + '.tri' )
    assert read_tkey( again + '.tkey' ) == read_tkey( first + '.tkey' )

    # Saved and read back, the imported mesh keeps them too.
    f = str( tmp_path / 'imp.vsp3' )
    vsp.WriteVSPFile( f )
    vsp.VSPRenew()
    vsp.ReadVSPFile( f )
    vsp.Update()
    reread = str( tmp_path / 'reread' )
    only_in( [ m ], MESHA )
    vsp.ExportFile( reread + '.tri', MESHA, vsp.EXPORT_CART3D )
    assert tri_tags( reread + '.tri' ) == tri_tags( first + '.tri' )
    assert read_tkey( reread + '.tkey' ) == read_tkey( first + '.tkey' )

    os.remove( first + '.tkey' )
    vsp.VSPRenew()
    m = vsp.ImportFile( first + '.tri', vsp.IMPORT_CART3D_TRI, '' )
    vsp.Update()
    bare = str( tmp_path / 'bare' )
    vsp.ExportFile( bare + '.tri', vsp.SET_ALL, vsp.EXPORT_CART3D )
    tkey = read_tkey( bare + '.tkey' )
    assert tri_tags( bare + '.tri' ) == tri_tags( first + '.tri' )
    assert tkey[1] == [ 'Tag1' ] and tkey[ max( tkey ) ] == [ 'Tag%d' % max( tkey ) ]


LEGACY = os.path.join( os.path.dirname( os.path.abspath( __file__ ) ), 'MeshTagTableLegacy.vsp3' )


def saved_tags( path ):
    """The tags of each triangle of the MeshGeom a .vsp3 file saves, as saved."""
    import xml.etree.ElementTree as ET
    tag_list = next( ET.parse( path ).getroot().iter( 'Tag_List' ) )
    counts = [ int( v ) for v in tag_list.find( 'Num_Tags' ).text.split( ',' ) if v.strip() ]
    tags = [ int( v ) for v in tag_list.find( 'Tags' ).text.split( ',' ) if v.strip() ]
    combos = []
    k = 0
    for n in counts:
        combos.append( tuple( tags[k:k + n] ) )
        k += n
    return combos


def test_mesh_saved_without_a_tag_table( tmp_path ):
    """A file saved by OpenVSP 3.57.1 -- a pod with a rectangle, its CompGeom mesh and an NGon mesh -- holds
    the mesh's tags but no table.  Read in, each first tag is a part named Tag<n> and each other tag a
    subsurface, so the mesh's files write the tags it was saved with, numbered as the combinations sort, and
    name them.  Saved and read back, it writes the same files."""
    vsp.VSPRenew()
    vsp.ReadVSPFile( LEGACY )
    vsp.Update()
    types = sorted( vsp.GetGeomTypeName( g ) for g in vsp.FindGeoms() )
    assert types == [ 'Mesh', 'NGonMesh', 'Pod' ]
    m = [ g for g in vsp.FindGeoms() if vsp.GetGeomTypeName( g ) == 'Mesh' ][0]

    before = str( tmp_path / 'before' )
    export_mesh( m, before )
    combos = saved_tags( LEGACY )
    number = { c: i + 1 for i, c in enumerate( sorted( set( combos ) ) ) }
    assert tri_tags( before + '.tri' ) == [ number[c] for c in combos ]
    assert read_tkey( before + '.tkey' ) == { 1: [ 'Tag1' ], 2: [ 'Tag1', 'Tag2' ] }
    parts, tags = read_vkey( before + '.vkey' )
    assert [ p[3] for p in parts ] == [ 'Tag1' ]

    f = str( tmp_path / 'l.vsp3' )
    vsp.WriteVSPFile( f )
    vsp.VSPRenew()
    vsp.ReadVSPFile( f )
    vsp.Update()
    after = str( tmp_path / 'after' )
    export_mesh( m, after )
    same_files( before, after, ( '.tri', '.tkey', '.vkey', '.vspgeom', '.ALL.taglist' ) )


def written_exts( stem ):
    """The endings of every file written beside stem.vspgeom."""
    d, n = os.path.split( stem )
    return sorted( f[ len( n ): ] for f in os.listdir( d ) if f.startswith( n + '.' ) )


def take( words, n ):
    """The next n words."""
    return [ next( words ) for _ in range( n ) ]


def vspgeom_levels( path ):
    """The header and points of a .vspgeom, and each level's faces, parts, parents, wakes and alternate
    triangles with their parts, coarsest level first, as the words written."""
    lines = open( path ).read().splitlines()
    words = iter( ' '.join( l.split( '#' )[0] for l in lines[1:] ).split() )
    nmesh = int( take( words, 1 )[0] )
    head = [ take( words, 3 ) for _ in range( nmesh ) ]
    points = take( words, 3 * int( head[-1][0] ) )
    levels = []
    for _ in range( nmesh ):
        faces = [ take( words, int( take( words, 1 )[0] ) ) for _ in range( int( take( words, 1 )[0] ) ) ]
        lv = { 'faces': faces }
        lv['parts'] = [ take( words, 2 + 2 * len( f ) ) for f in faces ]
        lv['parents'] = [ take( words, 2 ) for f in faces ]
        lv['wakes'] = []
        for _ in range( int( take( words, 1 )[0] ) ):
            n, part = take( words, 2 )
            lv['wakes'].append( ( int( n ), part, take( words, abs( int( n ) ) ) ) )
        lv['alts'] = []
        for f in faces:
            fid, ntri = take( words, 2 )
            lv['alts'].append( take( words, 3 * int( ntri ) ) )
        lv['altparts'] = [ take( words, 3 + 6 * ( len( a ) // 3 ) ) for a in lv['alts'] ]
        levels.append( lv )
    assert next( words, None ) is None
    return head, points, levels


def wake_chains( level ):
    """A level's wakes, each a chain of nodes whichever way it runs."""
    chains = []
    for n, part, ids in level['wakes']:
        chains.append( ( n > 0, part, min( tuple( ids ), tuple( reversed( ids ) ) ) ) )
    return sorted( chains )


def same_vspgeom( path_a, path_b ):
    """b writes a's points, faces, parts and parents, and a's wakes, as chains whichever way they run and in
    any order.  Each face's alternate triangles in b need only cover it: n - 2 triangles of its own nodes,
    with its part and tag."""
    head_a, points_a, levels_a = vspgeom_levels( path_a )
    head_b, points_b, levels_b = vspgeom_levels( path_b )
    assert head_a == head_b and points_a == points_b
    for la, lb in zip( levels_a, levels_b ):
        for sec in ( 'faces', 'parts', 'parents' ):
            assert la[ sec ] == lb[ sec ], sec
        assert wake_chains( la ) == wake_chains( lb )
        for face, part, alt, altpart in zip( lb['faces'], lb['parts'], lb['alts'], lb['altparts'] ):
            assert len( alt ) == 3 * ( len( face ) - 2 ) and set( alt ) == set( face )
            assert altpart[1:3] == part[:2]


def same_ngon_files( stem_a, stem_b ):
    """The same files written beside both .vspgeom files, the .vspgeom the same as same_vspgeom has it and
    every other file the same."""
    exts = written_exts( stem_a )
    assert written_exts( stem_b ) == exts
    same_vspgeom( stem_a + '.vspgeom', stem_b + '.vspgeom' )
    same_files( stem_a, stem_b, [ e for e in exts if e != '.vspgeom' ] )


def prepare_geometry( stem, nref, body_wakes = False ):
    """VSPAERO's panel mesh of the model, with nref coarser levels; its NGon mesh ID."""
    vsp.SetVSP3FileName( stem + '.vsp3' )
    cid = vsp.FindContainer( 'VSPAEROSettings', 0 )
    vsp.SetParmVal( vsp.FindParm( cid, 'FindBodyWakesFlag', 'VSPAERO' ), float( body_wakes ) )
    an = 'VSPAEROComputeGeometry'
    vsp.SetAnalysisInputDefaults( an )
    vsp.SetIntAnalysisInput( an, 'GeomSet', [ THICK ] )
    vsp.SetIntAnalysisInput( an, 'ThinGeomSet', [ THIN ] )
    vsp.SetIntAnalysisInput( an, 'NRef', [ nref ] )
    vsp.ExecAnalysis( an )
    return [ g for g in vsp.FindGeoms() if vsp.GetGeomTypeName( g ) == 'NGonMesh' ][0]


def export_ngon( gid, stem ):
    only_in( [ gid ], MESHA )
    vsp.ExportFile( stem + '.vspgeom', MESHA, vsp.EXPORT_VSPGEOM )


def saved_ngon( path ):
    """The NGon mesh as a .vsp3 file saves it."""
    text = open( path ).read()
    return text[ text.index( '<PGMulti>' ):text.index( '</PGMulti>' ) ]


def test_ngon_mesh_survives_save_and_reload( tmp_path ):
    """An NGon mesh with coarser levels and body wakes, saved and read back, writes the same .vspgeom --
    every level, parents and wakes, as same_vspgeom has it -- and the same key, tag and control surface
    files, even after a newer mesh.  Saved again, it saves the same."""
    model()
    ng = prepare_geometry( str( tmp_path / 'p' ), 2, body_wakes = True )
    before = str( tmp_path / 'before' )
    export_ngon( ng, before )
    assert all( any( n < 0 for n, part, ids in lv['wakes'] ) for lv in vspgeom_levels( before + '.vspgeom' )[2] )

    f = str( tmp_path / 'n.vsp3' )
    vsp.WriteVSPFile( f )
    vsp.VSPRenew()
    vsp.ReadVSPFile( f )
    vsp.Update()

    only_in( vsp.FindGeomsWithName( 'Fuse_Surf2_body' ), ONLY )
    vsp.ComputeCompGeom( ONLY, False, 0 )

    after = str( tmp_path / 'after' )
    export_ngon( ng, after )
    exts = written_exts( before )
    assert '.Hinge_A_Hinge.tag' in exts and '.csf' in exts and '.vkey' in exts
    same_ngon_files( before, after )

    f2 = str( tmp_path / 'n2.vsp3' )
    vsp.WriteVSPFile( f2 )
    assert saved_ngon( f2 ) == saved_ngon( f )


def test_ngon_mesh_survives_copy_and_paste( tmp_path ):
    """A pasted NGon mesh writes the same files as the one it was copied from, after a newer mesh.  None
    of its IDs names a Geom or subsurface that was pasted, so none is remapped."""
    model()
    ng = prepare_geometry( str( tmp_path / 'p' ), 1 )
    before = str( tmp_path / 'before' )
    export_ngon( ng, before )

    vsp.CopyGeomToClipboard( ng )
    only_in( vsp.FindGeomsWithName( 'Fuse_Surf2_body' ), ONLY )
    vsp.ComputeCompGeom( ONLY, False, 0 )
    pasted = vsp.PasteGeomClipboard()
    assert len( pasted ) == 1 and pasted[0] != ng

    after = str( tmp_path / 'after' )
    export_ngon( pasted[0], after )
    same_ngon_files( before, after )


def test_reloaded_mesh_converts_to_the_same_ngon_mesh( tmp_path ):
    """A MeshGeom saved and read back keeps which quad each triangle came from, so converting it gives
    the polygon mesh, wakes and files that converting it before saving gave."""
    model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    ng = vsp.CreateNGonMeshGeom( a )
    before = str( tmp_path / 'before' )
    export_ngon( ng, before )
    vsp.DeleteGeomVec( [ ng ] )

    f = str( tmp_path / 'm.vsp3' )
    vsp.WriteVSPFile( f )
    vsp.VSPRenew()
    vsp.ReadVSPFile( f )
    vsp.Update()

    after = str( tmp_path / 'after' )
    export_ngon( vsp.CreateNGonMeshGeom( a ), after )
    same_ngon_files( before, after )


def part_uw( level ):
    """The U and W of the nodes of each part and tag of a level, as written."""
    uw = set()
    for face, part in zip( level['faces'], level['parts'] ):
        for i in range( len( face ) ):
            uw.add( ( part[0], part[1], part[ 2 + 2 * i ], part[ 3 + 2 * i ] ) )
    return uw


def same_panel_mesh( stem_a, stem_b ):
    """The same points, the same U and W on each part, and the same files beside the .vspgeom.  A panel
    mesh made again from the same triangles may merge them into other faces, so the faces are not
    compared."""
    exts = written_exts( stem_a )
    assert written_exts( stem_b ) == exts
    head_a, points_a, levels_a = vspgeom_levels( stem_a + '.vspgeom' )
    head_b, points_b, levels_b = vspgeom_levels( stem_b + '.vspgeom' )
    assert points_a == points_b
    assert [ part_uw( lv ) for lv in levels_a ] == [ part_uw( lv ) for lv in levels_b ]
    same_files( stem_a, stem_b, [ e for e in exts if e != '.vspgeom' ] )


def test_reloaded_mesh_prepares_the_same_panel_mesh( tmp_path ):
    """A MeshGeom saved and read back keeps the fields its parts are tagged by -- surface, copy, plate,
    thickness and the largest U and W -- and the quad each triangle came from, so Prepare Geometry of it
    writes the files it wrote before saving."""
    model()
    a = vsp.ComputeCompGeom( THICK, False, 0 )
    only_in( [ a ], THICK )
    only_in( [], THIN )
    ng = prepare_geometry( str( tmp_path / 'p' ), 1 )
    before = str( tmp_path / 'before' )
    export_ngon( ng, before )
    vsp.DeleteGeomVec( [ ng ] )

    f = str( tmp_path / 'm.vsp3' )
    vsp.WriteVSPFile( f )
    vsp.VSPRenew()
    vsp.ReadVSPFile( f )
    vsp.Update()

    ng = prepare_geometry( str( tmp_path / 'q' ), 1 )
    after = str( tmp_path / 'after' )
    export_ngon( ng, after )
    same_panel_mesh( before, after )


def wing_on_its_mesh():
    """A wing and its CompGeom mesh, both in THICK.  The mesh lies on the wing, so their panel mesh holds two
    edges between the same two nodes, along the trailing edge among others."""
    vsp.VSPRenew()
    wing = vsp.AddGeom( 'WING' )
    vsp.Update()
    only_in( [ wing ], THICK )
    m = vsp.ComputeCompGeom( THICK, False, 0 )
    vsp.SetSetFlag( m, THICK, True )
    only_in( [], THIN )


def test_wake_runs_once_along_two_edges_between_the_same_nodes( tmp_path ):
    """A wing wake takes both edges between the same two nodes at once, so none turns back onto the node
    it just left, and the wing on its mesh has one wake on each level, as the wing alone has."""
    wing_on_its_mesh()
    ng = prepare_geometry( str( tmp_path / 'p' ), 1 )
    stem = str( tmp_path / 'n' )
    export_ngon( ng, stem )
    for lv in vspgeom_levels( stem + '.vspgeom' )[2]:
        assert len( lv['wakes'] ) == 1
        n, part, ids = lv['wakes'][0]
        assert all( ids[i] != ids[i + 2] for i in range( len( ids ) - 2 ) ), ids


def folded_wings():
    """Two wings of one chord and no sweep, the second at the first's tip folded up 30 degrees, and their
    CompGeom mesh, all in THICK.  The mesh lies on the wings, so their panel mesh holds two edges between
    the same two nodes, faces whose edges do not close and nodes no face uses."""
    vsp.VSPRenew()
    wings = []
    for i in range( 2 ):
        w = vsp.AddGeom( 'WING' )
        vsp.SetParmVal( w, 'Sweep', 'XSec_1', 0.0 )
        vsp.SetParmVal( w, 'Root_Chord', 'XSec_1', 2.0 )
        vsp.SetParmVal( w, 'Tip_Chord', 'XSec_1', 2.0 )
        vsp.SetParmVal( w, 'Sym_Planar_Flag', 'Sym', 0 )
        wings.append( w )
    vsp.SetParmVal( wings[1], 'Y_Rel_Location', 'XForm', 9.0 )
    vsp.SetParmVal( wings[1], 'X_Rel_Rotation', 'XForm', 30.0 )
    vsp.Update()
    only_in( wings, THICK )
    m = vsp.ComputeCompGeom( THICK, False, 0 )
    vsp.SetSetFlag( m, THICK, True )
    only_in( [], THIN )


def broken_faces( path ):
    """The faces a .vspgeom writes broken, with a missing node written as point 1 and marked as a FACE
    ERROR, as the words written for each."""
    broken = set()
    for line in open( path ):
        if 'FACE ERROR' in line:
            broken.add( tuple( line.split( '#' )[0].split()[1:] ) )
    return broken


def same_vspgeom_but_broken_faces( path_a, path_b ):
    """b writes a's header, points, parents and wakes as same_vspgeom has them, and a's faces and parts but
    for those a wrote broken: a face of two nodes, two edges between the same nodes, reads back as none,
    and a face with a node missing as the loop of the nodes it has.  The alternate triangles of such a
    mesh are not compared."""
    head_a, points_a, levels_a = vspgeom_levels( path_a )
    head_b, points_b, levels_b = vspgeom_levels( path_b )
    assert head_a == head_b and points_a == points_b
    broken = broken_faces( path_a )
    for la, lb in zip( levels_a, levels_b ):
        assert la['parents'] == lb['parents']
        assert wake_chains( la ) == wake_chains( lb )
        for fa, fb, pa, pb in zip( la['faces'], lb['faces'], la['parts'], lb['parts'] ):
            if tuple( fa ) in broken or len( fa ) == 2:
                assert set( fb ) <= set( fa ) and pb[:2] == pa[:2]
            else:
                assert fa == fb and pa == pb


def test_panel_mesh_of_surfaces_on_their_mesh_survives_save_and_reload( tmp_path ):
    """The panel mesh of a wing on its mesh, and of the folded wings on theirs, saved and read back, is read
    whole: the same header, points, parents and wakes, the same faces but for those written broken, and the
    same key and tag files.  Its faces whose edges do not close and its nodes no face uses are kept."""
    for make in ( wing_on_its_mesh, folded_wings ):
        make()
        ng = prepare_geometry( str( tmp_path / 'p' ), 1 )
        before = str( tmp_path / ( make.__name__ + '_before' ) )
        export_ngon( ng, before )

        f = str( tmp_path / 'n.vsp3' )
        vsp.WriteVSPFile( f )
        vsp.VSPRenew()
        vsp.ReadVSPFile( f )
        vsp.Update()

        after = str( tmp_path / ( make.__name__ + '_after' ) )
        export_ngon( ng, after )
        exts = written_exts( before )
        assert written_exts( after ) == exts
        same_vspgeom_but_broken_faces( before + '.vspgeom', after + '.vspgeom' )
        same_files( before, after, [ e for e in exts if e != '.vspgeom' ] )
