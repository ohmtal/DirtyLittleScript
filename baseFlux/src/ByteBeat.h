#pragma once
#include <SDL3/SDL.h>
#include <stdint.h>
#include <string>
#include <atomic>

// DLS
#include "core/VM.h"
#include "core/FunctionMap.h"
#include "core/Marshall.h"
#include "extras/Expressions.h"


class ByteBeat {
public:
    ByteBeat();
    ~ByteBeat() {
        Close();
    }

    bool Open();
    void Close();
    bool Pause();
    bool Play(std::string script);

    float getVolume();
    bool setVolume(float vol);


    uint32_t getT() {return atomicT;}
    uint8_t getValue() {return (atomicBeat);}

    // custom parameters:
    std::atomic<uint8_t>  custom_a = 0;
    std::atomic<uint8_t>  custom_b = 0;
    std::atomic<uint8_t>  custom_c = 0;
    std::atomic<uint8_t>  custom_d = 0;
    std::atomic<uint8_t>  custom_e = 0;

private:
    static void SDLCALL BytebeatCallback(void *userdata, SDL_AudioStream *stream, int additional_amount, int total_amount);
    void FillBuffer(uint8_t *buffer, int length);

    SDL_AudioStream *byteBeatStream = nullptr;
    uint32_t t = 0;


    // uint8_t beat_value = 0;
    bool paused = true;

    DLS::VariableLinks linkVars = {};
    // FIXME atomic!
    DLS::CompiledExpression scriptExpression = {};

    std::atomic<uint32_t> atomicT;
    std::atomic<uint8_t> atomicBeat;




};

namespace DLS::Beat {
    void RegisterGlobals();
    void RegisterFunctions();
    void ShutDown();
}
