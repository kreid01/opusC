#pragma once

#include <nlohmann/json.hpp>
#include <fstream>
#include <filesystem>
#include <algorithm>
#include <cctype>
#include <glm/glm.hpp>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>
#include "scene.h"

using json = nlohmann::json;

struct AssetEntry
{
    std::string id;
    std::string name;
    std::string path;
    std::string type = "model";
    bool loaded = false;
    std::string error;
};

class Json
{
public:
    static std::vector<Scene> load_scenes(const std::filesystem::path &directory)
    {
        std::vector<Scene> scenes;
        std::error_code error;
        if (!std::filesystem::exists(directory, error))
            return scenes;

        std::vector<std::filesystem::path> files;
        for (const auto &entry : std::filesystem::directory_iterator(directory, error))
        {
            if (error)
                break;
            if (entry.is_regular_file() && entry.path().extension() == ".json")
                files.push_back(entry.path());
        }
        std::sort(files.begin(), files.end());

        for (const auto &path : files)
        {
            try
            {
                std::ifstream file(path);
                if (!file.is_open())
                    continue;

                const json data = json::parse(file);
                if (!data.is_object() || !data.contains("objects") || !data["objects"].is_array())
                    continue;

                Scene scene(data.value("name", path.stem().string()));
                scene.fileName = path.stem().string();
                scene.dirty = false;
                for (const auto &item : data["objects"])
                {
                    if (!item.is_object())
                        continue;

                    auto readVec3 = [&](const char *key, glm::vec3 fallback)
                    {
                        if (!item.contains(key) || !item[key].is_array() || item[key].size() < 3)
                            return fallback;
                        return glm::vec3(item[key][0].get<float>(), item[key][1].get<float>(),
                                         item[key][2].get<float>());
                    };

                    auto object = std::make_unique<GameObject>(
                        readVec3("scale", glm::vec3(1.0f)),
                        readVec3("position", glm::vec3(0.0f)));
                    object->objectId = item.value("objectId", object->objectId);
                    object->parentId = item.value("parentId", std::string{});
                    object->scriptName = item.value("scriptName", std::string{});
                    object->vfxPreset = item.value("vfxPreset", std::string{});
                    object->currentAnimation = item.value("currentAnimation", std::string{});
                    object->overrideAppearance = item.value("overrideAppearance", false);
                    object->overridePhysics = item.value("overridePhysics", false);
                    object->overrideHealth = item.value("overrideHealth", false);
                    object->overrideAttacks = item.value("overrideAttacks", false);
                    if (item.contains("attackIds") && item["attackIds"].is_array())
                        object->attackIds = item["attackIds"].get<std::vector<std::string>>();
                    object->health = item.value("health", 0.0f);
                    object->hitVfxPreset = item.value("hitVfxPreset", std::string{});
                    object->deathVfxPreset = item.value("deathVfxPreset", std::string{});
                    object->name = item.value("name", std::string{});
                    object->assetId = item.value("assetId", std::string{});
                    object->texture = item.value("texture", std::string{});
                    object->velocity = readVec3("velocity", glm::vec3(0.0f));
                    object->rotation3D = readVec3("rotation3D", glm::vec3(0.0f));
                    object->rotate = item.value("rotation", 0.0f);
                    object->flipped = item.value("flipped", false);
                    object->showhitbox = item.value("showhitbox", false);
                    object->gravity = item.value("gravity", false);
                    object->rigidBody = item.value("rigidBody", false);
                    object->useSpriteUV = item.value("useSpriteUV", false);
                    object->spriteAnimated = item.value("spriteAnimated", false);
                    object->animationFrameWidth = item.value("animationFrameWidth", 0);
                    object->animationFrameHeight = item.value("animationFrameHeight", 0);
                    if (item.contains("animationFrameRects") && item["animationFrameRects"].is_array())
                    {
                        for (const auto &rect : item["animationFrameRects"])
                        {
                            if (rect.is_array() && rect.size() >= 4)
                                object->animationFrameRects.emplace_back(rect[0].get<int>(), rect[1].get<int>(),
                                                                          rect[2].get<int>(), rect[3].get<int>());
                        }
                    }
                    if (item.contains("animationClips") && item["animationClips"].is_array())
                    {
                        for (const auto &clipData : item["animationClips"])
                        {
                            if (!clipData.is_object())
                                continue;
                            SpriteAnimationClip clip;
                            clip.name = clipData.value("name", std::string("Animation"));
                            clip.assetId = clipData.value("assetId", std::string{});
                            clip.frameWidth = clipData.value("frameWidth", 0);
                            clip.frameHeight = clipData.value("frameHeight", 0);
                            clip.columns = clipData.value("columns", 1);
                            clip.startFrame = clipData.value("startFrame", 0);
                            clip.frameCount = clipData.value("frameCount", 1);
                            clip.margin = clipData.value("margin", 0);
                            clip.spacing = clipData.value("spacing", 0);
                            clip.canvasWidth = clipData.value("canvasWidth", clip.frameWidth);
                            clip.canvasHeight = clipData.value("canvasHeight", clip.frameHeight);
                            clip.fps = clipData.value("fps", 8.0f);
                            clip.loop = clipData.value("loop", true);
                            if (clipData.contains("frameRects") && clipData["frameRects"].is_array())
                                for (const auto &rect : clipData["frameRects"])
                                    if (rect.is_array() && rect.size() >= 4)
                                        clip.frameRects.emplace_back(rect[0].get<int>(), rect[1].get<int>(),
                                                                     rect[2].get<int>(), rect[3].get<int>());
                            object->animationClips.push_back(std::move(clip));
                        }
                    }
                    object->animationFrameCount = item.value("animationFrameCount", 1);
                    object->animationStartFrame = item.value("animationStartFrame", 0);
                    object->animationColumns = item.value("animationColumns", 1);
                    object->animationMargin = item.value("animationMargin", 0);
                    object->animationSpacing = item.value("animationSpacing", 0);
                    object->animationFPS = item.value("animationFPS", 8.0f);
                    object->animationLoop = item.value("animationLoop", true);
                    if (item.contains("spriteUV") && item["spriteUV"].is_array() && item["spriteUV"].size() >= 4)
                    {
                        object->spriteUV = glm::vec4(item["spriteUV"][0].get<float>(),
                                                     item["spriteUV"][1].get<float>(),
                                                     item["spriteUV"][2].get<float>(),
                                                     item["spriteUV"][3].get<float>());
                    }
                    if (item.contains("hitbox") && item["hitbox"].is_array() && item["hitbox"].size() >= 4)
                    {
                        object->hitbox = glm::vec4(item["hitbox"][0].get<float>(),
                                                   item["hitbox"][1].get<float>(),
                                                   item["hitbox"][2].get<float>(),
                                                   item["hitbox"][3].get<float>());
                    }
                    if (item.contains("colour") && item["colour"].is_array() && item["colour"].size() >= 4)
                    {
                        object->colour = glm::vec4(item["colour"][0].get<float>(),
                                                   item["colour"][1].get<float>(),
                                                   item["colour"][2].get<float>(),
                                                   item["colour"][3].get<float>());
                    }
                    scene.objects.push_back(std::move(object));
                }
                if (data.contains("ui") && data["ui"].is_array())
                {
                    for (const auto &item : data["ui"])
                    {
                        if (!item.is_object())
                            continue;
                        UIElement element;
                        element.id = item.value("id", std::string{});
                        element.name = item.value("name", std::string("UI Element"));
                        element.type = ui_element_type_from_name(item.value("type", std::string("text")));
                        element.text = item.value("text", std::string{});
                        element.assetId = item.value("assetId", std::string{});
                        auto readVec2 = [&](const char *key, glm::vec2 fallback)
                        {
                            if (!item.contains(key) || !item[key].is_array() || item[key].size() < 2)
                                return fallback;
                            return glm::vec2(item[key][0].get<float>(), item[key][1].get<float>());
                        };
                        auto readVec4 = [&](const char *key, glm::vec4 fallback)
                        {
                            if (!item.contains(key) || !item[key].is_array() || item[key].size() < 4)
                                return fallback;
                            return glm::vec4(item[key][0].get<float>(), item[key][1].get<float>(),
                                             item[key][2].get<float>(), item[key][3].get<float>());
                        };
                        element.position = readVec2("position", element.position);
                        element.size = readVec2("size", element.size);
                        element.color = readVec4("color", element.color);
                        element.textColor = readVec4("textColor", element.textColor);
                        element.fontSize = item.value("fontSize", element.fontSize);
                        element.zOrder = item.value("zOrder", element.zOrder);
                        element.visible = item.value("visible", element.visible);
                        element.enabled = item.value("enabled", element.enabled);
                        element.clickable = item.value("clickable", element.clickable);
                        scene.uiElements.push_back(std::move(element));
                    }
                }
                scenes.push_back(std::move(scene));
            }
            catch (const std::exception &)
            {
                // Skip malformed scene files and continue loading the remaining scenes.
            }
        }

        return scenes;
    }

