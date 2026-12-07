//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#if !defined(VSP_STL_HELPER__INCLUDED_)
#define VSP_STL_HELPER__INCLUDED_

#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <limits>
#include <unordered_set>
#include <cstdlib>
#include <utility>
using std::vector;
#include <APIDefines.h>


//==== Find Interval for Single Valued Increasing or Decreasing Array ===//
int find_interval( const vector< double > & vals, double val );

//==== Interpolate ===//
double interpolate( const vector< double > & vals, double val, int interval );

//==== Interpolate in Map ====//
double interpolate( const std::map< double, int > & val_map, double key, bool * in_range = nullptr );

//==== Assign Range Into Vector At Cursor =====//
// Assign the elements of src into dest starting at index idest, growing dest only when needed.
// Assigning into existing elements (rather than clearing and re-inserting) reuses their nested
// heap allocations across repeated updates.  Returns the index one past the last element
// written -- the caller trims dest to the final cursor when all ranges have been written.
template <class T>
int AssignRangeAt( vector < T > &dest, int idest, const vector < T > &src )
{
    int n = src.size();
    if ( ( int )dest.size() < idest + n )
    {
        dest.resize( idest + n );
    }
    for ( int i = 0; i < n; i++ )
    {
        dest[ idest + i ] = src[ i ];
    }
    return idest + n;
}

//==== A Sequence Grown From One Element Out At Both Ends ====//
// For building something like a chain of edges, which starts from one element and takes others
// at either end, never removing any.  Those added after the first are kept behind it in order;
// those added ahead of it are kept nearest the first first, so both ends grow by push_back.
// GetVector() turns the second lot round once and puts it ahead of the first.
template <class T>
class TwoEndedVector
{
public:
    explicit TwoEndedVector( const T & first )
    {
        m_Back.push_back( first );
    }

    void push_front( const T & val )
    {
        m_Front.push_back( val );
    }

    void push_back( const T & val )
    {
        m_Back.push_back( val );
    }

    const T & front() const
    {
        if ( m_Front.empty() )
        {
            return m_Back.front();
        }
        return m_Front.back();
    }

    const T & back() const
    {
        return m_Back.back();
    }

    vector< T > GetVector() const
    {
        vector< T > vec;
        vec.reserve( m_Front.size() + m_Back.size() );
        vec.insert( vec.end(), m_Front.rbegin(), m_Front.rend() );
        vec.insert( vec.end(), m_Back.begin(), m_Back.end() );
        return vec;
    }

private:

    vector< T > m_Front;    // Added ahead of the first, nearest it first
    vector< T > m_Back;     // The first, then those added after it
};

//==== Check If Vector Contains Val =====//
template <class T>
bool vector_contains_val( const vector< T > & vec, T const & val )
{
    for ( int i = 0 ; i < ( int )vec.size() ; i++ )
    {
        if ( val == vec[i] )
        {
            return true;
        }
    }
    return false;
}

//==== Check If Vector Contains Val =====//
template <class T>
bool vector_contains_val_approx( const vector< T > & vec, T const & val, T const & tol )
{
    for ( int i = 0 ; i < ( int )vec.size() ; i++ )
    {
        if ( std::abs( val - vec[i] ) < tol )
        {
            return true;
        }
    }
    return false;
}

//==== Delete All Items From Vector Matching Val ====//
template <class T>
void vector_remove_val( vector< T > & vec, T const & val )
{
    vector< T > new_vector;
    new_vector.reserve( vec.size() );
    for ( int i = 0 ; i < ( int )vec.size() ; i++ )
    {
        if ( val != vec[i] )
        {
            new_vector.push_back( vec[i] );
        }
    }
    vec = new_vector;
}

//==== Delete All Items From Vector Matching rem_vec ====//
template <class T>
void vector_remove_vector( vector< T > & vec, const vector< T > & rem_vec )
{
    for ( int i = 0 ; i < ( int )rem_vec.size() ; i++ )
    {
        vector_remove_val( vec, rem_vec[i] );
    }
}

