//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
#pragma once
#include <atomic>
#include <tuple>
#include <utility>
#include <type_traits>
#include <string_view>
#include "Value.h"
#include "Marshall.h"
#include "FunctionMap.h"
#include "VM.h"
#include "toolbox/Tools.h"

namespace DLS {

using namespace Marshall;
// =============================================================================
// =============================================================================
template<typename T, typename Enable = void>
struct ValueConverter {
    static bool check(const Value& v) {
        if constexpr (is_std_atomic<T>::value) {
            return ValueConverter<typename T::value_type>::check(v);
        } else if constexpr (std::is_arithmetic_v<T>) {
            return v.isNumber();
        } else if constexpr (std::is_same_v<T, std::string> || std::is_same_v<T, const char*>) {
            return true;
        } else {
            return false;
        }
    }

    static T fromValue(const Value& src) {
        T temp{};
        doSave<T>(&temp, src);
        return temp;
    }

    static Value toValue(const T& val) {
        Value dst;
        doLoad<T>(&val, dst);
        return dst;
    }
};

// ----- Atomic -----
template<typename Inner>
struct ValueConverter<std::atomic<Inner>> {
    static bool check(const Value& v) { return ValueConverter<Inner>::check(v); }
    static Inner fromValue(const Value& v) { return ValueConverter<Inner>::fromValue(v); }
    static Value toValue(const std::atomic<Inner>& val) {
        return ValueConverter<Inner>::toValue(val.load(std::memory_order_relaxed));
    }
};

// ----- Value -----
template<>
struct ValueConverter<Value> {
    static bool check(const Value&) { return true; }
    static Value fromValue(const Value& v) { return v; }
    static Value toValue(const Value& v) { return v; }
};

// =============================================================================
// ----- Struct/Marshal -----
// =============================================================================

template<typename T>
struct StructMarshallTraits {
    static constexpr bool isRegistered = false;
};


// unused
// #define REGISTER_STRUCT_MARSHALL_ID(StructType, id) \
// template<> \
// struct StructMarshallTraits<StructType> { \
//     static constexpr bool isRegistered = true; \
//     static U16 getMarshallId() { return static_cast<U16>(id); } \
// }





template<typename StructType>
inline U16 RegisterStructTranslator(DLS::Marshall::GenericStructTranslator<StructType>* trans) {
    U16 id = internalRegisterStructTranslator(static_cast<IStructTranslator*>(trans));
    if constexpr (StructMarshallTraits<StructType>::isRegistered) {
        StructMarshallTraits<StructType>::marshallId = id;
    }
    return id;
}
// =============================================================================
// NOTE EXAMPLE: NOTE
// // struct Vec2 { float x, y; };
// // U16 vec2MarshallId = RegisterStructTranslator<Vec2>(...);
// // REGISTER_STRUCT_MARSHALL_ID(Vec2, vec2MarshallId);

template<typename T>
struct ValueConverter<T*, std::enable_if_t<StructMarshallTraits<std::remove_const_t<T>>::isRegistered>> {
    using CleanStruct = std::remove_const_t<T>;

    static bool check(const Value& v) {
        return v.isPointerMarshall(StructMarshallTraits<CleanStruct>::getMarshallId());
    }

    static T* fromValue(const Value& v) {
        return static_cast<T*>(v.getPointer());
    }

    static Value toValue(T* ptr) {
        return Value(static_cast<void*>(const_cast<CleanStruct*>(ptr)), MarshallTag({StructMarshallTraits<CleanStruct>::getMarshallId()}));
    }
};

template<typename T>
struct ValueConverter<T, std::enable_if_t<StructMarshallTraits<T>::isRegistered>> {
    static bool check(const Value& v) {
        return v.isPointerMarshall(StructMarshallTraits<T>::getMarshallId()) && v.getPointer() != nullptr;
    }

    static T fromValue(const Value& v) {
        return *static_cast<const T*>(v.getPointer());
    }

