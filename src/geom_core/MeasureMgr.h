//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#if !defined(VSP_MEASURE_MANAGER__INCLUDED_)
#define VSP_MEASURE_MANAGER__INCLUDED_

#include "Measure.h"
#include "DrawObj.h"

#include <vector>
#include <string>

class MeasureMgrSingleton
{
public:

    static MeasureMgrSingleton& getInstance()
    {
        static MeasureMgrSingleton instance;
        return instance;
    }

    void Renew();

    Protractor * CreateAndAddProtractor();
    string CreateAndAddProtractor( const string & startgeomid, int startsurfindx, double startu, double startw,
                                   const string & midgeomid, int midsurfindx, double midu, double midw,
                                   const string & endgeomid, int endsurfindx, double endu, double endw, const string & name );

    Ruler * CreateAndAddRuler();
    string CreateAndAddRuler( const string & startgeomid, int startsurfindx, double startu, double startw,
                            const string & endgeomid, int endsurfindx, double endu, double endw, const string & name );

    Probe * CreateAndAddProbe();
    string CreateAndAddProbe( const string & geomid, int surfindx, double u, double w, const string & name );

    RSTProbe * CreateAndAddRSTProbe();
    string CreateAndAddRSTProbe(const string & geomid, int surfindx, double r, double s, double t, const string & name );

    Protractor * GetCurrentProtractor();
    std::vector < Protractor * > GetProtractorVec();

    Ruler * GetCurrentRuler();
    std::vector < Ruler * > GetRulerVec();

    Probe * GetCurrentProbe();
    std::vector < Probe * > GetProbeVec();

    RSTProbe * GetCurrentRSTProbe();
    std::vector < RSTProbe * > GetRSTProbeVec();

    virtual xmlNodePtr EncodeXml( xmlNodePtr & node );
    virtual xmlNodePtr DecodeXml( xmlNodePtr & node );

    void LoadDrawObjs( vector < DrawObj * > & draw_obj_vec );

    void SetCurrProtractorIndex( int i )             { m_CurrProtractorIndex = i; }
    int GetCurrProtractorIndex()                   { return m_CurrProtractorIndex; }
    void DelAllProtractors();
    void ShowAllProtractors();
    void HideAllProtractors();
    Protractor *  GetProtractor( const string &id );
    vector < string > GetAllProtractors();
    void DelProtractor( const int &i );
    void DelProtractor( const string &id );

    void SetCurrRulerIndex( int i )             { m_CurrRulerIndex = i; }
    int GetCurrRulerIndex()                   { return m_CurrRulerIndex; }
    void DelAllRulers();
    void ShowAllRulers();
    void HideAllRulers();
    Ruler *  GetRuler( const string &id );
    vector < string > GetAllRulers();
    void DelRuler( const int &i );
    void DelRuler( const string &id );

    void SetCurrProbeIndex( int i )             { m_CurrProbeIndex = i; }
    int GetCurrProbeIndex()                   { return m_CurrProbeIndex; }
    void DelAllProbes();
    void ShowAllProbes();
    void HideAllProbes();
    Probe * GetProbe( const string &id );
    vector < string > GetAllProbes();
    void DelProbe( const int &i );
    void DelProbe( const string &id );

    void SetCurrRSTProbeIndex(int i )             { m_CurrRSTProbeIndex = i; }
    int GetCurrRSTProbeIndex()                   { return m_CurrRSTProbeIndex; }
    void DelAllRSTProbes();
    void ShowAllRSTProbes();
    void HideAllRSTProbes();
    RSTProbe * GetRSTProbe(const string &id );
    vector < string > GetAllRSTProbes();
    void DelRSTProbe(const int &i );
    void DelRSTProbe(const string &id );

    void DeleteInvalid();
    void Update();

private:

    std::vector < Protractor * > m_Protractors;
    std::vector < Ruler * > m_Rulers;
    std::vector < Probe * > m_Probes;
    std::vector < RSTProbe * > m_RSTProbes;

    int m_CurrProtractorIndex;
    int m_CurrRulerIndex;
    int m_CurrProbeIndex;
    int m_CurrRSTProbeIndex;

    static void UpdateDrawObjs();


    MeasureMgrSingleton();
    MeasureMgrSingleton( MeasureMgrSingleton const& copy ) = delete;          // Not Implemented
    MeasureMgrSingleton& operator=( MeasureMgrSingleton const& copy ) = delete; // Not Implemented

    static void Init();
    void Wype();
};

#define MeasureMgr MeasureMgrSingleton::getInstance()

#endif
