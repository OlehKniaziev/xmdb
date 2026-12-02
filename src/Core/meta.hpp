#pragma once

#include "ok.hpp"

namespace xmdb {
template<UZ... Xs>
struct Seq {};

template<UZ Counter, UZ Max, UZ... Ints>
struct SeqLoop {
    using Type = typename SeqLoop<Counter + 1, Max, Ints..., Counter>::Type;
};

template<UZ Max, UZ... Ints>
struct SeqLoop<Max, Max, Ints...> {
    using Type = Seq<Ints...>;
};

template<typename... Args>
using MakeSeq = typename SeqLoop<0, sizeof...(Args)>::Type;

template <U32 Index, U32 Counter, U32 Max, typename... Xs>
struct TypeAtT {
    using Type = TypeAtT<Index, Counter + 1, Max, Xs...>::Type;
};

template <U32 Index, U32 Max, typename X, typename... Xs>
struct TypeAtT<Index, Index, Max, X, Xs...> {
    using Type = X;
};

template <U32 Index, U32 Max, typename... Xs>
struct TypeAtT<Index, Max, Max, Xs...> {
};

template <U32 Base, U32 Index, typename... Xs>
using TypeAtB = TypeAtT<Index, Base, sizeof...(Xs) + Base, Xs...>::Type;

template <U32 Index, typename... Xs>
using TypeAt = TypeAtB<0, Index, Xs...>;

template <typename Type, U32 Counter, U32 Max, typename... Xs>
struct IndexOfT {
    static inline constexpr auto Index = IndexOfT<Type, Counter + 1, Max, Xs...>::Index;
};

template <typename Type, U32 Counter, U32 Max, typename... Xs>
struct IndexOfT<Type, Counter, Max, Type, Xs...> {
    static inline constexpr auto Index = Counter;
};

template <typename Type, U32 Counter, U32 Max, typename X, typename... Xs>
struct IndexOfT<Type, Counter, Max, X, Xs...> : IndexOfT<Type, Counter + 1, Max, Xs...> {
};

template <typename Type, U32 Max, typename... Xs>
struct IndexOfT<Type, Max, Max, Xs...> {
};

template <U32 Base, typename Type, typename... Xs>
static constexpr auto IndexOfB = IndexOfT<Type, Base, sizeof...(Xs) + Base, Xs...>::Index;

template <typename Type, typename... Xs>
static constexpr auto IndexOf = IndexOfB<0, Type, Xs...>;

template<typename T, T ValueInit>
struct CompValue {
    static inline constexpr T Value = ValueInit;
};

template<typename T>
static inline constexpr bool IsDestructible = CompValue<bool, requires (T &x) { x.~T(); }>::Value;

template<typename T>
static inline constexpr bool IsDefaultConstructible = CompValue<bool, requires { T::T(); }>::Value;
} // namespace xmdb
