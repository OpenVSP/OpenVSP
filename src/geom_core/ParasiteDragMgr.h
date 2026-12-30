//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// ParasiteDragMgr.h: interface for the ParasiteDrag Singleton.
//
//////////////////////////////////////////////////////////////////////

#if !defined(PARASITEDRAG__INCLUDED_)
#define PARASITEDRAG__INCLUDED_

#include "Geom.h"
#include "Parm.h"
#include "Atmosphere.h"
#include "APIDefines.h"
#include "DegenGeom.h"
#include "ParmContainer.h"

#include <string>
#include <vector>
#include <map>
#include <cstddef>

// Structure containing all main table data
struct ParasiteDragTableRow
{
    bool MasterRow;
    string GeomID;
    string SubSurfID;
    string Label;
    double Swet;
    double Lref;
    double Re;
    double Roughness;
    double PercLam;
    double Cf;
    double fineRatorToC;
    int GeomShapeType;
    int FFEqnChoice;
    double FF;
    double Q;
    double f;
    double CD;
    double PercTotalCD;
    int GroupedAncestorGen;
    bool Grouped; // Its drag is in the Geom it is grouped into
    int SurfNum;
    bool ExpandedList;
};

// Structure containing all excres table data
struct ExcrescenceTableRow
{
    string Label;
    int Type;
    string TypeString;
    double Input;
    double Amount;
    double PercTotalCD;
    double f;
};

// Factors that turn an incompressible Cf equation into a compressible one
struct CfCompFactors
{
    double m_TurbCf = 1.0; // Multiplies the turbulent Cf
    double m_TurbRe = 1.0; // Multiplies the Reynolds number the turbulent equation takes
    double m_LamCf = 1.0;  // Multiplies the laminar Cf
    double m_RoughCf = 1.0; // Multiplies the fully rough part of the turbulent Cf, besides m_TurbCf
};

//==== ParasiteDrag Manager ====//
class ParasiteDragMgrSingleton : public ParmContainer
{
public:
    // ==== ENUMERATORS ==== //
    enum { PD_SORT_NONE = 0, PD_SORT_WETTED_AREA, PD_SORT_PERC_CD }; // Sort by

    // Required Refresh function for NEW file
    virtual void Renew();

    // Default Struct Method
    void SetDefaultStruct();

    // Required for Mgr Style Codes
    static ParasiteDragMgrSingleton& getInstance()
    {
        static ParasiteDragMgrSingleton instance;
        return instance;
    }
    virtual void ParmChanged( Parm* parm_ptr, int type ); // Required for extensions of ParmContainers

    // Main Table Related Functions
    void InitTableVec(); // Initialize all table rows to default struct
    void LoadMainTableUserInputs(); // Load User Input Parm Values from Geoms

    // Calculation Methods
    void SetupFullCalculation();
    int CalcRowSize();
    static int CalcGeomRowSize( Geom* geom );
    void Calculate_Swet();
    void Calculate_Lref();
    double CalcReferenceLength( int index, const string & geom_id );
    double CalcReferenceBodyLength( int index );
    double CalcReferenceChord( int index, const string & geom_id );
    void Calculate_Re();
    void CalcRePowerDivisor();
    void ReynoldsNumCalc( int index );
    void Calculate_Cf();
    double CalcPartialTurbulence( double perclam, double re, double lref, double reqL,
        double roughness );
    void Calculate_fineRat_and_toc();
    double CalculateFinessRatioAndTOC( int isurf, int irow );
    void Calculate_FF();
    double CalculateFormFactor( int isurf, int irow );
    int FindDegenIndex( const string & geom_id );
    int RowDegenIndex( int irow );
    double RowQFF( int irow );
    void AverageSurfaceValues();
    void Calculate_AvgSweep( const vector <DegenStick> &degenSticks );
    void Calculate_f();
    void Calculate_CD();
    void Calculate_ALL();
    string ComputeBuildUp( const string & file_name ); // Used only through API

    // Grouped Geom Overwrite methods
    void OverwritePropertiesFromAncestorGeom();
    void ReportNoDragRows();
    void ReportRefWing();

    // Switch Case Methods For Friction Coefficient Selections
    double CalcTurbCf( double ReyIn, double ref_leng, int cf_case, double roughness_h,
                       double gamma, double rough_factor = 1.0 );
    static double CalcLamCf( double ReyIn, int cf_case );
    int GetActiveCfCompType();
    double GetCfCompTemp();
    double GetCfCompPres();
    static bool CfCompUsesWallTemp( int comp_type );
    double GetCfWallTemp();
    CfCompFactors GetCfCompFactors();
    static CfCompFactors CalcCfCompFactors( int comp_type, double mach, double gamma, double temp_e, double pres_e, double temp_w );
    string AssignTurbCfEqnName( int cf_case );
    static string AssignLamCfEqnName( int cf_case );
    static string AssignCfCompName( int comp_type );

