"""Check the equations, defaults and example of ParasiteDrag.md against the openvsp module.

    <build>/venv/bin/python verify.py      # prints PASS or FAIL for each statement; exits 1 if any failed

Names of functions as arguments run only those.

The equations here are written out from the page, not taken from the program, except the equilibrium air of Eckert h*.
"""

import io
import os
import re
import shutil
import sys
import tempfile
from contextlib import redirect_stdout
from functools import lru_cache
from math import asin, cos, exp, log, log10, pi, radians, sqrt

import numpy as np
from scipy.optimize import brentq

HERE = os.path.dirname( os.path.abspath( __file__ ) )

# openvsp reads the custom components of the current folder when it is imported
START = tempfile.TemporaryDirectory()
os.makedirs( os.path.join( START.name, "CustomScripts" ) )
shutil.copy( os.path.join( HERE, "..", "..", "..", "..", "examples", "CustomScripts", "Seat.vsppart" ),
             os.path.join( START.name, "CustomScripts" ) )
os.chdir( START.name )

import measurements as ms                                       # noqa: E402
import parasitedrag_figs as pf                                  # noqa: E402
from parasitedrag_figs import ANALYSIS, vsp                     # noqa: E402

PAGE = os.path.join( HERE, "..", "..", "ParasiteDrag.md" )
FAILED = []


def check( ok, what ):
    if ok:
        print( "PASS  " + what )
    else:
        print( "FAIL  " + what )
        FAILED.append( what )


def close( a, b, tol = 1e-6 ):
    return abs( a - b ) <= tol * max( abs( a ), abs( b ), 1e-12 )


def run( ints = {}, dbls = {}, strs = {} ):
    vsp.SetAnalysisInputDefaults( ANALYSIS )
    for k, v in ints.items():
        vsp.SetIntAnalysisInput( ANALYSIS, k, [ v ] )
    for k, v in dbls.items():
        vsp.SetDoubleAnalysisInput( ANALYSIS, k, [ v ] )
    for k, v in strs.items():
        vsp.SetStringAnalysisInput( ANALYSIS, k, [ v ] )
    return vsp.ExecAnalysis( ANALYSIS )


def res( r, name, i = 0 ):
    return vsp.GetDoubleResults( r, name )[ i ]


def drop_errors():
    """Empty the error stack; returns how many were on it."""
    mgr = vsp.ErrorMgrSingleton.getInstance()
    n = mgr.GetNumTotalErrors()
    while mgr.GetNumTotalErrors() > 0:
        mgr.PopLastError()
    return n


def props( gid, name, val = None ):
    if val is not None:
        vsp.SetParmVal( gid, name, "ParasiteDragProps", val )
    return vsp.GetParmVal( gid, name, "ParasiteDragProps" )


# ---------------------------------------------------------------- friction

SMOOTH = {
    vsp.CF_TURB_EXPLICIT_FIT_SPALDING: lambda re: 0.523 / log( 0.06 * re ) ** 2,
    vsp.CF_TURB_EXPLICIT_FIT_SPALDING_CHI: lambda re: 0.430 / log10( re ) ** 2.56,
    vsp.CF_TURB_EXPLICIT_FIT_SCHOENHERR: lambda re: ( 3.46 * log10( re ) - 5.6 ) ** -2,
    vsp.CF_TURB_POWER_LAW_BLASIUS: lambda re: 0.072 / re ** 0.2,
    vsp.CF_TURB_POWER_LAW_PRANDTL_LOW_RE: lambda re: 0.074 / re ** 0.2,
    vsp.CF_TURB_POWER_LAW_PRANDTL_MEDIUM_RE: lambda re: 0.0315 / re ** ( 1.0 / 7.0 ),
    vsp.CF_TURB_POWER_LAW_PRANDTL_HIGH_RE: lambda re: 0.0725 / re ** 0.2,
    vsp.CF_TURB_SCHLICHTING_COMPRESSIBLE: lambda re: 0.455 / log10( re ) ** 2.58,
    vsp.CF_TURB_SCHULTZ_GRUNOW_SCHOENHERR: lambda re: 0.427 / ( log10( re ) - 0.407 ) ** 2.64,
}
SCHLICHTING = SMOOTH[ vsp.CF_TURB_SCHLICHTING_COMPRESSIBLE ]
TE = 216.65


def lam( re ):
    return 1.32824 / sqrt( re )


def mu( t ):
    return 1.458e-6 * t ** 1.5 / ( t + 110.4 )


COMPS = range( vsp.CF_COMP_NONE, vsp.CF_COMP_HOERNER + 1 )
WALL = ( vsp.CF_COMP_VAN_DRIEST_II, vsp.CF_COMP_WHITE_CHRISTOPH, vsp.CF_COMP_SPALDING_CHI, vsp.CF_COMP_SOMMER_SHORT,
         vsp.CF_COMP_ECKERT, vsp.CF_COMP_ECKERT_ENTHALPY )


# Air in chemical equilibrium: molar mass, vibration temperature, rotation temperature times symmetry number, enthalpy of
# formation at 0 K, electronic levels, and viscosity constants
GAS = { "N2": ( 28.0134e-3, 3393.0, 5.76, 0.0, ( ( 1, 0 ), ), ( 0.0203, 0.4329, -11.8153 ) ),
        "O2": ( 31.9988e-3, 2273.0, 4.16, 0.0, ( ( 3, 0 ), ( 2, 11392 ), ( 1, 18985 ) ), ( 0.0484, -0.1455, -8.9231 ) ),
        "NO": ( 30.0061e-3, 2739.0, 2.45, 89775.0, ( ( 2, 0 ), ( 2, 174 ) ), ( 0.0452, -0.0609, -9.4596 ) ),
        "N": ( 14.0067e-3, None, None, 470820.0, ( ( 4, 0 ), ( 10, 27664 ), ( 6, 41495 ) ), ( 0.0120, 0.5930, -12.3805 ) ),
        "O": ( 15.9994e-3, None, None, 246790.0, ( ( 5, 0 ), ( 3, 228 ), ( 1, 326 ), ( 5, 22830 ), ( 1, 48621 ) ),
               ( 0.0205, 0.4257, -11.5803 ) ) }
RU, KB, HP = 8.314462618, 1.380649e-23, 6.62607015e-34
P20 = 5474.9


