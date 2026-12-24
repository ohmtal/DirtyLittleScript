//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// VM Flat Tape
//-----------------------------------------------------------------------------
#define COMPUTED_GOTO // default on for gcc and clang
#define DLS_USE_STACK_PTR // slightly faster
//-----------------------------------------------------------------------------
#ifdef DLS_DEBUG
#include <cassert>
#endif

#include "Marshall.h"
#include "Token.h"

#ifndef IMPLEMENT_DLS
#include "VM.h"
#endif

namespace DLS {


    void PrintRuntimeError(const std::string& message
    , const std::string& p1,const std::string& p2,const std::string& p3) {
        Tools::errorf("[Runtime-ERROR]: %s %s %s %s\n", message.c_str(),p1.c_str(),p2.c_str(),p3.c_str());
    }

    enum class MathOp {
        Add,
        Sub,
        Mul,
        Div,
    };

    template<MathOp Op>
    void doMath(Value& dst, const Value& a, const Value& b) {
        double da = a.isDouble() ? a.d : (a.isLong() ? static_cast<double>(a.l) : 0.0);
        double db = b.isDouble() ? b.d : (b.isLong() ? static_cast<double>(b.l) : 0.0);

        double res;
        if constexpr (Op == MathOp::Add)      res = da + db;
        else if constexpr (Op == MathOp::Sub) res = da - db;
        else if constexpr (Op == MathOp::Mul) res = da * db;
        else if constexpr (Op == MathOp::Div) {
            if (db == 0.0) [[unlikely]] { dst = Value(); return; }
            res = da / db;
        }

        dst.d = res;
        dst.type = ValueType::Double;
    }


    // =========================================================================
    // Variable Storage
    // =========================================================================
    bool VariableStorage::getArrayByMasterIndexSafe(size_t masterIndex, ValueVector& result) {
        if (masterIndex >= mArrays.size() ) return false;
        result  = mArrays[masterIndex].Elements;
        return true;
    }

    void VariableStorage::ArrayFreeTemp(){
        for (auto idx : mArrayTempAssigned) {
            mArrays[idx].setAssigned(false);
        }
        mArrayTempAssigned.clear();
    }

    bool VariableStorage::getGlobalVariableValueRef(const std::string& varName, Value& ret){
        S64 index = getGlobalRegister(SymbolTable::insert(varName));
        if (index < 0 ) return false;
        ret = getGlobal((size_t)index);
        return true;
    }


    size_t VariableStorage::reserveGlobal(U32 symId){
        S64 index = getGlobalRegister(symId);
        if (index < 0 ) {
            index = mGlobalsRegister.size();
            mGlobalsLookUp[symId] = index;
            mGlobalsRegister.push_back(Value());
        }
        return (size_t) index;
    }

    S64 VariableStorage::getGlobalRegister(U32 symId){
        auto it = mGlobalsLookUp.find(symId);
        if (it != mGlobalsLookUp.end()) [[likely]] {
            return it->second;
        }
        return -1;
    }

    void VariableStorage::reset(){
        mReturnStack.clear();
        mFuncParameterStack.clear(); mFuncParameterStack.push_back({});
        mFunctions.clear();
        mArrays.clear();
        mArrayTempAssigned.clear();
        mGlobalsRegister.clear();
        mGlobalsLookUp.clear();
    }

    VariableStorage::VariableStorage(){
        mGlobalsRegister.reserve(65536);
        mFuncParameterStack.reserve(8);
        mFuncParameterStack.push_back({});
    }

    U32 VariableStorage::saveLiteral(const Value& value) {
        // not the fastest way but only used on compile time
        for (size_t iter = 0; iter < mLiteralsRegister.size(); iter++) {
            if (mLiteralsRegister[iter] == value) return (U32) iter;
        }
        U32 result = (U32) mLiteralsRegister.size();
        mLiteralsRegister.push_back(value);
        return result;
    }

    // =========================================================================
    // Virtual Machine
    // =========================================================================
    void VM::rewindTape(const U32 slot) {
        if (tape.size() > slot) {
            tape.resize(slot);
            lastEmittedCode = OP_NO_OP;
        }
    }


    void VM::rewind(){ pc = 0;}

    U32 VM::tell(){ return (U32)tape.size(); }

    void VM::patchJumpOffset(const U32 tapePosition, const U32 offset){ tape[tapePosition] = offset; }

    void VM::emitJumpOffset(const U32 offset){ tape.push_back( offset); }

    void VM::emitTapeChunk(const U32 tapeChunk){ tape.push_back( tapeChunk); }

