//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// VM Flat Tape - rewritten to pure flat 32bit OP_CODE Stack
//-----------------------------------------------------------------------------
#pragma once

#ifdef DLS_DEBUG
#include <cassert>
#endif

#include <cstdint>
#include <memory>
#include <vector>
#include <cstring> //mem ...
#include <span>
#include "Types.h"
#include "Value.h"
#include "FunctionMap.h"
#include "Globals.h"

#ifndef DLS_MAX_ARRAY_ELEMENTS
#define DLS_MAX_ARRAY_ELEMENTS 65536
#endif

#ifndef DLS_VM_STACKSIZE
#define DLS_VM_STACKSIZE 1024
#endif

#define OP_NO_OP UINT32_MAX


namespace DLS {

    void PrintRuntimeError(const std::string& message
    , const std::string& p1 = "",const std::string& p2 = "",const std::string& p3 = "");

    size_t disassembleInstruction(const uint32_t* code, size_t offset, const S32 stk = -1, const size_t callstk = 0, size_t localsSize = 0);
    void disassembleCode(const uint32_t* code, size_t codeSize);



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

    enum class RegisterType: U8{
        Global,
        Literal,
        ArrayField,
        NONE
    };

    struct RegisterEntry {
        U32 mMainIndex = UINT32_MAX;
        U8 mSecondIndex = UINT8_MAX;
        RegisterType mType = RegisterType::NONE; //U8
    };
    struct RegisterManager {
        // hash , entry
        std::vector<RegisterEntry> mLookUp;

        // U64 makeHash(RegisterType type, U32 mainIndex, U8 secIndex = UINT8_MAX) {
        //     return (static_cast<uint64_t>(mainIndex) << 16) |
        //     (static_cast<uint64_t>(secIndex) << 8) |
        //     static_cast<uint64_t>(type);
        // }

        // hashtable would be faster but for compile i keep it simple and get the
        // register directly from the vector
        U32 queryRegister(RegisterType type, U32 mainIndex, U8 secIndex = UINT8_MAX) {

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
        U32 insertRegister(RegisterType type, U32 mainIndex, U8 secIndex = UINT8_MAX) {
            U32 result = queryRegister(type,mainIndex,secIndex);
            if (result < UINT32_MAX) return result;
            result = (U32)mLookUp.size();
            mLookUp.push_back({mainIndex,secIndex, type});
            return result;
        }
    };



    struct ArrayEntry {
        ValueVector Elements;
        void setAssigned(bool isAssigned) {
            if (isAssigned) mAssingCount++;
            else {
                #ifdef DLS_DEBUG
                assert(mAssingCount > 0 && "Array Assign counter out of bounds!");
                #endif
                mAssingCount--;
            }
        }
        bool isAssigned() { return mAssingCount > 0;}
    private:
        S64 mAssingCount = 0;
    };
    // ------------------------------------------
    // Variables
    // ------------------------------------------


    struct VariableStorage {

        std::unordered_map<U32,size_t> mGlobalsLookUp;
        ValueVector mGlobalsRegister;

        ValueVector mLiteralsRegister;

        std::vector<ArrayEntry> mArrays;
        std::vector<size_t> mArrayTempAssigned;

        std::vector<size_t> mFunctions;
        std::vector<size_t> mReturnStack;

        VariableStorage();

        void reset();
        S64 getGlobalRegister(U32 symId);
        size_t reserveGlobal(U32 symId);

        inline void saveGlobal(size_t index, const Value& value) {
            #ifdef DLS_DEBUG
            assert (index < mGlobalsRegister.size() && "SAVE: GLOBALS REGISTER OUT OF BOUNDS");
            #endif

            if (mGlobalsRegister[index].isArray()) [[unlikely]] {
                size_t oldIndex = mGlobalsRegister[index].getFastLong();
                mArrays[oldIndex].setAssigned(false);
            }
            if (value.type == ValueType::Array) [[unlikely]] {
                mGlobalsRegister[index] = copyArray((size_t)value.getFastLong());
                return;
            }

            mGlobalsRegister[index] = value;
        }

