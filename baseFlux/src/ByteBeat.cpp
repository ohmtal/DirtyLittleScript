#include "ByteBeat.h"
#include "DLSBaseFlux.h"
#include "core/Trampolin.h"


namespace DLS::Beat {
    S64 var_beat_t,var_beat_value;
    ByteBeat byteBeat;
}
// -----------------------------------------------------------------------------
void SDLCALL ByteBeat::BytebeatCallback(void *userdata, SDL_AudioStream *stream, int additional_amount, int total_amount) {
    auto *self = static_cast<ByteBeat*>(userdata);
    if (!self || additional_amount <= 0) return;

    uint8_t buffer[1024];
    while (additional_amount > 0) {
        int chunk = (additional_amount > (int)sizeof(buffer)) ? (int)sizeof(buffer) : additional_amount;

        self->FillBuffer(buffer, chunk);

        SDL_PutAudioStreamData(stream, buffer, chunk);
        additional_amount -= chunk;
    }
}
// -----------------------------------------------------------------------------
ByteBeat::ByteBeat()
{
     linkVars = {
        {"t", DLS::makeLink(&t)},
        {"a", DLS::makeLink(&custom_a)},
        {"b", DLS::makeLink(&custom_b)},
        {"c", DLS::makeLink(&custom_c)},
        {"d", DLS::makeLink(&custom_d)},
        {"e", DLS::makeLink(&custom_e)},
    };
}

// -----------------------------------------------------------------------------
void ByteBeat::FillBuffer(uint8_t *buffer, int length) {
    if (paused || !scriptExpression.isValid) {
        std::memset(buffer, 128, length);
        return;
    }

    for (int i = 0; i < length; i++) {
        uint8_t beat_value = RunExpression(scriptExpression, true, false).getU8();
        buffer[i] = beat_value;
        t++;
        atomicBeat.store(beat_value, std::memory_order_relaxed);
        atomicT.store(t, std::memory_order_relaxed);
    }
}
// -----------------------------------------------------------------------------
bool ByteBeat::Open() {
    if (byteBeatStream) {
        SDL_Log("ByteBeat Audio Stream already initialized! Close first.");
        return false;
    }

    SDL_AudioSpec spec;
    spec.format = SDL_AUDIO_U8;
    spec.channels = 1;
    spec.freq = 8000;

    byteBeatStream = SDL_OpenAudioDeviceStream(
        SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
        &spec,
        &ByteBeat::BytebeatCallback,
        this
    );

    if (!byteBeatStream) {
        SDL_Log("Failed to open ByteBeat Audio Stream: %s", SDL_GetError());
        return false;
    }

    return true;
}
// -----------------------------------------------------------------------------
void ByteBeat::Close() {
    if (!byteBeatStream) return;

    // reset customs
    custom_a = custom_b = custom_c = custom_d = custom_e = 0;

    SDL_DestroyAudioStream(byteBeatStream);
    byteBeatStream = nullptr;
}
// -----------------------------------------------------------------------------
bool ByteBeat::Pause() {
    if ( paused ) return true;
    if (!byteBeatStream) return false;
    return SDL_PauseAudioStreamDevice(byteBeatStream);
}
// -----------------------------------------------------------------------------
bool ByteBeat::Play(std::string script) {
    if (!byteBeatStream || !Pause()) return false;

    scriptExpression = DLS::CompileExpression(linkVars, script);
    if (!scriptExpression.isValid) {
        SDL_Log("Failed to compile script!");
        return false;
    }
    paused = false;
    t = 0;
    SDL_ClearAudioStream(byteBeatStream);

    return SDL_ResumeAudioStreamDevice(byteBeatStream);
}
// -----------------------------------------------------------------------------
float ByteBeat::getVolume(){
    if (!byteBeatStream) return -1.f;
    return SDL_GetAudioStreamGain(byteBeatStream);
}
bool ByteBeat::setVolume(float vol){
    if (!byteBeatStream) return false;
    SDL_SetAudioStreamGain(byteBeatStream, vol);
    return true;
}
// -----------------------------------------------------------------------------
// DLS
// -----------------------------------------------------------------------------
namespace DLS::Beat {

