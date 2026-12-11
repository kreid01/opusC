#include "sprite_sheet_editor.h"
#include "logger.h"
#include "resource_manager.h"
#include <imgui.h>
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>
#include <cmath>
#include <fstream>

namespace
{
    ImTextureRef texture_ref(unsigned int textureId)
    {
        return ImTextureRef((ImTextureID)(intptr_t)textureId);
    }

    glm::vec4 tile_uv(int index, int columns, int width, int height,
                      int frameWidth, int frameHeight, int margin, int spacing)
    {
        const int column = index % std::max(1, columns);
        const int row = index / std::max(1, columns);
        const float x = static_cast<float>(margin + column * (frameWidth + spacing)) / static_cast<float>(width);
        const float y = static_cast<float>(margin + row * (frameHeight + spacing)) / static_cast<float>(height);
        return {x, y, static_cast<float>(frameWidth) / static_cast<float>(width),
                static_cast<float>(frameHeight) / static_cast<float>(height)};
    }

    void save_json(const std::filesystem::path &path, const json &data)
    {
        std::filesystem::create_directories(path.parent_path());
        const std::filesystem::path temporaryPath = path.string() + ".tmp";
        {
            std::ofstream file(temporaryPath, std::ios::trunc);
            if (!file.is_open())
                throw std::runtime_error("Could not write " + temporaryPath.string());
            file << data.dump(4);
        }
        std::error_code error;
        std::filesystem::rename(temporaryPath, path, error);
        if (error)
        {
            std::filesystem::remove(path, error);
            error.clear();
            std::filesystem::rename(temporaryPath, path, error);
        }
        if (error)
            throw std::runtime_error("Could not save " + path.string());
    }

    std::string safe_filename(std::string name)
    {
        for (char &character : name)
        {
            if (std::string("/\\<>:\"|?*").find(character) != std::string::npos)
                character = '_';
        }
        while (!name.empty() && (name.back() == '.' || name.back() == ' '))
            name.pop_back();
        return name.empty() ? "Unnamed" : name;
    }
}

