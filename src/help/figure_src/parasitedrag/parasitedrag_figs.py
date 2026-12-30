"""Figures for the OpenVSP help page of the Parasite Drag tool (src/help/ParasiteDrag.md).

    <build>/venv/bin/python parasitedrag_figs.py [names...]   # writes ../../images/ParasiteDrag_*.png

Every curve is computed by the openvsp module, from the Parasite Drag analysis or the functions that write the
equations' values to CSV files.  The page layout (one width, one text size) comes from ../propeller/figlib.py.
"""

import csv
import os
import sys
import tempfile

import numpy as np
import matplotlib
matplotlib.use( "Agg" )
import matplotlib.pyplot as plt

HERE = os.path.dirname( os.path.abspath( __file__ ) )
sys.path.insert( 0, os.path.join( HERE, "..", "propeller" ) )

import figlib as fl                                           # noqa: E402
import openvsp as vsp                                         # noqa: E402
import measurements as ms                                     # noqa: E402

OUT = os.path.join( HERE, "..", "..", "images" )
DPI = 200

# Petroff's ten colors, distinct to color-blind readers
PETROFF = [ "#3F90DA", "#FFA90E", "#BD1F01", "#94A4A2", "#832DB6",
            "#A96B59", "#E76300", "#B9AC70", "#717581", "#92DADD" ]
LONG = ( 0, ( 6, 3 ) )

ANALYSIS = "ParasiteDrag"

# The analysis writes files named for the model into the current folder
WORK = tempfile.TemporaryDirectory()
os.chdir( WORK.name )


def read_csv( writer ):
    """The rows of numbers of the CSV file writer makes, by name."""
    fd, path = tempfile.mkstemp( suffix = ".csv" )
    os.close( fd )
    writer( path )
    rows = {}
    with open( path ) as f:
        for r in csv.reader( f ):
            try:
                v = np.array( [ float( x ) for x in r[ 1: ] ] )
            except ValueError:
                continue
            if len( v ) > 50:
                rows[ r[ 0 ] ] = v
    os.remove( path )
    return rows


def plate( perc_lam = 0.0, roughness = 0.0, chord = 1.0 ):
    """A rectangular wing, the plate the friction figures are computed on; returns its ID."""
    vsp.VSPRenew()
    w = vsp.AddGeom( "WING" )
    for name, val in ( ( "Root_Chord", chord ), ( "Tip_Chord", chord ), ( "Sweep", 0.0 ) ):
        vsp.SetParmVal( w, name, "XSec_1", val )
    vsp.SetParmVal( w, "PercLam", "ParasiteDragProps", perc_lam )
    vsp.SetParmVal( w, "Roughness", "ParasiteDragProps", roughness )
    vsp.Update()
    return w


def friction( re, mach = 0.0, turb = vsp.CF_TURB_SCHLICHTING_COMPRESSIBLE, comp = vsp.CF_COMP_NONE, first = True,
              tw = None ):
    """Cf of the first component at Reynolds number re.  first is False when the geometry is as it was last time.
    tw is the wall temperature in K; without one the wall is adiabatic."""
    vsp.SetAnalysisInputDefaults( ANALYSIS )
    vsp.SetIntAnalysisInput( ANALYSIS, "FreestreamPropChoice", [ vsp.ATMOS_TYPE_MANUAL_RE_L ] )
    vsp.SetIntAnalysisInput( ANALYSIS, "TurbCfEqnChoice", [ turb ] )
    vsp.SetIntAnalysisInput( ANALYSIS, "CfCompChoice", [ comp ] )
    vsp.SetDoubleAnalysisInput( ANALYSIS, "Mach", [ mach ] )
    vsp.SetDoubleAnalysisInput( ANALYSIS, "Re_L", [ re ] )
    vsp.SetIntAnalysisInput( ANALYSIS, "RecomputeGeom", [ first ] )
    if tw is not None:
        vsp.SetIntAnalysisInput( ANALYSIS, "TempUnit", [ vsp.TEMP_UNIT_K ] )
        vsp.SetIntAnalysisInput( ANALYSIS, "WallTempFlag", [ True ] )
        vsp.SetDoubleAnalysisInput( ANALYSIS, "WallTemp", [ tw ] )
    r = vsp.ExecAnalysis( ANALYSIS )
    lref = vsp.GetDoubleResults( r, "Comp_Lref" )[ 0 ]
    assert abs( lref - 1.0 ) < 1e-6, lref
    cf = vsp.GetDoubleResults( r, "Comp_Cf" )[ 0 ]
    vsp.DeleteAllResults()
    return cf


