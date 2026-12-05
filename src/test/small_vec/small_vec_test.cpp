//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Unit tests of SmallVec against std::vector: seeded random sequences of operations applied to
// both side by side and compared after every step, for several N and item types, and tests of
// the boundaries around N, self insertion, moves, comparisons and throwing copies.

#include "SmallVec.h"

#include "cpptest.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

//==== Item Types ====//

// Counts of the Tracked items made and destroyed, and of misuses seen.
static long long int g_Live = 0;
static long long int g_Made = 0;
static long long int g_BadUse = 0;
// The copy that throws: copies count down to it from g_CopiesLeft; negative never throws.
static long long int g_CopiesLeft = -1;

static const int c_Alive = 0x5a5a5a5a;
static const int c_Dead = 0x0dead0de;

// An item owning a heap int, counting its constructions and destructions and catching a use
// after destruction.  A moved from item holds no int and compares as -1.  NoexceptMove picks
// whether its move may throw, which makes std::vector and SmallVec copy rather than move it
// when they grow.
template < bool NoexceptMove >
class Tracked
{
public:
    Tracked()
    {
        Init( new int( 0 ) );
    }
    explicit Tracked( int v )
    {
        Init( new int( v ) );
    }
    Tracked( const Tracked & o )
    {
        o.CheckAlive();
        if ( g_CopiesLeft == 0 )
        {
            throw std::runtime_error( "Tracked copy" );
        }
        if ( g_CopiesLeft > 0 )
        {
            g_CopiesLeft--;
        }
        Init( CopyOf( o.m_P ) );
    }
    Tracked( Tracked && o ) noexcept( NoexceptMove )
    {
        o.CheckAlive();
        Init( o.m_P );
        o.m_P = nullptr;
    }
    ~Tracked()
    {
        CheckAlive();
        delete m_P;
        m_P = nullptr;
        m_Magic = c_Dead;
        g_Live--;
    }
    Tracked & operator=( const Tracked & o )
    {
        CheckAlive();
        o.CheckAlive();
        if ( this != &o )
        {
            int *p = CopyOf( o.m_P );
            delete m_P;
            m_P = p;
        }
        return *this;
    }
    Tracked & operator=( Tracked && o ) noexcept( NoexceptMove )
    {
        CheckAlive();
        o.CheckAlive();
        if ( this != &o )
        {
            delete m_P;
            m_P = o.m_P;
            o.m_P = nullptr;
        }
        return *this;
    }

    int Val() const
    {
        CheckAlive();
        if ( m_P )
        {
            return *m_P;
        }
        return -1;
    }

    bool operator==( const Tracked & o ) const
    {
        return Val() == o.Val();
    }
    bool operator!=( const Tracked & o ) const
    {
        return Val() != o.Val();
    }
    bool operator<( const Tracked & o ) const
    {
        return Val() < o.Val();
    }

private:
    void Init( int *p )
    {
        m_P = p;
        m_Magic = c_Alive;
        g_Live++;
        g_Made++;
    }
    void CheckAlive() const
    {
        if ( m_Magic != c_Alive )
        {
            g_BadUse++;
        }
    }
    static int * CopyOf( const int *p )
    {
        if ( p )
        {
            return new int( *p );
        }
        return nullptr;
    }

    int *m_P;
    int m_Magic;
};

typedef Tracked< true > TrackedNx;
typedef Tracked< false > TrackedTh;

// An item that can be moved but not copied.
class MoveOnly
{
public:
    MoveOnly()
    {
    }
    explicit MoveOnly( int v ) : m_P( new int( v ) )
    {
    }
    MoveOnly( MoveOnly && o ) noexcept = default;
    MoveOnly & operator=( MoveOnly && o ) noexcept = default;

    int Val() const
    {
        if ( m_P )
        {
            return *m_P;
        }
        return -1;
    }
    bool operator==( const MoveOnly & o ) const
    {
        return Val() == o.Val();
    }
    bool operator!=( const MoveOnly & o ) const
    {
        return Val() != o.Val();
    }
    bool operator<( const MoveOnly & o ) const
    {
        return Val() < o.Val();
    }

private:
    std::unique_ptr< int > m_P;
};

// An item aligned more strictly than the heap's least alignment.
struct alignas( 64 ) Aligned
{
    double m_V;
};

// Makes an item of each type from an int.
template < class T >
T Make( int v )
{
    return T( v );
}

//==== Checks ====//

// Counts of the steps and checks the random sequences ran.
static long long int g_Steps = 0;
static long long int g_Checks = 0;

// Whether the list's items lie in the list object itself.
template < class T, std::size_t N >
bool InObject( const SmallVec< T, N > & sv )
{
    const char *d = reinterpret_cast< const char* >( sv.data() );
    const char *o = reinterpret_cast< const char* >( &sv );
    return d >= o && d < o + sizeof( sv );
}

// Whether a SmallVec matches a std::vector and keeps its own invariants.
template < class T, std::size_t N >
bool Matches( const SmallVec< T, N > & sv, const std::vector< T > & v )
{
    g_Checks++;
    if ( sv.size() != v.size() || sv.empty() != v.empty() )
    {
        return false;
    }
    if ( sv.capacity() < sv.size() || sv.capacity() < N )
    {
        return false;
    }
    if ( InObject( sv ) != ( sv.capacity() == N ) )
    {
        return false;
    }
    if ( sv.end() - sv.begin() != ( std::ptrdiff_t )sv.size() || sv.data() != sv.begin() )
    {
        return false;
    }
    for ( std::size_t i = 0; i < v.size(); i++ )
    {
        if ( !( sv[i] == v[i] ) || &sv[i] != sv.data() + i )
        {
            return false;
        }
    }
    return true;
}