    static Value toValue(const T& val) {
        T* heapCopy = new T(val);
        GarbageList.Add(heapCopy);
        return Value(static_cast<void*>(heapCopy), MarshallTag({StructMarshallTraits<T>::getMarshallId()}));

    }
};
// =============================================================================
// =============================================================================

template<typename T> struct ScriptObjectType;
// NOTE EXAMPLE: template<> struct ScriptObjectType<SDL_Renderer> { static constexpr auto value = SDLObjectType::Renderer; };


template<typename T>
struct ValueConverter<T*, std::void_t<decltype(ScriptObjectType<T>::value)>> {
    static bool check(const Value& v) { return v.isPointerSubType(ScriptObjectType<T>::value); }
    static T* fromValue(const Value& v) { return static_cast<T*>(v.getPointer()); }
    static Value toValue(T* ptr) { return Value(ptr, ScriptObjectType<T>::value); }
};
// =============================================================================
// =============================================================================
template<typename Func>
struct FunctionTraits;

template<typename Ret, typename... Args>
struct FunctionTraits<Ret(*)(Args...)> {
    using ReturnType = Ret;
    using ArgsTuple = std::tuple<std::decay_t<Args>...>;
    static constexpr bool isMember = false;
};


template <typename R, typename... Args>
struct FunctionTraits<R(*)(Args...) noexcept> : FunctionTraits<R(*)(Args...)> {};


// =============================================================================
// Lambda call inside RegisterAutoFunction
template<typename Class, typename Ret, typename... Args>
struct FunctionTraits<Ret(Class::*)(Args...)> {
    using ReturnType = Ret;
    using ArgsTuple = std::tuple<Class*, std::decay_t<Args>...>;
    static constexpr bool isMember = true;
};

template<typename Class, typename Ret, typename... Args>
struct FunctionTraits<Ret(Class::*)(Args...) const> : FunctionTraits<Ret(Class::*)(Args...)> {};

template<typename Func>
struct FunctionTraits : FunctionTraits<decltype(&std::decay_t<Func>::operator())> {
    static constexpr bool isMember = false;
};

template<typename Class, typename Ret, typename... Args>
struct LambdaCallTraits {
    using ReturnType = Ret;
    using ArgsTuple = std::tuple<std::decay_t<Args>...>;
    static constexpr bool isMember = false;
};

template<typename Func>
requires requires { &std::decay_t<Func>::operator(); }
struct FunctionTraits<Func> {
private:
    template<typename C, typename R, typename... A>
    static LambdaCallTraits<C, R, A...> deduce(R(C::*)(A...) const);

    template<typename C, typename R, typename... A>
    static LambdaCallTraits<C, R, A...> deduce(R(C::*)(A...));

