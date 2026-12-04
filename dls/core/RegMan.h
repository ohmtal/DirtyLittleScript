//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// Register Manager
//-----------------------------------------------------------------------------
#pragma once
#include "Types.h"

// NOTE: I have no idea how to efficent set a uniqe register index for an
//       array load/save so this is on hold !
//       I need a counter for arrays and fields - i guess.
//       The register must be uniqe - thats it.


// #define DLS_REGISTER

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
 *
 *  NOTE: How to handle Arrays and Fields?! Do I need two register one for the variable.
 *        No idea how to handle them. I can not add a register for every array entry.
 *
 *  NOTE: the register will only sync Fields! I use Register with the Regman Database!
 *        so i need to change the RegisterEntry? and the register can't be localy.
 *        The trick is i have only one Vector which is used by the VM. And instead of
 *        push/pop i emit the Register. This makes the emittedCount Variable and i will
 *        drop not be able to use the emittedCount and disassemble the op codes like now.
 *        or i need to add another flag which tell it's with dynamic parameters.
 *        The first Byte will be the parameter then.
 *
 *  =>  Literals can be written directly to the register at compile time!
 *
 *  =>  Globals are a bit tricky since i change them inside c-code to simulate parameter
 *      See also `fluxVM.Variables.saveGlobal` in BaseFlux. So a sync is difficult.
 *      So i can modify saveGlobal to write directly to the register ?  I can completly skip
 *      mGlobalsRegister and only use register ?!
 *
 *  =>  fields are directly used by function calls if they are not live synced i get a problem
 *
 *  =>  arrays are also need to be synced directly!
 *      => my op_save_array/op_load_array register fetch is nonsence since it does only register the "main"
 *         variable and the dimension and it's indexes. And if i do add every array entry into the
 *         the register it's broken fast!
 * */

namespace DLS {



enum class RegisterType: U8{
    Global,
    Literal,
    Field,
    Array, //<<< NOTE HOW ??!?!? <<<
    NONE
};

struct RegisterEntry { //12 Byte 1+3+4+4
    RegisterType mType = RegisterType::NONE; //U8
    U32 mMainIndex = UINT32_MAX;
    U32 mSecondIndex = UINT32_MAX;
};

class RegisterManager {
    std::vector<RegisterEntry> mLookUp;
    std::vector<U32> mRegisterList;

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
        mRegisterList.push_back(reg);
    }

public:
    U32 pop() {
        popped++;
#ifdef DLS_DEBUG
        assert(mRegisterList.size() > 0 && "RegisterManager - Register underflow");
#endif
        U32 result = mRegisterList.back();
        mRegisterList.pop_back();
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