def tunnel( mach, comp = vsp.CF_COMP_NONE, te = None, re = 1e7, tw = None, first = True,
            turb = vsp.CF_TURB_IMPLICIT_KARMAN_SCHOENHERR ):
    """Cf of the first component at Reynolds number re, in air at te K, or from a reservoir at 300 K."""
    if te is None:
        te = 300.0 / ( 1.0 + 0.2 * mach * mach )
    pres = 1e4
    for i in range( 2 ):
        vsp.SetAnalysisInputDefaults( ANALYSIS )
        for name, val in ( ( "FreestreamPropChoice", vsp.ATMOS_TYPE_MANUAL_P_T ), ( "TempUnit", vsp.TEMP_UNIT_K ),
                           ( "PresUnit", vsp.PRES_UNIT_PA ), ( "VelocityUnit", vsp.V_UNIT_MACH ), ( "CfCompChoice", comp ),
                           ( "TurbCfEqnChoice", turb ), ( "RecomputeGeom", first and i == 0 ),
                           ( "WallTempFlag", tw is not None ) ):
            vsp.SetIntAnalysisInput( ANALYSIS, name, [ val ] )
        for name, val in ( ( "Vinf", mach ), ( "Temperature", te ), ( "Pressure", pres ) ):
            vsp.SetDoubleAnalysisInput( ANALYSIS, name, [ val ] )
        if tw is not None:
            vsp.SetDoubleAnalysisInput( ANALYSIS, "WallTemp", [ tw ] )
        r = vsp.ExecAnalysis( ANALYSIS )
        cf, got = ( vsp.GetDoubleResults( r, n )[ 0 ] for n in ( "Comp_Cf", "Comp_Re" ) )
        vsp.DeleteAllResults()
        pres *= re / got
    assert abs( got / re - 1.0 ) < 1e-6, got
    return cf


def drag_between( mach, comp, re1, re2, te, tw ):
    """Average friction of the part of a plate between two Reynolds numbers."""
    d = [ re * tunnel( mach, comp, te, re, tw, first = False ) for re in ( re1, re2 ) ]
    return ( d[ 1 ] - d[ 0 ] ) / ( re2 - re1 )


def local( mach, comp, re_theta, te = None, tw = None ):
    """Local friction where the momentum thickness Reynolds number, Re Cf / 2, is re_theta."""
    re = 500.0 * re_theta
    for i in range( 30 ):
        ratio = 2.0 * re_theta / ( re * tunnel( mach, comp, te, re, tw, first = False ) )
        re *= ratio**1.15
        if abs( ratio - 1.0 ) < 1e-6:
            break
    assert abs( ratio - 1.0 ) < 1e-6, ratio
    return drag_between( mach, comp, re / 1.01, re * 1.01, te, tw )


def sweep( vals, fn ):
    """fn( value, first ) at each value, the geometry computed only the first time."""
    return np.array( [ fn( v, i == 0 ) for i, v in enumerate( vals ) ] )


# ---------------------------------------------------------------- layout

def axes( width, height = 3.4, left = 0.62 ):
    """A page-wide figure with one plot box width inches wide at its left; the rest is for the legend."""
    fig = plt.figure( figsize = ( fl.PAGE_W, height ) )
    ax = fig.add_axes( [ left / fl.PAGE_W, 0.45 / height, width / fl.PAGE_W, ( height - 0.55 ) / height ] )
    ax.grid( True, color = "#cccccc", lw = 0.4 )
    ax.set_axisbelow( True )
    for s in ax.spines.values():
        s.set_linewidth( 0.6 )
    return fig, ax


def legend( ax ):
    ax.legend( loc = "center left", bbox_to_anchor = ( 1.03, 0.5 ), frameon = False, handlelength = 3.6,
               borderaxespad = 0.0, labelspacing = 0.55 )


