"""Custom components are read from the Python package's folder, and from a folder added later."""

import os

import openvsp as vsp


def test_the_components_shipped_with_the_package_are_read():
    shipped = os.path.join( os.path.dirname( vsp.__file__ ), "CustomScripts" )
    names = [ os.path.splitext( f )[0] for f in os.listdir( shipped ) if f.endswith( ".vsppart" ) ]
    assert "Cone" in names
    assert set( names ) <= set( vsp.GetGeomTypes() )


def test_an_added_folders_components_are_read_once( tmp_path ):
    shipped = os.path.join( os.path.dirname( vsp.__file__ ), "CustomScripts", "Cone.vsppart" )
    with open( shipped ) as f:
        script = f.read()
    ( tmp_path / "AddedPathCone.vsppart" ).write_text( script + "\n// A different script from the shipped one\n" )

    assert "AddedPathCone" not in vsp.GetGeomTypes()
    assert vsp.AddCustomScriptsPath( str( tmp_path ) )
    assert vsp.AddCustomScriptsPath( str( tmp_path ) )
    assert list( vsp.GetGeomTypes() ).count( "AddedPathCone" ) == 1

    vsp.VSPRenew()
    assert vsp.GetGeomTypeName( vsp.AddGeom( "AddedPathCone" ) ) == "AddedPathCone"


def test_a_folder_that_does_not_exist_is_rejected( tmp_path ):
    assert not vsp.AddCustomScriptsPath( str( tmp_path / "missing" ) )
