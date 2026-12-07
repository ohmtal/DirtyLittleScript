//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// Expressions Spezial to use it as an Expression evaluator.
//-----------------------------------------------------------------------------
// Example:
//     #include "extras/Expressions.h"
//     void TestExpression() {
//         using namespace DLS;
//         using namespace DLS::Marshall;
//
//         float x = 0.f;
//         float y = 100.f;
//
//         VariableLinks vars = {
//             {"x", makeLink(&x)},
//             {"y", makeLink(&y)}
//         };
//
//         auto expr = CompileExpression(vars, "x = math::randomf; return x+y;");
//
//         y = 200.f;
//         float res = RunExpression(expr).getFloat();
//         printf("Result is: %f, new x is: %f", res, x);
//     }
//-----------------------------------------------------------------------------
#include "DirtyLittleScript.h"
#include "core/VM.h"
#include "core/Value.h"
#include "core/Marshall.h"
#include "toolbox/ArenaAllocator.h"

namespace DLS {
    using namespace Marshall;

    struct BoundVariable {
        size_t registerIndex;
        IValueTranslator* translator;
    };

    struct CompiledExpression {
        VM vm;
        ArenaAllocator arena;
        std::vector<BoundVariable> bindings;
        bool isValid = false;

        CompiledExpression() = default;
        CompiledExpression(const CompiledExpression&) = delete;
        CompiledExpression& operator=(const CompiledExpression&) = delete;

        CompiledExpression(CompiledExpression&&) noexcept = default;
        CompiledExpression& operator=(CompiledExpression&&) noexcept = default;


        void syncToVM() {
            for (auto& b : bindings) {
                Value& var = vm.Variables.getGlobalRef(b.registerIndex);
                b.translator->loadValue(var);
            }
        }

        void syncFromVM() {
            for (auto& b : bindings) {
                Value& var = vm.Variables.getGlobalRef(b.registerIndex);
                b.translator->saveValue(var);
            }
        }
    };

    inline CompiledExpression CompileExpression(const VariableLinks& vars, const std::string& expr) {
        CompiledExpression result;

        for (const auto& [name, createTranslator] : vars) {
            auto translator = createTranslator();
            result.arena.Add(translator);

            size_t reg = result.vm.Variables.reserveGlobal(SymbolTable::insert(name));
            result.bindings.push_back({reg, translator});
        }

        result.syncToVM();
        result.isValid = Compile(result.vm, expr);
        return result;
    }

   inline  Value RunExpression(CompiledExpression& compiled, bool syncToVM = true, bool syncFromVM = true) {
        if (!compiled.isValid) return Value();
        if (syncToVM) compiled.syncToVM();
        Value res = Run(compiled.vm, true);
        if (syncFromVM) compiled.syncFromVM();
        return res;
    }

} // namespace DLS