    U32 VM::emitValue(const Value val) {
        #ifdef DLS_DEBUG
        assert(sizeof(Value) <= 4 * sizeof(U32) && "Value size missmatch! Only 16 byte Values allowed.");
        #endif
        U32 startIp = (U32)tape.size();
        tape.resize(startIp + 4);

        if (sizeof(Value) < 16) {
            tape[startIp] = 0;
            tape[startIp + 1] = 0;
            tape[startIp + 2] = 0;
            tape[startIp + 3] = 0;
        }

        std::memcpy(&tape[startIp], &val, sizeof(Value));
        return startIp;
    }

    void VM::emitCode(const U32 opcode){
        tape.push_back(opcode);lastEmittedCode=opcode;

        //TEST REGISTER
        #ifdef DLS_REGISTER
        #ifdef DLS_DEBUG
        Tools::printf(":: EMIT CODE :: %u (%s)\n", opcode,OpCodeInfos[opcode].name );
        #endif
        #endif
    }

    // -----------------------------------------------------------------------------
    enum OpCode : uint32_t {
        #define X(name, args, comment) OP_##name,
        OP_CODE_LIST
        #undef X
    };
    // -----------------------------------------------------------------------------
    Value VM::run()  {
        if (tape.size() == 0 || pc + 1 >= tape.size()) [[unlikely]]{
            return Value(0);
        }

        // ------------------------------------------
        // Stack functions
        // ------------------------------------------
        Value stack[DLS_VM_STACKSIZE];


#ifdef DLS_USE_STACK_PTR
        Value* pStack = stack;

        auto STACK_COUNT = [&stack, &pStack]() -> U32 {
            return static_cast<U32>(pStack - stack);
        };

        // ---- pop
        auto POP_STACK = [&stack, &pStack]() -> const Value& {
            #ifdef DLS_DEBUG
            assert(pStack > stack && "POP_STACK but stack empty!");
            #endif
            return *--pStack;
        };

        // ---- peek
        auto PEEK_STACK = [&stack, &pStack](U32 offset = 0) -> Value& {
            #ifdef DLS_DEBUG
            assert((pStack - stack) > offset && "PEEK_STACK underflow!!");
            #endif
            return pStack[-1 - static_cast<ptrdiff_t>(offset)];
        };

        // ---- drop
        auto DROP_STACK = [&stack, &pStack](U32 count) -> void {
            #ifdef DLS_DEBUG
            assert((pStack - stack) >= count && "DROP_STACK underflow!!");
            #endif
            pStack -= count;
        };

        // ---- push
        auto PUSH_STACK = [&stack, &pStack](const Value& val) -> void {
            #ifdef DLS_DEBUG
            assert((pStack - stack) < DLS_VM_STACKSIZE && "PUSH_STACK overflow!!");
            #endif
            *pStack++ = val;
        };

        // ---- dup
        auto DUP_STACK = [&stack, &pStack]() -> void {
            #ifdef DLS_DEBUG
            assert(pStack > stack && "DUP_STACK underflow!!");
            assert((pStack - stack) < DLS_VM_STACKSIZE && "DUP_STACK overflow!!");
            #endif
            *pStack = pStack[-1];
            pStack++;
        };

#else
        U32 STK = 0;

        auto STACK_COUNT = [&STK]() -> U32 {
            return STK;
        };
        // ---- pop
        auto POP_STACK = [&stack,&STK]() -> const Value& {
            #ifdef DLS_DEBUG
            assert(STK > 0 && "POP_STACK but stack empty!");
            #endif
            return stack[--STK];
        };

        // ---- peek
        auto PEEK_STACK = [&stack,&STK](U32 offset = 0) -> Value& {
            #ifdef DLS_DEBUG
            assert(STK > offset && "PEEK_STACK underflow!!");
            #endif
            return stack[STK - 1 - offset];
        };
        // ---- drop
        auto DROP_STACK = [&STK](U32 count) -> void {
            #ifdef DLS_DEBUG
            assert(STK > count && "PEEK_STACK underflow!!");
            #endif
            STK -= count;
        };
        // ---- push
        auto PUSH_STACK = [&stack,&STK](const Value& val) -> void {
            #ifdef DLS_DEBUG
            assert(STK < DLS_VM_STACKSIZE && "PUSH_STACK overflow!!");
            #endif
            stack[STK++] = val;
        };

        // ---- dup
        auto DUP_STACK= [&stack,&STK]() -> void {
            #ifdef DLS_DEBUG
            assert(STK < DLS_VM_STACKSIZE && "DUP_STACK overflow!!");
            #endif
            stack[ STK  ] = stack[ STK - 1 ];
            STK++;
        };
#endif


    #if defined(COMPUTED_GOTO) && (defined(__GNUC__) || defined(__clang__))
    // --- GCC / Clang (Computed Goto) ---
    #define X(name, args, comment) &&handle_##name,
            static const void* dispatch_table[] = {
                OP_CODE_LIST
        };
    #undef X

    #define TARGET(name)        handle_##name:
    #define DISPATCH()          goto *dispatch_table[tape[pc++]]
    #define DISPATCH_OPCODE(op) goto *dispatch_table[op]

    DISPATCH();

    #else
    // --- MSVC / Krempel ---
    #define TARGET(name)        case name:
    #define DISPATCH()          { current_op = tape[pc++]; goto vm_dispatch; }
    #define DISPATCH_OPCODE(op) { current_op = (op); goto vm_dispatch; }


    uint32_t current_op = tape[pc++];
    vm_dispatch:
    switch (current_op) {
    #endif


        // ------------------------------------------
        // Exit (last for jump offsets)
        // ------------------------------------------
        TARGET(op_exit) {
            if (STACK_COUNT() > 0) {
                return PEEK_STACK(0);
            }
            return Value(0);

        }
        // ------------------------------------------
        // POP
        // ------------------------------------------
        TARGET(op_pop_stack) {
            (void) POP_STACK();
            DISPATCH();
        }

        TARGET(op_pop_stack_count) {
            const U32 count = advanceSlot();
            for (int i = 0; i < count; i++) {
                (void) POP_STACK();
            }
            DISPATCH();
        }
        // ------------------------------------------
        // DUP(licate)
        // ------------------------------------------
        TARGET(op_dup) {
            DUP_STACK();
            DISPATCH();
        }
        // ------------------------------------------
        // Variables
        // ------------------------------------------
        TARGET(op_save_global) {
            const U32 varIndex = advanceSlot();
            Variables.saveGlobal(varIndex,POP_STACK());
            DISPATCH();
        }

        TARGET(op_load_global) {
            // TEST: slightly faster but need syntax change
            // PUSH_STACK(Variables.getGlobal(advanceSlot()));
            // DISPATCH();

            const U32 varIndex = advanceSlot();
            const Value& var = Variables.getGlobal(varIndex);
            if (var.type == ValueType::Function) [[unlikely]] {
                PlaceTapeAtScriptFunction(var, {});
            } else {
                PUSH_STACK( var );
            }
            DISPATCH();
        }
        // ------------------------------------------
        // Local stack readonly parameter "$"
        // ------------------------------------------
        TARGET(op_load_local) {
            const U32 index = advanceSlot();
            // if (Variables.mFuncParameterStack.size() == 0 || //THIS SHOULD NEVER HAPPEN!
            if (Variables.mFuncParameterStack.back().size() <= index ) [[unlikely]] {
                PUSH_STACK(ValueEmpty);
                DISPATCH();
            }
            PUSH_STACK(Variables.mFuncParameterStack.back()[index]);
            DISPATCH();
        }
        TARGET(op_save_local) {
            //TODO ? i guess i better use a AST for that nad kick the "$". The parseIdentifier is not optimal
            // but then i nearly have a copy of DreiZehn - on the other hand for "small" script
            // it became to heavy. And at the moment i'am the only one who use it anyway.
            const U32 index = advanceSlot();
            if (Variables.mFuncParameterStack.back().size() <= index ) [[unlikely]] {
                Variables.mFuncParameterStack.back().push_back(POP_STACK());
                DISPATCH();
            }
            Variables.mFuncParameterStack.back()[index] = POP_STACK();
            DISPATCH();
        }
        // ------------------------------------------
        // script function call with paren
        // ------------------------------------------
        TARGET(op_script_func) {
            const U32 varIndex = advanceSlot();
            const U32 argCount = advanceSlot();
            const Value& var = Variables.getGlobal(varIndex);
            {
                if (var.type == ValueType::Function) [[likely]] {
                    ValueVector params;
                    params.resize(argCount);
                    for (S32 i = argCount - 1;i >= 0;  i--) {
                        params[i]=POP_STACK();
                    }
                    PlaceTapeAtScriptFunction(var, params);
                } else {
                    PUSH_STACK( ValueEmpty);
                }
            }
            DISPATCH();
        }

        // ------------------------------------------
        // Array
        // ------------------------------------------
        TARGET(op_save_array) {

            const U32 varIndex = advanceSlot();
            const U32 dimension = advanceSlot();

            //-------- ... what a mess ;) ...
            if (dimension > 1) {
                Value assignValue = PEEK_STACK(0);
                Value var = Variables.getGlobal(varIndex);
                for (U32 i = 0; i < dimension; i++) {
                    if (!var.isArray()) [[unlikely]] {
                        PrintRuntimeError("Not an Array - Multidimensional Arrays must be initialized! dimension: ", std::to_string(i));
                        DISPATCH();
                    }

                    if (var.getFastLong() >= Variables.mArrays.size()) [[unlikely]] {
                        PrintRuntimeError("Array Reference out of bounds!");
                        DISPATCH();
                    }
                    U32 stackOffset = 1 + (dimension - 1 - i);
                    const Value arrayIndexValue = PEEK_STACK(stackOffset);

                    if (!arrayIndexValue.isLong() && !arrayIndexValue.isDouble()) [[unlikely]] {
                        PrintRuntimeError("Array index must be a number: ", arrayIndexValue.toString());
                        DISPATCH();
                    }

                    const S64 idx = arrayIndexValue.getLong();
                    if (i == dimension - 1) {
                        Variables.saveArray(var, idx, assignValue);
                        DROP_STACK(dimension + 1);
                        DISPATCH();
                    }
                    const ValueVector& curArr = Variables.getArrayByMasterIndex(var.getFastLong());
                    if (idx < 0 || idx >= static_cast<S64>(curArr.size())) [[unlikely]] {
                        PrintRuntimeError("Array Index out of bounds: ", std::to_string(idx));
                        DISPATCH();
                    }

                    var = curArr[idx];
                }

                DISPATCH();
            }

            const Value assignValue = POP_STACK();
            const Value arrayIndexValue = POP_STACK();
            if (!arrayIndexValue.isLong() && !arrayIndexValue.isDouble()) [[unlikely]]{
                PrintRuntimeError("Array index must be an number: ", arrayIndexValue.toString());
                DISPATCH();
            }

            Variables.saveArray(varIndex,arrayIndexValue.getUInt(), assignValue);
            DISPATCH();
        }
        // --------------------------------------------------
        TARGET(op_load_array) {
            const U32 varIndex = advanceSlot();
            const U32 dimension = (U32)advanceSlot();

            if (dimension > 1) {
                Value var = Variables.getGlobal(varIndex);
                for (U32 i = 0; i < dimension; i++) {
                    if (!var.isArray()) [[unlikely]] {
                        PrintRuntimeError("Not an Array!");
                        PUSH_STACK(Value());
                        DISPATCH();
                    }

                    if (var.getFastLong() >= Variables.mArrays.size()) [[unlikely]] {
                        PrintRuntimeError("Array Reference out of bounds!");
                        PUSH_STACK(Value());
                        DISPATCH();
                    }

                    const U32 stackOffset = dimension - 1 - i;
                    const Value arrayIndexValue = PEEK_STACK(stackOffset);

                    if (!arrayIndexValue.isLong() && !arrayIndexValue.isDouble()) [[unlikely]] {
                        PrintRuntimeError("Array index must be a number: ", arrayIndexValue.toString());
                        DISPATCH();
                    }

                    const S64 idx = arrayIndexValue.getLong();
                    const ValueVector& curArr = Variables.getArrayByMasterIndex(var.getFastLong());

                    if (idx < 0 || idx >= static_cast<S64>(curArr.size())) [[unlikely]] {
                        PrintRuntimeError("Array Index out of bounds: ", std::to_string(idx));
                        PUSH_STACK(Value());
                        DISPATCH();
                    }

                    var = curArr[idx];
                }

                DROP_STACK(dimension);
                PUSH_STACK(var);
                DISPATCH();
            }

            const Value arrayIndexValue = POP_STACK();
            if (!arrayIndexValue.isLong() && !arrayIndexValue.isDouble()) [[unlikely]]{
                PrintRuntimeError("Array index must be an number: ", arrayIndexValue.toString());
                DISPATCH();
            }
            PUSH_STACK(Variables.getArray(varIndex,arrayIndexValue.getUInt()));
            DISPATCH();
        }

        TARGET(op_clear_temp_arrays){
            Variables.ArrayFreeTemp();
            DISPATCH();
        }

        TARGET(op_constuct_array) {
            const U32 count = advanceSlot();
            const U32 assignTemp = advanceSlot();

            {
                ValueVector arr(count);
                for (S32 i = 0; i < (S32)count; i++) {
                    arr[count - 1 - i] = POP_STACK();
                }
                PUSH_STACK(Variables.createArray(arr, assignTemp));

            }
            DISPATCH();
        }

        // ------------------------------------------
        // Literal
        // ------------------------------------------
        TARGET(op_literal) {
            PUSH_STACK(Variables.getLiteral(advanceSlot()));
            DISPATCH();
        }
        // ------------------------------------------
        // Basic Math
        // ------------------------------------------
        TARGET(op_add) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            doMath<MathOp::Add>(a,a,b);
            DISPATCH();
        }

        TARGET(op_assign_add) {
            const U32 varIndex = advanceSlot();
            const Value b = POP_STACK();
            Value& var = Variables.getGlobalRef(varIndex);
            doMath<MathOp::Add>(var,var,b);
            DISPATCH();
        }
        TARGET(op_assign_sub) {
            const U32 varIndex = advanceSlot();
            const Value b = POP_STACK();
            Value& var = Variables.getGlobalRef(varIndex);
            doMath<MathOp::Sub>(var,var,b);
            DISPATCH();
        }
        TARGET(op_assign_mul) {
            const U32 varIndex = advanceSlot();
            const Value b = POP_STACK();
            Value& var = Variables.getGlobalRef(varIndex);
            doMath<MathOp::Mul>(var,var,b);
            DISPATCH();
        }
        TARGET(op_assign_div) {
            const U32 varIndex = advanceSlot();
            const Value b = POP_STACK();
            Value& var = Variables.getGlobalRef(varIndex);
            doMath<MathOp::Div>(var,var,b);
            DISPATCH();
        }

        TARGET(op_inc) {
            const U32 varIndex = advanceSlot();
            Value& dstValue = Variables.getGlobalRef(varIndex);

            if (dstValue.isDouble()) [[likely]]
                dstValue = Value(dstValue.getDouble() + 1.0);
            else
                dstValue = Value(dstValue.getLong() + 1);

            DISPATCH();
        }

        TARGET(op_dec) {
            const U32 varIndex = advanceSlot();
            Value& dstValue = Variables.getGlobalRef(varIndex);
            if (dstValue.isDouble()) [[likely]]
                dstValue = Value(dstValue.getDouble() - 1.0);
            else
                dstValue = Value(dstValue.getLong() - 1);

            DISPATCH();
        }

        TARGET(op_sub) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            doMath<MathOp::Sub>(a,a,b);
            DISPATCH();
        }