    void RegisterGlobals() {
        auto REG_GLOBAL = [](S64& varRegister, std::string varname) {
            varRegister = DLS::Flux::fluxVM.Variables.reserveGlobal(DLS::SymbolTable::insert( varname ));
        };
        REG_GLOBAL( var_beat_t     , "beat::t" );
        REG_GLOBAL( var_beat_value , "beat::value" );

    }

    // shorter :P
    DEFINE_NS_FUNCTION(beat,setA,void,(U8 v),(),"beat::setA(U8)") {
        byteBeat.custom_a.store(v, std::memory_order_relaxed);
    }
    DEFINE_NS_FUNCTION(beat,setB,void,(U8 v),(),"beat::setB(U8)") {
        byteBeat.custom_b.store(v, std::memory_order_relaxed);
    }
    DEFINE_NS_FUNCTION(beat,setC,void,(U8 v),(),"beat::setC(U8)") {
        byteBeat.custom_c.store(v, std::memory_order_relaxed);
    }
    DEFINE_NS_FUNCTION(beat,setD,void,(U8 v),(),"beat::setD(U8)") {
        byteBeat.custom_d.store(v, std::memory_order_relaxed);
    }
    DEFINE_NS_FUNCTION(beat,setE,void,(U8 v),(),"beat::setE(U8)") {
        byteBeat.custom_e.store(v, std::memory_order_relaxed);
    }
    DEFINE_NS_FUNCTION(beat,setABCDE,void,(U8 a,U8 b,U8 c,U8 d,U8 e),(),"beat::setABCDE(U8,U8,U8,U8,U8)") {
        byteBeat.custom_a.store(a, std::memory_order_relaxed);
        byteBeat.custom_b.store(b, std::memory_order_relaxed);
        byteBeat.custom_c.store(c, std::memory_order_relaxed);
        byteBeat.custom_d.store(d, std::memory_order_relaxed);
        byteBeat.custom_e.store(e, std::memory_order_relaxed);
    }

    DEFINE_NS_FUNCTION(beat,open,bool,(),(),"bool beat::open()") {
        return byteBeat.Open();
    }
    DEFINE_NS_FUNCTION(beat,close,void,(),(),"void beat::close()") {
        byteBeat.Close();
    }
    DEFINE_NS_FUNCTION(beat,pause,bool,(),(),"bool beat::pause()") {
        return byteBeat.Pause();
    }
    DEFINE_NS_FUNCTION(beat,play,bool,(const std::string& script),(),"bool beat::play(\"script\") Play a Bytebeat Script.") {
        if (script.empty()) return false;
        return byteBeat.Play(script);
    }

    DEFINE_NS_FUNCTION(beat,volume,float,(float newVolume),(-1.f),"float beat::volume([float])") {
        if (newVolume < 0.f) return byteBeat.getVolume();
        byteBeat.setVolume((std::min)(newVolume, 2.f)); // over gain a bit
        return byteBeat.getVolume();
    }

    DEFINE_NS_FUNCTION(beat,syncVars,U8,(),(),"U8 beat::syncVars(). Sync current beat::t and beat::value - and also return beat::value") {
        U8 beat = byteBeat.getValue();
        Value beatValue = DLS::Value(beat);

        DLS::Flux::fluxVM.Variables.saveGlobal(DLS::Beat::var_beat_value, beatValue);
        DLS::Flux::fluxVM.Variables.saveGlobal(DLS::Beat::var_beat_t, Value(byteBeat.getT()));
        return beat;
    };

