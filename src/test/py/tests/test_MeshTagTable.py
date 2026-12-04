"""Each mesh keeps its own tag table, so what is written for a mesh describes that mesh: its key
files, tag files and control surface file, however many meshes were made since.  A part is named
from its fields, so a Geom whose name holds "_Surf" or "Wake" is named and numbered like any other."""

import os

import openvsp as vsp

THICK = vsp.SET_FIRST_USER
THIN = vsp.SET_FIRST_USER + 1
MESHA = vsp.SET_FIRST_USER + 2
ONLY = vsp.SET_FIRST_USER + 3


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


def test_wake_in_a_geom_name_is_an_ordinary_tag( tmp_path ):
    """Only a CFDMesh wake is numbered past 1000; a component named for one is not."""
    vsp.VSPRenew()
    pod = vsp.AddGeom( 'POD' )
    vsp.SetGeomName( pod, 'Wake Rake' )
    vsp.Update()
    vsp.ExportFile( str( tmp_path / 'w.tri' ), vsp.SET_ALL, vsp.EXPORT_CART3D )
    assert read_tkey( str( tmp_path / 'w.tkey' ) ) == { 1: [ 'Wake Rake_S_Surf0' ] }
