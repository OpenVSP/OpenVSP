//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//
// AdvLink.cpp: implementation of the AdvLink classes.
//
//////////////////////////////////////////////////////////////////////

#include "ScriptMgr.h"
#include "AdvLink.h"
#include "AdvLinkMgr.h"
#include "ParmMgr.h"
#include "IDMgr.h"
#include "APIErrorMgr.h"
#include "StringUtil.h"
#include "StlHelper.h"
#include "MessageMgr.h"
#include "XmlUtil.h"
#include <algorithm>
#include <cstdio>
#include <fstream>
#include <sstream>

#ifndef NOREGEXP
#include <regex>
#endif

//===== Encode Variable Def =====//
xmlNodePtr VarDef::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr var_node =  xmlNewChild( node, nullptr, BAD_CAST"VarDef", nullptr );

    XmlUtil::SetStringProp( var_node, "Name", m_VarName );
    XmlUtil::SetStringProp( var_node, "ParmID", m_ParmID );

    return var_node;
}

//===== Dencode Variable Def =====//
xmlNodePtr VarDef::DecodeXml( xmlNodePtr & var_node )
{
    if ( var_node )
    {
        m_VarName = XmlUtil::FindStringProp( var_node, "Name", m_VarName );
        m_ParmID  = IDMgr.RemapRefID( XmlUtil::FindStringProp( var_node, "ParmID", string() ) );

    }
    return var_node;
}

//=====================================================================================//
//=====================================================================================//
//=====================================================================================//

//==== Constructor ====//
AdvLink::AdvLink()
{
    m_ValidScript = false;
}

//==== Destructor ====//
AdvLink::~AdvLink()
{

}

bool AdvLink::ValidateParms()
{
    MessageData errMsgData;
    errMsgData.m_String = "Error";

    // Check if Parms still exist. If not, delete the variable and issue a warning to the user.
    bool all_valid_flag = true;

    vector < VarDef > valid_input_vars;
    for ( int i = 0 ; i < (int)m_InputVars.size() ; i++ )
    {
        if ( ParmMgr.FindParm( m_InputVars[i].m_ParmID ) )
        {
            valid_input_vars.push_back( m_InputVars[i] );
        }
        else
        {
            errMsgData.m_IntVec.push_back( vsp::VSP_CANT_FIND_PARM );
            char buf[255];
            snprintf( buf, sizeof( buf ), "Error: Advanced Link Input Variable %s (ID: %s) No Longer Exists\n", m_InputVars[i].m_VarName.c_str(), m_InputVars[i].m_ParmID.c_str() );
            errMsgData.m_StringVec.emplace_back( string( buf ) );
            all_valid_flag = false;
        }
    }

    m_InputVars.clear();
    m_InputVars = valid_input_vars;

    vector < VarDef > valid_output_vars;

    for ( int i = 0 ; i < (int)m_OutputVars.size() ; i++ )
    {
        if ( ParmMgr.FindParm( m_OutputVars[i].m_ParmID ) )
        {
            valid_output_vars.push_back( m_OutputVars[i] );
        }
        else
        {
            errMsgData.m_IntVec.push_back( vsp::VSP_CANT_FIND_PARM );
            char buf[255];
            snprintf( buf, sizeof( buf ), "Error: Advanced Link Output Variable %s (ID: %s) No Longer Exists\n", m_OutputVars[i].m_VarName.c_str(), m_OutputVars[i].m_ParmID.c_str() );
            errMsgData.m_StringVec.emplace_back( string( buf ) );
            all_valid_flag = false;
        }
    }

    m_OutputVars.clear();
    m_OutputVars = valid_output_vars;

    if ( !all_valid_flag )
    {
        MessageMgr::getInstance().SendAll( errMsgData );
        m_ValidScript = false;
    }

    return all_valid_flag;
}