@lru_cache( maxsize = None )
def air( t, p ):
    """Enthalpy, density and viscosity of equilibrium air at K and Pa."""
    lq, h = {}, {}
    for s, ( mm, tv, tr, hf, el, _ ) in GAS.items():
        q = sum( g * exp( -e / t ) for g, e in el )
        h[ s ] = hf + RU * t * ( 2.5 + sum( g * e / t * exp( -e / t ) for g, e in el ) / q )
        lq[ s ] = 1.5 * log( 2 * pi * mm * KB / RU * KB * t / HP**2 ) + log( KB * t ) + log( q ) - hf / RU / t
        if tv:
            h[ s ] += RU * t * ( 1.0 + tv / t / ( exp( tv / t ) - 1.0 ) )
            lq[ s ] += log( t / tr / ( 1.0 - exp( -tv / t ) ) )
    ko, kn = ( exp( lq[ a ] - 0.5 * lq[ a + "2" ] ) for a in "ON" )
    kx = exp( lq[ "NO" ] - 0.5 * lq[ "O2" ] - 0.5 * lq[ "N2" ] )

    def parts( a ):
        k, rest = kx * a + kn, max( p - a * a - ko * a, 0.0 )
        b = 2.0 * rest / ( k + sqrt( k * k + 4.0 * rest ) )
        return { "N2": b * b, "O2": a * a, "NO": kx * a * b, "N": kn * b, "O": ko * a }

    def excess( a ):
        x = parts( a )
        return 0.79 * ( 2 * x[ "O2" ] + x[ "NO" ] + x[ "O" ] ) - 0.21 * ( 2 * x[ "N2" ] + x[ "NO" ] + x[ "N" ] )

    top = 0.5 * ( sqrt( ko * ko + 4 * p ) - ko )
    x = { s: v / p for s, v in parts( brentq( excess, 0.0, top * ( 1 - 1e-12 ), xtol = 1e-13 ) ).items() }
    mm = sum( x[ s ] * GAS[ s ][ 0 ] for s in x )
    visc = mu( t )
    if t > 1000.0:
        v = { s: 0.1 * exp( c ) * t ** ( a * log( t ) + b ) for s, ( a, b, c ) in ( ( s, GAS[ s ][ 5 ] ) for s in x ) }
        mix = 0.0
        for i in x:
            mix += x[ i ] * v[ i ] / sum( x[ j ] * ( 1 + sqrt( v[ i ] / v[ j ] ) * ( GAS[ j ][ 0 ] / GAS[ i ][ 0 ] ) ** 0.25 ) ** 2
                                          / sqrt( 8 * ( 1 + GAS[ i ][ 0 ] / GAS[ j ][ 0 ] ) ) for j in x )
        visc = max( visc, mix )
    return sum( x[ s ] * h[ s ] for s in x ) / mm, p * mm / RU / t, visc


def air_temp( h, p ):
    return brentq( lambda t: air( t, p )[ 0 ] - h, 60.0, 20000.0, xtol = 1e-9, rtol = 1e-13 )


def enthalpy_ratios( m, te, g, tw, r, p = P20 ):
    """Density and viscosity at the reference enthalpy over the freestream's, and the adiabatic wall's temperature."""
    he, rho, visc = air( te, p )
    ke = 0.5 * m * m * g * RU / ( 0.79 * GAS[ "N2" ][ 0 ] + 0.21 * GAS[ "O2" ][ 0 ] ) * te
    hw = he + r * ke
    aw = air_temp( hw, p )
    if tw is not None:
        hw = air( tw, p )[ 0 ]
    star = air( air_temp( 0.5 * ( he + hw ) + 0.22 * r * ke, p ), p )
    return star[ 1 ] / rho, star[ 2 ] / visc, aw


def factors( comp, m, te = TE, g = 1.4, tw = None ):
    """F_c, F_Rx and the factor on the laminar friction; the wall is adiabatic without a tw."""
    k = ( g - 1.0 ) / 2.0 * m * m
    if comp == vsp.CF_COMP_NONE:
        return 1.0, 1.0, 1.0
    if comp == vsp.CF_COMP_ECKERT_ENTHALPY:
        rho, visc, _ = enthalpy_ratios( m, te, g, tw, 0.89 )
        rho_l, visc_l, _ = enthalpy_ratios( m, te, g, tw, sqrt( 0.72 ) )
        return 1.0 / rho, rho / visc, sqrt( rho_l * visc_l )
    r = 0.89
    if comp == vsp.CF_COMP_VAN_DRIEST_II:
        r = 0.88
    aw = 1.0 + r * k
    w, wl = aw, 1.0 + sqrt( 0.72 ) * k
    if tw is not None and comp in WALL:
        w = wl = tw / te
    frx = 1.0
    if comp in ( vsp.CF_COMP_VAN_DRIEST_II, vsp.CF_COMP_SPALDING_CHI ):
        a2, b = ( aw - 1.0 ) / w, aw / w - 1.0
        d = sqrt( 4.0 * a2 + b * b )
        fc = ( aw - 1.0 ) / ( asin( ( 2.0 * a2 - b ) / d ) + asin( b / d ) ) ** 2
        if comp == vsp.CF_COMP_VAN_DRIEST_II:
            frx = mu( te ) / mu( w * te ) / fc
        else:
            frx = aw ** 0.772 * w ** -1.474 / fc
    elif comp == vsp.CF_COMP_WHITE_CHRISTOPH:
        f = ( 1.0 + 0.22 * r * k / w ) / ( 1.0 + 0.3 * ( aw / w - 1.0 ) )
        fc = w / f ** 2
        frx = f / w * mu( te ) / mu( w * te )
    elif comp in ( vsp.CF_COMP_SOMMER_SHORT, vsp.CF_COMP_ECKERT ):
        fc = 1.0 + 0.035 * m * m + 0.45 * ( w - 1.0 )
        if comp == vsp.CF_COMP_ECKERT:
            fc = 0.5 + 0.039 * m * m + 0.5 * w
        frx = mu( te ) / mu( fc * te ) / fc
    elif comp == vsp.CF_COMP_HOERNER:
        return ( 1.0 + 0.15 * m * m ) ** 0.58, 1.0, ( 1.0 + 0.045 * m * m ) ** -0.25
    elif comp == vsp.CF_COMP_WINTER_GAUDET:
        fc = sqrt( 1.0 + 0.2 * m * m )
        frx = ( 1.0 + 0.056 * m * m ) / fc
    elif comp == vsp.CF_COMP_FRANKL_VOISHEL:
        fc = ( 1.0 + k ) ** 0.467
    elif comp == vsp.CF_COMP_RAYMER:
        fc = ( 1.0 + 0.144 * m * m ) ** 0.65
    else:
        fc = ( 1.0 + 0.1296 * m * m ) ** 0.648
    ts = 0.5 + 0.039 * m * m + 0.5 * wl
    return fc, frx, sqrt( mu( ts * te ) / mu( te ) / ts )


