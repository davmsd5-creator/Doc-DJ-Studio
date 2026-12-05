// DOC DJ STUDIO, logiciel DJ personnel
// Copyright (C) 2026 DOC ART
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Remplace operator new et operator delete dans le programme de tests
// (et seulement là) pour compter les allocations du thread courant.

#include "AllocationCounter.h"

#include <cstdlib>
#include <new>

#if defined (_WIN32)
 #include <malloc.h>
#endif

namespace
{
    thread_local int countingDepth = 0;
    thread_local std::size_t allocationCount = 0;

    void* allocate (std::size_t size)
    {
        if (countingDepth > 0)
            ++allocationCount;

        if (auto* memory = std::malloc (size > 0 ? size : 1))
            return memory;

        throw std::bad_alloc();
    }

    void* allocateAligned (std::size_t size, std::align_val_t alignment)
    {
        if (countingDepth > 0)
            ++allocationCount;

        const auto bytes = size > 0 ? size : 1;
        auto align = static_cast<std::size_t> (alignment);

       #if defined (_WIN32)
        if (auto* memory = _aligned_malloc (bytes, align))
            return memory;
       #else
        if (align < sizeof (void*))
            align = sizeof (void*);

        void* memory = nullptr;

        if (posix_memalign (&memory, align, bytes) == 0)
            return memory;
       #endif

        throw std::bad_alloc();
    }

    void release (void* memory) noexcept
    {
        std::free (memory);
    }

    void releaseAligned (void* memory) noexcept
    {
       #if defined (_WIN32)
        _aligned_free (memory);
       #else
        std::free (memory);
       #endif
    }
}

namespace docdj::test
{
    ScopedAllocationCounter::ScopedAllocationCounter() noexcept
        : countAtStart (allocationCount)
    {
        ++countingDepth;
    }

    ScopedAllocationCounter::~ScopedAllocationCounter() noexcept
    {
        --countingDepth;
    }

    std::size_t ScopedAllocationCounter::count() const noexcept
    {
        return allocationCount - countAtStart;
    }
}

//==============================================================================
void* operator new (std::size_t size)                                        { return allocate (size); }
void* operator new[] (std::size_t size)                                      { return allocate (size); }
void* operator new (std::size_t size, std::align_val_t alignment)            { return allocateAligned (size, alignment); }
void* operator new[] (std::size_t size, std::align_val_t alignment)          { return allocateAligned (size, alignment); }

void* operator new (std::size_t size, const std::nothrow_t&) noexcept
{
    try { return allocate (size); } catch (...) { return nullptr; }
}

void* operator new[] (std::size_t size, const std::nothrow_t&) noexcept
{
    try { return allocate (size); } catch (...) { return nullptr; }
}

void* operator new (std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
    try { return allocateAligned (size, alignment); } catch (...) { return nullptr; }
}

void* operator new[] (std::size_t size, std::align_val_t alignment, const std::nothrow_t&) noexcept
{
    try { return allocateAligned (size, alignment); } catch (...) { return nullptr; }
}

void operator delete (void* memory) noexcept                                         { release (memory); }
void operator delete[] (void* memory) noexcept                                       { release (memory); }
void operator delete (void* memory, std::size_t) noexcept                            { release (memory); }
void operator delete[] (void* memory, std::size_t) noexcept                          { release (memory); }
void operator delete (void* memory, const std::nothrow_t&) noexcept                  { release (memory); }
void operator delete[] (void* memory, const std::nothrow_t&) noexcept                { release (memory); }
void operator delete (void* memory, std::align_val_t) noexcept                       { releaseAligned (memory); }
void operator delete[] (void* memory, std::align_val_t) noexcept                     { releaseAligned (memory); }
void operator delete (void* memory, std::size_t, std::align_val_t) noexcept          { releaseAligned (memory); }
void operator delete[] (void* memory, std::size_t, std::align_val_t) noexcept        { releaseAligned (memory); }
void operator delete (void* memory, std::align_val_t, const std::nothrow_t&) noexcept   { releaseAligned (memory); }
void operator delete[] (void* memory, std::align_val_t, const std::nothrow_t&) noexcept { releaseAligned (memory); }