//==== Random Operation Sequences ====//

// Picks a place from 0 to n.
static std::size_t Place( std::mt19937 & rng, std::size_t n )
{
    return rng() % ( n + 1 );
}

// Picks a size, mostly about N, sometimes well past it, never past max.
static std::size_t PickSize( std::mt19937 & rng, std::size_t n, std::size_t max )
{
    std::size_t s = rng() % ( 3 * n + 4 );
    if ( s > max )
    {
        s = rng() % ( max + 1 );
    }
    return s;
}

static const int c_NumOps = 40;

// Applies operation op to the first pair, with the second pair where it needs another list.
// Lists are kept to max items.  Returns false where a check made inside the operation fails.
template < class T, std::size_t N >
bool ApplyOp( int op, SmallVec< T, N > & sv, std::vector< T > & v, SmallVec< T, N > & sv2, std::vector< T > & v2,
              std::mt19937 & rng, std::size_t max )
{
    int k = rng() % 50;
    std::size_t n = v.size();
    bool room = n < max;

    switch ( op )
    {
    case 0:
        if ( room )
        {
            sv.push_back( Make< T >( k ) );
            v.push_back( Make< T >( k ) );
        }
        break;
    case 1:
        if ( room )
        {
            T a = Make< T >( k );
            T b = Make< T >( k );
            sv.push_back( std::move( a ) );
            v.push_back( std::move( b ) );
        }
        break;
    case 2:
        if ( room )
        {
            T & r = sv.emplace_back( Make< T >( k ) );
            v.emplace_back( Make< T >( k ) );
            if ( &r != &sv.back() )
            {
                return false;
            }
        }
        break;
    case 3:
        if ( n > 0 )
        {
            sv.pop_back();
            v.pop_back();
        }
        break;
    case 4:
        if ( room )
        {
            std::size_t i = Place( rng, n );
            T a = Make< T >( k );
            T b = Make< T >( k );
            typename SmallVec< T, N >::iterator it = sv.insert( sv.begin() + i, std::move( a ) );
            v.insert( v.begin() + i, std::move( b ) );
            if ( it != sv.begin() + i )
            {
                return false;
            }
        }
        break;
    case 5:
        if ( room )
        {
            std::size_t i = Place( rng, n );
            typename SmallVec< T, N >::iterator it = sv.emplace( sv.cbegin() + i, Make< T >( k ) );
            v.emplace( v.cbegin() + i, Make< T >( k ) );
            if ( it != sv.begin() + i )
            {
                return false;
            }
        }
        break;
    case 6:
        if ( n > 0 )
        {
            std::size_t i = rng() % n;
            typename SmallVec< T, N >::iterator it = sv.erase( sv.cbegin() + i );
            v.erase( v.begin() + i );
            if ( it != sv.begin() + i )
            {
                return false;
            }
        }
        break;
    case 7:
        {
            std::size_t i = Place( rng, n );
            std::size_t j = i + Place( rng, n - i );
            typename SmallVec< T, N >::iterator it = sv.erase( sv.begin() + i, sv.begin() + j );
            v.erase( v.begin() + i, v.begin() + j );
            if ( it != sv.begin() + i )
            {
                return false;
            }
        }
        break;
    case 8:
        {
            std::size_t s = PickSize( rng, N, max );
            sv.resize( s );
            v.resize( s );
        }
        break;
    case 9:
        sv.clear();
        v.clear();
        break;
    case 10:
        {
            std::size_t c = sv.capacity();
            std::size_t r = PickSize( rng, N, max );
            sv.reserve( r );
            v.reserve( r );
            if ( sv.capacity() < r || ( r <= c && sv.capacity() != c ) )
            {
                return false;
            }
        }
        break;
    case 11:
        sv.shrink_to_fit();
        v.shrink_to_fit();
        if ( sv.size() <= N && !InObject( sv ) )
        {
            return false;
        }
        if ( sv.size() > N && sv.capacity() != sv.size() )
        {
            return false;
        }
        break;
    case 12:
        {
            // Moves leave the source empty and valid.
            SmallVec< T, N > t( std::move( sv ) );
            std::vector< T > tv( std::move( v ) );
            if ( !sv.empty() || !Matches( t, tv ) )
            {
                return false;
            }
            v.clear();
            sv.push_back( Make< T >( k ) );
            v.push_back( Make< T >( k ) );
            sv = std::move( t );
            v = std::move( tv );
            if ( !t.empty() )
            {
                return false;
            }
        }
        break;
    case 13:
        sv2 = std::move( sv );
        v2 = std::move( v );
        if ( !sv.empty() )
        {
            return false;
        }
        v.clear();
        break;
    case 14:
        sv.swap( sv2 );
        v.swap( v2 );
        break;
    case 15:
        swap( sv, sv2 );
        std::swap( v, v2 );
        break;
    case 16:
        if ( n > 0 )
        {
            std::size_t i = rng() % n;
            sv[i] = Make< T >( k );
            v[i] = Make< T >( k );
            sv.at( i ) = Make< T >( k + 1 );
            v.at( i ) = Make< T >( k + 1 );
            sv.front() = Make< T >( k + 2 );
            v.front() = Make< T >( k + 2 );
            sv.back() = Make< T >( k + 3 );
            v.back() = Make< T >( k + 3 );
            sv.data()[i] = Make< T >( k + 4 );
            v.data()[i] = Make< T >( k + 4 );
        }
        break;
    case 17:
        {
            bool threw = false;
            try
            {
                sv.at( n + rng() % 3 );
            }
            catch ( const std::out_of_range & )
            {
                threw = true;
            }
            const SmallVec< T, N > & csv = sv;
            bool cthrew = false;
            try
            {
                csv.at( n );
            }
            catch ( const std::out_of_range & )
            {
                cthrew = true;
            }
            if ( !threw || !cthrew )
            {
                return false;
            }
        }
        break;
    case 18:
        std::reverse( sv.begin(), sv.end() );
        std::reverse( v.begin(), v.end() );
        break;
    case 19:
        std::sort( sv.begin(), sv.end() );
        std::sort( v.begin(), v.end() );
        break;
    case 20:
        {
            // Every iterator walks the same items as the vector's.
            const SmallVec< T, N > & csv = sv;
            std::size_t i = 0;
            for ( typename SmallVec< T, N >::const_iterator it = csv.cbegin(); it != csv.cend(); ++it, ++i )
            {
                if ( !( *it == v[i] ) )
                {
                    return false;
                }
            }
            i = n;
            for ( typename SmallVec< T, N >::reverse_iterator it = sv.rbegin(); it != sv.rend(); ++it )
            {
                if ( !( *it == v[ --i ] ) )
                {
                    return false;
                }
            }
            i = n;
            for ( typename SmallVec< T, N >::const_reverse_iterator it = csv.crbegin(); it != csv.crend(); ++it )
            {
                if ( !( *it == v[ --i ] ) )
                {
                    return false;
                }
            }
            if ( csv.rend() - csv.rbegin() != ( std::ptrdiff_t )n || csv.begin() != csv.cbegin() || csv.end() != csv.cend() )
            {
                return false;
            }
            if ( n > 0 && ( &csv.front() != csv.data() || &csv.back() != csv.data() + n - 1 || &csv[0] != csv.data() ) )
            {
                return false;
            }
            if ( sv.max_size() < n || sv.max_size() == 0 )
            {
                return false;
            }
        }
        break;
    case 21:
        {
            // Every comparison gives what the vectors' does.
            if ( ( sv == sv2 ) != ( v == v2 ) || ( sv != sv2 ) != ( v != v2 ) ||
                 ( sv < sv2 ) != ( v < v2 ) || ( sv <= sv2 ) != ( v <= v2 ) ||
                 ( sv > sv2 ) != ( v > v2 ) || ( sv >= sv2 ) != ( v >= v2 ) )
            {
                return false;
            }
            if ( !( sv == sv ) || sv != sv || sv < sv || !( sv <= sv ) )
            {
                return false;
            }
        }
        break;
    default:
        break;
    }

    if constexpr ( std::is_copy_constructible< T >::value )
    {
        switch ( op )
        {
        case 22:
            if ( room )
            {
                T a = Make< T >( k );
                sv.push_back( a );
                v.push_back( a );
            }
            break;
        case 23:
            if ( room )
            {
                std::size_t i = Place( rng, n );
                T a = Make< T >( k );
                sv.insert( sv.begin() + i, a );
                v.insert( v.begin() + i, a );
            }
            break;
        case 24:
            {
                std::size_t i = Place( rng, n );
                std::size_t c = rng() % ( 2 * N + 2 );
                if ( n + c <= max )
                {
                    T a = Make< T >( k );
                    typename SmallVec< T, N >::iterator it = sv.insert( sv.begin() + i, c, a );
                    v.insert( v.begin() + i, c, a );
                    if ( it != sv.begin() + i )
                    {
                        return false;
                    }
                }
            }
            break;
        case 25:
            {
                std::size_t i = Place( rng, n );
                std::size_t c = rng() % ( 2 * N + 2 );
                if ( n + c <= max )
                {
                    std::vector< T > src;
                    for ( std::size_t j = 0; j < c; j++ )
                    {
                        src.push_back( Make< T >( rng() % 50 ) );
                    }
                    typename SmallVec< T, N >::iterator it = sv.insert( sv.cbegin() + i, src.begin(), src.end() );
                    v.insert( v.cbegin() + i, src.begin(), src.end() );
                    if ( it != sv.begin() + i )
                    {
                        return false;
                    }
                }
            }
            break;
        case 26:
            if ( n + 3 <= max )
            {
                std::size_t i = Place( rng, n );
                sv.insert( sv.begin() + i, { Make< T >( k ), Make< T >( k + 1 ), Make< T >( k + 2 ) } );
                v.insert( v.begin() + i, { Make< T >( k ), Make< T >( k + 1 ), Make< T >( k + 2 ) } );
            }
            break;
        case 27:
            {
                std::size_t s = PickSize( rng, N, max );
                T a = Make< T >( k );
                sv.resize( s, a );
                v.resize( s, a );
            }
            break;
        case 28:
            {
                std::size_t s = PickSize( rng, N, max );
                T a = Make< T >( k );
                sv.assign( s, a );
                v.assign( s, a );
            }
            break;
        case 29:
            {
                std::size_t s = PickSize( rng, N, max );
                std::vector< T > src;
                for ( std::size_t j = 0; j < s; j++ )
                {
                    src.push_back( Make< T >( rng() % 50 ) );
                }
                sv.assign( src.begin(), src.end() );
                v.assign( src.begin(), src.end() );
            }
            break;
        case 30:
            sv.assign( { Make< T >( k ), Make< T >( k + 1 ) } );
            v.assign( { Make< T >( k ), Make< T >( k + 1 ) } );
            break;
        case 31:
            sv = { Make< T >( k ) };
            v = { Make< T >( k ) };
            break;
        case 32:
            // An item of the list itself, inserted, maybe while the list grows.
            if ( room && n > 0 )
            {
                std::size_t j = rng() % n;
                std::size_t i = Place( rng, n );
                sv.insert( sv.begin() + i, sv[j] );
                v.insert( v.begin() + i, v[j] );
            }
            break;
        case 33:
            if ( room && n > 0 )
            {
                std::size_t j = rng() % n;
                sv.push_back( sv[j] );
                v.push_back( v[j] );
            }
            break;
        case 34:
            if ( room && n > 0 )
            {
                std::size_t j = rng() % n;
                std::size_t i = Place( rng, n );
                sv.emplace( sv.begin() + i, sv[j] );
                v.emplace( v.begin() + i, v[j] );
            }
            break;
        case 35:
            if ( n > 0 )
            {
                std::size_t j = rng() % n;
                std::size_t c = rng() % ( 2 * N + 2 );
                std::size_t i = Place( rng, n );
                if ( n + c <= max )
                {
                    sv.insert( sv.begin() + i, c, sv[j] );
                    v.insert( v.begin() + i, c, v[j] );
                }
            }
            break;
        case 36:
            if ( n > 0 )
            {
                std::size_t j = rng() % n;
                std::size_t s = PickSize( rng, N, max );
                sv.resize( s, sv[j] );
                v.resize( s, v[j] );
            }
            break;
        case 37:
            {
                // Copies between lists held in themselves and on the heap.
                SmallVec< T, N > c( sv );
                if ( !Matches( c, v ) )
                {
                    return false;
                }
                sv2 = sv;
                v2 = v;
                const SmallVec< T, N > & self = sv;
                sv = self;
            }
            break;
        case 38:
            {
                SmallVec< T, N > c( sv2.begin(), sv2.end() );
                std::vector< T > vc( v2.begin(), v2.end() );
                SmallVec< T, N > d( { Make< T >( k ), Make< T >( k + 1 ), Make< T >( k + 2 ) } );
                std::vector< T > vd( { Make< T >( k ), Make< T >( k + 1 ), Make< T >( k + 2 ) } );
                if ( !Matches( c, vc ) || !Matches( d, vd ) )
                {
                    return false;
                }
                sv = c;
                v = vc;
            }
            break;
        case 39:
            {
                std::size_t s = PickSize( rng, N, max );
                SmallVec< T, N > c( s, Make< T >( k ) );
                std::vector< T > vc( s, Make< T >( k ) );
                SmallVec< T, N > d( s );
                std::vector< T > vd( s );
                if ( !Matches( c, vc ) || !Matches( d, vd ) )
                {
                    return false;
                }
                sv2 = c;
                v2 = vc;
            }
            break;
        default:
            break;
        }
    }
    return true;
}

