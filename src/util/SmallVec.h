//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// SmallVec< T, N >, a vector that holds up to N items in itself and more on the heap.
//
// A SmallVec has the interface of std::vector< T >, with the same meaning, so either can stand in
// for the other: the same member types, constructors, assignment, element access, iterators,
// capacity, modifiers and comparisons.  Its iterators are pointers.  Its items lie in the object
// until a list grows past N, when they move to the heap, as std::vector keeps them; a list
// shrunk back stays on the heap until shrink_to_fit, which brings a list of N or fewer back in.
//
// Use it for many objects that each own a short list that is nearly always N items or fewer and
// that are made and destroyed often, such as the edges of a mesh node: most lists then never
// allocate.  Do not use it for large or unbounded lists, for a few lists, where pooling or
// reserve already remove the allocations, or for lists moved or swapped often -- a move of a
// list held in the object moves its items one by one and leaves pointers and iterators into it
// dangling, where std::vector hands over its heap block.  Every object grows by N * sizeof( T ),
// whether its list is empty or not.
//
// Left out of std::vector's interface: allocators (a SmallVec uses std::allocator< T > for its
// heap block), and the C++20 erase and erase_if.  swap and the move of a list held in the object
// move items, so they can throw where T's move can and are not noexcept.

#if !defined(VSP_SMALL_VEC__INCLUDED_)
#define VSP_SMALL_VEC__INCLUDED_

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

template < class T, std::size_t N >
class SmallVec
{
    static_assert( N > 0, "SmallVec holds at least one item in itself" );

    // Enables a member template for iterators only, so ( count, value ) is not taken as a range.
    template < class It >
    using RequireIter = typename std::enable_if< std::is_convertible< typename std::iterator_traits< It >::iterator_category,
                                                                      std::input_iterator_tag >::value >::type;

public:
    typedef T value_type;
    typedef std::size_t size_type;
    typedef std::ptrdiff_t difference_type;
    typedef T & reference;
    typedef const T & const_reference;
    typedef T * pointer;
    typedef const T * const_pointer;
    typedef T * iterator;
    typedef const T * const_iterator;
    typedef std::reverse_iterator< iterator > reverse_iterator;
    typedef std::reverse_iterator< const_iterator > const_reverse_iterator;

    //==== Construction, Assignment and Destruction ====//
    SmallVec()
    {
        InitLocal();
    }

    explicit SmallVec( size_type count )
    {
        InitLocal();
        resize( count );
    }

    SmallVec( size_type count, const T & value )
    {
        InitLocal();
        assign( count, value );
    }

    template < class It, class = RequireIter< It > >
    SmallVec( It first, It last )
    {
        InitLocal();
        try
        {
            assign( first, last );
        }
        catch ( ... )
        {
            Release();
            throw;
        }
    }

    SmallVec( std::initializer_list< T > il )
    {
        InitLocal();
        try
        {
            assign( il.begin(), il.end() );
        }
        catch ( ... )
        {
            Release();
            throw;
        }
    }

    SmallVec( const SmallVec & o )
    {
        InitLocal();
        try
        {
            assign( o.begin(), o.end() );
        }
        catch ( ... )
        {
            Release();
            throw;
        }
    }

    SmallVec( SmallVec && o ) noexcept( std::is_nothrow_move_constructible< T >::value )
    {
        InitLocal();
        TakeFrom( o );
    }

    ~SmallVec()
    {
        Release();
    }

    SmallVec & operator=( const SmallVec & o )
    {
        if ( this != &o )
        {
            assign( o.begin(), o.end() );
        }
        return *this;
    }

    SmallVec & operator=( SmallVec && o ) noexcept( std::is_nothrow_move_constructible< T >::value &&
                                                    std::is_nothrow_move_assignable< T >::value )
    {
        if ( this != &o )
        {
            if ( !o.IsLocal() )
            {
                // Hand the heap block over.
                Release();
                InitLocal();
                TakeFrom( o );
            }
            else
            {
                // Move the items in, then empty o as a heap block handed over would.
                MoveAssignRange( o.m_Data, o.m_Data + o.m_Size );
                o.clear();
            }
        }
        return *this;
    }