def save( fig, name ):
    path = os.path.join( OUT, "ParasiteDrag_" + name + ".png" )
    fig.savefig( path, dpi = DPI, metadata = { "Software": None } )
    plt.close( fig )
    print( "wrote", os.path.normpath( path ) )


# ---------------------------------------------------------------- figures

def laminar():
    fig, ax = axes( 4.4 )
    re = np.logspace( 4, 9, 101 )
    for i, p in enumerate( ( 0.0, 10.0, 25.0, 50.0, 100.0 ) ):
        plate( p )
        cf = sweep( re, lambda v, first: friction( v, first = first ) )
        ax.semilogx( re, 1e3 * cf, color = [ "k", PETROFF[ 0 ], PETROFF[ 6 ], PETROFF[ 4 ], PETROFF[ 2 ] ][ i ],
                     lw = 1.4, label = "%d%% laminar" % p )
    ax.set_xlim( 1e4, 1e9 )
    ax.set_ylim( 0, 14 )
    ax.set_xlabel( "Reynolds number, $Re$" )
    ax.set_ylabel( "$1000\\,C_f$" )
    legend( ax )
    save( fig, "laminar" )


# Name in the CSV file, name in the menu
SMOOTH = [ ( "Spalding Explicit Empirical Fit", "Explicit Fit of Spalding" ),
           ( "Spalding-Chi Explicit Empirical Fit", "Explicit Fit of Spalding-Chi" ),
           ( "Schoenherr Explicit Empirical Fit", "Explicit Fit of Schoenherr" ),
           ( "Schoenherr Implicit", "Implicit Schoenherr" ),
           ( "Karman-Schoenherr Implicit", "Implicit Karman-Schoenherr" ),
           ( "Blasius Power Law", "Power Law Blasius" ),
           ( "Low Reynolds Number Prandtl Power Law", "Power Law Prandtl Low Re" ),
           ( "Medium Reynolds Number Prandtl Power Law", "Power Law Prandtl Medium Re" ),
           ( "High Reynolds Number Prandtl Power Law", "Power Law Prandtl High Re" ),
           ( "Schlichting", "Schlichting" ),
           ( "Schultz-Grunow Schoenherr", "Schultz-Grunow Estimate of Schoenherr" ) ]


def smooth_lines( ax, difference ):
    """A line for each smooth equation, of 1000 Cf or of its difference from Implicit Karman-Schoenherr in percent."""
    vsp.VSPRenew()
    c = read_csv( vsp.WriteCfEqnCSVFile )
    base = c[ "Karman-Schoenherr Implicit" ]
    k = 0
    for key, name in SMOOTH:
        if key == "Karman-Schoenherr Implicit":
            style = dict( color = "k", lw = 1.8 )
        else:
            style = dict( color = PETROFF[ k ], lw = 1.4 )
            # The two implicit equations agree to 0.1 percent, so the second is dashed over the first
            if key == "Schoenherr Implicit":
                style.update( ls = LONG, zorder = 5 )
            k += 1
        y = 1e3 * c[ key ]
        if difference:
            y = 100.0 * ( c[ key ] / base - 1.0 )
        ax.semilogx( c[ "ReyIn" ], y, label = name, **style )
    ax.set_xlim( 1e5, 1e10 )
    ax.set_xlabel( "Reynolds number, $Re$" )
    legend( ax )


def turbulent():
    fig, ax = axes( 3.5, 3.8 )
    smooth_lines( ax, False )
    ax.set_ylim( 0, 8 )
    ax.set_ylabel( "$1000\\,C_f$" )
    save( fig, "turbulent" )


def difference():
    fig, ax = axes( 3.5, 3.8 )
    smooth_lines( ax, True )
    ax.set_ylim( -40, 20 )
    ax.set_ylabel( "Difference in $C_f$ (percent)" )
    save( fig, "difference" )


