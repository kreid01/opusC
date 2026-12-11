#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"

#include "audio.h"
#include "logger.h"
#include <algorithm>
#include <string>

namespace Audio
{
    namespace
    {
        ma_engine engine{};
        ma_sound backgroundMusic{};
        bool engineReady = false;
        bool musicReady = false;
        float backgroundMusicVolume = 0.5f;
        std::filesystem::path projectDirectory;
        std::filesystem::path currentMusicPath;

        std::filesystem::path resolve_path(const std::filesystem::path &path)
        {
            const std::filesystem::path resolved = path.is_absolute() ? path : projectDirectory / path;
            return resolved.lexically_normal();
        }
    }

    bool initialize(const std::filesystem::path &directory)
    {
        projectDirectory = directory;
        if (engineReady)
            return true;

        const ma_result result = ma_engine_init(nullptr, &engine);
        if (result != MA_SUCCESS)
        {
            Logger::log("Could not initialize audio engine (miniaudio error " +
                        std::to_string(static_cast<int>(result)) + ").");
            return false;
        }

        engineReady = true;
        return true;
    }

    void shutdown()
    {
        stop_music();
        if (engineReady)
        {
            ma_engine_uninit(&engine);
            engineReady = false;
        }
    }

    bool play_sound(const std::filesystem::path &filePath)
    {
        if (!engineReady)
        {
            Logger::log("Cannot play sound: audio engine is not initialized.");
            return false;
        }

        const std::filesystem::path resolved = resolve_path(filePath);
        std::error_code error;
        if (!std::filesystem::is_regular_file(resolved, error))
        {
            Logger::log("Sound file not found: " + resolved.string());
            return false;
        }

        const ma_result result = ma_engine_play_sound(&engine, resolved.string().c_str(), nullptr);
        if (result != MA_SUCCESS)
        {
            Logger::log("Could not play sound '" + resolved.string() + "' (miniaudio error " +
                        std::to_string(static_cast<int>(result)) + ").");
            return false;
        }
        return true;
    }

    bool play_music(const std::filesystem::path &filePath, bool loop)
    {
        if (!engineReady)
        {
            Logger::log("Cannot play music: audio engine is not initialized.");
            return false;
        }

        const std::filesystem::path resolved = resolve_path(filePath);
        std::error_code error;
        if (!std::filesystem::is_regular_file(resolved, error))
        {
            Logger::log("Music file not found: " + resolved.string());
            return false;
        }

        if (musicReady && currentMusicPath == resolved)
        {
            ma_sound_set_looping(&backgroundMusic, loop ? MA_TRUE : MA_FALSE);
            if (!ma_sound_is_playing(&backgroundMusic))
                ma_sound_start(&backgroundMusic);
            return true;
        }

        stop_music();
        const ma_result result = ma_sound_init_from_file(&engine, resolved.string().c_str(),
                                                         MA_SOUND_FLAG_STREAM, nullptr, nullptr,
                                                         &backgroundMusic);
        if (result != MA_SUCCESS)
        {
            Logger::log("Could not load music '" + resolved.string() + "' (miniaudio error " +
                        std::to_string(static_cast<int>(result)) + ").");
            return false;
        }

        musicReady = true;
        currentMusicPath = resolved;
        ma_sound_set_looping(&backgroundMusic, loop ? MA_TRUE : MA_FALSE);
        ma_sound_set_volume(&backgroundMusic, backgroundMusicVolume);
        const ma_result startResult = ma_sound_start(&backgroundMusic);
        if (startResult != MA_SUCCESS)
        {
            Logger::log("Could not start music '" + resolved.string() + "'.");
            stop_music();
            return false;
        }
        return true;
    }

    void stop_music()
    {
        if (!musicReady)
            return;
        ma_sound_stop(&backgroundMusic);
        ma_sound_uninit(&backgroundMusic);
        musicReady = false;
        currentMusicPath.clear();
    }

    void set_music_volume(float volume)
    {
        backgroundMusicVolume = std::clamp(volume, 0.0f, 1.0f);
        if (musicReady)
            ma_sound_set_volume(&backgroundMusic, backgroundMusicVolume);
    }

    void set_master_volume(float volume)
    {
        if (engineReady)
            ma_engine_set_volume(&engine, std::clamp(volume, 0.0f, 1.0f));
    }

    bool music_is_playing()
    {
        return musicReady && ma_sound_is_playing(&backgroundMusic);
    }
}