def friction():
    pf.plate()
    ok = all( close( pf.friction( re, turb = eq ), fn( re ) ) for eq, fn in SMOOTH.items() for re in ( 1e6, 1e7, 1e9 ) )
    check( ok, "the explicit turbulent equations" )
    ok = True
    for re in ( 1e6, 1e7, 1e9 ):
        cf = pf.friction( re, turb = vsp.CF_TURB_IMPLICIT_SCHOENHERR )
        ok &= close( sqrt( cf ) * log10( re * cf ), 0.242 )
        cf = pf.friction( re, turb = vsp.CF_TURB_IMPLICIT_KARMAN_SCHOENHERR )
        ok &= close( 4.13 * sqrt( cf ) * log10( re * cf ), 1.0 )
    check( ok, "the implicit turbulent equations" )

    check( close( pf.friction( 5000.0 ), lam( 5000.0 ) ), "turbulent friction is never below the laminar" )

    pf.plate( 25.0 )
    ok = all( close( pf.friction( re ), SCHLICHTING( re ) - 0.25 * SCHLICHTING( 0.25 * re ) + 0.25 * lam( 0.25 * re ) )
              for re in ( 1e6, 1e8 ) )
    check( ok, "friction with a laminar run" )
    pf.plate( 100.0 )
    check( close( pf.friction( 1e7 ), lam( 1e7 ) ), "100% laminar is all laminar" )
    pf.plate( 1.0 )
    check( close( pf.friction( 5e4 ), SCHLICHTING( 5e4 ) ), "a laminar run at Re 500 is ignored" )


def roughness():
    rough = ( 1.89 + 1.62 * log10( 1e4 ) ) ** -2.5
    eq = vsp.CF_TURB_ROUGHNESS_SCHLICHTING_AVG
    flow = vsp.CF_TURB_ROUGHNESS_SCHLICHTING_AVG_FLOW_CORRECTION
    pf.plate( roughness = 1e-4 )
    check( close( pf.friction( 1e8, turb = eq ), rough ), "the rough equation" )
    check( close( pf.friction( 1e5, turb = eq ), SCHLICHTING( 1e5 ) ), "a rough surface has at least the smooth friction" )
    once = rough / ( 1.0 + 0.2 * 4.0 ) ** 0.467
    ok = all( close( pf.friction( 1e8, 2.0, flow, c ), once ) for c in COMPS )
    check( ok, "Roughness Schlichting Avg Compressible is corrected once whatever Compressibility is" )
    ok = all( close( pf.friction( 1e8, 2.0, eq, c ), rough / factors( c, 2.0 )[ 0 ] ) for c in COMPS if c != vsp.CF_COMP_HOERNER )
    check( ok, "a correction divides the rough friction by F_c" )
    ok = close( pf.friction( 1e8, 2.0, eq, vsp.CF_COMP_HOERNER ), rough / 1.6 ** 1.16 )
    ok &= close( pf.friction( 1e8, 0.8, eq, vsp.CF_COMP_HOERNER_SUBSONIC ), rough * ( 1.0 - 0.12 * 0.64 ) )
    check( ok, "Hoerner's rough factors" )
    smooth = SCHLICHTING( 1e6 ) / ( 1.0 + 0.15 * 25.0 ) ** 0.58
    check( close( pf.friction( 1e6, 5.0, eq, vsp.CF_COMP_HOERNER ), smooth ), "corrected rough friction is at least the smooth" )
    pf.plate()
    check( close( pf.friction( 1e7, turb = eq ), SCHLICHTING( 1e7 ) ), "k = 0 is the Schlichting equation" )
    smooth = pf.friction( 2e7 )
    more = []
    for k in ( 2e-6, 5e-6, 2e-5, 2e-4 ):
        pf.plate( roughness = k / 4.0 )
        more.append( round( 100 * ( pf.friction( 2e7, turb = eq ) / smooth - 1.0 ) ) )
    pf.plate()
    check( round( smooth, 4 ) == 0.0027 and more == [ 0, 0, 4, 59 ], "the example of a 4 m chord: %.4f %s" % ( smooth, more ) )


def compressibility():
    ratios = {}
    pf.plate()
    ok = True
    for c in COMPS:
        for m in ( 0.5, 0.8, 2.0, 3.0, 7.0 ):
            for eq, fn in SMOOTH.items():
                fc, frx, _ = factors( c, m )
                ok &= close( pf.friction( 1e7, m, eq, c ), fn( 1e7 * frx ) / fc )
            ratios[ c, m ] = pf.friction( 1e7, m, comp = c ) / SCHLICHTING( 1e7 )
    check( ok, "the corrections of every explicit turbulent equation" )
    vd = [ 100.0 * ( 1.0 - ratios[ vsp.CF_COMP_VAN_DRIEST_II, m ] ) for m in ( 0.5, 0.8, 2.0 ) ]
    check( np.all( np.abs( np.subtract( vd, [ 2, 5, 20 ] ) ) < [ 0.5, 0.7, 1.5 ] ), "friction falls about 2, 5, 20 percent: %.1f %.1f %.1f" % tuple( vd ) )

    v = [ ratios[ c, 2.0 ] for c in COMPS[ 1: ] ]
    check( 0.06 < 1.0 - min( v ) / max( v ) < 0.085, "the corrections agree within about 8 percent at Mach 2" )
    v = [ ratios[ c, 7.0 ] for c in COMPS[ 1: ] ]
    check( abs( min( v ) - 0.25 ) < 0.005 and abs( max( v ) - 0.33 ) < 0.005,
           "the corrections at Mach 7 are 25 to 33 percent: %.3f to %.3f" % ( min( v ), max( v ) ) )

    pf.plate( 100.0 )
    ok = all( close( pf.friction( 1e6, 2.0, comp = c ), lam( 1e6 ) * factors( c, 2.0 )[ 2 ] ) for c in COMPS )
    check( ok, "the laminar correction" )

    sub = vsp.CF_COMP_HOERNER_SUBSONIC
    ok = close( pf.friction( 1e6, 0.8, comp = sub ), lam( 1e6 ) )
    pf.plate()
    ok &= close( pf.friction( 1e7, 0.8, comp = sub ), SCHLICHTING( 1e7 ) * ( 1.0 - 0.09 * 0.64 ) )
    drop_errors()
    pf.friction( 1e7, 1.0, comp = sub )
    ok &= drop_errors() == 0
    pf.friction( 1e7, 1.01, comp = sub )
    check( ok and drop_errors() == 1, "Hoerner Subsonic, an error above Mach 1" )

    worst = 0.0
    for c in COMPS[ 1: ]:
        base = SCHLICHTING( 1e7 * factors( c, 2.0 )[ 1 ] ) / factors( c, 2.0 )[ 0 ]
        for te in ( 200.0, 310.0 ):
            fc, frx, _ = factors( c, 2.0, te )
            worst = max( worst, abs( SCHLICHTING( 1e7 * frx ) / fc / base - 1.0 ) )
    check( worst < 0.01, "the air temperature changes friction under 1 percent at Mach 2: %.2f" % ( 100 * worst ) )


