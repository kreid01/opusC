#pragma once
#include "miniaudio.h"
#include "string"

extern ma_engine engine;

class AudioPlayer
{
    void play_sound(std::string location)
    {
        ma_engine_play_sound(&engine, location.c_str(), NULL);
    }
};