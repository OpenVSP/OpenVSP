#!/usr/bin/env python3
#
# This file is released under the terms of the NASA Open Source Agreement (NOSA)
# version 1.3 as detailed in the LICENSE file which accompanies this software.
#
"""The stature and BMI distributions of HumanGeom, from NHANES 2015-2018.

HumanGeom turns a stature percentile and a BMI percentile into a stature and a BMI, and back.  This
program makes the four distributions it uses, US adults aged 20 and over, men and women, from the
public-use NHANES 2015-2016 and 2017-2018 files in data/, and writes them to ../HumanECDFData.h.

Each distribution is a sinh-arcsinh distribution (Jones and Pewsey 2009), fitted to stature in mm
and to ln( BMI ) by maximum likelihood with the NHANES examination weights:

    x = mu + sigma * sinh( ( asinh( z ) + epsilon ) / delta ),    z = Phi^-1( p )
    p = Phi( sinh( delta * asinh( ( x - mu ) / sigma ) - epsilon ) )

Its four parameters place, scale, skew and set the weight of the tails, and both directions are in
closed form.  The program checks its work before it writes anything:

  * the sample and the weighted percentiles reproduce, to the 0.1 published, all 36 values of the
    NCHS reference tables for these data (Fryar et al. 2021, Tables 9, 11, 14 and 15);
  * the fitted distribution stays within three standard errors of the weighted percentiles of the
    data from the 0.5th to the 99.5th percentile, the range HumanGeom offers.  The standard errors are
    the survey's, by the jackknife over its masked variance units.

It also writes nhanes_2015_2018_percentiles.csv: the weighted percentiles, their standard errors
and the fitted values, from the 0.25th to the 99.75th percentile.

    python3 human_ecdf.py            # check, then write ../HumanECDFData.h and the table
    python3 human_ecdf.py --check    # check and report only

It needs NumPy, SciPy and pandas (pandas reads the SAS transport files).  See README.md.
"""

import argparse
import hashlib
import os
import sys

import numpy as np
import pandas as pd
from scipy import optimize, stats

HERE = os.path.dirname( os.path.abspath( __file__ ) )
GEOM_CORE = os.path.dirname( HERE )
DATA = os.path.join( HERE, 'data' )
HEADER = os.path.join( GEOM_CORE, 'HumanECDFData.h' )
TABLE = os.path.join( HERE, 'nhanes_2015_2018_percentiles.csv' )

# The NHANES public-use files, as downloaded from
# https://wwwn.cdc.gov/Nchs/Data/Nhanes/Public/<year>/DataFiles/<file>.
DATA_FILES = {
    'DEMO_I.xpt': 'c9297c6c37ae8f78f29be9568fa2a03cf3b112616a39afee04030fc775a66a0d',
    'BMX_I.xpt': 'd31da84e14212b4e58e8340598a5b8e2144fac83333563e966eb1b332e4141d6',
    'DEMO_J.xpt': 'c0b46e0345ea19404928656277c8b0d10b0cca348a9b2fe4fc3c67e8b7ee73ec',
    'BMX_J.xpt': '8d675e42d8826ac98714b2c3dd4c5138a5e353fb4424f7eff5e6db4a01ce838a',
}

# The percentile range HumanGeom offers.
PMIN = 0.005
PMAX = 0.995

# Fryar CD, Carroll MD, Gu Q, Afful J, Ogden CL.  Anthropometric reference data for children and
# adults: United States, 2015-2018.  Vital Health Stat 3(46), 2021: the 5th, 10th, 15th, 25th,
# 50th, 75th, 85th, 90th and 95th percentiles of adults aged 20 and over, all races.
PUB_P = np.array( [ 0.05, 0.10, 0.15, 0.25, 0.50, 0.75, 0.85, 0.90, 0.95 ] )
PUBLISHED = {
    ( 'male', 'stature' ): ( 'Table 11', [ 162.8, 165.8, 167.6, 170.1, 175.4, 180.2, 182.9, 184.7, 187.4 ] ),
    ( 'female', 'stature' ): ( 'Table 9', [ 149.8, 152.5, 153.9, 156.4, 161.3, 166.0, 168.4, 170.2, 172.5 ] ),
    ( 'male', 'bmi' ): ( 'Table 15', [ 20.8, 22.4, 23.3, 25.0, 28.5, 32.8, 35.3, 37.1, 41.0 ] ),
    ( 'female', 'bmi' ): ( 'Table 14', [ 19.7, 21.2, 22.1, 23.9, 28.4, 33.9, 37.5, 40.3, 44.6 ] ),
}