def wall():
    pf.plate()
    cases = [ ( m, tw ) for m in ( 0.5, 3.0, 6.0 ) for tw in ( 150.0, 500.0, 1200.0 ) ]
    ok = True
    for c in WALL:
        for m, tw in cases:
            fc, frx, _ = factors( c, m, tw = tw )
            ok &= close( pf.friction( 1e7, m, comp = c, tw = tw ), SCHLICHTING( 1e7 * frx ) / fc )
    check( ok, "the corrections with a wall temperature" )
    ok = all( pf.friction( 1e7, 3.0, comp = c, tw = 1200.0 ) == pf.friction( 1e7, 3.0, comp = c ) for c in COMPS if c not in WALL )
    check( ok, "Wall T has no effect with the other corrections" )
    ok = all( pf.friction( 1e7, 0.0, comp = c, tw = 150.0 ) > SCHLICHTING( 1e7 ) > pf.friction( 1e7, 0.0, comp = c, tw = 400.0 )
              for c in WALL )
    check( ok, "a cold wall has more friction and a hot one less, at Mach 0 too" )

    pf.plate( 100.0 )
    ok = all( close( pf.friction( 1e6, m, comp = c, tw = tw ), lam( 1e6 ) * factors( c, m, tw = tw )[ 2 ] ) for c in WALL
              for m, tw in cases )
    check( ok, "the laminar correction with a wall temperature" )


def enthalpy():
    """What the page says of Eckert h*."""
    pf.plate()
    h, t = vsp.CF_COMP_ECKERT_ENTHALPY, vsp.CF_COMP_ECKERT
    ok = all( close( pf.friction( 1e7, m, comp = h, tw = tw ), SCHLICHTING( 1e7 * frx ) / fc ) for m in ( 10.0, 15.0, 20.0 )
              for tw in ( None, 300.0, 2000.0 ) for fc, frx, _ in ( factors( h, m, tw = tw ), ) )
    check( ok, "Eckert h* up to Mach 20" )
    worst = max( abs( pf.friction( 1e7, m, comp = h, tw = tw ) / pf.friction( 1e7, m, comp = t, tw = tw ) - 1.0 )
                 for m in ( 1.0, 2.0, 3.0, 4.0 ) for tw in ( None, 300.0, 1000.0 ) )
    check( worst < 0.02, "h* is within 2 percent of T* up to Mach 4: %.2f" % ( 100 * worst ) )
    more = [ 100 * ( pf.friction( 1e7, 10.0, comp = h, tw = tw ) / pf.friction( 1e7, 10.0, comp = t, tw = tw ) - 1.0 ) for tw in ( None, 300.0 ) ]
    check( np.allclose( more, [ 17, 3 ], atol = 0.6 ), "h* is 17 and 3 percent over T* at Mach 10: %.1f %.1f" % tuple( more ) )
    aw = enthalpy_ratios( 10.0, TE, 1.4, None, 0.89 )[ 2 ]
    check( abs( aw - 2800 ) < 50 and abs( TE * ( 1 + 0.89 * 20 ) - 4100 ) < 50, "the adiabatic wall at Mach 10: %.0f K" % aw )

    def cf( m, p, tw ):
        rho, visc, _ = enthalpy_ratios( m, TE, 1.4, tw, 0.89, p )
        return rho * SCHLICHTING( 1e7 * rho / visc )

    worst = [ max( abs( cf( m, p, tw ) / cf( m, P20, tw ) - 1.0 ) for p in ( 22600.0, 1000.0, 100.0 ) for tw in ( None, 300.0, 1000.0 ) )
              for m in ( 5.0, 8.0, 12.0, 15.0, 20.0 ) ]
    check( max( worst[ :2 ] ) < 0.005 and max( worst ) < 0.07, "the pressure's effect at Mach 5, 8, 12, 15, 20: %s percent" % [ round( 100 * w, 1 ) for w in worst ] )


def page_table( first ):
    """The rows of whole percents of the page's table whose first data column is headed first, by name."""
    rows = {}
    lines = iter( open( PAGE ).read().split( "\n" ) )
    for line in lines:
        if line.startswith( "| Correction" ) and first in line:
            next( lines )
            for line in lines:
                if not line.startswith( "|" ):
                    break
                cells = [ c.strip() for c in line.strip( "|" ).split( "|" ) ]
                rows[ cells[ 0 ] ] = [ c.rstrip( "%" ) for c in cells[ 1: ] ]
    return rows


def show_table( heads, off ):
    print( "| %-27s | %s |" % ( "Correction", " | ".join( heads ) ) )
    for n, v in off.items():
        print( "| %-27s | %s |" % ( n, " | ".join( ( "%s%%" % x ).replace( "-%", "-" ).ljust( len( h ) ) for h, x in zip( heads, v ) ) ) )