    static void save_scene(Scene &scene, const std::filesystem::path &directory)
    {
        std::filesystem::create_directories(directory);

        if (scene.name.empty())
            scene.name = "Scene";
        std::string baseName = scene.name;
        for (char &character : baseName)
        {
            const unsigned char value = static_cast<unsigned char>(character);
            if (std::string("/\\<>:\"|?*").find(character) != std::string::npos || value < 32)
                character = '_';
        }
        while (!baseName.empty() && (baseName.back() == '.' || baseName.back() == ' '))
            baseName.pop_back();
        if (baseName.empty())
            baseName = "Scene";

        std::string fileName = baseName;
        std::filesystem::path destination = directory / (fileName + ".json");
        for (int suffix = 2; std::filesystem::exists(destination) &&
                             fileName != scene.fileName;
             ++suffix)
        {
            fileName = baseName + " (" + std::to_string(suffix) + ")";
            destination = directory / (fileName + ".json");
        }

        json data;
        data["name"] = scene.name;
        data["objects"] = json::array();
        for (const auto &object : scene.objects)
        {
            data["objects"].push_back({
                {"objectId", object->objectId},
                {"parentId", object->parentId},
                {"scriptName", object->scriptName},
                {"vfxPreset", object->vfxPreset},
                {"currentAnimation", object->currentAnimation},
                {"overrideAppearance", object->overrideAppearance},
                {"overridePhysics", object->overridePhysics},
                {"overrideHealth", object->overrideHealth},
                {"overrideAttacks", object->overrideAttacks},
                {"attackIds", object->attackIds},
                {"health", object->health},
                {"hitVfxPreset", object->hitVfxPreset},
                {"deathVfxPreset", object->deathVfxPreset},
                {"name", object->name},
                {"assetId", object->assetId},
                {"texture", object->texture},
                {"position", {object->_position.x, object->_position.y, object->_position.z}},
                {"scale", {object->_scale.x, object->_scale.y, object->_scale.z}},
                {"velocity", {object->velocity.x, object->velocity.y, object->velocity.z}},
                {"rotation3D", {object->rotation3D.x, object->rotation3D.y, object->rotation3D.z}},
                {"rotation", object->rotate},
                {"colour", {object->colour.r, object->colour.g, object->colour.b, object->colour.a}},
                {"flipped", object->flipped},
                {"hitbox", {object->hitbox.x, object->hitbox.y, object->hitbox.z, object->hitbox.w}},
                {"showhitbox", object->showhitbox},
                {"gravity", object->gravity},
                {"rigidBody", object->rigidBody},
                {"spriteUV", {object->spriteUV.x, object->spriteUV.y, object->spriteUV.z, object->spriteUV.w}},
                {"useSpriteUV", object->useSpriteUV},
                {"spriteAnimated", object->spriteAnimated},
                {"animationFrameWidth", object->animationFrameWidth},
                {"animationFrameHeight", object->animationFrameHeight},
                {"animationFrameRects", [&]()
                 {
                     json rects = json::array();
                     for (const glm::ivec4 &rect : object->animationFrameRects)
                         rects.push_back({rect.x, rect.y, rect.z, rect.w});
                     return rects;
                 }()},
                {"animationClips", [&]()
                 {
                     json clips = json::array();
                     for (const SpriteAnimationClip &clip : object->animationClips)
                     {
                         json rects = json::array();
                         for (const glm::ivec4 &rect : clip.frameRects)
                             rects.push_back({rect.x, rect.y, rect.z, rect.w});
                         clips.push_back({{"name", clip.name}, {"assetId", clip.assetId},
                                          {"frameWidth", clip.frameWidth}, {"frameHeight", clip.frameHeight},
                                          {"columns", clip.columns}, {"startFrame", clip.startFrame},
                                          {"frameCount", clip.frameCount},
                                          {"margin", clip.margin}, {"spacing", clip.spacing},
                                          {"canvasWidth", clip.canvasWidth}, {"canvasHeight", clip.canvasHeight},
                                          {"fps", clip.fps}, {"loop", clip.loop}, {"frameRects", rects}});
                     }
                     return clips;
                 }()},
                {"animationFrameCount", object->animationFrameCount},
                {"animationStartFrame", object->animationStartFrame},
                {"animationColumns", object->animationColumns},
                {"animationMargin", object->animationMargin},
                {"animationSpacing", object->animationSpacing},
                {"animationFPS", object->animationFPS},
                {"animationLoop", object->animationLoop}});
        }
        data["ui"] = json::array();
        for (const UIElement &element : scene.uiElements)
        {
            data["ui"].push_back({
                {"id", element.id},
                {"name", element.name},
                {"type", ui_element_type_name(element.type)},
                {"text", element.text},
                {"assetId", element.assetId},
                {"position", {element.position.x, element.position.y}},
                {"size", {element.size.x, element.size.y}},
                {"color", {element.color.r, element.color.g, element.color.b, element.color.a}},
                {"textColor", {element.textColor.r, element.textColor.g, element.textColor.b, element.textColor.a}},
                {"fontSize", element.fontSize},
                {"zOrder", element.zOrder},
                {"visible", element.visible},
                {"enabled", element.enabled},
                {"clickable", element.clickable}});
        }

        const std::filesystem::path temporaryPath = destination.string() + ".tmp";
        {
            std::ofstream file(temporaryPath, std::ios::trunc);
            if (!file.is_open())
                throw std::runtime_error("Could not write " + temporaryPath.string());
            file << data.dump(4);
        }

        std::error_code error;
        std::filesystem::rename(temporaryPath, destination, error);
        if (error)
        {
            std::filesystem::remove(destination, error);
            error.clear();
            std::filesystem::rename(temporaryPath, destination, error);
        }
        if (error)
            throw std::runtime_error("Could not save scene " + destination.string());

        if (!scene.fileName.empty() && scene.fileName != fileName)
            std::filesystem::remove(directory / (scene.fileName + ".json"), error);
        scene.fileName = fileName;
        scene.dirty = false;
    }

