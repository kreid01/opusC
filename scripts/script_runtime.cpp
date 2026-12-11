#include "script_runtime.h"
#include "logger.h"
#include "prefab.h"
#include "audio.h"
#include "ui_canvas.h"
#include "script_api.h"
#include <cstdlib>
#include <fstream>
#include <limits>
#include <string>
#include <unordered_map>

#if defined(_WIN32)
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#ifndef OPUSC_SCRIPT_COMPILER
#define OPUSC_SCRIPT_COMPILER "c++"
#endif

namespace Scripts
{
    namespace
    {
        using UpdateFunction = void (*)(GameObject *, float);
        using UpdateFunctionWithApi = void (*)(GameObject *, float, const OpusScriptAPI *);

        struct LoadedScript
        {
            void *handle = nullptr;
            UpdateFunction update = nullptr;
            UpdateFunctionWithApi updateWithApi = nullptr;
            std::filesystem::file_time_type sourceTime{};
            std::filesystem::file_time_type headerTime{};
        };

        std::unordered_map<std::string, LoadedScript> loadedScripts;
        std::size_t buildId = 0;

        bool script_play_sound(const char *path)
        {
            return path != nullptr && Audio::play_sound(path);
        }

        bool script_play_music(const char *path, bool loop)
        {
            return path != nullptr && Audio::play_music(path, loop);
        }

        void script_stop_music()
        {
            Audio::stop_music();
        }

        void script_set_music_volume(float volume)
        {
            Audio::set_music_volume(volume);
        }

        void script_set_master_volume(float volume)
        {
            Audio::set_master_volume(volume);
        }

        bool script_ui_was_clicked(const char *elementId)
        {
            return elementId != nullptr && GameUI::was_clicked(elementId);
        }

        const OpusScriptAPI scriptApi{
            script_play_sound,
            script_play_music,
            script_stop_music,
            script_set_music_volume,
            script_set_master_volume,
            script_ui_was_clicked};

        void close_library(void *handle)
        {
            if (handle == nullptr)
                return;
#if defined(_WIN32)
            FreeLibrary(static_cast<HMODULE>(handle));
#else
            dlclose(handle);
#endif
        }

        void *open_library(const std::filesystem::path &path)
        {
#if defined(_WIN32)
            return static_cast<void *>(LoadLibraryW(path.wstring().c_str()));
#else
            return dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
#endif
        }

        UpdateFunction find_update_function(void *handle)
        {
#if defined(_WIN32)
            return reinterpret_cast<UpdateFunction>(GetProcAddress(static_cast<HMODULE>(handle), "opus_object_update"));
#else
            return reinterpret_cast<UpdateFunction>(dlsym(handle, "opus_object_update"));
#endif
        }

        UpdateFunctionWithApi find_update_function_with_api(void *handle)
        {
#if defined(_WIN32)
            return reinterpret_cast<UpdateFunctionWithApi>(GetProcAddress(static_cast<HMODULE>(handle), "opus_object_update_with_api"));
#else
            return reinterpret_cast<UpdateFunctionWithApi>(dlsym(handle, "opus_object_update_with_api"));
#endif
        }

        std::string shell_quote(const std::string &value)
        {
#if defined(_WIN32)
            std::string quoted = "\"";
            for (char character : value)
            {
                if (character == '"')
                    quoted += "\\\"";
                else
                    quoted += character;
            }
            quoted += '"';
            return quoted;
#else
            std::string quoted = "'";
            for (char character : value)
            {
                if (character == '\'')
                    quoted += "'\\''";
                else
                    quoted += character;
            }
            quoted += '\'';
            return quoted;
#endif
        }

        bool safe_script_name(const std::string &name)
        {
            return !name.empty() && name != "." && name != ".." &&
                   name.find('/') == std::string::npos && name.find('\\') == std::string::npos;
        }

        std::filesystem::file_time_type modified_time(const std::filesystem::path &path)
        {
            std::error_code error;
            const auto time = std::filesystem::last_write_time(path, error);
            return error ? std::filesystem::file_time_type::min() : time;
        }