       inline const Value& getGlobal(size_t index)  const {
            #ifdef DLS_DEBUG
            assert (index < mGlobalsRegister.size() && "LOAD: GLOBALS REGISTER OUT OF BOUNDS");
            #endif
            return mGlobalsRegister[index];
        }
        inline Value& getGlobalRef(size_t index) {
            #ifdef DLS_DEBUG
            assert (index < mGlobalsRegister.size() && "LOAD: GLOBALS REGISTER OUT OF BOUNDS");
            #endif
            return mGlobalsRegister[index];
        }
        bool getGlobalVariableValueRef(const std::string& varName, Value& ret);

        // --------------------------------------------------------------------
        void ArrayFreeTemp();
        // --------------------------------------------------------------------
        inline Value createArray(const ValueVector& values, bool assignTemp = false) {
            S64 masterIndex = (S64)reserveArray();

            // i need the temp assigned, when it's added as a func param
            if (assignTemp) [[unlikely]]{
                mArrays[(size_t)masterIndex].setAssigned(true);
                mArrayTempAssigned.push_back((size_t)masterIndex);
            }

            Value result = Value(masterIndex);
            result.type = ValueType::Array;
            mArrays[masterIndex].Elements = values;
            return result;
        }

        bool getArrayByMasterIndexSafe(size_t masterIndex, ValueVector& result);

         inline const ValueVector& getArrayByMasterIndex(size_t masterIndex) {
            #ifdef DLS_DEBUG
            assert(masterIndex < mArrays.size() && "Master index array out of range");
            #endif
            return mArrays[masterIndex].Elements;
        }

        inline const Value& getArray(size_t varIndex, U32 index)  {
            Value& arrValue = getGlobalRef(varIndex);
            if (!arrValue.isArray()) [[unlikely]] {
                PrintRuntimeError("This is not a array Value!");
                return ValueEmpty;
            }
            size_t masterIndex =(size_t)arrValue.getFastLong();

            if (index >= mArrays[masterIndex].Elements.size()) [[unlikely]] {
                // mArrays[masterIndex].Elements.resize(index + 1);
                PrintRuntimeError("Array index out of bounds.");
                return ValueEmpty;
            }
            return mArrays[masterIndex].Elements[index];

        }

        inline size_t reserveArray() {
            for (size_t i = 0; i < mArrays.size(); i++) {
                if (!mArrays[i].isAssigned()) return i;
            }
            size_t result = mArrays.size();
            mArrays.push_back({});
            return result;
        }

        inline Value copyArray(size_t curMasterIndex) {
            size_t newIndex = reserveArray();
            mArrays[newIndex].Elements = mArrays[curMasterIndex].Elements;
            mArrays[newIndex].setAssigned(true); //new entry
            Value result = Value( (S64) newIndex);
            result.type = ValueType::Array;
            return result;
        }

        inline void saveArray(Value& arrValue , U32 index, const Value& value) {

            if (index  >= DLS_MAX_ARRAY_ELEMENTS - 1) [[unlikely]]{
                PrintRuntimeError("Array index overflow max array elements!");
                return;
            }

            Value finaleValue = (value.type == ValueType::Array) ? copyArray((size_t)value.getFastLong()) : value;

            if (arrValue.isArray()) {
                size_t masterIndex =(size_t)arrValue.getFastLong();
                if (index >= mArrays[masterIndex].Elements.size()) {
                    mArrays[masterIndex].Elements.resize(index + 1);
                }
                if (mArrays[masterIndex].Elements[index].isArray()) {
                    size_t oldIndex = (size_t)mArrays[masterIndex].Elements[index].getFastLong();
                    mArrays[oldIndex].setAssigned(false);
                }
                // copyArray already set AssingCount
                mArrays[masterIndex].Elements[index] = finaleValue ;
            } else {
                size_t masterIndex = mArrays.size();
                mArrays.push_back({});
                arrValue = Value((S64)masterIndex);
                arrValue.type = ValueType::Array;
                if (index >= mArrays[masterIndex].Elements.size()) {
                    mArrays[masterIndex].Elements.resize(index + 1);
                }
                mArrays[masterIndex].Elements[index] = finaleValue ;
            }
        }
        inline void saveArray(size_t varIndex, U32 index, const Value& value) {
            Value arrValue = getGlobal(varIndex);
            bool doSave =  !arrValue.isArray();
            saveArray(arrValue, index, value);
            if (doSave) saveGlobal(varIndex,arrValue);
        }

