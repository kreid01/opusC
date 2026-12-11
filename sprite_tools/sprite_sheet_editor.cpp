#include "sprite_sheet_editor.h"
#include "logger.h"
#include "resource_manager.h"
#include <imgui.h>
#include "misc/cpp/imgui_stdlib.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <queue>
#include <cstdint>
#include <stb_image.h>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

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
                    if (asset->id != processedSheetAssetId)
                    {
                        originalSheetAssetId.clear();
                        processedSheetAssetId.clear();
                    }
                    selectedAsset = asset;
                    sheetAssetId = asset->id;
                    selectedFrame = 0;
                    selectedManualFrame = -1;
                    manualFrames.clear();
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
        ImGui::Checkbox(workspace == Workspace::TileMap ? "Manually select tiles" : "Manual frame rectangles",
                        &manualFrameMode);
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
            ImGui::SeparatorText("Background Removal");
            ImGui::SetNextItemWidth(160.0f);
            ImGui::SliderInt("White tolerance", &whiteTolerance, 0, 100);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(160.0f);
            ImGui::SliderInt("Edge feather", &edgeFeather, 0, 100);
            if (ImGui::Button("Remove Border-Connected White"))
            {
                try
                {
                    originalSheetAssetId = selectedAsset->id;
                    const std::string processedId = remove_white_background(*selectedAsset, assets);
                    if (!processedId.empty())
                    {
                        processedSheetAssetId = processedId;
                        sheetAssetId = processedId;
                        selectedAsset = nullptr;
                        for (const AssetEntry &candidate : assets)
                            if (candidate.id == sheetAssetId)
                                selectedAsset = &candidate;
                        if (selectedAsset != nullptr)
                            Logger::log("Created transparent sprite sheet: " + selectedAsset->name);
                    }
                }
                catch (const std::exception &exception)
                {
                    Logger::log("Could not remove white background: " + std::string(exception.what()));
                }
            }
            ImGui::SameLine();
            ImGui::BeginDisabled(originalSheetAssetId.empty() ||
                                 selectedAsset == nullptr || selectedAsset->id != processedSheetAssetId);
            if (ImGui::Button("Revert to Original") && !originalSheetAssetId.empty())
            {
                sheetAssetId = originalSheetAssetId;
                selectedAsset = nullptr;
                for (const AssetEntry &candidate : assets)
                    if (candidate.id == sheetAssetId)
                        selectedAsset = &candidate;
                originalSheetAssetId.clear();
                processedSheetAssetId.clear();
            }
            ImGui::EndDisabled();
            ImGui::TextDisabled("Creates a new PNG asset; the imported original is unchanged.");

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
                if (totalFrames == 0 && !manualFrameMode)
                {
                    ImGui::TextColored(ImVec4(1.0f, 0.35f, 0.3f, 1.0f),
                                       "Tile/frame size and margin do not fit this image.");
                }
                else
                {
                    if (!manualFrameMode)
                        selectedFrame = std::clamp(selectedFrame, 0, std::max(0, totalFrames - 1));
                    else if (!manualFrames.empty())
                        selectedManualFrame = std::clamp(selectedManualFrame, 0,
                                                         static_cast<int>(manualFrames.size()) - 1);
                    if (manualFrameMode)
                        draw_manual_sheet_preview(texture);
                    else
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
                        ImGui::TextDisabled(manualFrameMode
                            ? "Selected tile %d. Left click to paint; right click to erase. Draw rectangles above to add tiles."
                            : "Selected tile %d. Left click to paint; right click to erase.",
                            manualFrameMode ? selectedManualFrame : selectedFrame);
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
                        ImGui::SetNextItemWidth(120.0f);
                        ImGui::InputInt("Frames", &animationFrameCount);
                        const int manualStart = std::max(0, selectedManualFrame);
                        const int availableFrames = manualFrameMode
                                                        ? std::max(1, static_cast<int>(manualFrames.size()) - manualStart)
                                                        : std::max(1, totalFrames - selectedFrame);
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

                        ImGui::Text("Start frame: %d", manualFrameMode ? manualStart : selectedFrame);
                        if (previewPlaying && deltaTime > 0.0f)
                            previewElapsed += deltaTime;
                        int previewFrame = static_cast<int>(previewElapsed * animationFPS);
                        previewFrame = animationLoop ? previewFrame % animationFrameCount
                                                     : std::min(previewFrame, animationFrameCount - 1);
                        ImGui::TextUnformatted("Preview");
                        if (manualFrameMode && !manualFrames.empty())
                        {
                            const int index = std::clamp(manualStart + previewFrame, 0,
                                                         static_cast<int>(manualFrames.size()) - 1);
                            const FrameRect &rect = manualFrames[index];
                            const float previewScale = std::min(4.0f, 256.0f /
                                static_cast<float>(std::max(rect.width, rect.height)));
                            const ImVec2 previewSize(rect.width * previewScale, rect.height * previewScale);
                            const ImVec2 previewOrigin = ImGui::GetCursorScreenPos();
                            ImDrawList *previewDraw = ImGui::GetWindowDrawList();
                            constexpr float checker = 12.0f;
                            for (float y = 0; y < previewSize.y; y += checker)
                                for (float x = 0; x < previewSize.x; x += checker)
                                    if ((static_cast<int>(x / checker) + static_cast<int>(y / checker)) % 2 == 0)
                                        previewDraw->AddRectFilled(ImVec2(previewOrigin.x + x, previewOrigin.y + y),
                                            ImVec2(std::min(previewOrigin.x + x + checker, previewOrigin.x + previewSize.x),
                                                   std::min(previewOrigin.y + y + checker, previewOrigin.y + previewSize.y)),
                                            IM_COL32(110, 110, 110, 255));
                            ImGui::Image(texture_ref(texture.ID), previewSize,
                                ImVec2(static_cast<float>(rect.x) / texture.Width,
                                       static_cast<float>(rect.y) / texture.Height),
                                ImVec2(static_cast<float>(rect.x + rect.width) / texture.Width,
                                       static_cast<float>(rect.y + rect.height) / texture.Height));
                        }
                        else if (!manualFrameMode)
                        {
                            const glm::vec4 uv = tile_uv(selectedFrame + previewFrame, columns,
                                                         texture.Width, texture.Height,
                                                         frameWidth, frameHeight, margin, spacing);
                            const float previewScale = std::min(4.0f, 256.0f /
                                static_cast<float>(std::max(frameWidth, frameHeight)));
                            ImGui::Image(texture_ref(texture.ID),
                                         ImVec2(frameWidth * previewScale, frameHeight * previewScale),
                                         ImVec2(uv.x, uv.y), ImVec2(uv.x + uv.z, uv.y + uv.w));
                        }
                        else
                            ImGui::TextDisabled("Draw frame rectangles in the sheet preview first.");
                        ImGui::BeginDisabled(manualFrameMode && manualFrames.empty());
                        if (ImGui::Button("Save Animation"))
                        {
                            if (manualFrameMode)
                                save_manual_animation(*selectedAsset);
                            else
                                save_animation(*selectedAsset, columns, rows);
                        }
                        ImGui::EndDisabled();
                        ImGui::SameLine();
                        ImGui::BeginDisabled(!canAddToScene || (manualFrameMode && manualFrames.empty()));
                        if (ImGui::Button("Add as New Sprite"))
                        {
                            if (manualFrameMode)
                                add_manual_animation_to_scene(maker, *selectedAsset);
                            else
                                add_animation_to_scene(maker, *selectedAsset, columns, rows);
                        }
                        ImGui::EndDisabled();
                        ImGui::SameLine();
                        const int selectedObject = maker.selected_object();
                        const bool hasSelectedObject = selectedObject >= 0 &&
                            selectedObject < static_cast<int>(maker.objects().size());
                        ImGui::BeginDisabled(!canAddToScene || !hasSelectedObject ||
                                             (manualFrameMode && manualFrames.empty()));
                        if (ImGui::Button("Add Clip to Selected Object"))
                        {
                            const SpriteAnimationClip clip = manualFrameMode
                                ? make_manual_clip(*selectedAsset)
                                : make_grid_clip(*selectedAsset, columns);
                            add_clip_to_selected_object(maker, clip);
                        }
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

void SpriteSheetEditor::draw_manual_sheet_preview(const Texture2D &texture)
{
    ImGui::SeparatorText(workspace == Workspace::TileMap
        ? "Manual Tiles · drag empty areas to add, click a tile to select, right-click to remove"
        : "Manual Frames · drag empty areas to add, click a frame to select, right-click to remove");
    const float maxWidth = std::max(100.0f, ImGui::GetContentRegionAvail().x);
    const float scale = std::min({1.0f, maxWidth / static_cast<float>(texture.Width),
                                  420.0f / static_cast<float>(texture.Height)});
    const ImVec2 size(texture.Width * scale, texture.Height * scale);
    const ImVec2 imageMin = ImGui::GetCursorScreenPos();
    ImDrawList *draw = ImGui::GetWindowDrawList();
    constexpr float checker = 14.0f;
    for (float y = 0.0f; y < size.y; y += checker)
    {
        for (float x = 0.0f; x < size.x; x += checker)
        {
            const bool dark = (static_cast<int>(x / checker) + static_cast<int>(y / checker)) % 2 == 0;
            draw->AddRectFilled(ImVec2(imageMin.x + x, imageMin.y + y),
                                ImVec2(std::min(imageMin.x + x + checker, imageMin.x + size.x),
                                       std::min(imageMin.y + y + checker, imageMin.y + size.y)),
                                dark ? IM_COL32(72, 72, 72, 255) : IM_COL32(105, 105, 105, 255));
        }
    }
    ImGui::Image(texture_ref(texture.ID), size);
    const bool hovered = ImGui::IsItemHovered();
    auto frame_at = [&](int px, int py)
    {
        for (int i = static_cast<int>(manualFrames.size()) - 1; i >= 0; --i)
        {
            const FrameRect &rect = manualFrames[static_cast<std::size_t>(i)];
            if (px >= rect.x && px < rect.x + rect.width &&
                py >= rect.y && py < rect.y + rect.height)
                return i;
        }
        return -1;
    };
    auto pixel_at_mouse = [&]()
    {
        const ImVec2 mouse = ImGui::GetMousePos();
        return glm::ivec2(
            std::clamp(static_cast<int>((mouse.x - imageMin.x) / scale), 0, static_cast<int>(texture.Width)),
            std::clamp(static_cast<int>((mouse.y - imageMin.y) / scale), 0, static_cast<int>(texture.Height)));
    };

    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
    {
        const glm::ivec2 pixel = pixel_at_mouse();
        const int hit = frame_at(pixel.x, pixel.y);
        if (hit >= 0)
            selectedManualFrame = hit;
        else
        {
            selectingManualFrame = true;
            manualSelectionStart = pixel;
            manualSelectionCurrent = pixel;
        }
    }
    if (selectingManualFrame && ImGui::IsMouseDown(ImGuiMouseButton_Left))
        manualSelectionCurrent = pixel_at_mouse();
    if (selectingManualFrame && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
    {
        manualSelectionCurrent = pixel_at_mouse();
        const int left = std::min(manualSelectionStart.x, manualSelectionCurrent.x);
        const int top = std::min(manualSelectionStart.y, manualSelectionCurrent.y);
        const int width = std::abs(manualSelectionCurrent.x - manualSelectionStart.x);
        const int height = std::abs(manualSelectionCurrent.y - manualSelectionStart.y);
        if (width > 1 && height > 1)
        {
            manualFrames.push_back({left, top, width, height});
            selectedManualFrame = static_cast<int>(manualFrames.size()) - 1;
            animationFrameCount = static_cast<int>(manualFrames.size());
            previewElapsed = 0.0f;
        }
        selectingManualFrame = false;
    }
    if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
    {
        const glm::ivec2 pixel = pixel_at_mouse();
        const int hit = frame_at(pixel.x, pixel.y);
        if (hit >= 0)
        {
            manualFrames.erase(manualFrames.begin() + hit);
            selectedManualFrame = manualFrames.empty() ? -1 : std::min(hit, static_cast<int>(manualFrames.size()) - 1);
            animationFrameCount = std::max(1, static_cast<int>(manualFrames.size()) - std::max(0, selectedManualFrame));
        }
    }

    for (std::size_t i = 0; i < manualFrames.size(); ++i)
    {
        const FrameRect &rect = manualFrames[i];
        const ImVec2 min(imageMin.x + rect.x * scale, imageMin.y + rect.y * scale);
        const ImVec2 max(min.x + rect.width * scale, min.y + rect.height * scale);
        const ImU32 color = static_cast<int>(i) == selectedManualFrame
                                ? IM_COL32(255, 210, 45, 255)
                                : IM_COL32(80, 210, 255, 230);
        draw->AddRect(min, max, color, 0.0f, 0, 2.0f);
        draw->AddText(ImVec2(min.x + 3.0f, min.y + 2.0f), color,
                      std::to_string(i).c_str());
    }
    if (selectingManualFrame)
    {
        const int left = std::min(manualSelectionStart.x, manualSelectionCurrent.x);
        const int top = std::min(manualSelectionStart.y, manualSelectionCurrent.y);
        const int width = std::abs(manualSelectionCurrent.x - manualSelectionStart.x);
        const int height = std::abs(manualSelectionCurrent.y - manualSelectionStart.y);
        draw->AddRect(ImVec2(imageMin.x + left * scale, imageMin.y + top * scale),
                      ImVec2(imageMin.x + (left + width) * scale, imageMin.y + (top + height) * scale),
                      IM_COL32(255, 255, 255, 255), 0.0f, 0, 2.0f);
    }
    ImGui::Text("%d manual %s", static_cast<int>(manualFrames.size()),
                workspace == Workspace::TileMap ? "tiles" : "frames");
    ImGui::SameLine();
    ImGui::BeginDisabled(selectedManualFrame <= 0);
    if (ImGui::SmallButton("Up") && selectedManualFrame > 0)
    {
        std::swap(manualFrames[selectedManualFrame], manualFrames[selectedManualFrame - 1]);
        --selectedManualFrame;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(selectedManualFrame < 0 || selectedManualFrame + 1 >= static_cast<int>(manualFrames.size()));
    if (ImGui::SmallButton("Down") && selectedManualFrame + 1 < static_cast<int>(manualFrames.size()))
    {
        std::swap(manualFrames[selectedManualFrame], manualFrames[selectedManualFrame + 1]);
        ++selectedManualFrame;
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(selectedManualFrame < 0);
    if (ImGui::SmallButton(workspace == Workspace::TileMap ? "Delete Tile" : "Delete Frame") &&
        selectedManualFrame >= 0)
    {
        manualFrames.erase(manualFrames.begin() + selectedManualFrame);
        selectedManualFrame = manualFrames.empty() ? -1 : std::min(selectedManualFrame, static_cast<int>(manualFrames.size()) - 1);
    }
    ImGui::EndDisabled();
}

std::string SpriteSheetEditor::remove_white_background(const AssetEntry &asset,
                                                       std::vector<AssetEntry> &assets)
{
    std::filesystem::path sourcePath(asset.path);
    if (sourcePath.is_relative())
        sourcePath = projectDirectory / sourcePath;

    int width = 0;
    int height = 0;
    int channels = 0;
    unsigned char *loaded = stbi_load(sourcePath.string().c_str(), &width, &height, &channels, 4);
    if (loaded == nullptr || width <= 0 || height <= 0)
    {
        if (loaded != nullptr)
            stbi_image_free(loaded);
        throw std::runtime_error("Could not read source image: " + sourcePath.string());
    }

    const std::size_t pixelCount = static_cast<std::size_t>(width) * height;
    std::vector<unsigned char> pixels(loaded, loaded + pixelCount * 4);
    stbi_image_free(loaded);
    std::vector<unsigned char> background(pixelCount, 0);
    std::queue<std::size_t> queue;
    const int tolerance = whiteTolerance * 255 / 100;
    auto whiteDistance = [&](std::size_t index)
    {
        const std::size_t offset = index * 4;
        return std::max({255 - static_cast<int>(pixels[offset]),
                         255 - static_cast<int>(pixels[offset + 1]),
                         255 - static_cast<int>(pixels[offset + 2])});
    };
    auto enqueueIfBackground = [&](int x, int y)
    {
        if (x < 0 || y < 0 || x >= width || y >= height)
            return;
        const std::size_t index = static_cast<std::size_t>(y) * width + x;
        if (background[index] == 0 && whiteDistance(index) <= tolerance)
        {
            background[index] = 1;
            queue.push(index);
        }
    };
    for (int x = 0; x < width; ++x)
    {
        enqueueIfBackground(x, 0);
        enqueueIfBackground(x, height - 1);
    }
    for (int y = 0; y < height; ++y)
    {
        enqueueIfBackground(0, y);
        enqueueIfBackground(width - 1, y);
    }

    while (!queue.empty())
    {
        const std::size_t index = queue.front();
        queue.pop();
        const int x = static_cast<int>(index % width);
        const int y = static_cast<int>(index / width);
        enqueueIfBackground(x - 1, y);
        enqueueIfBackground(x + 1, y);
        enqueueIfBackground(x, y - 1);
        enqueueIfBackground(x, y + 1);
    }

    for (std::size_t index = 0; index < pixelCount; ++index)
    {
        const std::size_t offset = index * 4;
        if (background[index] != 0)
        {
            pixels[offset + 3] = 0;
            continue;
        }
        if (edgeFeather == 0)
            continue;

        const int x = static_cast<int>(index % width);
        const int y = static_cast<int>(index / width);
        bool touchesRemovedBackground = false;
        for (int dy = -1; dy <= 1 && !touchesRemovedBackground; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
            {
                const int nx = x + dx;
                const int ny = y + dy;
                if (nx >= 0 && ny >= 0 && nx < width && ny < height &&
                    background[static_cast<std::size_t>(ny) * width + nx] != 0)
                {
                    touchesRemovedBackground = true;
                    break;
                }
            }
        const int distance = whiteDistance(index);
        if (!touchesRemovedBackground || distance <= tolerance ||
            distance >= tolerance + edgeFeather)
            continue;

        const float alpha = std::clamp(static_cast<float>(distance - tolerance) /
                                           static_cast<float>(edgeFeather),
                                       0.02f, 1.0f);
        pixels[offset + 3] = static_cast<unsigned char>(alpha * 255.0f);
        for (int channel = 0; channel < 3; ++channel)
        {
            const float foreground = (static_cast<float>(pixels[offset + channel]) -
                                      255.0f * (1.0f - alpha)) / alpha;
            pixels[offset + channel] = static_cast<unsigned char>(std::clamp(foreground, 0.0f, 255.0f));
        }
    }

    const std::size_t idHash = std::hash<std::string>{}(asset.id);
    const std::string outputName = safe_filename(asset.name) + "_transparent_" + std::to_string(idHash) + ".png";
    const std::filesystem::path outputPath = projectDirectory / "generated_sprites" / outputName;
    std::filesystem::create_directories(outputPath.parent_path());
    if (stbi_write_png(outputPath.string().c_str(), width, height, 4, pixels.data(), width * 4) == 0)
        throw std::runtime_error("Could not write processed PNG: " + outputPath.string());

    const std::string id = std::filesystem::absolute(outputPath).lexically_normal().string();
    std::error_code relativeError;
    std::filesystem::path relativePath = std::filesystem::relative(outputPath, projectDirectory, relativeError);
    AssetEntry processed;
    processed.id = id;
    processed.name = asset.name + " (Transparent)";
    processed.path = relativeError ? outputPath.string() : relativePath.generic_string();
    processed.type = "sprite";
    Texture2D &texture = ResourceManager::loadTexture(outputPath.string().c_str(), true, processed.id.c_str());
    processed.loaded = texture.Width > 0 && texture.Height > 0;
    auto existing = std::find_if(assets.begin(), assets.end(), [&](const AssetEntry &entry)
                                 { return entry.id == processed.id; });
    if (existing == assets.end())
        assets.push_back(processed);
    else
        *existing = processed;
    Json::save_assets(assets, (projectDirectory / "assets.json").string());
    return processed.id;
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
                                          : (manualFrameMode ? selectedManualFrame : selectedFrame);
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
                if (tile >= 0 && manualFrameMode && tile < static_cast<int>(manualFrames.size()))
                {
                    const FrameRect &frame = manualFrames[static_cast<std::size_t>(tile)];
                    const glm::vec4 uv(static_cast<float>(frame.x) / texture.Width,
                                       static_cast<float>(frame.y) / texture.Height,
                                       static_cast<float>(frame.width) / texture.Width,
                                       static_cast<float>(frame.height) / texture.Height);
                    drawList->AddImage(texture_ref(texture.ID), min, max,
                                       ImVec2(uv.x, uv.y), ImVec2(uv.x + uv.z, uv.y + uv.w));
                }
                else if (tile >= 0 && columns > 0 && tile < columns * rows)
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
                     {"tiles", mapCells}, {"manualTiles", manualFrameMode}};
        if (manualFrameMode)
        {
            json frames = json::array();
            for (const FrameRect &frame : manualFrames)
                frames.push_back({{"x", frame.x}, {"y", frame.y},
                                  {"width", frame.width}, {"height", frame.height}});
            data["frames"] = std::move(frames);
        }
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

void SpriteSheetEditor::save_manual_animation(const AssetEntry &asset)
{
    if (manualFrames.empty())
        return;
    try
    {
        const int start = std::clamp(selectedManualFrame, 0, static_cast<int>(manualFrames.size()) - 1);
        const int count = std::clamp(animationFrameCount, 1, static_cast<int>(manualFrames.size()) - start);
        json frames = json::array();
        int canvasWidth = 1;
        int canvasHeight = 1;
        for (int i = start; i < start + count; ++i)
        {
            const FrameRect &rect = manualFrames[static_cast<std::size_t>(i)];
            frames.push_back({{"x", rect.x}, {"y", rect.y},
                              {"width", rect.width}, {"height", rect.height}});
            canvasWidth = std::max(canvasWidth, rect.width);
            canvasHeight = std::max(canvasHeight, rect.height);
        }
        json data = {{"type", "sprite_animation"}, {"name", outputName},
                     {"sheetAssetId", asset.id}, {"manualFrames", true},
                     {"frames", frames}, {"canvasWidth", canvasWidth},
                     {"canvasHeight", canvasHeight}, {"fps", animationFPS},
                     {"loop", animationLoop}};
        save_json(projectDirectory / "animations" / (safe_filename(outputName) + ".json"), data);
        Logger::log("Saved manual sprite animation: " + outputName);
    }
    catch (const std::exception &exception)
    {
        Logger::log("Could not save sprite animation: " + std::string(exception.what()));
    }
}

void SpriteSheetEditor::add_tilemap_to_scene(Maker2D &maker, const AssetEntry &asset, int columns, int rows)
{
    const auto texture = ResourceManager::Textures.find(asset.id);
    if (texture == ResourceManager::Textures.end() ||
        (!manualFrameMode && (columns <= 0 || rows <= 0)) ||
        (manualFrameMode && manualFrames.empty()))
        return;

    const float mapPixelWidth = static_cast<float>(mapWidth * frameWidth);
    const float mapPixelHeight = static_cast<float>(mapHeight * frameHeight);
    for (int y = 0; y < mapHeight; ++y)
    {
        for (int x = 0; x < mapWidth; ++x)
        {
            const int tile = mapCells[static_cast<std::size_t>(y * mapWidth + x)];
            if (tile < 0 || (manualFrameMode
                                ? tile >= static_cast<int>(manualFrames.size())
                                : tile >= columns * rows))
                continue;

            const FrameRect &manualFrame = manualFrameMode
                ? manualFrames[static_cast<std::size_t>(tile)]
                : FrameRect{0, 0, frameWidth, frameHeight};
            const glm::vec3 size(static_cast<float>(frameWidth), static_cast<float>(frameHeight), 0.0f);
            const glm::vec3 position(maker.cameraPosition.x - mapPixelWidth * 0.5f + x * frameWidth,
                                     maker.cameraPosition.y - mapPixelHeight * 0.5f + y * frameHeight, 0.0f);
            auto object = std::make_unique<GameObject>(size, position);
            object->name = outputName + "_" + std::to_string(x) + "_" + std::to_string(y);
            object->assetId = asset.id;
            object->texture = asset.id;
            if (manualFrameMode)
                object->spriteUV = glm::vec4(static_cast<float>(manualFrame.x) / texture->second.Width,
                                             static_cast<float>(manualFrame.y) / texture->second.Height,
                                             static_cast<float>(manualFrame.width) / texture->second.Width,
                                             static_cast<float>(manualFrame.height) / texture->second.Height);
            else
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
    const SpriteAnimationClip clip = make_grid_clip(asset, columns);
    const glm::vec3 size(static_cast<float>(clip.canvasWidth), static_cast<float>(clip.canvasHeight), 0.0f);
    auto object = std::make_unique<GameObject>(size,
        glm::vec3(maker.cameraPosition.x - size.x * 0.5f, maker.cameraPosition.y - size.y * 0.5f, 0.0f));
    object->name = outputName;
    object->assetId = asset.id;
    object->texture = asset.id;
    object->spriteAnimated = true;
    object->currentAnimation = clip.name;
    object->animationClips.push_back(clip);
    maker.add_game_object(std::move(object));
    Logger::log("Added animated sprite to 2D scene: " + outputName);
}

void SpriteSheetEditor::add_manual_animation_to_scene(Maker2D &maker, const AssetEntry &asset)
{
    const auto texture = ResourceManager::Textures.find(asset.id);
    if (texture == ResourceManager::Textures.end() || manualFrames.empty())
        return;

    const SpriteAnimationClip clip = make_manual_clip(asset);
    const glm::vec3 size(static_cast<float>(clip.canvasWidth), static_cast<float>(clip.canvasHeight), 0.0f);
    auto object = std::make_unique<GameObject>(size,
        glm::vec3(maker.cameraPosition.x - size.x * 0.5f,
                  maker.cameraPosition.y - size.y * 0.5f, 0.0f));
    object->name = outputName;
    object->assetId = asset.id;
    object->texture = asset.id;
    object->spriteAnimated = true;
    object->currentAnimation = clip.name;
    object->animationClips.push_back(clip);
    maker.add_game_object(std::move(object));
    Logger::log("Added manual animated sprite to 2D scene: " + outputName);
}

SpriteAnimationClip SpriteSheetEditor::make_grid_clip(const AssetEntry &asset, int columns) const
{
    SpriteAnimationClip clip;
    clip.name = outputName;
    clip.assetId = asset.id;
    clip.frameWidth = frameWidth;
    clip.frameHeight = frameHeight;
    clip.canvasWidth = frameWidth;
    clip.canvasHeight = frameHeight;
    clip.columns = std::max(1, columns);
    clip.startFrame = selectedFrame;
    clip.frameCount = std::max(1, animationFrameCount);
    clip.margin = margin;
    clip.spacing = spacing;
    clip.fps = animationFPS;
    clip.loop = animationLoop;
    return clip;
}

SpriteAnimationClip SpriteSheetEditor::make_manual_clip(const AssetEntry &asset) const
{
    SpriteAnimationClip clip;
    clip.name = outputName;
    clip.assetId = asset.id;
    clip.fps = animationFPS;
    clip.loop = animationLoop;
    if (manualFrames.empty())
        return clip;

    const int start = std::clamp(selectedManualFrame, 0, static_cast<int>(manualFrames.size()) - 1);
    const int count = std::clamp(animationFrameCount, 1, static_cast<int>(manualFrames.size()) - start);
    for (int i = start; i < start + count; ++i)
    {
        const FrameRect &rect = manualFrames[static_cast<std::size_t>(i)];
        clip.frameRects.emplace_back(rect.x, rect.y, rect.width, rect.height);
        clip.canvasWidth = std::max(clip.canvasWidth, rect.width);
        clip.canvasHeight = std::max(clip.canvasHeight, rect.height);
    }
    clip.frameWidth = clip.canvasWidth;
    clip.frameHeight = clip.canvasHeight;
    clip.frameCount = static_cast<int>(clip.frameRects.size());
    return clip;
}

void SpriteSheetEditor::add_clip_to_selected_object(Maker2D &maker, const SpriteAnimationClip &clip)
{
    const int index = maker.selected_object();
    if (index < 0 || index >= static_cast<int>(maker.objects().size()))
        return;
    GameObject &object = *maker.objects()[static_cast<std::size_t>(index)];
    const auto existing = std::find_if(object.animationClips.begin(), object.animationClips.end(),
                                       [&](const SpriteAnimationClip &item) { return item.name == clip.name; });
    if (existing == object.animationClips.end())
        object.animationClips.push_back(clip);
    else
        *existing = clip;
    if (object.texture.empty())
    {
        object.texture = clip.assetId;
        object.assetId = clip.assetId;
    }
    object.currentAnimation = clip.name;
    object.animationElapsed = 0.0f;
    object.spriteAnimated = true;
    maker.scene().dirty = true;
    Logger::log("Added animation clip '" + clip.name + "' to " + object.name);
}