def measured():
    """The comparisons with measurements."""
    pf.plate()
    pf.tunnel( 1.0 )

    def ks( re ):
        return brentq( lambda c: 4.13 * sqrt( c ) * log10( re * c ) - 1.0, 1e-5, 0.05 )

    def mean( v ):
        return 100.0 * ( np.mean( v ) - 1.0 )

    def average( data ):
        return lambda c: [ pf.tunnel( m, c, re = re, first = False ) / cf for m, re, cf in data ]

    def local( data ):
        return lambda c: [ pf.local( m, c, rt ) / cf for m, rt, cf in data ]

    def both( mach ):
        a = [ d for d in ms.COLES if abs( d[ 0 ] - mach ) < 0.1 ]
        b = [ d for d in ms.COLES_LOCAL if abs( d[ 0 ] - mach ) < 0.1 ]
        return lambda c: average( a )( c ) + local( b )( c )

    ck = [ ( m, 1e7, r * pf.tunnel( m ) ) for m, r in ms.CHAPMAN_KESTER if m > 1.0 ]
    cols = [ ( "Winter and Gaudet, Mach 0.4 to 0.8", local( [ d for d in ms.WINTER_GAUDET if 0.3 < d[ 0 ] < 1.0 ] ) ),
             ( "Winter and Gaudet, Mach 1.4 to 2.8", local( [ d for d in ms.WINTER_GAUDET if d[ 0 ] > 1.0 ] ) ),
             ( "Hakkinen, Mach 1.5 to 1.75", local( ms.HAKKINEN ) ),
             ( "Chapman and Kester, Mach 2 to 3.6", average( ck ) ),
             ( "Coles, Mach 2.6", both( 2.6 ) ), ( "Coles, Mach 3.7", both( 3.7 ) ), ( "Coles, Mach 4.5", both( 4.5 ) ) ]
    raw = {}
    for name, comp, _, _ in pf.COMPS:
        raw[ name ] = [ fn( comp ) for h, fn in cols if comp != vsp.CF_COMP_HOERNER_SUBSONIC or "0.8" in h ]
    off = { n: [ "%d" % round( mean( v ) ) for v in o ] for n, o in raw.items() }
    off[ "Hoerner Subsonic" ] += [ "-" ] * 6
    show_table( [ h for h, _ in cols ], off )
    page = page_table( "Winter and Gaudet" )
    check( page == off, "the table of differences without heat transfer %s" % [ n for n in off if page.get( n ) != off[ n ] ] )
    vd = "Van Driest II"
    far = { n: max( abs( mean( v ) ) for v in o ) for n, o in raw.items() if n != "Hoerner Subsonic" }
    print( "      farthest column of each:", far )
    check( min( far, key = far.get ) == vd, "Van Driest II's worst set is the best of all the corrections" )
    slow = [ ( m, 1e7, x * pf.tunnel( m ) ) for m, x in ms.CHAPMAN_KESTER if m < 1.0 ]
    all_vd = [ x for v in raw[ vd ] for x in v ] + average( slow )( vsp.CF_COMP_VAN_DRIEST_II )
    check( max( abs( x - 1.0 ) for x in all_vd ) < 0.095, "Van Driest II is within 9 percent of every measurement" )
    low = [ pf.local( m, vsp.CF_COMP_NONE, rt ) / cf for m, rt, cf in ms.WINTER_GAUDET if m < 0.3 ]
    check( max( abs( x - 1.0 ) for x in low ) < 0.025, "the low-speed friction at Mach 0.2: %.3f to %.3f" % ( min( low ), max( low ) ) )

    def cold( data ):
        return lambda c: [ pf.local( m, c, rt, te / 1.8, tw / 1.8 ) / cf for m, rt, tw, te, cf in data ]

    def between( data ):
        return lambda c: [ pf.drag_between( m, c, a, b, 530 / 1.8 / tr, 530 / 1.8 ) / cf for m, tr, a, b, cf in data ]

    cols = [ ( "Sommer and Short, Mach 2.8 to 3.8", between( ms.SOMMER_SHORT[ : 4 ] ) ),
             ( "Sommer and Short, Mach 5.6 to 7", between( ms.SOMMER_SHORT[ 4: ] ) ),
             ( "Hopkins, plates, Mach 6.5 to 7.4", cold( ms.HOPKINS_PLATE ) ),
             ( "Hopkins, tunnel wall, Mach 7.4", cold( ms.HOPKINS_WALL ) ) ]
    raw = { name: [ fn( comp ) for _, fn in cols ] for name, comp, _, _ in pf.COMPS if comp in WALL }
    off = { n: [ "%d" % round( mean( v ) ) for v in o ] for n, o in raw.items() }
    show_table( [ h for h, _ in cols ], off )
    page = page_table( "Sommer and Short" )
    near = { n: max( abs( mean( v ) ) for v in o[ 1: ] ) for n, o in raw.items() }
    check( min( near, key = near.get ) == vd, "Van Driest II is the closest from Mach 5.6 to 7.4 %s" % { n: round( x, 1 ) for n, x in near.items() } )
    drop = [ int( o[ 1 ] ) - int( x ) for o in off.values() for x in o[ 2: ] ]
    check( ( min( drop ), max( drop ) ) == ( 10, 37 ), "the two sources near Mach 7 differ by %d to %d points" % ( min( drop ), max( drop ) ) )
    check( page == off, "the table of differences on cold walls %s" % [ n for n in off if page.get( n ) != off[ n ] ] )

    pf.plate( roughness = 1.0 / 500.0 )
    eq = vsp.CF_TURB_ROUGHNESS_SCHLICHTING_AVG
    cfi = pf.tunnel( pf.SLOW, re = 8e6, turb = eq )
    fast = [ d for d in ms.GODDARD if d[ 0 ] > 1.0 ]
    flow = vsp.CF_TURB_ROUGHNESS_SCHLICHTING_AVG_FLOW_CORRECTION
    hoerner, avg = ( [ 100 * pf.tunnel( m, c, re = 8e6, turb = t, first = False ) / cfi / r - 100 for m, r in fast ]
                     for t, c in ( ( eq, vsp.CF_COMP_HOERNER ), ( flow, vsp.CF_COMP_NONE ) ) )
    check( max( abs( x ) for x in hoerner ) < 11.5, "Hoerner is within 11 percent on rough surfaces" )
    lo, hi = min( avg ), max( avg )
    check( round( lo ) == 33 and round( hi ) == 112, "Roughness Schlichting Avg Compressible is 33 to 112 percent high: %.1f %.1f" % ( lo, hi ) )
    got = [ sorted( { round( 100 * r ) for m, r in data if abs( m - mach ) < 0.02 } ) for data, mach in
            ( ( ms.GODDARD, 1.98 ), ( ms.CHAPMAN_KESTER, 1.99 ), ( ms.GODDARD, 3.7 ), ( ms.CHAPMAN_KESTER, 3.6 ) ) ]
    check( got == [ [ 57 ], [ 76 ], [ 29, 31 ], [ 55 ] ], "the measured fall in rough and smooth friction %s" % got )
    others = [ c for _, c, _, _ in pf.COMPS if c not in ( vsp.CF_COMP_HOERNER, vsp.CF_COMP_HOERNER_SUBSONIC ) ]
    least = min( pf.tunnel( m, c, re = 8e6, turb = eq, first = False ) / cfi / r for c in others for m, r in fast )
    check( 1.135 < least < 1.15, "the smooth corrections are at least 14 percent high on rough surfaces: %.3f" % least )
    pf.plate()

    vd = vsp.CF_COMP_VAN_DRIEST_II
    fc, frx, _ = factors( vd, 4.0 )
    tc, trx, _ = factors( vd, 4.0, te = 300.0 / 4.2 )
    less = 100 * ( 1.0 - ks( 1e7 * frx ) / fc / ( ks( 1e7 * trx ) / tc ) )
    check( 5.0 < less < 6.5, "Van Driest II in flight at Mach 4 is about 6 percent under a tunnel: %.1f" % less )


def ranges():
    """What Choosing Settings says of the turbulent equations."""
    vsp.VSPRenew()
    c = pf.read_csv( vsp.WriteCfEqnCSVFile )
    use = ( c[ "ReyIn" ] >= 1e5 ) & ( c[ "ReyIn" ] <= 1e10 )
    worst = max( np.max( np.abs( c[ "Schlichting" ][ use ] / c[ n ][ use ] - 1.0 ) ) for n in
                 ( "Schoenherr Implicit", "Karman-Schoenherr Implicit", "Spalding-Chi Explicit Empirical Fit",
                   "Schoenherr Explicit Empirical Fit" ) )
    check( worst < 0.05, "Schlichting is within 5 percent of the others: %.1f" % ( 100 * worst ) )
    i = np.argmin( np.abs( np.log( c[ "ReyIn" ] / 1e8 ) ) )
    low = [ c[ n ][ i ] / c[ "Karman-Schoenherr Implicit" ][ i ] - 1.0 for n in c if "Power Law" in n ]
    check( sum( v < -0.10 for v in low ) == 3, "three power laws are 10 percent low at Re 1e8" )


# ---------------------------------------------------------------- form factors