# Name in the menu, correction, color and dash, in the order of the menu.  A pair by one author shares its color
DASHDOT = ( 0, ( 6, 2, 1.2, 2 ) )
COMPS = [ ( "Van Driest II", vsp.CF_COMP_VAN_DRIEST_II, PETROFF[ 0 ], "-" ),
          ( "White-Christoph", vsp.CF_COMP_WHITE_CHRISTOPH, PETROFF[ 6 ], "-" ),
          ( "Spalding-Chi", vsp.CF_COMP_SPALDING_CHI, PETROFF[ 4 ], "-" ),
          ( "Sommer-Short T'", vsp.CF_COMP_SOMMER_SHORT, PETROFF[ 2 ], "-" ),
          ( "Eckert T*", vsp.CF_COMP_ECKERT, PETROFF[ 3 ], "-" ),
          ( "Eckert h*", vsp.CF_COMP_ECKERT_ENTHALPY, PETROFF[ 3 ], DASHDOT ),
          ( "Winter-Gaudet", vsp.CF_COMP_WINTER_GAUDET, PETROFF[ 9 ], LONG ),
          ( "Frankl-Voishel", vsp.CF_COMP_FRANKL_VOISHEL, PETROFF[ 1 ], LONG ),
          ( "Hoerner", vsp.CF_COMP_HOERNER, PETROFF[ 7 ], LONG ),
          ( "Hoerner Subsonic", vsp.CF_COMP_HOERNER_SUBSONIC, PETROFF[ 7 ], DASHDOT ),
          ( "Raymer", vsp.CF_COMP_RAYMER, PETROFF[ 5 ], LONG ),
          ( "General Dynamics Hypersonic", vsp.CF_COMP_GD_HYPERSONIC, PETROFF[ 8 ], LONG ) ]


def comp_lines( ax, top, step, fn, comps = COMPS ):
    """A line for each correction, of fn( Mach number, correction ), every step in Mach number up to top."""
    for name, comp, col, ls in comps:
        end = top
        if comp == vsp.CF_COMP_HOERNER_SUBSONIC:
            end = 1.0
        m = np.linspace( 0, end, round( end / step ) + 1 )
        ax.plot( m, [ fn( v, comp ) for v in m ], color = col, lw = 1.4, ls = ls, label = name )
    ax.set_xlabel( "Mach number, $M$" )


MARKERS = { "Chapman and Kester": "o", "Coles": "s", "Winter and Gaudet": "^", "Hakkinen": "v", "Goddard": "D" }


def symbols( ax, sets ):
    """The measurements over the lines: ( name, ( Mach number, value ) pairs ) for each set."""
    for name, data in sets:
        ax.plot( *zip( *data ), MARKERS[ name ], color = "k", ms = 5, mfc = "w", mew = 1.2, zorder = 6, label = name )


SLOW = 0.01


def measured():
    fig, ax = axes( 3.9, 3.8 )
    plate()
    cfi = tunnel( SLOW )
    comp_lines( ax, 5, 0.1, lambda m, comp: tunnel( max( m, SLOW ), comp, first = False ) / cfi )
    coles = [ ( m, cf / tunnel( m, re = re, first = False ) ) for m, re, cf in ms.COLES ]
    symbols( ax, ( ( "Chapman and Kester", ms.CHAPMAN_KESTER ), ( "Coles", coles ) ) )
    ax.set_xlim( 0, 5 )
    ax.set_ylim( 0, 1.0 )
    ax.set_ylabel( "$C_f\\,/\\,C_{f,i}$" )
    legend( ax )
    save( fig, "measured" )


def measured_local():
    fig, ax = axes( 3.9, 3.8 )
    plate()
    none = vsp.CF_COMP_NONE
    tunnel( SLOW )
    cfi = local( SLOW, none, 1e4 )
    comp_lines( ax, 5, 0.1, lambda m, comp: local( max( m, SLOW ), comp, 1e4 ) / cfi )
    symbols( ax, [ ( name, [ ( m, cf / local( m, none, rt ) ) for m, rt, cf in data ] )
                   for name, data in ( ( "Winter and Gaudet", ms.WINTER_GAUDET ), ( "Hakkinen", ms.HAKKINEN ),
                                       ( "Coles", ms.COLES_LOCAL ) ) ] )
    ax.set_xlim( 0, 5 )
    ax.set_ylim( 0, 1.2 )
    ax.set_ylabel( "Local $c_f\\,/\\,c_{f,i}$" )
    legend( ax )
    save( fig, "measured_local" )