// Runs nseq seeded sequences of nstep random operations on SmallVec< T, N > and std::vector< T >,
// two pairs at a time, and checks them equal after every step.  Returns the failures.
template < class T, std::size_t N >
int RandomSequences( const char *name, int nseq, int nstep, std::size_t max )
{
    int nfail = 0;
    for ( int seq = 0; seq < nseq && nfail < 5; seq++ )
    {
        std::mt19937 rng( 1000 * N + seq );
        SmallVec< T, N > sv[2];
        std::vector< T > v[2];
        for ( int step = 0; step < nstep; step++ )
        {
            int p = rng() % 2;
            int op = rng() % c_NumOps;
            bool ok = ApplyOp( op, sv[p], v[p], sv[1 - p], v[1 - p], rng, max );
            g_Steps++;
            if ( !ok || !Matches( sv[0], v[0] ) || !Matches( sv[1], v[1] ) )
            {
                printf( "SmallVec %s N %d: seed %d step %d op %d differs\n", name, ( int )N, 1000 * ( int )N + seq, step, op );
                nfail++;
                break;
            }
        }
    }
    return nfail;
}

// The random sequences for one item type at every N.
template < class T >
int RandomSequencesAllN( const char *name )
{
    int nfail = 0;
    nfail += RandomSequences< T, 1 >( name, 40, 1500, 12 );
    nfail += RandomSequences< T, 2 >( name, 40, 1500, 16 );
    nfail += RandomSequences< T, 3 >( name, 40, 1500, 20 );
    nfail += RandomSequences< T, 6 >( name, 40, 1500, 30 );
    nfail += RandomSequences< T, 16 >( name, 20, 1500, 60 );
    // N larger than any list the sequence makes.
    nfail += RandomSequences< T, 64 >( name, 20, 1500, 40 );
    return nfail;
}