    SmallVec & operator=( std::initializer_list< T > il )
    {
        assign( il.begin(), il.end() );
        return *this;
    }

    void assign( size_type count, const T & value )
    {
        if ( count > m_Cap )
        {
            // The new block is filled before the old is let go, so value may be an item of this.
            T *data = Allocate( count );
            ConstructFill( data, count, value, data, count );
            DestroyRange( m_Data, m_Data + m_Size );
            FreeHeap();
            m_Data = data;
            m_Size = count;
            m_Cap = count;
            return;
        }
        size_type ncommon = std::min( count, m_Size );
        std::fill( m_Data, m_Data + ncommon, value );
        if ( count > m_Size )
        {
            ConstructFill( m_Data + m_Size, count - m_Size, value, nullptr, 0 );
        }
        else
        {
            DestroyRange( m_Data + count, m_Data + m_Size );
        }
        m_Size = count;
    }

    template < class It, class = RequireIter< It > >
    void assign( It first, It last )
    {
        AssignRange( first, last, typename std::iterator_traits< It >::iterator_category() );
    }

    void assign( std::initializer_list< T > il )
    {
        assign( il.begin(), il.end() );
    }

    //==== Element Access ====//
    reference at( size_type i )
    {
        if ( i >= m_Size )
        {
            throw std::out_of_range( "SmallVec::at" );
        }
        return m_Data[i];
    }

    const_reference at( size_type i ) const
    {
        if ( i >= m_Size )
        {
            throw std::out_of_range( "SmallVec::at" );
        }
        return m_Data[i];
    }

    reference operator[]( size_type i )
    {
        return m_Data[i];
    }

    const_reference operator[]( size_type i ) const
    {
        return m_Data[i];
    }

    reference front()
    {
        return m_Data[0];
    }

    const_reference front() const
    {
        return m_Data[0];
    }

    reference back()
    {
        return m_Data[ m_Size - 1 ];
    }

    const_reference back() const
    {
        return m_Data[ m_Size - 1 ];
    }

    T * data() noexcept
    {
        return m_Data;
    }

    const T * data() const noexcept
    {
        return m_Data;
    }

    //==== Iterators ====//
    iterator begin() noexcept
    {
        return m_Data;
    }

    const_iterator begin() const noexcept
    {
        return m_Data;
    }

    const_iterator cbegin() const noexcept
    {
        return m_Data;
    }

    iterator end() noexcept
    {
        return m_Data + m_Size;
    }

    const_iterator end() const noexcept
    {
        return m_Data + m_Size;
    }

    const_iterator cend() const noexcept
    {
        return m_Data + m_Size;
    }

    reverse_iterator rbegin() noexcept
    {
        return reverse_iterator( end() );
    }

    const_reverse_iterator rbegin() const noexcept
    {
        return const_reverse_iterator( end() );
    }

    const_reverse_iterator crbegin() const noexcept
    {
        return const_reverse_iterator( end() );
    }

    reverse_iterator rend() noexcept
    {
        return reverse_iterator( begin() );
    }

    const_reverse_iterator rend() const noexcept
    {
        return const_reverse_iterator( begin() );
    }

    const_reverse_iterator crend() const noexcept
    {
        return const_reverse_iterator( begin() );
    }

    //==== Capacity ====//
    bool empty() const noexcept
    {
        return m_Size == 0;
    }

    size_type size() const noexcept
    {
        return m_Size;
    }

    size_type max_size() const noexcept
    {
        return std::numeric_limits< difference_type >::max() / sizeof( T );
    }

    void reserve( size_type n )
    {
        if ( n > max_size() )
        {
            throw std::length_error( "SmallVec::reserve" );
        }
        if ( n > m_Cap )
        {
            Reallocate( n );
        }
    }

    size_type capacity() const noexcept
    {
        return m_Cap;
    }

    // Brings a list of N or fewer items back into the object, or cuts a heap block to the size.
    void shrink_to_fit()
    {
        if ( IsLocal() || m_Cap == m_Size )
        {
            return;
        }
        if ( m_Size <= N )
        {
            T *heap = m_Data;
            RelocateRange( heap, heap + m_Size, m_Store.m_Items );
            DestroyRange( heap, heap + m_Size );
            Deallocate( heap, m_Cap );
            m_Data = m_Store.m_Items;
            m_Cap = N;
        }
        else
        {
            Reallocate( m_Size );
        }
    }