bool AdvLink::DuplicateVarName( const string & name )
{
    for ( int i = 0 ; i < (int)m_InputVars.size() ; i++ )
    {
        if ( m_InputVars[i].m_VarName == name )
            return true;
    }
    for ( int i = 0 ; i < (int)m_OutputVars.size() ; i++ )
    {
        if ( m_OutputVars[i].m_VarName == name )
            return true;
    }
    return false;
}

bool AdvLink::DuplicateVarParm( const string & parm_id )
{
    for ( int i = 0 ; i < (int)m_InputVars.size() ; i++ )
    {
        if ( m_InputVars[i].m_ParmID == parm_id )
            return true;
    }
    for ( int i = 0 ; i < (int)m_OutputVars.size() ; i++ )
    {
        if ( m_OutputVars[i].m_ParmID == parm_id )
            return true;
    }
    return false;
}

string AdvLink::MakeVarNameUnique( const string & name )
{
    string base_name = name;
    std::string::size_type loc = base_name.find_last_of( '_' );
    if ( loc != base_name.npos )
    {
        string suffix = base_name.substr( loc + 1 );

        if ( StringUtil::string_is_number( suffix ) )
        {
            base_name = base_name.substr( 0, loc );
        }
    }

    string candidate = base_name;

    int i = 1;
    while ( DuplicateVarName( candidate ) )
    {
        candidate = base_name + "_" + std::to_string( i );
        i++;
    }
    return candidate;
}

void AdvLink::SetName( const string & name )
{
    m_Name = name;
    AttachAttrCollection();
}

void AdvLink::AddVar( const string & parm_id, const string & var_name, bool input_flag )
{
    Parm* parm_ptr = ParmMgr.FindParm( parm_id );
    if ( !parm_ptr )
        return;

    VarDef pd;
    pd.m_ParmID = parm_id;
    pd.m_VarName = var_name;

    AddVar( pd, input_flag );
}

void AdvLink::AddVar( const VarDef & pd, bool input_flag )
{
    if ( input_flag )
        m_InputVars.push_back( pd );
    else
        m_OutputVars.push_back( pd );

}

void AdvLink::DeleteVar( int index, bool input_flag )
{
    if ( input_flag && index >= 0 && index < (int)m_InputVars.size() )
    {
        m_InputVars.erase( m_InputVars.begin() + index );
    }
    else if ( !input_flag && index >= 0 && index < (int)m_OutputVars.size() )
    {
        m_OutputVars.erase( m_OutputVars.begin() + index );
    }
}

//==== Delete a variable by name.  Returns false when there is no such
//==== variable, which lets the caller report a useful error. ====//
bool AdvLink::DeleteVar( const string & var_name, bool input_flag )
{
    vector< VarDef > *vars = &m_OutputVars;
    if ( input_flag )
    {
        vars = &m_InputVars;
    }

    for ( int i = 0; i < ( int )vars->size(); i++ )
    {
        if ( ( *vars )[i].m_VarName == var_name )
        {
            DeleteVar( i, input_flag );
            return true;
        }
    }

    return false;
}

void AdvLink::DeleteAllVars( bool input_flag )
{
    if ( input_flag )
    {
        m_InputVars.clear();
    }
    else
    {
        m_OutputVars.clear();
    }
}

void AdvLink::UpdateInputVarName( int index, const string & var_name, bool changeincode )
{
    if ( index >= 0 && index < (int)m_InputVars.size() )
    {
        if ( changeincode )
        {
            SearchReplaceCode( m_InputVars[ index ].m_VarName, var_name );
        }

        m_InputVars[ index ].m_VarName = var_name;
    }
}

void AdvLink::UpdateOutputVarName( int index, const string & var_name, bool changeincode )
{
    if ( index >= 0 && index < (int)m_OutputVars.size() )
    {
        if ( changeincode )
        {
            SearchReplaceCode( m_OutputVars[ index ].m_VarName, var_name );
        }

        m_OutputVars[ index ].m_VarName = var_name;
    }
}