//==== Delete Vector of Indices from Vector ====//
template <class T>
void vector_remove_indices( vector< T > & vec, const vector< int > & indices )
{
    vector< int > sorted_indices = indices;

    // sort indices from smallest to largest, each once
    std::sort( sorted_indices.begin(), sorted_indices.end() );
    sorted_indices.erase( std::unique( sorted_indices.begin(), sorted_indices.end() ), sorted_indices.end() );

    // work from largest index to smallest to prevent indexing issues
    while ( !sorted_indices.empty() )
    {
        vec.erase( vec.begin() + sorted_indices.back() );
        sorted_indices.pop_back();
    }
}

//==== Delete Referenced Objects from Vector ====//
template <class T>
void vector_delete_indices( vector< T > & vec, const vector< int > & indices )
{
    // each index once, so no object is deleted twice
    vector< int > sorted_indices = indices;
    std::sort( sorted_indices.begin(), sorted_indices.end() );
    sorted_indices.erase( std::unique( sorted_indices.begin(), sorted_indices.end() ), sorted_indices.end() );

    for ( int i = 0 ; i < ( int )sorted_indices.size() ; i++ )
    {
        delete vec[sorted_indices[i]];
    }
}

template <class T>
int vector_find_minimum( const vector < T > & vec )
{
    int imin = 0;
    T vmin = vec[imin];
    for ( int i = 1; i < vec.size(); i++ )
    {
        if ( vec[i] < vmin )
        {
            imin = i;
            vmin = vec[imin];
        }
    }
    return imin;
}

template <class T>
int vector_find_maximum( const vector < T > & vec )
{
    int imin = 0;
    T vmin = vec[imin];
    for ( int i = 1; i < vec.size(); i++ )
    {
        if ( vec[i] > vmin )
        {
            imin = i;
            vmin = vec[imin];
        }
    }
    return imin;
}

template <class T>
void vector_insert_after( vector< T > & vec, int indx , T const & val )
{
    vector< T > new_vector;
    new_vector.reserve( vec.size() + 1 );
    int i;
    for ( i = 0 ; i <= indx ; i++ )
    {
        new_vector.push_back( vec[i] );
    }
    new_vector.push_back( val );
    for ( ; i < vec.size() ; i++ )
    {
        new_vector.push_back( vec[i] );
    }

    vec = new_vector;
}

//==== Find Index of Vector Where Val =====//
template <class T>
int vector_find_val( const vector< T > & vec, T const & val )
{
    for ( int i = 0 ; i < ( int )vec.size() ; i++ )
    {
        if ( val == vec[i] )
        {
            return i;
        }
    }
    return -1;
}

template <class T>
void vector_find_val_multiple( const vector< T > & vec, T const & val, vector< int > & indvec )
{
    indvec.clear();
    indvec.reserve( vec.size() );
    for ( int i = 0 ; i < ( int )vec.size() ; i++ )
    {
        if ( val == vec[i] )
        {
            indvec.push_back( i );
        }
    }
}

template <class T>
bool vector_remove_consecutive_duplicates( vector< T > & vec )
{
    bool condup = false;
    vector < int > dupindx;
    dupindx.reserve( 2 * vec.size() );

    int n = vec.size();
    for ( int i = 0 ; i < n ; i++ )
    {
        int inext = i + 1;
        if ( inext >= n )
        {
            inext -= n;
        }

        if ( vec[i] == vec[inext] )
        {
            dupindx.push_back( i );
            dupindx.push_back( inext );
            condup = true;
        }
    }

    if ( condup )
    {
        vector < T > newvec;
        newvec.reserve( vec.size() );
        for ( int i = 0 ; i < n ; i++ )
        {
            if ( !vector_contains_val( dupindx, i ) )
            {
                newvec.push_back( vec[i] );
            }
        }
        vec = newvec;
    }
    return condup;
}

//==== Find Index of Vector Where Val =====//
template <class T>
int vector_find_val( const vector< T > & vec, T const & val, T const & tol )
{
    for ( int i = 0 ; i < ( int )vec.size() ; i++ )
    {
        if ( std::abs( val - vec[i] ) < tol )
        {
            return i;
        }
    }
    return -1;
}