    //==== Modifiers ====//
    void clear() noexcept
    {
        DestroyRange( m_Data, m_Data + m_Size );
        m_Size = 0;
    }

    iterator insert( const_iterator pos, const T & value )
    {
        return emplace( pos, value );
    }

    iterator insert( const_iterator pos, T && value )
    {
        return emplace( pos, std::move( value ) );
    }

    iterator insert( const_iterator pos, size_type count, const T & value )
    {
        size_type i = pos - m_Data;
        if ( count == 0 )
        {
            return m_Data + i;
        }
        if ( m_Size + count > m_Cap )
        {
            // The new items are made in the new block first, so value may be an item of this.
            size_type cap = GrowCapacity( m_Size + count );
            T *data = Allocate( cap );
            ConstructFill( data + i, count, value, data, cap );
            RelocateAround( data, cap, i, count );
            return m_Data + i;
        }
        // A copy, as value may be one of the items about to move.
        T copy( value );
        size_type ntail = m_Size - i;
        if ( count <= ntail )
        {
            OpenGap( i, count );
            std::fill( m_Data + i, m_Data + i + count, copy );
        }
        else
        {
            // The new items past the old end are made first, then the tail moves past them.
            T *oldend = m_Data + m_Size;
            ConstructFill( oldend, count - ntail, copy, nullptr, 0 );
            m_Size += count - ntail;
            RelocateTail( m_Data + i, oldend, m_Data + m_Size );
            m_Size += ntail;
            std::fill( m_Data + i, oldend, copy );
        }
        return m_Data + i;
    }

    template < class It, class = RequireIter< It > >
    iterator insert( const_iterator pos, It first, It last )
    {
        return InsertRange( pos - m_Data, first, last, typename std::iterator_traits< It >::iterator_category() );
    }

    iterator insert( const_iterator pos, std::initializer_list< T > il )
    {
        return insert( pos, il.begin(), il.end() );
    }

    template < class... Args >
    iterator emplace( const_iterator pos, Args &&... args )
    {
        size_type i = pos - m_Data;
        if ( i == m_Size )
        {
            emplace_back( std::forward< Args >( args )... );
            return m_Data + i;
        }
        if ( m_Size == m_Cap )
        {
            // The new item is made in the new block first, so args may name items of this.
            size_type cap = GrowCapacity( m_Size + 1 );
            T *data = Allocate( cap );
            try
            {
                ::new( static_cast< void* >( data + i ) ) T( std::forward< Args >( args )... );
            }
            catch ( ... )
            {
                Deallocate( data, cap );
                throw;
            }
            RelocateAround( data, cap, i, 1 );
            return m_Data + i;
        }
        // Made aside first, as args may name items about to move.
        T item( std::forward< Args >( args )... );
        OpenGap( i, 1 );
        m_Data[i] = std::move( item );
        return m_Data + i;
    }

    iterator erase( const_iterator pos )
    {
        return erase( pos, pos + 1 );
    }

    iterator erase( const_iterator first, const_iterator last )
    {
        T *f = m_Data + ( first - m_Data );
        T *l = m_Data + ( last - m_Data );
        if ( f != l )
        {
            T *newend = std::move( l, m_Data + m_Size, f );
            DestroyRange( newend, m_Data + m_Size );
            m_Size = newend - m_Data;
        }
        return f;
    }

    void push_back( const T & value )
    {
        emplace_back( value );
    }

    void push_back( T && value )
    {
        emplace_back( std::move( value ) );
    }

