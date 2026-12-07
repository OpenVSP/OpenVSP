//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "StringUtil.h"
#include "FastFormat.h"
#include "APIDefines.h"
#include <cctype>
#include <algorithm>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <cstdlib>

void StringUtil::change_from_to( char *str, const char &from, const char &to )
{
    int i = 0;
    while( str[i] != 0 )
    {
        if ( str[i] == from )
        {
            str[i] = to;
        }
        i++;
    }
}

//==== Change All "from" Characters -> "to" Characters ====//
void StringUtil::change_from_to( string & str, const char &from, const char &to )
{
    for ( int i = 0 ; i < ( int )str.size() ; i++ )
    {
        if ( str[i] == from )
        {
            str[i] = to;
        }
    }
}


//==== Replace First Instance of From String with To String ====//
bool StringUtil::replace_once( string & str, const string & from, const string & to )
{
    size_t start_pos = str.find(from);
    if(start_pos == std::string::npos)
        return false;
    str.replace(start_pos, from.length(), to);
    return true;
}

//==== Replace All Instances of From String with To String ====//
void StringUtil::replace_all( string & str, const string & from, const string & to  )
{
    if(from.empty())
        return;

    // Built anew, so each replacement costs its own length, not the rest of the string's.  The search resumes
    // after each match in str, so a 'to' that contains 'from', like 'yx' for 'x', is not replaced again.
    string out;
    size_t last_pos = 0;
    size_t start_pos = 0;
    while((start_pos = str.find(from, last_pos)) != std::string::npos)
    {
        out.append( str, last_pos, start_pos - last_pos );
        out.append( to );
        last_pos = start_pos + from.length();
    }

    if ( last_pos == 0 )
    {
        return;
    }

    out.append( str, last_pos, std::string::npos );
    str.swap( out );
}

//==== Remove All Instances of c in str ====//
void StringUtil::remove_all( string& str, const char& c )
{
    size_t found = str.find( c );
    if ( found != std::string::npos )
    {
        str.erase( std::remove( str.begin(), str.end(), c ), str.end() );
    }
}

//==== Change All "_" Characters -> " " Characters ====//
void StringUtil::change_underscore_to_space( string & str )
{
    StringUtil::change_from_to( str, '_', ' ' );
}

void StringUtil::change_space_to_underscore( string & str )
{
    StringUtil::change_from_to( str, ' ', '_' );
}

//==== Remove Leading Characters that match c =====//
void StringUtil::remove_leading( string & str, char c )
{
    unsigned int i;
    for ( i = 0 ; i < ( int )str.size() ; i++ )
    {
        if ( str[i] != c )
        {
            break;
        }
    }

    if ( i > 0 )
    {
        str.replace( 0, i, "" );
    }
}

//==== Remove Trailiner Characters that match c =====//
void StringUtil::remove_trailing( string & str, char c )
{
    int i;
    for ( i = ( int )str.size() - 1 ; i > 0 ; i-- )
    {
        if ( str[i] != c )
        {
            break;
        }
    }

    if ( i < ( int )str.size() - 1 )
    {
        str.replace( i + 1, str.size() - i, "" );
    }
}

void StringUtil::remove_leading_trailing( string & str, char c )
{
    remove_leading( str, c );
    remove_trailing( str, c );
}

bool StringUtil::string_is_number( const string &str )
{
    for (char const &c : str)
    {
        // using the std::isdigit() function
        if ( std::isdigit( c ) == 0 )
            return false;
    }
    return true;
}

//==== Convert Int To String =====//
string StringUtil::int_to_string( int i, const char* format )
{
    char str[256];
    snprintf( str, sizeof( str ), format, i );
    return string( str );
}

//==== Convert Double To String =====//
string StringUtil::double_to_string( double v, const char* format  )
{
    char str[256];
    snprintf( str, sizeof( str ), format, v );
    return string( str );
}

//==== Convert Vec3d to a string with values separated by spaces ====//
string StringUtil::vec3d_to_string(const vec3d & vec, const char* format)
{
    char str[256];
    snprintf( str, sizeof( str ), format, vec[0], vec[1], vec[2] );
    return string( str );
}

//==== Count Number of Chars that match c =====//
int StringUtil::count_char_matches( const string & str, char c )
{
    int cnt = 0;
    for ( int i = 0 ; i < ( int )str.size() ; i++ )
    {
        if ( str[i] == c )
        {
            cnt++;
        }
    }

    return cnt;
}


//==== Compute A Hash From String (Not Unique but Close I Think) =====//
int StringUtil::compute_hash( const string & str )
{
    int hash = 0;

    for ( int i = 0 ; i < (int)str.size() ; i++ )
    {
        hash += str[i];
        hash += (hash << 10);
        hash ^= (hash >> 6);
    }

    // final avalanche
    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);

    return hash;
}

