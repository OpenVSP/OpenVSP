//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

#include "BlockPool.h"

#include <new>

BlockPool::BlockPool( size_t size )
{
    size_t align = alignof( std::max_align_t );
    if ( size < sizeof( void* ) )
    {
        size = sizeof( void* );
    }
    m_Size = ( ( size + align - 1 ) / align ) * align;
    m_Next = nullptr;
    m_Left = 0;
    m_SlabBlocks = 256;
    m_Free = nullptr;
}

BlockPool::~BlockPool()
{
    for ( size_t i = 0; i < m_Slabs.size(); i++ )
    {
#ifdef BLOCKPOOL_ASAN
        ASAN_UNPOISON_MEMORY_REGION( m_Slabs[i], m_SlabBytes[i] );
#endif
        ::operator delete( m_Slabs[i] );
    }
}

// A slab twice the size of the last, up to 65536 blocks.
void BlockPool::AddSlab()
{
    char* slab = static_cast < char* > ( ::operator new( m_SlabBlocks * m_Size ) );
    m_Slabs.push_back( slab );
    m_SlabBytes.push_back( m_SlabBlocks * m_Size );
    m_Next = slab;
    m_Left = m_SlabBlocks;
#ifdef BLOCKPOOL_ASAN
    ASAN_POISON_MEMORY_REGION( slab, m_SlabBlocks * m_Size );
#endif
    if ( m_SlabBlocks < 65536 )
    {
        m_SlabBlocks *= 2;
    }
}

void* BlockPool::Alloc()
{
    void* p = nullptr;
    if ( m_Free )
    {
        p = m_Free;
#ifdef BLOCKPOOL_ASAN
        ASAN_UNPOISON_MEMORY_REGION( p, m_Size );
#endif
        m_Free = *static_cast < void** > ( p );
        return p;
    }
    if ( m_Left == 0 )
    {
        AddSlab();
    }
    p = m_Next;
    m_Next += m_Size;
    m_Left--;
#ifdef BLOCKPOOL_ASAN
    ASAN_UNPOISON_MEMORY_REGION( p, m_Size );
#endif
    return p;
}

void BlockPool::Free( void* p )
{
    if ( !p )
    {
        return;
    }
    *static_cast < void** > ( p ) = m_Free;
    m_Free = p;
#ifdef BLOCKPOOL_ASAN
    ASAN_POISON_MEMORY_REGION( p, m_Size );
#endif
}