def rls( m, c ):
    tab = [ ( 0.25, -2.0292, 3.6345, -1.3910, 0.8521 ), ( 0.60, -1.9735, 3.4504, -1.1860, 0.8580 ),
            ( 0.80, -1.6538, 2.8650, -0.8860, 0.9340 ), ( 0.90, -1.8316, 3.3944, -1.3596, 1.1567 ) ]
    return np.interp( m, [ r[ 0 ] for r in tab ], [ np.polyval( r[ 1: ], c ) for r in tab ] )


def wing_table( t, m, q, h, el ):
    """The page's wing equations, in the order of FF_W_EQN; q and h are the cosines of the sweeps."""
    b = 1.0 - ( m * q ) ** 2
    return [ 1.0,
             1 + 2.94206 * t + 7.16974 * t**2 + 48.8876 * t**3 - 1403.02 * t**4 + 8598.76 * t**5 - 15834.3 * t**6,
             1 + 4.275 * t, 1 + 2 * t + 60 * t**4, 1 + 1.8 * t + 50 * t**4,
             1 + ( 2 - m * m ) * q / sqrt( b ) * t + 100 * t**4,
             1 + 2.2 * q * q / sqrt( b ) * t + 1.21 * q * q * ( 1 + 5 * q * q ) / ( 2 * b ) * t * t,
             1 + 2.7 * t + 100 * t**4, ( 1 + el * t + 100 * t**4 ) * rls( m, q ),
             1 + 1.44 * t + 2 * t * t, 1 + 1.68 * t + 3 * t * t,
             1 + ( 3.3 * t - 0.008 * t * t + 27 * t**3 ) * h * h, 1 + 3.52 * t * h * h ]


def flow( m, re = 1e6 ):
    return dict( ints = { "FreestreamPropChoice": vsp.ATMOS_TYPE_MANUAL_RE_L }, dbls = { "Mach": m, "Re_L": re } )


def wings():
    vsp.VSPRenew()
    c = pf.read_csv( vsp.WriteWingFFCSVFile )
    names = [ "Manual" ] + [ key for key, _ in pf.WING ]
    k = cos( radians( 30.0 ) )
    ok = all( close( c[ n ][ i ], wing_table( t, 0.8, k, k, 2.0 )[ j ] ) for i, t in enumerate( c[ "T_C" ] ) for j, n in
              enumerate( names ) )
    check( ok, "the wing form factors at Mach 0.8, 30 degrees" )

    w = pf.plate()
    ok = True
    for m in ( 0.1, 0.4, 0.7, 0.85, 0.95 ):
        for eq in range( vsp.FF_W_JENKINSON_TAIL + 1 ):
            props( w, "FFWingEqnType", eq )
            vsp.Update()
            r = run( **flow( m ) )
            ok &= close( res( r, "Comp_FFOut" ), wing_table( res( r, "Comp_FineRat" ), m, 1.0, 1.0, 2.0 )[ eq ] )
    check( ok, "the wing form factors through the analysis, NACA 4 digit airfoil with L = 2.0" )

    props( w, "FFWingEqnType", vsp.FF_W_KROO )
    vsp.Update()
    check( res( run( **flow( 1.2 ) ), "Comp_FFOut" ) == 1.0, "Kroo is 1 at supersonic normal Mach number" )
    props( w, "FFWingEqnType", vsp.FF_W_SHEVELL )
    vsp.Update()
    drop_errors()
    r = run( **flow( 1.2 ) )
    nerr = drop_errors()
    check( nerr > 0 and not res( r, "Total_CD_Total" ) > 0.0, "Shevell at supersonic normal Mach number is an error, no drag" )

    props( w, "FFWingEqnType", vsp.FF_W_JENKINSON_TAIL )
    vsp.Update()
    check( res( run( **flow( 0.5 ) ), "Comp_Q" ) == 1.2, "Jenkinson Tail sets Q to 1.2" )


def bodies():
    vsp.VSPRenew()
    p = vsp.AddGeom( "POD" )
    m = 0.6
    ok = True
    for eq in range( vsp.FF_B_JENKINSON_AFT_FUSE_NACELLE + 1 ):
        props( p, "FFBodyEqnType", eq )
        vsp.Update()
        r = run( **flow( m ) )
        f = res( r, "Comp_FineRat" )
        a, b = f ** -1.5, f ** -3
        ok &= close( res( r, "Comp_FFOut" ), [ 1.0, 1 + 60 * b + 0.0025 * f, 1 + 0.35 / f, 1 + 1.5 * a + 7 * b,
                                               1 + 2.2 * a + 3.8 * b, 1 + 2.8 * a + 3.8 * b,
                                               1.02 * ( 1 + 1.5 * a + 7 * b * ( 1 - m**3 ) ** -0.6 ),
                                               1 + 2.2 * a - 0.9 * b, 1.25, 1.5 ][ eq ] )
    check( ok, "the body form factors" )
    check( close( res( r, "Comp_Lref" ), vsp.GetParmVal( p, "Length", "Design" ), 1e-3 ), "a body's Lref is its length" )
    ld = vsp.GetParmVal( p, "FineRatio", "Design" ) / 2.0        # Fine Ratio is length over radius
    vsp.SetParmVal( p, "Tess_W", "Shape", 101 )
    vsp.Update()
    fine = res( run( **flow( m ) ), "Comp_FineRat" )
    check( 1.01 < f / ld < 1.06 and close( fine, ld, 2e-3 ), "a body's l/d, a few percent high when coarse: %.3f %.3f"
           % ( f / ld, fine / ld ) )
    ell = []
    for unit in ( vsp.LEN_M, vsp.LEN_UNITLESS ):
        ell.append( res( run( ints = { "LengthUnit": unit } ), "Comp_Re" ) )
    check( close( *ell ), "Unitless is taken as meters with an atmosphere model" )


def body_length():
    vsp.VSPRenew()
    f = vsp.AddGeom( "FUSELAGE" )
    xs = vsp.GetXSecSurf( f, 0 )
    last = vsp.GetNumXSec( xs ) - 1
    for i in ( 0, last ):
        vsp.ChangeXSecShape( xs, i, vsp.XS_CIRCLE )
    vsp.Update()
    for i, d in ( ( 0, 1.0 ), ( last, 5.0 ) ):
        vsp.SetParmVal( vsp.GetXSecParm( vsp.GetXSec( xs, i ), "Circle_Diameter" ), d )
    vsp.Update()
    length = vsp.GetParmVal( f, "Length", "Design" )
    check( close( res( run(), "Comp_Lref" ), length, 1e-6 ), "a body's length is between its section centers" )


# ---------------------------------------------------------------- buildup