    bool IsTurbBlacklisted( int cf_case );
    int FindAlternateTurb( int cf_case );
    void CorrectTurbEquation();

    // Switch Case Methods for Form Factor Selections
    double CalcFFWing( double toc, int ff_case, double toc_loc,
                       double sweep25, double sweep50 );
    double CalcFFBody(double FR, int ff_case );
    static string AssignFFWingEqnName( int ff_case );
    static string AssignFFBodyEqnName( int ff_case );

    // Setter Methods
    void SetSref( double sref )
    {
        m_Sref.Set( sref );
    }
    void SetActiveGeomVec();
    void SetFreestreamParms();
    void SetCurrExcresIndex( int val )
    {
        m_CurrentExcresIndex = val;
    }
    void SetExcresLabel( const string & newLabel );
    void SetRecomputeGeomFlag( const bool & val )
    {
        m_RecomputeGeom = val;
    }

    // Getter Methods
    vector < ParasiteDragTableRow > GetMainTableVec()
    {
        return m_TableRowVec;
    }
    vector < ExcrescenceTableRow > GetExcresVec()
    {
        return m_ExcresRowVec;
    }
    vector <string> GetPDGeomIDVec()
    {
        return m_PDGeomIDVec;
    }
    int GetReynoldsDivisor()
    {
        return m_ReynoldsPowerDivisor;
    }
    int GetLrefSigFig(); // For display precision purposes
    double GetGeomfTotal()
    {
        return m_GeomfTotal;
    }
    double GetGeomPercTotal()
    {
        return m_GeomPercTotal;
    }
    double GetExcresfTotal()
    {
        return m_ExcresfTotal;
    }
    double GetExcresPercTotal()
    {
        return m_ExcresPercTotal;
    }
    double GetfTotal()
    {
        return m_GeomfTotal + m_ExcresfTotal;
    }
    double GetPercTotal()
    {
        return m_GeomPercTotal + m_ExcresPercTotal;
    }
    int GetCurrExcresIndex()
    {
        return m_CurrentExcresIndex;
    }
    bool GetRecomputeGeomFlag()
    {
        return m_RecomputeGeom;
    }
    double GetGeometryCD();
    double GetSubTotalCD();
    double GetTotalCD();
    string GetCurrentExcresLabel();
    int GetCurrentExcresType();

    // Excresence Related Functions
    void AddExcrescence();
    void AddExcrescence( const std::string &excresName, int excresType, double excresVal );
    bool HasMargin();
    void DeleteExcrescence();
    void DeleteExcrescence( int index );
    double CalcPercentageGeomCD( double val );
    double CalcPercentageTotalCD( double val );
    double CalcDragAreaCD( double val );
    double GetSubTotalExcresCD();
    double GetTotalExcresCD();
    void ConsolidateExcres();

    // Update Methods
    void Update();
    void UpdateWettedAreaTotals();
    bool ShouldAddSubSurfToMasterGeom( const size_t &i, const size_t &j );
    bool ShouldAddGeomToMasterGeom( const size_t &i, const size_t &j );
    int GroupMasterRow( int irow );
    int GeomMasterRow( const string &geom_id );
    void UpdateRefWing();
    void UpdateAtmos();
    void UpdateVinf( int newunit );
    void UpdateAlt( int newunit );
    void UpdateTemp( int newunit );
    void UpdateTempLimits();
    void UpdatePres( int newunit );
    void UpdatePercentageCD();
    void UpdateParmActivity();
    void UpdateExportLabels();
    void UpdateExcres();
    void UpdateCurrentExcresVal();
    void SetExcresValueLimits( int type );

    // Export Methods
    string ExportToCSV( const string & file_name );

    // General Methods
    void ClearInputVectors();
    void ClearOutputVectors();
    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    // Miscellaneous Methods
    void SortMap();
    void SortMapByWettedArea();
    void SortMapByPercentageCD();
    void SortGeometryByPercTotalCD();
    void SortExcresByPercTotalCD();
    void SortMainTableVecByGroupedAncestorGeoms();
    static bool CheckAllTrue( vector < bool > vec );
    void DeactivateParms();
    bool IsSameGeomSet();
    bool IsNotZeroLineItem( int index );
    void RefreshBaseDataVectors();
    void RenewDegenGeomVec();
    void SetDegenGeomVec( const vector < DegenGeom > & degen_vec );
    void ComputeWetAreas( int set );
    double FindWetArea( const string & tag );
    bool HasSameNames();
    bool IsCaclualted();

    // Reference Qualities Parms
    Parm m_Sref;
    string m_RefGeomID;
    IntParm m_RefFlag;