    using Deduced = decltype(deduce(&std::decay_t<Func>::operator()));
public:
    using ReturnType = typename Deduced::ReturnType;
    using ArgsTuple  = typename Deduced::ArgsTuple;
    static constexpr bool isMember = false;
};

// =============================================================================
// =============================================================================

template<size_t I, size_t MinArgs, typename TargetType, typename DefaultsTuple>
bool extractArg(ValueSpan args, const DefaultsTuple& defaults, TargetType& outVal) {
    if (I < args.size()) {
        if (!ValueConverter<TargetType>::check(args[I])) {
            return false;
        }
        outVal = ValueConverter<TargetType>::fromValue(args[I]);
        return true;
    } else {
        if constexpr (I >= MinArgs) {
            outVal = static_cast<TargetType>(std::get<I - MinArgs>(defaults));
            return true;
        }
        return false;
    }
}

template<typename Ret, typename... Args, typename... Defaults, size_t... Is>
bool invokeTrampoline(
    Ret(*func)(Args...),
    ValueSpan args,
    Value& ret,
    const std::tuple<Defaults...>& defaults,
    std::index_sequence<Is...>
) {
    constexpr size_t totalArgs = sizeof...(Args);
    constexpr size_t numDefaults = sizeof...(Defaults);
    static_assert(numDefaults <= totalArgs, "Too many default arguments !");
    constexpr size_t minArgs = totalArgs - numDefaults;

    if (args.size() < minArgs || args.size() > totalArgs) {
        return false;
    }
    std::tuple<std::decay_t<Args>...> unpackedArgs;
    bool ok = (extractArg<Is, minArgs>(args, defaults, std::get<Is>(unpackedArgs)) && ...);
    if (!ok) {
        return false;
    }
    if constexpr (std::is_void_v<Ret>) {
        std::apply(func, unpackedArgs);
        ret = Value();
    } else {
        Ret result = std::apply(func, unpackedArgs);
        ret = ValueConverter<std::decay_t<Ret>>::toValue(result);
    }
    return true;
}

template<typename Func, typename... Defaults>
void RegisterAutoFunction(
    std::string_view name,
    Func func,
    std::tuple<Defaults...> defaults = {},
    std::string_view usage = ""
) {
    // inline void RegisterFunction(const std::string& name, CallBack cb, std::string desc = "") {
    FunctionMap::RegisterFunction(name.data(), [func, defaults, usage](VM&, ValueSpan args, Value& ret) -> bool {
        constexpr size_t totalArgs = std::tuple_size_v<typename FunctionTraits<Func>::ArgsTuple>;
        if (!invokeTrampoline(func, args, ret, defaults, std::make_index_sequence<totalArgs>{})) {
            if (!usage.empty()) Tools::errorf("usage: %.*s\n", (int)usage.size(), usage.data());
            return false;
        }
        return true;
    }, usage.data());
}

//------------------------------------------------------------------------------
// Constants
//------------------------------------------------------------------------------
template<typename T>
inline U32 RegisterAutoConstant(std::string_view name, const T& value) {
    using Decayed = std::decay_t<T>;
    using CleanType = std::conditional_t<std::is_same_v<Decayed, char*>, const char*, Decayed>;

    std::string nameStr(name);
    Value scriptVal = ValueConverter<CleanType>::toValue(value);
    return FunctionMap::RegisterConstants(nameStr, scriptVal);
}

} //namespace DLS

// =============================================================================
// Macros (not in namespace!!)
// =============================================================================
#define DECLARE_SCRIPT_STRUCT(StructType) \
template<> \
struct StructMarshallTraits<StructType> { \
    static constexpr bool isRegistered = true; \
    inline static U16 marshallId = 0xFFFF; \
    static U16 getMarshallId() { return marshallId; } \
}


#define DEFINE_FUNCTION(name, retType, args, defaults, usage) \
static retType _impl_##name args; \
struct _reg_##name { \
    _reg_##name() { \
        DLS::RegisterAutoFunction(#name, &_impl_##name, std::make_tuple defaults, #name #args " - " usage); \
    } \
}; \
static _reg_##name _inst_##name; \
static retType _impl_##name args


#define DEFINE_NS_FUNCTION(ns, name, retType, args, defaults, usage) \
static retType _impl_##ns##_##name args; \
struct _reg_##ns##_##name { \
    _reg_##ns##_##name() { \
        DLS::RegisterAutoFunction(#ns "::" #name, &_impl_##ns##_##name, std::make_tuple defaults, #ns "::" #name #args " - " usage); \
    } \
}; \
static _reg_##ns##_##name _inst_##ns##_##name; \
static retType _impl_##ns##_##name args


// COMPAT ElfScript ;)
#define DefineEngineFunction(name, retType, args, defaults, usage) \
static retType _impl_##name args; \
struct _reg_##name { \
    _reg_##name() { \
        DLS::RegisterAutoFunction(#name, &_impl_##name, std::make_tuple defaults, #name #args " - " usage); \
    } \
}; \
static _reg_##name _inst_##name; \
static retType _impl_##name args




