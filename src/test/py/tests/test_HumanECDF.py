#
# This file is released under the terms of the NASA Open Source Agreement (NOSA)
# version 1.3 as detailed in the LICENSE file which accompanies this software.
#
"""A Human's stature and BMI percentiles: the distributions of src/geom_core/HumanECDFData.h."""

import pytest

import openvsp as vsp


def human( sex ):
    vsp.VSPRenew()
    hid = vsp.AddGeom( "HUMAN" )
    vsp.Update()
    vsp.SetParmVal( hid, "LenUnit", "Anthropometric", vsp.LEN_M )
    vsp.SetParmVal( hid, "MassUnit", "Anthropometric", vsp.MASS_UNIT_KG )
    vsp.SetParmVal( hid, "GenderFlag", "Anthropometric", sex )
    vsp.Update()
    return hid


def get( hid, name ):
    return vsp.GetParmVal( hid, name, "Anthropometric" )


def test_the_percentiles_run_from_the_half_to_the_99_and_a_half():
    hid = human( vsp.MALE )
    for name in ( "Stature_pct", "BMI_pct" ):
        p = vsp.FindParm( hid, name, "Anthropometric" )
        assert vsp.GetParmLowerLimit( p ) == pytest.approx( 0.005 )
        assert vsp.GetParmUpperLimit( p ) == pytest.approx( 0.995 )


# The 0.5th, 50th and 99.5th percentiles of stature (m) and BMI, as human_ecdf.py fitted them.
EXPECTED = {
    vsp.MALE: ( ( 1.549970017, 1.754020731, 1.944042657 ), ( 17.24, 28.52, 51.88 ) ),
    vsp.FEMALE: ( ( 1.432561014, 1.612807316, 1.790880147 ), ( 17.03, 28.23, 57.29 ) ),
}


@pytest.mark.parametrize( "sex", [ vsp.MALE, vsp.FEMALE ] )
def test_a_percentile_gives_the_fitted_stature_and_bmi( sex ):
    hid = human( sex )
    stature, bmi = EXPECTED[ sex ]
    for p, s, b in zip( ( 0.005, 0.5, 0.995 ), stature, bmi ):
        vsp.SetParmVal( hid, "Stature_pct", "Anthropometric", p )
        vsp.SetParmVal( hid, "BMI_pct", "Anthropometric", p )
        vsp.Update()
        assert get( hid, "Stature" ) == pytest.approx( s, abs = 1e-8 )
        assert get( hid, "BMI" ) == pytest.approx( b, abs = 0.005 )
        assert get( hid, "Mass" ) == pytest.approx( get( hid, "BMI" ) * get( hid, "Stature" ) ** 2, rel = 1e-9 )


@pytest.mark.parametrize( "sex", [ vsp.MALE, vsp.FEMALE ] )
def test_a_stature_or_bmi_gives_back_its_percentile( sex ):
    hid = human( sex )
    vsp.SetParmVal( hid, "Stature_pct", "Anthropometric", 0.3 )
    vsp.SetParmVal( hid, "BMI_pct", "Anthropometric", 0.8 )
    vsp.Update()
    stature, bmi = get( hid, "Stature" ), get( hid, "BMI" )

    vsp.SetParmVal( hid, "Stature_pct", "Anthropometric", 0.5 )
    vsp.Update()
    vsp.SetParmVal( hid, "Stature", "Anthropometric", stature )
    vsp.Update()
    assert get( hid, "Stature_pct" ) == pytest.approx( 0.3, abs = 1e-9 )

    vsp.SetParmVal( hid, "BMI", "Anthropometric", bmi )
    vsp.Update()
    assert get( hid, "BMI_pct" ) == pytest.approx( 0.8, abs = 1e-9 )


def test_the_bmi_limits_follow_the_sex():
    hid = human( vsp.FEMALE )
    b = vsp.FindParm( hid, "BMI", "Anthropometric" )
    assert vsp.GetParmLowerLimit( b ) == pytest.approx( 17.03, abs = 0.005 )
    assert vsp.GetParmUpperLimit( b ) == pytest.approx( 57.29, abs = 0.005 )

    # A woman at her 99th percentile becomes a man at his: the percentile is kept, not the BMI.
    vsp.SetParmVal( hid, "BMI_pct", "Anthropometric", 0.99 )
    vsp.Update()
    vsp.SetParmVal( hid, "GenderFlag", "Anthropometric", vsp.MALE )
    vsp.Update()
    assert get( hid, "BMI_pct" ) == pytest.approx( 0.99, abs = 1e-9 )
    assert vsp.GetParmUpperLimit( b ) == pytest.approx( 51.88, abs = 0.005 )


def test_a_mass_past_the_bmi_limit_stops_with_it():
    hid = human( vsp.MALE )
    vsp.SetParmVal( hid, "Mass", "Anthropometric", 500.0 )
    vsp.Update()
    assert get( hid, "BMI" ) == pytest.approx( 51.88, abs = 0.005 )
    assert get( hid, "Mass" ) == pytest.approx( get( hid, "BMI" ) * get( hid, "Stature" ) ** 2, rel = 1e-9 )