    void RegisterFunctions() {
        // NOTE: portet all to namespace function macros

        // FunctionMap::RegisterFunction("beat::open", [](VM& vm, ValueSpan args, Value& ret) -> bool {
        //     ret = Value(byteBeat.Open());
        //     return true;
        // }, "bool beat::open : open ByteBeat Audio");

        // FunctionMap::RegisterFunction("beat::close", [](VM& vm, ValueSpan args, Value& ret) -> bool {
        //     byteBeat.Close();
        //     return true;
        // }, "void beat::close");

        // FunctionMap::RegisterFunction("beat::pause", [](VM& vm, ValueSpan args, Value& ret) -> bool {
        //     ret = Value(byteBeat.Pause());
        //     return true;
        // }, "bool beat::pause");

        // FunctionMap::RegisterFunction("beat::volume", [](VM& vm, ValueSpan args, Value& ret) -> bool {
        //     if (args.size() > 0) {
        //         if (!byteBeat.setVolume(args[0].getFloat())) return false;
        //         ret = Value(byteBeat.getVolume());
        //     }
        //     ret = Value(byteBeat.getVolume());
        //     return true;
        // }, "bool beat::volume [float 0..1f] - if no parameter supplied it return the current volume");

        // FunctionMap::RegisterFunction("beat::play", [](VM& vm, ValueSpan args, Value& ret) -> bool {
        //     if (args.size() != 1 || !args[0].isString()) {
        //         Tools::errorf("Usage bool beat::play script\n");
        //         return false;
        //     }
        //     ret = Value(byteBeat.Play(args[0].getString()));
        //     return true;
        // }, "bool beat::play script");

        // FunctionMap::RegisterFunction("beat::syncVars", [](VM& vm, ValueSpan args, Value& ret) -> bool {
        //     Value beatValue = DLS::Value(byteBeat.getValue());
        //
        //     DLS::Flux::fluxVM.Variables.saveGlobal(DLS::Beat::var_beat_value, beatValue);
        //     DLS::Flux::fluxVM.Variables.saveGlobal(DLS::Beat::var_beat_t, Value(byteBeat.getT()));
        //
        //     ret = beatValue;
        //     return true;
        // }, "U8 beat::syncVars - sync beat::t and beat::value - and also return beat::value");

        // Custom parameters


        // FunctionMap::RegisterFunction("beat::setA", [](VM& vm, ValueSpan args, Value& ret) -> bool {
        //     if (args.size() != 1) return false;
        //     byteBeat.custom_a.store(args[0].getU8(), std::memory_order_relaxed);
        //     ret = Value(byteBeat.custom_a);
        //     return true;
        // }, "U8 beat::setA - set custom value for bytebeat variable a");

    //     FunctionMap::RegisterFunction("beat::setB", [](VM& vm, ValueSpan args, Value& ret) -> bool {
    //         if (args.size() != 1) return false;
    //         byteBeat.custom_b.store(args[0].getU8(), std::memory_order_relaxed);
    //         ret = Value(byteBeat.custom_b);
    //         return true;
    //     }, "U8 beat::setB - set custom value for bytebeat variable b");
    //
    //     FunctionMap::RegisterFunction("beat::setC", [](VM& vm, ValueSpan args, Value& ret) -> bool {
    //         if (args.size() != 1) return false;
    //         byteBeat.custom_c.store(args[0].getU8(), std::memory_order_relaxed);
    //         ret = Value(byteBeat.custom_c);
    //         return true;
    //     }, "U8 beat::setC - set custom value for bytebeat variable c");
    //
    //     FunctionMap::RegisterFunction("beat::setD", [](VM& vm, ValueSpan args, Value& ret) -> bool {
    //         if (args.size() != 1) return false;
    //         byteBeat.custom_d.store(args[0].getU8(), std::memory_order_relaxed);
    //         ret = Value(byteBeat.custom_d);
    //         return true;
    //     }, "U8 beat::setC - set custom value for bytebeat variable c");
    //
    //
    //
    //     ;
    //     FunctionMap::RegisterFunction("beat::setE", [](VM& vm, ValueSpan args, Value& ret) -> bool {
    //         if (args.size() != 1) return false;
    //         byteBeat.custom_e.store(args[0].getU8(), std::memory_order_relaxed);
    //         ret = Value(byteBeat.custom_e);
    //         return true;
    //     }, "U8 beat::setC - set custom value for bytebeat variable c");
    //
    //     FunctionMap::RegisterFunction("beat::setABCDE", [](VM& vm, ValueSpan args, Value& ret) -> bool {
    //         if (args.size() != 5) return false;
    //         byteBeat.custom_a.store(args[0].getU8(), std::memory_order_relaxed);
    //         byteBeat.custom_b.store(args[1].getU8(), std::memory_order_relaxed);
    //         byteBeat.custom_c.store(args[2].getU8(), std::memory_order_relaxed);
    //         byteBeat.custom_d.store(args[3].getU8(), std::memory_order_relaxed);
    //         byteBeat.custom_e.store(args[4].getU8(), std::memory_order_relaxed);
    //         ret = Value(1);
    //         return true;
    //     }, "U8 beat::setABCDE - set all custom values");
    //
    }

    void ShutDown() {
        byteBeat.Close();
    }
};