void SpriteSheetEditor::draw(Maker2D &maker, std::vector<AssetEntry> &assets,
                             const std::filesystem::path &projectDirectory, bool canAddToScene,
                             float deltaTime)
{
    this->projectDirectory = projectDirectory;
    if (ImGui::Begin("Sprite Sheet"))
    {
        ImGui::TextDisabled("Add an image to the Content Browser by dropping it into the app, then choose it here.");
        ImGui::SetNextItemWidth(210.0f);
        const char *workspaceLabel = workspace == Workspace::TileMap ? "Tile Map" : "Sprite Animation";
        if (ImGui::BeginCombo("Create", workspaceLabel))
        {
            if (ImGui::Selectable("Tile Map", workspace == Workspace::TileMap))
                workspace = Workspace::TileMap;
            if (ImGui::Selectable("Sprite Animation", workspace == Workspace::Animation))
                workspace = Workspace::Animation;
            ImGui::EndCombo();
        }

        std::vector<const AssetEntry *> spriteAssets;
        for (const AssetEntry &asset : assets)
            if (asset.type == "sprite" && asset.loaded)
                spriteAssets.push_back(&asset);

        const AssetEntry *selectedAsset = nullptr;
        for (const AssetEntry *asset : spriteAssets)
            if (asset->id == sheetAssetId)
                selectedAsset = asset;
        if (selectedAsset == nullptr && !spriteAssets.empty())
        {
            selectedAsset = spriteAssets.front();
            sheetAssetId = selectedAsset->id;
        }

        const char *sheetLabel = selectedAsset == nullptr ? "No sprite sheets loaded" : selectedAsset->name.c_str();
        if (ImGui::BeginCombo("Sprite Sheet", sheetLabel))
        {
            for (const AssetEntry *asset : spriteAssets)
            {
                const bool isSelected = asset == selectedAsset;
                if (ImGui::Selectable(asset->name.c_str(), isSelected))
                {
                    selectedAsset = asset;
                    sheetAssetId = asset->id;
                    selectedFrame = 0;
                    previewElapsed = 0.0f;
                }
                if (isSelected)
                    ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        ImGui::SetNextItemWidth(220.0f);
        ImGui::InputText("Name", &outputName);

        const bool isTileMap = workspace == Workspace::TileMap;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(86.0f);
        ImGui::InputInt(isTileMap ? "Tile W" : "Frame W", &frameWidth);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(86.0f);
        ImGui::InputInt(isTileMap ? "Tile H" : "Frame H", &frameHeight);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70.0f);
        ImGui::InputInt("Margin", &margin);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(70.0f);
        ImGui::InputInt("Spacing", &spacing);
        frameWidth = std::max(1, frameWidth);
        frameHeight = std::max(1, frameHeight);
        margin = std::max(0, margin);
        spacing = std::max(0, spacing);

        if (selectedAsset == nullptr)
        {
            ImGui::TextDisabled("No loaded sprite assets. Import a PNG, JPG, or other supported image first.");
        }
        else
        {
            auto textureIt = ResourceManager::Textures.find(selectedAsset->id);
            if (textureIt == ResourceManager::Textures.end())
            {
                ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f), "The sprite texture is not loaded.");
            }
            else
            {
                const Texture2D &texture = textureIt->second;
                const int availableWidth = static_cast<int>(texture.Width) - margin * 2 + spacing;
                const int availableHeight = static_cast<int>(texture.Height) - margin * 2 + spacing;
                const int columns = availableWidth > 0 ? availableWidth / (frameWidth + spacing) : 0;
                const int rows = availableHeight > 0 ? availableHeight / (frameHeight + spacing) : 0;
                const int totalFrames = columns * rows;
                if (totalFrames == 0)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f),
                                       "Tile/frame size and margin do not fit this image.");
                }
                else
                {
                    selectedFrame = std::clamp(selectedFrame, 0, totalFrames - 1);
                    draw_sheet_preview(*selectedAsset, texture, columns, rows);

                    if (isTileMap)
                    {
                        ImGui::SeparatorText("Tile Map");
                        ImGui::SetNextItemWidth(100.0f);
                        ImGui::InputInt("Map Width", &mapWidth);
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(100.0f);
                        ImGui::InputInt("Map Height", &mapHeight);
                        mapWidth = std::clamp(mapWidth, 1, 128);
                        mapHeight = std::clamp(mapHeight, 1, 128);
                        if (mapWidth != previousMapWidth || mapHeight != previousMapHeight)
                        {
                            std::vector<int> resized(static_cast<std::size_t>(mapWidth * mapHeight), -1);
                            for (int y = 0; y < std::min(mapHeight, previousMapHeight); ++y)
                                for (int x = 0; x < std::min(mapWidth, previousMapWidth); ++x)
                                    resized[static_cast<std::size_t>(y * mapWidth + x)] =
                                        mapCells[static_cast<std::size_t>(y * previousMapWidth + x)];
                            mapCells = std::move(resized);
                            previousMapWidth = mapWidth;
                            previousMapHeight = mapHeight;
                        }
                        ImGui::TextDisabled("Selected tile %d. Left click to paint; right click to erase.", selectedFrame);
                        draw_tilemap_canvas(texture, columns, rows);
                        if (ImGui::Button("Clear Map"))
                            std::fill(mapCells.begin(), mapCells.end(), -1);
                        ImGui::SameLine();
                        if (ImGui::Button("Save Tile Map"))
                            save_tilemap(*selectedAsset);
                        ImGui::SameLine();
                        ImGui::BeginDisabled(!canAddToScene);
                        if (ImGui::Button("Add Tiles to 2D Scene"))
                            add_tilemap_to_scene(maker, *selectedAsset, columns, rows);
                        ImGui::EndDisabled();
                    }
                    else
                    {
                        ImGui::SeparatorText("Animation");
                        const int availableFrames = std::max(1, totalFrames - selectedFrame);
                        ImGui::SetNextItemWidth(120.0f);
                        ImGui::InputInt("Frames", &animationFrameCount);
                        animationFrameCount = std::clamp(animationFrameCount, 1, availableFrames);
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(100.0f);
                        ImGui::InputFloat("FPS", &animationFPS, 1.0f, 4.0f, "%.1f");
                        animationFPS = std::clamp(animationFPS, 0.1f, 120.0f);
                        ImGui::SameLine();
                        ImGui::Checkbox("Loop", &animationLoop);
                        ImGui::SameLine();
                        if (ImGui::Button(previewPlaying ? "Pause Preview" : "Play Preview"))
                            previewPlaying = !previewPlaying;

                        ImGui::Text("Start frame: %d", selectedFrame);
                        if (previewPlaying && deltaTime > 0.0f)
                            previewElapsed += deltaTime;
                        int previewFrame = static_cast<int>(previewElapsed * animationFPS);
                        previewFrame = animationLoop ? previewFrame % animationFrameCount
                                                     : std::min(previewFrame, animationFrameCount - 1);
                        const glm::vec4 uv = tile_uv(selectedFrame + previewFrame, columns,
                                                     texture.Width, texture.Height,
                                                     frameWidth, frameHeight, margin, spacing);
                        const float previewScale = std::min(4.0f, 256.0f / static_cast<float>(std::max(frameWidth, frameHeight)));
                        ImGui::TextUnformatted("Preview");
                        ImGui::Image(texture_ref(texture.ID),
                                     ImVec2(frameWidth * previewScale, frameHeight * previewScale),
                                     ImVec2(uv.x, uv.y), ImVec2(uv.x + uv.z, uv.y + uv.w));
                        if (ImGui::Button("Save Animation"))
                            save_animation(*selectedAsset, columns, rows);
                        ImGui::SameLine();
                        ImGui::BeginDisabled(!canAddToScene);
                        if (ImGui::Button("Add Animated Sprite to 2D Scene"))
                            add_animation_to_scene(maker, *selectedAsset, columns, rows);
                        ImGui::EndDisabled();
                    }
                }
            }
        }
    }
    ImGui::End();
}

