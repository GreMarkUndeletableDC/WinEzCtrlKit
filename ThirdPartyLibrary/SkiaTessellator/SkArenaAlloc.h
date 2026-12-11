/*
 * Copyright 2016 Google Inc.
 *
 * Use of this source code is governed by a BSD-style license that can be
 * found in the LICENSE file.
 */

#pragma once

#include <cstddef>
#include <cstdlib>
#include <type_traits>
#include <utility>

#include "SkTypes.h"
#include "../../eck/ITessellationHost.h"

ECK_SKIA_TESS_NAMESPACE_BEGIN
class SkArenaAlloc {
public:
    explicit SkArenaAlloc(Kw::ITessellationHost* pHost) noexcept
        : fHost(pHost) {
    }

    SkArenaAlloc(const SkArenaAlloc&) = delete;
    SkArenaAlloc& operator=(const SkArenaAlloc&) = delete;
    SkArenaAlloc(SkArenaAlloc&&) = delete;
    SkArenaAlloc& operator=(SkArenaAlloc&&) = delete;

    template <typename Ctor>
    auto make(Ctor&& ctor) -> decltype(ctor(nullptr)) {
        using T = std::remove_pointer_t<decltype(ctor(nullptr))>;
        static_assert(std::is_trivially_destructible<T>::value);
        static_assert(alignof(T) <= 8);

        void* const objStart = this->Allocate(sizeof(T));
        return ctor(objStart);
    }

    template <typename T, typename... Args>
    T* make(Args&&... args) {
        return this->make([&](void* objStart) -> T* {
            return objStart ? ::new(objStart) T(std::forward<Args>(args)...) : nullptr;
            });
    }

    template <typename T>
    T* makeArrayDefault(size_t count) {
        static_assert(std::is_trivially_destructible<T>::value);
        static_assert(alignof(T) <= 8);
        if (!count) {
            return nullptr;
        }
        T* const array = (T*)this->Allocate(sizeof(T) * count);
        for (size_t i = 0; i < count; ++i) {
            // Default initialization: if T is primitive then the value is left uninitialized.
            ::new (&array[i]) T;
        }
        return array;
    }

private:
    void* Allocate(size_t cb) {
        const auto p = fHost->TslMemoryAllocate(cb, false);
        if (!p) {
            ::abort();
        }
        return p;
    }

    Kw::ITessellationHost* const fHost;
};
ECK_SKIA_TESS_NAMESPACE_END