    template < class... Args >
    reference emplace_back( Args &&... args )
    {
        if ( m_Size == m_Cap )
        {
            // The new item is made in the new block first, so args may name items of this.
            size_type cap = GrowCapacity( m_Size + 1 );
            T *data = Allocate( cap );
            try
            {
                ::new( static_cast< void* >( data + m_Size ) ) T( std::forward< Args >( args )... );
            }
            catch ( ... )
            {
                Deallocate( data, cap );
                throw;
            }
            RelocateAround( data, cap, m_Size, 1 );
            return m_Data[ m_Size - 1 ];
        }
        ::new( static_cast< void* >( m_Data + m_Size ) ) T( std::forward< Args >( args )... );
        m_Size++;
        return m_Data[ m_Size - 1 ];
    }

    void pop_back()
    {
        m_Size--;
        m_Data[ m_Size ].~T();
    }

    void resize( size_type count )
    {
        if ( count > m_Size )
        {
            if ( count > m_Cap )
            {
                size_type cap = GrowCapacity( count );
                T *data = Allocate( cap );
                ConstructDefault( data + m_Size, count - m_Size, data, cap );
                RelocateAround( data, cap, m_Size, count - m_Size );
                return;
            }
            ConstructDefault( m_Data + m_Size, count - m_Size, nullptr, 0 );
            m_Size = count;
        }
        else
        {
            DestroyRange( m_Data + count, m_Data + m_Size );
            m_Size = count;
        }
    }

    void resize( size_type count, const T & value )
    {
        if ( count > m_Size )
        {
            if ( count > m_Cap )
            {
                // The new items are made in the new block first, so value may be an item of this.
                size_type cap = GrowCapacity( count );
                T *data = Allocate( cap );
                ConstructFill( data + m_Size, count - m_Size, value, data, cap );
                RelocateAround( data, cap, m_Size, count - m_Size );
                return;
            }
            ConstructFill( m_Data + m_Size, count - m_Size, value, nullptr, 0 );
            m_Size = count;
        }
        else
        {
            DestroyRange( m_Data + count, m_Data + m_Size );
            m_Size = count;
        }
    }

    // Trades heap blocks where both lists are on the heap; items held in an object are moved.
    void swap( SmallVec & o )
    {
        if ( this == &o )
        {
            return;
        }
        if ( !IsLocal() && !o.IsLocal() )
        {
            std::swap( m_Data, o.m_Data );
            std::swap( m_Size, o.m_Size );
            std::swap( m_Cap, o.m_Cap );
        }
        else if ( !IsLocal() )
        {
            SwapHeapWithLocal( *this, o );
        }
        else if ( !o.IsLocal() )
        {
            SwapHeapWithLocal( o, *this );
        }
        else
        {
            SmallVec *shorter = this;
            SmallVec *longer = &o;
            if ( m_Size > o.m_Size )
            {
                shorter = &o;
                longer = this;
            }
            size_type ncommon = shorter->m_Size;
            for ( size_type i = 0; i < ncommon; i++ )
            {
                using std::swap;
                swap( m_Data[i], o.m_Data[i] );
            }
            RelocateRange( longer->m_Data + ncommon, longer->m_Data + longer->m_Size, shorter->m_Data + ncommon );
            DestroyRange( longer->m_Data + ncommon, longer->m_Data + longer->m_Size );
            std::swap( m_Size, o.m_Size );
        }
    }

private:

    //==== Storage ====//
    void InitLocal()
    {
        m_Data = m_Store.m_Items;
        m_Size = 0;
        m_Cap = N;
    }

    bool IsLocal() const
    {
        return m_Data == m_Store.m_Items;
    }

    static T * Allocate( size_type n )
    {
        if ( n > std::numeric_limits< difference_type >::max() / sizeof( T ) )
        {
            throw std::length_error( "SmallVec" );
        }
        std::allocator< T > a;
        return a.allocate( n );
    }

    static void Deallocate( T *p, size_type n )
    {
        std::allocator< T > a;
        a.deallocate( p, n );
    }

    void FreeHeap()
    {
        if ( !IsLocal() )
        {
            Deallocate( m_Data, m_Cap );
        }
    }

    // Destroys the items and frees the heap block, leaving the list to be destroyed or reset.
    void Release()
    {
        DestroyRange( m_Data, m_Data + m_Size );
        FreeHeap();
    }

