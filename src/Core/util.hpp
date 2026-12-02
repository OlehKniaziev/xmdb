#pragma once

#include "SourceLocation.hpp"
#include "ok.hpp"
#include "meta.hpp"

#if !defined(OK_NO_STDLIB)
#include <new>

#include <common.h>
#endif // !OK_NO_STDLIB

#define TRY(x)                                                                 \
    do {                                                                       \
        if (!(x)) return {};                                                   \
    } while (0)

namespace xmdb {
/**
 * @brief Terminates the program with a formatted error message.
 * @param fmt The format string.
 * @param ... The format arguments.
 */
[[noreturn]]
void dief(const char *fmt, ...) OK_ATTRIBUTE_PRINTF(1, 2);

/**
 * @brief Represents an error message paired with its source location.
 */
struct ErrorWithSourceLocation {
    ok::String message; ///< The error message.
    SourceLocation location; ///< The location in the source code where the
                             ///< error occurred.
};

/**
 * @brief Converts a slice of bytes to a hexadecimal string.
 * @param allocator The allocator to use for the string.
 * @param bytes The bytes to convert.
 * @return The hexadecimal string.
 */
ok::String to_hex_string(ok::Allocator *allocator, ok::Slice<U8> bytes);

/**
 * @brief Converts a hexadecimal string back to a slice of bytes.
 * @param allocator The allocator to use for the resulting slice.
 * @param sv The hexadecimal string.
 * @return An optional slice of bytes if conversion succeeded.
 */
ok::Optional<ok::Slice<U8>> from_hex_string(ok::Allocator *allocator,
                                            ok::StringView sv);

/**
 * @brief A utility class for implementing the 'defer' pattern.
 */
template<typename F>
class [[nodiscard]] ScopeGuard {
public:
    ScopeGuard(F f) : m_f{f} {
    }

    template<typename T>
    ScopeGuard(const ScopeGuard<T> &other) = delete;

    template<typename T>
    ScopeGuard &operator=(const ScopeGuard<T> &other) = delete;

    ~ScopeGuard() {
        m_f();
    }

private:
    F m_f;
};

#if !defined(OK_NO_STDLIB)
/**
 * @brief An allocator that uses a web_arena for memory management.
 */
struct WebArenaAllocator : public ok::Allocator {
    /**
     * @brief Constructs a new WebArenaAllocator.
     * @param impl Pointer to the web_arena implementation.
     */
    explicit WebArenaAllocator(web_arena *impl) : impl{impl} {
    }

    void *raw_alloc(UZ size) override {
        return WebArenaPush(impl, size);
    }

    void raw_dealloc(void *ptr, UZ size) override {
        (void) ptr;
        (void) size;
    }

    void *raw_resize(void *ptr, UZ old_size, UZ new_size) override {
        return WebArenaRealloc(impl, ptr, old_size, new_size);
    }

    web_arena *impl; ///< The underlying web_arena.
};

/**
 * @brief An allocator that uses standard malloc/free for memory management.
 */
struct MallocAllocator : public ok::Allocator {
    void *raw_alloc(UZ size) override {
        return calloc(1, size);
    }

    void raw_dealloc(void *ptr, UZ size) override {
        (void) size;
        free(ptr);
    }

    void *raw_resize(void *ptr, UZ old_size, UZ new_size) override {
        (void) old_size;
        return realloc(ptr, new_size);
    }
};

#endif // !OK_NO_STDLIB

template<typename T>
struct UnionBase {
    constexpr explicit UnionBase(const T &val) : value{val} {
    }

    UnionBase() : value{ok::zero_value_of<T>()} {
    }

    UnionBase(const UnionBase &&) = delete;
    UnionBase(const UnionBase &) = delete;
    UnionBase &operator=(const UnionBase &) = delete;

    [[no_unique_address]] T value;
};

template<typename... Args>
class Union final : UnionBase<Args>... {
public:
    constexpr Union() : UnionBase<TypeAt<0, Args...>>{}, m_descriminator{0} {
    }

    template<typename T>
    constexpr Union(const T &arg) : UnionBase<T>{arg}, m_descriminator{IndexOfB<1, T, Args...>} {
    }

    constexpr Union(const Union &other) : UnionBase<TypeAt<0, Args...>>{} {
        m_descriminator = other.m_descriminator;

        (other.do_if<Args>([this, &other]() {
            auto *ptr = reinterpret_cast<void *>(static_cast<UnionBase<Args> *>(this));
            new (ptr) UnionBase<Args>{static_cast<const UnionBase<Args> &>(other).value};
        }), ...);
    }

    constexpr Union &operator=(const Union &other) {
        m_descriminator = other.m_descriminator;

        (destruct_if<Args>(), ...);

        (other.do_if<Args>([this, &other]() {
            auto *ptr = reinterpret_cast<void *>(static_cast<UnionBase<Args> *>(this));
            new (ptr) UnionBase<Args>{static_cast<const UnionBase<Args> &>(other).value};
        }), ...);

        return *this;
    }

    template<typename T>
    const T &as_unchecked() const {
        return static_cast<const UnionBase<T> *>(this)->value;
    }

    template<typename T>
    T &as_unchecked() {
        return static_cast<UnionBase<T> *>(this)->value;
    }

    template<typename T>
    const T &as() const {
        OK_VERIFY(is<T>());
        return as_unchecked<T>();
    }

    template<typename T>
    T &as() {
        OK_VERIFY(is<T>());
        return as_unchecked<T>();
    }

    template <typename T>
    bool is() const {
        return m_descriminator == IndexOfB<1, T, Args...>;
    }

    bool operator==(const Union &other) const {
        if (m_descriminator != other.m_descriminator) {
            return false;
        }

        bool out_equal = false;

        (do_if<Args>([this, &other, &out_equal]() {
            out_equal = static_cast<const UnionBase<Args> *>(this)->value == static_cast<const UnionBase<Args> &>(other).value;
        }), ...);

        return out_equal;
    }

    ~Union() {
        (destruct_if<Args>(), ...);
    }

private:
    template <typename T>
    void destruct_if() {
        if constexpr (!IsDestructible<T>) {
            return;
        }

        if (is<T>()) {
            static_cast<UnionBase<T> *>(this)->value.~T();
        }
    }

    template <typename T, typename F>
    void do_if(F f) {
        if (is<T>()) {
            f();
        }
    }

    template <typename T, typename F>
    void do_if(F f) const {
        if (is<T>()) {
            f();
        }
    }

    U32 m_descriminator;
};
} // namespace xmdb