def buildup():
    vsp.VSPRenew()
    w = vsp.AddGeom( "WING" )
    f = vsp.AddGeom( "FUSELAGE" )
    vsp.SetParmVal( f, "X_Rel_Location", "XForm", -10.0 )
    p = vsp.AddGeom( "POD", f )
    vsp.SetParmVal( p, "Z_Rel_Location", "XForm", -10.0 )
    vsp.Update()

    r = run( strs = { "WingID": w }, ints = { "RefFlag": vsp.COMPONENT_REF } )
    n = vsp.GetIntResults( r, "Num_Comp" )[ 0 ]
    sref = res( r, "FC_Sref" )
    check( close( sref, vsp.GetParmVal( w, "TotalArea", "WingGeom" ) ), "From Model uses the wing's total area" )
    ok = all( close( res( r, "Comp_f", i ), res( r, "Comp_Swet", i ) * res( r, "Comp_Cf", i ) * res( r, "Comp_FFOut", i )
                     * res( r, "Comp_Q", i ) ) and close( res( r, "Comp_CD", i ), res( r, "Comp_f", i ) / sref )
              for i in range( n ) )
    check( n == 3 and ok, "f = Swet Cf FF Q and CD = f / Sref" )
    ids = list( vsp.GetStringResults( r, "Comp_ID" ) )
    cr, ct = [ vsp.GetParmVal( w, n, "XSec_1" ) for n in ( "Root_Chord", "Tip_Chord" ) ]
    mac = 2.0 / 3.0 * ( cr * cr + cr * ct + ct * ct ) / ( cr + ct )
    check( close( res( r, "Comp_Lref", ids.index( w ) ), mac, 1e-4 ), "a wing's Lref is its mean aerodynamic chord" )

    # Grouping: the pod's area joins the fuselage's row
    fp = res( r, "Comp_Swet", ids.index( f ) ), res( r, "Comp_Swet", ids.index( p ) )
    vsp.SetGeomIncorporatedAncestorID( p, f )
    vsp.Update()
    r = run()
    ids = list( vsp.GetStringResults( r, "Comp_ID" ) )
    check( close( res( r, "Comp_Swet", ids.index( f ) ), sum( fp ) ), "a grouped component's area joins its ancestor's row" )

    cd = res( r, "Geom_CD_Total" )
    s = res( r, "FC_Sref" )
    vsp.DeleteAllExcrescences()
    for name, kind, val in ( ( "a", vsp.EXCRESCENCE_COUNT, 10.0 ), ( "b", vsp.EXCRESCENCE_CD, 0.002 ),
                             ( "c", vsp.EXCRESCENCE_PERCENT_GEOM, 5.0 ), ( "d", vsp.EXCRESCENCE_DRAGAREA, 0.3 ),
                             ( "e", vsp.EXCRESCENCE_MARGIN, 20.0 ) ):
        vsp.AddExcrescence( name, kind, val )
    r = run()
    want = [ 0.001, 0.002, 0.05 * cd, 0.3 / s ]
    sub = cd + sum( want )
    want.append( 0.25 * sub )
    check( np.allclose( vsp.GetDoubleResults( r, "Excres_Amount" ), want ), "the excrescence types, and 20% margin adds 25%" )
    vsp.DeleteAllExcrescences()


def surfaces():
    """A component of several surfaces, the Seat of examples/CustomScripts."""
    vsp.VSPRenew()
    vsp.AddGeom( "Seat" )
    vsp.Update()
    r = run( ints = { "ExportSubCompFlag": True } )
    drop_errors()
    v = np.array( [ vsp.GetDoubleResults( r, "Comp_" + n ) for n in ( "f", "Swet", "Cf", "FFOut", "Q", "Lref" ) ] )
    prod = np.prod( v[ 1:5 ], axis = 0 )
    check( np.allclose( v[ 0 ], prod, rtol = 1e-9 ) and close( v[ 0, 0 ], sum( v[ 0, 1: ] ), 1e-9 ) and
           len( set( v[ 5, 1: ] ) ) > 1 and v[ 5, 0 ] == v[ 5, 1 ], "a component is the sum of its surfaces, each with its own length" )
    fine = np.array( vsp.GetDoubleResults( r, "Comp_FineRat" )[ 1: ] )
    check( len( fine ) > 1 and max( fine ) < 1.0, "the Seat's cushion and back are broad and flat: l/d %s" % np.round( fine, 3 ) )
    re = np.array( vsp.GetDoubleResults( r, "Comp_Re" )[ 1: ] )
    check( np.allclose( v[ 2, 1: ], [ SCHLICHTING( x ) for x in re ], rtol = 1e-9 ) and
           np.allclose( v[ 3, 1: ], 1.0 + 1.5 * fine**-1.5 + 7.0 * fine**-3, rtol = 1e-9 ) and
           np.allclose( re / v[ 5, 1: ], re[ 0 ] / v[ 5, 1 ], rtol = 1e-9 ),
           "a surface's friction and form factor follow its own length and l/d" )


def manual_and_stale():
    vsp.VSPRenew()
    w = vsp.AddGeom( "WING" )
    props( w, "FFWingEqnType", vsp.FF_W_MANUAL )
    props( w, "FFUser", 1.7 )
    vsp.Update()
    r = run()
    check( res( r, "Comp_FFIn" ) == 1.7 and close( res( r, "Comp_f" ), 1.7 * res( r, "Comp_Swet" ) * res( r, "Comp_Cf" ) ),
           "a Manual form factor is Comp_FFIn" )
    check( res( r, "Comp_PercTotalCD" ) == 1.0, "the shares of the total are fractions" )
    vsp.SetParmVal( w, "Root_Chord", "XSec_1", 9.0 )
    vsp.Update()
    s = run( ints = { "RecomputeGeom": False } )
    check( res( s, "Comp_Swet" ) == res( r, "Comp_Swet" ) and res( s, "Comp_Lref" ) == res( r, "Comp_Lref" )
           and res( run(), "Comp_Lref" ) > 1.5 * res( r, "Comp_Lref" ), "after reshaping, the table is old until recomputed" )