string AdvLink::GetInputVarName( int index )
{
    if ( index >= 0 && index < (int)m_InputVars.size() )
    {
        return m_InputVars[ index ].m_VarName;
    }
    return string();
}

string AdvLink::GetOutputVarName( int index )
{
    if ( index >= 0 && index < (int)m_OutputVars.size() )
    {
        return m_OutputVars[ index ].m_VarName;
    }
    return string();
}

int AdvLink::ReorderInputVar( int index, int action )
{
    if ( index >= 0 && index < (int)m_InputVars.size() )
    {
        return ReorderVectorIndex( m_InputVars, index, action );
    }
    return index;
}

int AdvLink::ReorderOutputVar( int index, int action )
{
    if ( index >= 0 && index < (int)m_OutputVars.size() )
    {
        return ReorderVectorIndex( m_OutputVars, index, action );
    }
    return index;
}

void AdvLink::UpdateInputsCGPNames()
{
    for ( int i = 0; i < m_InputVars.size(); i++ )
    {
        ParmMgr.GetNames( m_InputVars[i].m_ParmID, m_InputVars[i].m_CName, m_InputVars[i].m_GName, m_InputVars[i].m_PName );
    }
}

void AdvLink::UpdateOutputsCGPNames()
{
    for ( int i = 0; i < m_OutputVars.size(); i++ )
    {
        ParmMgr.GetNames( m_OutputVars[i].m_ParmID, m_OutputVars[i].m_CName, m_OutputVars[i].m_GName, m_OutputVars[i].m_PName );
    }
}

bool cmpVarDefVar ( const VarDef & a, const VarDef & b )
{
    return StringUtil::natural_compare( a.m_VarName, b.m_VarName ) < 0;
}

bool cmpVarDefCGP ( const VarDef & a, const VarDef & b )
{
    if ( a.m_CName != b.m_CName )
    {
        return a.m_CName < b.m_CName;
    }

    if ( a.m_GName != b.m_GName )
    {
        return a.m_GName < b.m_GName;
    }

    return a.m_PName < b.m_PName;
}

int AdvLink::SortInputsVar( int index )
{
    string parmid;
    if ( index >= 0 && index < (int)m_InputVars.size() )
    {
        parmid = m_InputVars[ index ].m_ParmID;
    }

    sort( m_InputVars.begin(), m_InputVars.end(), cmpVarDefVar );

    if ( !parmid.empty() )
    {
        for ( int i = 0; i < m_InputVars.size(); i++ )
        {
            if ( parmid == m_InputVars[ i ].m_ParmID )
            {
                return i;
            }
        }
    }
    return index;
}

int AdvLink::SortInputsCGP( int index )
{
    UpdateInputsCGPNames();

    string parmid;
    if ( index >= 0 && index < (int)m_InputVars.size() )
    {
        parmid = m_InputVars[ index ].m_ParmID;
    }

    sort( m_InputVars.begin(), m_InputVars.end(), cmpVarDefCGP );

    if ( !parmid.empty() )
    {
        for ( int i = 0; i < m_InputVars.size(); i++ )
        {
            if ( parmid == m_InputVars[ i ].m_ParmID )
            {
                return i;
            }
        }
    }
    return index;
}

int AdvLink::SortOutputsVar( int index )
{
    string parmid;
    if ( index >= 0 && index < (int)m_OutputVars.size() )
    {
        parmid = m_OutputVars[ index ].m_ParmID;
    }

    sort( m_OutputVars.begin(), m_OutputVars.end(), cmpVarDefVar );

    if ( !parmid.empty() )
    {
        for ( int i = 0; i < m_OutputVars.size(); i++ )
        {
            if ( parmid == m_OutputVars[ i ].m_ParmID )
            {
                return i;
            }
        }
    }
    return index;
}

