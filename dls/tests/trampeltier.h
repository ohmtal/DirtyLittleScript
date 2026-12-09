#pragma once

#include "core/FunctionMap.h"
#include "core/Trampolin.h"
#include <core/Globals.h>




// ------------------------------------------------------------------------------
// NOTE Object Template::
// // template<>
// // struct ValueConverter<SDL_Renderer*> {
// //     static bool check(const Value& v) { return v.isPointerSubType(SDLObjectType::Renderer); }
// //     static SDL_Renderer* fromValue(const Value& v) { return static_cast<SDL_Renderer*>(v.getPointer()); }
// //     static Value toValue(SDL_Renderer* ptr) { return Value(ptr, SDLObjectType::Renderer); }
// // };
// ------------------------------------------------------------------------------


  namespace DLS{
      // TEST function
      float TheTest(int a, const char* b, float def) {
          Tools::printf("a = %d b=%s def=%f\n", a,b,def);
          return 47.11;
      }

      //TEST macro
      // how cool :)
      DefineEngineFunction(TestMacro, bool, (float r, float g, float b, float a), (4.f), "macro test !") {
          Tools::printf("values: %f,%f,%f,%f\n", r,g,b,a);
          return true;
      }

      // TEST struct

      struct Vec2 { float x, y; };
      DECLARE_SCRIPT_STRUCT(Vec2); // <<< trampolin !

      void Vec2_scale(Vec2* v, float factor) {
          if (!v) return;
          v->x *= factor;
          v->y *= factor;
      }

      Vec2* Vec2_new(float x,float y) {
          Vec2* p = new Vec2();
          DLS::GarbageList.Add(p);
          p->x = x; p->y = y;
          // Tools::printf("NEW: ptr=%p, id=%d, x=%f, y=%f\n",
          //               (void*)p, StructMarshallTraits<Vec2>::getMarshallId(), p->x, p->y);

          return p;
      }

      float Vec2_dotProduct(const Vec2& a, const Vec2& b) {
          return a.x * b.x + a.y * b.y;
      }

      Vec2 Vec2_addVec(const Vec2& a, const Vec2& b) {
          return Vec2{ a.x + b.x, a.y + b.y };
      }


      // ------------------------
      //  Register
      // ------------------------
      void RegisterTrampel() {
          static auto* tl = new DLS::Marshall::GenericStructTranslator<Vec2>();
          tl->registerField("x", &Vec2::x);
          tl->registerField("y", &Vec2::y);
          U16 vec2MarshallId =  RegisterStructTranslator(tl);
          RegisterAutoFunction("Vec2::new", &Vec2_new, std::make_tuple(0.f,0.f));
          RegisterAutoFunction("Vec2::scale", &Vec2_scale);
          RegisterAutoFunction("Vec2::dot", &Vec2_dotProduct);
          RegisterAutoFunction("Vec2::add", &Vec2_addVec);
          //....

          RegisterAutoFunction("auto::test",&TheTest,std::make_tuple(8.15f),"The Test !!");
      }
  }