# The corrections with a factor for rough friction
ROUGH = [ c for c in COMPS if c[ 1 ] in ( vsp.CF_COMP_HOERNER, vsp.CF_COMP_HOERNER_SUBSONIC ) ]


def measured_rough():
    """Only the methods for rough surfaces."""
    fig, ax = axes( 3.4 )
    plate( roughness = 1.0 / 500.0 )
    eq = vsp.CF_TURB_ROUGHNESS_SCHLICHTING_AVG
    flow = vsp.CF_TURB_ROUGHNESS_SCHLICHTING_AVG_FLOW_CORRECTION
    cfi = tunnel( SLOW, re = 8e6, turb = eq )
    comp_lines( ax, 5, 0.1, lambda m, comp: tunnel( max( m, SLOW ), comp, re = 8e6, turb = eq, first = False ) / cfi, ROUGH )
    m = np.linspace( 0, 5, 51 )
    ax.plot( m, [ tunnel( max( v, SLOW ), re = 8e6, turb = flow, first = False ) / cfi for v in m ], color = "k",
             lw = 1.4, label = "Roughness Schlichting Avg Compressible" )
    symbols( ax, ( ( "Goddard", ms.GODDARD ), ) )
    ax.set_xlim( 0, 5 )
    ax.set_ylim( 0, 1.0 )
    ax.set_ylabel( "Rough $C_f\\,/\\,C_{f,i}$" )
    legend( ax )
    save( fig, "measured_rough" )


def compressibility():
    m = np.linspace( 0, 7, 71 )
    fig, ax = axes( 3.9, 3.8 )
    plate()
    cfi = friction( 1e7 )
    comp_lines( ax, 7, 0.1, lambda v, comp: friction( 1e7, v, comp = comp, first = False ) / cfi )
    plate( 100.0 )
    lam0 = friction( 1e7 )
    lam = sweep( m, lambda v, first: friction( 1e7, v, comp = vsp.CF_COMP_VAN_DRIEST_II, first = first ) )
    ax.plot( m, lam / lam0, color = "k", lw = 1.4, label = "Laminar" )
    ax.set_xlim( 0, 7 )
    ax.set_ylim( 0, 1.0 )
    ax.set_ylabel( "$C_f\\,/\\,C_{f,i}$" )
    legend( ax )
    save( fig, "compressibility" )


def wall():
    te = 216.65
    ratio = np.linspace( 0.5, 10, 96 )
    fig, ax = axes( 4.4 )
    plate()
    cfi = friction( 1e7 )
    comp = vsp.CF_COMP_VAN_DRIEST_II
    for i, m in enumerate( ( 0.0, 2.0, 4.0, 6.0 ) ):
        col = [ "k", PETROFF[ 0 ], PETROFF[ 6 ], PETROFF[ 4 ] ][ i ]
        cf = sweep( ratio, lambda v, first: friction( 1e7, m, comp = comp, first = first, tw = v * te ) )
        ax.plot( ratio, cf / cfi, color = col, lw = 1.4, label = "$M = %d$" % m )
        ax.plot( 1.0 + 0.88 * 0.2 * m * m, friction( 1e7, m, comp = comp ) / cfi, "o", color = col, ms = 6, mec = "k", mew = 0.6,
                 clip_on = False, zorder = 6 )
    ax.plot( [], [], "o", color = "w", ms = 6, mec = "k", mew = 0.6, label = "Adiabatic wall" )
    ax.set_xlim( 0, 10 )
    ax.set_ylim( 0, 1.2 )
    ax.set_xlabel( "Wall temperature over air temperature, $T_w/T_e$" )
    ax.set_ylabel( "$C_f\\,/\\,C_{f,i}$" )
    legend( ax )
    save( fig, "wall" )