// Natural order compare: digit runs are compared by numeric value, so "PARM_2" < "PARM_10"
// Strings that differ only in leading zeros fall back to plain string order, so no two
// different strings compare equal.
// Returns <0, 0, >0 like strcmp
int StringUtil::natural_compare( const string &a, const string &b )
{
    size_t i = 0;
    size_t j = 0;
    while ( i < a.size() && j < b.size() )
    {
        if ( isdigit( (unsigned char)a[i] ) && isdigit( (unsigned char)b[j] ) )
        {
            // skip leading zeros, then the longer digit run is the larger number
            while ( i < a.size() && a[i] == '0' )
            {
                i++;
            }
            while ( j < b.size() && b[j] == '0' )
            {
                j++;
            }
            size_t si = i;
            size_t sj = j;
            while ( i < a.size() && isdigit( (unsigned char)a[i] ) )
            {
                i++;
            }
            while ( j < b.size() && isdigit( (unsigned char)b[j] ) )
            {
                j++;
            }
            if ( i - si < j - sj )
            {
                return -1;
            }
            if ( i - si > j - sj )
            {
                return 1;
            }
            int c = a.compare( si, i - si, b, sj, j - sj );
            if ( c != 0 )
            {
                return c;
            }
        }
        else
        {
            if ( (unsigned char)a[i] < (unsigned char)b[j] )
            {
                return -1;
            }
            if ( (unsigned char)a[i] > (unsigned char)b[j] )
            {
                return 1;
            }
            i++;
            j++;
        }
    }
    if ( i < a.size() )
    {
        return 1;
    }
    if ( j < b.size() )
    {
        return -1;
    }
    return a.compare( b );
}

string StringUtil::get_delim( int delim_type )
{
    switch(delim_type)
    {
        case vsp::DELIM_COMMA:
            return string( ", " );
        case vsp::DELIM_USCORE:
            return string( "_" );
        case vsp::DELIM_SPACE:
            return string( " " );
        case vsp::DELIM_NONE:
        default:
            return string( "" );
    }
}

string StringUtil::truncateFileName( const string &fn, int len )
{
    string trunc( fn );
    if ( (int)trunc.length() > len )
    {
        trunc.erase( 0, trunc.length() - len );
        trunc.replace( 0, 3, "..." );
    }
    return trunc;
}


string StringUtil::NasFmt( double input )
{
    input = input + 0.0;
    double ainput = std::abs( input );
    if ( input > 0 )  // Positive branch
    {
        if ( ainput == 0.0 )
        {
            return string( "%08.2e" );
        }
        else if ( ainput < 0.001 )  // Small magnitude, scientific notation
        {
            return string( "%8.2e" );
        }
        else if ( ainput < 10.0 )
        {
            return string( "%8.6f" );
        }
        else if ( ainput < 100.0 )
        {
            return string( "%8.5f" );
        }
        else if ( ainput < 1000.0 )
        {
            return string( "%8.4f" );
        }
        else if ( ainput < 10000.0 )
        {
            return string( "%8.3f" );
        }
        else if ( ainput < 100000.0 )
        {
            return string( "%8.2f" );
        }
        else if ( ainput < 1000000.0 )
        {
            return string( "%8.1f" );
        }
        else if ( ainput < 10000000.0 )
        {
            return string( "%7.0f." ); // Shrink and pad with decimal
        }
        else
        {
            return string( "%8.2e" );  // Big magnitude, scientific notation
        }
    }
    else
    {
        if ( ainput == 0.0 )
        {
            return string( "%08.1e" );
        }
        else if ( ainput < 0.001 )  // Small magnitude, scientific notation
        {
            return string( "%8.1e" );
        }
        else if ( ainput < 10.0 )
        {
            return string( "%8.5f" );
        }
        else if ( ainput < 100.0 )
        {
            return string( "%8.4f" );
        }
        else if ( ainput < 1000.0 )
        {
            return string( "%8.3f" );
        }
        else if ( ainput < 10000.0 )
        {
            return string( "%8.2f" );
        }
        else if ( ainput < 100000.0 )
        {
            return string( "%8.1f" );
        }
        else if ( ainput < 1000000.0 )
        {
            return string( "%7.0f." ); // Shrink and pad with decimal
        }
        else
        {
            return string( "%8.1e" );
        }
    }
}

