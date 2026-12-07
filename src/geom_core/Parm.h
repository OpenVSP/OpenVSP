//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Parm.h: interface for the Parm and Parm Container classes.
// J.R Gloudemans
//
//////////////////////////////////////////////////////////////////////

#if !defined(VSP_PARM__INCLUDED_)
#define VSP_PARM__INCLUDED_

#include <string>
#include <unordered_map>

#include <climits>
#include <vector>

#include "XmlUtil.h"
#include "GuiDeviceEnums.h"
#include "VspUtil.h"
#include "AttributeManager.h"
#include "ResultsMgr.h"

using std::string;
using std::unordered_map;

class ParmContainer;

//==== Parm ====//
class Parm
{


public:
    Parm();
    virtual ~Parm();

    virtual void Init( const string& name, const string& group, ParmContainer* container,
                       double val, double lower, double upper );

    virtual string GetName() const                       { return m_Name; }
    virtual void SetName( const string & name );

    virtual string GetGroupName() const                   { return m_GroupName; }
    virtual void SetGroupName( const string & name );
    virtual string GetGroupAlias()                   { return m_GroupAlias; }
    virtual void SetGroupAlias( const string & alias );
    virtual void SetGroupDisplaySuffix( int num );
    int GetGroupDisplaySuffix() const                 { return m_GroupDisplaySuffix; }

    // Put in front of the group name in the display group name, to tell apart groups of the same name held by
    // different kinds of container.
    void SetGroupDisplayPrefix( const string & prefix );

    static string GetDisplayGroupName( const string & group_name, const string & group_tag = string(), const int & group_suffix = -1 );
    virtual string GetDisplayGroupName( bool include_alias = true );

    virtual void SetDescript( const string& d )
    {
        m_Descript = d;
    }
    virtual string GetDescript() const
    {
        return m_Descript;
    }

    virtual ParmContainer* GetContainer() const          { return m_Container; }
    virtual string GetContainerID();

    virtual string GetID() const
    {
        return m_ID;
    }
    virtual void ChangeID( const string& newID );

    virtual int  GetType() const
    {
        return m_Type;
    }
    virtual int GetChangeCnt() const            { return m_ChangeCnt; }

    enum { SET, SET_FROM_LINK, SET_FROM_DEVICE, };
    virtual double Set( double val );
    virtual double SetFromLink( double val );
    virtual double SetFromDevice( double val, bool drag_flag = false );

    virtual void SetLowerLimit( double limit );
    virtual void SetUpperLimit( double limit );
    virtual void SetLowerUpperLimits( double lower_limit, double upper_limit );
    virtual double GetLowerLimit() const
    {
        return m_LowerLimit;
    }
    virtual double GetUpperLimit() const
    {
        return m_UpperLimit;
    }

    double Get() const
    {
        return m_Val;
    }
    double GetLastVal() const
    {
        return m_LastVal;
    }

    // The value the Parm was set up with, which is what a new one holds.  Kept so a Parm --
    // and through ParmContainer, everything in a container -- can be put back that way
    // without each container having to keep a list of its own defaults.  Such a list has to
    // be extended by hand every time a Parm is added, and is not.
    double GetInitVal() const
    {
        return m_InitVal;
    }
    virtual void ResetToInitVal();
    double operator () () const
    {
        return Get();
    }

    // Do not allow assignment operator for Parms.  Copying Parms causes hard to find bugs.
    Parm& operator= ( const Parm& p ) = delete;

    virtual double operator= ( double val )
    {
        return Set( val );
    }
    double operator*=( double rhs )
    {
        return Set( m_Val * rhs );
    }
    double operator+=( double rhs )
    {
        return Set( m_Val + rhs );
    }
    double operator-=( double rhs )
    {
        return Set( m_Val - rhs );
    }

    virtual void SetActiveFlag( bool flag )
    {
        m_ActiveFlag = flag;
    }
    virtual void Activate()
    {
        SetActiveFlag( true );
    }
    virtual void Deactivate()
    {
        SetActiveFlag( false );
    }
    virtual bool GetActiveFlag() const
    {
        return m_ActiveFlag;
    }

    virtual void SetLinkUpdateFlag( bool flag )
    {
        m_LinkUpdateFlag = flag;
    }
    virtual bool GetLinkUpdateFlag() const
    {
        return m_LinkUpdateFlag;
    }

    // The container at the top of this Parm's container's parents, which it is listed and found under.
    virtual string GetTopContainerID() const;
    virtual ParmContainer* GetTopContainer() const;

    virtual void EncodeXml( xmlNodePtr & node, bool detailed = false );
    virtual void DecodeXml( xmlNodePtr & node, bool detailed = false );

    // Decodes from n, this Parm's own node, or keeps the value where n is nullptr.
    virtual void DecodeXmlNode( xmlNodePtr n, bool detailed = false );

    // Decodes from its own node in nodes, a group node's children by name from XmlUtil::GetNodeMap.
    void DecodeXmlNodeMap( const std::unordered_map< string, xmlNodePtr > & nodes );

    AttributeCollection* GetAttrCollection()
    {
        return &m_ParmAttrCollection;
    }
    AttributeCollection m_ParmAttrCollection;

protected:

    string m_ID;

    string m_Name;
    string m_GroupName;
    string m_GroupAlias;
    int m_GroupDisplaySuffix;
    string m_GroupDisplayPrefix;
    ParmContainer* m_Container;
    int m_ChangeCnt;

    std::string m_Descript;

    int m_Type;

    double m_Val;
    double m_LastVal;
    double m_InitVal;
    double m_LowerLimit;
    double m_UpperLimit;

    bool m_ActiveFlag;
    bool m_LinkUpdateFlag;  // Used to identify actively updating Parms to prevent circular updates.