    static std::vector<AssetEntry> load_assets(const std::string &filePath = "assets.json")
    {
        std::ifstream file(filePath);
        if (!file.is_open())
            return {};

        json data = json::parse(file);
        std::vector<AssetEntry> assets;
        const char *key = data.contains("assets") && data["assets"].is_array() ? "assets" : "models";
        if (!data.contains(key) || !data[key].is_array())
            return assets;

        for (const auto &item : data[key])
        {
            AssetEntry asset;
            asset.id = item.value("id", std::string{});
            asset.name = item.value("name", std::string{});
            asset.path = item.value("path", std::string{});
            asset.type = item.value("type", std::string("model"));
            if (!asset.id.empty() && !asset.path.empty())
                assets.push_back(std::move(asset));
        }

        return assets;
    }

    static void save_assets(
        const std::vector<AssetEntry> &assets,
        const std::string &filePath = "assets.json")
    {
        json data;
        data["assets"] = json::array();
        for (const AssetEntry &asset : assets)
        {
            data["assets"].push_back({
                {"id", asset.id},
                {"name", asset.name},
                {"path", asset.path},
                {"type", asset.type}});
        }

        std::ofstream file(filePath, std::ios::trunc);
        if (!file.is_open())
            throw std::runtime_error("Could not write " + filePath);
        file << data.dump(4);
    }

};
