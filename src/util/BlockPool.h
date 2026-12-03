//
// This file is released under the terms of the NASA Open Source Agreement (NOSA)
// version 1.3 as detailed in the LICENSE file which accompanies this software.
//

// Fixed size blocks handed out from slabs and taken back onto a free list, for objects made and
// destroyed by the hundred thousand.  All the memory goes back when the pool goes.

#ifndef BLOCKPOOL_H
#define BLOCKPOOL_H

#include <cstddef>
#include <vector>

#if defined( __has_feature )
#if __has_feature( address_sanitizer )
#define BLOCKPOOL_ASAN
#endif
#endif
#if defined( __SANITIZE_ADDRESS__ )
#define BLOCKPOOL_ASAN
#endif

#ifdef BLOCKPOOL_ASAN
#include <sanitizer/asan_interface.h>
#endif

class BlockPool
{
public:
    explicit BlockPool( size_t size );
    ~BlockPool();

    BlockPool( const BlockPool & ) = delete;
    BlockPool & operator=( const BlockPool & ) = delete;

    void* Alloc();
    void Free( void* p );

private:

    void AddSlab();

    // Block size, a multiple of the largest alignment.
    size_t m_Size;

    std::vector < char* > m_Slabs;
    std::vector < size_t > m_SlabBytes;

    // Blocks of the newest slab not yet handed out, from m_Next.
    char* m_Next;
    size_t m_Left;
    size_t m_SlabBlocks;

    // Blocks given back, each holding the next.
    void* m_Free;
};

#endif