    virtual string GenerateID();
    virtual bool SetValCheckLimits( double val );

};

//==== Fraction Parm ====//
class FractionParm : public Parm
{
public:
    FractionParm();

    virtual void SetRefVal( double val );
    virtual double GetRefVal()                      { return m_RefVal; }

    virtual double operator= ( double val )
    {
        return Set( val );
    }

    virtual double Set( double val );
    virtual double SetFromLink( double val );
    virtual double SetFromDevice( double val, bool drag_flag = false );

    virtual double SetResult( double val );
    virtual double SetResultFromLink( double val );
    virtual double SetResultFromDevice( double val, bool drag_flag = false );

    virtual void SetDisplayResultFlag( bool flag )  { m_DisplayResultFlag = flag; }
    virtual bool GetDisplayResultsFlag()            { return m_DisplayResultFlag; }

    virtual double GetResult();

protected:

    double m_RefVal;
    double m_ResultVal;
    virtual void UpdateResultVal();

    // Flag indicating if m_Val or m_ResultVal should be displayed in the GUI. Note, the GUI
    // Device associated with the FractionParm must support this feature
    bool m_DisplayResultFlag;

};

//==== Integer Parm ====//
class IntParm : public Parm
{
public:
    IntParm();

    int Set( int val );

    int Get() const
    {
        return toint( m_Val );
    }
    int operator () () const
    {
        return Get();
    }

    virtual int operator= ( int val )
    {
        return Set( val );
    }
    virtual int operator*=( int rhs )
    {
        return Set( Get() * rhs );
    }
    virtual int operator+=( int rhs )
    {
        return Set( Get() + rhs );
    }
    virtual int operator-=( int rhs )
    {
        return Set( Get() - rhs );
    }

    virtual bool SetValCheckLimits( double val );

};

//==== Limited Integer Parm ====//
// IntParm restricted to values of m_Mult*n+m_Shift, where n is an integer
class LimIntParm : public IntParm
{
public:
    LimIntParm();

    virtual int operator= ( int val )
    {
        return IntParm::operator=( val );
    }

    virtual bool SetValCheckLimits( double val );

    virtual void SetMultShift( int mult, int shift );

protected:
    int m_Mult;
    int m_Shift;
};

//==== List Integer Parm ====//
// IntParm restricted to a list of allowed values.  A value not in the list is refused, leaving the Parm
// as it was.  With no list it is a plain IntParm.
class ListIntParm : public IntParm
{
public:
    ListIntParm();

    virtual int operator= ( int val )
    {
        return IntParm::operator=( val );
    }

    virtual bool SetValCheckLimits( double val );

    // Also sets the limits to the smallest and largest allowed values.
    virtual void SetAllowedVals( const vector < int > &vals );

    bool IsAllowed( int val ) const;

protected:
    vector < int > m_AllowedVals;
};

//==== Power Integer Parm ====//
// IntParm restricted to values of pow(m_Base, n) + m_Shift, where n is an integer
class PowIntParm : public IntParm
{
public:
    PowIntParm();

    virtual int operator= ( int val )
    {
        return IntParm::operator=( val );
    }

    virtual bool SetValCheckLimits( double val );

    virtual void SetPowShift( int power, int shift ); // This must be called before Init 

protected:
    int m_Base;
    int m_Shift;
};

//==== Not Equal Parm ====//
class NotEqParm : public Parm
{
public:
    NotEqParm();
    virtual void ChangeID( const string& newID );

    virtual void SetOtherParmID( const string &pid, double tol )
    {
        m_OtherParmID = pid;
        m_Tol = tol;
    }

    virtual void DecodeXmlNode( xmlNodePtr n, bool detailed = false );

protected:
    string m_OtherParmID;
    double m_Tol;

    bool m_CheckFlag;

    virtual bool SetValCheckLimits( double val );
};


//==== Bool Parm ====//
class BoolParm : public Parm
{
public:
    BoolParm();

    virtual bool Set( bool val );
    bool Get() const
    {
        if ( m_Val > 0.5 )
        {
            return true;
        }
        return false;
    }
    bool operator () () const
    {
        return Get();
    }

    virtual bool operator= ( bool val )
    {
        return Set( val );
    }
};

// jrg not sure this makes any sense
////==== String Parm ====//
//class StringParm : public Parm
//{
//public:
//  StringParm();
//
//  virtual string Set( string & val );
//  string Get()                                    { return m_String; }
//  string operator () ()                           { return Get(); }
//
//  virtual string operator= (string val)           { return Set( val ); }
//
//protected:
//
//  string m_String;
//};

//==== Driver Group ====//
class DriverGroup
{
public:
    DriverGroup( int Nvar, int Nchoice );
    virtual ~DriverGroup();

    void SetChoice( int choice, int grpid );

    virtual void UpdateGroup( vector< string > parmIDs ) = 0;
    virtual bool ValidDrivers( vector< int > choices ) = 0;

    void SetChoices( const vector< int > &choices );
    vector< int > GetChoices()                    { return m_CurrChoices; }
    int GetNchoice() const                        { return m_Nchoice; }
    int GetNvar() const                           { return m_Nvar; }
    bool IsDriver( int dvar );

    void SetName( const string & name )           { m_Name = name; }
    string GetName()                              { return m_Name; }

    virtual void EncodeXml( xmlNodePtr & node );
    virtual void DecodeXml( xmlNodePtr & node );

    virtual void Test( vector< string > parmIDs, double tol );


protected:

    string m_Name;

    unsigned int m_Nvar;
    unsigned int m_Nchoice;
    vector< int > m_CurrChoices;
};

#endif // !defined(VSP_PARM__INCLUDED_)