def defaults():
    vsp.VSPRenew()
    w = vsp.AddGeom( "WING" )
    vsp.Update()
    ok = ( props( w, "FFWingEqnType" ) == vsp.FF_W_HOERNER and props( w, "FFBodyEqnType" ) == vsp.FF_B_HOERNER_STREAMBODY
           and props( w, "Q" ) == 1.0 and props( w, "PercLam" ) == 0.0 and props( w, "Roughness" ) == 0.0
           and props( w, "IncorporatedGen" ) == 0 )
    check( ok, "a component's defaults" )
    ss = vsp.AddSubSurf( w, vsp.SS_RECTANGLE )
    vsp.Update()
    group = "ParasiteDragProps"
    sp = [ vsp.FindParm( ss, n, g ) for n, g in ( ( "FFBodyEqnType", group ), ( "FFWingEqnType", group ),
                                                  ( "FFUser", group ), ( "PercLam", group ), ( "Q", group ),
                                                  ( "Roughness", group ), ( "IncludeFlag", "SubSurface" ) ) ]
    if not all( sp ):
        sp = [ vsp.FindParm( w, n, g + "_1" ) for n, g in ( ( "FFBodyEqnType", group ), ( "FFWingEqnType", group ),
                                                            ( "FFUser", group ), ( "PercLam", group ), ( "Q", group ),
                                                            ( "Roughness", group ), ( "IncludeFlag", "SubSurface" ) ) ]
    check( all( sp ) and vsp.GetParmVal( sp[ 5 ] ) == -1.0 and vsp.GetParmVal( sp[ 6 ] ) == 0.0,
           "a sub-surface's Parms, roughness -1 and Same as Parent" )

    settings = vsp.FindContainer( "ParasiteDragSettings", 0 )

    def setting( name ):
        return vsp.GetParmVal( vsp.FindParm( settings, name, "ParasiteDrag" ) )

    check( setting( "TurbCfEqnType" ) == vsp.CF_TURB_SCHLICHTING_COMPRESSIBLE and
           setting( "CfCompType" ) == vsp.CF_COMP_NONE, "Schlichting and None are the defaults" )

    a = [ vsp.CalcAtmosphere( h * 0.3048, 0.0, vsp.ATMOS_TYPE_HERRINGTON_1966 ) for h in ( 82021, 95000 ) ]
    check( np.allclose( a[ 0 ], a[ 1 ] ), "USAF 1966 is constant above 82,021 ft" )
    d = max( np.max( np.abs( np.array( vsp.CalcAtmosphere( h * 0.3048, 0.0, vsp.ATMOS_TYPE_HERRINGTON_1966 ) ) /
                             np.array( vsp.CalcAtmosphere( h * 0.3048, 0.0, vsp.ATMOS_TYPE_US_STANDARD_1976 ) ) - 1 ) )
             for h in range( 0, 65001, 5000 ) )
    check( d < 0.002, "the atmosphere models agree up to 65,000 ft: %.3f percent" % ( 100 * d ) )


def names():
    """Every analysis input, result and enum the page names exists, and its example runs."""
    text = open( PAGE ).read()
    script = text.split( "## Scripting" )[ 1 ].split( "## References" )[ 0 ]
    vsp.VSPRenew()
    vsp.AddGeom( "WING" )
    vsp.Update()
    r = run()
    known = set( vsp.GetAnalysisInputNames( ANALYSIS ) ) | set( vsp.GetAllDataNames( r ) )
    first = [ n for row in re.findall( r"^\| ([^|]+)\|", script, re.M ) for n in re.findall( r"\w+", row ) ]
    skip = { "Input", "Parm", "Result", "Function", "FFBodyEqnType", "FFWingEqnType", "FFUser", "PercLam", "Q",
             "Roughness", "IncorporatedGen" }
    bad = [ n for n in first if n not in known and n not in skip and not hasattr( vsp, n ) ]
    check( not bad and len( first ) > 60, "the inputs, results and functions named exist %s" % bad )
    enums = open( os.path.join( HERE, "..", "..", "..", "geom_api", "APIDefines.h" ) ).read()
    bad = [ n for n in re.findall( r"an? ([A-Z][A-Z_]+[A-Z])\b value", script ) if "enum " + n + " " not in enums ]
    check( not bad, "the enums named exist %s" % bad )

    vsp.VSPRenew()
    out = io.StringIO()
    with redirect_stdout( out ):
        exec( re.search( r"```python\n(.*?)```", script, re.S ).group( 1 ), {} )
    lines = [ ln for ln in out.getvalue().splitlines() if ln.startswith( ( "None ", "Van Driest II " ) ) ]
    cds = [ float( ln.split()[ -1 ] ) for ln in lines ]
    check( len( cds ) == 2 and 0.90 < cds[ 1 ] / cds[ 0 ] < 0.99, "the page's example %s" % cds )


def corrections():
    """The corrections have the menu's names, in its order, in the figures, the headings, the tables and the results."""
    with open( os.path.join( HERE, "..", "..", "..", "gui_and_draw", "ParasiteDragScreen.cpp" ) ) as f:
        menu = re.findall( r'm_CfCompChoice\.AddItem\( "([^"]+)", vsp::(\w+) \)', f.read() )
    check( menu[ 0 ] == ( "None", "CF_COMP_NONE" ) and len( menu ) == len( COMPS ) + 1, "the menu has every correction" )
    want = [ n for n, _ in menu[ 1: ] ]
    check( [ c[ :2 ] for c in pf.COMPS ] == [ ( n, getattr( vsp, e ) ) for n, e in menu[ 1: ] ], "the legends match the menu" )
    text = open( PAGE ).read()
    with open( os.path.join( HERE, "..", "..", "..", "gui_and_draw", "ParasiteDragScreen.cpp" ) ) as f:
        screen = f.read()
    turb = re.findall( r'm_TurbCfEqnChoice\.AddItem\( "([^"]+)"', screen )
    ff = re.findall( r'm_ffType\[index\]\.AddItem\( "([^"]+)"', screen )
    split = ff.index( "Manual", 1 )
    for what, menu_names, legends, head in ( ( "turbulent equations", turb[ : -2 ], pf.SMOOTH, "| Turb. Cf Eqn" ),
                                             ( "body form factors", ff[ 1:split ], pf.BODY, "| FF Equation   " ),
                                             ( "wing form factors", ff[ split + 1: ], pf.WING, "| FF Equation   " ) ):
        tables = [ t.split( "\n\n" )[ 0 ].split( "\n" )[ 2: ] for t in re.split( "\n(?=" + re.escape( head ) + ")", text )[ 1: ] ]
        tables = [ [ row.split( "|" )[ 1 ].replace( "(default)", "" ).strip() for row in t if row.startswith( "|" ) ] for t in tables ]
        check( menu_names in tables, "the page's table of %s matches the menu" % what )
        check( sorted( n for _, n in legends ) == sorted( menu_names ), "the legend of the %s matches the menu" % what )
    part = text.split( "\n## Compressibility Corrections" )[ 1 ].split( "\n### Comparison with measurements" )[ 0 ]
    check( re.findall( r"^### (.*)$", part, re.M )[ 1: ] == want, "the headings match the menu" )
    check( list( page_table( "Winter and Gaudet" ) ) == want, "the table without heat transfer matches the menu" )
    check( list( page_table( "Sommer and Short" ) ) == [ n for n, e in menu if getattr( vsp, e ) in WALL ],
           "the table on cold walls matches the menu" )
    pf.plate()
    got = []
    for n, e in menu:
        r = run( { "CfCompChoice": getattr( vsp, e ) }, { "Mach": 0.5 } )
        got.append( vsp.GetStringResults( r, "CfCompName" )[ 0 ] )
    check( got == [ n for n, _ in menu ], "the results' names match the menu" )


for fn in ( friction, roughness, compressibility, wall, enthalpy, measured, ranges, wings, bodies, body_length, buildup, surfaces,
            manual_and_stale, defaults, names, corrections ):
    if len( sys.argv ) == 1 or fn.__name__ in sys.argv[ 1: ]:
        fn()

if FAILED:
    sys.exit( "%d failed" % len( FAILED ) )