void SpriteSheetEditor::draw_sheet_preview(const AssetEntry &, const Texture2D &texture, int columns, int rows)
{
    ImGui::SeparatorText("Sheet Preview · click a cell to select it");
    const float maxWidth = std::max(100.0f, ImGui::GetContentRegionAvail().x);
    const float scale = std::min({1.0f, maxWidth / static_cast<float>(texture.Width),
                                  360.0f / static_cast<float>(texture.Height)});
    const ImVec2 size(texture.Width * scale, texture.Height * scale);
    ImGui::Image(texture_ref(texture.ID), size);
    const ImVec2 imageMin = ImGui::GetItemRectMin();
    const ImVec2 imageMax = ImGui::GetItemRectMax();
    ImDrawList *drawList = ImGui::GetWindowDrawList();
    for (int column = 0; column <= columns; ++column)
    {
        const float x = imageMin.x + (margin + column * (frameWidth + spacing)) * scale;
        drawList->AddLine(ImVec2(x, imageMin.y + margin * scale),
                          ImVec2(x, std::min(imageMax.y, imageMin.y + (margin + rows * (frameHeight + spacing) - spacing) * scale)),
                          IM_COL32(245, 245, 245, 130));
    }
    for (int row = 0; row <= rows; ++row)
    {
        const float y = imageMin.y + (margin + row * (frameHeight + spacing)) * scale;
        drawList->AddLine(ImVec2(imageMin.x + margin * scale, y),
                          ImVec2(std::min(imageMax.x, imageMin.x + (margin + columns * (frameWidth + spacing) - spacing) * scale), y),
                          IM_COL32(245, 245, 245, 130));
    }

    if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        const ImVec2 mouse = ImGui::GetMousePos();
        const int pixelX = static_cast<int>((mouse.x - imageMin.x) / scale);
        const int pixelY = static_cast<int>((mouse.y - imageMin.y) / scale);
        if (pixelX >= margin && pixelY >= margin)
        {
            const int column = (pixelX - margin) / (frameWidth + spacing);
            const int row = (pixelY - margin) / (frameHeight + spacing);
            const int inCellX = (pixelX - margin) % (frameWidth + spacing);
            const int inCellY = (pixelY - margin) % (frameHeight + spacing);
            if (column < columns && row < rows && inCellX < frameWidth && inCellY < frameHeight)
            {
                selectedFrame = row * columns + column;
                previewElapsed = 0.0f;
            }
        }
    }

    if (columns > 0 && rows > 0)
    {
        const int column = selectedFrame % columns;
        const int row = selectedFrame / columns;
        const ImVec2 min(imageMin.x + (margin + column * (frameWidth + spacing)) * scale,
                         imageMin.y + (margin + row * (frameHeight + spacing)) * scale);
        drawList->AddRect(min, ImVec2(min.x + frameWidth * scale, min.y + frameHeight * scale),
                          IM_COL32(255, 210, 45, 255), 0.0f, 0, 2.0f);
    }
}