//==== Throwing Copies ====//

// Whether two lists hold items of the same values.
template < class T, std::size_t N >
bool SameVals( const SmallVec< T, N > & a, const SmallVec< T, N > & b )
{
    if ( a.size() != b.size() )
    {
        return false;
    }
    for ( std::size_t i = 0; i < a.size(); i++ )
    {
        if ( a[i].Val() != b[i].Val() )
        {
            return false;
        }
    }
    return true;
}

// Runs throwing operation op on a list of n items with the copy number nthrow throwing, and
// checks that the list is unchanged where std::vector promises that, or else whole, and that it
// matches std::vector when nothing throws.  Returns whether it threw, or -1 on a failed check.
template < class T, std::size_t N >
int ThrowOp( int op, std::size_t n, long long int nthrow )
{
    SmallVec< T, N > sv;
    std::vector< T > v;
    for ( std::size_t i = 0; i < n; i++ )
    {
        sv.push_back( T( ( int )i ) );
        v.push_back( T( ( int )i ) );
    }
    SmallVec< T, N > before( sv );
    T a( 99 );
    std::vector< T > src;
    for ( int i = 0; i < 3; i++ )
    {
        src.push_back( T( 50 + i ) );
    }

    // Whether std::vector leaves the list unchanged when this operation throws.
    bool strong = false;
    bool threw = false;
    g_CopiesLeft = nthrow;
    try
    {
        switch ( op )
        {
        case 0:
            strong = true;
            sv.push_back( a );
            break;
        case 1:
            strong = true;
            sv.emplace_back( a );
            break;
        case 2:
            strong = true;
            sv.reserve( 4 * n + N + 1 );
            break;
        case 3:
            strong = true;
            sv.insert( sv.end(), a );
            break;
        case 4:
            sv.insert( sv.begin() + n / 2, a );
            break;
        case 5:
            sv.insert( sv.begin() + n / 2, 3, a );
            break;
        case 6:
            sv.insert( sv.begin() + n / 2, src.begin(), src.end() );
            break;
        case 7:
            strong = true;
            sv.resize( 2 * n + 3, a );
            break;
        case 8:
            sv.assign( 2 * n + 3, a );
            break;
        case 9:
            {
                strong = true;
                SmallVec< T, N > c( sv );
            }
            break;
        case 10:
            sv = SmallVec< T, N >( src.begin(), src.end() );
            break;
        case 11:
            strong = true;
            sv.push_back( sv[0] );
            break;
        default:
            break;
        }
    }
    catch ( const std::runtime_error & )
    {
        threw = true;
    }
    g_CopiesLeft = -1;

    if ( sv.size() > sv.capacity() )
    {
        return -1;
    }
    for ( std::size_t i = 0; i < sv.size(); i++ )
    {
        sv[i].Val();
    }
    if ( threw && strong && !SameVals( sv, before ) )
    {
        return -1;
    }
    if ( !threw )
    {
        // The same operation on std::vector.
        switch ( op )
        {
        case 0:
            v.push_back( a );
            break;
        case 1:
            v.emplace_back( a );
            break;
        case 3:
            v.insert( v.end(), a );
            break;
        case 4:
            v.insert( v.begin() + n / 2, a );
            break;
        case 5:
            v.insert( v.begin() + n / 2, 3, a );
            break;
        case 6:
            v.insert( v.begin() + n / 2, src.begin(), src.end() );
            break;
        case 7:
            v.resize( 2 * n + 3, a );
            break;
        case 8:
            v.assign( 2 * n + 3, a );
            break;
        case 10:
            v.assign( src.begin(), src.end() );
            break;
        case 11:
            v.push_back( v[0] );
            break;
        default:
            break;
        }
        if ( !Matches( sv, v ) )
        {
            return -1;
        }
    }
    if ( threw )
    {
        return 1;
    }
    return 0;
}