int AdvLink::SortOutputsCGP( int index )
{
    UpdateOutputsCGPNames();

    string parmid;
    if ( index >= 0 && index < (int)m_OutputVars.size() )
    {
        parmid = m_OutputVars[ index ].m_ParmID;
    }

    sort( m_OutputVars.begin(), m_OutputVars.end(), cmpVarDefCGP );

    if ( !parmid.empty() )
    {
        for ( int i = 0; i < m_OutputVars.size(); i++ )
        {
            if ( parmid == m_OutputVars[ i ].m_ParmID )
            {
                return i;
            }
        }
    }
    return index;
}

void AdvLink::SetVar( const string & var_name, double val )
{
    //==== Look For Var ====//
    for ( int i = 0 ; i < (int)m_OutputVars.size() ; i++ )
    {
        if ( m_OutputVars[i].m_VarName == var_name )
        {
            Parm* parm_ptr = ParmMgr.FindParm(  m_OutputVars[i].m_ParmID );
            if ( parm_ptr && val > -1.0e15 && !parm_ptr->GetLinkUpdateFlag() )
            {
                parm_ptr->SetFromLink( val );
            }
            else if ( parm_ptr && val <= -1.0e15)
            {
                MessageData errMsgData;
                errMsgData.m_String = "Error";

                errMsgData.m_IntVec.push_back( vsp::VSP_LINK_OUTPUT_NOT_ASSIGNED );
                char buf[255];
                snprintf( buf, sizeof( buf ), "Warning: Advanced link output variable '%s' (%s, %s) not set.\n", var_name.c_str(), parm_ptr->GetName().c_str(), parm_ptr->GetID().c_str() );
                errMsgData.m_StringVec.emplace_back( string( buf ) );
                MessageMgr::getInstance().SendAll( errMsgData );
            }
            else if ( parm_ptr )
            {
                MessageData errMsgData;
                errMsgData.m_String = "Error";

                errMsgData.m_IntVec.push_back( vsp::VSP_LINK_LOOP_DETECTED );
                char buf[255];
                snprintf( buf, sizeof( buf ), "Warning: Updating advanced link output variable '%s' (%s, %s) would initiate a link loop.  Stopping.\n", var_name.c_str(), parm_ptr->GetName().c_str(), parm_ptr->GetID().c_str() );
                errMsgData.m_StringVec.emplace_back( string( buf ) );
                MessageMgr::getInstance().SendAll( errMsgData );
            }
            else
            {
                MessageData errMsgData;
                errMsgData.m_String = "Error";

                errMsgData.m_IntVec.push_back( vsp::VSP_CANT_FIND_PARM );
                char buf[255];
                snprintf( buf, sizeof( buf ), "Error: Advanced link output variable '%s' not found.\n", var_name.c_str() );
                errMsgData.m_StringVec.emplace_back( string( buf ) );
                MessageMgr::getInstance().SendAll( errMsgData );
            }
            break;
        }
    }
}

double AdvLink::GetVar( const string & var_name )
{
    //==== Look For Var ====//
    for ( int i = 0 ; i < (int)m_InputVars.size() ; i++ )
    {
        if ( m_InputVars[i].m_VarName == var_name )
        {
            Parm* parm_ptr = ParmMgr.FindParm(  m_InputVars[i].m_ParmID );
            if ( parm_ptr )
            {
                return parm_ptr->Get();
            }
        }
    }
    return 0.0;
}

