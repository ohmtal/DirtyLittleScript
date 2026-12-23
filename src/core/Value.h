//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// Value (union)
//-----------------------------------------------------------------------------

#pragma once

#include <cstdint>
#include <memory>
#include <format>
#include <vector>
#include "Types.h"
#include "toolbox/SymbolTable.h"

namespace DLS {


    // ------------------------------------------
    // Value
    // ------------------------------------------
    enum class ValueType: U8 {
        None,
        Double,
        Long,
        Pointer,
        String,
        Function, // using p
        Array,    // using l
        Object    // using p with marshallId
    };
    //
    struct MarshallTag { U16 id; };
    struct SubTypeTag { U8 id; };

    inline U8 gSubTypeIndex = 0;
    inline SubTypeTag AllocSubType() { return SubTypeTag(++gSubTypeIndex);}


    struct alignas(16) Value {
        union {
            F64 d;
            S64 l;
            void* p;
            U32 strId;

        } ;
        U32 flags = 0;      // 4 byte flags can be used to type something like pointers
        ValueType type = ValueType::None; // 1 byte
        U8 subType     = 0; //U8;
        U16 marshallId = 0; // for structs field access

        // ------------------
        Value() { type = ValueType::None;  }
        Value(F64 val) { type = ValueType::Double; d = val; }
        Value(F32 val) { type = ValueType::Double; d = (F64)val; }
        Value(S32 val) { type = ValueType::Long; l = (S64)val; }
        Value(U32 val) { type = ValueType::Long; l = (S64)val; }
        Value(U64 val) { type = ValueType::Long; l = (S64)val; }
        Value(U8 val)  { type = ValueType::Long; l = (S64)val; }
        Value(S64 val) { type = ValueType::Long; l = val; }
        Value(bool val) { type = ValueType::Long; l = val ? 1 : 0; }
        // same as U64 on 64bit=> Value(size_t val) { type = ValueType::Long; l = (S64)val; }
        Value(std::string val) { type = ValueType::String; strId = StringTable::insert(val); }
        Value(void* val) { type = ValueType::Pointer; p = val; }
        Value(void* val, SubTypeTag tag) { type = ValueType::Pointer; p = val; subType = tag.id;}
        Value(void* val, MarshallTag tag) { type = ValueType::Pointer; p = val; marshallId = tag.id;}
        // ------------------
        bool operator==(const Value& other) const {
            if (type != other.type ||
                subType != other.subType ||
                flags != other.flags ||
                marshallId != other.marshallId) {
                return false;
            }

            switch (type) {
                case ValueType::None:
                    return true;

                case ValueType::Double:
                    return d == other.d;

                case ValueType::Array:
                case ValueType::Long:
                    return l == other.l;

                case ValueType::Function:
                case ValueType::Object:
                case ValueType::Pointer:
                    return p == other.p ;

                case ValueType::String:
                    return strId == other.strId;

                // clang warns me when i forget one after adding it ;)
                // default:
                //     return false;
            }
            return false;
        }
        // ------------------
        inline bool isNumber() const{ return (type == ValueType::Double || type == ValueType::Long); }
        inline bool isDouble() const{ return type == ValueType::Double; }
        inline bool isFloat() const{ return type == ValueType::Double; }
        inline bool isLong() const{ return type == ValueType::Long; }
        inline bool isInt() const{ return type == ValueType::Long; }
        inline bool isPointer() const { return type == ValueType::Pointer; }
        inline bool isPointerSubType(SubTypeTag subtype) const { return type == ValueType::Pointer && subType == subtype.id; }
        inline bool isPointerMarshall(U16 marshall_id) const { return type == ValueType::Pointer && marshallId == marshall_id; }
        inline bool isPointerMarshall(MarshallTag marshall) const { return type == ValueType::Pointer && marshallId == marshall.id; }
       inline bool isString() const{ return type == ValueType::String; }
        inline bool isFunction() const{ return type == ValueType::Function; }
        inline bool isArray() const{ return type == ValueType::Array; }
        // ------------------
        inline F64 getFastDouble() { return d;}

        F64 getDoubleSlowPath() const;

        FORCE_INLINE F64 getDouble() const {
                if (type == ValueType::Double) [[likely]] return d;
                else if (type == ValueType::Long) return static_cast<F64>(l);
                else return getDoubleSlowPath();
        }

        // ------------------
       inline S64 getFastLong() const { return l; }

       S64 getLongSlowPath(ValueType type, S64 payload_l, F64 payload_d) const;

       FORCE_INLINE S64 getLong() const {
           if (type == ValueType::Long) [[likely]] {
               return l;
           }
           return getLongSlowPath(type, l, d);
       }

        // ------------------
        inline F32 getFloat() const { return static_cast<F32>( getDouble()); }
        inline U8 getU8()     const { return static_cast<U8>( getLong()); }
        inline U32 getUInt()  const { return static_cast<U32>( getLong()); }
        inline S32 getInt()   const { return static_cast<S32>( getLong()); }
        inline U64 getU64()   const { return static_cast<U64>( getLong()); }
        inline bool getBool() const { return  getLong() != 0; }
        // ------------------
        inline const std::string& getString() const {
            if (type == ValueType::String) [[likely]] return StringTable::get(strId);
            static const std::string empty = "";
            return empty;
        }
        // ------------------
        inline void * getPointer() const {
            if (type == ValueType::Pointer) [[likely]] return p;
            else return nullptr;
        }

        // ------------------
        const std::string toString() const;

    }; //Value

    static const Value ValueNull = Value(0);
    static const Value ValueEmpty = Value();
    static const Value ValueNaN = Value(NaN);

} //namespace

#ifdef IMPLEMENT_DLS
#include "Value.cpp"
#endif // IMPLEMENT_DLS
