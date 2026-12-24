//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// Token
//-----------------------------------------------------------------------------
#pragma once

#include <string>
#include "Types.h"

namespace DLS{

    enum class TokenType : U8{
        Identifier
        , NumberLiteral
        , Assign
        , StringLiteral
        , LParen
        , RParen
        // , Comma
        , LSquare, RSquare
        , LCurly, RCurly
        , Dot
        // math
        , Plus , Minus , Mul , Div
        , PlusPlus, MinusMinus
        , AssignPlus, AssignMinus, AssignMul, AssignDiv
        // if ...
        , If,  Else , ElIf
        , Greater, Less, Equal, NotEqual
        // fn functions
        , Fn, End
        // break, return
        , Break, Return
        , Continue
        , Semicolon
        , BackSlash
        , While
        , ForRange
        , Or, And, BitOr, BitAnd
        , BitXOr
        , LowerEqual, GreaterEqual
        , SHL, SHR
        , Modulo
        , Dollar
        , LocalStackId
        , LocalStackVar
        , Question
        , Colon
        , Not
        , Tilde
        , Const
        , Include
        , NoToken // for peekPrev pos < 1
        , EOLToken
        , EOFToken
    };


    struct Token {
        TokenType mType;
        std::string mValue;
        bool mLeadingSpace = false;
        U32 mLineNumber = 0; // for future use
        U32 mColumn = 0;     // for future use
    };

    const char* tokenTypeToString(TokenType type);
    bool isMathOperatorType(const Token& op);
    bool isMathAssignOperatorType(TokenType tokenType);
    bool isInlineMathType(const TokenType tokenType);
    bool isMathType(const Token& op);
    bool isContinueToken(const Token& op);
}//namespace
#ifdef IMPLEMENT_DLS
#include "Token.cpp"
#endif // IMPLEMENT_DLS
