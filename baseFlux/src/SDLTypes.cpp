//-----------------------------------------------------------------------------
// Copyright (c) 2026 Thomas Hühn (XXTH)
// SPDX-License-Identifier: MIT
//-----------------------------------------------------------------------------
// SDLTypes
// TODO constructor paramters with type or single values.
//-----------------------------------------------------------------------------

#include "SDL3/SDL.h"
#include "core/Marshall.h" //NOTE: DLS: Object Test
#include "core/Trampolin.h"
#include "toolbox/ArenaAllocator.h" //NOTE: DLS: Object Test

#include "DLSBaseFlux.h"
#include "SDLTypes.h"

#include "experimental/Objects.h"



namespace DLS::Flux {
    // -----------------------------------------------------------------------------
    bool MapArrayFRect( DLS::Value& value, SDL_FRect& rect) {

        if (isRect(value)) {
            rect = *(static_cast<SDL_FRect*>(value.getPointer()));
            return true;
        }

        if (value.type != DLS::ValueType::Array) return false;
        auto arr = fluxVM.Variables.getArrayByMasterIndex((size_t)value.getFastLong());
        if (arr.size() < 4) return false;
        rect.x = arr[0].getFloat();
        rect.y = arr[1].getFloat();
        rect.w = arr[2].getFloat();
        rect.h = arr[3].getFloat();
        if (rect.w == 0.f || rect.h == 0.f) return false;
        return true;
    }
    // -----------------------------------------------------------------------------
    bool MapArrayColor( DLS::Value& value, SDL_Color& color) {

        if (isColor(value)) {
            color = *(static_cast<SDL_Color*>(value.getPointer()));
            return true;
        }

        if (value.type != DLS::ValueType::Array) return false;
        auto arr = fluxVM.Variables.getArrayByMasterIndex((size_t)value.getFastLong());
        if (arr.size() < 3) return false;
        color.r = arr[0].getU8();
        color.g = arr[1].getU8();
        color.b = arr[2].getU8();
        if (arr.size() > 3) color.a = arr[3].getU8();
        else color.a = 255;
        return true;
    }
    // -----------------------------------------------------------------------------
    bool MapArrayFPoint( DLS::Value& value, SDL_FPoint& point) {

        if (isPoint(value)) {
            point = *(static_cast<SDL_FPoint*>(value.getPointer()));
            return true;
        }

        if (value.type != DLS::ValueType::Array) return false;
        auto arr = fluxVM.Variables.getArrayByMasterIndex((size_t)value.getFastLong());
        if (arr.size() < 2) return false;
        point.x = arr[0].getFloat();
        point.y = arr[1].getFloat();
        return true;
    }
    // -------------------------------------------------------------------------
    // struct TestObject: public GenericObject {
    //     float foo = 0.f;
    //     std::string bar = "yes";
    //
    //     TestObject() { }
    //
    //
    //     static TestObject* ScriptConstruct() {
    //         TestObject* obj = new TestObject();
    //         return obj;
    //     }
    //
    //     static void RegisterObject() {
    //         auto* tl = CREATE_TRANSLATOR(TestObject)
    //             ->registerField("foo", &TestObject::foo)
    //             ->registerField("bar", &TestObject::bar);
    //         sMarshallId = RegisterStructTranslator(tl);
    //         sTranslator = tl;
    //
    //         RegisterAutoFunction("Test::new",&TestObject::ScriptConstruct);
    //     }
    // };
    // -------------------------------------------------------------------------
    SDL_FRect* Rect_new(float x,float y,float w,float h)
    {
        ::SDL_FRect* p = new ::SDL_FRect();
        *p={x,y,w,h};
        DLS::GarbageList.Add(p);
        return p;
    };

    SDL_FPoint* Point_new(float x, float y) {
        SDL_FPoint* p = new SDL_FPoint();
        DLS::GarbageList.Add(p);
        *p = {x,y};
        return p;
    }

    SDL_FPoint3* Point3_new(float x, float y, float z) {
        SDL_FPoint3* p = new SDL_FPoint3();
        DLS::GarbageList.Add(p);
        *p = {x,y,z};
        return p;
    }

    SDL_Color* Color_new(U8 r, U8 g, U8 b, U8 a) {
        ::SDL_Color* p = new SDL_Color();
        DLS::GarbageList.Add(p);
        *p = {r,g,b,a};
        return p;
    }

    // -------------------------------------------------------------------------
    void RegisterSDLTypes() {
        {
            auto* tl = CREATE_TRANSLATOR(SDL_FRect)
                ->registerField("x", &SDL_FRect::x)
                ->registerField("y", &SDL_FRect::y)
                ->registerField("w", &SDL_FRect::w)
                ->registerField("h", &SDL_FRect::h)
            ;
            SDL_FRectID = RegisterStructTranslator(tl);
        }
        RegisterAutoFunction("Rect::new",&Rect_new,std::make_tuple(0.f,0.f,0.f,0.f),"Rect::new(x,y,w,h)");

        // ---------------------------------------------------------------------
        // SDL_FPoint with marshalling
        // ---------------------------------------------------------------------
        {
            auto* tl = CREATE_TRANSLATOR(SDL_FPoint)
                ->registerField("x",&SDL_FPoint::x)
                ->registerField("y",&SDL_FPoint::y)
            ;
            SDL_FPointID = RegisterStructTranslator(tl);

        }
        RegisterAutoFunction("Point::new",&Point_new,std::make_tuple(0.f,0.f),"Point::new(x,y)");

        // ---------------------------------------------------------------------
        // SDL_FPoint3 with marshalling
        // ---------------------------------------------------------------------
        {
            auto* tl = CREATE_TRANSLATOR(SDL_FPoint3)
                ->registerField("x", &SDL_FPoint3::x)
                ->registerField("y", &SDL_FPoint3::y)
                ->registerField("z", &SDL_FPoint3::z);
            SDL_FPoint3ID = RegisterStructTranslator(tl);

        }
        RegisterAutoFunction("Point3::new",&Point3_new,std::make_tuple(0.f,0.f,0.f),"Point3::new(x,y,z)");
        // ---------------------------------------------------------------------
        // SDL_Color with marshalling
        // ---------------------------------------------------------------------
        {
            auto* tl = CREATE_TRANSLATOR(SDL_Color)
            ->registerField("r", &SDL_Color::r)
            ->registerField("g", &SDL_Color::g)
            ->registerField("b", &SDL_Color::b)
            ->registerField("a", &SDL_Color::a);
            SDL_ColorID = RegisterStructTranslator(tl);

        }
        RegisterAutoFunction("Color::new",&Color_new,std::make_tuple(200,200,200,255),"Color::new(r,g,b,a)");

    }

}// namespace DLS::Flux
