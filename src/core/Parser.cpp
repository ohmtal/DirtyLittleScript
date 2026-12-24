//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// Parser: Pratt (top-down operator precedence parser /Precedence Climbing Parser)
//-----------------------------------------------------------------------------

#ifndef IMPLEMENT_DLS
#include "Parser.h"
#endif

namespace DLS{

#define PRECEDENCE_ASSIGN   2
#define PRECEDENCE_UNARY   85

// -------------------------------------------------------------------------
void Parser::PrintParseError(const std::string& message
, const std::string& p1 ,const std::string& p2 ,const std::string& p3 ) {
    Tools::errorf("[Parser-ERROR LINE:%d]: %s %s %s %s\n",lineNumber, message.c_str(),p1.c_str(),p2.c_str(),p3.c_str());
}
void Parser::PrintParseInfo(const std::string& message
, const std::string& p1 ,const std::string& p2 ,const std::string& p3 ) {
    Tools::infof("[Parser-INFO LINE:%d]: %s %s %s %s\n",lineNumber, message.c_str(),p1.c_str(),p2.c_str(),p3.c_str());
}
// -------------------------------------------------------------------------
// bool Parser::checkCommaContinue() {
//     if (peek().mType == TokenType::Comma) {
//         advance();
//         return true;
//     }
//     return false;
// }
bool Parser::checkSpacelessParenStart() {
    if (peek().mType == TokenType::LParen && !peek().mLeadingSpace) {
        advance();
        return true;
    }
    return false;
}
bool Parser::checkSpacelessParenEndError(const bool hadStart)  {
    if (hadStart) {
        if (peek().mType == TokenType::RParen) {
            advance();
            return false;
        } else {
            return true;
        }
    }
    return false;
}
// -------------------------------------------------------------------------
int Parser::getPrecedence(TokenType type){
    if (isInlineMathType(type)) return 100;

    if (type == TokenType::Minus
        || type == TokenType::Not
        || type == TokenType::Tilde) return PRECEDENCE_UNARY;


    if (type == TokenType::Mul || type == TokenType::Div ||
        type == TokenType::Modulo ) return 90;
    // if (type == TokenType::Plus || type == TokenType::Minus) return 80;
    if (type == TokenType::Plus ) return 80;
    if (type == TokenType::SHL || type == TokenType::SHR) return 70;

    if (type == TokenType::Less || type == TokenType::Greater ||
        type == TokenType::LowerEqual || type == TokenType::GreaterEqual) return 60;

    if (type == TokenType::Equal || type == TokenType::NotEqual) return 50;

    if (type == TokenType::BitAnd) return 40;
    if (type == TokenType::BitXOr) return 30;
    if (type == TokenType::BitOr)  return 20;

    if (type == TokenType::And || type == TokenType::Or) return 10;

    if (type == TokenType::Question) return 5;

    if (type == TokenType::Assign) return PRECEDENCE_ASSIGN;
     if (isMathAssignOperatorType(type)) return PRECEDENCE_ASSIGN;
    return -1;
}
// -------------------------------------------------------------------------
// parsePrimary
// -------------------------------------------------------------------------
bool Parser::parsePrimary() {
    // Token t = peek();
    TokenType curType = peek().mType;


    switch (curType) {
        // ~~~~ LocalStackId ~~~~
        case TokenType::LocalStackId:
            if (!parseLocalStackId()) return false;
        break;
        // ~~~~ LocalStackVar ~~~~
        case TokenType::LocalStackVar:
            if (!parseLocalStackVar()) return false;
            break;
        // ~~~~ Number ~~~~
        case TokenType::NumberLiteral: {
            if (!parseNumberLiteral()) return false;
        }
        break;
        // ~~~~ String ~~~~
        case TokenType::StringLiteral: {
            if (!parseStringLiteral()) return false;
        }
        break;
        // ~~~~ Unary ~~~~
        case TokenType::Not:
        case TokenType::Tilde:
        case TokenType::Minus: {
            advance(); // eat '-'

            if (!parseMath(PRECEDENCE_UNARY)) {
                PrintParseError("Failed to parse Unary expression.");
                return false;
            }
            vm->emitCode(op_unary);
            vm->emitTapeChunk((U32)curType);;
            break;
        }
        // ~~~~ LParen/RParen () ~~~~
        case TokenType::LParen: {
            if (!parseParen()) return false;
        }
        break;
        // ~~~~ Identifier ~~~~
        case TokenType::Identifier: {
            if (!parseIdentifier()) return false;
        }
        break;
        // ~~~~ Const ~~~~
        case TokenType::Const: if (!parseConst()) return false; break;
        // ~~~~ Include ~~~~
        case TokenType::Include: if (!parseInclude()) return false; break;
        // ~~~~ Functions ~~~~
        case TokenType::Fn: if (!parseFn()) return false; break;

        // ~~~~ Curly Array constructor ~~~~
        case TokenType::LCurly: if (!parseCurly()) return false; break;

        // ~~~~ LineBreak ~~~~
        case TokenType::EOLToken:
            lineNumber++;
        case TokenType::Semicolon: {
            advance();
            break;
        }
        // ~~~~ Others ~~~~
        default:
            PrintParseError("parsePrimary :: Unhandled Token:", tokenTypeToString(curType));
            return false;
            break;
    } //switch

    return true;
}

// -------------------------------------------------------------------------
// Tenary
// -------------------------------------------------------------------------
bool Parser::parseTernary() {

    // condition should be on the stack.
    U32 rollbackAdress = vm->tell();

    // jump if false
    vm->emitCode(op_jump_if_false);
    U32 false_jump_slot = vm->tell();
    vm->emitJumpOffset(0);

    // get true branch
    if (!parseMath(PRECEDENCE_ASSIGN)) {
        PrintParseError("Ternary failed to parse true branch.");
        vm->rewindTape(rollbackAdress);
        return false;
    }
    // after branch jump to end
    vm->emitCode(op_jump);
    U32 true_jump_slot = vm->tell(); //end jump
    vm->emitJumpOffset(0);

    if (peek().mType != TokenType::Colon) {
        PrintParseError("Ternary missing Colon after true branch.");
        vm->rewindTape(rollbackAdress);
        return false;
    }
    advance(); // :

    // false branch start here so patch false
    vm->patchJumpOffset(false_jump_slot, vm->tell());

    // compile false branch
    if (!parseMath(PRECEDENCE_ASSIGN)) {
        vm->rewindTape(rollbackAdress);
        return false;
    }

    // false is finished patch true to next slot
    vm->patchJumpOffset(true_jump_slot, vm->tell());

    // vm->dumpTape(rollbackAdress);

    return true;
}

// -------------------------------------------------------------------------
// Math
// -------------------------------------------------------------------------
bool Parser::parseMath(int minPrecedence) {

    if (peek().mType ==  TokenType::BackSlash) {
        lineNumber++;
        advance();
    }

    if (!parsePrimary()) return false;

    while (isMathType(peek()) || peek().mType == TokenType::BackSlash) {
        Token op = peek();

        if (op.mType ==  TokenType::BackSlash) {
            lineNumber++;
            advance();
            continue;
        }

        int precedence = getPrecedence(op.mType);

        if (precedence < minPrecedence) {
            break;
        }
        advance();

        // this is handled on
        if (isMathAssignOperatorType(op.mType)) {
            PrintParseError("Inline Math need common Variable!");
            return false;
        }


        if (isInlineMathType(op.mType)) {
            // override op_load_global
            if (lastGlobalRegister() < OP_NO_OP) {
                size_t pc = vm->tape.size();
                size_t offset = vm->lastEmittedCode == op_dup ? 1 : 2;
                if (op.mType == TokenType::PlusPlus) {
                    vm->tape[pc - offset] = op_inc;
                    vm->lastEmittedCode = op_inc;
                } else { // must be MinusMinus
                    vm->tape[pc - offset] = op_dec;
                    vm->lastEmittedCode = op_dec;
                }
                // if (requestParam <= 0) vm->emitCode( op_pop_stack );
            } else {
                PrintParseError("Inline Math need common Variable!");
                return false;
            }

            continue;
        }

        if (op.mType == TokenType::Question) {
            if (!parseTernary()) return false;
            continue;
        }

        // ----- we need both ---------
        if (!parseMath(precedence + 1)) return false;
        switch (op.mType) {
            case TokenType::Plus:    vm->emitCode(op_add); break;
            case TokenType::Minus:   vm->emitCode(op_sub); break;
            case TokenType::Mul:     vm->emitCode(op_mul); break;
            case TokenType::Div:     vm->emitCode(op_div); break;
            case TokenType::Modulo:  vm->emitCode(op_modulo); break;
            case TokenType::Greater: vm->emitCode(op_greater); break;
            case TokenType::Less:    vm->emitCode(op_lower); break;
            case TokenType::Equal:   vm->emitCode(op_equal); break;
            case TokenType::NotEqual: vm->emitCode(op_not_equal); break;
            case TokenType::LowerEqual: vm->emitCode(op_lower_equal); break;
            case TokenType::GreaterEqual: vm->emitCode(op_greater_equal); break;
            case TokenType::Or:      vm->emitCode(op_or); break;
            case TokenType::And:     vm->emitCode(op_and); break;
            case TokenType::BitOr:   vm->emitCode(op_bit_or); break;
            case TokenType::BitXOr:  vm->emitCode(op_bit_xor); break;
            case TokenType::BitAnd:  vm->emitCode(op_bit_and); break;
            case TokenType::SHL:     vm->emitCode(op_bit_shl); break;
            case TokenType::SHR:     vm->emitCode(op_bit_shr); break;


            default: break;
        }


    } // while
    return true;
}
// -------------------------------------------------------------------------
// getArg - fetch an Argument used everywhere !
// -------------------------------------------------------------------------
bool Parser::getArg(const std::string& Where, bool optional ) {
    size_t curPos = tell();
    requestParam++;
    if (!parseMath(0)) return false;
    requestParam--;
    // checkCommaContinue();
    if (tell() == curPos) {
        if (!optional) PrintParseError("Value expected at:", Where);
        return false;
    }
    return true;
}
// -------------------------------------------------------------------------
//  emitLiteral optimizer
// -------------------------------------------------------------------------
void Parser::emitLiteral(const Value& value) {
    U32 literalRegister = vm->Variables.saveLiteral(value);


    #ifdef DLS_REGISTER
    //TEST REGISTER
    U32 reg = vm->RegMan.insert(RegisterType::Literal, literalRegister);

    // it's already pushed
    if (reg == UINT32_MAX) {
        #ifdef DLS_DEBUG
        Tools::printf("Literal Register [SKIPPED!] %u\n", literalRegister, reg);
        #endif
       //FIXME ENABLE return WHEN IMPLEMENTED!!:P
        // return;
    }

    #ifdef DLS_DEBUG
    Tools::printf("Literal Register %u => %u\n", literalRegister, reg);
    #endif
    #endif

    if (vm->lastEmittedCode == op_literal || vm->lastEmittedCode == op_dup) {
        if (vm->lastEmittedCode == op_dup) {
            // lets walk up
            U32 last = vm->tell() - 1 ;
            while (vm->tape[last] == op_dup && last > 0) last--;
            if (last > 0 && vm->tape[last - 1 ] == op_literal && vm->tape[last] == literalRegister ) {
                vm->emitCode(op_dup);
                return;
            }
        } else {
            if (vm->tape[vm->tell() - 1 ] == literalRegister) {
                vm->emitCode(op_dup);
                return;
            }
        }
    }

    vm->emitCode(op_literal );
    vm->emitTapeChunk(literalRegister);
}
// -------------------------------------------------------------------------
//  emitLoadGlobal optimizer - NOTE maybe a problem with op_inc/op_dec
// -------------------------------------------------------------------------
U32 Parser::lastGlobalRegister() {

    if (vm->lastEmittedCode == op_load_global || vm->lastEmittedCode == op_dup) {
        if (vm->lastEmittedCode == op_dup) {
            // lets walk up
            U32 last = vm->tell() - 1 ;
            while (vm->tape[last] == op_dup && last > 0) last--;
            if (last > 0 && vm->tape[last - 1 ] == op_literal) {
                return vm->tape[last];
            }
        } else {
            return vm->tape[vm->tell() - 1 ];
        }
    }
    return OP_NO_OP;
}
void Parser::emitLoadGlobal(const U32 registerIndex) {

    #ifdef DLS_REGISTER
    U32 reg = vm->RegMan.insert(RegisterType::Global, registerIndex);
    //TEST REGISTER
    #ifdef DLS_DEBUG
    Tools::printf("Global Register[load] %u => %u\n", registerIndex, reg);
    #endif
    #endif


    if (lastGlobalRegister() == registerIndex) {
        vm->emitCode(op_dup);
        return;
    }
    vm->emitCode(op_load_global );
    vm->emitTapeChunk(registerIndex);
}

bool Parser::emitScriptFunctionCall(const U32 registerIndex) {
    //already done  advance(); // (
    U32 argCount = 0;
    ArrayConstructed = false;
    ArrayAssign = true;
    while (isContinueToken(peek())) {
        if (!getArg( "script function parameters" )) return false;
        argCount++;
    }
    if (peek().mType != TokenType::RParen) {
        PrintParseError("Script function call missing right paren ')'");
        return false;
    }
    advance(); // ')'

    vm->emitCode( op_script_func );
    vm->emitTapeChunk(registerIndex);
    vm->emitTapeChunk((U32)argCount);

    if (ArrayConstructed) vm->emitCode(op_clear_temp_arrays);
    ArrayAssign = false;
    ArrayConstructed = false;

    return true;
}


// -------------------------------------------------------------------------
//  Primary sub: Local Stack Id ($1) like in shell scripts *haha*
//  Read only!
// -------------------------------------------------------------------------
bool Parser::parseLocalStackVar() {
    Token t = advance();
    U8 id = 0;
    auto it = localVarsMap.back().find(t.mValue);
    if (it != localVarsMap.back().end()) {
        id = it->second;
    } else {
        PrintParseError("Unknown local variable:",t.mValue);
        return false;
    }
    vm->emitCode(op_load_local);
    vm->emitTapeChunk((U32)id);
    return true;

}
bool Parser::parseLocalStackId() {
    Token t = advance();
    std::string rawValue = t.mValue;

    char* endptr = nullptr;
    size_t res = std::strtoul(rawValue.c_str(), &endptr, 10); //10 == decimal
    if (rawValue.empty() || *endptr != '\0') {
        return false;
    };
    if (res > DLS_MAX_LOCALS) {
        PrintParseError("DLS_MAX_LOCALS overflow! wanted:",std::to_string(res),"max:", std::to_string( DLS_MAX_LOCALS));
        return false;
    }
    vm->emitCode(op_load_local);
    vm->emitTapeChunk((U32)res);
    return true;
}
// -------------------------------------------------------------------------
//  Primary sub: NumberLiteral
// -------------------------------------------------------------------------
Value getNumberLiteral(const std::string& rawValue) {
    Value evaluatedValue;

    char* endptr = nullptr;
    bool  haveDot = rawValue.find('.') != std::string::npos;
    double resDouble = std::strtod(rawValue.c_str(), &endptr);
    if (rawValue.empty() || *endptr != '\0') {
        evaluatedValue = Value(0);
    } else {
        if (haveDot) evaluatedValue = Value(resDouble);
        else evaluatedValue =  Value((S64)resDouble);
    }
    return evaluatedValue;
}
bool Parser::parseNumberLiteral() {
    Token t = advance();
    Value evaluatedValue = getNumberLiteral(t.mValue);
    emitLiteral(evaluatedValue);
    return true;
}
// -------------------------------------------------------------------------
//  Primary sub: StringLiteral
// -------------------------------------------------------------------------
bool Parser::parseStringLiteral() {
    Token t = advance();
    emitLiteral(Value(t.mValue));
    // vm->emitCode(op_literal );
    // vm->emitTapeChunk(vm->Variables.saveLiteral(Value(t.mValue)));
    return true;
}
// -------------------------------------------------------------------------
//  Primary sub: Paren
// -------------------------------------------------------------------------
bool  Parser::parseParen() {
    advance();

    if (!getArg("inside Paren")) return false;

    if (peek().mType == TokenType::RParen) {
        advance(); //  ')'
    } else {
        PrintParseError("Error: Missing closing bracket");
        return false;
    }

    return true;
}
// -------------------------------------------------------------------------
//  Primary sub: Identifier
// -------------------------------------------------------------------------
bool Parser::parseConst() {
    advance(); //const

    std::string variable = "";
    if (peek().mType != TokenType::Identifier) {
        PrintParseError("const need a variable name");
        return false;
    } else {
        variable = peek().mValue;
        advance();
    }

    // validate is in use:
    U32 symId = SymbolTable::insert(variable);
    if (FunctionMap::IsCFunction(symId)) {
        PrintParseError("function can not be defined as const!");
        return false;
    }
    if (vm->Variables.getGlobalRegister(symId) >= 0) {
        PrintParseError("variable can not be defined as const!");
        return false;
    }


    if (peek().mType != TokenType::Assign) {
        PrintParseError("const missing assign");
        return false;
    } else {
        advance();
    }
    Value evaluatedValue;
    switch (peek().mType) {
        // ~~~~ Number ~~~~
        case TokenType::NumberLiteral: {
            evaluatedValue = getNumberLiteral(peek().mValue);
        }
        break;
        // ~~~~ String ~~~~
        case TokenType::StringLiteral: {
            evaluatedValue = Value(peek().mValue);
        }
        break;
        default:
            PrintParseError("const need a number or string literal");
            return false;
    }
    advance(); //literal
    FunctionMap::RegisterConstants(variable,evaluatedValue);

    return true;
}
// -------------------------------------------------------------------------
//  Primary sub: Include
// -------------------------------------------------------------------------
extern std::string loadScript(const std::string& scriptPath);
extern bool Compile(VM& vm, const std::string& code, bool isInclude);
bool Parser::parseInclude() {
    advance(); // include
    if (peek().mType != TokenType::StringLiteral) {
        PrintParseError("Include need a Filename");
        return false;
    }
    std::string filename = advance().mValue;
    std::string code = loadScript(filename);
    if (code.empty()) {
        PrintParseError("Included File is empty or failed to load.");
        return false;
    }
    return Compile(*vm, code, true);
}
// -------------------------------------------------------------------------
//  Primary sub: Identifier
// -------------------------------------------------------------------------
bool Parser::parseIdentifier() {
    Token t = peek();
    advance(); // eat
    U32 symId = SymbolTable::insert(t.mValue);

    // --- constant
    if (Value* constansPointer = FunctionMap::getConstants(symId);constansPointer) {
        emitLiteral(*constansPointer);
    }
    // --- Function ----
    else if (FunctionMap::IsCFunction(symId)) {
        U32 argCount = 0;
        ArrayConstructed = false;
        ArrayAssign = true;
        bool HadParen = checkSpacelessParenStart();

        while (isContinueToken(peek())) {
            if (!getArg( "c function parameters" )) return false;
            argCount++;
        }
        if (HadParen) {
            if (peek().mType != TokenType::RParen) {
                PrintParseError("Function call missing right paren ')'");
                return false;
            }
            advance(); // ")"
        }
        if (requestParam <= 0) {
            vm->emitCode( op_cfunc_void );
        } else {
            vm->emitCode( op_cfunc );
        }
        vm->emitTapeChunk((U32)symId);
        vm->emitTapeChunk((U32)argCount);

        if (ArrayConstructed) vm->emitCode(op_clear_temp_arrays);
        ArrayAssign = false;
        ArrayConstructed = false;
        // //byebye: if (requestParam <= 0) vm->emitCode( op_pop_stack );
    }
    // --- Array ----
    else if (peek().mType == TokenType::LSquare) {
        U32 dimension = 0;
        do {
            advance(); //eat LSquare

            if (!getArg("Square Paren")) return false;

            if (peek().mType != TokenType::RSquare) {
                PrintParseError("right square paren missing");
                return false;
            }
            advance(); //RSquare
            dimension++;
        } while (peek().mType == TokenType::LSquare);


        if (peek().mType == TokenType::Assign) {
            advance(); //Assign
            if (!getArg("array assign")) return false;
            S64 varidx = vm->Variables.getGlobalRegister(symId);
            if (varidx < 0) {
                varidx = vm->Variables.reserveGlobal(symId);
            }



            #ifdef DLS_REGISTER
            U32 reg = vm->RegMan.insert(RegisterType::Array, varidx); // FIXME varidx is not enough
            //TEST REGISTER
            #ifdef DLS_DEBUG
            Tools::printf("Array Register[save] *FIXME* %u => %u\n", varidx, reg);
            #endif
            #endif


            vm->emitCode(op_save_array);
            vm->emitTapeChunk((U32)varidx);
            vm->emitTapeChunk((U32)dimension);
        }  else if (S64 varidx = vm->Variables.getGlobalRegister(symId); varidx >= 0)  {

            #ifdef DLS_REGISTER
            U32 reg = vm->RegMan.insert(RegisterType::Array, varidx); // FIXME varidx is not enough
            //TEST REGISTER
            #ifdef DLS_DEBUG
            Tools::printf("Array Register[load] *FIXME* %u => %u\n", varidx, reg);
            #endif
            #endif


            vm->emitCode(op_load_array);
            vm->emitTapeChunk((U32)varidx);
            vm->emitTapeChunk((U32)dimension);

        } else {
            PrintParseError("Unknown Variable", t.mValue);
            return false;
        }
    }
    // --- Struct Field
    else if (peek().mType == TokenType::Dot) {
        advance(); //eat dot
        if (peek().mType != TokenType::Identifier) {
            PrintParseError("Dot need a fieldname");
            return false;
        }
        U32 fieldSymId = SymbolTable::insert( peek().mValue );
        advance();
        if (peek().mType == TokenType::Assign) {
            advance(); //Assign
            if (!getArg("object field assign")) return false;
            S64 varidx = vm->Variables.getGlobalRegister(symId);
            if (varidx < 0) {
                varidx = vm->Variables.reserveGlobal(symId);
            }

            #ifdef DLS_REGISTER
            U32 reg = vm->RegMan.insert(RegisterType::Field, varidx, fieldSymId);
            //TEST REGISTER
            #ifdef DLS_DEBUG
            Tools::printf("Field[save] %u.%u => %u\n", varidx,fieldSymId, reg);
            #endif
            #endif

            vm->emitCode(op_save_field);
            vm->emitTapeChunk((U32)varidx);
            vm->emitTapeChunk(fieldSymId);



        } else if (S64 varidx = vm->Variables.getGlobalRegister(symId); varidx >= 0)  {

            #ifdef DLS_REGISTER
            U32 reg = vm->RegMan.insert(RegisterType::Field, varidx, fieldSymId);
            //TEST REGISTER
            #ifdef DLS_DEBUG
            Tools::printf("Field[load] %u.%u => %u\n", varidx,fieldSymId, reg);
            #endif
            #endif

            vm->emitCode(op_load_field);
            vm->emitTapeChunk((U32)varidx);
            vm->emitTapeChunk(fieldSymId);

        } else {
            PrintParseError("Unknown Variable");
            return false;
        }

    }
    // --- default variable : assign
    else if (peek().mType == TokenType::Assign) {
        advance(); // eat Assign
        if (!getArg("Assign")) return false;
        size_t varidx = vm->Variables.reserveGlobal(symId);

        #ifdef DLS_REGISTER
        U32 reg = vm->RegMan.insert(RegisterType::Global, varidx);
        //TEST REGISTER
        #ifdef DLS_DEBUG
        Tools::printf("Global Register[save] %u => %u\n", varidx, reg);
        #endif
        #endif


        vm->emitCode(op_save_global);
        vm->emitTapeChunk(varidx);
    }
    // --- default variable :  math assign
    else if (isMathAssignOperatorType(peek().mType)) {
        TokenType op = advance().mType; // eat Assign
        if (!getArg("Operator Assign")) return false;
        size_t varidx = vm->Variables.reserveGlobal(symId);
        switch(op) {
            case TokenType::AssignPlus:  vm->emitCode(op_assign_add);  break;
            case TokenType::AssignMinus: vm->emitCode(op_assign_sub);  break;
            case TokenType::AssignMul:   vm->emitCode(op_assign_mul);  break;
            case TokenType::AssignDiv:   vm->emitCode(op_assign_div);  break;
            default: return false;
        }
        vm->emitTapeChunk(varidx);
    }
    // --- default variable
    else if (S64 varidx = vm->Variables.getGlobalRegister(symId); varidx >= 0)  {
        if (checkSpacelessParenStart()){
            if (!emitScriptFunctionCall((U32)varidx)) return false;
        } else {
            emitLoadGlobal((U32)varidx);
        }
    }


    // --- ERROR :: invalid Identifier
    else {
        PrintParseError("Invalid Identifier:", t.mValue);
        return false;
    }
    // -- not reached but looks better ;)
    return true;
}

// -------------------------------------------------------------------------
//  Primary sub: fn / function
// -------------------------------------------------------------------------
bool Parser::parseFn() {
    advance(); //advanceFN

    size_t rewind_POS = vm->tell();
    U32 savLineNumer = lineNumber;

    localVarsMap.push_back({});
    if (peek().mType == TokenType::LParen) {
        advance();
        U8 i = 0;
        while (peek().mType != TokenType::RParen && peek().mType !=TokenType::EOFToken  ) {
            if (peek().mType==TokenType::LocalStackVar ) {
                if (i > DLS_MAX_LOCALS) {
                    PrintParseError("DLS_MAX_LOCALS overflow! wanted:",std::to_string(i),"max:", std::to_string( DLS_MAX_LOCALS));
                    return false;
                }
                localVarsMap.back()[peek().mValue] = i;
                advance();
                // if (checkCommaContinue()) continue;
                i++;
            } else {
                PrintParseError("Local variable Identifier expected.");
                return false;
            }
        }
        if (peek().mType != TokenType::RParen) {
            PrintParseError("Right Paren expected.");
            return false;
        }
        advance();
    }

    // tape should jump over this function when playing
    vm->emitCode(op_func_def);
    size_t func_start_slot = vm->tell();
    vm->emitJumpOffset(0); // start placeholder

    vm->emitCode(op_jump);
    size_t jump_over_slot = vm->tell();
    vm->emitJumpOffset(0); // false placeholder

    vm->patchJumpOffset(func_start_slot, vm->tell());

    // main loop:

    // dont want to push it into sub
    S64 saveReq = requestParam;
    requestParam  = 0;
    while (peek().mType != TokenType::EOFToken &&
        peek().mType != TokenType::End)
    {
        if (!parseStatements()) {
            vm->rewindTape(rewind_POS);
            PrintParseError("Function statments failed - maybe missing end started at line:", std::to_string(savLineNumer) );
            return false;
        }
    }
    localVarsMap.pop_back();

    requestParam = saveReq; // normalize again
    if (peek().mType != TokenType::End) {
        PrintParseError("Function missing end! started at line:", std::to_string(savLineNumer) );
        vm->rewindTape(rewind_POS);
        return false;
    }
    advance(); //end


    vm->emitCode(op_return);
    vm->patchJumpOffset(jump_over_slot,vm->tell());

    // we supply function id
    if (requestParam <= 0) vm->emitCode( op_pop_stack );
    return true;
}
// -------------------------------------------------------------------------
// Primary sub: curly array constructor
// -------------------------------------------------------------------------
bool Parser::parseCurly() {
    advance();

    size_t count = 0;
    while (peek().mType != TokenType::EOFToken &&
        peek().mType != TokenType::RCurly)
    {
        if (!getArg("Curly Array constuctor")) return false;
        count++;
    }

    if (peek().mType != TokenType::RCurly) {
        PrintParseError("While right curly paren");
        return false;
    }
    advance(); //RCurly

    vm->emitCode(op_constuct_array);
    vm->emitTapeChunk(count);
    vm->emitTapeChunk(ArrayAssign);
    ArrayConstructed = true;
    return true;
}


// -------------------------------------------------------------------------
//  Statements sub: While
// -------------------------------------------------------------------------
bool Parser::parseWhile() {
    advance();
    size_t loop_start_slot = vm->tell();
    if (!getArg("While")) return false;
    U32 savLineNumer = lineNumber;
    size_t rewind_POS = vm->tell();

    vm->emitCode(op_jump_if_false);
    size_t false_jump_slot = vm->tell();
    vm->emitJumpOffset(0); // false placeholder


    // break continue
    LoopContext context;
    // context.continue_target = loop_start_slot;
    vm->mLoopStack.push_back(context);


    // main loop:
    while (peek().mType != TokenType::EOFToken &&
        peek().mType != TokenType::End)
    {
        if (!parseStatements()) {
            vm->rewindTape(rewind_POS);
            PrintParseError("While statments failed - maybe missing end.started at line:", std::to_string(savLineNumer) );
            return false;
        }
    }
    if (peek().mType != TokenType::End) {
        vm->rewindTape(rewind_POS);
        PrintParseError("While missing end! started at line:", std::to_string(savLineNumer)  );
        return false;
    }
    advance(); //end

    vm->emitCode(op_jump);
    vm->emitJumpOffset(loop_start_slot);
    vm->patchJumpOffset(false_jump_slot,vm->tell());


    size_t loop_end_slot = vm->tell();

    // handle breaks and Continue
    for (size_t break_slot : vm->mLoopStack.back().break_slots) {
        vm->patchJumpOffset(break_slot, loop_end_slot);
    }

    for (size_t cont_slot : vm->mLoopStack.back().continue_slots) {
        vm->patchJumpOffset(cont_slot, loop_start_slot);
    }

    vm->mLoopStack.pop_back();

    return true;
}
// -------------------------------------------------------------------------
//  Statements sub: forRange [VAR] [COUNT]
//  still not optimal in DreiZehn i do:
//  - compile COUNT ==> PUSH to stack
//  - OP_FOR_STEP_INIT **now the loop begin**
//  - BODY
//  - OP_LOOP_INCREMENT_JUMP
//  here i do:
//  - op_literal (-1)
//  - op_save_global (LIMIT VAR)
//  - compile COUNT ==> PUSH to stack (getArg)
//  - op_cast_long
//  - op_for_range_jump **now the loop begin**
//  - BODY
//  - op_jump (to op_for_range_jump)
//  - op_pop_stack (to cleanup limit
//  better would be:
//  - compile COUNT
//  - op_for_range_start (varIndex, exitAdress)
//      - cast limit (PEEK) to long and goto exitIP if 0
//      - push iter to stack and update variable
//  - body runs
//  - op_for_range_jump (varIndex, body start Adress)
//      - validate it's done => POP_VALUE() (limit) DISPATCH
//      - increment iter and push to stack
//      - jump to body start
// -------------------------------------------------------------------------
bool Parser::parseForRange() {
    advance();

    std::string variable = "";
    if (peek().mType != TokenType::Identifier) {
        PrintParseError("forRange need a variable");
        return false;
    } else {
        variable = peek().mValue;
        advance();
    }
    U32 savLineNumer = lineNumber;

    // -- 1. emit COUNT value to STACK and save start adress for rollback
    U32 rollbackAdress = vm->tell();
    if (!getArg("ForRange count")) return false;

    // -- 2. make sure the Variable is setup
    U32 symId = SymbolTable::insert(variable);
    U32 varidx = static_cast<U32>(vm->Variables.reserveGlobal(symId));

    // -- 3. emit start
    vm->emitCode(op_for_range_start);
    vm->emitTapeChunk(varidx); //emit variable register index
    U32 patchStart_ExitAdress = vm->tell();
    vm->emitTapeChunk(0); // placeholder for exitAdress

    // -- 4. compile body and check end is there

    U32 body_start_slot = vm->tell();

    // -- 4.1 break continue
    LoopContext context;
    // context.continue_target = bodyStart;
    vm->mLoopStack.push_back(context);


    while (peek().mType != TokenType::EOFToken &&
        peek().mType != TokenType::End)
    {
        if (!parseStatements()){
            PrintParseError("ForRange: failed to parse Statements (missing end?) started at line:", std::to_string(savLineNumer)   );
            vm->rewindTape(rollbackAdress);
            vm->mLoopStack.pop_back();
            return false;
        }
    }
    if (peek().mType != TokenType::End) {
        PrintParseError("ForRange missing end! started at line:", std::to_string(savLineNumer)   );
        vm->rewindTape(rollbackAdress);
        vm->mLoopStack.pop_back();
        return false;
    }
    advance(); //end


    // -- 5. emit op_for_range_jump
    U32 jump_start_slot = vm->tell();
    vm->emitCode(op_for_range_jump);
    vm->emitTapeChunk(varidx); //emit variable register index
    vm->emitTapeChunk(body_start_slot); //emit body start

    // -- 6. patch exit
    U32 exit_slot = vm->tell();
    vm->patchJumpOffset(patchStart_ExitAdress, exit_slot);


    // 7. handle breaks and continue
    for (size_t break_slot : vm->mLoopStack.back().break_slots) {
        vm->patchJumpOffset(break_slot, exit_slot);
    }
    for (size_t cont_slot : vm->mLoopStack.back().continue_slots) {
        vm->patchJumpOffset(cont_slot, jump_start_slot);
    }

    vm->mLoopStack.pop_back();

    return true;
}

// -------------------------------------------------------------------------
// Statements sub :  If ElIf Else
// -------------------------------------------------------------------------
bool Parser::parseIfElifElse() {
    advance(); // eat 'if'

    // save jumps for
    std::vector<size_t> end_jump_slots;

    if (!getArg("If condition")) return false;

    U32 savLineNumer = lineNumber;
    vm->emitCode(op_jump_if_false);
    size_t false_jump_slot = vm->tell();
    vm->emitJumpOffset(0); // false placeholder

    // main loop:
    while ( peek().mType != TokenType::EOFToken &&
            peek().mType != TokenType::End &&
            peek().mType != TokenType::ElIf &&
            peek().mType != TokenType::Else)
    {
        if (!parseStatements()) return false;
    }
    vm->emitCode(op_jump);
    end_jump_slots.push_back(vm->tell());
    vm->emitJumpOffset(0); // end placeholder

    // patch end jump
    vm->patchJumpOffset(false_jump_slot, vm->tell());

    // --- ELIF loop ---
    while (peek().mType == TokenType::ElIf) {
        advance(); // eat 'elif'

        if (!getArg("elif condition")) return false;
        vm->emitCode(op_jump_if_false);
        false_jump_slot = vm->tell();
        vm->emitJumpOffset(0); // placeholder nect elif

        while ( peek().mType != TokenType::EOFToken &&
                peek().mType != TokenType::End &&
                peek().mType != TokenType::ElIf &&
                peek().mType != TokenType::Else)
        {
            if (!parseStatements()) return false;;
        }

        // elif jump to end
        vm->emitCode(op_jump);
        end_jump_slots.push_back(vm->tell());
        vm->emitJumpOffset(0);

        // previous false-Jump patch
        vm->patchJumpOffset(false_jump_slot, vm->tell());
    }

    // --- ELSE ---
    if (peek().mType == TokenType::Else) {
        advance(); // eat 'else'

        while ( peek().mType != TokenType::EOFToken &&
                peek().mType != TokenType::End)
        {
            if (!parseStatements()) return false;
        }
    }

    // final end
    if (peek().mType == TokenType::End) {
        advance(); // eat 'end'
    } else {
        PrintParseError("if :: Missing end! started at line:", std::to_string(savLineNumer));
        return false;
    }

    // --- FINAL JUMPS PATCH ---
    size_t final_destination = vm->tell();


    final_destination = vm->tell();
    for (size_t slot : end_jump_slots) {
        vm->patchJumpOffset(slot, final_destination);
    }

    return true;
}

// -------------------------------------------------------------------------
// Statements
// -------------------------------------------------------------------------
bool Parser::parseStatements() {
    TokenType tokenType = peek().mType;
    switch (tokenType) {
        case TokenType::EOLToken:
            lineNumber++;
        case TokenType::Semicolon: {
            advance();
            break;
        }
        // ----- If / ElIf / Else ----
        case TokenType::If: {
            if (!parseIfElifElse()) return false;
        }
        break;
        case TokenType::While: {
            if (!parseWhile()) return false;
        }
        break;
        case TokenType::ForRange: {
            if (!parseForRange()) return false;
        }
        break;
        case TokenType::Continue: {
            advance(); // eat 'continue'
            if (vm->mLoopStack.empty()) {
                PrintParseError("'continue' found outside of a loop!");
                return false;
            }
            vm->emitCode(op_jump);
            vm->mLoopStack.back().continue_slots.push_back(vm->tell());
            vm->emitJumpOffset(0);
        }
        break;
        case TokenType::Break: {
            advance(); // eat 'break'

            if (vm->mLoopStack.empty()) {
                PrintParseError("'break' found outside of a loop!");
                return false;
            }
            vm->emitCode(op_jump);
            vm->mLoopStack.back().break_slots.push_back(vm->tell());
            vm->emitJumpOffset(0); // placeholder patched in while
        }
        break;

        case TokenType::Return: {
            advance();
            if (isContinueToken(peek())) getArg("Return");
            vm->emitCode(op_return);
        }
        break;


        // ----- default ----
        default: if (!parseMath(0)) return false;; break;
    } //switch

    return true;
}
// -------------------------------------------------------------------------
//  --- ::parse -> main entry of the party ---
// -------------------------------------------------------------------------
bool Parser::parse(bool isInclude){
    lineNumber = 1;
    if (mTokens.size() == 0) return false;
    // reset localVarsMap
    localVarsMap.clear(); localVarsMap.push_back({});

    size_t entryTapeSize = vm->tape.size();
    while (peek().mType != TokenType::EOFToken) {
        U32 startPos = tell();
        if (!parseStatements()) {
            vm->rewindTape(entryTapeSize);
            return false;
        }
        if (tell() == startPos) {
            PrintParseError("Failed to parse: reason stuck!");
            vm->rewindTape(entryTapeSize);
            return false;
        }
    }
    if (!isInclude) vm->emitCode(op_exit);

    //TEST REGISTER
    #ifdef DLS_REGISTER
    #ifdef DLS_DEBUG
    vm->RegMan.printSummery();
    #endif
    #endif

    return true;
}

} //namespace