SEXES = ( ( 'male', 1 ), ( 'female', 2 ) )
VARIABLES = ( 'stature', 'bmi' )

# The percentiles of the table, and those the fit is checked at.
TABLE_P = np.unique( np.concatenate( [ [ 0.0025, 0.005, 0.0075, 0.01, 0.0125, 0.015, 0.02, 0.025, 0.03, 0.04 ],
                                       np.arange( 5, 100, 5 ) / 100.0, PUB_P,
                                       [ 0.96, 0.97, 0.975, 0.98, 0.985, 0.9875, 0.99, 0.9925, 0.995, 0.9975 ] ] ) )
MAX_Z = 3.0


def sha( path, algorithm ):
    h = hashlib.new( algorithm )
    with open( path, 'rb' ) as f:
        h.update( f.read() )
    return h.hexdigest()


def load():
    """Adults 20 and over with an examination weight, the 2015-2016 and 2017-2018 files pooled."""
    for name, digest in DATA_FILES.items():
        if sha( os.path.join( DATA, name ), 'sha256' ) != digest:
            sys.exit( 'data/%s is not the file this program was written for' % name )
    cycles = []
    for c in ( 'I', 'J' ):
        demo = pd.read_sas( os.path.join( DATA, 'DEMO_%s.xpt' % c ), format = 'xport' )
        bmx = pd.read_sas( os.path.join( DATA, 'BMX_%s.xpt' % c ), format = 'xport' )
        demo = demo[ [ 'SEQN', 'RIDAGEYR', 'RIAGENDR', 'RIDEXPRG', 'WTMEC2YR', 'SDMVSTRA', 'SDMVPSU' ] ]
        cycles.append( demo.merge( bmx[ [ 'SEQN', 'BMXHT', 'BMXBMI' ] ], on = 'SEQN' ) )
    d = pd.concat( cycles, ignore_index = True )
    # Two 2-year cycles pooled: each 2-year weight is halved (NHANES analytic guidelines).
    d[ 'W' ] = d.WTMEC2YR / 2.0
    return d[ ( d.RIDAGEYR >= 20 ) & ( d.W > 0 ) ]


def sample( d, sex, code, variable ):
    """The values, weights, strata and PSUs of one distribution.  Stature includes pregnant women;
    BMI, as in the NCHS tables, does not."""
    s = d[ d.RIAGENDR == code ]
    if variable == 'stature':
        s = s[ s.BMXHT.notna() ]
        x = s.BMXHT.to_numpy( float ) * 10.0  # mm
    else:
        s = s[ s.BMXBMI.notna() & ( s.RIDEXPRG != 1 ) ]
        x = s.BMXBMI.to_numpy( float )
    return x, s.W.to_numpy( float ), s.SDMVSTRA.to_numpy(), s.SDMVPSU.to_numpy()


def weighted_quantile( x, w, p ):
    """The weighted empirical CDF at the distinct values, interpolated linearly.  This is the
    definition that reproduces the NCHS tables."""
    s = pd.Series( w ).groupby( x ).sum().sort_index()
    return np.interp( p, s.cumsum().to_numpy() / s.sum(), s.index.to_numpy() )