//==== Find Index of Vector nearest to val =====//
template <class T>
int vector_find_nearest( const vector< T > & vec, T const & val )
{
    int ibest = -1;
    T dist = std::numeric_limits< T >::max();
    for ( int i = 0 ; i < ( int )vec.size() ; i++ )
    {
        T d = std::abs( val - vec[i] );
        if ( d < dist )
        {
            ibest = i;
            dist = d;
        }
    }
    return ibest;
}

template <class T>
std::pair < int, int > vector_find_duplicates( const vector < T > & vec, int i0 = 0 )
{
    for ( int i = i0; i < ( int )vec.size() - 1; i++ )
    {
        for ( int j = i + 1; j < ( int )vec.size(); j++ )
        {
            if ( vec[i] == vec[j] )
            {
                return std::pair < int, int > ( i, j );
            }
        }
    }

    return std::pair < int, int > ( -1, -1 );
}

template <class T>
bool vector_contains_duplicates( const vector < T > & vec )
{
    for ( int i = 0; i < ( int )vec.size() - 1; i++ )
    {
        for ( int j = i + 1; j < ( int )vec.size(); j++ )
        {
            if ( vec[i] == vec[j] )
            {
                return true;
            }
        }
    }

    return false;
}

//==== Clamp Value Between Two Vals ====//
template <typename T>
T Clamp( const T& value, const T& low, const T& high )
{
    return value < low ? low : ( value > high ? high : value );
}

//=== Return Index to Closest Element in Vector
int ClosestElement( const vector< double > & vec, double const & val );

// Return int with sign of passed val.
template < typename T >
int sgn( T val )
{
    return ( T( 0 ) < val ) - ( val < T( 0 ) );
}

template < typename T >
int ReorderVectorIndex( vector < T > &vec, int index, int action )
{
    int new_index = index;
    vector< T > new_vec;
    new_vec.reserve( vec.size() );
    if ( action == vsp::REORDER_MOVE_TOP || action == vsp::REORDER_MOVE_BOTTOM )
    {
        if ( action == vsp::REORDER_MOVE_TOP )
        {
            new_vec.push_back( vec[index] );
            new_index = 0;
        }

        for ( int i = 0 ; i < ( int )vec.size() ; i++ )
        {
            if ( i != index )
            {
                new_vec.push_back( vec[ i ] );
            }
        }

        if ( action == vsp::REORDER_MOVE_BOTTOM )
        {
            new_index = new_vec.size();
            new_vec.push_back( vec[index] );
        }
    }
    else if ( action == vsp::REORDER_MOVE_UP || action == vsp::REORDER_MOVE_DOWN )
    {
        for ( int i = 0 ; i < ( int )vec.size() ; i++ )
        {
            if ( i < ( int )( vec.size() - 1 ) &&
                 ( ( action == vsp::REORDER_MOVE_DOWN && i == index ) ||
                   ( action == vsp::REORDER_MOVE_UP   && ( i + 1 ) == index ) ) )
            {
                new_vec.push_back( vec[i + 1] );
                new_vec.push_back( vec[i] );
                i++;

                if ( action == vsp::REORDER_MOVE_UP )
                {
                    new_index = index - 1;
                }
                else if (action == vsp::REORDER_MOVE_DOWN )
                {
                    new_index = index + 1;
                }
            }
            else
            {
                new_vec.push_back( vec[i] );
            }
        }
    }

    vec = new_vec;

    return new_index;
}

template <class T>
void vector_remove_duplicates( vector< T > & vec )
{
    std::sort( vec.begin(), vec.end() );
    auto it = std::unique( vec.begin(), vec.end() );
    vec.erase( it, vec.end() );
}

template <class T>
void vector_remove_duplicates_preserve_order( vector< T > & vec )
{
    std::unordered_set < T > data_set;
    auto it = std::stable_partition( vec.begin(), vec.end(), [&]( T n )
    {
        bool ret = !data_set.count( n ); // returns true if the item has not been "seen"
        data_set.insert( n );
        return ret;
    } );

    vec.erase( it, vec.end() );
}

std::string string_vec_serialize( const vector < std::string > & str_vec );

#endif