        bool build_script(const std::string &objectName,
                          const std::filesystem::path &source,
                          const std::filesystem::path &scriptDirectory,
                          const std::filesystem::path &output,
                          const std::filesystem::path &logFile)
        {
            const std::filesystem::path projectDirectory = scriptDirectory.parent_path();
#if defined(_WIN32)
            const std::string command = shell_quote(OPUSC_SCRIPT_COMPILER) + " /nologo /std:c++20 /LD /EHsc /I" +
                                        shell_quote((projectDirectory / "object").string()) + " /I" +
                                        shell_quote(scriptDirectory.string()) + " " + shell_quote(source.string()) +
                                        " /link /OUT:" + shell_quote(output.string()) + " > " +
                                        shell_quote(logFile.string()) + " 2>&1";
#elif defined(__APPLE__)
            const std::string command = shell_quote(OPUSC_SCRIPT_COMPILER) + " -std=c++20 -dynamiclib -fPIC -I" +
                                        shell_quote((projectDirectory / "object").string()) + " -I" +
                                        shell_quote(scriptDirectory.string()) + " " + shell_quote(source.string()) +
                                        " -o " + shell_quote(output.string()) + " > " +
                                        shell_quote(logFile.string()) + " 2>&1";
#else
            const std::string command = shell_quote(OPUSC_SCRIPT_COMPILER) + " -std=c++20 -shared -fPIC -I" +
                                        shell_quote((projectDirectory / "object").string()) + " -I" +
                                        shell_quote(scriptDirectory.string()) + " " + shell_quote(source.string()) +
                                        " -o " + shell_quote(output.string()) + " > " +
                                        shell_quote(logFile.string()) + " 2>&1";
#endif
            const int result = std::system(command.c_str());
            if (result == 0)
                return true;

            std::ifstream log(logFile);
            std::string details((std::istreambuf_iterator<char>(log)), std::istreambuf_iterator<char>());
            if (details.size() > 4000)
                details.resize(4000);
            Logger::log("Could not compile script for '" + objectName + "': " + details);
            return false;
        }

        LoadedScript *get_script(const std::string &objectName, const std::filesystem::path &scriptDirectory)
        {
            if (!safe_script_name(objectName))
                return nullptr;

            const std::filesystem::path source = scriptDirectory / (objectName + ".cpp");
            const std::filesystem::path header = scriptDirectory / (objectName + ".h");
            auto current = loadedScripts.find(objectName);
            std::error_code error;
            if (!std::filesystem::is_regular_file(source, error))
            {
                if (current != loadedScripts.end())
                {
                    close_library(current->second.handle);
                    loadedScripts.erase(current);
                }
                return nullptr;
            }

            const auto sourceTime = modified_time(source);
            const auto headerTime = modified_time(header);
            if (current != loadedScripts.end() && current->second.sourceTime == sourceTime &&
                current->second.headerTime == headerTime)
                return &current->second;

            std::error_code directoryError;
            const std::filesystem::path runtimeDirectory = scriptDirectory / ".runtime";
            std::filesystem::create_directories(runtimeDirectory, directoryError);
            if (directoryError)
            {
                Logger::log("Could not create script build directory: " + directoryError.message());
                return current == loadedScripts.end() ? nullptr : &current->second;
            }

#if defined(_WIN32)
            const std::string extension = ".dll";
#elif defined(__APPLE__)
            const std::string extension = ".dylib";
#else
            const std::string extension = ".so";
#endif
            const std::string baseName = std::to_string(std::hash<std::string>{}(objectName));
            const std::filesystem::path output = runtimeDirectory /
                                                 (baseName + "_" + std::to_string(++buildId) + extension);
            const std::filesystem::path logFile = runtimeDirectory / (baseName + ".log");
            if (!build_script(objectName, source, scriptDirectory, output, logFile))
                return current == loadedScripts.end() ? nullptr : &current->second;

            void *handle = open_library(output);
            if (handle == nullptr)
            {
                Logger::log("Could not load compiled script for '" + objectName + "'.");
                return current == loadedScripts.end() ? nullptr : &current->second;
            }
            UpdateFunction update = find_update_function(handle);
            UpdateFunctionWithApi updateWithApi = find_update_function_with_api(handle);
            if (update == nullptr && updateWithApi == nullptr)
            {
                close_library(handle);
                Logger::log("Script '" + objectName + "' must export opus_object_update or opus_object_update_with_api.");
                return current == loadedScripts.end() ? nullptr : &current->second;
            }

            LoadedScript replacement{handle, update, updateWithApi, sourceTime, headerTime};
            if (current != loadedScripts.end())
            {
                close_library(current->second.handle);
                current->second = replacement;
                return &current->second;
            }
            return &loadedScripts.emplace(objectName, replacement).first->second;
        }
    }

    void update_object(GameObject &object, const std::string &scriptName, float deltaTime,
                       const std::filesystem::path &scriptsDirectory)
    {
        if (deltaTime <= 0.0f || scriptName.empty())
            return;

        LoadedScript *script = get_script(scriptName, scriptsDirectory);
        if (script == nullptr)
            return;
        if (script->updateWithApi != nullptr)
            script->updateWithApi(&object, deltaTime, &scriptApi);
        else if (script->update != nullptr)
            script->update(&object, deltaTime);
    }

    void update_scene(Scene &scene, float deltaTime, const std::filesystem::path &scriptsDirectory)
    {
        if (deltaTime <= 0.0f)
            return;

        std::error_code error;
        std::filesystem::create_directories(scriptsDirectory, error);
        if (error)
        {
            Logger::log("Could not access scripts directory: " + error.message());
            return;
        }

        for (const auto &object : scene.objects)
        {
            if (object == nullptr)
                continue;
            update_object(*object, Prefabs::resolved_script_name(scene, *object), deltaTime, scriptsDirectory);
        }
    }

    void unload_all()
    {
        for (auto &[name, script] : loadedScripts)
        {
            (void)name;
            close_library(script.handle);
        }
        loadedScripts.clear();
    }
}