def jackknife_se( x, w, strata, psu, p ):
    """Standard errors of the weighted quantiles: the delete-one-PSU jackknife within strata."""
    q = weighted_quantile( x, w, p )
    var = np.zeros_like( q )
    for h in np.unique( strata ):
        inh = strata == h
        psus = np.unique( psu[ inh ] )
        n = len( psus )
        for j in psus:
            wj = w.copy()
            wj[ inh & ( psu == j ) ] = 0.0
            wj[ inh & ( psu != j ) ] *= n / ( n - 1.0 )
            var += ( n - 1.0 ) / n * ( weighted_quantile( x, wj, p ) - q ) ** 2
    return np.sqrt( var )


def shash_quantile( par, p ):
    mu, sigma, eps, delta = par
    return mu + sigma * np.sinh( ( np.arcsinh( stats.norm.ppf( p ) ) + eps ) / delta )


def shash_nll( theta, x, w ):
    """The weighted negative log likelihood per unit weight; sigma and delta by their logarithms."""
    mu, lsigma, eps, ldelta = theta
    sigma, delta = np.exp( lsigma ), np.exp( ldelta )
    y = ( x - mu ) / sigma
    s = delta * np.arcsinh( y ) - eps
    logf = ( np.log( delta ) + np.log( np.cosh( s ) ) - np.log( sigma ) - 0.5 * np.log1p( y * y )
             + stats.norm.logpdf( np.sinh( s ) ) )
    return -np.sum( w * logf ) / np.sum( w )


def fit( x, w ):
    m = np.average( x, weights = w )
    sd = np.sqrt( np.average( ( x - m ) ** 2, weights = w ) )
    theta = np.array( [ m, np.log( sd ), 0.0, 0.0 ] )
    for _ in range( 3 ):
        r = optimize.minimize( shash_nll, theta, args = ( x, w ), method = 'Nelder-Mead',
                               options = dict( xatol = 1e-12, fatol = 1e-14, maxiter = 40000, maxfev = 80000 ) )
        theta = r.x
    mu, lsigma, eps, ldelta = theta
    return np.array( [ mu, np.exp( lsigma ), eps, np.exp( ldelta ) ] )


def model_value( variable, par, p ):
    q = shash_quantile( par, p )
    return np.exp( q ) if variable == 'bmi' else q


def analyse():
    d = load()
    fits = {}
    rows = []
    ok = True
    for sex, code in SEXES:
        for variable in VARIABLES:
            x, w, strata, psu = sample( d, sex, code, variable )
            table, pub = PUBLISHED[ ( sex, variable ) ]
            scale = 10.0 if variable == 'stature' else 1.0
            mine = np.round( weighted_quantile( x, w, PUB_P ) / scale, 1 )
            match = np.allclose( mine, pub, atol = 1e-9 )
            ok = ok and match
            print( '%-6s %-7s n = %d: %s' % ( sex, variable, len( x ),
                   ( 'reproduces %s' % table ) if match else ( 'DIFFERS from %s: %s' % ( table, mine - pub ) ) ) )

            par = fit( np.log( x ) if variable == 'bmi' else x, w )
            fits[ ( sex, variable ) ] = ( par, len( x ) )
            emp = weighted_quantile( x, w, TABLE_P )
            se = jackknife_se( x, w, strata, psu, TABLE_P )
            mod = model_value( variable, par, TABLE_P )
            z = ( mod - emp ) / se
            inside = ( TABLE_P >= PMIN - 1e-12 ) & ( TABLE_P <= PMAX + 1e-12 )
            worst = np.max( np.abs( z[ inside ] ) )
            if worst > MAX_Z:
                ok = False
            print( '    mu %.6g sigma %.6g epsilon %.6g delta %.6g; largest |fit - data| %.2f SE from P%g to P%g'
                   % ( par[ 0 ], par[ 1 ], par[ 2 ], par[ 3 ], worst, 100 * PMIN, 100 * PMAX ) )
            for p, e, s, m, zz in zip( TABLE_P, emp, se, mod, z ):
                rows.append( dict( sex = sex, variable = variable,
                                   units = 'mm' if variable == 'stature' else 'kg/m^2',
                                   percentile = round( 100 * p, 3 ), data = round( e, 3 ), se = round( s, 3 ),
                                   fit = round( m, 3 ), z = round( zz, 2 ) ) )
    return ok, fits, pd.DataFrame( rows )