def enthalpy():
    m = np.linspace( 0, 20, 101 )
    fig, ax = axes( 4.2 )
    plate()
    cfi = friction( 1e7 )
    for name, comp, col in ( ( "Eckert h*", vsp.CF_COMP_ECKERT_ENTHALPY, PETROFF[ 0 ] ), ( "Eckert T*", vsp.CF_COMP_ECKERT, PETROFF[ 3 ] ) ):
        for tw, ls, wall_name in ( ( None, "-", "adiabatic" ), ( 300.0, LONG, "300 K" ) ):
            cf = sweep( m, lambda v, first: friction( 1e7, v, comp = comp, first = first, tw = tw ) )
            ax.plot( m, cf / cfi, color = col, lw = 1.4, ls = ls, label = "%s, %s wall" % ( name, wall_name ) )
    ax.set_xlim( 0, 20 )
    ax.set_xticks( range( 0, 21, 5 ) )
    ax.set_ylim( 0, 1.0 )
    ax.set_xlabel( "Mach number, $M$" )
    ax.set_ylabel( "$C_f\\,/\\,C_{f,i}$" )
    legend( ax )
    save( fig, "enthalpy" )


def roughness():
    """Low speed above, and Mach 2 below, where each roughness height has a line for each way to correct it."""
    re = np.logspace( 5, 10, 101 )
    height = 5.6
    box = ( height - 0.75 ) / 2.0
    fig = plt.figure( figsize = ( fl.PAGE_W, height ) )
    low, fast = ( fig.add_axes( [ 0.62 / fl.PAGE_W, y / height, 3.4 / fl.PAGE_W, box / height ] ) for y in ( 0.65 + box, 0.45 ) )
    avg = vsp.CF_TURB_ROUGHNESS_SCHLICHTING_AVG
    flow = vsp.CF_TURB_ROUGHNESS_SCHLICHTING_AVG_FLOW_CORRECTION
    hoerner = vsp.CF_COMP_HOERNER
    for lk, col in zip( ( 1e3, 1e4, 1e5, 1e6 ), ( PETROFF[ 2 ], PETROFF[ 6 ], PETROFF[ 0 ], PETROFF[ 4 ] ) ):
        plate( roughness = 1.0 / lk )
        cf = sweep( re, lambda v, first: friction( v, turb = avg, first = first ) )
        low.semilogx( re, 1e3 * cf, color = col, lw = 1.4, label = "$L_{ref}/k = 10^{%d}$" % round( np.log10( lk ) ) )
        cf = sweep( re, lambda v, first: friction( v, 2.0, avg, hoerner, first ) )
        fast.semilogx( re, 1e3 * cf, color = col, lw = 1.4 )
        cf = sweep( re, lambda v, first: friction( v, 2.0, flow, first = first ) )
        fast.semilogx( re, 1e3 * cf, color = col, lw = 1.4, ls = DASHDOT )
    plate()
    cf = sweep( re, lambda v, first: friction( v, first = first ) )
    low.semilogx( re, 1e3 * cf, color = "k", lw = 1.4, ls = LONG, label = "Smooth (Schlichting)" )
    cf = sweep( re, lambda v, first: friction( v, 2.0, comp = hoerner, first = first ) )
    fast.semilogx( re, 1e3 * cf, color = "k", lw = 1.4, ls = LONG )
    fast.plot( [], [], color = "k", lw = 1.4, label = "Roughness Schlichting Avg\nwith Hoerner" )
    fast.plot( [], [], color = "k", lw = 1.4, ls = DASHDOT, label = "Roughness Schlichting Avg\nCompressible" )
    fast.plot( [], [], color = "k", lw = 1.4, ls = LONG, label = "Smooth (Schlichting)\nwith Hoerner" )
    for ax, name in ( ( low, "Low speed" ), ( fast, "Mach 2" ) ):
        ax.grid( True, color = "#cccccc", lw = 0.4 )
        ax.set_axisbelow( True )
        for sp in ax.spines.values():
            sp.set_linewidth( 0.6 )
        ax.set_xlim( 1e5, 1e10 )
        ax.set_ylim( 0, 10 )
        ax.set_ylabel( "$1000\\,C_f$" )
        ax.text( 0.97, 0.93, name, transform = ax.transAxes, ha = "right", va = "center" )
        legend( ax )
    low.tick_params( labelbottom = False )
    fast.set_xlabel( "Reynolds number, $Re$" )
    save( fig, "roughness" )