        //  -- Literals --
        U32 saveLiteral(const Value& value);

        inline const Value& getLiteral(size_t index) const {
            #ifdef DLS_DEBUG
            assert (index < mLiteralsRegister.size() && "LOAD: Literals REGISTER OUT OF BOUNDS");
            #endif
            return mLiteralsRegister[index];
        }

    };

    // ------------------------------------------
    // FWD
    // ------------------------------------------
    struct VM;

    // ------------------------------------------
    // Loops
    // ------------------------------------------
    struct LoopContext {
        std::vector<size_t> break_slots;
        std::vector<size_t> continue_slots;
    };

    // ------------------------------------------
    // VM
    // ------------------------------------------

    struct VM {
        U32 pc = 0;
        std::vector<U32> tape;
        // U32 STK = 0;
        // ValueVector stack;
        // Value stack[DLS_VM_STACKSIZE];

        std::vector<LoopContext> mLoopStack;
        VariableStorage Variables;

        U32 lastEmittedCode = OP_NO_OP;

        // ValueVector mLiterals;
        Value run();

        VM() {
            // stack.resize(DLS_VM_STACKSIZE);
        }
        ~VM() = default;


        // ------------------------------------------
        // Tape functions
        // ------------------------------------------
        void emitCode(const U32 opcode );
        U32 emitValue(Value val);
        void emitTapeChunk(const U32 tapeChunk);
        void emitJumpOffset(const U32 offset);
        void patchJumpOffset(const U32 tapePosition, const U32 offset);
        U32 tell();
        void rewind();
        void rewindTape(U32 slot);

        inline U32 peekSlot(U32 reverseOffset) {
            return tape[pc - reverseOffset];
        }

        inline U32 advanceSlot() {
            #ifdef DLS_DEBUG
            assert (pc < tape.size() && "TAPE OVERFLOW");
            #endif
            return tape[pc++];
        }
        inline U32& advanceSlotRef() {
            #ifdef DLS_DEBUG
            assert (pc < tape.size() && "TAPE OVERFLOW");
            #endif
            return tape[pc++];
        }

        inline Value advance_value() {
            Value val;
            std::memcpy(&val, &tape[pc], sizeof(Value));
            pc += 4; // 16 bytes
            return val;
        }


        // // ------------------------------------------
        // // Stack functions
        // // ------------------------------------------
        // // ---- pop
        // inline const Value& POP_STACK() {
        //     #ifdef DLS_DEBUG
        //     assert(STK > 0 && "POP_STACK but stack empty!");
        //     #endif
        //     return stack[--STK];
        // }
        // // ---- peek
        // inline Value& PEEK_STACK(U32 offset = 0) {
        //     #ifdef DLS_DEBUG
        //     assert((STK - offset) >= 0 && "PEEK_STACK underflow!!");
        //     #endif
        //     return stack[STK - 1 - offset];
        // }
        // // ---- peek
        //  void DROP_STACK(U32 count) {
        //     #ifdef DLS_DEBUG
        //     assert((STK - count) >= 0 && "DROP_STACK underflow!");
        //     #endif
        //     STK -= count;
        // }
        // // ---- push
        // inline void PUSH_STACK(const Value& val) {
        //     #ifdef DLS_DEBUG
        //     if (STK >= DLS_VM_STACKSIZE) [[unlikely]] {
        //         PrintRuntimeError("STACK OVERFLOW!");
        //         exit(1);
        //     }
        //     #endif
        //     stack[STK++] = val;
        // }
        //
        // // ---- dup
        // inline void DUP_STACK() {
        //     #ifdef DLS_DEBUG
        //     if (STK >= DLS_VM_STACKSIZE) [[unlikely]] {
        //         PrintRuntimeError("STACK OVERFLOW!");
        //         exit(1);
        //     }
        //     #endif
        //     stack[ STK  ] = stack[ STK - 1 ];
        //     STK++;
        // }
        //
        //
        // U32 STACK_SIZE() {
        //     return STK;
        // }