// Throws at every copy in turn of every throwing operation, for lists held in the object, at
// N, and on the heap.  Returns the failures.
template < class T, std::size_t N >
int ThrowingCopies( int & nthrown )
{
    int nfail = 0;
    std::size_t sizes[] = { 0, N - 1, N, N + 1, 3 * N + 2 };
    for ( int op = 0; op < 12; op++ )
    {
        for ( std::size_t s = 0; s < sizeof( sizes ) / sizeof( sizes[0] ); s++ )
        {
            if ( op == 11 && sizes[s] == 0 )
            {
                continue;
            }
            for ( long long int nthrow = 0; nthrow < 1000; nthrow++ )
            {
                int r = ThrowOp< T, N >( op, sizes[s], nthrow );
                if ( r < 0 )
                {
                    printf( "SmallVec throwing copy: op %d size %d copy %lld fails\n", op, ( int )sizes[s], nthrow );
                    nfail++;
                    break;
                }
                if ( r == 0 )
                {
                    break;
                }
                nthrown++;
            }
        }
    }
    return nfail;
}

//==== Test Suite ====//

class SmallVecTestSuite : public Test::Suite
{
public:
    SmallVecTestSuite()
    {
        TEST_ADD( SmallVecTestSuite::RandomIntTest )
        TEST_ADD( SmallVecTestSuite::RandomTrackedTest )
        TEST_ADD( SmallVecTestSuite::RandomMoveOnlyTest )
        TEST_ADD( SmallVecTestSuite::BoundaryTest )
        TEST_ADD( SmallVecTestSuite::SelfInsertTest )
        TEST_ADD( SmallVecTestSuite::MoveCopySwapTest )
        TEST_ADD( SmallVecTestSuite::ComparisonTest )
        TEST_ADD( SmallVecTestSuite::AtTest )
        TEST_ADD( SmallVecTestSuite::InputIteratorTest )
        TEST_ADD( SmallVecTestSuite::ThrowingCopyTest )
        TEST_ADD( SmallVecTestSuite::AlignmentTest )
        TEST_ADD( SmallVecTestSuite::HelperTest )
    }

private:
    void RandomIntTest();
    void RandomTrackedTest();
    void RandomMoveOnlyTest();
    void BoundaryTest();
    void SelfInsertTest();
    void MoveCopySwapTest();
    void ComparisonTest();
    void AtTest();
    void InputIteratorTest();
    void ThrowingCopyTest();
    void AlignmentTest();
    void HelperTest();
};