    // The capacity for a list growing to n: twice the current, or n if more.
    size_type GrowCapacity( size_type n ) const
    {
        if ( n > max_size() )
        {
            throw std::length_error( "SmallVec" );
        }
        size_type cap = 2 * m_Cap;
        if ( cap < n )
        {
            cap = n;
        }
        if ( cap > max_size() )
        {
            cap = max_size();
        }
        return cap;
    }

    static void DestroyRange( T *first, T *last )
    {
        for ( T *p = first; p != last; ++p )
        {
            p->~T();
        }
    }

    // Constructs count copies of value at dst.  On a throw it destroys what it made and, if block
    // is given, frees that block of cap items.
    static void ConstructFill( T *dst, size_type count, const T & value, T *block, size_type cap )
    {
        size_type i = 0;
        try
        {
            for ( ; i < count; i++ )
            {
                ::new( static_cast< void* >( dst + i ) ) T( value );
            }
        }
        catch ( ... )
        {
            DestroyRange( dst, dst + i );
            if ( block )
            {
                Deallocate( block, cap );
            }
            throw;
        }
    }

    // Constructs count value initialized items at dst, cleaning up as ConstructFill does.
    static void ConstructDefault( T *dst, size_type count, T *block, size_type cap )
    {
        size_type i = 0;
        try
        {
            for ( ; i < count; i++ )
            {
                ::new( static_cast< void* >( dst + i ) ) T();
            }
        }
        catch ( ... )
        {
            DestroyRange( dst, dst + i );
            if ( block )
            {
                Deallocate( block, cap );
            }
            throw;
        }
    }

    // Moves, or copies where T's move can throw and T can be copied, [first, last) into raw
    // storage at dst.  On a throw it destroys what it made there and the source is left whole.
    static void RelocateRange( T *first, T *last, T *dst )
    {
        T *d = dst;
        try
        {
            for ( T *p = first; p != last; ++p, ++d )
            {
                ::new( static_cast< void* >( d ) ) T( std::move_if_noexcept( *p ) );
            }
        }
        catch ( ... )
        {
            DestroyRange( dst, d );
            throw;
        }
    }

    // Moves the items into a new block of cap items, leaving a gap of count items at place i
    // that the caller has already filled, and makes it this list's block.  On a throw the new
    // block, with the gap's items, is let go and this list is left as it was.
    void RelocateAround( T *data, size_type cap, size_type i, size_type count )
    {
        try
        {
            RelocateRange( m_Data, m_Data + i, data );
            try
            {
                RelocateRange( m_Data + i, m_Data + m_Size, data + i + count );
            }
            catch ( ... )
            {
                DestroyRange( data, data + i );
                throw;
            }
        }
        catch ( ... )
        {
            DestroyRange( data + i, data + i + count );
            Deallocate( data, cap );
            throw;
        }
        DestroyRange( m_Data, m_Data + m_Size );
        FreeHeap();
        m_Data = data;
        m_Size += count;
        m_Cap = cap;
    }

    // Moves the items to a new block of n items.
    void Reallocate( size_type n )
    {
        T *data = Allocate( n );
        try
        {
            RelocateRange( m_Data, m_Data + m_Size, data );
        }
        catch ( ... )
        {
            Deallocate( data, n );
            throw;
        }
        DestroyRange( m_Data, m_Data + m_Size );
        FreeHeap();
        m_Data = data;
        m_Cap = n;
    }

    // Moves the items from place i on up count places, within capacity, where count is no more
    // than the number of items from i on.  The places from i to i + count are left holding moved
    // from items, to be assigned to.
    void OpenGap( size_type i, size_type count )
    {
        T *oldend = m_Data + m_Size;
        RelocateTail( oldend - count, oldend, oldend );
        m_Size += count;
        std::move_backward( m_Data + i, oldend - count, oldend );
    }

    // Moves [first, last) into raw storage at dst.  On a throw it destroys what it made there.
    static void RelocateTail( T *first, T *last, T *dst )
    {
        T *d = dst;
        try
        {
            for ( T *p = first; p != last; ++p, ++d )
            {
                ::new( static_cast< void* >( d ) ) T( std::move( *p ) );
            }
        }
        catch ( ... )
        {
            DestroyRange( dst, d );
            throw;
        }
    }

