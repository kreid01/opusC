#pragma once
#include "audio.h"

class AudioPlayer
{
public:
    static bool play_sound(const std::filesystem::path &location) { return Audio::play_sound(location); }
    static bool play_music(const std::filesystem::path &location, bool loop = true)
    {
        return Audio::play_music(location, loop);
    }
    static void stop_music() { Audio::stop_music(); }
    static void set_music_volume(float volume) { Audio::set_music_volume(volume); }
};