void SmallVecTestSuite::RandomIntTest()
{
    long long int s0 = g_Steps;
    TEST_ASSERT( RandomSequencesAllN< int >( "int" ) == 0 );
    printf( "SmallVec int: %lld steps\n", g_Steps - s0 );
}

// Every item made is destroyed once, and none is used after it is destroyed.
void SmallVecTestSuite::RandomTrackedTest()
{
    long long int s0 = g_Steps;
    long long int m0 = g_Made;
    TEST_ASSERT( RandomSequencesAllN< TrackedNx >( "Tracked" ) == 0 );
    TEST_ASSERT( RandomSequencesAllN< TrackedTh >( "Tracked throwing move" ) == 0 );
    TEST_ASSERT( g_Live == 0 );
    TEST_ASSERT( g_BadUse == 0 );
    printf( "SmallVec Tracked: %lld steps, %lld items made, %lld live, %lld misused\n", g_Steps - s0, g_Made - m0, g_Live, g_BadUse );
}

void SmallVecTestSuite::RandomMoveOnlyTest()
{
    long long int s0 = g_Steps;
    TEST_ASSERT( RandomSequencesAllN< MoveOnly >( "MoveOnly" ) == 0 );
    printf( "SmallVec MoveOnly: %lld steps\n", g_Steps - s0 );
}

// Growing past N moves the items to the heap, shrinking back keeps them there, and
// shrink_to_fit brings them back.
void SmallVecTestSuite::BoundaryTest()
{
    {
        SmallVec< TrackedNx, 4 > sv;
        std::vector< TrackedNx > v;
        TEST_ASSERT( sv.capacity() == 4 && InObject( sv ) );
        for ( int i = 0; i < 4; i++ )
        {
            sv.push_back( TrackedNx( i ) );
            v.push_back( TrackedNx( i ) );
            TEST_ASSERT( InObject( sv ) && sv.capacity() == 4 );
        }
        sv.push_back( TrackedNx( 4 ) );
        v.push_back( TrackedNx( 4 ) );
        TEST_ASSERT( !InObject( sv ) && sv.capacity() >= 5 );
        TEST_ASSERT( Matches( sv, v ) );

        sv.pop_back();
        v.pop_back();
        TEST_ASSERT( !InObject( sv ) );
        sv.shrink_to_fit();
        TEST_ASSERT( InObject( sv ) && sv.capacity() == 4 );
        TEST_ASSERT( Matches( sv, v ) );

        sv.resize( 9 );
        v.resize( 9 );
        sv.shrink_to_fit();
        TEST_ASSERT( !InObject( sv ) && sv.capacity() == 9 );
        TEST_ASSERT( Matches( sv, v ) );
        sv.resize( 4 );
        v.resize( 4 );
        sv.shrink_to_fit();
        TEST_ASSERT( InObject( sv ) && Matches( sv, v ) );

        sv.reserve( 2 );
        TEST_ASSERT( sv.capacity() == 4 && InObject( sv ) );
        sv.reserve( 5 );
        TEST_ASSERT( sv.capacity() == 5 && !InObject( sv ) && Matches( sv, v ) );
        sv.clear();
        TEST_ASSERT( sv.empty() && sv.capacity() == 5 );
        sv.shrink_to_fit();
        TEST_ASSERT( sv.empty() && InObject( sv ) );

        bool threw = false;
        try
        {
            sv.reserve( sv.max_size() + 1 );
        }
        catch ( const std::length_error & )
        {
            threw = true;
        }
        TEST_ASSERT( threw );
    }
    TEST_ASSERT( g_Live == 0 );

    // One item in itself.
    SmallVec< int, 1 > one;
    one.push_back( 7 );
    TEST_ASSERT( InObject( one ) );
    one.push_back( 8 );
    TEST_ASSERT( !InObject( one ) && one[0] == 7 && one[1] == 8 );
    one.erase( one.begin() );
    one.shrink_to_fit();
    TEST_ASSERT( InObject( one ) && one.size() == 1 && one[0] == 8 );
}