    template < class It >
    void AssignRange( It first, It last, std::input_iterator_tag )
    {
        clear();
        for ( ; first != last; ++first )
        {
            emplace_back( *first );
        }
    }

    template < class It >
    void AssignRange( It first, It last, std::forward_iterator_tag )
    {
        size_type count = std::distance( first, last );
        if ( count > m_Cap )
        {
            T *data = Allocate( count );
            T *d = data;
            try
            {
                for ( It p = first; p != last; ++p, ++d )
                {
                    ::new( static_cast< void* >( d ) ) T( *p );
                }
            }
            catch ( ... )
            {
                DestroyRange( data, d );
                Deallocate( data, count );
                throw;
            }
            DestroyRange( m_Data, m_Data + m_Size );
            FreeHeap();
            m_Data = data;
            m_Size = count;
            m_Cap = count;
            return;
        }
        It p = first;
        size_type i = 0;
        for ( ; i < m_Size && p != last; ++i, ++p )
        {
            m_Data[i] = *p;
        }
        if ( p != last )
        {
            for ( ; p != last; ++p )
            {
                ::new( static_cast< void* >( m_Data + m_Size ) ) T( *p );
                m_Size++;
            }
        }
        else
        {
            DestroyRange( m_Data + i, m_Data + m_Size );
            m_Size = i;
        }
    }

    template < class It >
    iterator InsertRange( size_type i, It first, It last, std::input_iterator_tag )
    {
        // Appended one by one, then turned into place.
        size_type oldsize = m_Size;
        for ( ; first != last; ++first )
        {
            emplace_back( *first );
        }
        std::rotate( m_Data + i, m_Data + oldsize, m_Data + m_Size );
        return m_Data + i;
    }

    template < class It >
    iterator InsertRange( size_type i, It first, It last, std::forward_iterator_tag )
    {
        size_type count = std::distance( first, last );
        if ( count == 0 )
        {
            return m_Data + i;
        }
        if ( m_Size + count > m_Cap )
        {
            size_type cap = GrowCapacity( m_Size + count );
            T *data = Allocate( cap );
            T *d = data + i;
            try
            {
                for ( It p = first; p != last; ++p, ++d )
                {
                    ::new( static_cast< void* >( d ) ) T( *p );
                }
            }
            catch ( ... )
            {
                DestroyRange( data + i, d );
                Deallocate( data, cap );
                throw;
            }
            RelocateAround( data, cap, i, count );
            return m_Data + i;
        }
        size_type ntail = m_Size - i;
        if ( count <= ntail )
        {
            OpenGap( i, count );
            std::copy( first, last, m_Data + i );
        }
        else
        {
            // The items past the old end are made first, then the tail moves past them.
            It mid = first;
            std::advance( mid, ntail );
            T *oldend = m_Data + m_Size;
            for ( It p = mid; p != last; ++p )
            {
                ::new( static_cast< void* >( m_Data + m_Size ) ) T( *p );
                m_Size++;
            }
            RelocateTail( m_Data + i, oldend, m_Data + m_Size );
            m_Size += ntail;
            std::copy( first, mid, m_Data + i );
        }
        return m_Data + i;
    }

    // Moves o's items or heap block into this empty list held in itself, and empties o.
    void TakeFrom( SmallVec & o )
    {
        if ( o.IsLocal() )
        {
            RelocateTail( o.m_Data, o.m_Data + o.m_Size, m_Data );
            m_Size = o.m_Size;
            o.clear();
        }
        else
        {
            m_Data = o.m_Data;
            m_Size = o.m_Size;
            m_Cap = o.m_Cap;
            o.InitLocal();
        }
    }

    // Move assigns [first, last), the items of another list held in itself, over this list's
    // items.  There are at most N of them, so they fit.
    void MoveAssignRange( T *first, T *last )
    {
        size_type count = last - first;
        size_type ncommon = std::min( count, m_Size );
        std::move( first, first + ncommon, m_Data );
        if ( count > m_Size )
        {
            for ( T *p = first + ncommon; p != last; ++p )
            {
                ::new( static_cast< void* >( m_Data + m_Size ) ) T( std::move( *p ) );
                m_Size++;
            }
        }
        else
        {
            DestroyRange( m_Data + count, m_Data + m_Size );
            m_Size = count;
        }
    }

