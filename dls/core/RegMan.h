//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// Register Manager
//-----------------------------------------------------------------------------
#pragma once
#include "Types.h"

/*
 * Registers
 *
 * The RegisterEntry should be used to handle global write back on op_return
 * I also need to store the current registers in a vector to submit them when
 * a op code is emitted - so i need to know who need them and how many.
 * I have these information in the op code list ...
 *
 * Not sure if i push the literals directly into the register or put them into the
 * in the Literal list first.
 *
 * arrays can be heavy to put them to the registers ?! not sure if i did unterstand
 * the register concept correctly
 * */

namespace DLS {


enum class RegisterType: U8{
    Global,
    Literal,
    Field,
    NONE
};

struct RegisterEntry { //12 Byte 1+3+4+4
    RegisterType mType = RegisterType::NONE; //U8
    U32 mMainIndex = UINT32_MAX;
    U32 mSecondIndex = UINT32_MAX;
};
struct RegisterManager {
    std::vector<RegisterEntry> mLookUp;

    // U64 makeHash(RegisterType type, U32 mainIndex, U8 secIndex = UINT8_MAX) {
    //     return (static_cast<uint64_t>(mainIndex) << 16) |
    //     (static_cast<uint64_t>(secIndex) << 16) |
    //     static_cast<uint64_t>(type);
    // }

    // hashtable would be faster but for compile i keep it simple and get the
    // register directly from the vector
    U32 query(RegisterType type, U32 mainIndex, U32 secIndex = UINT32_MAX) {

        for (U32 i = 0; i < mLookUp.size(); i++) {
            const RegisterEntry& entry = mLookUp[i];
            if (entry.mType == type
                && entry.mMainIndex == mainIndex
                && entry.mSecondIndex == secIndex
            ) {
                return i;
            }
        }
        return UINT32_MAX;
    }
    U32 insert(RegisterType type, U32 mainIndex, U32 secIndex = UINT32_MAX) {
        U32 result = query(type,mainIndex,secIndex);
        if (result < UINT32_MAX) return result;
        result = (U32)mLookUp.size();
        mLookUp.push_back({type,mainIndex,secIndex});
        return result;
    }
};

} // namespace DLS
