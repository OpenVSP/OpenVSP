//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// EquilibriumAir.h: Air hot enough to vibrate and dissociate, in chemical equilibrium.
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSP_EQUILIBRIUM_AIR__INCLUDED_)
#define VSP_EQUILIBRIUM_AIR__INCLUDED_

//==== Equilibrium Air ====//
// A mixture of N2, O2, NO, N and O, each a perfect gas.  There are no ions, which matter above about 7000 K.  All
// quantities are in SI units.
class EquilibriumAir
{
public:
    EquilibriumAir();

    void SetTempPres( double temp, double pres );
    void SetEnthalpyPres( double enthalpy, double pres );

    double GetTemp() const
    {
        return m_Temp;
    }
    double GetEnthalpy() const
    {
        return m_Enthalpy;
    }
    double GetDensity() const
    {
        return m_Density;
    }
    double CalcViscosity() const;

    // Of air that has not dissociated, J / ( kg K )
    static double GetGasConstant();

protected:
    enum { N2 = 0, O2, NO, N, O, NUM_SPECIES };

    static double SpeciesEnthalpy( int species, double temp );
    static double SpeciesLogPartition( int species, double temp );

    double m_Temp;
    double m_Enthalpy;
    double m_Density;
    double m_MoleFrac[ NUM_SPECIES ];
};

#endif