    // Swaps heap list h with list l held in itself: l's items move into h's own storage.
    static void SwapHeapWithLocal( SmallVec & h, SmallVec & l )
    {
        T *heap = h.m_Data;
        size_type hsize = h.m_Size;
        size_type hcap = h.m_Cap;
        RelocateTail( l.m_Data, l.m_Data + l.m_Size, h.m_Store.m_Items );
        h.m_Data = h.m_Store.m_Items;
        h.m_Size = l.m_Size;
        h.m_Cap = N;
        l.clear();
        l.m_Data = heap;
        l.m_Size = hsize;
        l.m_Cap = hcap;
    }

    // Raw storage for N items, constructed and destroyed by the list one by one.
    union Store
    {
        Store()
        {
        }
        ~Store()
        {
        }
        T m_Items[N];
    };

    T *m_Data;
    size_type m_Size;
    size_type m_Cap;
    Store m_Store;
};

//==== Comparison ====//
template < class T, std::size_t N >
bool operator==( const SmallVec< T, N > & a, const SmallVec< T, N > & b )
{
    return a.size() == b.size() && std::equal( a.begin(), a.end(), b.begin() );
}

template < class T, std::size_t N >
bool operator!=( const SmallVec< T, N > & a, const SmallVec< T, N > & b )
{
    return !( a == b );
}

template < class T, std::size_t N >
bool operator<( const SmallVec< T, N > & a, const SmallVec< T, N > & b )
{
    return std::lexicographical_compare( a.begin(), a.end(), b.begin(), b.end() );
}

template < class T, std::size_t N >
bool operator<=( const SmallVec< T, N > & a, const SmallVec< T, N > & b )
{
    return !( b < a );
}

template < class T, std::size_t N >
bool operator>( const SmallVec< T, N > & a, const SmallVec< T, N > & b )
{
    return b < a;
}

template < class T, std::size_t N >
bool operator>=( const SmallVec< T, N > & a, const SmallVec< T, N > & b )
{
    return !( a < b );
}

template < class T, std::size_t N >
void swap( SmallVec< T, N > & a, SmallVec< T, N > & b )
{
    a.swap( b );
}

//==== StlHelper Functions ====//
// The StlHelper vector functions, for a SmallVec, doing the same.

template < class T, std::size_t N >
bool vector_contains_val( const SmallVec< T, N > & vec, T const & val )
{
    for ( std::size_t i = 0; i < vec.size(); i++ )
    {
        if ( val == vec[i] )
        {
            return true;
        }
    }
    return false;
}

template < class T, std::size_t N >
void vector_remove_val( SmallVec< T, N > & vec, T const & val )
{
    // The items kept are moved down in place, in order, and the rest cut off the end.  val is
    // copied first, as it may be one of the items moved.
    const T v = val;
    std::size_t nkeep = 0;
    for ( std::size_t i = 0; i < vec.size(); i++ )
    {
        if ( v != vec[i] )
        {
            if ( nkeep != i )
            {
                vec[ nkeep ] = vec[i];
            }
            nkeep++;
        }
    }
    vec.erase( vec.begin() + nkeep, vec.end() );
}

template < class T, std::size_t N >
int vector_find_val( const SmallVec< T, N > & vec, T const & val )
{
    for ( int i = 0; i < ( int )vec.size(); i++ )
    {
        if ( val == vec[i] )
        {
            return i;
        }
    }
    return -1;
}

template < class T, std::size_t N >
void vector_find_val_multiple( const SmallVec< T, N > & vec, T const & val, std::vector< int > & indvec )
{
    indvec.clear();
    indvec.reserve( vec.size() );
    for ( int i = 0; i < ( int )vec.size(); i++ )
    {
        if ( val == vec[i] )
        {
            indvec.push_back( i );
        }
    }
}

template < class T, std::size_t N >
void vector_insert_after( SmallVec< T, N > & vec, int indx, T const & val )
{
    vec.insert( vec.begin() + indx + 1, val );
}

#endif