def form_factors( rows, x, names ):
    """A form factor figure: one line for each ( name in the CSV file, name in the menu ), solid then dashed."""
    fig, ax = axes( 3.4, 3.8 )
    for i, ( key, name ) in enumerate( names ):
        ls = "-"
        if i >= len( PETROFF ):
            ls = LONG
        ax.plot( x, rows[ key ], color = PETROFF[ i % len( PETROFF ) ], ls = ls, lw = 1.4, label = name )
    ax.set_ylabel( "Form factor, $FF$" )
    legend( ax )
    return fig, ax


WING = [ ( "EDET Conventional", "EDET Conventional" ), ( "EDET Advanced", "EDET Advanced" ), ( "Hoerner", "Hoerner" ),
         ( "Covert", "Covert" ), ( "Shevell", "Shevell" ), ( "Kroo", "Kroo" ), ( "Torenbeek", "Torenbeek" ),
         ( "DATCOM", "DATCOM" ), ( "Schemensky 6 Series AF", "Schemensky 6 Series AF" ),
         ( "Schemensky 4 Series AF", "Schemensky 4 Series AF" ), ( "Jenkinson Wing", "Jenkinson Wing" ),
         ( "Jenkinson Tail", "Jenkinson Tail" ) ]

BODY = [ ( "Schemensky/DATCOM/RAND Fuselage", "Schemensky DATCOM RAND Fuselage" ),
         ( "Schemensky/DATCOM/RAND Nacelle", "Schemensky DATCOM RAND Nacelle" ),
         ( "Hoerner Streamlined Body", "Hoerner Streamlined Body" ), ( "Torenbeek", "Torenbeek" ), ( "Shevell", "Shevell" ),
         ( "Covert", "Covert" ), ( "Jenkinson Fuselage", "Jenkinson Fuselage" ),
         ( "Jenkinson Wing Nacelle", "Jenkinson Wing Mounted Nacelle" ),
         ( "Jenkinson Aft Fuse Nacelle", "Jenkinson Aft Fuse Mounted Nacelle" ) ]


def wing_ff():
    vsp.VSPRenew()
    c = read_csv( vsp.WriteWingFFCSVFile )
    fig, ax = form_factors( c, c[ "T_C" ], WING )
    ax.set_xlim( 0, 0.2 )
    ax.set_ylim( 1.0, 2.2 )
    ax.set_xlabel( "Thickness ratio, $t/c$" )
    save( fig, "wing_ff" )


def body_ff():
    vsp.VSPRenew()
    vsp.Update()
    plate()
    friction( 1e7 )          # leaves the flow at Mach 0
    c = read_csv( vsp.WriteBodyFFCSVFile )
    dol = c[ "D_L" ][ 1: ]
    c = { k: v[ 1: ] for k, v in c.items() }
    fig, ax = form_factors( c, 1.0 / dol, BODY )
    ax.set_xlim( 4, 20 )
    ax.set_ylim( 1.0, 2.0 )
    ax.set_xlabel( "Fineness ratio, $l/d$" )
    save( fig, "body_ff" )


def atmosphere():
    ft = np.linspace( 0, 100000, 201 )
    fig, ax = axes( 4.4 )
    for name, model, col, ls in ( ( "US Standard 1976", vsp.ATMOS_TYPE_US_STANDARD_1976, PETROFF[ 0 ], "-" ),
                                  ( "USAF 1966", vsp.ATMOS_TYPE_HERRINGTON_1966, PETROFF[ 2 ], LONG ) ):
        t = [ vsp.CalcAtmosphere( 0.3048 * h, 0.0, model )[ 0 ] for h in ft ]
        ax.plot( t, ft / 1000.0, color = col, ls = ls, lw = 1.4, label = name )
    ax.set_xlim( 210, 290 )
    ax.set_ylim( 0, 100 )
    ax.set_xlabel( "Temperature (K)" )
    ax.set_ylabel( "Altitude (1000 ft)" )
    legend( ax )
    save( fig, "atmosphere" )


FIGS = [ laminar, turbulent, difference, roughness, compressibility, wall, enthalpy, measured, measured_local,
         measured_rough, wing_ff, body_ff, atmosphere ]


if __name__ == "__main__":
    fl.style()
    names = sys.argv[ 1: ]
    for f in FIGS:
        if not names or f.__name__ in names:
            f()
