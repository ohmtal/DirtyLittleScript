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

class RegisterManager {
    std::vector<RegisterEntry> mLookUp;
    std::vector<U32> mRegisters;

    //FIXME this should be used on OP_EXIT/OP_RETURN to sync the used globals and fields
    std::vector<U32> mRegisterWriteBack;

    U32 pushed = 0;
    U32 popped = 0;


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

    void push(U32 reg) {
        pushed++;
        mRegisters.push_back(reg);
    }

public:
    U32 pop() {
        popped++;
#ifdef DLS_DEBUG
        assert(mRegisters.size() > 0 && "RegisterManager - Register underflow");
#endif
        U32 result = mRegisters.back();
        mRegisters.pop_back();
        return result;
    }


    // NOTE Literal need the info if it's already on the register - no need to save again only push
    //      to mRegisters! -  i simply return UINT32_MAX!
    U32 insert(RegisterType type, U32 mainIndex, U32 secIndex = UINT32_MAX) {
        U32 result = query(type,mainIndex,secIndex);
        push(result);

        if (result < UINT32_MAX) {
            if (type == RegisterType::Literal) return UINT32_MAX;
            return result;
        }
        result = (U32)mLookUp.size();
        mLookUp.push_back({type,mainIndex,secIndex});
        return result;
    }

    void printSummery() {
        Tools::printf("-----------------------------------------------\n");
        Tools::printf("Register Manager Summery:\n");
        Tools::printf("Register count: %zu\n", mLookUp.size());
        Tools::printf("        pushed: %u\n", pushed);
        Tools::printf("        popped: %u\n", popped);
        Tools::printf("-----------------------------------------------\n");
    }

};

} // namespace DLS