void StringUtil::AppendNas( string &out, double input )
{
    double x = input + 0.0;
    double ax = std::abs( x );
    if ( x > 0 )
    {
        if ( ax < 0.001 )
        {
            FastFormat::AppendE( out, input, 8, 2 );
        }
        else if ( ax < 10.0 )
        {
            FastFormat::AppendF( out, input, 8, 6 );
        }
        else if ( ax < 100.0 )
        {
            FastFormat::AppendF( out, input, 8, 5 );
        }
        else if ( ax < 1000.0 )
        {
            FastFormat::AppendF( out, input, 8, 4 );
        }
        else if ( ax < 10000.0 )
        {
            FastFormat::AppendF( out, input, 8, 3 );
        }
        else if ( ax < 100000.0 )
        {
            FastFormat::AppendF( out, input, 8, 2 );
        }
        else if ( ax < 1000000.0 )
        {
            FastFormat::AppendF( out, input, 8, 1 );
        }
        else if ( ax < 10000000.0 )
        {
            FastFormat::AppendF( out, input, 7, 0 );
            out += '.';
        }
        else
        {
            FastFormat::AppendE( out, input, 8, 2 );
        }
    }
    else
    {
        if ( ax == 0.0 )
        {
            char buf[64];
            snprintf( buf, sizeof( buf ), "%08.1e", input );
            out += buf;
        }
        else if ( ax < 0.001 )
        {
            FastFormat::AppendE( out, input, 8, 1 );
        }
        else if ( ax < 10.0 )
        {
            FastFormat::AppendF( out, input, 8, 5 );
        }
        else if ( ax < 100.0 )
        {
            FastFormat::AppendF( out, input, 8, 4 );
        }
        else if ( ax < 1000.0 )
        {
            FastFormat::AppendF( out, input, 8, 3 );
        }
        else if ( ax < 10000.0 )
        {
            FastFormat::AppendF( out, input, 8, 2 );
        }
        else if ( ax < 100000.0 )
        {
            FastFormat::AppendF( out, input, 8, 1 );
        }
        else if ( ax < 1000000.0 )
        {
            FastFormat::AppendF( out, input, 7, 0 );
            out += '.';
        }
        else
        {
            FastFormat::AppendE( out, input, 8, 1 );
        }
    }
}

// strtok replacement from https://stackoverflow.com/questions/26522583/c-strtok-skips-second-token-or-consecutive-delimiter
// ... modified to fix 'const' and 'static' attributes, remove superfluous variable 'tkn'
char *paxtok( std::string * str, const char *seps )
{
    static char *pos = nullptr;
    char *tpos;
    static char savech;

    // Specific actions for first and subsequent calls.

    if ( str && str->size() )
    {
        // First call, set pointer.
        pos = const_cast< char* >( str->c_str() );
        savech = 'x';
    }
    else
    {
        // Subsequent calls, check we've done first.

        if (pos == nullptr)
        {
            return nullptr;
        }
        // Then put character back and advance.

        while ( *pos != '\0' )
        {
            pos++;
        }
        *pos++ = savech;
    }

    // Detect previous end of string.

    if ( savech == '\0' )
    {
        return nullptr;
    }

    // Now we have pos pointing to first character.
    // Find first separator or nul.

    tpos = pos;
    while (*tpos != '\0')
    {
        if ( strchr( seps, *tpos ) )
        {
            break;
        }
        tpos++;
    }

    savech = *tpos;
    *tpos = '\0';

    return pos;
}

std::vector < string > StringUtil::csv_to_vecstr( const char * str )
{
    string str_copy( str );
    str_copy += '\0';

    // parse line by ','
    std::vector < string > vecstr;
    char *f = paxtok( &str_copy, "," );
    while ( f != nullptr )
    {
        vecstr.emplace_back( f );
        f = paxtok ( nullptr, "," );
    }

    return vecstr;
}

void StringUtil::parse_table( const char * str, int len, std::vector < std::vector < string > > & table )
{
    std::string str_copy( str );
    str_copy += '\0';

    // Parse lines by \n
    std::vector < string > lines;
    char *l = paxtok( &str_copy, "\n" );
    while ( l != nullptr )
    {
        lines.emplace_back( l );
        lines.back() += '\0';
        l = paxtok ( nullptr, "\n" );
    }

    table.resize( lines.size() );
    int ncol = 0;
    for ( int i = 0; i < (int)lines.size(); i++ )
    {
        // Parse fields by \t
        char *f = paxtok( &lines[i], "\t" );
        while ( f != nullptr )
        {
            table[i].emplace_back( f );
            f = paxtok ( nullptr, "\t" );
        }

        if ( (int)table[i].size() > ncol )
        {
            ncol = table[i].size();
        }
    }

    // ensure all rows have same number of columns.
    for ( int i = 0; i < (int)table.size(); i++ )
    {
        table[i].resize( ncol );
    }
}

void StringUtil::split_comp_tag_name( const string & str, string & gname, string & sname )
{
    gname = str;
    sname = string();

    size_t spos = str.rfind( "_Surf" );
    if ( spos == string::npos )
    {
        return;
    }

    gname = str.substr( 0, spos );
    sname = str.substr( spos );

    // The plate token is always two characters when it is there at all.
    if ( gname.size() >= 2 )
    {
        string plate = gname.substr( gname.size() - 2 );
        if ( plate == "_S" || plate == "_V" || plate == "_H" || plate == "_C" )
        {
            gname = gname.substr( 0, gname.size() - 2 );
        }
    }
}
