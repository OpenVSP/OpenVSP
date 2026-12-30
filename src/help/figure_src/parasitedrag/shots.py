"""Screenshot of the Parasite Drag screen for ParasiteDrag.md.  See ../screenshots/snap.py."""
import os
import sys

sys.path.insert( 0, os.path.join( os.path.dirname( os.path.abspath( __file__ ) ), "..", "screenshots" ) )
import snap
import openvsp as vsp

RUN = """void main()
{
    SetAnalysisInputDefaults( "ParasiteDrag" );
    ExecAnalysis( "ParasiteDrag" );
}
"""


def model():
    """A fuselage, wing, tail and pod.  They have a set of their own, since the dump adds other components to the model."""
    fuse = vsp.AddGeom( "FUSELAGE" )
    wing = vsp.AddGeom( "WING" )
    tail = vsp.AddGeom( "WING" )
    pod = vsp.AddGeom( "POD", wing )

    vsp.SetParmVal( wing, "X_Rel_Location", "XForm", 10.0 )
    vsp.SetParmVal( tail, "X_Rel_Location", "XForm", 25.0 )
    vsp.SetParmVal( tail, "TotalSpan", "WingGeom", 12.0 )
    vsp.SetParmVal( pod, "Y_Rel_Location", "XForm", 8.0 )
    vsp.SetParmVal( pod, "Z_Rel_Location", "XForm", -2.0 )
    vsp.SetParmVal( pod, "Length", "Design", 8.0 )

    vsp.SetSetName( vsp.SET_FIRST_USER, "Aircraft" )
    for gid, name in ( ( fuse, "Fuselage" ), ( wing, "Wing" ), ( tail, "Tail" ), ( pod, "Pod" ) ):
        vsp.SetGeomName( gid, name )
        vsp.SetSetFlag( gid, vsp.SET_FIRST_USER, True )

    settings = vsp.FindContainer( "ParasiteDragSettings", 0 )
    for name, val in ( ( "Set", vsp.SET_FIRST_USER ), ( "RefFlag", vsp.COMPONENT_REF ),
                       ( "CfCompType", vsp.CF_COMP_VAN_DRIEST_II ) ):
        vsp.SetParmVal( vsp.FindParm( settings, name, "ParasiteDrag" ), val )


snap.shots( model, "VSP_PARASITE_DRAG_SCREEN",
            { "ParasiteDrag_screen": ( "Parasite_Drag_Overview", ( 0, 0, 970, 640 ) ) },
            name = "parasitedrag", script = RUN )