        // ------------------------------------------
        // Run script  functions
        // ------------------------------------------
        bool PlaceTapeAtScriptFunction(const Value& var) {
            if (var.type != ValueType::Function ) [[unlikely]] return false;
            if (pc < tape.size() - 1) Variables.mReturnStack.push_back(pc);
            pc = Variables.mFunctions[(size_t)var.getFastLong()];
            if (pc >= tape.size()) [[unlikely]] return false;
            return true;
        }

        // ------------------------------------------
        // Debug:
        // ------------------------------------------

        void dumpTape(size_t start = 0, size_t end = SIZE_MAX);

    };
    // =========================================================================




    #define OP_CODE_LIST \
    X(op_exit,          0, "exit") \
    X(op_pop_stack,     0, "pop the stack") \
    X(op_pop_stack_count, 1, "pop stack with count") \
    X(op_dup,           0, "duplicated last stack value") \
    X(op_clear_temp_arrays, 0, "clear temp arrays") \
    X(op_load_global,    1, "load a global variable") \
    X(op_save_global,    1, "save a global variable") \
    X(op_load_array,     2, "load a array") \
    X(op_save_array,     2, "save a array") \
    X(op_load_field,     2, "load a object field") \
    X(op_save_field,     2, "save a object field") \
    X(op_constuct_array,  2, "construct a array") \
    X(op_literal,        1, "push a value") \
    X(op_add,            0, "math +") \
    X(op_inc,            1, "math ++") \
    X(op_dec,            1, "math --") \
    X(op_sub,            0, "math -") \
    X(op_mul,            0, "math *") \
    X(op_div,            0, "math /") \
    X(op_modulo,         0, "math %") \
    X(op_assign_add,     0, "math +=") \
    X(op_assign_sub,     0, "math -=") \
    X(op_assign_mul,     0, "math *=") \
    X(op_assign_div,     0, "math /=") \
    X(op_bit_or,         0, "bit |") \
    X(op_bit_xor,        0, "bit ^") \
    X(op_bit_and,        0, "bit &") \
    X(op_bit_shl,        0, "bit <<") \
    X(op_bit_shr,        0, "bit >>") \
    X(op_or,             0, "logical ||") \
    X(op_and,            0, "logical &&") \
    X(op_greater,        0, "compare >") \
    X(op_lower,          0, "compare <") \
    X(op_equal,          0, "compare ==") \
    X(op_not_equal,      0, "compare !=") \
    X(op_lower_equal,    0, "compare <=") \
    X(op_greater_equal,  0, "compare >=") \
    X(op_jump,           1, "jump") \
    X(op_jump_if_true,   1, "jump true") \
    X(op_jump_if_false,  1, "jump false") \
    X(op_jump_if_true_no_pop,   1, "jump false no pop") \
    X(op_jump_if_false_no_pop,  1, "jump false no pop") \
    X(op_for_range_start,       2, "op_for_range_start") \
    X(op_for_range_jump,        2, "op_for_range_jump") \
    X(op_cfunc,       2, "call a c registered func") \
    X(op_cfunc_void,  2, "call a c registered func but do not push a value.") \
    X(op_func_def,    1, "define a lambda") \
    X(op_return,      0, "return") \
    X(op_invalid,     0, "invalid instruction!")

    #define X(name, args, comment) name,
    enum OpCodes : U32 {
        OP_CODE_LIST
    };
    #undef X

    // ----- OpCode Infos from X Macro -----
    struct OpCodeInfo {
        const char* name;
        U32 emittedCount;
        const char* comment;
    };

    #define X(name, args, comment) {#name, args, comment},
    constexpr OpCodeInfo OpCodeInfos[] = {
        OP_CODE_LIST
    };
    #undef X


// =============================================================================
} //namespace
#ifdef IMPLEMENT_DLS
#include "VM.cpp"
#endif // IMPLEMENT_DLS