bool AdvLink::BuildScript()
{
    string script;

    m_ValidScript = false;

    //==== Write Comment ====//
    string comment;
    comment = "//==== Adv Link: " + m_Name + " Generated Script ====//\n\n";
    script.append( comment );

    //==== Write Vars ====//
    for ( int i = 0 ; i < (int)m_InputVars.size() ; i++ )
    {
        string vdef = "double " + m_InputVars[i].m_VarName + " =  0;\n";
        script.append( vdef );
    }
    for ( int i = 0 ; i < (int)m_OutputVars.size() ; i++ )
    {
        string vdef = "double " + m_OutputVars[i].m_VarName + " =  -1.0e15;\n";
        script.append( vdef );
    }

    //==== Load Input ====//
    script.append( "\nvoid LoadInput()\n{\n" );
    for ( int i = 0 ; i < (int)m_InputVars.size() ; i++ )
    {
        string idef = "   " + m_InputVars[i].m_VarName + " = GetVar( \"" + m_InputVars[i].m_VarName + "\" );\n";
        script.append( idef );
    }
    script.append( "}\n\n" );

    //==== Load Output ====//
    script.append( "void LoadOutput()\n{\n" );
    for ( int i = 0 ; i < (int)m_OutputVars.size() ; i++ )
    {
        string idef = "   SetVar( \"" + m_OutputVars[i].m_VarName + "\", " + m_OutputVars[i].m_VarName + " );\n";
        script.append( idef );
    }
    script.append( "}\n\n" );

    script.append( "void UpdateLink()\n{\n" );
    script.append( "    LoadInput();\n\n" );

    int offset = std::count( script.begin(), script.end(), '\n' );

    script.append( m_ScriptCode );
    script.append( "\n    LoadOutput();\n" );
    script.append( "\n    Update();\n}\n" );

    m_CompleteScript = script;

    string module_name = "AdvLink_" + std::to_string( offset ) + "_" + m_Name;

    ScriptMgr.RemoveScript( m_OldModuleName );
    m_OldModuleName = module_name;


    ScriptMgr.ClearMessages();
    m_ScriptModule = ScriptMgr.ReadScriptFromMemory( module_name, m_CompleteScript );

    if ( m_ScriptModule.size() == 0 )
    {
        m_ScriptErrors = ScriptMgr.GetMessages();

        MessageData errMsgData;
        errMsgData.m_String = "Error";

        errMsgData.m_IntVec.push_back( vsp::VSP_ADV_LINK_BUILD_FAIL );
        errMsgData.m_StringVec.emplace_back( m_ScriptErrors );

        // Temporarially suppress error manager printing because ScriptMgr.ReadScriptFromMemory
        // will have already dumped the same errors to the console.  We don't want to eliminate
        // that print site, so instead we silence this one.
        vsp::ErrorMgr.SilenceErrors();
        MessageMgr::getInstance().SendAll( errMsgData );
        vsp::ErrorMgr.PrintOnErrors();

        return false;
    }

    m_ValidScript = true;
    return true;
}

bool AdvLink::UpdateLink( const string & pid )
{
    //==== Check Parm  ====//
    Parm* parm_ptr = ParmMgr.FindParm( pid );
    if ( !parm_ptr )
        return false;
 
    //==== Look For Var ====//
    bool run_link = false;
    for ( int i = 0 ; i < (int)m_InputVars.size() ; i++ )
    {
        if ( m_InputVars[i].m_ParmID == pid  )
            run_link = true;
    }

    if ( !run_link )
        return false;

    AdvLinkMgr.SetActiveLink( this );

    //==== Call Script ====//
    ScriptMgr.ExecuteScript( m_ScriptModule.c_str(), "void UpdateLink()" );

    return true;
}

void AdvLink::ForceUpdate()
{
    AdvLinkMgr.SetActiveLink( this );

    //==== Call Script ====//
    ScriptMgr.ExecuteScript( m_ScriptModule.c_str(), "void UpdateLink()" );
}

vector< string > AdvLink::GetInputNames()
{
    vector< VarDef > in_vars = GetInputVars();
    vector < string > in_names( in_vars.size() );

    for ( int i = 0; i < in_vars.size(); i++ )
    {
        in_names[i] = in_vars[i].m_VarName;
    }

    return in_names;
}