def report( table ):
    for ( sex, variable ), t in table.groupby( [ 'sex', 'variable' ], sort = False ):
        print( '\n%s %s (%s): percentile, data, SE, fit, (fit - data) / SE' % ( sex, variable, t.units.iloc[ 0 ] ) )
        for r in t.itertuples():
            print( '  %7.3f %9.2f %6.2f %9.2f %6.2f' % ( r.percentile, r.data, r.se, r.fit, r.z ) )


def write_header( fits ):
    inputs = [ os.path.join( 'humanecdf', 'data', n ) for n in sorted( DATA_FILES ) ]
    inputs.append( os.path.join( 'humanecdf', os.path.basename( __file__ ) ) )
    out = [ '//',
            '// This file is released under the terms of the NASA Open Source Agreement (NOSA)',
            '// version 1.3 as detailed in the LICENSE file which accompanies this software.',
            '//',
            '// HumanECDFData.h: generated by src/geom_core/humanecdf/human_ecdf.py.  Do not edit.',
            '//',
            '// The distributions of stature and BMI of US adults aged 20 and over, from NHANES 2015-2018:',
            '// sinh-arcsinh distributions fitted to stature (mm) and to ln( BMI ).  For each, { mu, sigma,',
            '// epsilon, delta }:',
            '//',
            '//     x = mu + sigma * sinh( ( asinh( z ) + epsilon ) / delta ),    z = Phi^-1( p )',
            '//     p = Phi( sinh( delta * asinh( ( x - mu ) / sigma ) - epsilon ) )',
            '//',
            '// See src/geom_core/humanecdf/README.md.',
            '//' ]
    for name in inputs:
        digest = sha( os.path.join( GEOM_CORE, name ), 'sha1' )
        out.append( '// Input %s SHA-1 %s' % ( name.replace( os.sep, '/' ), digest ) )
    out += [ '//', '',
             '#if !defined(VSP_HUMAN_ECDF_DATA__INCLUDED_)',
             '#define VSP_HUMAN_ECDF_DATA__INCLUDED_',
             '',
             '// The percentile range offered, as fractions.',
             '#define HUMAN_ECDF_PMIN %g' % PMIN,
             '#define HUMAN_ECDF_PMAX %g' % PMAX,
             '' ]
    shown = np.array( [ PMIN, 0.05, 0.25, 0.50, 0.75, 0.95, PMAX ] )
    for sex, _ in SEXES:
        for variable in VARIABLES:
            par, n = fits[ ( sex, variable ) ]
            v = model_value( variable, par, shown )
            what = 'stature, mm' if variable == 'stature' else 'ln( BMI ), BMI in kg/m^2'
            out.append( '// %s %s, n = %d.  P%s: %s' % ( sex.capitalize(), what, n,
                        '/'.join( '%g' % ( 100 * p ) for p in shown ),
                        '/'.join( ( '%.0f' if variable == 'stature' else '%.1f' ) % a for a in v ) ) )
            out.append( 'static const double human_%s_%s_shash[4] = { %s };' % (
                sex, variable, ', '.join( '%.17g' % a for a in par ) ) )
            out.append( '' )
    out += [ '#endif', '' ]
    with open( HEADER, 'w', newline = '\n' ) as f:
        f.write( '\n'.join( out ) )


def main():
    ap = argparse.ArgumentParser( description = __doc__.split( '\n' )[ 0 ] )
    ap.add_argument( '--check', action = 'store_true', help = 'check and report only; write nothing' )
    args = ap.parse_args()

    ok, fits, table = analyse()
    report( table )
    if not ok:
        sys.exit( '\nThe checks failed; nothing written.' )
    if args.check:
        return
    table.to_csv( TABLE, index = False, lineterminator = '\n' )
    write_header( fits )
    print( '\nWrote %s and %s' % ( os.path.relpath( HEADER ), os.path.relpath( TABLE ) ) )


if __name__ == '__main__':
    main()