    // Options Parms
    IntParm m_SortByFlag;
    IntParm m_LamCfEqnType;
    IntParm m_TurbCfEqnType;
    IntParm m_CfCompType;
    IntParm m_VinfUnitType;
    IntParm m_AltLengthUnit;
    IntParm m_SetChoice;
    BoolParm m_UseMode;
    string m_ModeID;
    IntParm m_LengthUnit;
    IntParm m_TempUnit;
    IntParm m_PresUnit;

    // Excrescence Parm
    Parm m_ExcresValue;
    IntParm m_ExcresType;
    string m_ExcresName;
    int m_CurrentExcresIndex;

    // Air Qualities Parms
    Parm m_Vinf;
    Parm m_Hinf;
    IntParm m_FreestreamType;
    Parm m_Temp;
    Parm m_DeltaT;
    BoolParm m_WallTempFlag;
    Parm m_WallTemp;
    Parm m_Pres;
    Parm m_Rho;
    Parm m_DynaVisc;
    Parm m_SpecificHeatRatio;
    Parm m_KineVisc;
    Parm m_Mach;
    Parm m_ReqL;

    BoolParm m_ExportSubCompFlag;

    // Labels for Export
    string m_SwetLabel;
    string m_LrefLabel;
    string m_fLabel;
    string m_AltLabel;
    string m_VinfLabel;
    string m_TempLabel;
    string m_PresLabel;
    string m_RhoLabel;
    string m_SrefLabel;
    string m_TurbCfEqnName;
    string m_LamCfEqnName;
    string m_CfCompName;

    Atmosphere m_Atmos; // Atmosphere class contains all atmosphere related qualities

private:
    ParasiteDragMgrSingleton();

    vector < ParasiteDragTableRow > m_TableRowVec;
    vector < ExcrescenceTableRow > m_ExcresRowVec;
    ParasiteDragTableRow m_DefaultStruct;

    // Main Table Geom Related Vectors
    vector <string> m_PDGeomIDVec;
    vector <DegenGeom> m_DegenGeomVec;
    map < string, int > m_DegenIndexMap; // Geom ID to its first non-disk DegenGeom
    map < pair < string, int >, int > m_DegenSurfMap; // Geom ID and surface number to its DegenGeom
    map < string, double > m_DegenMACMap; // Geom ID to its mean aerodynamic chord when the DegenGeoms were made
    map < string, double > m_WingAreaMap; // Wing ID to its total area when the DegenGeoms were made
    map < string, double > m_TagWetAreaMap; // CompGeom wetted area by tag, copied when computed

    // Miscellaneous Variables
    int m_ReynoldsPowerDivisor; // Used to create a fluid reynolds number display
    int m_RowSize;              // Number of rows for main table

    // Form Factor Variables
    // Some equations used quarter chord and others use half chord sweep angles
    double m_Sweep25;
    double m_Sweep50;

    // Main Build Up Table Variables
    vector <bool> m_geo_masterRow;
    vector <bool> m_geo_noArea; // A disk or CFD transparent surface
    vector <int> m_geo_groupRow; // The master row a grouped Geom's drag goes to, or -1
    vector <string> m_geo_geomID;
    vector <string> m_geo_subsurfID;
    vector <string> m_geo_name;
    vector <string> m_geo_label;
    vector < int > m_geo_surfNum;
    vector < int > m_geo_groupedAncestorGen;
    vector < bool > m_geo_expandedList;
    vector <double> m_geo_swet;
    vector <double> m_geo_lref;
    vector <double> m_geo_Re;
    vector <double> m_geo_Roughness;
    vector <double> m_geo_percLam;
    vector <double> m_geo_cf;
    vector <double> m_geo_fineRat_or_toc;
    vector <int> m_geo_ffType;
    vector <string> m_geo_ffName;
    vector <int> m_geo_shapeType;
    vector <double> m_geo_ffIn;
    vector <double> m_geo_ffOut;
    vector <double> m_geo_Q;
    vector <double> m_geo_f;
    vector <double> m_geo_CD;
    vector <double> m_geo_percTotalCD;

    // Excrescence Vectors
    vector < string > m_excres_Label;
    vector < string > m_excres_Type;
    vector < double > m_excres_Input;
    vector < double > m_excres_f;
    vector < double> m_excres_Amount;
    vector < double > m_excres_PercTotalCD;

    // Totals
    double m_GeomfTotal;
    double m_GeomPercTotal;

    double m_ExcresfTotal;
    double m_ExcresPercTotal;

    // Execution Control
    bool m_RecomputeGeom;

    vector<int> m_TurbBlackList;
    vector<int> m_TurbAlternateList;

    const int m_TurbTypeDefault = vsp::CF_TURB_SCHLICHTING_COMPRESSIBLE;
};

#define ParasiteDragMgr ParasiteDragMgrSingleton::getInstance()

#endif