void SpriteSheetEditor::draw_tilemap_canvas(const Texture2D &texture, int columns, int rows)
{
    const float availableWidth = std::max(160.0f, ImGui::GetContentRegionAvail().x);
    const float cellSize = std::clamp(std::floor(availableWidth / static_cast<float>(mapWidth)), 10.0f, 30.0f);
    const ImVec2 canvasSize(mapWidth * cellSize, mapHeight * cellSize);
    if (ImGui::BeginChild("TileMapCanvas", ImVec2(0.0f, std::min(360.0f, canvasSize.y + 8.0f)), true,
                          ImGuiWindowFlags_HorizontalScrollbar))
    {
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("TileCanvas", canvasSize,
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const bool hovered = ImGui::IsItemHovered();
        const ImVec2 mouse = ImGui::GetMousePos();
        if (hovered && (ImGui::IsMouseDown(ImGuiMouseButton_Left) ||
                        ImGui::IsMouseClicked(ImGuiMouseButton_Right)))
        {
            const int x = static_cast<int>((mouse.x - origin.x) / cellSize);
            const int y = static_cast<int>((mouse.y - origin.y) / cellSize);
            if (x >= 0 && x < mapWidth && y >= 0 && y < mapHeight)
            {
                const std::size_t cellIndex = static_cast<std::size_t>(y * mapWidth + x);
                mapCells[cellIndex] = (ImGui::IsMouseDown(ImGuiMouseButton_Right) ||
                                       ImGui::IsMouseClicked(ImGuiMouseButton_Right))
                                          ? -1
                                          : selectedFrame;
            }
        }

        ImDrawList *drawList = ImGui::GetWindowDrawList();
        for (int y = 0; y < mapHeight; ++y)
        {
            for (int x = 0; x < mapWidth; ++x)
            {
                const ImVec2 min(origin.x + x * cellSize, origin.y + y * cellSize);
                const ImVec2 max(min.x + cellSize, min.y + cellSize);
                const int tile = mapCells[static_cast<std::size_t>(y * mapWidth + x)];
                if (tile >= 0 && columns > 0 && tile < columns * rows)
                {
                    const glm::vec4 uv = tile_uv(tile, columns, texture.Width, texture.Height,
                                                 frameWidth, frameHeight, margin, spacing);
                    drawList->AddImage(texture_ref(texture.ID), min, max,
                                       ImVec2(uv.x, uv.y), ImVec2(uv.x + uv.z, uv.y + uv.w));
                }
                else
                {
                    drawList->AddRectFilled(min, max, IM_COL32(48, 48, 48, 255));
                }
                drawList->AddRect(min, max, IM_COL32(110, 110, 110, 255));
            }
        }
    }
    ImGui::EndChild();
}

void SpriteSheetEditor::save_tilemap(const AssetEntry &asset)
{
    try
    {
        json data = {{"type", "tilemap"}, {"name", outputName}, {"sheetAssetId", asset.id},
                     {"tileWidth", frameWidth}, {"tileHeight", frameHeight}, {"margin", margin},
                     {"spacing", spacing}, {"width", mapWidth}, {"height", mapHeight},
                     {"tiles", mapCells}};
        save_json(projectDirectory / "tilemaps" / (safe_filename(outputName) + ".json"), data);
        Logger::log("Saved tile map: " + outputName);
    }
    catch (const std::exception &exception)
    {
        Logger::log("Could not save tile map: " + std::string(exception.what()));
    }
}

void SpriteSheetEditor::save_animation(const AssetEntry &asset, int columns, int rows)
{
    try
    {
        json data = {{"type", "sprite_animation"}, {"name", outputName}, {"sheetAssetId", asset.id},
                     {"frameWidth", frameWidth}, {"frameHeight", frameHeight}, {"margin", margin},
                     {"spacing", spacing}, {"columns", columns}, {"rows", rows},
                     {"startFrame", selectedFrame}, {"frameCount", animationFrameCount},
                     {"fps", animationFPS}, {"loop", animationLoop}};
        save_json(projectDirectory / "animations" / (safe_filename(outputName) + ".json"), data);
        Logger::log("Saved sprite animation: " + outputName);
    }
    catch (const std::exception &exception)
    {
        Logger::log("Could not save sprite animation: " + std::string(exception.what()));
    }
}

void SpriteSheetEditor::add_tilemap_to_scene(Maker2D &maker, const AssetEntry &asset, int columns, int rows)
{
    const auto texture = ResourceManager::Textures.find(asset.id);
    if (texture == ResourceManager::Textures.end() || columns <= 0 || rows <= 0)
        return;

    const float mapPixelWidth = static_cast<float>(mapWidth * frameWidth);
    const float mapPixelHeight = static_cast<float>(mapHeight * frameHeight);
    for (int y = 0; y < mapHeight; ++y)
    {
        for (int x = 0; x < mapWidth; ++x)
        {
            const int tile = mapCells[static_cast<std::size_t>(y * mapWidth + x)];
            if (tile < 0 || tile >= columns * rows)
                continue;

            const glm::vec3 size(static_cast<float>(frameWidth), static_cast<float>(frameHeight), 0.0f);
            const glm::vec3 position(maker.cameraPosition.x - mapPixelWidth * 0.5f + x * frameWidth,
                                     maker.cameraPosition.y - mapPixelHeight * 0.5f + y * frameHeight, 0.0f);
            auto object = std::make_unique<GameObject>(size, position);
            object->name = outputName + "_" + std::to_string(x) + "_" + std::to_string(y);
            object->assetId = asset.id;
            object->texture = asset.id;
            object->spriteUV = tile_uv(tile, columns, texture->second.Width, texture->second.Height,
                                       frameWidth, frameHeight, margin, spacing);
            object->useSpriteUV = true;
            maker.add_game_object(std::move(object));
        }
    }
    Logger::log("Added tile map to 2D scene: " + outputName);
}

void SpriteSheetEditor::add_animation_to_scene(Maker2D &maker, const AssetEntry &asset, int columns, int rows)
{
    const auto texture = ResourceManager::Textures.find(asset.id);
    if (texture == ResourceManager::Textures.end() || columns <= 0 || rows <= 0)
        return;
    const glm::vec3 size(static_cast<float>(frameWidth), static_cast<float>(frameHeight), 0.0f);
    auto object = std::make_unique<GameObject>(size,
        glm::vec3(maker.cameraPosition.x - size.x * 0.5f, maker.cameraPosition.y - size.y * 0.5f, 0.0f));
    object->name = outputName;
    object->assetId = asset.id;
    object->texture = asset.id;
    object->spriteAnimated = true;
    object->animationFrameWidth = frameWidth;
    object->animationFrameHeight = frameHeight;
    object->animationFrameCount = std::clamp(animationFrameCount, 1, std::max(1, columns * rows - selectedFrame));
    object->animationStartFrame = selectedFrame;
    object->animationColumns = columns;
    object->animationMargin = margin;
    object->animationSpacing = spacing;
    object->animationFPS = animationFPS;
    object->animationLoop = animationLoop;
    maker.add_game_object(std::move(object));
    Logger::log("Added animated sprite to 2D scene: " + outputName);
}
