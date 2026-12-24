//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// Value (union)
//-----------------------------------------------------------------------------

#ifndef IMPLEMENT_DLS
#include "Value.h"
#endif


namespace DLS {

    F64 Value::getDoubleSlowPath() const {
        if (type == ValueType::Array)
            return static_cast<F64>(l);
        if (type == ValueType::Pointer && l != 0)
            return 1.0;
        if (type == ValueType::String) {
            const std::string& str = getString();
            if (str.empty()) return NaN;

            char* endPtr = nullptr;
            double val = std::strtod(str.c_str(), &endPtr);

            if (endPtr == str.c_str()) {
                return NaN;
            }
            return val;

        }
        return 0.0;
    }

    const std::string Value::toString() const{
        switch (type) {
            case ValueType::Double: return std::to_string(d);
            case ValueType::Long: return std::to_string(l);
            case ValueType::String: return getString();
            case ValueType::Pointer:{
                char buf[20];
                std::snprintf(buf, sizeof(buf), "%p", static_cast<void*>(p));
                return std::string(buf);
            }
            case ValueType::Array: return  "*Array*";
            case ValueType::Function: return  "*Function*";
            default:
                static const std::string empty = "";
                return empty;
        }
    }

    S64 Value::getLongSlowPath(ValueType type, S64 payload_l, F64 payload_d) const{
        if (type == ValueType::Double) {
            return static_cast<S64>(payload_d);
        }
        if (type == ValueType::Array) {
            return static_cast<S64>(payload_l);
        }
        if (type == ValueType::Pointer) {
            return (payload_l != 0) ? 1 : 0; // p != nullptr
        }
        return 0;
    }
}