// Inserting or appending an item of the list itself, as the list grows past N and within it.
void SmallVecTestSuite::SelfInsertTest()
{
    for ( int n = 1; n <= 9; n++ )
    {
        for ( int j = 0; j < n; j++ )
        {
            for ( int i = 0; i <= n; i++ )
            {
                SmallVec< TrackedNx, 4 > sv;
                std::vector< TrackedNx > v;
                for ( int k = 0; k < n; k++ )
                {
                    sv.push_back( TrackedNx( k ) );
                    v.push_back( TrackedNx( k ) );
                }
                sv.insert( sv.begin() + i, sv[j] );
                v.insert( v.begin() + i, v[j] );
                TEST_ASSERT( Matches( sv, v ) );
                sv.insert( sv.begin() + i, 3, sv[j] );
                v.insert( v.begin() + i, 3, v[j] );
                TEST_ASSERT( Matches( sv, v ) );
                sv.emplace( sv.begin() + i, sv[j] );
                v.emplace( v.begin() + i, v[j] );
                TEST_ASSERT( Matches( sv, v ) );
                sv.push_back( sv[j] );
                v.push_back( v[j] );
                TEST_ASSERT( Matches( sv, v ) );
                sv.emplace_back( sv[j] );
                v.emplace_back( v[j] );
                TEST_ASSERT( Matches( sv, v ) );
                sv.resize( sv.size() + 5, sv[j] );
                v.resize( v.size() + 5, v[j] );
                TEST_ASSERT( Matches( sv, v ) );
                sv.push_back( std::move( sv[j] ) );
                v.push_back( std::move( v[j] ) );
                TEST_ASSERT( Matches( sv, v ) );
            }
        }
    }
    TEST_ASSERT( g_Live == 0 && g_BadUse == 0 );
}

// Copies, moves and swaps between lists held in themselves and on the heap.
void SmallVecTestSuite::MoveCopySwapTest()
{
    int sizes[] = { 0, 1, 2, 3, 4, 5, 9 };
    int nsize = sizeof( sizes ) / sizeof( sizes[0] );
    for ( int a = 0; a < nsize; a++ )
    {
        for ( int b = 0; b < nsize; b++ )
        {
            SmallVec< TrackedNx, 3 > sa;
            SmallVec< TrackedNx, 3 > sb;
            std::vector< TrackedNx > va;
            std::vector< TrackedNx > vb;
            for ( int i = 0; i < sizes[a]; i++ )
            {
                sa.push_back( TrackedNx( i ) );
                va.push_back( TrackedNx( i ) );
            }
            for ( int i = 0; i < sizes[b]; i++ )
            {
                sb.push_back( TrackedNx( 100 + i ) );
                vb.push_back( TrackedNx( 100 + i ) );
            }

            SmallVec< TrackedNx, 3 > ca( sa );
            TEST_ASSERT( Matches( ca, va ) );
            ca = sb;
            TEST_ASSERT( Matches( ca, vb ) );

            // A heap block is handed over; items held in the object are moved one by one.
            const TrackedNx *pa = sa.data();
            bool heap = !InObject( sa );
            SmallVec< TrackedNx, 3 > ma( std::move( sa ) );
            TEST_ASSERT( sa.empty() && InObject( sa ) && Matches( ma, va ) );
            TEST_ASSERT( heap == ( ma.data() == pa ) );
            sa = std::move( ma );
            TEST_ASSERT( ma.empty() && Matches( sa, va ) );

            sa.swap( sb );
            TEST_ASSERT( Matches( sa, vb ) && Matches( sb, va ) );
            swap( sa, sb );
            TEST_ASSERT( Matches( sa, va ) && Matches( sb, vb ) );
            sa.swap( sa );
            TEST_ASSERT( Matches( sa, va ) );

            ca = std::move( sb );
            TEST_ASSERT( sb.empty() && Matches( ca, vb ) );
            sb = sa;
            SmallVec< TrackedNx, 3 > & self = sa;
            sa = std::move( self );
            TEST_ASSERT( Matches( sa, va ) && Matches( sb, va ) );

            // Assigned and moved into lists held on the heap and in themselves.
            sb.resize( 7 );
            sb = std::move( sa );
            TEST_ASSERT( Matches( sb, va ) && sa.empty() );
        }
    }

    SmallVec< MoveOnly, 2 > ma;
    ma.push_back( MoveOnly( 1 ) );
    ma.emplace_back( 2 );
    SmallVec< MoveOnly, 2 > mb( std::move( ma ) );
    TEST_ASSERT( ma.empty() && mb.size() == 2 && mb[1].Val() == 2 );
    mb.emplace_back( 3 );
    ma = std::move( mb );
    TEST_ASSERT( mb.empty() && ma.size() == 3 && ma[2].Val() == 3 );
    TEST_ASSERT( g_Live == 0 && g_BadUse == 0 );
}

// Comparisons of every pair of short lists give what std::vector's do.
void SmallVecTestSuite::ComparisonTest()
{
    std::vector< std::vector< int > > lists;
    lists.push_back( std::vector< int >() );
    for ( int a = 0; a < 3; a++ )
    {
        lists.push_back( { a } );
        for ( int b = 0; b < 3; b++ )
        {
            lists.push_back( { a, b } );
            lists.push_back( { a, b, a, b, 1 } );
        }
    }
    int nbad = 0;
    for ( std::size_t i = 0; i < lists.size(); i++ )
    {
        for ( std::size_t j = 0; j < lists.size(); j++ )
        {
            const std::vector< int > & va = lists[i];
            const std::vector< int > & vb = lists[j];
            SmallVec< int, 2 > a( va.begin(), va.end() );
            SmallVec< int, 2 > b( vb.begin(), vb.end() );
            if ( ( a == b ) != ( va == vb ) || ( a != b ) != ( va != vb ) || ( a < b ) != ( va < vb ) ||
                 ( a <= b ) != ( va <= vb ) || ( a > b ) != ( va > vb ) || ( a >= b ) != ( va >= vb ) )
            {
                nbad++;
            }
        }
    }
    TEST_ASSERT( nbad == 0 );
}

