#pragma once

#include <filesystem>

namespace Audio
{
    bool initialize(const std::filesystem::path &projectDirectory);
    void shutdown();

    bool play_sound(const std::filesystem::path &filePath);
    bool play_music(const std::filesystem::path &filePath, bool loop = true);
    void stop_music();
    void set_music_volume(float volume);
    void set_master_volume(float volume);
    bool music_is_playing();
}
