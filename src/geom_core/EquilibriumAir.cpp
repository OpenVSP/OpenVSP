//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// EquilibriumAir.cpp: Air hot enough to vibrate and dissociate, in chemical equilibrium.
//
//////////////////////////////////////////////////////////////////////

#include "EquilibriumAir.h"

#include <cmath>

#include <algorithm>

using namespace std;

static const double GAS_CONSTANT = 8.314462618;   // J / ( mol K )
static const double BOLTZMANN = 1.380649e-23;     // J / K
static const double PLANCK = 6.62607015e-34;      // J s
static const double AVOGADRO = 6.02214076e23;     // 1 / mol

// Mole fractions of N2 and O2 in cold air
static const double COLD_N2 = 0.79;
static const double COLD_O2 = 0.21;

static const int MAX_LEVELS = 5;

struct AirSpecies
{
    AirSpecies( double molar_mass, double theta_vib, double theta_rot, double formation, int num_levels,
                const double ( &level_g )[ MAX_LEVELS ], const double ( &level_t )[ MAX_LEVELS ],
                double visc_a, double visc_b, double visc_c )
    {
        m_MolarMass = molar_mass;
        m_ThetaVib = theta_vib;
        m_ThetaRot = theta_rot;
        m_Formation = formation;
        m_NumLevels = num_levels;
        for ( int i = 0; i < MAX_LEVELS; i++ )
        {
            m_LevelG[ i ] = level_g[ i ];
            m_LevelT[ i ] = level_t[ i ];
        }
        m_ViscA = visc_a;
        m_ViscB = visc_b;
        m_ViscC = visc_c;
    }

    double m_MolarMass;               // kg / mol
    double m_ThetaVib;                // Vibration temperature, K, 0 for an atom
    double m_ThetaRot;                // Rotation temperature times symmetry number, K
    double m_Formation;               // Enthalpy of formation at 0 K, J / mol
    int m_NumLevels;                  // Electronic levels
    double m_LevelG[ MAX_LEVELS ];    // Degeneracy of each level
    double m_LevelT[ MAX_LEVELS ];    // Energy of each level, K
    double m_ViscA, m_ViscB, m_ViscC; // NASA RP-1232, table V
};

// In the order of the species enum
static const AirSpecies SPECIES[] =
{
    { 28.0134e-3, 3393.0, 2.0 * 2.88, 0.0, 1, { 1.0 }, { 0.0 }, 0.0203, 0.4329, -11.8153 },
    { 31.9988e-3, 2273.0, 2.0 * 2.08, 0.0, 3, { 3.0, 2.0, 1.0 }, { 0.0, 11392.0, 18985.0 }, 0.0484, -0.1455, -8.9231 },
    { 30.0061e-3, 2739.0, 2.45, 89775.0, 2, { 2.0, 2.0 }, { 0.0, 174.0 }, 0.0452, -0.0609, -9.4596 },
    { 14.0067e-3, 0.0, 0.0, 470820.0, 3, { 4.0, 10.0, 6.0 }, { 0.0, 27664.0, 41495.0 }, 0.0120, 0.5930, -12.3805 },
    { 15.9994e-3, 0.0, 0.0, 246790.0, 5, { 5.0, 3.0, 1.0, 5.0, 1.0 }, { 0.0, 228.0, 326.0, 22830.0, 48621.0 }, 0.0205, 0.4257, -11.5803 }
};

EquilibriumAir::EquilibriumAir()
{
    SetTempPres( 288.15, 101325.0 );
}

double EquilibriumAir::GetGasConstant()
{
    return GAS_CONSTANT / ( COLD_N2 * SPECIES[ N2 ].m_MolarMass + COLD_O2 * SPECIES[ O2 ].m_MolarMass );
}

//==== Enthalpy of a species, J / mol, from 0 K, rigid rotor and harmonic oscillator ====//
double EquilibriumAir::SpeciesEnthalpy( int species, double temp )
{
    const AirSpecies &s = SPECIES[ species ];
    double h = 2.5;

    if ( s.m_ThetaVib > 0.0 )
    {
        double x = s.m_ThetaVib / temp;
        h += 1.0 + x / expm1( min( x, 500.0 ) );
    }

    double q = 0.0;
    double e = 0.0;
    for ( int i = 0; i < s.m_NumLevels; i++ )
    {
        double x = s.m_LevelT[ i ] / temp;
        double g = s.m_LevelG[ i ] * exp( -x );
        q += g;
        e += g * x;
    }
    h += e / q;

    return s.m_Formation + GAS_CONSTANT * temp * h;
}

//==== Log of a species' partition function per volume times k T, Pa ====//
// Differences of these between the two sides of a reaction are the log of its equilibrium constant in partial pressures.
double EquilibriumAir::SpeciesLogPartition( int species, double temp )
{
    const AirSpecies &s = SPECIES[ species ];
    double kt = BOLTZMANN * temp;
    double q = 1.5 * log( 2.0 * M_PI * s.m_MolarMass / AVOGADRO * kt / ( PLANCK * PLANCK ) ) + log( kt );

    if ( s.m_ThetaVib > 0.0 )
    {
        q += log( temp / s.m_ThetaRot ) - log1p( -exp( -s.m_ThetaVib / temp ) );
    }

    double e = 0.0;
    for ( int i = 0; i < s.m_NumLevels; i++ )
    {
        e += s.m_LevelG[ i ] * exp( -s.m_LevelT[ i ] / temp );
    }

    return q + log( e ) - s.m_Formation / ( GAS_CONSTANT * temp );
}