vector< string > AdvLink::GetInputParms()
{
    vector< VarDef > in_vars = GetInputVars();
    vector < string > in_parms( in_vars.size() );

    for ( int i = 0; i < in_vars.size(); i++ )
    {
        in_parms[i] = in_vars[i].m_ParmID;
    }

    return in_parms;
}

vector< string > AdvLink::GetOutputNames()
{
    vector< VarDef > out_vars = GetOutputVars();
    vector < string > out_names( out_vars.size() );

    for ( int i = 0; i < out_vars.size(); i++ )
    {
        out_names[i] = out_vars[i].m_VarName;
    }

    return out_names;
}

vector< string > AdvLink::GetOutputParms()
{
    vector< VarDef > out_vars = GetOutputVars();
    vector < string > out_parms( out_vars.size() );

    for ( int i = 0; i < out_vars.size(); i++ )
    {
        out_parms[i] = out_vars[i].m_ParmID;
    }

    return out_parms;
}

//==== Encode Contents of Adv Link Into XML Tree ====//
xmlNodePtr AdvLink::EncodeXml( xmlNodePtr & node )
{
    xmlNodePtr adv_link_node = xmlNewChild( node, nullptr, BAD_CAST"AdvLink", nullptr );

    XmlUtil::SetStringProp( adv_link_node, "Name", m_Name );
    string safe_script_code = XmlUtil::ConvertToXMLSafeChars( m_ScriptCode );
    XmlUtil::AddStringNode( adv_link_node, "ScriptCode", safe_script_code  );

    xmlNodePtr input_vars_node = xmlNewChild( adv_link_node, nullptr, BAD_CAST"InputVars", nullptr );
    for ( int i = 0 ; i < (int)m_InputVars.size() ; i++ )
    {
        m_InputVars[i].EncodeXml( input_vars_node );
    }
    xmlNodePtr output_vars_node = xmlNewChild( adv_link_node, nullptr, BAD_CAST"OutputVars", nullptr );
    for ( int i = 0 ; i < (int)m_OutputVars.size() ; i++ )
    {
        m_OutputVars[i].EncodeXml( output_vars_node );
    }

    //==== Attribute Data ====//
    m_AdvLinkAttrCollection.EncodeXml( adv_link_node );

    return adv_link_node;
}

//==== Decode Contents of Adv Link From XML Tree ====//
xmlNodePtr AdvLink::DecodeXml( xmlNodePtr & adv_link_node )
{
    if ( adv_link_node )
    {
        m_Name = XmlUtil::FindStringProp( adv_link_node, "Name", m_Name );
        string safe_script_code = XmlUtil::FindString( adv_link_node, "ScriptCode", string() );
        m_ScriptCode = XmlUtil::ConvertFromXMLSafeChars( safe_script_code );

        //==== Input Vars ====//
        xmlNodePtr input_node = XmlUtil::GetNode( adv_link_node, "InputVars", 0 );
        vector< xmlNodePtr > input_nodes = XmlUtil::GetNodes( input_node, "VarDef" );
        unsigned int num_input = ( unsigned int )input_nodes.size();
        m_InputVars.resize(num_input);
        for ( int i = 0 ; i < num_input ; i++ )
        {
            xmlNodePtr var_def_node = input_nodes[i];
            m_InputVars[i].DecodeXml( var_def_node );
        }

        //==== Output Vars ====//
        xmlNodePtr output_node = XmlUtil::GetNode( adv_link_node, "OutputVars", 0 );
        vector< xmlNodePtr > output_nodes = XmlUtil::GetNodes( output_node, "VarDef" );
        unsigned int num_output = ( unsigned int )output_nodes.size();
        m_OutputVars.resize(num_output);
        for ( int i = 0 ; i < num_output ; i++ )
        {
            xmlNodePtr var_def_node = output_nodes[i];
            m_OutputVars[i].DecodeXml( var_def_node );
        }

        DropRepeatedParms();

        //==== Attribute Data ====//
        m_AdvLinkAttrCollection.DecodeXml( adv_link_node );

    }

    return adv_link_node;
}