        TARGET(op_mul) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            doMath<MathOp::Mul>(a,a,b);
            DISPATCH();
        }

        TARGET(op_div) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            doMath<MathOp::Div>(a,a,b);
            DISPATCH();
        }

        TARGET(op_modulo) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            S64 right = b.getLong();
            if (right == 0.0) [[unlikely]]  {
                a = Value(0.0);
                DISPATCH();
            }
            a = Value(a.getLong() % right);
            DISPATCH();
        }
        // ------------------------------------------
        // Bit's
        // ------------------------------------------
        TARGET(op_bit_or) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getUInt() | b.getUInt());
            DISPATCH();
        }
        TARGET(op_bit_xor) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getUInt() ^ b.getUInt());
            DISPATCH();
        }
        TARGET(op_bit_and) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getUInt() & b.getUInt());
            DISPATCH();
        }
        TARGET(op_bit_shl) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getUInt() << b.getUInt());
            DISPATCH();
        }
        TARGET(op_bit_shr) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getUInt() >> b.getUInt());
            DISPATCH();
        }
        // ------------------------------------------
        // And/OR
        // ------------------------------------------
        TARGET(op_or) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getBool() || b.getBool());
            DISPATCH();
        }
        TARGET(op_and) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getBool() && b.getBool());
            DISPATCH();
        }
        // ------------------------------------------
        // Comparison
        // ------------------------------------------
        TARGET(op_greater) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getDouble() > b.getDouble());
            DISPATCH();
        }
        TARGET(op_lower) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getDouble() < b.getDouble());
            DISPATCH();
        }
        TARGET(op_equal) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            if (a.isString() && b.isString()) [[unlikely]] {
                a = Value(a.getString() == b.getString());
                DISPATCH();
            }
            a = Value(a.getDouble() == b.getDouble());
            DISPATCH();
        }
        TARGET(op_not_equal) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);

            if (a.isString() && b.isString()) [[unlikely]] {
                a = Value(a.getString() != b.getString());
                DISPATCH();
            }
            a = Value(a.getDouble() != b.getDouble());
            DISPATCH();
        }
        TARGET(op_lower_equal) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getDouble() <= b.getDouble());
            DISPATCH();
        }
        TARGET(op_greater_equal) {
            const Value b = POP_STACK();
            Value& a = PEEK_STACK(0);
            a = Value(a.getDouble() >= b.getDouble());
            DISPATCH();
        }
        // ------------------------------------------
        // JUMP
        // ------------------------------------------
        TARGET(op_jump) {
            const U32 target = advanceSlot();
            pc = target;
            DISPATCH();
        }

        TARGET(op_jump_if_true) {
            const Value a = POP_STACK();
            const U32 target = advanceSlot();
            if (a.getBool()) {
                pc = target;
            }
            DISPATCH();
        }
        TARGET(op_jump_if_false) {
            const Value a = POP_STACK();
            const U32 target = advanceSlot();
            if (!a.getBool()) {
                pc = target;
            }
            DISPATCH();
        }

        TARGET(op_jump_if_true_no_pop) {
            const Value a = PEEK_STACK(0);
            const U32 target = advanceSlot();
            if (a.getBool()) {
                pc = target;
            }
            DISPATCH();
        }
        TARGET(op_jump_if_false_no_pop) {
            const Value a = PEEK_STACK(0);
            const U32 target = advanceSlot();
            if (!a.getBool()) {
                pc = target;
            }
            DISPATCH();
        }
        // ------------------------------------------
        // C-Function call
        // ------------------------------------------
        // --- c func without push - no return value
        TARGET(op_cfunc_void) {
            // args count
            const U32 symid =  advanceSlot();
            const U32 numArgs = advanceSlot();

            const FunctionMap::CallBack* cb = FunctionMap::GetCFunction(symid);
            if (!cb) [[unlikely]]{
                for (U32 i = 0; i < numArgs; ++i) {
                    (void)POP_STACK();
                }
                // // PUSH_STACK(Value(0));
                DISPATCH();
            }

            // Tools::printf("CALL FUNC: %s [args:%f]\n", SymbolTable::getName(symid).c_str(), numArgs);

            if (numArgs <= 12) {
                Value evaluatedArgsStack[12];

                for (S64 i = numArgs ; i > 0  ; i--) {
                    evaluatedArgsStack[i - 1] = POP_STACK();
                }
                Value returnValue = Value(0);
                bool success = (*cb)(*this, ValueSpan(evaluatedArgsStack, numArgs), returnValue);

                if (!success) [[unlikely]] {
                    Tools::errorf("Runtime Error in function: %s\n", SymbolTable::getName(symid).c_str());
                }
                // // PUSH_STACK(returnValue);

                DISPATCH();
            } else {
                // --- more than 12 parameters fallback ---
                bool success = false;
                Value returnValue = Value(0);
                {

                    ValueVector evaluatedArgs;
                    evaluatedArgs.clear();
                    evaluatedArgs.resize(numArgs);
                    for (S64 i = numArgs ; i > 0  ; i--) {
                        evaluatedArgs[i - 1] = POP_STACK();
                    }
                    success = (*cb)(*this, evaluatedArgs, returnValue);
                }


                if (!success) [[unlikely]] {
                    Tools::errorf("Runtime Error in function: %s\n", SymbolTable::getName(symid).c_str());
                }
                // // PUSH_STACK(returnValue);
                DISPATCH();
            }
            DISPATCH();
        }

        // ----- c_func with return value:
        TARGET(op_cfunc) {
            // args count
            const U32 symid =  advanceSlot();
            const U32 numArgs = advanceSlot();

            const FunctionMap::CallBack* cb = FunctionMap::GetCFunction(symid);
            if (!cb) [[unlikely]]{
                for (U32 i = 0; i < numArgs; ++i) {
                    (void)POP_STACK();
                }
                PUSH_STACK(Value(0));
                DISPATCH();
            }

            // Tools::printf("CALL FUNC: %s [args:%f]\n", SymbolTable::getName(symid).c_str(), numArgs);

            if (numArgs <= 12) {
                Value evaluatedArgsStack[12];

                for (S64 i = numArgs ; i > 0  ; i--) {
                    evaluatedArgsStack[i - 1] = POP_STACK();
                }
                Value returnValue = Value(0);
                bool success = (*cb)(*this, ValueSpan(evaluatedArgsStack, numArgs), returnValue);

                if (!success) [[unlikely]] {
                    Tools::errorf("Runtime Error in function: %s\n", SymbolTable::getName(symid).c_str());
                }
                PUSH_STACK(returnValue);

                DISPATCH();
            } else {
                // --- more than 12 parameters fallback ---
                bool success = false;
                Value returnValue = Value(0);
                {

                    ValueVector evaluatedArgs;
                    evaluatedArgs.clear();
                    evaluatedArgs.resize(numArgs);
                    for (S64 i = numArgs ; i > 0  ; i--) {
                        evaluatedArgs[i - 1] = POP_STACK();
                    }
                    success = (*cb)(*this, evaluatedArgs, returnValue);
                }


                if (!success) [[unlikely]] {
                    Tools::errorf("Runtime Error in function: %s\n", SymbolTable::getName(symid).c_str());
                }
                PUSH_STACK(returnValue);
                DISPATCH();
            }
            DISPATCH();
        }


        // ------------------------------------------
        // Object Fields
        // ------------------------------------------
        TARGET(op_load_field) {
            const U32 varIndex = advanceSlot();

            U32& fieldSlot = advanceSlotRef();
            const U32 fieldSymId = fieldSlot;

            Value result = Value();

            const Value& var = Variables.getGlobal(varIndex);

            Marshall::IStructTranslator* tl = Marshall::getStructTranslator(var);
            if (!tl) [[unlikely]] {
                PrintRuntimeError("Failed to get Translator for variable");
                PUSH_STACK(result);
                DISPATCH();
            }


            size_t registerIndex;
            // inline cache :D per bit 31
            if (fieldSymId & 0x80000000) {
                registerIndex = fieldSymId & 0x7FFFFFFF;
            } else {
                if (!tl->getFieldRegister(fieldSymId, registerIndex)) [[unlikely]] {
                    PrintRuntimeError("Failed to set field - unknown fieldname");
                    DISPATCH();
                }
                fieldSlot = registerIndex | 0x80000000;
            }
            tl->loadValueByRegister(var,registerIndex,result);
            PUSH_STACK(result);
            DISPATCH();
        }

        // --- save field ----
        TARGET(op_save_field) {
            const U32 varIndex = advanceSlot();

            U32& fieldSlot = advanceSlotRef();
            const U32 fieldSymId = fieldSlot;

            const Value& src = POP_STACK();
            const Value& var = Variables.getGlobal(varIndex);

            Marshall::IStructTranslator* tl = Marshall::getStructTranslator(var);
            if (!tl) [[unlikely]] {
                PrintRuntimeError("Failed to get Translator for variable");
                DISPATCH();
            }

            size_t registerIndex;

            if (fieldSymId & 0x80000000) {
                registerIndex = fieldSymId & 0x7FFFFFFF;
            } else {
                if (!tl->getFieldRegister(fieldSymId, registerIndex)) [[unlikely]] {
                    PrintRuntimeError("Failed to set field - unknown fieldname");
                    DISPATCH();
                }
                fieldSlot = registerIndex | 0x80000000;
            }
            tl->saveValueByRegister(var, registerIndex, src);

            DISPATCH();
        }

        // ------------------------------------------
        // forRange
        // ------------------------------------------
        TARGET(op_for_range_start) {
           const  U32 varIndex    = tape[pc];
           const  U32 exitTarget  = tape[pc+1];

            // -- cast limit to long --
            Value& limitValue = PEEK_STACK(0);
            if (!limitValue.isLong()) limitValue = Value(limitValue.getLong());
            // --- check it's > 0 else exit ---
            if (limitValue.l <= 0) {
                POP_STACK();
                pc = exitTarget;
                DISPATCH();
            }
            // --- we move the tape over varIndex and bodyStartTarget
            pc  += 2;
            // --- set iter variable to 0 and push copy to stack ---
            Value& iterVar = Variables.getGlobalRef(static_cast<size_t>(varIndex));
            iterVar = Value(0);
            PUSH_STACK(iterVar);

            DISPATCH();
        }
        // -----
        TARGET(op_for_range_jump) {
            const U32 varIndex        = tape[pc];
            const U32 bodyStartTarget = tape[pc+1];

            Value& iter  = PEEK_STACK(0);
            Value& limit = PEEK_STACK(1);
            iter.l++;

            if ( iter.l >= limit.l ) [[unlikely]] {
                pc  += 2; // move the tape over varIndex and bodyStartTarget
                DROP_STACK(2); //STK -= 2; // 2 times pop stack
                DISPATCH();
            }
            Value& globVar = Variables.getGlobalRef(static_cast<size_t>(varIndex)) ;
            globVar.type = ValueType::Long;
            globVar.l = iter.l;
            pc = bodyStartTarget;

            DISPATCH();
        }
        // ------------------------------------------
        // Script function def
        // ------------------------------------------
        TARGET(op_func_def) {
            const U32 startPosition =  advanceSlot();
            Variables.mFunctions.push_back(startPosition);
            Value subValue = Value((S64)(Variables.mFunctions.size() - 1));
            subValue.type = ValueType::Function;
            PUSH_STACK(subValue);
            DISPATCH();
        }
        // ------------------------------------------
        // UnAry
        // ------------------------------------------
        TARGET(op_unary) {
            const TokenType type = static_cast<TokenType>(advanceSlot());
            Value& val = PEEK_STACK(0);
            if (type == TokenType::Minus) {
                if (val.isDouble()) {val.d *= -1.0; DISPATCH();}
                if (val.isLong())   {val.l *= -1; DISPATCH();}
                val = ValueNaN; DISPATCH();
            }
            else if (type == TokenType::Not) {
                val = !val.getBool();
                DISPATCH();
            }
            else if (type == TokenType::Tilde) {
                if (val.isLong())   {val.l = ~val.l; DISPATCH();}
                if (val.isDouble()) {val.d *= ~val.getLong(); DISPATCH();}
                val = ValueNaN; DISPATCH();
            }
            // should be never reached!
            val = ValueNaN;
            DISPATCH();
        }
        // ------------------------------------------
        // Return
        // ------------------------------------------
        TARGET(op_return) {
            if (Variables.mFuncParameterStack.size() > 1)
                Variables.mFuncParameterStack.pop_back();

            if (Variables.mReturnStack.size() == 0) {
                pc = tape.size() - 1;
                if (STACK_COUNT() > 0) {
                    return PEEK_STACK(0);
                }
                return Value(0);
            }
            pc = Variables.mReturnStack.back();
            Variables.mReturnStack.pop_back();

            if (STACK_COUNT() == 0) {
                PUSH_STACK(Value(0));
            }


            DISPATCH();
        }
        // ------------------------------------------
        TARGET(op_invalid) {
            return Value(0);
        }
        // ------------------------------------------
    #if !defined(COMPUTED_GOTO) || (!defined(__GNUC__) && !defined(__clang__))
        default:
            Tools::errorf("INVALID OPCODE! %u", current_op);
            return Value(0);;
    } // switch
    #endif

    #undef TARGET
    #undef DISPATCH
    #undef DISPATCH_OPCODE
    } //run

    // =========================================================================
    // Bytecode Dump
    // =========================================================================

    size_t disassembleInstruction(const U32* code, size_t offset, const S32 stk, const size_t callstk, size_t localsSize) {
        const uint32_t opcode = code[offset];
        char buffer[512] = {};
        size_t pos = 0;
        auto append = [&](const char* fmt, auto... args) {
            if (pos < sizeof(buffer)) {
                int written = snprintf(buffer + pos, sizeof(buffer) - pos, fmt, args...);
                if (written > 0) {
                    pos += static_cast<size_t>(written);
                }
            }
        };
        append("%04zu: [%02u]", offset, opcode);

        if (opcode < op_invalid) {
            append("%-20s", OpCodeInfos[opcode].name);
            U32 count = OpCodeInfos[opcode].emittedCount;
            if (count > 0) {
                append(" %s", "[ ");
                for (U32 i = 1; i <= count; i++) {
                    if (i > 1) append("%s",", ");
                    append("%u",code[offset + i]);
                }
                append(" %s", "]");
            } else {
                append(" %s", "[ - ]");

            }
            offset += 1 + count;
            // append(" (%s)", OpCodeInfos[opcode].comment);
        } else {
            append("-------- UNKNOWN_OPCODE [%u] -------", opcode);
            offset++;
        }

        if (stk >= 0) {
            append(", _STK[%d], CF:%zu (%zu)", stk, callstk, localsSize);
        }

        Tools::printf("%s\n", buffer);

        return offset;
    }

    void disassembleCode(const U32* code, size_t codeSize) {
        Tools::printf("===== TAPE DUMP =====\n");
        size_t offset = 0;
        while (offset < codeSize) {
            offset = disassembleInstruction(code, offset);
        }
        Tools::printf("=====================\n");
    }

    void VM::dumpTape(size_t start, size_t end) {
        const size_t tapeSize = tape.size();
        if (start >= tapeSize || end <= start) {
            Tools::errorf("TAPE DUMP: out of bounds: %u - %u :: %u", (U32)start, (U32)end, (U32)tapeSize);
            return;
        }
        if (end > tapeSize) {
            end = tapeSize;
        }
        const U32* code = tape.data() + start;
        const size_t codeSize = end - start;
        disassembleCode(code, codeSize);
    }

} //namespace