void EquilibriumAir::SetTempPres( double temp, double pres )
{
    double lnq[ NUM_SPECIES ];
    for ( int i = 0; i < NUM_SPECIES; i++ )
    {
        lnq[ i ] = SpeciesLogPartition( i, temp );
    }

    // With a and b the square roots of the O2 and N2 partial pressures, those of O, N and NO are ko a, kn b and kno a b
    double ko = exp( lnq[ O ] - 0.5 * lnq[ O2 ] );
    double kn = exp( lnq[ N ] - 0.5 * lnq[ N2 ] );
    double kno = exp( lnq[ NO ] - 0.5 * ( lnq[ O2 ] + lnq[ N2 ] ) );

    // Bisect on a for the ratio of O to N atoms, where b makes up the pressure
    double lo = 0.0;
    double hi = 2.0 * pres / ( ko + sqrt( ko * ko + 4.0 * pres ) );
    double a = hi;
    double b = 0.0;
    for ( int i = 0; i < 60; i++ )
    {
        a = 0.5 * ( lo + hi );
        double rest = pres - a * a - ko * a;
        double lin = kno * a + kn;
        b = 2.0 * rest / ( lin + sqrt( lin * lin + 4.0 * rest ) );

        double num_o = 2.0 * a * a + ko * a + kno * a * b;
        double num_n = 2.0 * b * b + kn * b + kno * a * b;
        if ( num_o * COLD_N2 > num_n * COLD_O2 )
        {
            hi = a;
        }
        else
        {
            lo = a;
        }
    }

    m_MoleFrac[ N2 ] = b * b / pres;
    m_MoleFrac[ O2 ] = a * a / pres;
    m_MoleFrac[ NO ] = kno * a * b / pres;
    m_MoleFrac[ N ] = kn * b / pres;
    m_MoleFrac[ O ] = ko * a / pres;

    double molar_mass = 0.0;
    double h = 0.0;
    for ( int i = 0; i < NUM_SPECIES; i++ )
    {
        molar_mass += m_MoleFrac[ i ] * SPECIES[ i ].m_MolarMass;
        h += m_MoleFrac[ i ] * SpeciesEnthalpy( i, temp );
    }

    m_Temp = temp;
    m_Enthalpy = h / molar_mass;
    m_Density = pres * molar_mass / ( GAS_CONSTANT * temp );
}

void EquilibriumAir::SetEnthalpyPres( double enthalpy, double pres )
{
    // Enthalpy always rises with temperature
    double lo = 1.0;
    double hi = 1000.0;
    SetTempPres( hi, pres );
    while ( m_Enthalpy < enthalpy && hi < 1.0e6 )
    {
        lo = hi;
        hi *= 2.0;
        SetTempPres( hi, pres );
    }

    for ( int i = 0; i < 50; i++ )
    {
        double mid = 0.5 * ( lo + hi );
        SetTempPres( mid, pres );
        if ( m_Enthalpy < enthalpy )
        {
            lo = mid;
        }
        else
        {
            hi = mid;
        }
    }
}

double EquilibriumAir::CalcViscosity() const
{
    // Sutherland's law, US Standard Atmosphere 1976
    double sutherland = 1.458e-6 * pow( m_Temp, 1.5 ) / ( m_Temp + 110.4 );
    if ( m_Temp < 1000.0 )
    {
        return sutherland;
    }

    // Curve fits of each species from 1000 K up, NASA RP-1232, eq 25, converted from g / ( cm s )
    double visc[ NUM_SPECIES ];
    double lnt = log( m_Temp );
    for ( int i = 0; i < NUM_SPECIES; i++ )
    {
        const AirSpecies &s = SPECIES[ i ];
        visc[ i ] = 0.1 * exp( ( s.m_ViscA * lnt + s.m_ViscB ) * lnt + s.m_ViscC );
    }

    // Wilke's rule for a mixture
    double mix = 0.0;
    for ( int i = 0; i < NUM_SPECIES; i++ )
    {
        double sum = 0.0;
        for ( int j = 0; j < NUM_SPECIES; j++ )
        {
            double mass = SPECIES[ i ].m_MolarMass / SPECIES[ j ].m_MolarMass;
            double phi = 1.0 + sqrt( visc[ i ] / visc[ j ] / sqrt( mass ) );
            sum += m_MoleFrac[ j ] * phi * phi / sqrt( 8.0 * ( 1.0 + mass ) );
        }
        mix += m_MoleFrac[ i ] * visc[ i ] / sum;
    }

    // The mixture is 2% below Sutherland's law at 1000 K and crosses it by 1500 K, so this has no step
    return max( sutherland, mix );
}