void SmallVecTestSuite::AtTest()
{
    SmallVec< int, 2 > sv = { 1, 2, 3 };
    TEST_ASSERT( sv.at( 2 ) == 3 );
    int nthrown = 0;
    std::size_t bad[] = { 3, 4, ( std::size_t )-1 };
    for ( int i = 0; i < 3; i++ )
    {
        try
        {
            sv.at( bad[i] );
        }
        catch ( const std::out_of_range & )
        {
            nthrown++;
        }
    }
    sv.clear();
    try
    {
        const SmallVec< int, 2 > & csv = sv;
        csv.at( 0 );
    }
    catch ( const std::out_of_range & )
    {
        nthrown++;
    }
    TEST_ASSERT( nthrown == 4 );
}

// Ranges read once through, from an input iterator.
void SmallVecTestSuite::InputIteratorTest()
{
    std::istringstream s0( "1 2 3 4 5 6 7" );
    SmallVec< int, 3 > sv( ( std::istream_iterator< int >( s0 ) ), std::istream_iterator< int >() );
    std::vector< int > v = { 1, 2, 3, 4, 5, 6, 7 };
    TEST_ASSERT( Matches( sv, v ) );

    std::istringstream s1( "8 9" );
    sv.assign( std::istream_iterator< int >( s1 ), std::istream_iterator< int >() );
    v = { 8, 9 };
    TEST_ASSERT( Matches( sv, v ) );

    std::istringstream s2( "10 11 12" );
    SmallVec< int, 3 >::iterator it = sv.insert( sv.begin() + 1, std::istream_iterator< int >( s2 ), std::istream_iterator< int >() );
    v = { 8, 10, 11, 12, 9 };
    TEST_ASSERT( Matches( sv, v ) && it == sv.begin() + 1 );

    // Two ints are a count and a value, not a range.
    SmallVec< int, 3 > cv( 5, 2 );
    std::vector< int > vcv( 5, 2 );
    TEST_ASSERT( Matches( cv, vcv ) );
    cv.assign( 2, 9 );
    vcv.assign( 2, 9 );
    TEST_ASSERT( Matches( cv, vcv ) );
    cv.insert( cv.begin(), 4, 1 );
    vcv.insert( vcv.begin(), 4, 1 );
    TEST_ASSERT( Matches( cv, vcv ) );

    // Explicit conversions to and from std::vector.
    std::vector< int > back( cv.begin(), cv.end() );
    TEST_ASSERT( back == vcv );
    SmallVec< int, 3 > from( vcv.begin(), vcv.end() );
    TEST_ASSERT( from == cv );
}

// A copy throwing at any point leaves the list as it was where std::vector promises that, and
// never leaks or destroys an item twice, whether or not the items' move can throw.
void SmallVecTestSuite::ThrowingCopyTest()
{
    int nthrown = 0;
    int nfail = 0;
    nfail += ThrowingCopies< TrackedNx, 1 >( nthrown );
    nfail += ThrowingCopies< TrackedNx, 3 >( nthrown );
    nfail += ThrowingCopies< TrackedTh, 1 >( nthrown );
    nfail += ThrowingCopies< TrackedTh, 3 >( nthrown );
    TEST_ASSERT( nfail == 0 );
    TEST_ASSERT( g_Live == 0 && g_BadUse == 0 );
    printf( "SmallVec throwing copies: %d throws\n", nthrown );
}

void SmallVecTestSuite::AlignmentTest()
{
    SmallVec< Aligned, 3 > sv;
    sv.push_back( Aligned{ 1.0 } );
    TEST_ASSERT( reinterpret_cast< std::size_t >( sv.data() ) % 64 == 0 );
    sv.resize( 10 );
    TEST_ASSERT( reinterpret_cast< std::size_t >( sv.data() ) % 64 == 0 && sv[0].m_V == 1.0 );
}

// The StlHelper functions for a SmallVec.
void SmallVecTestSuite::HelperTest()
{
    typedef SmallVec< int, 4 > IntVec;
    IntVec sv = { 3, 1, 3, 2, 3 };
    TEST_ASSERT( vector_contains_val( sv, 2 ) && !vector_contains_val( sv, 5 ) );
    TEST_ASSERT( vector_find_val( sv, 2 ) == 3 && vector_find_val( sv, 5 ) == -1 );
    std::vector< int > ind;
    vector_find_val_multiple( sv, 3, ind );
    TEST_ASSERT( ind == std::vector< int >( { 0, 2, 4 } ) );
    vector_insert_after( sv, 1, 7 );
    TEST_ASSERT( sv == IntVec( { 3, 1, 7, 3, 2, 3 } ) );
    vector_remove_val( sv, 3 );
    TEST_ASSERT( sv == IntVec( { 1, 7, 2 } ) );
    vector_remove_val( sv, sv[1] );
    TEST_ASSERT( sv == IntVec( { 1, 2 } ) );
}

int main()
{
    Test::Suite ts;
    ts.add( std::unique_ptr< Test::Suite >( new SmallVecTestSuite ) );
    Test::TextOutput output( Test::TextOutput::Verbose );
    bool ok = ts.run( output, true );
    printf( "SmallVec: %lld random steps, %lld checks against std::vector\n", g_Steps, g_Checks );
    if ( ok )
    {
        return EXIT_SUCCESS;
    }
    return EXIT_FAILURE;
}