bool AdvLink::SaveCode( const string & file_name )
{
    std::ofstream os( file_name );
    if ( os )
    {
        os << m_ScriptCode;
        return true;
    }
    return false;
}

bool AdvLink::ReadCode( const string & file_name )
{
    std::ifstream t(file_name.c_str());
    std::stringstream buffer;
    buffer << t.rdbuf();

    string buffer_string = buffer.str();

    if ( buffer_string.size() > 0 )
    {
        m_ScriptCode = buffer_string;
        BuildScript();
        return true;
    }
    return false;
}

// The variable that uses parm_id, or nullptr.
static const VarDef* FindParmUse( const vector < VarDef > & vars, const string & parm_id )
{
    for ( int i = 0 ; i < (int)vars.size() ; i++ )
    {
        if ( vars[i].m_ParmID == parm_id )
        {
            return &vars[i];
        }
    }
    return nullptr;
}

// Keeps the first use of each Parm, inputs before outputs, and drops the later ones.  The
// code's uses of a dropped variable are renamed to the variable that keeps its Parm.
void AdvLink::DropRepeatedParms()
{
    MessageData errMsgData;
    errMsgData.m_String = "Error";

    vector < VarDef > used;
    vector < VarDef > input_vars;
    vector < VarDef > output_vars;
    int nin = (int)m_InputVars.size();
    for ( int i = 0 ; i < nin + (int)m_OutputVars.size() ; i++ )
    {
        VarDef vd;
        if ( i < nin )
        {
            vd = m_InputVars[i];
        }
        else
        {
            vd = m_OutputVars[i - nin];
        }

        const VarDef* first = FindParmUse( used, vd.m_ParmID );
        if ( first )
        {
            errMsgData.m_IntVec.push_back( vsp::VSP_INVALID_ID );
            char buf[512];
            snprintf( buf, sizeof( buf ), "Error: Advanced Link %s uses Parm %s more than once.  Variable %s is dropped and the code uses %s in its place.\n", m_Name.c_str(), vd.m_ParmID.c_str(), vd.m_VarName.c_str(), first->m_VarName.c_str() );
            errMsgData.m_StringVec.emplace_back( string( buf ) );
            SearchReplaceCode( vd.m_VarName, first->m_VarName );
        }
        else
        {
            used.push_back( vd );
            if ( i < nin )
            {
                input_vars.push_back( vd );
            }
            else
            {
                output_vars.push_back( vd );
            }
        }
    }

    if ( !errMsgData.m_IntVec.empty() )
    {
        m_InputVars = input_vars;
        m_OutputVars = output_vars;
        MessageMgr::getInstance().SendAll( errMsgData );
    }
}

void AdvLink::SearchReplaceCode( const string & from, const string & to )
{
#ifdef NOREGEXP
    StringUtil::replace_all( m_ScriptCode, from, to );
#else
    // Whatever is searched for gets spliced into a regular expression, so
    // anything regex treats specially has to be escaped first.  Without this a
    // '.' in the search string matches any character.
    static const std::regex esc_chars( R"([.^$|()\[\]{}*+?\\])" );
    string from_escaped = std::regex_replace( from, esc_chars, R"(\$&)" );

    // The group reference is written two digits wide on purpose.  Spelled
    // "$1", a replacement that starts with a digit is swallowed into the group
    // number: "$1" followed by "12.3" reads as group 112 then ".3", which drops
    // the leading character of the replacement along with the captured
    // delimiter.  The delimiter after the name is looked ahead at, not taken,
    // so it can also start the next match, as in "a*a".
    m_ScriptCode = regex_replace( m_ScriptCode, std::regex( "([^\\w]|^)" + from_escaped + "(?=[^\\w]|$)" ), "$01" + to );
#endif
}
